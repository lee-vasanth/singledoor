#include "log.h"
#include "ethernet_manager.h"
#include "freertos/queue.h"
#include "mqtt_manager.h"
#include "wifi_manager.h"
#include "access.h"  // For access_get_communication_mode()
#include "ethernet_manager.h"
// Add this include at top of log.c:
#include "mqtt_manager.h"
static const char *LOG_TAG = "SPIFFS_LOG";
#define log "http://127.0.0.1/flows/trigger/097070d5-b64a-481b-84da-f9f9ed1dc81"
static QueueHandle_t log_queue = NULL;
static bool queue_initialized = false;
esp_err_t init_spiffs_logging(void) {
    ESP_LOGI(LOG_TAG, "Initializing SPIFFS for logging");

    esp_vfs_spiffs_conf_t conf = {
        .base_path = "/spiffs",
        .partition_label = NULL,
        .max_files = 5,
        .format_if_mount_failed = true
    };

    esp_err_t ret = esp_vfs_spiffs_register(&conf);
    if (ret != ESP_OK) {
        ESP_LOGE(LOG_TAG, "Failed to initialize SPIFFS (%s)", esp_err_to_name(ret));
        return ret;
    }

    // Check if log file exists, create header if new
    FILE* f = fopen(LOG_FILE_PATH, "r");
    if (f == NULL) {
        f = fopen(LOG_FILE_PATH, "w");
        if (f != NULL) {
            fprintf(f, "Date,Time,Status,Name,UserID,RFID\n");
            fclose(f);
            ESP_LOGI(LOG_TAG, "Created new log file with header");
        }
    } else {
        fclose(f);
    }

    ESP_LOGI(LOG_TAG, "SPIFFS logging initialized successfully");
    return ESP_OK;
}
esp_err_t init_log_queue(void) {
    if (queue_initialized) return ESP_OK;
    
    log_queue = xQueueCreate(LOG_QUEUE_SIZE, sizeof(queued_log_t));
    if (log_queue == NULL) {
        ESP_LOGE(LOG_TAG, "Failed to create log queue");
        return ESP_FAIL;
    }
    
    queue_initialized = true;
    ESP_LOGI(LOG_TAG, "Log queue initialized");
    return ESP_OK;
}

// Queue log entry (replaces immediate network send)
esp_err_t queue_access_log(const char* name, const char* rfid, const char* user_id, const char* status) {
    if (!queue_initialized) {
        esp_err_t init_result = init_log_queue();
        if (init_result != ESP_OK) {
            ESP_LOGE(LOG_TAG, "Failed to initialize log queue");
            return init_result;
        }
    }
    
    if (log_queue == NULL) {
        ESP_LOGE(LOG_TAG, "Log queue is NULL");
        return ESP_FAIL;
    }
    
    queued_log_t log_entry = {0}; // Zero initialize
    
    // Copy data safely with bounds checking
    if (name) {
        strncpy(log_entry.name, name, sizeof(log_entry.name) - 1);
    } else {
        strcpy(log_entry.name, "Unknown");
    }
    
    if (rfid) {
        strncpy(log_entry.rfid, rfid, sizeof(log_entry.rfid) - 1);
    } else {
        strcpy(log_entry.rfid, "N/A");
    }
    
    if (user_id) {
        strncpy(log_entry.user_id, user_id, sizeof(log_entry.user_id) - 1);
    } else {
        strcpy(log_entry.user_id, "N/A");
    }
    
    if (status) {
        strncpy(log_entry.status, status, sizeof(log_entry.status) - 1);
    } else {
        strcpy(log_entry.status, "UNK");
    }
    
    time(&log_entry.timestamp);
    
    // Add to queue with timeout
    if (xQueueSend(log_queue, &log_entry, pdMS_TO_TICKS(100)) != pdTRUE) {
        ESP_LOGW(LOG_TAG, "Log queue full or timeout, dropping entry");
        return ESP_FAIL;
    }
    
    ESP_LOGI(LOG_TAG, "Queued log: %s - %s", log_entry.status, log_entry.name);
    return ESP_OK;
}

// Process queued logs (send to network)
void process_log_queue(void) {
    if (!queue_initialized || log_queue == NULL) {
        return;
    }
    
    // Check network connectivity first
    bool can_send =  wifi_is_connected() || ethernet_is_connected();
    if (!can_send) {
        return;
    }
    
    queued_log_t log_entry;
    int processed_count = 0;
    const int max_process = 10; // Limit processing to prevent watchdog issues
    
    // Process queued logs with safety limits
    while (processed_count < max_process && 
           xQueueReceive(log_queue, &log_entry, pdMS_TO_TICKS(10)) == pdTRUE) {
        
        // Convert timestamp to string format safely
        struct tm timeinfo;
        if (log_entry.timestamp > 0) {
            localtime_r(&log_entry.timestamp, &timeinfo);
        } else {
            time_t now;
            time(&now);
            localtime_r(&now, &timeinfo);
        }
        
        // Use stack allocation instead of large buffer
       // REPLACE the JSON creation section with this:
char json_data[300]; // Increased size for flat JSON
// Create flat JSON with length validation
int len = snprintf(json_data, sizeof(json_data),
    "{"

            "\"name\":\"%s\",\n"
            "\"rfid\":\"%s\",\n"
            "\"user_id\":\"%s\",\n"
            "\"status\":\"%s\",\n"
            "\"timestamp\":\"%04d-%02d-%02d %02d:%02d:%02d\",\n"
            "\"device_id\":\"ESP32P4_FINGER\",\n"
            "\"location\":\"Entrance\",\n"
            "\"is_duplicate\":false,\n"
            "\"device_ip\":\"%s\",\n"
            "\"connection_type\":\"%s\"\n"
    "}",
    log_entry.name,
    log_entry.rfid,
    log_entry.user_id,
    log_entry.status,
    timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
    timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec,
    get_current_device_ip(),
    ethernet_is_connected() ? "Ethernet" : "WiFi"
);

// Validate JSON length
if (len >= sizeof(json_data)) {
    ESP_LOGW(LOG_TAG, "JSON too large, skipping log entry");
    processed_count++;
    continue;
}
        
        // Send via available network - always using local MQTT
        bool sent = false;
        
        if (ethernet_is_connected()) {
            sent = (mqtt_publish_post_call_with_info_ethernet(log, json_data, false) == ESP_OK);
        } else if (wifi_is_connected()) {
            sent = (mqtt_publish_post_call_with_info(log, json_data, false) == ESP_OK);
        }
        if (sent) {
            ESP_LOGI(LOG_TAG, "Sent queued log: %s - %s", log_entry.status, log_entry.name);
            processed_count++;
        } else {
            ESP_LOGW(LOG_TAG, "Failed to send log, re-queuing");
            // Re-queue if send failed
            if (xQueueSendToFront(log_queue, &log_entry, 0) != pdTRUE) {
                ESP_LOGE(LOG_TAG, "Failed to re-queue log entry");
            }
            break; // Stop processing to avoid infinite loop
        }
    }
    
    if (processed_count > 0) {
        ESP_LOGI(LOG_TAG, "Processed %d queued logs", processed_count);
    }
}
// Add this function to log.c
static const char* get_current_device_ip(void) {
    static char ip_str[16] = "0.0.0.0";
    esp_netif_ip_info_t ip_info;
    
    if (ethernet_is_connected()) {
        esp_netif_t *eth_netif = ethernet_get_netif();
        if (eth_netif && esp_netif_get_ip_info(eth_netif, &ip_info) == ESP_OK) {
            snprintf(ip_str, sizeof(ip_str), IPSTR, IP2STR(&ip_info.ip));
        }
    } else if (wifi_is_connected()) {
        if (esp_netif_get_ip_info(esp_netif_get_handle_from_ifkey("WIFI_STA_DEF"), &ip_info) == ESP_OK) {
            snprintf(ip_str, sizeof(ip_str), IPSTR, IP2STR(&ip_info.ip));
        }
    }
    return ip_str;
}
void add_access_log(const char* name, const char* rfid, const char* user_id, const char* status) {
    // Keep existing SPIFFS logging
    FILE* f = fopen(LOG_FILE_PATH, "a");
    if (f == NULL) {
        ESP_LOGE(LOG_TAG, "Failed to open log file for writing");
        return;
    }

    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);

    char date_str[12];
    char time_str[20];
    strftime(date_str, sizeof(date_str), "%d/%m/%Y", &timeinfo);
    strftime(time_str, sizeof(time_str), "%H:%M:%S", &timeinfo);

    fprintf(f, "%s,%s,%s,%s,%s,%s\n", 
            date_str, time_str, status, 
            name ? name : "Unknown",
            user_id ? user_id : "N/A", 
            rfid ? rfid : "N/A");
    
    fclose(f);
    ESP_LOGI(LOG_TAG, "=== adding to queue ===");
    // Add to queue for network transmission
    queue_access_log(name, rfid, user_id, status);
    
    ESP_LOGI(LOG_TAG, "Log added: %s - %s %s", status, name ? name : "Unknown", time_str);
}

void display_logs(void) {
    FILE* f = fopen(LOG_FILE_PATH, "r");
    if (f == NULL) {
        ESP_LOGW(LOG_TAG, "No log file found");
        return;
    }

    ESP_LOGI(LOG_TAG, "=== ACCESS LOGS ===");
    char line[MAX_LOG_LINE];
    while (fgets(line, sizeof(line), f)) {
        // Remove newline
        line[strcspn(line, "\n")] = 0;
        ESP_LOGI(LOG_TAG, "%s", line);
    }
    
    fclose(f);
    ESP_LOGI(LOG_TAG, "=== END LOGS ===");
}

void cleanup_spiffs_logging(void) {
    esp_vfs_spiffs_unregister(NULL);
    ESP_LOGI(LOG_TAG, "SPIFFS logging cleaned up");
}