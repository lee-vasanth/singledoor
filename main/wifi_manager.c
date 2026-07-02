/* Enhanced WiFi Manager - Finger Scanner Compatible
 * Added feature to display available WiFi networks
 * Reduced log output for cleaner terminal display
 */

#include "wifi_manager.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include <string.h>
#include "mqtt_manager.h"



// static const char *"WIFI" = "WIFI_MANAGER";
static EventGroupHandle_t s_wifi_event_group;
static int s_retry_num = 0;
static bool wifi_connected = false;
static bool wifi_initialized = false;
extern bool network_connected;
extern bool time_synchronized;
extern TaskHandle_t ntp_task_handle;
// Add these definitions in wifi_manager.c:
nvs_handle_t wifi_nvs_handle = 0;
bool wifi_nvs_initialized = false;
wifi_credentials_t saved_credentials = {0};
bool credentials_loaded = false;
// Define the event bits
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

// Network information structure
// wifi_manager.c
wifi_connect_result_t last_connect_result = WIFI_CONNECT_SUCCESS;
uint8_t last_disconnect_reason = 0;

// Move this to the top of the file
  TimerHandle_t s_flow_start_timer = NULL;

// Timer callback


static TimerHandle_t s_reconnect_timer = NULL;
static int reconnect_attempts = 0;

// Timer callback for reconnection with exponential backoff
static void wifi_reconnect_timer_callback(TimerHandle_t xTimer)
{
    if (!wifi_connected) {
        reconnect_attempts++;
        ESP_LOGI("WIFI", "Reconnection attempt #%d", reconnect_attempts);
        esp_wifi_connect();
        
        // Calculate next backoff interval: 3s, 6s, 12s, 24s, 48s, 96s, capped at 120s (2 minutes)
        uint32_t delay_ms = 3000 * (1 << (reconnect_attempts > 5 ? 5 : reconnect_attempts));
        if (delay_ms > 120000) {
            delay_ms = 120000;
        }
        
        ESP_LOGI("WIFI", "Scheduling next reconnect attempt in %d ms", (int)delay_ms);
        xTimerChangePeriod(xTimer, pdMS_TO_TICKS(delay_ms), 0);
        xTimerStart(xTimer, 0);
    }
}

    void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT) {
        switch (event_id) {
            case WIFI_EVENT_STA_START:
                ESP_LOGI("WIFI", "WiFi station started - ready for scanning");
                break;

            case WIFI_EVENT_STA_CONNECTED:
                ESP_LOGI("WIFI", "Connected to AP");
                break;

            case WIFI_EVENT_STA_DISCONNECTED: {
                wifi_event_sta_disconnected_t* event = (wifi_event_sta_disconnected_t*)event_data;
                last_disconnect_reason = event->reason;
                ESP_LOGI("WIFI", "WiFi disconnected, reason: %d (%s)", 
                         event->reason, wifi_get_disconnect_reason_string(event->reason));
lv_obj_add_flag(ui_wifist, LV_OBJ_FLAG_HIDDEN);    
                wifi_connected = false;

                switch (event->reason) {
                    case WIFI_REASON_AUTH_EXPIRE:
                    case WIFI_REASON_AUTH_FAIL:
                    case WIFI_REASON_ASSOC_FAIL:
                    case WIFI_REASON_HANDSHAKE_TIMEOUT:
                    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
                        last_connect_result = WIFI_CONNECT_WRONG_PASSWORD;
                        // For auth failures, stop retrying immediately
                        xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
                        ESP_LOGE("WIFI", "Authentication failed - stopping retries");
                        break;
                    
                    case WIFI_REASON_NO_AP_FOUND:
                        last_connect_result = WIFI_CONNECT_NETWORK_NOT_FOUND;
                        ESP_LOGI("WIFI", "Network not found, will keep trying to reconnect...");
                        // Start reconnection timer for network not found (one-shot, initially 5s)
                        if (!s_reconnect_timer) {
                            s_reconnect_timer = xTimerCreate("reconnect_timer", pdMS_TO_TICKS(5000), 
                                                           pdFALSE, NULL, wifi_reconnect_timer_callback);
                        }
                        if (s_reconnect_timer) {
                            xTimerChangePeriod(s_reconnect_timer, pdMS_TO_TICKS(5000), 0);
                            xTimerStart(s_reconnect_timer, 0);
                        }
                        break;
                    
                    case WIFI_REASON_BEACON_TIMEOUT:
                    case WIFI_REASON_CONNECTION_FAIL:
                    case WIFI_REASON_UNSPECIFIED:
                    default:
                        // Network connectivity issues - keep retrying (one-shot, initially 3s)
                        last_connect_result = WIFI_CONNECT_UNKNOWN_ERROR;
                        ESP_LOGI("WIFI", "Connection lost, will keep trying to reconnect...");
                        if (!s_reconnect_timer) {
                            s_reconnect_timer = xTimerCreate("reconnect_timer", pdMS_TO_TICKS(3000), 
                                                           pdFALSE, NULL, wifi_reconnect_timer_callback);
                        }
                        if (s_reconnect_timer) {
                            xTimerChangePeriod(s_reconnect_timer, pdMS_TO_TICKS(3000), 0);
                            xTimerStart(s_reconnect_timer, 0);
                        }
                        break;
                }
                break;
            }

            default:
                break;
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI("WIFI", "WiFi Connected - IP: " IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        reconnect_attempts = 0; // Reset reconnection attempts
        last_connect_result = WIFI_CONNECT_SUCCESS;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        wifi_connected = true;
         /// Flags
lv_obj_remove_flag(ui_wifist, LV_OBJ_FLAG_HIDDEN); 
        // Stop reconnection timer if running
        if (s_reconnect_timer && xTimerIsTimerActive(s_reconnect_timer)) {
            xTimerStop(s_reconnect_timer, 0);
            ESP_LOGI("WIFI", "Reconnection timer stopped - WiFi connected successfully");
        }

        // Initialize WiFi MQTT client
        mqtt_init();
    }
}

const char* wifi_get_disconnect_reason_string(uint8_t reason) {
    switch (reason) {
        case WIFI_REASON_AUTH_EXPIRE: return "Authentication expired";
        case WIFI_REASON_AUTH_FAIL: return "Authentication failed";
        case WIFI_REASON_ASSOC_FAIL: return "Association failed";
        case WIFI_REASON_HANDSHAKE_TIMEOUT: return "Handshake timeout";
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT: return "4-way handshake timeout";
        case WIFI_REASON_NO_AP_FOUND: return "Access point not found";
        case WIFI_CONNECT_WRONG_PASSWORD: return "Wrong password";
        case WIFI_REASON_BEACON_TIMEOUT: return "Beacon timeout";
        case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY: return "No AP found with compatible security";
        case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD: return "No AP found in auth mode threshold";
        case WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD: return "No AP found in RSSI threshold";
        default: return "Unknown reason";
    }
}
wifi_connect_result_t wifi_connect_with_result(const char *ssid, const char *password)
{
    if (ssid == NULL) {
        return WIFI_CONNECT_UNKNOWN_ERROR;
    }

    ESP_LOGI("WIFI", "Connecting to: %s", ssid);
    
    // Reset connection result
    last_connect_result = WIFI_CONNECT_SUCCESS;
    last_disconnect_reason = 0;
    
    // Configure WiFi
    wifi_config_t wifi_config = {0};
    strncpy((char *)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid) - 1);
    
    if (password != NULL && strlen(password) > 0) {
        strncpy((char *)wifi_config.sta.password, password, sizeof(wifi_config.sta.password) - 1);
    }
    
    // Set threshold for minimum signal strength
    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    wifi_config.sta.threshold.rssi = -127;
    wifi_config.sta.pmf_cfg.capable = true;
    wifi_config.sta.pmf_cfg.required = false;
    
    // Set the configuration
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    
    // Reset retry counter and connection state
    s_retry_num = 1; // Start with 1 to enable retries
    wifi_connected = false;
    
    // Clear event bits
    xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT);
    
    // Initiate the connection
    esp_err_t connect_err = esp_wifi_connect();
    if (connect_err != ESP_OK) {
        ESP_LOGE("WIFI", "Failed to initiate connection: %s", esp_err_to_name(connect_err));
        return WIFI_CONNECT_UNKNOWN_ERROR;
    }
    
    // Wait for connection with timeout
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
                                         WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                         pdFALSE,
                                         pdFALSE,
                                         pdMS_TO_TICKS(WIFI_CONNECT_TIMEOUT_MS));
    
    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI("WIFI", "Successfully connected to %s", ssid);
        
        // 🔥 AUTO-SAVE CREDENTIALS ON SUCCESSFUL CONNECTION
        esp_err_t save_err = wifi_save_credentials(ssid, password);
        if (save_err == ESP_OK) {
            ESP_LOGI("WIFI", " Credentials auto-saved for: %s", ssid);
        } else {
            ESP_LOGW("WIFI", "  Failed to save credentials: %s", esp_err_to_name(save_err));
        }
        
        // Initialize time sync after successful connection
        // initialize_sntp_safe();
        // wait_for_time_sync_safe();
        // set_timezone_IST();
        return WIFI_CONNECT_SUCCESS;
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGE("WIFI", "Failed to connect to %s, reason: %s", 
                 ssid, wifi_get_disconnect_reason_string(last_disconnect_reason));
        return last_connect_result;
    } else {
        ESP_LOGE("WIFI", "Connection timeout");
        // Stop connection attempts
        esp_wifi_disconnect();
        s_retry_num = 0;
        return WIFI_CONNECT_TIMEOUT;
    }
}

// WiFi Auto-Connect with NVS Storage Implementation

// 1. Add to wifi_manager.h

// Initialize NVS for WiFi credentials
static esp_err_t wifi_init_nvs(void) {
    if (wifi_nvs_initialized) {
        return ESP_OK;
    }
    
    esp_err_t err = nvs_open(WIFI_NVS_NAMESPACE, NVS_READWRITE, &wifi_nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE("WIFI", "Error opening NVS handle: %s", esp_err_to_name(err));
        return err;
    }
    
    wifi_nvs_initialized = true;
    ESP_LOGI("WIFI", "WiFi NVS initialized successfully");
    // flow_start();
    return ESP_OK;
}

// Save WiFi credentials to NVS
esp_err_t wifi_save_credentials(const char *ssid, const char *password) {
    if (ssid == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    esp_err_t err = wifi_init_nvs();
    if (err != ESP_OK) {
        return err;
    }
    
    // Save SSID
    err = nvs_set_str(wifi_nvs_handle, WIFI_NVS_SSID_KEY, ssid);
    if (err != ESP_OK) {
        ESP_LOGE("WIFI", "Error saving SSID: %s", esp_err_to_name(err));
        return err;
    }
    
    // Save password (empty string if NULL)
    const char *pwd = (password != NULL) ? password : "";
    err = nvs_set_str(wifi_nvs_handle, WIFI_NVS_PASSWORD_KEY, pwd);
    if (err != ESP_OK) {
        ESP_LOGE("WIFI", "Error saving password: %s", esp_err_to_name(err));
        return err;
    }
    
    // Enable auto-connect by default when saving credentials
    uint8_t auto_connect = 1;
    err = nvs_set_u8(wifi_nvs_handle, WIFI_NVS_AUTO_CONNECT_KEY, auto_connect);
    if (err != ESP_OK) {
        ESP_LOGE("WIFI", "Error saving auto-connect flag: %s", esp_err_to_name(err));
        return err;
    }
    
    // Commit changes
    err = nvs_commit(wifi_nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE("WIFI", "Error committing to NVS: %s", esp_err_to_name(err));
        return err;
    }
    
    // Update cached credentials
    strncpy(saved_credentials.ssid, ssid, sizeof(saved_credentials.ssid) - 1);
    saved_credentials.ssid[sizeof(saved_credentials.ssid) - 1] = '\0';
    
    strncpy(saved_credentials.password, pwd, sizeof(saved_credentials.password) - 1);
    saved_credentials.password[sizeof(saved_credentials.password) - 1] = '\0';
    
    saved_credentials.auto_connect_enabled = true;
    credentials_loaded = true;
    
    ESP_LOGI("WIFI", "✅ WiFi credentials saved successfully: %s", ssid);
    return ESP_OK;
}

// Load WiFi credentials from NVS
esp_err_t wifi_load_credentials(wifi_credentials_t *credentials) {
    if (credentials == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    // Return cached credentials if already loaded
    if (credentials_loaded) {
        memcpy(credentials, &saved_credentials, sizeof(wifi_credentials_t));
        return ESP_OK;
    }
    
    esp_err_t err = wifi_init_nvs();
    if (err != ESP_OK) {
        return err;
    }
    
    // Clear credentials structure
    memset(credentials, 0, sizeof(wifi_credentials_t));
    memset(&saved_credentials, 0, sizeof(wifi_credentials_t));
    
    // Load SSID
    size_t ssid_len = sizeof(credentials->ssid);
    err = nvs_get_str(wifi_nvs_handle, WIFI_NVS_SSID_KEY, credentials->ssid, &ssid_len);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGI("WIFI", "No saved WiFi credentials found");
        return ESP_ERR_NOT_FOUND;
    } else if (err != ESP_OK) {
        ESP_LOGE("WIFI", "Error loading SSID: %s", esp_err_to_name(err));
        return err;
    }
    
    // Load password
    size_t pwd_len = sizeof(credentials->password);
    err = nvs_get_str(wifi_nvs_handle, WIFI_NVS_PASSWORD_KEY, credentials->password, &pwd_len);
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGE("WIFI", "Error loading password: %s", esp_err_to_name(err));
        return err;
    }
    
    // Load auto-connect flag
    uint8_t auto_connect = 1; // Default to enabled
    nvs_get_u8(wifi_nvs_handle, WIFI_NVS_AUTO_CONNECT_KEY, &auto_connect);
    credentials->auto_connect_enabled = (auto_connect == 1);
    
    // Cache the loaded credentials
    memcpy(&saved_credentials, credentials, sizeof(wifi_credentials_t));
    credentials_loaded = true;
    
    ESP_LOGI("WIFI", " WiFi credentials loaded: %s (auto-connect: %s)", 
             credentials->ssid, credentials->auto_connect_enabled ? "enabled" : "disabled");
    
    return ESP_OK;
}

// Clear saved WiFi credentials
esp_err_t wifi_clear_credentials(void) {
    esp_err_t err = wifi_init_nvs();
    if (err != ESP_OK) {
        return err;
    }
    
    // Erase all WiFi related keys
    nvs_erase_key(wifi_nvs_handle, WIFI_NVS_SSID_KEY);
    nvs_erase_key(wifi_nvs_handle, WIFI_NVS_PASSWORD_KEY);
    nvs_erase_key(wifi_nvs_handle, WIFI_NVS_AUTO_CONNECT_KEY);
    
    err = nvs_commit(wifi_nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE("WIFI", "Error committing credential deletion: %s", esp_err_to_name(err));
        return err;
    }
    
    // Clear cached credentials
    memset(&saved_credentials, 0, sizeof(wifi_credentials_t));
    credentials_loaded = false;
    
    ESP_LOGI("WIFI", " WiFi credentials cleared");
    return ESP_OK;
}

// Set auto-connect preference
esp_err_t wifi_set_auto_connect(bool enabled) {
    esp_err_t err = wifi_init_nvs();
    if (err != ESP_OK) {
        return err;
    }
    
    uint8_t auto_connect = enabled ? 1 : 0;
    err = nvs_set_u8(wifi_nvs_handle, WIFI_NVS_AUTO_CONNECT_KEY, auto_connect);
    if (err != ESP_OK) {
        ESP_LOGE("WIFI", "Error saving auto-connect preference: %s", esp_err_to_name(err));
        return err;
    }
    
    err = nvs_commit(wifi_nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE("WIFI", "Error committing auto-connect preference: %s", esp_err_to_name(err));
        return err;
    }
    
    // Update cached setting
    saved_credentials.auto_connect_enabled = enabled;
    
    ESP_LOGI("WIFI", "Auto-connect %s", enabled ? "enabled" : "disabled");
    return ESP_OK;
}

// Get auto-connect preference
bool wifi_get_auto_connect(void) {
    wifi_credentials_t credentials;
    esp_err_t err = wifi_load_credentials(&credentials);
    if (err != ESP_OK) {
        return false; // Default to disabled if no credentials
    }
    return credentials.auto_connect_enabled;
}

// Check if saved credentials exist
bool wifi_has_saved_credentials(void) {
    wifi_credentials_t credentials;
    esp_err_t err = wifi_load_credentials(&credentials);
    return (err == ESP_OK && strlen(credentials.ssid) > 0);
}

// Auto-connect to saved WiFi network
esp_err_t wifi_auto_connect(void) {
    ESP_LOGI("WIFI", "Attempting WiFi auto-connect...");
    
    // Check if auto-connect is enabled
    if (!wifi_get_auto_connect()) {
        ESP_LOGI("WIFI", "Auto-connect is disabled");
        return ESP_ERR_NOT_SUPPORTED;
    }
    
    // Load saved credentials
    wifi_credentials_t credentials;
    esp_err_t err = wifi_load_credentials(&credentials);
    if (err != ESP_OK) {
        ESP_LOGI("WIFI", "No saved credentials for auto-connect");
        return err;
    }
    
    if (strlen(credentials.ssid) == 0) {
        ESP_LOGI("WIFI", "Empty SSID in saved credentials");
        return ESP_ERR_INVALID_STATE;
    }
    
    ESP_LOGI("WIFI", "Auto-connecting to saved network: %s", credentials.ssid);
    
    // Use the enhanced connection function
    wifi_connect_result_t result = wifi_connect_with_result(credentials.ssid, credentials.password);
    
    switch (result) {
        case WIFI_CONNECT_SUCCESS:
            ESP_LOGI("WIFI", " Auto-connect successful: %s", credentials.ssid);
            return ESP_OK;
            
        case WIFI_CONNECT_WRONG_PASSWORD:
            ESP_LOGW("WIFI", "  Auto-connect failed: Wrong password for %s", credentials.ssid);
            // Don't clear credetials immediately - might be temporary issue
            return ESP_FAIL;
            
        case WIFI_CONNECT_NETWORK_NOT_FOUND:
            ESP_LOGW("WIFI", " Auto-connect failed: Network %s not found", credentials.ssid);
            // Network might be temporarily unavailable
            return ESP_FAIL;
            
        case WIFI_CONNECT_TIMEOUT:
            ESP_LOGW("WIFI", "  Auto-connect failed: Timeout connecting to %s", credentials.ssid);
            return ESP_FAIL;
            
        default:
            ESP_LOGE("WIFI", " Auto-connect failed: Unknown error for %s", credentials.ssid);
            return ESP_FAIL;
    }
}

// 3. Update existing wifi_connect_with_result to save credentials on success

// 4. Add auto-connect task for background operation
void wifi_auto_connect_task(void *pvParameters) {
    const char *TASK_TAG = "WIFI_AUTO_CONNECT";
    
    // Wait for system to stabilize
    vTaskDelay(pdMS_TO_TICKS(5000));
    
    ESP_LOGI(TASK_TAG, "Starting WiFi auto-connect task");
    
    while (1) {
        // Always attempt auto-connect if WiFi is initialized but not connected and has saved credentials
        if (wifi_is_initialized() && !wifi_is_connected() && wifi_has_saved_credentials()) {
            if (ethernet_is_connected()) {
                ESP_LOGI(TASK_TAG, "Attempting WiFi auto-connect (Ethernet connected - dual interface mode)");
            } else {
                ESP_LOGI(TASK_TAG, "Attempting WiFi auto-connect (Ethernet not available - fallback mode)");
            }
            
            esp_err_t result = wifi_auto_connect();
            
            if (result == ESP_OK) {
                ESP_LOGI(TASK_TAG, "WiFi auto-connect successful");
                wifi_connected = true;
                // Check again in 30 minutes when connected
                vTaskDelay(pdMS_TO_TICKS(30 * 60 * 1000));
            } else {
                ESP_LOGW(TASK_TAG, "WiFi auto-connect failed, retrying in 30 seconds");
                vTaskDelay(pdMS_TO_TICKS(30000));
            }
        } else {
            // Either not initialized, already connected, or no saved credentials
            vTaskDelay(pdMS_TO_TICKS(60000));
        }
        vTaskDelay(pdMS_TO_TICKS(600));
    }
}

// 5. Add to main.c - Start auto-connect task
// void start_wifi_auto_connect_task(void) {
//     xTaskCreate(wifi_auto_connect_task, 
//                 "wifi_auto_connect", 
//                 4096, 
//                 NULL, 
//                 3, // Lower priority than main tasks
//                 NULL);
    
//     ESP_LOGI("WIFI", " WiFi auto-connect task started");
// }

// 6. Add immediate auto-connect attempt on startup
esp_err_t wifi_try_auto_connect_on_startup(void) {
    ESP_LOGI("WIFI", " Checking for startup auto-connect...");
    
    // Small delay to ensure WiFi is fully initialized
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    if (!wifi_has_saved_credentials()) {
        ESP_LOGI("WIFI", "No saved credentials for startup auto-connect");
        return ESP_ERR_NOT_FOUND;
    }
    
    if (!wifi_get_auto_connect()) {
        ESP_LOGI("WIFI", "Auto-connect disabled for startup");
        return ESP_ERR_NOT_SUPPORTED;
    }
    
    ESP_LOGI("WIFI", "🚀 Attempting startup auto-connect...");
    return wifi_auto_connect();
}


// 8. Optional: Add management functions for settings screen
esp_err_t wifi_forget_network(void) {
    ESP_LOGI("WIFI", "🗑️  Forgetting saved WiFi network");
    
    // Disconnect if currently connected
    if (wifi_is_connected()) {
        esp_wifi_disconnect();
    }
    
    // Clear saved credentials
    return wifi_clear_credentials();
}

// Get saved network name for display (optional)
const char* wifi_get_saved_ssid(void) {
    static wifi_credentials_t credentials;
    esp_err_t err = wifi_load_credentials(&credentials);
    if (err == ESP_OK && strlen(credentials.ssid) > 0) {
        return credentials.ssid;
    }
    return NULL;
}
esp_err_t wifi_init(void)
{
    // Minimal NVS handling
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    
    if (ret != ESP_OK) {
        return ret;
    }

    // Create WiFi event group
    if (s_wifi_event_group == NULL) {
        s_wifi_event_group = xEventGroupCreate();
        if (s_wifi_event_group == NULL) {
            return ESP_FAIL;
        }
    }

    // Initialize network interface (only once)
    static bool netif_initialized = false;
    if (!netif_initialized) {
        ESP_ERROR_CHECK(esp_netif_init());
        netif_initialized = true;
    }
    
    // Create event loop (only once)
    static bool event_loop_created = false;
    if (!event_loop_created) {
        ret = esp_event_loop_create_default();
        if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
            return ret;
        }
        event_loop_created = true;
    }
    
    // Create default WiFi STA interface
    static esp_netif_t *sta_netif = NULL;
    if (sta_netif == NULL) {
        sta_netif = esp_netif_create_default_wifi_sta();
        if (sta_netif == NULL) {
            return ESP_FAIL;
        }
    }

    // Register event handlers
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL));

    // Initialize WiFi with default config
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    
    // Set WiFi mode to station
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    
    // Start WiFi BUT DON'T CONNECT YET
    ESP_ERROR_CHECK(esp_wifi_start());
    
    wifi_initialized = true;
    
    ESP_LOGI("WIFI", "WiFi initialized - ready for scanning and connection");
    
    return ESP_OK;
}

// NEW FEATURE: Scan and display available networks
esp_err_t wifi_scan_available_networks(void)
{
    if (!wifi_initialized) {
        ESP_LOGE("WIFI", "WiFi not initialized. Call wifi_init() first.");
        return ESP_FAIL;
    }
    
    ESP_LOGI("WIFI", "===== SCANNING AVAILABLE NETWORKS =====");
    
    // Configure scan parameters
    wifi_scan_config_t scan_config = {
        .ssid = NULL,
        .bssid = NULL,
        .channel = 0,
        .show_hidden = false,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
        .scan_time = {
            .active = {
                .min = 100,
                .max = 300
            }
        }
    };
    
    // Start scan (blocking)
    esp_err_t err = esp_wifi_scan_start(&scan_config, true);
    if (err != ESP_OK) {
        ESP_LOGE("WIFI", "WiFi scan failed: %s", esp_err_to_name(err));
        return err;
    }
    
    // Get number of found networks
    uint16_t ap_count = 0;
    esp_wifi_scan_get_ap_num(&ap_count);
    
    if (ap_count == 0) {
        ESP_LOGI("WIFI", "No networks found");
        return ESP_OK;
    }
    
    // Limit the number of networks to display
    uint16_t max_networks = (ap_count > MAX_SCAN_NETWORKS) ? MAX_SCAN_NETWORKS : ap_count;
    
    // Allocate memory for scan results
    wifi_ap_record_t *ap_records = malloc(sizeof(wifi_ap_record_t) * max_networks);
    if (ap_records == NULL) {
        ESP_LOGE("WIFI", "Failed to allocate memory for scan results");
        return ESP_ERR_NO_MEM;
    }
    
    // Get scan results
    err = esp_wifi_scan_get_ap_records(&max_networks, ap_records);
    if (err != ESP_OK) {
        ESP_LOGE("WIFI", "Failed to get scan results: %s", esp_err_to_name(err));
        free(ap_records);
        return err;
    }
    
    // Display results
    ESP_LOGI("WIFI", "Found %d networks:", max_networks);
    ESP_LOGI("WIFI", "----------------------------------------");
    ESP_LOGI("WIFI", "| # | SSID                | RSSI | CH | Security |");
    ESP_LOGI("WIFI", "----------------------------------------");
    
    for (int i = 0; i < max_networks; i++) {
        // Get security type string
        const char* auth_mode_str;
        switch (ap_records[i].authmode) {
            case WIFI_AUTH_OPEN:
                auth_mode_str = "OPEN";
                break;
            case WIFI_AUTH_WEP:
                auth_mode_str = "WEP";
                break;
            case WIFI_AUTH_WPA_PSK:
                auth_mode_str = "WPA";
                break;
            case WIFI_AUTH_WPA2_PSK:
                auth_mode_str = "WPA2";
                break;
            case WIFI_AUTH_WPA_WPA2_PSK:
                auth_mode_str = "WPA/WPA2";
                break;
            case WIFI_AUTH_WPA3_PSK:
                auth_mode_str = "WPA3";
                break;
            case WIFI_AUTH_WPA2_WPA3_PSK:
                auth_mode_str = "WPA2/WPA3";
                break;
            default:
                auth_mode_str = "UNKNOWN";
                break;
        }
        
        // Display network info
        ESP_LOGI("WIFI", "|%2d | %-18s | %4d | %2d | %-8s |",
                 i + 1,
                 (char*)ap_records[i].ssid,
                 ap_records[i].rssi,
                 ap_records[i].primary,
                 auth_mode_str);
    }
    
    ESP_LOGI("WIFI", "----------------------------------------");
    
    if (ap_count > MAX_SCAN_NETWORKS) {
        ESP_LOGI("WIFI", "Note: Showing top %d networks out of %d found", MAX_SCAN_NETWORKS, ap_count);
    }
    
    // Clean up
    free(ap_records);
    
    return ESP_OK;
}

// Get available networks in a simple format
esp_err_t wifi_get_network_list(wifi_network_info_t *networks, uint16_t max_networks, uint16_t *found_networks)
{
    if (!wifi_initialized || networks == NULL || found_networks == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    // Start scan
    wifi_scan_config_t scan_config = {
        .ssid = NULL,
        .bssid = NULL,
        .channel = 0,
        .show_hidden = false,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
        .scan_time = {
            .active = {
                .min = 100,
                .max = 300
            }
        }
    };
    
    esp_err_t err = esp_wifi_scan_start(&scan_config, true);
    if (err != ESP_OK) {
        return err;
    }
    
    uint16_t ap_count = 0;
    esp_wifi_scan_get_ap_num(&ap_count);
    *found_networks = (ap_count > max_networks) ? max_networks : ap_count;
    
    if (*found_networks == 0) {
        return ESP_OK;
    }
    
    wifi_ap_record_t *ap_records = malloc(sizeof(wifi_ap_record_t) * (*found_networks));
    if (ap_records == NULL) {
        return ESP_ERR_NO_MEM;
    }
    
    err = esp_wifi_scan_get_ap_records(found_networks, ap_records);
    if (err != ESP_OK) {
        free(ap_records);
        return err;
    }
    
    // Convert to simple format
    for (int i = 0; i < *found_networks; i++) {
        strncpy(networks[i].ssid, (char*)ap_records[i].ssid, sizeof(networks[i].ssid) - 1);
        networks[i].ssid[sizeof(networks[i].ssid) - 1] = '\0';
        networks[i].rssi = ap_records[i].rssi;
        networks[i].authmode = ap_records[i].authmode;
        networks[i].channel = ap_records[i].primary;
    }
    
    free(ap_records);
    return ESP_OK;
}
esp_err_t wifi_stop(void)
{
    if (!wifi_initialized) {
        ESP_LOGW("WIFI", "WiFi not initialized");
        return ESP_OK; // Already stopped
    }
    
    ESP_LOGI("WIFI", "Stopping WiFi...");
    
    // Disconnect if connected
    if (wifi_connected) {
        esp_wifi_disconnect();
        wifi_connected = false;
    }
    
    // Stop WiFi
    esp_err_t err = esp_wifi_stop();
    if (err != ESP_OK) {
        ESP_LOGE("WIFI", "Failed to stop WiFi: %s", esp_err_to_name(err));
        return err;
    }
    
    wifi_initialized = false;
    
    // Clear event bits
    if (s_wifi_event_group) {
        xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT);
    }
    
    ESP_LOGI("WIFI", "WiFi stopped successfully");
    return ESP_OK;
}

esp_err_t wifi_start(void)
{
    if (wifi_initialized) {
        ESP_LOGI("WIFI", "WiFi already initialized");
        return ESP_OK;
    }
    
    ESP_LOGI("WIFI", "Starting WiFi...");
    
    // Start WiFi
    esp_err_t err = esp_wifi_start();
    if (err != ESP_OK) {
        ESP_LOGE("WIFI", "Failed to start WiFi: %s", esp_err_to_name(err));
        return err;
    }
    
    wifi_initialized = true;
    ESP_LOGI("WIFI", "WiFi started successfully");
    return ESP_OK;
}

bool wifi_is_initialized(void)
{
    return wifi_initialized;
}
esp_err_t wifi_connect(const char *ssid, const char *password)
{
    if (ssid == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    ESP_LOGI("WIFI", "Connecting to: %s", ssid);
    
    // Configure WiFi FIRST
    wifi_config_t wifi_config = {0};
    strncpy((char *)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid) - 1);
    
    if (password != NULL) {
        strncpy((char *)wifi_config.sta.password, password, sizeof(wifi_config.sta.password) - 1);
    }
    
    // Set the configuration
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    
    // Reset retry counter and connection state
    s_retry_num = 0;
    wifi_connected = false;
    
    // Clear event bits
    xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT);
    
    // NOW initiate the connection manually
    esp_err_t connect_err = esp_wifi_connect();
    if (connect_err != ESP_OK) {
        ESP_LOGE("WIFI", "Failed to initiate connection: %s", esp_err_to_name(connect_err));
        return connect_err;
    }
    
    // Wait for connection with timeout
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
                                         WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                         pdFALSE,
                                         pdFALSE,
                                         pdMS_TO_TICKS(WIFI_CONNECT_TIMEOUT_MS));
    
    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI("WIFI", "Successfully connected to %s", ssid);
        // sync_time_if_wifi_connected();
        // initialize_sntp_safe();
// wait_for_time_sync_safe();
//         initialize_sntp_safe();
// wait_for_time_sync_safe();
// _ui_flag_modify(ui_wifist, LV_O
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);
    ESP_LOGI("TIME", "Current time in IST: %s", asctime(&timeinfo));

        return ESP_OK;
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGE("WIFI", "Failed to connect to %s", ssid);
        return ESP_FAIL;
    } else {
        ESP_LOGE("WIFI", "Connection timeout");
        return ESP_ERR_TIMEOUT;
    }
}

bool wifi_is_connected(void)
{
    return wifi_connected;

}

// Original scan function (kept for compatibility)
void wifi_scan(void)
{
    wifi_scan_available_networks();
}