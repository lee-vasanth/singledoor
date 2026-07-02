#include "finger.h"
#include "gui.h"
#include "log.h"
#include "esp_sntp.h"
#include "time.h"
#include "sys/time.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_log.h"
#include "device_protocol.h"
#include "peripheral.h"
#include "nvs_flash.h"
#include "mqtt_manager.h"
#include "wifi_manager.h"
// Global variables
bool enrollment_in_progress = false;
uint16_t current_enrollment_finger_id = 0;
// extern bool fingerprint_interrupt_triggered;
extern TaskHandle_t flow_start_task_handle;
// External audio data
// extern const uint8_t music_pcm_start[] asm("_binary_welcome_pcm_start");
// extern const uint8_t music_pcm_end[]   asm("_binary_welcome_pcm_end");

// SNTP state tracking
static bool sntp_initialized = false;
  bool time_synchronized = false;

// Screen cleanup queue
static QueueHandle_t screen_delete_queue;


// Structure to send to the cleanup task
typedef struct {
    lv_obj_t *screen_to_delete;
    const char *screen_name; // Optional debug
} screen_delete_event_t;

// Function declarations
void init(void);
void fingerprint_task(void *pvParameters);
extern uint8_t get_current_timezone(void);
void wait_for_time_sync_safe(void);
void set_timezone_from_settings(void);
void initialize_sntp_safe(void);
void init_time_system(void);
static void time_sync_task(void *param);
void fingerprint_task_modified(void *pvParameters);
void fingerprint_enrollment_task(void *pvParameters);
void log_sender_task(void* pvParameters);
static void screen_cleanup_task(void *arg);
void ui_cleanup_task_init(void);

// ===========================================
// Fingerprint Functions
// ===========================================

void init(void)
{
    const uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_POSEDGE;
    io_conf.pin_bit_mask = (1ULL << INT_PIN);
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pull_up_en = 0;
    io_conf.pull_down_en = 1;
    gpio_config(&io_conf);
    
    // Add glitch filter (hardware filtering)
    gpio_set_intr_type(INT_PIN, GPIO_INTR_POSEDGE);
    
    gpio_install_isr_service(0);
    gpio_isr_handler_add(INT_PIN, fingerprint_isr_handler, NULL);
    
    int init_level = gpio_get_level(INT_PIN);
    ESP_LOGI("FINGERPRINT", "Initial interrupt pin state: %s", init_level ? "HIGH" : "LOW");
    
    uart_driver_install(UART_NUM_1, RX_BUF_SIZE * 2, 0, 0, NULL, 0);
    uart_param_config(UART_NUM_1, &uart_config);
    uart_set_pin(UART_NUM_1, TXD_PIN, RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    ESP_LOGI("FINGERPRINT", "Fingerprint sensor interrupt initialized on GPIO %d", INT_PIN);
}

void fingerprint_task_modified(void *pvParameters) {
    const char *FP_TASK_TAG = "FINGERPRINT_TASK";
    esp_log_level_set(FP_TASK_TAG, ESP_LOG_INFO);
    init();
    
    while (1) {
        // Only process interrupts if not in enrollment mode
        if (!enrollment_in_progress && fingerprint_interrupt_triggered) {
            ESP_LOGI(FP_TASK_TAG, "Interrupt triggered - starting fingerprint processing");
            
            // Reset the flag
            fingerprint_interrupt_triggered = false;
            
             lv_obj_t *current_screen = lv_scr_act();
            if (current_screen != NULL && current_screen == ui_Screen2) {
                // Handle fingerprint event ONLY if we're on screen2
                ESP_LOGI(FP_TASK_TAG, "Fingerprint interrupt on screen2");
                
                capture_and_identify_finger();
            } else {
                ESP_LOGI(FP_TASK_TAG, "Fingerprint interrupt ignored (not on screen2)");
            }
            
            // Process the fingerprint for identification
          
            
            // Short delay after processing
            vTaskDelay(500 / portTICK_PERIOD_MS);
        } 
        else if (!enrollment_in_progress) {
            // If running in polling mode or checking periodically
            static uint32_t last_poll_time = 0;
            uint32_t current_time = xTaskGetTickCount() * portTICK_PERIOD_MS;
            
            // Poll every 5 seconds if no interrupt and not enrolling
            if (current_time - last_poll_time > 5000) {
                last_poll_time = current_time;
                // Process the fingerprint for identification
                // capture_and_identify_finger(); // Uncomment if needed
            }
            
            // Short delay to prevent busy waiting
            vTaskDelay(100 / portTICK_PERIOD_MS);
        } else {
            // During enrollment, just wait
            vTaskDelay(500 / portTICK_PERIOD_MS);
        }
    }
}

void fingerprint_enrollment_task(void *pvParameters) {
    uint16_t finger_id = (uint16_t)(uintptr_t)pvParameters;
    ESP_LOGI("ENROLLMENT", "Starting enrollment for finger ID: %d", finger_id);
    
    // Disable interrupt during enrollment
    fingerprint_interrupt_triggered = false;
    
    // Start the enrollment process
    esp_err_t result = process_fingerprint_sequence(finger_id);
    
    if (result == ESP_OK) {
        ESP_LOGI("ENROLLMENT", "Enrollment completed successfully - capturing template...");
        
        // Update progress to complete
        lv_async_call(update_enrollment_progress, (void*)5);
        
        // CRITICAL: Capture and store the fingerprint template
        esp_err_t template_result = store_and_upload_template(finger_id);
        
        if (template_result == ESP_OK) {
            ESP_LOGI("ENROLLMENT", "✅ Template captured successfully (%d bytes)", template_size);
            
            // Update the user data with the template using async call
            lv_async_call(update_user_template_async, (void*)(uintptr_t)finger_id);
            
        } else {
            ESP_LOGW("ENROLLMENT", "⚠️ Failed to capture template, but enrollment completed");
        }
        
        // Wait a moment to show completion and template capture
        vTaskDelay(pdMS_TO_TICKS(500));
        
        // Navigate to Screen5 using LVGL async call
        lv_async_call(navigate_to_screen5_callback, NULL);
        
        
    } else {
        ESP_LOGE("ENROLLMENT", "❌ Enrollment failed");
        // Reset progress on failure
        lv_async_call(update_enrollment_progress, (void*)5);
        lv_screen_load_anim(ui_Screen3, LV_SCR_LOAD_ANIM_FADE_IN, 300, 0, false);
    }
    
    // Re-enable interrupt after enrollment
    fingerprint_interrupt_triggered = false; // Clear any pending interrupts
    enrollment_in_progress = false;
    
    // Delete this task
    vTaskDelete(NULL);
}


// Add these includes at the top of your file
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"

// Global variables for NTP task
// static bool sntp_initialized = false;
// static bool time_synchronized = false;
  TaskHandle_t ntp_task_handle = NULL;
  bool network_connected = false;

// Function declarations
static void ntp_sync_task(void *param);
static bool is_network_available(void);
static void sync_time_with_ntp(void);
static void set_indian_timezone(void);
static void confirm_current_time(void);
// static void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);

// ===========================================
// Network Detection Functions
// ===========================================

static bool is_network_available(void) {
    esp_netif_t *netif = NULL;
    esp_netif_ip_info_t ip_info;
    
    // Check WiFi connection
    netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (netif != NULL) {
        if (esp_netif_get_ip_info(netif, &ip_info) == ESP_OK) {
            if (ip_info.ip.addr != 0) {
                ESP_LOGI("NTP", "WiFi connected, IP: " IPSTR, IP2STR(&ip_info.ip));
                return true;
            }
        }
    }
    
    // Check Ethernet connection
    netif = esp_netif_get_handle_from_ifkey("ETH_DEF");
    if (netif != NULL) {
        if (esp_netif_get_ip_info(netif, &ip_info) == ESP_OK) {
            if (ip_info.ip.addr != 0) {
                ESP_LOGI("NTP", "Ethernet connected, IP: " IPSTR, IP2STR(&ip_info.ip));
                return true;
            }
        }
    }
    
    return false;
}

// ===========================================
// WiFi Event Handler for Network Status
// ===========================================

static void ntp_wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT) {
        switch (event_id) {
            case WIFI_EVENT_STA_CONNECTED:
                ESP_LOGI("NTP", "WiFi connected - waiting for IP...");
                break;
            case WIFI_EVENT_STA_DISCONNECTED:
                ESP_LOGI("NTP", "WiFi disconnected");
                network_connected = false;
                time_synchronized = false;
                break;
        }
    } else if (event_base == IP_EVENT) {
        switch (event_id) {
            case IP_EVENT_STA_GOT_IP:
                ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
                ESP_LOGI("NTP", "🌐 Got IP address: " IPSTR, IP2STR(&event->ip_info.ip));
                network_connected = true;
                // Immediately notify NTP task that network is available
                if (ntp_task_handle != NULL) {
                    ESP_LOGI("NTP", "🔔 Notifying NTP task - network ready");
                    xTaskNotifyGive(ntp_task_handle);
                }
                break;
            case IP_EVENT_ETH_GOT_IP:
                ip_event_got_ip_t* eth_event = (ip_event_got_ip_t*) event_data;
                ESP_LOGI("NTP", "🌐 Got Ethernet IP: " IPSTR, IP2STR(&eth_event->ip_info.ip));
                network_connected = true;
                // Immediately notify NTP task that network is available
                if (ntp_task_handle != NULL) {
                    ESP_LOGI("NTP", "🔔 Notifying NTP task - ethernet ready");
                    xTaskNotifyGive(ntp_task_handle);
                }
                break;
        }
    }
}

// ===========================================
// Time Synchronization Functions
// ===========================================

static void set_indian_timezone(void) {
    // Set Indian Standard Time (IST) - UTC+5:30
    // This sets the timezone environment variable that will be used for time conversion
    setenv("TZ", "IST-5:30", 1);
    tzset(); // Apply the timezone setting
    ESP_LOGI("NTP", "✅ Timezone set to Indian Standard Time (UTC+5:30)");
    
    // Log timezone information
    ESP_LOGI("NTP", "📍 Timezone name: %s", tzname[0]);
    ESP_LOGI("NTP", "🌍 UTC offset: %ld seconds (%s%.1f hours)",19800, "+", 5.5);
}

static void sync_time_with_ntp(void) {
    if (!network_connected) {
        ESP_LOGW("NTP", "❌ Network not available, skipping NTP sync");
        return;
    }

    ESP_LOGI("NTP", "🔄 Starting NTP synchronization (UTC time from servers)...");

    if (!sntp_initialized) {
        ESP_LOGI("NTP", "🔧 Initializing SNTP for UTC time sync...");
        
        // Stop any existing SNTP first
        if (sntp_initialized) {
            esp_sntp_stop();
        }
        
        // Set operating mode
        esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
        
        // Use reliable global NTP servers (they provide UTC time)
        esp_sntp_setservername(0, "pool.ntp.org");           // Global primary
        esp_sntp_setservername(1, "time.google.com");        // Google NTP
        esp_sntp_setservername(2, "time.cloudflare.com");    // Cloudflare NTP  
        esp_sntp_setservername(3, "time.nist.gov");          // NIST official
        
        // Set sync mode for immediate synchronization
        sntp_set_sync_mode(SNTP_SYNC_MODE_IMMED);
        
        // Set sync interval (every 1 hour for accuracy)
        esp_sntp_set_sync_interval(60 * 60 * 1000); // 1 hour in ms
        
        // Initialize SNTP
        esp_sntp_init();
        sntp_initialized = true;
        
        ESP_LOGI("NTP", "✅ SNTP initialized with global UTC servers");
        
        // Give SNTP some time to start
        vTaskDelay(pdMS_TO_TICKS(2000));
    } else {
        ESP_LOGI("NTP", "♻️ SNTP already initialized, requesting fresh UTC sync...");
        // Force a sync request
        sntp_restart();
        vTaskDelay(pdMS_TO_TICKS(1000));
    }

    ESP_LOGI("NTP", "⏳ Waiting for UTC time synchronization...");
    
    time_t now = 0;
    struct tm utc_timeinfo = { 0 };
    struct tm local_timeinfo = { 0 };
    int retry = 0;
    const int max_retries = 30; // Increased for better reliability
    
    // Show current time before sync attempt (in UTC)
    time(&now);
    gmtime_r(&now, &utc_timeinfo);  // UTC time
    localtime_r(&now, &local_timeinfo); // Local time with current timezone
    
    char utc_before[64], local_before[64];
    strftime(utc_before, sizeof(utc_before), "%Y-%m-%d %H:%M:%S UTC", &utc_timeinfo);
    strftime(local_before, sizeof(local_before), "%Y-%m-%d %H:%M:%S", &local_timeinfo);
    ESP_LOGI("NTP", "🕐 UTC before sync: %s", utc_before);
    ESP_LOGI("NTP", "🕐 Local before sync: %s (current timezone)", local_before);
    
    // Wait for time synchronization - check if we get a reasonable UTC year
    while (utc_timeinfo.tm_year < (2024 - 1900) && retry < max_retries) {
        if (retry % 5 == 0) { // Log every 5th attempt
            ESP_LOGI("NTP", "⌛ Waiting for UTC sync... attempt %d/%d", retry + 1, max_retries);
        }
        
        vTaskDelay(pdMS_TO_TICKS(1000)); // Check every second
        time(&now);
        gmtime_r(&now, &utc_timeinfo);  // Get UTC time
        retry++;
    }
    
    // Final time check after sync attempts
    time(&now);
    gmtime_r(&now, &utc_timeinfo);
    
    // Check if we got valid UTC time (year 2024 or later)
    if (utc_timeinfo.tm_year >= (2024 - 1900) && utc_timeinfo.tm_year <= (2030 - 1900)) {
        time_synchronized = true;
        ESP_LOGI("NTP", "🎉 UTC time synchronized successfully after %d attempts!", retry);
        
        // Now apply Indian timezone to convert UTC to IST
        ESP_LOGI("NTP", "🔄 Converting UTC to Indian Standard Time...");
        set_indian_timezone();
        
        // Get the converted local time (now in IST)
        localtime_r(&now, &local_timeinfo);
        
        char utc_after[64], ist_after[64];
        strftime(utc_after, sizeof(utc_after), "%Y-%m-%d %H:%M:%S UTC", &utc_timeinfo);
        strftime(ist_after, sizeof(ist_after), "%Y-%m-%d %H:%M:%S IST", &local_timeinfo);
        
        ESP_LOGI("NTP", "🌍 Synchronized UTC time: %s", utc_after);
        ESP_LOGI("NTP", "🇮🇳 Converted IST time: %s", ist_after);
        
        // Verify the conversion is correct (IST should be UTC+5:30)
        time_t utc_seconds = mktime(&utc_timeinfo);// Adjust for local timezone offset
        time_t ist_seconds = mktime(&local_timeinfo);
        long offset_seconds = ist_seconds - utc_seconds;
        
        ESP_LOGI("NTP", "🔍 UTC to IST offset: %ld seconds (expected: 19800)", offset_seconds);
        
        // Confirm the final time
        confirm_current_time();
        
    } else {
        ESP_LOGW("NTP", "⚠️ UTC synchronization failed after %d retries", max_retries);
        ESP_LOGW("NTP", "📅 Received year: %d (expected >= 2024)", utc_timeinfo.tm_year + 1900);
        
        // Set Indian timezone anyway for consistency
        set_indian_timezone();
        
        // Set a reasonable UTC time, then let timezone conversion handle IST
        ESP_LOGI("NTP", "🔄 Setting fallback UTC time...");
        
        // Current approximate UTC time (IST 10:58 AM = UTC 05:28 AM)
        struct tm fallback_utc = {0};
        fallback_utc.tm_year = 2024 - 1900;
        fallback_utc.tm_mon = 11;  // December
        fallback_utc.tm_mday = 12; 
        fallback_utc.tm_hour = 5;  // 5 AM UTC (10:30 AM IST approximately)
        fallback_utc.tm_min = 28;  // 28 minutes UTC (10:58 AM IST)
        fallback_utc.tm_sec = 0;
        
        time_t fallback_utc_timestamp = mktime(&fallback_utc) - (5*3600 + 30*60);// UTC timestamp
        struct timeval tv = { .tv_sec = fallback_utc_timestamp, .tv_usec = 0 };
        settimeofday(&tv, NULL);
        
        ESP_LOGI("NTP", "🔄 Set fallback UTC time, converting to IST...");
        confirm_current_time();
        
        // Don't mark as synchronized since we used fallback
        time_synchronized = false;
    }
}

static void confirm_current_time(void) {
    time_t now;
    struct tm timeinfo;
    char time_string[100];
    
    // Get current time
    time(&now);
    localtime_r(&now, &timeinfo);
    
    // Format time string
    strftime(time_string, sizeof(time_string), "%A, %B %d, %Y at %I:%M:%S %p IST", &timeinfo);
    
    ESP_LOGI("NTP", "🕒 Current Time: %s", time_string);
    
    // Also log in different formats for verification
    strftime(time_string, sizeof(time_string), "%Y-%m-%d %H:%M:%S", &timeinfo);
    ESP_LOGI("NTP", "📅 ISO Format: %s (IST)", time_string);
    
    // Log timezone info
    ESP_LOGI("NTP", "⏰ Timezone: %s", tzname[0]);
    ESP_LOGI("NTP", "🌏 System UTC offset: +19800 seconds (+5.5 hours)");
}

// ===========================================
// Main NTP Task
// ===========================================

static void ntp_sync_task(void *param) {
    ESP_LOGI("NTP", "🚀 NTP synchronization task started");
    
    // Try to register event handlers (ignore if already registered)
    esp_err_t wifi_result = esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &ntp_wifi_event_handler, NULL);
    esp_err_t ip_result = esp_event_handler_register(IP_EVENT, ESP_EVENT_ANY_ID, &ntp_wifi_event_handler, NULL);
    
    if (wifi_result == ESP_OK && ip_result == ESP_OK) {
        ESP_LOGI("NTP", "✅ Event handlers registered successfully");
    } else {
        ESP_LOGW("NTP", "⚠️ Event handlers may already be registered (continuing anyway)");
    }
    
    // Set Indian timezone immediately
    set_indian_timezone();
    
    // Wait a moment for system to stabilize
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    uint32_t loop_count = 0;
    
    while (1) {
        loop_count++;
        ESP_LOGI("NTP", "📡 Loop %lu: Checking network status...", loop_count);
        
        bool network_available = is_network_available();
        
        if (network_available && !time_synchronized) {
            ESP_LOGI("NTP", "🌐 Network detected, attempting time synchronization...");
            network_connected = true;
            
            // Add a small delay to ensure network is fully ready
            vTaskDelay(pdMS_TO_TICKS(2000));
            
            sync_time_with_ntp();
            
            if (time_synchronized) {
                ESP_LOGI("NTP", "✅ Time synchronized successfully! Switching to maintenance mode");
                // Play success sound or update UI if needed
            } else {
                ESP_LOGW("NTP", "⚠️ Time sync failed, will retry in next cycle");
            }
            // flow_start();
        } 
        else if (!network_available) {
            if (network_connected) {
                ESP_LOGW("NTP", "❌ Network disconnected");
                network_connected = false;
                time_synchronized = false;
            } else {
                ESP_LOGD("NTP", "🔍 No network connection found (loop %lu)", loop_count);
            }
        }
        else if (time_synchronized) {
            // Periodic re-sync every hour when connected
            static uint32_t last_sync_time = 0;
            uint32_t current_time = xTaskGetTickCount() * portTICK_PERIOD_MS / 1000;
            
            if (current_time - last_sync_time > 3600) { // 1 hour
                ESP_LOGI("NTP", "🔄 Performing hourly time re-sync");
                sync_time_with_ntp();
                last_sync_time = current_time;
                confirm_current_time();
            } else {
                ESP_LOGD("NTP", "⏰ Time is synced, next check in %lu seconds", 
                         3600 - (current_time - last_sync_time));
            }
        }
        
        // Determine wait time based on sync status
        uint32_t wait_time_ms;
        if (time_synchronized) {
            wait_time_ms = 300000; // 5 minutes when synced
        } else if (network_available) {
            wait_time_ms = 10000;  // 10 seconds when network is available but not synced
        } else {
            wait_time_ms = 30000;  // 30 seconds when no network
        }
        
        ESP_LOGD("NTP", "💤 Waiting %lu ms until next check", wait_time_ms);
        
        // Wait for notification or timeout
        uint32_t notification = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(wait_time_ms));
        if (notification > 0) {
            ESP_LOGI("NTP", "🔔 Received network notification, checking immediately");
        }
    }
}

// ===========================================
// Public Functions
// ===========================================

void init_ntp_task(void) {
    ESP_LOGI("NTP", "Creating NTP synchronization task...");
    
    BaseType_t result = xTaskCreate(
        ntp_sync_task,           // Task function
        "ntp_sync_task",         // Task name
        4096,                    // Stack size
        NULL,                    // Parameters
        3,                       // Priority (medium)
        &ntp_task_handle         // Task handle
    );
    
    if (result == pdPASS) {
        ESP_LOGI("NTP", "✅ NTP task created successfully");
    } else {
        ESP_LOGE("NTP", "❌ Failed to create NTP task");
    }
}

void force_ntp_sync(void) {
    if (ntp_task_handle != NULL) {
        ESP_LOGI("NTP", "Forcing NTP synchronization...");
        time_synchronized = false; // Reset sync flag to force re-sync
        xTaskNotifyGive(ntp_task_handle);
    }
}

bool is_time_synchronized(void) {
    return time_synchronized;
}

void get_current_time_string(char *buffer, size_t buffer_size) {
    time_t now;
    struct tm timeinfo;
    
    time(&now);
    localtime_r(&now, &timeinfo);
    
    strftime(buffer, buffer_size, "%Y-%m-%d %H:%M:%S IST", &timeinfo);
}

// ===========================================
// Integration with main code
// ===========================================

void init_time_system(void) {
    static bool time_system_initialized = false;
    
    if (time_system_initialized) {
        ESP_LOGI("TIME", "Time system already initialized");
        return;
    }
    
    ESP_LOGI("TIME", "🚀 Initializing enhanced time system...");
    
    // Set Indian timezone first
    set_indian_timezone();
    
    // Set a reasonable current time as fallback (closer to actual current time)
    struct tm current_time = {0};
    current_time.tm_year = 2024 - 1900;
    current_time.tm_mon = 11;  // December (0-based, so 11 = December)
    current_time.tm_mday = 12; // Today's approximate date
    current_time.tm_hour = 10; // Current hour (10 AM)
    current_time.tm_min = 58;  // Current minute
    current_time.tm_sec = 0;
    current_time.tm_isdst = -1; // Let system determine DST
    
    time_t current_timestamp = mktime(&current_time);
    struct timeval tv = { .tv_sec = current_timestamp, .tv_usec = 0 };
    settimeofday(&tv, NULL);
    
    ESP_LOGI("TIME", "🕐 Set initial time to approximate current IST");
    
    // Initialize NTP task - this will sync with real time once network is available
    init_ntp_task();
    
    time_system_initialized = true;
    ESP_LOGI("TIME", "✅ Enhanced time system initialized");
    confirm_current_time();
}


// ===========================================
// Log and Network Functions
// ===========================================

void log_sender_task(void* pvParameters) {
    // flow_init();
    for (;;) {
        // flow_start();
        vTaskDelay(pdMS_TO_TICKS(5000)); // 5 s intervals
    }
    
}

// ===========================================
// UI Cleanup Functions
// ===========================================

static void screen_cleanup_task(void *arg)
{
    screen_delete_event_t evt;

    while (1)
    {
        if (xQueueReceive(screen_delete_queue, &evt, portMAX_DELAY))
        {
            ESP_LOGI("TAG", "Cleaning up screen: %s", evt.screen_name);

            // Actual LVGL screen delete
            if (evt.screen_to_delete)
            {
                lv_obj_del(evt.screen_to_delete);
                // Optional: Free other dynamic resources
            }
        }
    }
}

void ui_cleanup_task_init(void)
{
    screen_delete_queue = xQueueCreate(5, sizeof(screen_delete_event_t));
    xTaskCreatePinnedToCore(screen_cleanup_task, "screen_cleanup_task", 4096, NULL, 5, NULL, 0);
}

// ===========================================
// LVGL Task
// ===========================================

void lvgl_task(void *pvParameters)
{

    ui_init();

    // Initialize user storage
    
      lv_scr_load(ui_Screen1);
    // Initialize Screen5 for user input
    init_user_input_screen();
    init_screen7_wifi1();
    init_screen8_ethernet();
    init_screen9_settings();

    set_default_time();

    lv_timer_t *one_shot_timer = lv_timer_create(change_to_main_screen, 10000, NULL);
    lv_timer_set_repeat_count(one_shot_timer, 1);

    lv_timer_create(update_time_cb, 1000, NULL);
    init_interactive_wifi_symbol();
    
    while (1) {
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// ===========================================
// Main Application
// ===========================================

void app_main(void)
{
    ESP_LOGI("MAIN", "Starting ESP32 Application...");
    
    // 1. Initialize BSP first (this initializes the shared I2C bus)
    ESP_LOGI("MAIN", "Initializing BSP I2C...");
    esp_err_t ret = bsp_i2c_init();
    if (ret != ESP_OK) {
        ESP_LOGE("MAIN", "Failed to initialize BSP I2C: %s", esp_err_to_name(ret));
        return;
    }

    // 2. Scan I2C devices to verify connectivity
    // ESP_LOGI("MAIN", "Scanning I2C devices...");
    // i2c_scan_devices();

    // 3. Initialize audio codec (uses BSP I2C)
    ESP_LOGI("MAIN", "Initializing audio codec...");
    esp_codec_dev_handle_t speaker = bsp_audio_codec_speaker_init();
    if (speaker == NULL) {
        ESP_LOGE("MAIN", "Failed to initialize audio codec");
    } else {
        ESP_LOGI("MAIN", "✅ Audio codec initialized successfully");
    }

    // 4. Initialize display hardware
    ESP_LOGI("MAIN", "Initializing display...");
    // init_gpio();
    // init_spi();
    safe_peripheral_init();
    
    // 5. Initialize touch GPIO and device (uses BSP I2C)
    ESP_LOGI("MAIN", "Initializing touch controller...");
    init_touch_gpio();
    
    // Use the new touch initialization function
    if (touch_init() != ESP_OK) {
        ESP_LOGE("MAIN", "Failed to initialize touch controller");
        return;
    } else {
        ESP_LOGI("MAIN", "✅ Touch controller initialized successfully");
    }

    // 6. Initialize LVGL
    ESP_LOGI("MAIN", "Initializing LVGL..."); 
   

wifi_init();

    // 7. Initialize other systems
    ESP_LOGI("MAIN", "Initializing other systems...");
    
    // Initialize NVS and SPIFFS
    esp_err_t spiffs_ret = init_spiffs_logging();
    if (spiffs_ret != ESP_OK) {
        ESP_LOGE("MAIN", "Failed to initialize SPIFFS logging");
    }

    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Initialize WiFi and other systems

// Add this after ESP_LOGI(TAG, "Initializing flow system...");

    // Initialize audio system
    // init_audio_in_main();
    
    // Create main application tasks
    //  lcd_init();
    lvgl_init();
    xTaskCreate(lvgl_task, "lvgl_task", 1024 * 9, NULL, 4, NULL);
        xTaskCreate(fingerprint_task_modified, "fingerprint_task", 1024 * 3, NULL, 
                configMAX_PRIORITIES - 2, NULL);
    xTaskCreate(touch_task, "Touch Task", 1024 * 3, NULL, 6, NULL);
    ethernet_init();
         esp_err_t proto_result = device_protocol_init();
    if (proto_result != ESP_OK) {
        ESP_LOGE("MAIN", "Failed to initialize device protocol: %s", esp_err_to_name(proto_result));
        return;
    }
    device_protocol_start();
    // xTaskCreate(log_sender_task, "log_sender", 4096, NULL, 2, NULL);

    ESP_LOGI("MAIN", "✅ System initialization complete");
        init_user_storage();
            print_users_to_console();
  
    // Run debug tests
    init_time_system();
    debug_user_management_system();
    start_wiegand_rfid_system();
    play_audio_once();
    display_logs();
    // vTaskDelay(pdMS_TO_TICKS(2000));
    // 8. Create tasks
    ESP_LOGI("MAIN", "Creating tasks...");
    
    ui_cleanup_task_init();
xTaskCreate(wifi_auto_connect_task, 
                "wifi_auto_connect", 
                4096, 
                NULL, 
                3, // Lower priority than main tasks
                NULL);
                // xTaskCreate(flow_start_task, "flow_start_task", 4096, NULL, 5, &flow_start_task_handle);

    // Audio debugging and testing
    // debug_audio_file();
    // vTaskDelay(pdMS_TO_TICKS(2000)); // Wait 2 seconds
    // test_audio_with_tone(); // Test with generated tone

    // test_pcm_file_segments();
    //   vTaskDelay(pdMS_TO_TICKS(2000)); // Wait 2 seconds for connection
    
    ESP_LOGI("MAIN", "Application started successfully!");
    
}