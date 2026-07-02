/* Ethernet Manager for ESP32-P4 QR Scanner - Safe Always On Version
 * Modified to safely handle always-on Ethernet without boot conflicts
 */

#include "ethernet_manager.h"
#include "ethernet_init.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_eth.h"
#include "esp_event.h"
#include "wifi_manager.h"
#include "mqtt_manager.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "freertos/timers.h"
#include <string.h>
#include "flow.h"

static const char *TAG = "ETHERNET_MANAGER";
bool ethernet_connected = false;

// Event group bits
#define ETH_CONNECTED_BIT BIT0
#define ETH_FAIL_BIT      BIT1
#define ETH_GOT_IP_BIT    BIT2

// Auto-reconnect settings
#define ETH_RECONNECT_DELAY_MS 5000  // 5 seconds between reconnection attempts
#define ETH_MAX_RECONNECT_ATTEMPTS 5 // Limited attempts to prevent endless loops
#define ETH_STARTUP_DELAY_MS 5000    // 5 second delay before starting always-on

extern TimerHandle_t s_flow_start_timer;

// Global variables
static EventGroupHandle_t s_eth_event_group = NULL;
static bool eth_connected = false;
static bool eth_initialized = false;
static bool eth_always_on_enabled = false;  // Start disabled, enable after delay
static bool eth_system_ready = false;       // System readiness flag
static uint32_t reconnect_attempts = 0;
static eth_status_t eth_status = ETH_DISCONNECTED;
static esp_netif_t *eth_netif = NULL;
static esp_eth_handle_t *eth_handles = NULL;
static uint8_t eth_port_cnt = 0;
static esp_eth_netif_glue_handle_t eth_netif_glue = NULL;
static TaskHandle_t eth_monitor_task_handle = NULL;
static TimerHandle_t eth_startup_timer = NULL;

// Forward declarations
static void ethernet_monitor_task(void *pvParameters);
static esp_err_t ethernet_start_internal(void);
static void ethernet_startup_timer_callback(TimerHandle_t xTimer);

// Event handler for Ethernet events
static void eth_event_handler(void *arg, esp_event_base_t event_base,
                              int32_t event_id, void *event_data)
{
    uint8_t mac_addr[6] = {0};
    esp_eth_handle_t eth_handle = *(esp_eth_handle_t *)event_data;

    switch (event_id) {
    case ETHERNET_EVENT_CONNECTED:
        esp_eth_ioctl(eth_handle, ETH_CMD_G_MAC_ADDR, mac_addr);
        ESP_LOGI(TAG, "Ethernet Link Up");
        ESP_LOGI(TAG, "Ethernet HW Addr %02x:%02x:%02x:%02x:%02x:%02x",
                 mac_addr[0], mac_addr[1], mac_addr[2], mac_addr[3], mac_addr[4], mac_addr[5]);
        eth_status = ETH_CONNECTING;
        reconnect_attempts = 0;  // Reset reconnection counter
        if (s_eth_event_group) {
            xEventGroupSetBits(s_eth_event_group, ETH_CONNECTED_BIT);
        }
        extern void process_log_queue(void);
        process_log_queue(); // Process queue when Ethernet gets IP
        break;
        
    case ETHERNET_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "Ethernet Link Down");
        lv_obj_add_flag(ui_etherst, LV_OBJ_FLAG_HIDDEN);
        eth_connected = false;
        ethernet_connected = false;
        eth_status = ETH_DISCONNECTED;
        if (s_eth_event_group) {
            xEventGroupClearBits(s_eth_event_group, ETH_CONNECTED_BIT | ETH_GOT_IP_BIT);
        }
        
        // If always on is enabled and system is ready, trigger reconnection
        if (eth_always_on_enabled && eth_system_ready) {
            ESP_LOGI(TAG, "Always-on mode: Will attempt reconnection");
            if (s_eth_event_group) {
                xEventGroupSetBits(s_eth_event_group, ETH_FAIL_BIT);
            }
        }
        break;
        
    case ETHERNET_EVENT_START:
        ESP_LOGI(TAG, "Ethernet Started");
        break;
        
    case ETHERNET_EVENT_STOP:
        ESP_LOGI(TAG, "Ethernet Stopped");
        eth_connected = false;
        ethernet_connected = false;
        eth_status = ETH_DISCONNECTED;
        break;
        
    default:
        break;
    }
}

// Event handler for IP events
static void got_ip_event_handler(void *arg, esp_event_base_t event_base,
                                 int32_t event_id, void *event_data)
{
    ip_event_got_ip_t *event = (ip_event_got_ip_t *) event_data;
    const esp_netif_ip_info_t *ip_info = &event->ip_info;

    ESP_LOGI(TAG, "Ethernet Got IP Address");
    ESP_LOGI(TAG, "~~~~~~~~~~~");
    ESP_LOGI(TAG, "ETHIP:" IPSTR, IP2STR(&ip_info->ip));
    ESP_LOGI(TAG, "ETHMASK:" IPSTR, IP2STR(&ip_info->netmask));
    ESP_LOGI(TAG, "ETHGW:" IPSTR, IP2STR(&ip_info->gw));
    ESP_LOGI(TAG, "~~~~~~~~~~~");
    
    eth_connected = true;
    ethernet_connected = true;
    eth_status = ETH_CONNECTED;
    reconnect_attempts = 0;  // Reset reconnection counter
    if (s_eth_event_group) {
        xEventGroupSetBits(s_eth_event_group, ETH_GOT_IP_BIT);
    }
    
    // Update UI
    lv_obj_remove_flag(ui_etherst, LV_OBJ_FLAG_HIDDEN);

    // Initialize Ethernet MQTT client
    mqtt_init_ethernet();
}

// Timer callback to enable always-on mode after system startup
static void ethernet_startup_timer_callback(TimerHandle_t xTimer)
{
    ESP_LOGI(TAG, "System startup complete, enabling always-on Ethernet");
    eth_system_ready = true;
    eth_always_on_enabled = true;
    
    // Start monitor task
    if (eth_monitor_task_handle == NULL && eth_initialized) {
        BaseType_t task_ret = xTaskCreate(ethernet_monitor_task, "eth_monitor", 6144, NULL, 3, &eth_monitor_task_handle);
        if (task_ret != pdPASS) {
            ESP_LOGE(TAG, "Failed to create monitor task");
            return;
        }
    }
    
    // Start Ethernet if not already connected
    if (eth_initialized && !eth_connected) {
        esp_err_t ret = ethernet_start_internal();
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "Delayed Ethernet start failed, monitor will retry");
        }
    }
}

esp_err_t ethernet_init(void)
{
    if (eth_initialized) {
        ESP_LOGI(TAG, "Ethernet already initialized");
        return ESP_OK;
    }

    esp_err_t ret = ESP_OK;

    ESP_LOGI(TAG, "Initializing Ethernet (always-on will be delayed)");

    // Create event group
    if (s_eth_event_group == NULL) {
        s_eth_event_group = xEventGroupCreate();
        if (s_eth_event_group == NULL) {
            ESP_LOGE(TAG, "Failed to create event group");
            return ESP_FAIL;
        }
    }

    // Initialize network interface (only once)
    static bool netif_initialized = false;
    if (!netif_initialized) {
        ret = esp_netif_init();
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to initialize netif: %s", esp_err_to_name(ret));
            return ret;
        }
        netif_initialized = true;
    }
    
    // Create event loop (only once)
    static bool event_loop_created = false;
    if (!event_loop_created) {
        ret = esp_event_loop_create_default();
        if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
            ESP_LOGE(TAG, "Failed to create event loop: %s", esp_err_to_name(ret));
            return ret;
        }
        event_loop_created = true;
    }

    // Initialize Ethernet driver with error handling
    ret = example_eth_init(&eth_handles, &eth_port_cnt);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize Ethernet driver: %s", esp_err_to_name(ret));
        return ret;
    }

    if (eth_port_cnt == 0) {
        ESP_LOGE(TAG, "No Ethernet ports found");
        return ESP_FAIL;
    }

    // Create default Ethernet interface
    esp_netif_config_t cfg = ESP_NETIF_DEFAULT_ETH();
    eth_netif = esp_netif_new(&cfg);
    if (eth_netif == NULL) {
        ESP_LOGE(TAG, "Failed to create Ethernet netif");
        return ESP_FAIL;
    }

    // Create glue between Ethernet driver and TCP/IP stack
    eth_netif_glue = esp_eth_new_netif_glue(eth_handles[0]);
    if (eth_netif_glue == NULL) {
        ESP_LOGE(TAG, "Failed to create Ethernet netif glue");
        esp_netif_destroy(eth_netif);
        eth_netif = NULL;
        return ESP_FAIL;
    }

    // Attach Ethernet driver to TCP/IP stack
    ret = esp_netif_attach(eth_netif, eth_netif_glue);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to attach Ethernet driver: %s", esp_err_to_name(ret));
        esp_eth_del_netif_glue(eth_netif_glue);
        esp_netif_destroy(eth_netif);
        eth_netif = NULL;
        eth_netif_glue = NULL;
        return ret;
    }

    // Register event handlers with error checking
    ret = esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID, &eth_event_handler, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to register ETH event handler: %s", esp_err_to_name(ret));
        return ret;
    }
    
    ret = esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, &got_ip_event_handler, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to register IP event handler: %s", esp_err_to_name(ret));
        return ret;
    }

    eth_initialized = true;
    ESP_LOGI(TAG, "Ethernet initialized successfully");

    // Create startup timer for delayed always-on activation
    if (eth_startup_timer == NULL) {
        eth_startup_timer = xTimerCreate("eth_startup", 
                                       pdMS_TO_TICKS(ETH_STARTUP_DELAY_MS),
                                       pdFALSE, // One-shot timer
                                       NULL,
                                       ethernet_startup_timer_callback);
        if (eth_startup_timer == NULL) {
            ESP_LOGE(TAG, "Failed to create startup timer");
            return ESP_FAIL;
        }
    }

    // Start the delayed activation timer
    if (xTimerStart(eth_startup_timer, 0) != pdPASS) {
        ESP_LOGE(TAG, "Failed to start startup timer");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Always-on Ethernet will be enabled in %d seconds", ETH_STARTUP_DELAY_MS / 1000);
    return ESP_OK;
}

// Internal function to start Ethernet (used by both manual and auto modes)
static esp_err_t ethernet_start_internal(void)
{
    if (!eth_initialized) {
        ESP_LOGE(TAG, "Ethernet not initialized");
        return ESP_FAIL;
    }

    if (!eth_handles || eth_port_cnt == 0) {
        ESP_LOGE(TAG, "Invalid Ethernet handle or port count");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Starting Ethernet connection...");
    
    // Clear event bits safely
    if (s_eth_event_group) {
        xEventGroupClearBits(s_eth_event_group, ETH_CONNECTED_BIT | ETH_FAIL_BIT | ETH_GOT_IP_BIT);
    }
    
    eth_status = ETH_CONNECTING;

    // Start Ethernet driver with error handling
    esp_err_t ret = esp_eth_start(eth_handles[0]);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start Ethernet: %s", esp_err_to_name(ret));
        eth_status = ETH_ERROR;
        
        // Don't return failure immediately in always-on mode, let monitor retry
        if (eth_always_on_enabled && eth_system_ready) {
            ESP_LOGW(TAG, "Start failed in always-on mode, will retry");
            if (s_eth_event_group) {
                xEventGroupSetBits(s_eth_event_group, ETH_FAIL_BIT);
            }
        }
        return ret;
    }

    return ESP_OK;
}

// Public function for manual connection (backward compatibility)
esp_err_t ethernet_connect(void)
{
    esp_err_t ret = ethernet_start_internal();
    
    if (ret == ESP_OK && !eth_always_on_enabled) {
        // In manual mode, wait for connection
        EventBits_t bits = xEventGroupWaitBits(s_eth_event_group,
                                             ETH_CONNECTED_BIT | ETH_GOT_IP_BIT,
                                             pdFALSE,
                                             pdTRUE, // Wait for both bits
                                             pdMS_TO_TICKS(10000));

        if (bits & ETH_GOT_IP_BIT) {
            ESP_LOGI(TAG, "Ethernet connected successfully");
            // lv_obj_add_flag(ui_etherst, LV_OBJ_FLAG_HIDDEN);
            return ESP_OK;
        } else {
            ESP_LOGE(TAG, "Ethernet connection timeout");
            eth_status = ETH_ERROR;
            return ESP_ERR_TIMEOUT;
        }
    }
    
    return ret;
}

esp_err_t ethernet_stop(void)
{
    if (!eth_initialized) return ESP_OK;
    
    ESP_LOGI(TAG, "Stopping Ethernet...");
    
    // Temporarily disable always-on mode
    bool was_always_on = eth_always_on_enabled;
    eth_always_on_enabled = false;
    
    esp_eth_stop(eth_handles[0]);
    eth_connected = false;
    ethernet_connected = false;
    eth_status = ETH_DISCONNECTED;
    
    // Restore always-on mode after a delay
    eth_always_on_enabled = was_always_on;
    
    return ESP_OK;
}

esp_err_t ethernet_start_driver(void)
{
    return ethernet_start_internal();
}

void ethernet_disconnect(void)
{
    if (!eth_initialized || eth_port_cnt == 0) {
        return;
    }

    ESP_LOGI(TAG, "Disconnecting Ethernet...");
    
    // Temporarily disable always-on mode
    bool was_always_on = eth_always_on_enabled;
    eth_always_on_enabled = false;
    
    esp_eth_stop(eth_handles[0]);
    eth_connected = false;
    ethernet_connected = false;
    eth_status = ETH_DISCONNECTED;
    
    // Restore always-on mode
    eth_always_on_enabled = was_always_on;
}

// Function to enable/disable always-on mode manually
void ethernet_set_always_on(bool enable)
{
    if (enable && !eth_system_ready) {
        ESP_LOGW(TAG, "System not ready yet, always-on will be enabled automatically");
        return;
    }
    
    eth_always_on_enabled = enable;
    
    if (enable && eth_initialized && !eth_connected) {
        ESP_LOGI(TAG, "Always-on mode manually enabled: Starting Ethernet");
        
        // Create monitor task if it doesn't exist
        if (eth_monitor_task_handle == NULL) {
            BaseType_t task_ret = xTaskCreate(ethernet_monitor_task, "eth_monitor", 6144, NULL, 3, &eth_monitor_task_handle);
            if (task_ret != pdPASS) {
                ESP_LOGE(TAG, "Failed to create monitor task");
                return;
            }
        }
        
        ethernet_start_internal();
    } else if (!enable) {
        ESP_LOGI(TAG, "Always-on mode disabled");
    }
}

bool ethernet_get_always_on(void)
{
    return eth_always_on_enabled;
}

bool ethernet_is_connected(void)
{
    return eth_connected;
}

eth_status_t ethernet_get_status(void)
{
    return eth_status;
}

esp_netif_t* ethernet_get_netif(void)
{
    return eth_netif;
}

// Monitoring task for always-on functionality
static void ethernet_monitor_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Ethernet monitor task started (Always-on mode)");
    
    while (1) {
        // Check if always-on is still enabled
        if (!eth_always_on_enabled || !eth_system_ready) {
            vTaskDelay(pdMS_TO_TICKS(2000));
            continue;
        }

        // Verify initialization is still valid
        if (!eth_initialized || !eth_handles || eth_port_cnt == 0) {
            ESP_LOGE(TAG, "Ethernet initialization lost, monitor task exiting");
            break;
        }

        if (!eth_connected) {
            // Check if we need to reconnect
            EventBits_t bits = 0;
            if (s_eth_event_group) {
                bits = xEventGroupWaitBits(s_eth_event_group,
                                         ETH_FAIL_BIT,
                                         pdTRUE, // Clear on exit
                                         pdFALSE,
                                         pdMS_TO_TICKS(500));
            }
            
            if (bits & ETH_FAIL_BIT || eth_status == ETH_DISCONNECTED) {
                reconnect_attempts++;
                
                if (reconnect_attempts <= ETH_MAX_RECONNECT_ATTEMPTS) {
                    ESP_LOGI(TAG, "Reconnection attempt #%lu", reconnect_attempts);
                    
                    // Progressive delay: longer delays for repeated failures
                    uint32_t delay_ms = ETH_RECONNECT_DELAY_MS + (reconnect_attempts * 2000);
                    if (delay_ms > 20000) delay_ms = 20000; // Cap at 20 seconds
                    
                    vTaskDelay(pdMS_TO_TICKS(delay_ms));
                    
                    // Attempt to restart Ethernet
                    esp_err_t ret = ethernet_start_internal();
                    if (ret != ESP_OK) {
                        ESP_LOGW(TAG, "Reconnection attempt failed: %s", esp_err_to_name(ret));
                    }
                } else {
                    ESP_LOGW(TAG, "Max reconnection attempts reached, resetting counter");
                    reconnect_attempts = 0;
                    vTaskDelay(pdMS_TO_TICKS(30000)); // Wait 30 seconds
                }
            } else {
                // Check periodically for disconnection
                vTaskDelay(pdMS_TO_TICKS(3000));
            }
        } else {
            // Connection is healthy, check less frequently
            vTaskDelay(pdMS_TO_TICKS(10000));
        }
        
        // Yield to other tasks
        taskYIELD();
    }
    
    // Clean exit
    eth_monitor_task_handle = NULL;
    vTaskDelete(NULL);
}

// Cleanup function for proper shutdown
esp_err_t ethernet_cleanup(void)
{
    ESP_LOGI(TAG, "Cleaning up Ethernet...");
    
    // Disable always-on mode and system ready flag
    eth_always_on_enabled = false;
    eth_system_ready = false;
    
    // Stop and delete startup timer
    if (eth_startup_timer) {
        xTimerStop(eth_startup_timer, portMAX_DELAY);
        xTimerDelete(eth_startup_timer, portMAX_DELAY);
        eth_startup_timer = NULL;
    }
    
    // Stop monitor task
    if (eth_monitor_task_handle != NULL) {
        vTaskDelete(eth_monitor_task_handle);
        eth_monitor_task_handle = NULL;
    }
    
    // Stop Ethernet
    if (eth_initialized && eth_handles && eth_port_cnt > 0) {
        esp_eth_stop(eth_handles[0]);
    }
    
    // Unregister event handlers
    esp_event_handler_unregister(ETH_EVENT, ESP_EVENT_ANY_ID, &eth_event_handler);
    esp_event_handler_unregister(IP_EVENT, IP_EVENT_ETH_GOT_IP, &got_ip_event_handler);
    
    // Cleanup network interface in correct order
    if (eth_netif_glue) {
        esp_eth_del_netif_glue(eth_netif_glue);
        eth_netif_glue = NULL;
    }
    
    if (eth_netif) {
        esp_netif_destroy(eth_netif);
        eth_netif = NULL;
    }
    
    // Reset state
    eth_connected = false;
    ethernet_connected = false;
    eth_initialized = false;
    eth_status = ETH_DISCONNECTED;
    reconnect_attempts = 0;
    
    // Delete event group
    if (s_eth_event_group) {
        vEventGroupDelete(s_eth_event_group);
        s_eth_event_group = NULL;
    }
    
    ESP_LOGI(TAG, "Ethernet cleanup completed");
    return ESP_OK;
}

// Legacy task function for backward compatibility
void ethernet_task(void *pvParameters)
{
    // Redirect to the new monitor task
    ethernet_monitor_task(pvParameters);
}