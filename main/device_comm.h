/*
 * Device Communication Module for Access Control System
 * Always-on device-to-device communication integrated with fingerprint/RFID system
 */

#ifndef DEVICE_COMM_H
#define DEVICE_COMM_H

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Configuration
#define MAX_PEERS 10
#define MAX_STORED_RECORDS 100
#define ACCESS_CONTROL_PORT 8080
#define DISCOVERY_PORT 8081

// Device Communication Configuration
typedef struct {
    uint8_t device_id;              // Unique device identifier (1, 2, 3, etc.)
    uint16_t door1_gpio;            // GPIO for door 1 trigger (0 = disabled)
    uint16_t door2_gpio;            // GPIO for door 2 trigger (0 = disabled)
} device_comm_config_t;

// Access record structure for device communication
typedef struct {
    char user_id[11];       
    char timestamp[7];      
    int door;        
    uint8_t status;      
    uint8_t access_level;  
    uint8_t source_device;  
} device_access_record_t;

// Peer device info
typedef struct {
    char ip_address[16];
    uint8_t device_id;
    bool is_active;
    uint32_t last_seen;
} peer_device_t;

// Access Types (for MQTT integration)
typedef enum {
    DEVICE_ACCESS_TYPE_FINGERPRINT = 0,
    DEVICE_ACCESS_TYPE_RFID = 1,
    DEVICE_ACCESS_TYPE_PIN = 2,
    DEVICE_ACCESS_TYPE_FACE = 3
} device_access_type_t;

// Callback function types
typedef void (*device_comm_data_received_callback_t)(const char* data, const char* peer_ip);
typedef void (*device_comm_peer_discovered_callback_t)(uint8_t device_id, const char* ip_address);

/**
 * @brief Initialize and start device communication system (always on)
 * @param config Device communication configuration
 * @return esp_err_t ESP_OK on success
 */
esp_err_t device_comm_init_and_start(device_comm_config_t *config);

/**
 * @brief Send access event to peer devices (call from fingerprint/RFID handlers)
 * @param user_id User identifier (fingerprint ID, RFID, etc.)
 * @param door Door number
 * @param access_type "FINGERPRINT", "RFID", "PIN", etc.
 * @return esp_err_t ESP_OK on success
 */
esp_err_t device_comm_send_access_event(const char* user_id, uint8_t door, const char* access_type);

/**
 * @brief Get list of discovered peer devices
 * @param peers Buffer to store peer list
 * @param max_peers Maximum number of peers to return
 * @return int Number of peers returned
 */
int device_comm_get_peer_list(peer_device_t* peers, int max_peers);

/**
 * @brief Get number of discovered peers
 * @return int Number of discovered peers
 */
int device_comm_get_peer_count(void);

/**
 * @brief Get device's current IP address
 * @param ip_buffer Buffer to store IP address
 * @param buffer_size Buffer size
 * @return esp_err_t ESP_OK on success
 */
esp_err_t device_comm_get_current_ip(char* ip_buffer, size_t buffer_size);

/**
 * @brief Set callback for received data from peer devices
 * @param callback Callback function
 */
void device_comm_set_data_callback(device_comm_data_received_callback_t callback);

/**
 * @brief Set callback for peer device discovery
 * @param callback Callback function
 */
void device_comm_set_discovery_callback(device_comm_peer_discovered_callback_t callback);

/**
 * @brief Get stored access records from peer devices
 * @param records Buffer to store records
 * @param max_records Maximum number of records to return
 * @return int Number of records returned
 */
int device_comm_get_peer_records(device_access_record_t* records, int max_records);

/**
 * @brief Send command to specific peer device
 * @param peer_device_id Target device ID
 * @param command Command string
 * @return esp_err_t ESP_OK on success
 */
esp_err_t device_comm_send_command_to_peer(uint8_t peer_device_id, const char* command);

/**
 * @brief Send unlock command to specific device
 * @param peer_device_id Target device ID
 * @param door_number Door to unlock
 * @param duration_seconds How long to keep unlocked
 * @return esp_err_t ESP_OK on success
 */
esp_err_t device_comm_unlock_remote_door(uint8_t peer_device_id, uint8_t door_number, uint8_t duration_seconds);

/**
 * @brief Get device communication status
 * @return true if running
 */
bool device_comm_is_active(void);

#ifdef __cplusplus
}
#endif

#endif // DEVICE_COMM_H