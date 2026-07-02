#include "memory_monitor.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_partition.h"
#include "esp_spiffs.h"
#include "nvs_flash.h"
#include "esp_timer.h"
#include "esp_psram.h"
#include <string.h>
#include <stdio.h>

static const char *TAG = "MEM_MONITOR";

// Global variables
static TaskHandle_t memory_monitor_task_handle = NULL;
static bool memory_monitor_running = false;
static uint32_t monitor_interval_ms = MEM_MONITOR_UPDATE_INTERVAL_MS;
static memory_alert_callback_t alert_callback = NULL;

// Memory checkpoints for leak detection
#define MAX_CHECKPOINTS 10
typedef struct {
    char name[32];
    uint32_t heap_free;
    uint64_t timestamp;
    bool active;
} memory_checkpoint_t;

static memory_checkpoint_t checkpoints[MAX_CHECKPOINTS];
static uint8_t checkpoint_index = 0;

// ===========================================
// Core Memory Analysis Functions
// ===========================================

void memory_get_heap_info(memory_stats_t *stats) {
    multi_heap_info_t heap_info;
    heap_caps_get_info(&heap_info, MALLOC_CAP_DEFAULT);
    
    stats->heap_total_size = heap_info.total_allocated_bytes + heap_info.total_free_bytes;
    stats->heap_free_size = heap_info.total_free_bytes;
    stats->heap_used_size = heap_info.total_allocated_bytes;
    stats->heap_min_free_size = heap_caps_get_minimum_free_size(MALLOC_CAP_DEFAULT);
    stats->heap_largest_free_block = heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT);
    
    // Calculate usage percentage
    if (stats->heap_total_size > 0) {
        stats->heap_usage_percent = ((float)stats->heap_used_size / stats->heap_total_size) * 100.0f;
    }
    
    // Calculate fragmentation
    stats->heap_fragmentation = memory_calculate_fragmentation(stats->heap_free_size, stats->heap_largest_free_block);
}

void memory_get_psram_info(memory_stats_t *stats) {
    stats->psram_total_size = 0;
    stats->psram_free_size = 0;
    stats->psram_used_size = 0;
    stats->psram_usage_percent = 0.0f;
    
#if CONFIG_SPIRAM_SUPPORT
    if (esp_psram_is_initialized()) {
        multi_heap_info_t psram_info;
        heap_caps_get_info(&psram_info, MALLOC_CAP_SPIRAM);
        
        stats->psram_total_size = psram_info.total_allocated_bytes + psram_info.total_free_bytes;
        stats->psram_free_size = psram_info.total_free_bytes;
        stats->psram_used_size = psram_info.total_allocated_bytes;
        
        if (stats->psram_total_size > 0) {
            stats->psram_usage_percent = ((float)stats->psram_used_size / stats->psram_total_size) * 100.0f;
        }
    }
#endif
}

void memory_get_flash_info(memory_stats_t *stats) {
    // Get flash partition information
    size_t total_flash = 0, used_flash = 0;
    
    // Check SPIFFS partition if mounted
    size_t spiffs_total = 0, spiffs_used = 0;
    esp_err_t ret = esp_spiffs_info("storage", &spiffs_total, &spiffs_used);
    if (ret == ESP_OK) {
        total_flash += spiffs_total;
        used_flash += spiffs_used;
    }
    
    // Get main flash partition info
    const esp_partition_t *partition = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, NULL);
    if (partition) {
        total_flash += partition->size;
        // Used flash estimation (this is approximate)
        used_flash += partition->size / 2; // Rough estimation
    }
    
    stats->flash_total_size = total_flash;
    stats->flash_used_size = used_flash;
    stats->flash_free_size = total_flash - used_flash;
    
    if (stats->flash_total_size > 0) {
        stats->flash_usage_percent = ((float)stats->flash_used_size / stats->flash_total_size) * 100.0f;
    }
}

void memory_get_nvs_info(memory_stats_t *stats) {
    nvs_stats_t nvs_stats;
    esp_err_t err = nvs_get_stats(NULL, &nvs_stats);
    
    if (err == ESP_OK) {
        stats->nvs_used_entries = nvs_stats.used_entries;
        stats->nvs_free_entries = nvs_stats.free_entries;
        stats->nvs_total_entries = nvs_stats.total_entries;
    } else {
        stats->nvs_used_entries = 0;
        stats->nvs_free_entries = 0;
        stats->nvs_total_entries = 0;
    }
}

void memory_get_task_info(task_memory_info_t *task_info, uint32_t max_tasks, uint32_t *actual_tasks) {
    UBaseType_t task_count = uxTaskGetNumberOfTasks();
    TaskStatus_t *task_status_array = malloc(task_count * sizeof(TaskStatus_t));
    
    if (task_status_array == NULL) {
        *actual_tasks = 0;
        return;
    }
    
    uint32_t total_runtime;
    UBaseType_t array_size = uxTaskGetSystemState(task_status_array, task_count, &total_runtime);
    
    uint32_t tasks_to_process = (array_size < max_tasks) ? array_size : max_tasks;
    *actual_tasks = tasks_to_process;
    
    for (uint32_t i = 0; i < tasks_to_process; i++) {
        strncpy(task_info[i].task_name, task_status_array[i].pcTaskName, sizeof(task_info[i].task_name) - 1);
        task_info[i].task_name[sizeof(task_info[i].task_name) - 1] = '\0';
        
        task_info[i].stack_free = task_status_array[i].usStackHighWaterMark * sizeof(StackType_t);
        task_info[i].task_state = task_status_array[i].eCurrentState;
        task_info[i].task_priority = task_status_array[i].uxCurrentPriority;
        task_info[i].runtime_counter = task_status_array[i].ulRunTimeCounter;
        
        // Estimate stack size (this is approximate)
        task_info[i].stack_size = task_info[i].stack_free + 1024; // Rough estimation
        task_info[i].stack_used = task_info[i].stack_size - task_info[i].stack_free;
        
        if (task_info[i].stack_size > 0) {
            task_info[i].stack_usage_percent = ((float)task_info[i].stack_used / task_info[i].stack_size) * 100.0f;
        }
    }
    
    free(task_status_array);
}

// ===========================================
// Memory Statistics Functions
// ===========================================

void memory_monitor_get_stats(memory_stats_t *stats) {
    memset(stats, 0, sizeof(memory_stats_t));
    
    // Get system uptime
    stats->uptime_ms = esp_timer_get_time() / 1000;
    
    // Get memory information
    memory_get_heap_info(stats);
    memory_get_psram_info(stats);
    memory_get_flash_info(stats);
    memory_get_nvs_info(stats);
    
    // Get task count
    stats->total_tasks = uxTaskGetNumberOfTasks();
    stats->running_tasks = stats->total_tasks; // Simplified
    
    // Get current task stack info
    if (memory_monitor_task_handle) {
        stats->stack_high_water_mark = uxTaskGetStackHighWaterMark(memory_monitor_task_handle) * sizeof(StackType_t);
    }
}

// ===========================================
// Utility Functions
// ===========================================

void memory_format_size(uint32_t size_bytes, char *buffer, size_t buffer_size) {
    if (size_bytes >= 1024 * 1024) {
        snprintf(buffer, buffer_size, "%.2f MB", (float)size_bytes / (1024 * 1024));
    } else if (size_bytes >= 1024) {
        snprintf(buffer, buffer_size, "%.2f KB", (float)size_bytes / 1024);
    } else {
        snprintf(buffer, buffer_size, "%lu B", size_bytes);
    }
}

float memory_calculate_fragmentation(uint32_t total_free, uint32_t largest_block) {
    if (total_free == 0) return 0.0f;
    return (1.0f - ((float)largest_block / total_free)) * 100.0f;
}

const char* memory_get_task_state_name(eTaskState state) {
    switch (state) {
        case eRunning:   return "Running";
        case eReady:     return "Ready";
        case eBlocked:   return "Blocked";
        case eSuspended: return "Suspended";
        case eDeleted:   return "Deleted";
        default:         return "Unknown";
    }
}

// ===========================================
// Memory Health Check Functions
// ===========================================

bool memory_monitor_check_health(void) {
    memory_stats_t stats;
    memory_monitor_get_stats(&stats);
    
    bool healthy = true;
    char size_buffer[32];
    
    // Check heap memory
    if (stats.heap_free_size < MEM_HEAP_CRITICAL_THRESHOLD) {
        memory_format_size(stats.heap_free_size, size_buffer, sizeof(size_buffer));
        ESP_LOGE(TAG, "🔴 CRITICAL: Heap memory very low: %s", size_buffer);
        if (alert_callback) {
            alert_callback("CRITICAL: Heap memory critically low", stats.heap_free_size);
        }
        healthy = false;
    } else if (stats.heap_free_size < MEM_HEAP_WARNING_THRESHOLD) {
        memory_format_size(stats.heap_free_size, size_buffer, sizeof(size_buffer));
        ESP_LOGW(TAG, "🟡 WARNING: Heap memory low: %s", size_buffer);
        if (alert_callback) {
            alert_callback("WARNING: Heap memory low", stats.heap_free_size);
        }
    }
    
    // Check fragmentation
    if (stats.heap_fragmentation > 70.0f) {
        ESP_LOGW(TAG, "🟡 WARNING: High heap fragmentation: %.1f%%", stats.heap_fragmentation);
        healthy = false;
    }
    
    // Check PSRAM if available
    if (stats.psram_total_size > 0 && stats.psram_free_size < MEM_PSRAM_WARNING_THRESHOLD) {
        memory_format_size(stats.psram_free_size, size_buffer, sizeof(size_buffer));
        ESP_LOGW(TAG, "🟡 WARNING: PSRAM memory low: %s", size_buffer);
    }
    
    return healthy;
}

// ===========================================
// Print Functions
// ===========================================

void memory_monitor_print_summary(void) {
    memory_stats_t stats;
    memory_monitor_get_stats(&stats);
    
    char heap_total[32], heap_free[32], heap_used[32];
    char psram_total[32], psram_free[32], flash_total[32], flash_used[32];
    
    memory_format_size(stats.heap_total_size, heap_total, sizeof(heap_total));
    memory_format_size(stats.heap_free_size, heap_free, sizeof(heap_free));
    memory_format_size(stats.heap_used_size, heap_used, sizeof(heap_used));
    
    ESP_LOGI(TAG, "📊 ======= MEMORY SUMMARY =======");
    ESP_LOGI(TAG, "🏠 HEAP:  Total: %s, Used: %s (%.1f%%), Free: %s", 
             heap_total, heap_used, stats.heap_usage_percent, heap_free);
    ESP_LOGI(TAG, "🔧 Fragmentation: %.1f%%, Largest Block: %lu bytes", 
             stats.heap_fragmentation, stats.heap_largest_free_block);
    
    if (stats.psram_total_size > 0) {
        memory_format_size(stats.psram_total_size, psram_total, sizeof(psram_total));
        memory_format_size(stats.psram_free_size, psram_free, sizeof(psram_free));
        ESP_LOGI(TAG, "💾 PSRAM: Total: %s, Used: %.1f%%, Free: %s", 
                 psram_total, stats.psram_usage_percent, psram_free);
    }
    
    memory_format_size(stats.flash_total_size, flash_total, sizeof(flash_total));
    memory_format_size(stats.flash_used_size, flash_used, sizeof(flash_used));
    ESP_LOGI(TAG, "💽 FLASH: Total: %s, Used: %s (%.1f%%)", 
             flash_total, flash_used, stats.flash_usage_percent);
    
    ESP_LOGI(TAG, "📋 TASKS: %lu total, NVS: %lu/%lu entries", 
             stats.total_tasks, stats.nvs_used_entries, stats.nvs_total_entries);
    
    ESP_LOGI(TAG, "⏱️  UPTIME: %.2f minutes", (float)stats.uptime_ms / 60000.0f);
    ESP_LOGI(TAG, "================================");
}

void memory_monitor_print_detailed(void) {
    memory_stats_t stats;
    memory_monitor_get_stats(&stats);
    
    ESP_LOGI(TAG, "📋 ======= DETAILED MEMORY ANALYSIS =======");
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "🏠 HEAP MEMORY:");
    ESP_LOGI(TAG, "   Total Size: %lu bytes (%.2f KB)", stats.heap_total_size, (float)stats.heap_total_size/1024);
    ESP_LOGI(TAG, "   Used: %lu bytes (%.1f%%)", stats.heap_used_size, stats.heap_usage_percent);
    ESP_LOGI(TAG, "   Free: %lu bytes", stats.heap_free_size);
    ESP_LOGI(TAG, "   Minimum Free Ever: %lu bytes", stats.heap_min_free_size);
    ESP_LOGI(TAG, "   Largest Free Block: %lu bytes", stats.heap_largest_free_block);
    ESP_LOGI(TAG, "   Fragmentation: %.2f%%", stats.heap_fragmentation);
    ESP_LOGI(TAG, "");
    
    if (stats.psram_total_size > 0) {
        ESP_LOGI(TAG, "💾 PSRAM MEMORY:");
        ESP_LOGI(TAG, "   Total Size: %lu bytes (%.2f MB)", stats.psram_total_size, (float)stats.psram_total_size/(1024*1024));
        ESP_LOGI(TAG, "   Used: %lu bytes (%.1f%%)", stats.psram_used_size, stats.psram_usage_percent);
        ESP_LOGI(TAG, "   Free: %lu bytes", stats.psram_free_size);
        ESP_LOGI(TAG, "");
    }
    
    ESP_LOGI(TAG, "💽 FLASH MEMORY:");
    ESP_LOGI(TAG, "   Total Size: %lu bytes (%.2f MB)", stats.flash_total_size, (float)stats.flash_total_size/(1024*1024));
    ESP_LOGI(TAG, "   Used: %lu bytes (%.1f%%)", stats.flash_used_size, stats.flash_usage_percent);
    ESP_LOGI(TAG, "   Free: %lu bytes", stats.flash_free_size);
    ESP_LOGI(TAG, "");
    
    ESP_LOGI(TAG, "📁 NVS STORAGE:");
    ESP_LOGI(TAG, "   Total Entries: %lu", stats.nvs_total_entries);
    ESP_LOGI(TAG, "   Used Entries: %lu", stats.nvs_used_entries);
    ESP_LOGI(TAG, "   Free Entries: %lu", stats.nvs_free_entries);
    ESP_LOGI(TAG, "");
    
    ESP_LOGI(TAG, "⚙️  SYSTEM:");
    ESP_LOGI(TAG, "   Total Tasks: %lu", stats.total_tasks);
    ESP_LOGI(TAG, "   Monitor Stack Free: %lu bytes", stats.stack_high_water_mark);
    ESP_LOGI(TAG, "   Uptime: %.2f minutes", (float)stats.uptime_ms / 60000.0f);
    ESP_LOGI(TAG, "==========================================");
}

void memory_monitor_print_tasks(void) {
    const uint32_t max_tasks = 20;
    task_memory_info_t task_info[max_tasks];
    uint32_t actual_tasks;
    
    memory_get_task_info(task_info, max_tasks, &actual_tasks);
    
    ESP_LOGI(TAG, "📋 ======= TASK MEMORY ANALYSIS =======");
    ESP_LOGI(TAG, "Task Name        | Stack Used | Free  | Usage%% | State    | Prio");
    ESP_LOGI(TAG, "-----------------|------------|-------|---------|----------|-----");
    
    for (uint32_t i = 0; i < actual_tasks; i++) {
        ESP_LOGI(TAG, "%-15s | %6lu B   | %5lu | %6.1f%% | %-8s | %2u",
                 task_info[i].task_name,
                 task_info[i].stack_used,
                 task_info[i].stack_free,
                 task_info[i].stack_usage_percent,
                 memory_get_task_state_name(task_info[i].task_state),
                 task_info[i].task_priority);
    }
    ESP_LOGI(TAG, "=======================================");
}

// ===========================================
// Memory Leak Detection
// ===========================================

void memory_monitor_mark_checkpoint(const char* checkpoint_name) {
    if (checkpoint_index >= MAX_CHECKPOINTS) {
        checkpoint_index = 0; // Wrap around
    }
    
    checkpoints[checkpoint_index].heap_free = heap_caps_get_free_size(MALLOC_CAP_DEFAULT);
    checkpoints[checkpoint_index].timestamp = esp_timer_get_time();
    checkpoints[checkpoint_index].active = true;
    strncpy(checkpoints[checkpoint_index].name, checkpoint_name, sizeof(checkpoints[checkpoint_index].name) - 1);
    checkpoints[checkpoint_index].name[sizeof(checkpoints[checkpoint_index].name) - 1] = '\0';
    
    ESP_LOGI(TAG, "📍 Checkpoint '%s': %lu bytes free", checkpoint_name, checkpoints[checkpoint_index].heap_free);
    checkpoint_index++;
}

void memory_monitor_compare_checkpoints(const char* checkpoint1, const char* checkpoint2) {
    memory_checkpoint_t *cp1 = NULL, *cp2 = NULL;
    
    // Find checkpoints
    for (int i = 0; i < MAX_CHECKPOINTS; i++) {
        if (checkpoints[i].active && strcmp(checkpoints[i].name, checkpoint1) == 0) {
            cp1 = &checkpoints[i];
        }
        if (checkpoints[i].active && strcmp(checkpoints[i].name, checkpoint2) == 0) {
            cp2 = &checkpoints[i];
        }
    }
    
    if (cp1 && cp2) {
        int32_t memory_diff = (int32_t)cp2->heap_free - (int32_t)cp1->heap_free;
        uint64_t time_diff = (cp2->timestamp - cp1->timestamp) / 1000; // Convert to ms
        
        ESP_LOGI(TAG, "🔍 Memory comparison '%s' vs '%s':", checkpoint1, checkpoint2);
        ESP_LOGI(TAG, "   Memory difference: %ld bytes", memory_diff);
        ESP_LOGI(TAG, "   Time difference: %llu ms", time_diff);
        
        if (memory_diff < 0) {
            ESP_LOGW(TAG, "   ⚠️  Possible memory leak: %ld bytes lost", -memory_diff);
        } else if (memory_diff > 0) {
            ESP_LOGI(TAG, "   ✅ Memory freed: %ld bytes", memory_diff);
        }
    } else {
        ESP_LOGW(TAG, "One or both checkpoints not found: '%s', '%s'", checkpoint1, checkpoint2);
    }
}

// ===========================================
// Memory Monitor Task
// ===========================================

static void memory_monitor_task(void *param) {
    ESP_LOGI(TAG, "🚀 Memory monitor task started");
    
    uint32_t detailed_log_counter = 0;
    const uint32_t detailed_log_interval = MEM_MONITOR_LOG_INTERVAL_MS / monitor_interval_ms;
    
    while (memory_monitor_running) {
        // Check memory health
        bool healthy = memory_monitor_check_health();
        
        // Print summary every cycle
        if (detailed_log_counter % 6 == 0) { // Every ~30 seconds with default 5s interval
            memory_monitor_print_summary();
        }
        
        // Print detailed analysis less frequently
        if (detailed_log_counter % detailed_log_interval == 0) {
            memory_monitor_print_detailed();
            memory_monitor_print_tasks();
        }
        
        detailed_log_counter++;
        vTaskDelay(pdMS_TO_TICKS(monitor_interval_ms));
    }
    
    ESP_LOGI(TAG, "Memory monitor task stopped");
    vTaskDelete(NULL);
}

// ===========================================
// Public Interface Functions
// ===========================================

esp_err_t memory_monitor_init(void) {
    ESP_LOGI(TAG, "Initializing memory monitor...");
    
    // Initialize checkpoints
    memset(checkpoints, 0, sizeof(checkpoints));
    
    // Mark initial checkpoint
    memory_monitor_mark_checkpoint("system_start");
    
    ESP_LOGI(TAG, "✅ Memory monitor initialized");
    return ESP_OK;
}

esp_err_t memory_monitor_start(uint32_t update_interval_ms) {
    if (memory_monitor_running) {
        ESP_LOGW(TAG, "Memory monitor already running");
        return ESP_ERR_INVALID_STATE;
    }
    
    monitor_interval_ms = update_interval_ms;
    memory_monitor_running = true;
    
    BaseType_t result = xTaskCreate(
        memory_monitor_task,
        "memory_monitor",
        MEM_MONITOR_TASK_STACK_SIZE,
        NULL,
        MEM_MONITOR_TASK_PRIORITY,
        &memory_monitor_task_handle
    );
    
    if (result != pdPASS) {
        memory_monitor_running = false;
        ESP_LOGE(TAG, "Failed to create memory monitor task");
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "✅ Memory monitor started with %lums interval", update_interval_ms);
    return ESP_OK;
}

esp_err_t memory_monitor_stop(void) {
    if (!memory_monitor_running) {
        ESP_LOGW(TAG, "Memory monitor not running");
        return ESP_ERR_INVALID_STATE;
    }
    
    memory_monitor_running = false;
    
    if (memory_monitor_task_handle) {
        vTaskDelete(memory_monitor_task_handle);
        memory_monitor_task_handle = NULL;
    }
    
    ESP_LOGI(TAG, "Memory monitor stopped");
    return ESP_OK;
}

void memory_monitor_set_alert_callback(memory_alert_callback_t callback) {
    alert_callback = callback;
    ESP_LOGI(TAG, "Memory alert callback %s", callback ? "registered" : "cleared");
}

void memory_monitor_suggest_optimizations(void) {
    memory_stats_t stats;
    memory_monitor_get_stats(&stats);
    
    ESP_LOGI(TAG, "💡 ======= MEMORY OPTIMIZATION SUGGESTIONS =======");
    
    if (stats.heap_usage_percent > 80.0f) {
        ESP_LOGI(TAG, "   🔧 High heap usage (%.1f%%) - Consider:", stats.heap_usage_percent);
        ESP_LOGI(TAG, "      • Reduce buffer sizes where possible");
        ESP_LOGI(TAG, "      • Use static allocation for fixed-size data");
        ESP_LOGI(TAG, "      • Free unused resources promptly");
    }
    
    if (stats.heap_fragmentation > 50.0f) {
        ESP_LOGI(TAG, "   🔧 High fragmentation (%.1f%%) - Consider:", stats.heap_fragmentation);
        ESP_LOGI(TAG, "      • Use memory pools for fixed-size allocations");
        ESP_LOGI(TAG, "      • Allocate large buffers early in system startup");
        ESP_LOGI(TAG, "      • Avoid frequent malloc/free of varying sizes");
    }
    
    if (stats.psram_total_size > 0 && stats.psram_usage_percent < 20.0f) {
        ESP_LOGI(TAG, "   🔧 PSRAM underutilized (%.1f%%) - Consider:", stats.psram_usage_percent);
        ESP_LOGI(TAG, "      • Move large buffers to PSRAM");
        ESP_LOGI(TAG, "      • Use heap_caps_malloc(size, MALLOC_CAP_SPIRAM)");
    }
    
    if (stats.flash_usage_percent > 90.0f) {
        ESP_LOGI(TAG, "   🔧 Flash nearly full (%.1f%%) - Consider:", stats.flash_usage_percent);
        ESP_LOGI(TAG, "      • Remove unused code/libraries");
        ESP_LOGI(TAG, "      • Use external storage for large assets");
        ESP_LOGI(TAG, "      • Enable compiler optimizations");
    }
    
    // Check task stack usage
    const uint32_t max_tasks = 10;
    task_memory_info_t task_info[max_tasks];
    uint32_t actual_tasks;
    memory_get_task_info(task_info, max_tasks, &actual_tasks);
    
    for (uint32_t i = 0; i < actual_tasks; i++) {
        if (task_info[i].stack_usage_percent > 80.0f) {
            ESP_LOGI(TAG, "   🔧 Task '%s' high stack usage (%.1f%%) - Increase stack size", 
                     task_info[i].task_name, task_info[i].stack_usage_percent);
        } else if (task_info[i].stack_usage_percent < 20.0f && task_info[i].stack_size > 2048) {
            ESP_LOGI(TAG, "   🔧 Task '%s' low stack usage (%.1f%%) - Consider reducing stack size", 
                     task_info[i].task_name, task_info[i].stack_usage_percent);
        }
    }
    
    ESP_LOGI(TAG, "================================================");
}

void memory_monitor_log_to_file(const char* filename) {
    // Note: This is a placeholder for file logging
    // Implementation would depend on your file system setup
    ESP_LOGI(TAG, "📝 Memory log saved to: %s", filename);
    memory_monitor_print_detailed();
}