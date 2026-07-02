// access.h - Header file for Access Configuration Management

#ifndef ACCESS_H
#define ACCESS_H

#include "esp_err.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Communication modes
typedef enum {
    ACCESS_MODE_HTTPS = 0,
    ACCESS_MODE_MQTT = 1,
    ACCESS_MODE_HTTP = 2
} access_mode_t;

// URL types
typedef enum {
    ACCESS_URL_HEARTBEAT = 0,
    ACCESS_URL_USERCOUNT = 1,
    ACCESS_URL_USERDETAILS = 2,
    ACCESS_URL_ATTENDANCE = 3
} access_url_type_t;

typedef enum {
    ACCESS_DEVICE_MODE_SERVER = 0,
    ACCESS_DEVICE_MODE_MANUAL = 1
} access_device_mode_t;

/**
 * @brief Initialize access configuration system
 * 
 * @return esp_err_t ESP_OK on success
 */
esp_err_t access_config_init(void);
uint8_t access_get_device_mode(void);

esp_err_t access_set_device_mode(uint8_t mode);
const char* access_get_device_mode_string(void);
// bool access_is_manual_enroll_enabled(void);
/**
 * @brief Save current configuration to NVS
 * 
 * @return esp_err_t ESP_OK on success
 */
esp_err_t access_config_save(void);

/**
 * @brief Cleanup configuration system
 */
void access_config_cleanup(void);

/**
 * @brief Get current communication mode
 * 
 * @return uint8_t Current mode (0=HTTPS, 1=MQTT, 2=HTTP)
 */
uint8_t access_get_communication_mode(void);

/**
 * @brief Set communication mode
 * 
 * @param mode Communication mode (0=HTTPS, 1=MQTT, 2=HTTP)
 * @return esp_err_t ESP_OK on success
 */
esp_err_t access_set_communication_mode(uint8_t mode);

/**
 * @brief Get heartbeat server URL
 * 
 * @return const char* Heartbeat URL
 */
const char* access_get_heartbeat_url(void);

/**
 * @brief Set heartbeat server URL
 * 
 * @param url Heartbeat server URL
 * @return esp_err_t ESP_OK on success
 */
esp_err_t access_set_heartbeat_url(const char* url);

/**
 * @brief Get user count URL
 * 
 * @return const char* User count URL
 */
const char* access_get_usercount_url(void);

/**
 * @brief Set user count URL
 * 
 * @param url User count URL
 * @return esp_err_t ESP_OK on success
 */
esp_err_t access_set_usercount_url(const char* url);

/**
 * @brief Get user details URL
 * 
 * @return const char* User details URL
 */
const char* access_get_userdetails_url(void);

/**
 * @brief Set user details URL
 * 
 * @param url User details URL
 * @return esp_err_t ESP_OK on success
 */
esp_err_t access_set_userdetails_url(const char* url);

/**
 * @brief Get attendance posting URL
 * 
 * @return const char* Attendance URL
 */
const char* access_get_attendance_url(void);

/**
 * @brief Set attendance posting URL
 * 
 * @param url Attendance URL
 * @return esp_err_t ESP_OK on success
 */
esp_err_t access_set_attendance_url(const char* url);

/**
 * @brief Get current mode as string
 * 
 * @return const char* Mode string ("HTTPS", "MQTT", "HTTP")
 */
const char* access_get_mode_string(void);

/**
 * @brief Get URL by type
 * 
 * @param type URL type
 * @return const char* URL string or NULL if invalid type
 */
const char* access_get_url_by_type(access_url_type_t type);

/**
 * @brief Print current configuration to log
 */
void access_config_print(void);

/**
 * @brief Get MQTT broker URL
 * 
 * @return const char* MQTT broker URL
 */
const char* access_get_mqtt_broker_url(void);

/**
 * @brief Set MQTT broker URL
 * 
 * @param url MQTT broker URL
 * @return esp_err_t ESP_OK on success
 */
esp_err_t access_set_mqtt_broker_url(const char* url);

/**
 * @brief Reset configuration to default values
 * 
 * @return esp_err_t ESP_OK on success
 */
esp_err_t access_config_reset_defaults(void);

#ifdef __cplusplus
}
#endif

#endif // ACCESS_H