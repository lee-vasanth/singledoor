#ifndef MEMORY_MONITOR_H
#define MEMORY_MONITOR_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#ifdef __cplusplus
extern "C" {
#endif

// Memory monitoring configuration
#define MEM_MONITOR_TASK_STACK_SIZE     4096
#define MEM_MONITOR_TASK_PRIORITY       2
#define MEM_MONITOR_UPDATE_INTERVAL_MS  5000  // 5 seconds default
#define MEM_MONITOR_LOG_INTERVAL_MS     30000 // 30 seconds detailed logging

// Memory thresholds for warnings (in bytes)
#define MEM_HEAP_WARNING_THRESHOLD      20480  // 20KB
#define MEM_HEAP_CRITICAL_THRESHOLD     10240  // 10KB
#define MEM_STACK_WARNING_THRESHOLD     512    // 512 bytes
#define MEM_PSRAM_WARNING_THRESHOLD     51200  // 50KB (if PSRAM available)

// Memory statistics structure
typedef struct {
    // Heap Memory
    uint32_t heap_total_size;
    uint32_t heap_free_size;
    uint32_t heap_used_size;
    uint32_t heap_min_free_size;
    uint32_t heap_largest_free_block;
    
    // Stack Memory (for monitoring task)
    uint32_t stack_high_water_mark;
    
    // PSRAM (if available)
    uint32_t psram_total_size;
    uint32_t psram_free_size;
    uint32_t psram_used_size;
    
    // Flash Memory
    uint32_t flash_total_size;
    uint32_t flash_free_size;
    uint32_t flash_used_size;
    
    // NVS Memory
    uint32_t nvs_used_entries;
    uint32_t nvs_free_entries;
    uint32_t nvs_total_entries;
    
    // Task Information
    uint32_t total_tasks;
    uint32_t running_tasks;
    
    // Memory fragmentation percentage
    float heap_fragmentation;
    
    // System uptime
    uint64_t uptime_ms;
    
    // Memory usage percentages
    float heap_usage_percent;
    float psram_usage_percent;
    float flash_usage_percent;
    
} memory_stats_t;

// Task monitoring structure
typedef struct {
    char task_name[16];
    uint32_t stack_size;
    uint32_t stack_free;
    uint32_t stack_used;
    float stack_usage_percent;
    eTaskState task_state;
    UBaseType_t task_priority;
    uint32_t runtime_counter;
} task_memory_info_t;

// Memory monitoring functions
esp_err_t memory_monitor_init(void);
esp_err_t memory_monitor_start(uint32_t update_interval_ms);
esp_err_t memory_monitor_stop(void);
void memory_monitor_get_stats(memory_stats_t *stats);
void memory_monitor_print_summary(void);
void memory_monitor_print_detailed(void);
void memory_monitor_print_tasks(void);
bool memory_monitor_check_health(void);
void memory_monitor_log_to_file(const char* filename);

// Individual memory component functions
void memory_get_heap_info(memory_stats_t *stats);
void memory_get_psram_info(memory_stats_t *stats);
void memory_get_flash_info(memory_stats_t *stats);
void memory_get_nvs_info(memory_stats_t *stats);
void memory_get_task_info(task_memory_info_t *task_info, uint32_t max_tasks, uint32_t *actual_tasks);

// Utility functions
const char* memory_get_task_state_name(eTaskState state);
void memory_format_size(uint32_t size_bytes, char *buffer, size_t buffer_size);
float memory_calculate_fragmentation(uint32_t total_free, uint32_t largest_block);

// Memory leak detection
void memory_monitor_mark_checkpoint(const char* checkpoint_name);
void memory_monitor_compare_checkpoints(const char* checkpoint1, const char* checkpoint2);

// Critical memory alerts
typedef void (*memory_alert_callback_t)(const char* alert_message, uint32_t free_memory);
void memory_monitor_set_alert_callback(memory_alert_callback_t callback);

// Memory optimization suggestions
void memory_monitor_suggest_optimizations(void);

#ifdef __cplusplus
}
#endif

#endif // MEMORY_MONITOR_H