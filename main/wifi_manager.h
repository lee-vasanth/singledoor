/* WiFi Manager Header File
 * Simplified version without custom structures
 */

#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include "esp_err.h"
#include "esp_wifi.h"
// #include "esp_wifi_remote.h"

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "gui.h"
#include "nvs_flash.h"
#include "nvs.h"

// NVS storage keys
#define WIFI_NVS_NAMESPACE "wifi_config"
#define WIFI_NVS_SSID_KEY "ssid"
#define WIFI_NVS_PASSWORD_KEY "password"
#define WIFI_NVS_AUTO_CONNECT_KEY "auto_connect"
#ifdef __cplusplus
extern "C" {
#endif



#define WIFI_CONNECT_TIMEOUT_MS 10000
#define MAXIMUM_RETRY 5
#define MAX_SCAN_NETWORKS 20
typedef struct {
    char ssid[33];
    int8_t rssi;
    wifi_auth_mode_t authmode;
    uint8_t channel;
} wifi_network_info_t;
/**
 * @brief Initialize WiFi manager
 * @return ESP_OK on success, error code otherwise
 */
typedef enum {
    WIFI_CONNECT_SUCCESS = 0,
    WIFI_CONNECT_WRONG_PASSWORD,
    WIFI_CONNECT_NETWORK_NOT_FOUND,
    WIFI_CONNECT_TIMEOUT,
    WIFI_CONNECT_UNKNOWN_ERROR
} wifi_connect_result_t;


// WiFi credential structure
typedef struct {
    char ssid[33];
    char password[64];
    bool auto_connect_enabled;
} wifi_credentials_t;
// static nvs_handle_t wifi_nvs_handle = 0;
// static bool wifi_nvs_initialized = false;
// static wifi_credentials_t saved_credentials = {0};
// static bool credentials_loaded = false;

esp_err_t wifi_init(void);

// Function declarations
esp_err_t wifi_save_credentials(const char *ssid, const char *password);
esp_err_t wifi_load_credentials(wifi_credentials_t *credentials);
esp_err_t wifi_clear_credentials(void);
esp_err_t wifi_set_auto_connect(bool enabled);
bool wifi_get_auto_connect(void);
esp_err_t wifi_auto_connect(void);
wifi_connect_result_t wifi_connect_with_result(const char *ssid, const char *password);
bool wifi_has_saved_credentials(void);
  void flow_start_deferred_cb(TimerHandle_t xTimer);
// wifi_manager.h

void flow_start_task(void *param);
void start_wifi_auto_connect_task(void);
esp_err_t wifi_try_auto_connect_on_startup(void);
// 2. Add to wifi_manager.c - NVS credential management
// static void wifi_event_handler(void* arg, esp_event_base_t event_base,int32_t event_id, void* event_data);
void wifi_event_handler(void* arg, esp_event_base_t event_base,int32_t event_id, void* event_data);
// Function declarations
wifi_connect_result_t wifi_connect_with_result(const char *ssid, const char *password);
const char* wifi_get_disconnect_reason_string(uint8_t reason);



/**
 * @brief Connect to WiFi network
 * @param ssid WiFi network name
 * @param password WiFi password (can be NULL for open networks)
 * @return ESP_OK on success, error code otherwise
 */
esp_err_t wifi_connect(const char *ssid, const char *password);
esp_err_t wifi_stop(void);
esp_err_t wifi_start(void);
bool wifi_is_initialized(void);

/**
 * @brief Check if WiFi is connected
 * @return true if connected, false otherwise
 */
bool wifi_is_connected(void);

/**
 * @brief Scan and display available WiFi networks
 * Shows networks in a formatted table with SSID, RSSI, Channel, and Security
 * @return ESP_OK on success, error code otherwise
 */
void wifi_auto_connect_task(void *pvParameters);
esp_err_t wifi_scan_available_networks(void);
esp_err_t wifi_get_network_list(wifi_network_info_t *networks, uint16_t max_networks, uint16_t *found_networks);
/**
 * @brief Simple WiFi scan function (for compatibility)
 * Calls wifi_scan_available_networks() internally
 */
void wifi_scan(void);

#ifdef __cplusplus
}
#endif

#endif // WIFI_MANAGER_H