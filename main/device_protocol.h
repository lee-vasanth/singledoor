#ifndef DEVICE_PROTOCOL_H
#define DEVICE_PROTOCOL_H

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Credential type mappings according to Section V of the V1.0.6 spec
#define CRED_TYPE_QR_TRANSPARENT 100
#define CRED_TYPE_QR_STATIC      101
#define CRED_TYPE_QR_DYNAMIC     103
#define CRED_TYPE_CARD           200
#define CRED_TYPE_CARD_CPU       201
#define CRED_TYPE_CARD_SECTOR    202
#define CRED_TYPE_FACE           300
#define CRED_TYPE_PASSWORD       400
#define CRED_TYPE_FINGERPRINT    500
#define CRED_TYPE_BLUETOOTH      600
#define CRED_TYPE_LICENSE_PLATE  700
#define CRED_TYPE_EXIT_BUTTON    800

// Result Codes (Appendix Section)
#define CODE_SUCCESS             "000000"
#define CODE_NO_DATA             "200000"
#define CODE_FORMAT_ERROR        "200001"
#define CODE_REFRESH_FAILED      "200002"
#define CODE_CANNOT_MODIFY       "300000"

/**
 * @brief Initialize the V1.0.6 Device Protocol module.
 * @return esp_err_t ESP_OK on success
 */
esp_err_t device_protocol_init(void);

/**
 * @brief Start background tasks or triggers associated with the protocol.
 * @return esp_err_t ESP_OK on success
 */
esp_err_t device_protocol_start(void);

/**
 * @brief Dynamically query the device's factory MAC address and format it as the unique UUID.
 * @param buffer Output buffer (minimum 13 bytes)
 * @param buffer_size Size of the output buffer
 * @return esp_err_t ESP_OK on success
 */
esp_err_t device_protocol_get_uuid(char *buffer, size_t buffer_size);

/**
 * @brief Parse and execute downlink commands on access_device/v1/cmd/{uuid}/xxxx topics.
 * @param topic The exact MQTT topic on which the command was received
 * @param payload The raw JSON command message body
 * @param payload_len Length of the message payload
 */
void device_protocol_handle_command(const char *topic, const char *payload, int payload_len);

/**
 * @brief Parse and process event replies from the platform on access_device/v1/event/{uuid}/yyyy_reply.
 * @param topic The exact MQTT topic
 * @param payload The raw JSON event reply body
 * @param payload_len Length of the reply payload
 */
void device_protocol_handle_event_reply(const char *topic, const char *payload, int payload_len);

/**
 * @brief Publish connection report event connect (uplink) to the platform.
 * @return esp_err_t ESP_OK on success
 */
esp_err_t device_protocol_publish_event_connect(void);

/**
 * @brief Publish passage access event (uplink) to the platform in real-time.
 * @param user_id Whitelist ID if verified, or "-1" for unauthorized
 * @param type Permission credential type (e.g. 200 = card, 500 = fingerprint)
 * @param code The scanned card number or template data
 * @param result Verification result (1 = Access Granted, 0 = Access Denied)
 * @param gate_index Gate number (e.g. "01")
 * @return esp_err_t ESP_OK on success
 */
esp_err_t device_protocol_publish_event_access(const char *user_id, int type, const char *code, int result, const char *gate_index);

/**
 * @brief Publish alarm status report (uplink) to the platform.
 * @param alarm_name Specific alarm point name
 * @param alarm_model Equipment model description
 * @param state_type State event category
 * @param state_value State status code or details
 * @return esp_err_t ESP_OK on success
 */
esp_err_t device_protocol_publish_event_alarm(int type, int value, const char *gate_index);

extern bool g_device_disabled;

/**
 * @brief Publish real-time online verification event (uplink) to the platform.
 * @param type Permission credential type (e.g. 200 = card, 500 = fingerprint)
 * @param code The scanned card number or template data
 * @param gate_index Gate number (e.g. "01")
 * @return esp_err_t ESP_OK on success
 */
esp_err_t device_protocol_publish_event_access_online(int type, const char *code, const char *gate_index);

#ifdef __cplusplus
}
#endif

#endif // DEVICE_PROTOCOL_H
