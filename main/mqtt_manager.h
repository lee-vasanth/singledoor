/*
 * Enhanced MQTT Manager with Device Communication Support
 * BACKWARD COMPATIBLE - All existing functions preserved
 * Additional device communication features added
 */

#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

#include "esp_err.h"
#include "mqtt_client.h"
#include <stdbool.h>
#include <stdint.h>
#include "esp_http_client.h"

#ifdef __cplusplus
extern "C" {
#endif

// MQTT Configuration
#define MQTT_BROKER_URI "mqtt://mqtt.fieldseasy.com:1883"
#define MQTT_BROKER_URI_BACKUP "mqtt://mqtt.fieldseasy.com:1883"
#define MQTT_CLIENT_ID_PREFIX "ACCESS_DEVICE_"
#define MQTT_USERNAME "iot-device"
#define MQTT_PASSWORD "Senzr123"

// MQTT Topics - Unified structure
#define MQTT_TOPIC_BASE "access_control"
#define MQTT_TOPIC_ACCESS_LOGS "access_control/logs"
#define MQTT_TOPIC_DEVICE_STATUS "access_control/device_status"
#define MQTT_TOPIC_DEVICE_DISCOVERY "access_control/device_discovery"
#define MQTT_TOPIC_DEVICE_COMMAND "access_control/command"
#define MQTT_TOPIC_POST_CALL_WIFI "esp32/post_callscanner/data/wifi"
#define MQTT_TOPIC_POST_CALL_ETHERNET "esp32/post_callscanner/data/ethernet"

// Local MQTT Config
#define DEVICE_ID1 "ESP32P4_FINGER"
#define LOCATION "Entrance"

// Connection Types
typedef enum {
    MQTT_CONNECTION_WIFI,
    MQTT_CONNECTION_ETHERNET,
    MQTT_CONNECTION_BOTH
} mqtt_connection_type_t;

// MQTT Status
typedef enum {
    MQTT_STATE_DISCONNECTED,
    MQTT_STATE_CONNECTING,
    MQTT_STATE_CONNECTED
} mqtt_state_t;

// Message Types
typedef enum {
    MQTT_MSG_ACCESS_LOG,
    MQTT_MSG_DEVICE_STATUS,
    MQTT_MSG_DISCOVERY,
    MQTT_MSG_COMMAND,
    MQTT_MSG_POST_CALL
} mqtt_message_type_t;

// Access Types
typedef enum {
    ACCESS_TYPE_FINGERPRINT,
    ACCESS_TYPE_RFID,
    ACCESS_TYPE_PIN,
    ACCESS_TYPE_FACE
} access_type_t;

typedef enum {
    MQTT_ACCESS_GRANTED = 1,
    MQTT_ACCESS_DENIED = 0
} access_status_t;

// Callback for received MQTT messages
typedef void (*mqtt_data_callback_t)(const char* topic, const char* data, int data_len);

// Device discovery callback
typedef void (*device_discovery_callback_t)(uint8_t device_id, const char* ip_address);

// Command callback
typedef void (*command_callback_t)(const char* command, const char* params);

// === EXISTING FUNCTIONS - KEEP UNCHANGED FOR BACKWARD COMPATIBILITY ===

/**
 * @brief Initialize MQTT client for WiFi
 * @return esp_err_t ESP_OK on success, other values on failure
 */
esp_err_t mqtt_init(void);

/**
 * @brief Initialize MQTT client for Ethernet
 * @return esp_err_t ESP_OK on success, other values on failure
 */
esp_err_t mqtt_init_ethernet(void);

/**
 * @brief Check if WiFi MQTT client is connected
 * @return true if connected, false otherwise
 */
bool mqtt_is_connected(void);

/**
 * @brief Check if Ethernet MQTT client is connected
 * @return true if connected, false otherwise
 */
bool mqtt_is_connected_ethernet(void);

/**
 * @brief Send post_call data to HTTPS server via WiFi
 * @param url Server URL
 * @param data post_call code content string
 * @param is_duplicate Whether this post_call code is a duplicate
 * @return esp_err_t ESP_OK on success, other values on failure
 */
esp_err_t send_post_call_to_https_server(const char *url, const char *data, bool is_duplicate);

/**
 * @brief Send post_call data to HTTPS server via Ethernet
 * @param url Server URL
 * @param data post_call code content string
 * @param is_duplicate Whether this post_call code is a duplicate
 * @return esp_err_t ESP_OK on success, other values on failure
 */
esp_err_t send_post_call_to_https_server_ethernet(const char *url, const char *data, bool is_duplicate);

/**
 * @brief Publish post_call code data with duplicate info via WiFi (MQTT + HTTPS)
 * @param url Server URL
 * @param data post_call code content string
 * @param is_duplicate Whether this post_call code is a duplicate
 * @return esp_err_t ESP_OK on success, other values on failure
 */
esp_err_t mqtt_publish_post_call_with_info(const char *url, const char *data, bool is_duplicate);

/**
 * @brief Publish post_call code data with duplicate info via Ethernet (MQTT + HTTPS)
 * @param url Server URL
 * @param data post_call code content string
 * @param is_duplicate Whether this post_call code is a duplicate
 * @return esp_err_t ESP_OK on success, other values on failure
 */
esp_err_t mqtt_publish_post_call_with_info_ethernet(const char *url, const char *data, bool is_duplicate);

/**
 * @brief Send post_call data to HTTPS server via specified connection
 * @param url Server URL
 * @param data post_call code content string
 * @param is_duplicate Whether this post_call code is a duplicate
 * @param use_ethernet true to use Ethernet, false to use WiFi
 * @return esp_err_t ESP_OK on success, other values on failure
 */
esp_err_t send_post_call_to_https_server_via_connection(const char *url, const char *data, bool is_duplicate, bool use_ethernet);

/**
 * @brief Publish a request payload to the local MQTT broker on the device-specific request topic.
 * @param payload JSON request payload string
 * @return esp_err_t ESP_OK on success
 */
esp_err_t mqtt_publish_request(const char *payload);

// === HTTPS EVENT HANDLER - EXISTING ===
esp_err_t https_event_handler(esp_http_client_event_t *evt);

// === NEW DEVICE COMMUNICATION FEATURES - OPTIONAL TO USE ===

/**
 * @brief Initialize device communication features (OPTIONAL)
 * Call this only if you want to use device-to-device communication
 * @param device_id Unique device identifier
 * @return esp_err_t ESP_OK on success
 */
esp_err_t mqtt_device_communication_init(uint8_t device_id);

/**
 * @brief Enable device discovery and status reporting (OPTIONAL)
 * @return esp_err_t ESP_OK on success
 */
esp_err_t mqtt_device_communication_start(void);

// === OPTIONAL CALLBACK REGISTRATION ===

/**
 * @brief Set data callback for MQTT messages (OPTIONAL)
 * @param callback Function to call when data is received
 * @return esp_err_t ESP_OK on success
 */
esp_err_t mqtt_set_data_callback(mqtt_data_callback_t callback);

/**
 * @brief Set device discovery callback (OPTIONAL)
 * @param callback Function to call when device is discovered
 * @return esp_err_t ESP_OK on success
 */
esp_err_t mqtt_set_discovery_callback(device_discovery_callback_t callback);

/**
 * @brief Set command callback (OPTIONAL)
 * @param callback Function to call when command is received
 * @return esp_err_t ESP_OK on success
 */
esp_err_t mqtt_set_command_callback(command_callback_t callback);

// === OPTIONAL DEVICE COMMUNICATION FUNCTIONS ===

/**
 * @brief Publish access event (OPTIONAL - for enhanced logging)
 * @param user_id User identifier
 * @param access_type Type of access used
 * @param status Access granted or denied
 * @param door_id Door identifier
 * @param timestamp Event timestamp
 * @param use_ethernet true for Ethernet, false for WiFi
 * @return esp_err_t ESP_OK on success
 */
esp_err_t mqtt_publish_access_event(const char* user_id, 
                                   access_type_t access_type,
                                   int status,
                                   uint8_t door_id,
                                   const char* timestamp,
                                   bool use_ethernet);

/**
 * @brief Publish device status (OPTIONAL)
 * @param device_ip Device IP address
 * @param peer_count Number of connected peers
 * @param use_ethernet true for Ethernet, false for WiFi
 * @return esp_err_t ESP_OK on success
 */
esp_err_t mqtt_publish_device_status(const char* device_ip, 
                                    uint8_t peer_count,
                                    bool use_ethernet);

/**
 * @brief Publish device discovery message (OPTIONAL)
 * @param device_id Device ID to announce
 * @param device_ip Device IP address
 * @param use_ethernet true for Ethernet, false for WiFi
 * @return esp_err_t ESP_OK on success
 */
esp_err_t mqtt_publish_discovery(uint8_t device_id, 
                                const char* device_ip,
                                bool use_ethernet);

/**
 * @brief Send command to specific device (OPTIONAL)
 * @param target_device_id Target device ID
 * @param command Command string
 * @param params Command parameters (JSON format)
 * @param use_ethernet true for Ethernet, false for WiFi
 * @return esp_err_t ESP_OK on success
 */
esp_err_t mqtt_send_command(uint8_t target_device_id,
                           const char* command,
                           const char* params,
                           bool use_ethernet);

esp_err_t mqtt_publish_to_topic(const char *topic, const char *payload);

// === UTILITY FUNCTIONS ===

/**
 * @brief Get device IP address
 * @param ip_str Buffer to store IP string
 * @param size Buffer size
 * @param use_ethernet true for Ethernet IP, false for WiFi IP
 */
void get_device_ip(char *ip_str, size_t size, bool use_ethernet);

/**
 * @brief Get current timestamp
 * @param timestamp Buffer to store timestamp
 * @param size Buffer size
 */
static void get_timestamp_1(char *timestamp, size_t size);

#ifdef __cplusplus
}
#endif

#endif // MQTT_MANAGER_H