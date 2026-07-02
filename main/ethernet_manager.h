/* Ethernet Manager for ESP32-P4 QR Scanner
 * Mirrors WiFi Manager functionality for Ethernet connectivity
 */

#ifndef ETHERNET_MANAGER_H
#define ETHERNET_MANAGER_H

#include <stdbool.h>
#include "esp_err.h"
#include "esp_netif.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Ethernet connection status
 */
typedef enum {
    ETH_DISCONNECTED,
    ETH_CONNECTING,
    ETH_CONNECTED,
    ETH_ERROR
} eth_status_t;

/**
 * @brief Initialize Ethernet driver and network interface
 * 
 * @return ESP_OK on success, ESP_FAIL on failure
 */
esp_err_t ethernet_init(void);

/**
 * @brief Start Ethernet connection
 * 
 * @return ESP_OK on success, ESP_FAIL on failure
 */
esp_err_t ethernet_connect(void);

/**
 * @brief Stop Ethernet connection
 */
void ethernet_disconnect(void);
esp_err_t ethernet_stop(void);
esp_err_t ethernet_start_driver(void);

/**
 * @brief Check if Ethernet is connected
 * 
 * @return true if connected, false otherwise
 */
bool ethernet_is_connected(void);

/**
 * @brief Get current Ethernet connection status
 * 
 * @return eth_status_t Current status
 */
eth_status_t ethernet_get_status(void);

/**
 * @brief Get Ethernet network interface handle
 * 
 * @return esp_netif_t* Network interface handle or NULL if not available
 */
esp_netif_t* ethernet_get_netif(void);

/**
 * @brief Ethernet task for background operations
 * 
 * @param pvParameters Task parameters (unused)
 */
void ethernet_task(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif // ETHERNET_MANAGER_H