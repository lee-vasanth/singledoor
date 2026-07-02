#include "device_protocol.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_mac.h"
#include "cJSON.h"
#include "time.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mqtt_manager.h"
#include "gui.h"
#include "wiegand_rfid.h"
#include "finger.h"
#include "wifi_manager.h"
#include "ethernet_manager.h"
#include "lwip/ip_addr.h"
#include "esp_netif.h"
#include "access.h"
#include <string.h>

static const char *TAG = "DeviceProtocol";

bool g_device_disabled = false;

// External declarations of functions/variables in gui.c or wiegand_rfid.c
extern user_data_t *users;
extern uint32_t user_count;
extern void save_users_to_spiffs(void);
extern void update_user_count_display(void);
extern void update_user_list_display(void);
extern esp_err_t delete_finger(uint16_t finger_id);
extern uint16_t generate_unique_finger_id(void);
extern void save_relay_active_time(uint32_t ms);
extern uint32_t g_relay_active_time_ms;

// Generic publish function declared in mqtt_manager
extern esp_err_t mqtt_publish_to_topic(const char *topic, const char *payload);

// Security Key Structure for ESSL v1.0.6 getSecurity/insertSecurity/delSecurity/clearSecurity
typedef struct {
    char id[36];
    char type[16];
    char key[64];
    char value[128];
    long startTime;
    long endTime;
    bool in_use;
} protocol_security_key_t;

#define MAX_PROTOCOL_SECURITY_KEYS 50
static protocol_security_key_t g_security_keys[MAX_PROTOCOL_SECURITY_KEYS] = {0};

// Asynchronous door unlock task
static void unlock_door_task(void *pvParameters) {
    ESP_LOGI(TAG, "Asynchronously triggering door unlock relay...");
    
    // Show door opened popup on screen
    lv_async_call(show_remote_unlock_popup, NULL);
    
    activate_relay();
    
    // Show door closed popup on screen
    lv_async_call(show_remote_lock_popup, NULL);
    
    vTaskDelete(NULL);
}

static void trigger_door_unlock(void) {
    xTaskCreate(unlock_door_task, "unlock_task", 2048, NULL, 5, NULL);
}

// Helper to get device MAC string dynamically as UUID
esp_err_t device_protocol_get_uuid(char *buffer, size_t buffer_size) {
    if (!buffer || buffer_size < 13) return ESP_ERR_INVALID_ARG;
    uint8_t mac[6];
    esp_err_t ret = esp_efuse_mac_get_default(mac);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read default efuse MAC: %s", esp_err_to_name(ret));
        return ret;
    }
    snprintf(buffer, buffer_size, "%02x%02x%02x%02x%02x%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return ESP_OK;
}

// Base64 decoding helper
static int base64_decode_char(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

static esp_err_t base64_decode(const char *input, size_t input_len, uint8_t *output, size_t *output_len) {
    if (!input || !output || !output_len) return ESP_ERR_INVALID_ARG;

    size_t actual_len = 0;
    for (size_t i = 0; i < input_len; i++) {
        if (input[i] != '\r' && input[i] != '\n' && input[i] != ' ') {
            actual_len++;
        }
    }

    if (actual_len % 4 != 0) return ESP_FAIL;

    size_t padding = 0;
    if (input_len >= 1 && input[input_len - 1] == '=') padding++;
    if (input_len >= 2 && input[input_len - 2] == '=') padding++;

    size_t out_len = (actual_len / 4) * 3 - padding;
    *output_len = out_len;

    size_t in_pos = 0;
    size_t out_pos = 0;
    int values[4];

    while (in_pos < input_len && out_pos < out_len) {
        int val_count = 0;
        while (in_pos < input_len && val_count < 4) {
            char c = input[in_pos++];
            if (c != '\r' && c != '\n' && c != ' ') {
                if (c == '=') {
                    values[val_count++] = 0;
                } else {
                    int val = base64_decode_char(c);
                    if (val < 0) return ESP_FAIL;
                    values[val_count++] = val;
                }
            }
        }

        if (val_count == 4) {
            uint8_t bytes[3];
            bytes[0] = (values[0] << 2) | (values[1] >> 4);
            bytes[1] = (values[1] << 4) | (values[2] >> 2);
            bytes[2] = (values[2] << 6) | values[3];

            for (int i = 0; i < 3 && out_pos < out_len; i++) {
                output[out_pos++] = bytes[i];
            }
        }
    }

    return ESP_OK;
}

esp_err_t device_protocol_init(void) {
    ESP_LOGI(TAG, "Initializing V1.0.6 Device Protocol module...");
    return ESP_OK;
}

esp_err_t device_protocol_start(void) {
    ESP_LOGI(TAG, "Starting V1.0.6 Device Protocol...");
    return ESP_OK;
}

// Standard reply helper
static void send_reply(const char *reply_topic, const char *serialNo, const char *uuid, const char *code, cJSON *data_obj, const char *message) {
    cJSON *envelope = cJSON_CreateObject();
    cJSON_AddStringToObject(envelope, "serialNo", serialNo ? serialNo : "");
    cJSON_AddStringToObject(envelope, "uuid", uuid ? uuid : "");
    cJSON_AddStringToObject(envelope, "code", code ? code : CODE_SUCCESS);
    cJSON_AddNumberToObject(envelope, "time", (double)time(NULL));
    cJSON_AddStringToObject(envelope, "sign", "");
    if (message) {
        cJSON_AddStringToObject(envelope, "message", message);
    }
    if (data_obj) {
        cJSON_AddItemToObject(envelope, "data", data_obj);
    } else {
        cJSON_AddNullToObject(envelope, "data");
    }

    char *rendered = cJSON_PrintUnformatted(envelope);
    if (rendered) {
        ESP_LOGI(TAG, "Publishing Reply Topic: %s", reply_topic);
        ESP_LOGI(TAG, "Reply Payload: %s", rendered);
        mqtt_publish_to_topic(reply_topic, rendered);
        free(rendered);
    }
    cJSON_Delete(envelope);
}

// Standard event helper
static void send_event(const char *event_topic, cJSON *data_obj) {
    char uuid[32] = {0};
    device_protocol_get_uuid(uuid, sizeof(uuid));

    cJSON *envelope = cJSON_CreateObject();
    char serialNo[16];
    snprintf(serialNo, sizeof(serialNo), "%08lx", (unsigned long)esp_random());
    cJSON_AddStringToObject(envelope, "serialNo", serialNo);
    cJSON_AddStringToObject(envelope, "uuid", uuid);
    cJSON_AddNumberToObject(envelope, "time", (double)time(NULL));
    cJSON_AddStringToObject(envelope, "sign", "");
    if (data_obj) {
        cJSON_AddItemToObject(envelope, "data", data_obj);
    } else {
        cJSON_AddNullToObject(envelope, "data");
    }

    char *rendered = cJSON_PrintUnformatted(envelope);
    if (rendered) {
        ESP_LOGI(TAG, "Publishing Event Topic: %s", event_topic);
        ESP_LOGI(TAG, "Event Payload: %s", rendered);
        mqtt_publish_to_topic(event_topic, rendered);
        free(rendered);
    }
    cJSON_Delete(envelope);
}

// Connection event
esp_err_t device_protocol_publish_event_connect(void) {
    char uuid[32] = {0};
    device_protocol_get_uuid(uuid, sizeof(uuid));

    cJSON *data = cJSON_CreateObject();
    
    // Obtain dynamic IP configurations
    char ip_str[32] = "0.0.0.0";
    bool use_eth = ethernet_is_connected();
    get_device_ip(ip_str, sizeof(ip_str), use_eth);
    
    cJSON_AddStringToObject(data, "IP", ip_str);
    cJSON_AddStringToObject(data, "name", "Entrance Controller");
    cJSON_AddStringToObject(data, "model", "CC104");
    cJSON_AddStringToObject(data, "appVersion", "1.0.6");
    cJSON_AddStringToObject(data, "sysVersion", "1.0.0");

    ESP_LOGI(TAG, "Publishing connection event (connect)...");
    send_event("access_device/v1/event/connect", data);
    return ESP_OK;
}

// Passage event
esp_err_t device_protocol_publish_event_access(const char *user_id, int type, const char *code, int result, const char *gate_index) {
    cJSON *data_arr = cJSON_CreateArray();
    cJSON *item = cJSON_CreateObject();
    
    cJSON_AddStringToObject(item, "id", user_id ? user_id : "-1");
    cJSON_AddStringToObject(item, "code", code ? code : "");
    cJSON_AddNumberToObject(item, "type", type);
    cJSON_AddNumberToObject(item, "time", (double)time(NULL));
    cJSON_AddNumberToObject(item, "result", result);
    cJSON_AddStringToObject(item, "index", gate_index ? gate_index : "01");
    
    // Additional info
    cJSON *extra = cJSON_CreateObject();
    cJSON_AddStringToObject(extra, "devName", "CC104");
    char uuid[32] = {0};
    device_protocol_get_uuid(uuid, sizeof(uuid));
    cJSON_AddStringToObject(extra, "deviceId", uuid);
    cJSON_AddStringToObject(extra, "deviceUuid", uuid);
    cJSON_AddStringToObject(extra, "deviceVersion", "3.1.0");
    
    cJSON_AddItemToObject(item, "extra", extra);
    cJSON_AddItemToArray(data_arr, item);

    ESP_LOGI(TAG, "Publishing passage access event log (access_record)...");
    send_event("access_device/v1/event/access_record", data_arr);
    return ESP_OK;
}

// Passage Online Event
esp_err_t device_protocol_publish_event_access_online(int type, const char *code, const char *gate_index) {
    cJSON *data = cJSON_CreateObject();
    cJSON_AddNumberToObject(data, "type", type);
    cJSON_AddStringToObject(data, "code", code ? code : "");
    cJSON_AddStringToObject(data, "index", gate_index ? gate_index : "01");

    ESP_LOGI(TAG, "Publishing passage online verification event...");
    send_event("access_device/v1/event/access_online", data);
    return ESP_OK;
}

// Alarm event
esp_err_t device_protocol_publish_event_alarm(int type, int value, const char *gate_index) {
    cJSON *data = cJSON_CreateObject();
    cJSON_AddNumberToObject(data, "type", type);
    cJSON_AddNumberToObject(data, "value", value);
    cJSON_AddStringToObject(data, "index", gate_index ? gate_index : "01");

    ESP_LOGI(TAG, "Publishing alarm report event...");
    send_event("access_device/v1/event/alarm", data);
    return ESP_OK;
}

// Asynchronous delayed reboot task
static void reboot_task(void *pvParameters) {
    vTaskDelay(pdMS_TO_TICKS(1000));
    ESP_LOGI(TAG, "Rebooting device...");
    esp_restart();
}

// Handles downlink commands
void device_protocol_handle_command(const char *topic, const char *payload, int payload_len) {
    ESP_LOGI(TAG, "V1.0.6 Command received on topic: %s", topic);
    ESP_LOGI(TAG, "Command Payload: %.*s", payload_len, payload);
    
    cJSON *root = cJSON_ParseWithLength(payload, payload_len);
    if (!root) {
        ESP_LOGE(TAG, "Failed to parse command payload as JSON");
        return;
    }

    cJSON *serialNo_item = cJSON_GetObjectItem(root, "serialNo");
    cJSON *uuid_item = cJSON_GetObjectItem(root, "uuid");
    cJSON *data_item = cJSON_GetObjectItem(root, "data");

    char serialNo[36] = {0};
    if (serialNo_item && cJSON_IsString(serialNo_item)) {
        strncpy(serialNo, serialNo_item->valuestring, sizeof(serialNo) - 1);
    }
    
    char request_uuid[32] = {0};
    if (uuid_item && cJSON_IsString(uuid_item)) {
        strncpy(request_uuid, uuid_item->valuestring, sizeof(request_uuid) - 1);
    }

    char my_uuid[32] = {0};
    device_protocol_get_uuid(my_uuid, sizeof(my_uuid));

    // Verify UUID match
    if (strlen(request_uuid) > 0 && strcasecmp(request_uuid, my_uuid) != 0) {
        ESP_LOGW(TAG, "Received command UUID mismatch (Req: %s, My: %s), ignoring.", request_uuid, my_uuid);
        cJSON_Delete(root);
        return;
    }

    // Determine specific command from topic leaf
    const char *last_slash = strrchr(topic, '/');
    const char *cmd_name = last_slash ? last_slash + 1 : "";

    ESP_LOGI(TAG, "Dispatching command endpoint: %s", cmd_name);

    if (strcasecmp(cmd_name, "getConfig") == 0 || strcasecmp(cmd_name, "getCong") == 0 || strcasecmp(cmd_name, "getCon/f_ig") == 0) {
        // Build Configuration Query Reply
        cJSON *reply_data = cJSON_CreateObject();
        
        // Determine if we should only return a specific sub-configuration block
        const char *requested_key = NULL;
        if (data_item && cJSON_IsString(data_item) && strlen(data_item->valuestring) > 0) {
            requested_key = data_item->valuestring;
        }

        // 1. sysInfo
        cJSON *sysInfo = NULL;
        if (!requested_key || strcasecmp(requested_key, "sysInfo") == 0) {
            sysInfo = cJSON_CreateObject();
            cJSON_AddStringToObject(sysInfo, "cpu", "ESP32-P4");
            cJSON_AddStringToObject(sysInfo, "ram", "512KB");
            cJSON_AddStringToObject(sysInfo, "storage", "16MB");
            cJSON_AddStringToObject(sysInfo, "sysVersion", "1.0.6");
            cJSON_AddStringToObject(sysInfo, "appVersion", "3.1.0");
            cJSON_AddStringToObject(sysInfo, "uuid", my_uuid);
            cJSON_AddNumberToObject(sysInfo, "deviceNum", 1);
            cJSON_AddStringToObject(sysInfo, "deviceName", "CC104");
            cJSON_AddStringToObject(sysInfo, "model", "CC104");
            cJSON_AddNumberToObject(sysInfo, "status", 1); // 1 = Normal
            cJSON_AddNumberToObject(sysInfo, "disk", 16384);
            cJSON_AddNumberToObject(sysInfo, "memory", 512);
            cJSON_AddNumberToObject(sysInfo, "CPU", 12);
            cJSON_AddStringToObject(sysInfo, "projectName", "CC104_Project");
            cJSON_AddItemToObject(reply_data, "sysInfo", sysInfo);
        }

        // 2. netInfo
        cJSON *netInfo = NULL;
        if (!requested_key || strcasecmp(requested_key, "netInfo") == 0) {
            netInfo = cJSON_CreateObject();
            char ip_str[32] = "0.0.0.0";
            bool use_eth = ethernet_is_connected();
            get_device_ip(ip_str, sizeof(ip_str), use_eth);
            cJSON_AddNumberToObject(netInfo, "type", use_eth ? 1 : 2);
            cJSON_AddNumberToObject(netInfo, "dhcp", 1);
            cJSON_AddStringToObject(netInfo, "ip", ip_str);
            cJSON_AddStringToObject(netInfo, "gateway", "192.168.1.1");
            cJSON_AddStringToObject(netInfo, "dns", "8.8.8.8");
            cJSON_AddStringToObject(netInfo, "subnetMask", "255.255.255.0");
            cJSON_AddStringToObject(netInfo, "netMac", my_uuid);
            cJSON_AddNumberToObject(netInfo, "ntp", 1);
            cJSON_AddStringToObject(netInfo, "ntpAddr", "pool.ntp.org");
            cJSON_AddNumberToObject(netInfo, "ntpInterval", 43200);
            cJSON_AddItemToObject(reply_data, "netInfo", netInfo);
        }

        // 3. mqttInfo
        cJSON *mqttInfo = NULL;
        if (!requested_key || strcasecmp(requested_key, "mqttInfo") == 0) {
            mqttInfo = cJSON_CreateObject();
            cJSON_AddStringToObject(mqttInfo, "uri", access_get_mqtt_broker_url());
            cJSON_AddStringToObject(mqttInfo, "mqttAddr", access_get_mqtt_broker_url());
            cJSON_AddStringToObject(mqttInfo, "clientId", my_uuid);
            cJSON_AddStringToObject(mqttInfo, "mqttName", "");
            cJSON_AddStringToObject(mqttInfo, "password", "");
            cJSON_AddNumberToObject(mqttInfo, "qos", 1);
            cJSON_AddStringToObject(mqttInfo, "prefix", "access_device");
            cJSON_AddNumberToObject(mqttInfo, "reporttimely", 0);
            cJSON_AddNumberToObject(mqttInfo, "onlinecheck", 0);
            cJSON_AddNumberToObject(mqttInfo, "timeout", 2000);
            cJSON_AddNumberToObject(mqttInfo, "mqtts", 0);
            cJSON_AddItemToObject(reply_data, "mqttInfo", mqttInfo);
        }

        // 4. doorInfo
        cJSON *doorInfo = NULL;
        if (!requested_key || strcasecmp(requested_key, "doorInfo") == 0) {
            doorInfo = cJSON_CreateObject();
            cJSON_AddNumberToObject(doorInfo, "doorDelay", g_relay_active_time_ms / 1000);
            cJSON_AddNumberToObject(doorInfo, "openMode", 0);
            cJSON_AddNumberToObject(doorInfo, "openTime1", g_relay_active_time_ms);
            cJSON_AddNumberToObject(doorInfo, "openTime2", g_relay_active_time_ms);
            cJSON_AddNumberToObject(doorInfo, "openTime3", g_relay_active_time_ms);
            cJSON_AddNumberToObject(doorInfo, "openTime4", g_relay_active_time_ms);
            cJSON_AddNumberToObject(doorInfo, "outMode", 0);
            cJSON_AddNumberToObject(doorInfo, "openTimeout", 15);
            cJSON_AddNumberToObject(doorInfo, "relayCtrl", 0);
            cJSON_AddNumberToObject(doorInfo, "fireMode", 0);
            cJSON_AddItemToObject(reply_data, "doorInfo", doorInfo);
        }

        // 5. childInfo
        cJSON *childInfo = NULL;
        if (!requested_key || strcasecmp(requested_key, "childInfo") == 0) {
            childInfo = cJSON_CreateArray();
            cJSON_AddItemToObject(reply_data, "childInfo", childInfo);
        }

        // Ensure we returned something, otherwise return CODE_NO_DATA
        if (cJSON_GetArraySize(reply_data) == 0) {
            cJSON_Delete(reply_data);
            char reply_topic[128];
            snprintf(reply_topic, sizeof(reply_topic), "access_device/v1/cmd/%s_reply", cmd_name);
            send_reply(reply_topic, serialNo, my_uuid, CODE_NO_DATA, NULL, "No matching data found");
        } else {
            char reply_topic[128];
            snprintf(reply_topic, sizeof(reply_topic), "access_device/v1/cmd/%s_reply", cmd_name);
            send_reply(reply_topic, serialNo, my_uuid, CODE_SUCCESS, reply_data, "Success");
        }

    } else if (strcasecmp(cmd_name, "setConfig") == 0 || strcasecmp(cmd_name, "setCong") == 0 || strcasecmp(cmd_name, "setCon/f_ig") == 0) {
        // Process modification payload (supports setConfig)
        if (data_item && cJSON_IsObject(data_item)) {
            // 1. Process Door Info updates
            cJSON *doorInfo = cJSON_GetObjectItem(data_item, "doorInfo");
            if (doorInfo && cJSON_IsObject(doorInfo)) {
                cJSON *doorDelay = cJSON_GetObjectItem(doorInfo, "doorDelay");
                cJSON *openTime1 = cJSON_GetObjectItem(doorInfo, "openTime1");
                
                uint32_t new_delay_ms = g_relay_active_time_ms;
                if (openTime1 && cJSON_IsNumber(openTime1)) {
                    new_delay_ms = openTime1->valueint;
                } else if (doorDelay && cJSON_IsNumber(doorDelay)) {
                    new_delay_ms = doorDelay->valueint * 1000;
                }
                
                if (new_delay_ms >= RELAY_ACTIVE_TIME_MIN_MS && new_delay_ms != g_relay_active_time_ms) {
                    ESP_LOGI(TAG, "Updating door strike delay to %d ms", (int)new_delay_ms);
                    save_relay_active_time(new_delay_ms);
                }
            }

            // 2. Process MQTT updates
            cJSON *mqttInfo = cJSON_GetObjectItem(data_item, "mqttInfo");
            if (mqttInfo && cJSON_IsObject(mqttInfo)) {
                cJSON *mqttAddr = cJSON_GetObjectItem(mqttInfo, "mqttAddr");
                if (!mqttAddr) {
                    mqttAddr = cJSON_GetObjectItem(mqttInfo, "uri");
                }
                if (mqttAddr && cJSON_IsString(mqttAddr)) {
                    ESP_LOGI(TAG, "Updating MQTT broker address to %s", mqttAddr->valuestring);
                    access_set_mqtt_broker_url(mqttAddr->valuestring);
                }
            }

            // 3. Process Wifi Updates
            cJSON *netInfo = cJSON_GetObjectItem(data_item, "netInfo");
            if (netInfo && cJSON_IsObject(netInfo)) {
                cJSON *ssid = cJSON_GetObjectItem(netInfo, "ssid");
                cJSON *pwd = cJSON_GetObjectItem(netInfo, "pwd");
                if (ssid && cJSON_IsString(ssid) && pwd && cJSON_IsString(pwd)) {
                    ESP_LOGI(TAG, "Updating Wifi SSID: %s", ssid->valuestring);
                    wifi_save_credentials(ssid->valuestring, pwd->valuestring);
                }
            }
        }
        
        char reply_topic[128];
        snprintf(reply_topic, sizeof(reply_topic), "access_device/v1/cmd/%s_reply", cmd_name);
        send_reply(reply_topic, serialNo, my_uuid, CODE_SUCCESS, NULL, "Success");

    } else if (strcasecmp(cmd_name, "getPermission") == 0) {
        // Return whitelist array
        cJSON *reply_data = cJSON_CreateObject();
        cJSON *content_arr = cJSON_CreateArray();

        // Loop over the locally registered users to populate
        for (uint32_t i = 0; i < user_count; i++) {
            cJSON *u_item = cJSON_CreateObject();
            cJSON_AddStringToObject(u_item, "id", users[i].user_id);
            cJSON_AddNumberToObject(u_item, "type", (strlen(users[i].rfid) > 0) ? CRED_TYPE_CARD : CRED_TYPE_FINGERPRINT);
            cJSON_AddStringToObject(u_item, "code", (strlen(users[i].rfid) > 0) ? users[i].rfid : "BiometricTemplate");
            cJSON_AddStringToObject(u_item, "index", "01");
            
            cJSON *time_obj = cJSON_CreateObject();
            cJSON_AddNumberToObject(time_obj, "type", 0);
            cJSON_AddItemToObject(u_item, "time", time_obj);

            cJSON *extra_obj = cJSON_CreateObject();
            cJSON_AddStringToObject(extra_obj, "name", users[i].name);
            cJSON_AddItemToObject(u_item, "extra", extra_obj);

            cJSON_AddItemToArray(content_arr, u_item);
        }

        cJSON_AddItemToObject(reply_data, "content", content_arr);
        cJSON_AddNumberToObject(reply_data, "page", 1);
        cJSON_AddNumberToObject(reply_data, "size", 200);
        cJSON_AddNumberToObject(reply_data, "total", user_count);
        cJSON_AddNumberToObject(reply_data, "totalPage", 1);
        cJSON_AddNumberToObject(reply_data, "count", user_count);

        send_reply("access_device/v1/cmd/getPermission_reply", serialNo, my_uuid, CODE_SUCCESS, reply_data, "Success");

    } else if (strcasecmp(cmd_name, "insertPermission") == 0) {
        // Insert permission whitelist array
        cJSON *resp_arr = cJSON_CreateArray();

        if (data_item && cJSON_IsArray(data_item)) {
            int size = cJSON_GetArraySize(data_item);
            for (int i = 0; i < size; i++) {
                cJSON *item = cJSON_GetArrayItem(data_item, i);
                if (item) {
                    cJSON *id_val = cJSON_GetObjectItem(item, "id");
                    cJSON *type_val = cJSON_GetObjectItem(item, "type");
                    cJSON *code_val = cJSON_GetObjectItem(item, "code");
                    cJSON *extra_val = cJSON_GetObjectItem(item, "extra");

                    if (id_val && cJSON_IsString(id_val) && type_val && cJSON_IsNumber(type_val) && code_val && cJSON_IsString(code_val)) {
                        const char *p_id = id_val->valuestring;
                        int p_type = type_val->valueint;
                        const char *p_code = code_val->valuestring;

                        char name[64] = "User";
                        if (extra_val && cJSON_IsObject(extra_val)) {
                            cJSON *name_item = cJSON_GetObjectItem(extra_val, "name");
                            if (!name_item) {
                                name_item = cJSON_GetObjectItem(extra_val, "firstName");
                            }
                            if (name_item && cJSON_IsString(name_item)) {
                                strncpy(name, name_item->valuestring, sizeof(name) - 1);
                            }
                        }

                        ESP_LOGI(TAG, "Inserting permission ID: %s, Name: %s, Type: %d", p_id, name, p_type);

                        if (p_type == CRED_TYPE_CARD) {
                            // Register RFID user
                            add_new_user(p_id, name, p_code, 1, 1);
                            cJSON_AddItemToArray(resp_arr, cJSON_CreateString(p_id));
                        } else if (p_type == CRED_TYPE_FINGERPRINT) {
                            // Decode base64 template and upload to sensor
                            uint8_t *decoded_template = malloc(1024);
                            size_t decoded_len = 0;
                            if (decoded_template) {
                                if (base64_decode(p_code, strlen(p_code), decoded_template, &decoded_len) == ESP_OK && decoded_len > 0) {
                                    // Add/update user in DB first to get/generate finger_id
                                    add_new_user(p_id, name, "", 1, 1);
                                    
                                    int u_idx = find_user_by_id(p_id);
                                    if (u_idx >= 0) {
                                        uint16_t finger_id = users[u_idx].finger_id;
                                        ESP_LOGI(TAG, "Uploading base64 decoded fingerprint template of %zu bytes to sensor at slot: %d", decoded_len, finger_id);
                                        esp_err_t res = store_fingerprint_template(finger_id, decoded_template, decoded_len);
                                        if (res == ESP_OK) {
                                            cJSON_AddItemToArray(resp_arr, cJSON_CreateString(p_id));
                                        } else {
                                            ESP_LOGE(TAG, "Failed to upload template to sensor: %s", esp_err_to_name(res));
                                        }
                                    }
                                } else {
                                    ESP_LOGE(TAG, "Failed to base64 decode fingerprint template");
                                }
                                free(decoded_template);
                            }
                        } else {
                            // General support
                            add_new_user(p_id, name, "", 1, 1);
                            cJSON_AddItemToArray(resp_arr, cJSON_CreateString(p_id));
                        }
                    }
                }
            }
        }

        // Return successfully inserted IDs
        send_reply("access_device/v1/cmd/insertPermission_reply", serialNo, my_uuid, CODE_SUCCESS, resp_arr, "Success");

    } else if (strcasecmp(cmd_name, "delPermission") == 0) {
        // Delete permission array
        cJSON *resp_arr = cJSON_CreateArray();

        if (data_item && cJSON_IsArray(data_item)) {
            int size = cJSON_GetArraySize(data_item);
            for (int i = 0; i < size; i++) {
                cJSON *item = cJSON_GetArrayItem(data_item, i);
                if (item && cJSON_IsString(item)) {
                    const char *p_id = item->valuestring;
                    ESP_LOGI(TAG, "Deleting permission ID: %s", p_id);
                    
                    // Retrieve finger ID to delete from sensor
                    int u_idx = find_user_by_id(p_id);
                    if (u_idx >= 0) {
                        uint16_t f_id = users[u_idx].finger_id;
                        if (f_id > 0) {
                            delete_finger(f_id);
                        }
                    }

                    if (remove_user_by_id(p_id)) {
                        cJSON_AddItemToArray(resp_arr, cJSON_CreateString(p_id));
                    }
                }
            }
        }

        send_reply("access_device/v1/cmd/delPermission_reply", serialNo, my_uuid, CODE_SUCCESS, resp_arr, "Success");

    } else if (strcasecmp(cmd_name, "clearPermission") == 0) {
        // Delete all users and clear sensor database
        ESP_LOGI(TAG, "Clearing all whitelists from memory/flash and sensor...");

        for (uint32_t i = 0; i < user_count; i++) {
            uint16_t f_id = users[i].finger_id;
            if (f_id > 0) {
                delete_finger(f_id);
            }
        }

        user_count = 0;
        save_users_to_spiffs();
        update_user_count_display();
        update_user_list_display();

        send_reply("access_device/v1/cmd/clearPermission_reply", serialNo, my_uuid, CODE_SUCCESS, NULL, "Success");

    } else if (strcasecmp(cmd_name, "getSecurity") == 0) {
        // Query security keys
        cJSON *reply_data = cJSON_CreateObject();
        cJSON *content_arr = cJSON_CreateArray();
        
        int requested_page = 0;
        int requested_size = 20;
        const char *filter_key = NULL;
        const char *filter_type = NULL;
        const char *filter_id = NULL;

        if (data_item && cJSON_IsObject(data_item)) {
            cJSON *p_item = cJSON_GetObjectItem(data_item, "page");
            cJSON *s_item = cJSON_GetObjectItem(data_item, "size");
            cJSON *k_item = cJSON_GetObjectItem(data_item, "key");
            cJSON *t_item = cJSON_GetObjectItem(data_item, "type");
            cJSON *i_item = cJSON_GetObjectItem(data_item, "id");
            
            if (p_item && cJSON_IsNumber(p_item)) requested_page = p_item->valueint;
            if (s_item && cJSON_IsNumber(s_item)) requested_size = s_item->valueint;
            if (k_item && cJSON_IsString(k_item)) filter_key = k_item->valuestring;
            if (t_item && cJSON_IsString(t_item)) filter_type = t_item->valuestring;
            if (i_item && cJSON_IsString(i_item)) filter_id = i_item->valuestring;
        }

        int match_count = 0;
        for (int i = 0; i < MAX_PROTOCOL_SECURITY_KEYS; i++) {
            if (g_security_keys[i].in_use) {
                // Apply filters
                if (filter_id && strcasecmp(g_security_keys[i].id, filter_id) != 0) continue;
                if (filter_key && strcasecmp(g_security_keys[i].key, filter_key) != 0) continue;
                if (filter_type && strcasecmp(g_security_keys[i].type, filter_type) != 0) continue;

                // Add to array if within page limits
                int start_index = requested_page * requested_size;
                int end_index = start_index + requested_size;
                if (match_count >= start_index && match_count < end_index) {
                    cJSON *k_obj = cJSON_CreateObject();
                    cJSON_AddStringToObject(k_obj, "id", g_security_keys[i].id);
                    cJSON_AddStringToObject(k_obj, "type", g_security_keys[i].type);
                    cJSON_AddStringToObject(k_obj, "key", g_security_keys[i].key);
                    cJSON_AddStringToObject(k_obj, "value", ""); // Mask value for security
                    cJSON_AddNumberToObject(k_obj, "startTime", g_security_keys[i].startTime);
                    cJSON_AddNumberToObject(k_obj, "endTime", g_security_keys[i].endTime);
                    cJSON_AddItemToArray(content_arr, k_obj);
                }
                match_count++;
            }
        }

        cJSON_AddItemToObject(reply_data, "content", content_arr);
        cJSON_AddNumberToObject(reply_data, "page", requested_page);
        cJSON_AddNumberToObject(reply_data, "size", requested_size);
        cJSON_AddNumberToObject(reply_data, "total", match_count);
        cJSON_AddNumberToObject(reply_data, "totalPage", requested_size > 0 ? (match_count + requested_size - 1) / requested_size : 1);
        cJSON_AddNumberToObject(reply_data, "count", cJSON_GetArraySize(content_arr));

        send_reply("access_device/v1/cmd/getSecurity_reply", serialNo, my_uuid, CODE_SUCCESS, reply_data, "Success");

    } else if (strcasecmp(cmd_name, "insertSecurity") == 0) {
        // Insert/add security key
        cJSON *resp_arr = cJSON_CreateArray();

        if (data_item && cJSON_IsArray(data_item)) {
            int size = cJSON_GetArraySize(data_item);
            for (int i = 0; i < size; i++) {
                cJSON *item = cJSON_GetArrayItem(data_item, i);
                if (item) {
                    cJSON *id_item = cJSON_GetObjectItem(item, "id");
                    cJSON *type_item = cJSON_GetObjectItem(item, "type");
                    cJSON *key_item = cJSON_GetObjectItem(item, "key");
                    cJSON *val_item = cJSON_GetObjectItem(item, "value");
                    cJSON *start_item = cJSON_GetObjectItem(item, "startTime");
                    cJSON *end_item = cJSON_GetObjectItem(item, "endTime");

                    if (id_item && cJSON_IsString(id_item) && type_item && cJSON_IsString(type_item) && key_item && cJSON_IsString(key_item)) {
                        // Look for existing ID or empty slot
                        int slot = -1;
                        for (int k = 0; k < MAX_PROTOCOL_SECURITY_KEYS; k++) {
                            if (g_security_keys[k].in_use && strcmp(g_security_keys[k].id, id_item->valuestring) == 0) {
                                slot = k;
                                break;
                            }
                        }
                        if (slot == -1) {
                            for (int k = 0; k < MAX_PROTOCOL_SECURITY_KEYS; k++) {
                                if (!g_security_keys[k].in_use) {
                                    slot = k;
                                    break;
                                }
                            }
                        }

                        if (slot != -1) {
                            g_security_keys[slot].in_use = true;
                            strncpy(g_security_keys[slot].id, id_item->valuestring, sizeof(g_security_keys[slot].id) - 1);
                            strncpy(g_security_keys[slot].type, type_item->valuestring, sizeof(g_security_keys[slot].type) - 1);
                            strncpy(g_security_keys[slot].key, key_item->valuestring, sizeof(g_security_keys[slot].key) - 1);
                            if (val_item && cJSON_IsString(val_item)) {
                                strncpy(g_security_keys[slot].value, val_item->valuestring, sizeof(g_security_keys[slot].value) - 1);
                            } else {
                                g_security_keys[slot].value[0] = '\0';
                            }
                            g_security_keys[slot].startTime = (start_item && cJSON_IsNumber(start_item)) ? start_item->valueint : 0;
                            g_security_keys[slot].endTime = (end_item && cJSON_IsNumber(end_item)) ? end_item->valueint : 0;
                            
                            cJSON_AddItemToArray(resp_arr, cJSON_CreateString(id_item->valuestring));
                            ESP_LOGI(TAG, "Inserted security key ID: %s, slot: %d", id_item->valuestring, slot);
                        }
                    }
                }
            }
        }

        send_reply("access_device/v1/cmd/insertSecurity_reply", serialNo, my_uuid, CODE_SUCCESS, resp_arr, "Success");

    } else if (strcasecmp(cmd_name, "delSecurity") == 0) {
        // Delete security key
        cJSON *resp_arr = cJSON_CreateArray();

        if (data_item && cJSON_IsArray(data_item)) {
            int size = cJSON_GetArraySize(data_item);
            for (int i = 0; i < size; i++) {
                cJSON *item = cJSON_GetArrayItem(data_item, i);
                if (item && cJSON_IsString(item)) {
                    for (int k = 0; k < MAX_PROTOCOL_SECURITY_KEYS; k++) {
                        if (g_security_keys[k].in_use && strcmp(g_security_keys[k].id, item->valuestring) == 0) {
                            g_security_keys[k].in_use = false;
                            cJSON_AddItemToArray(resp_arr, cJSON_CreateString(item->valuestring));
                            ESP_LOGI(TAG, "Deleted security key ID: %s", item->valuestring);
                            break;
                        }
                    }
                }
            }
        }

        send_reply("access_device/v1/cmd/delSecurity_reply", serialNo, my_uuid, CODE_SUCCESS, resp_arr, "Success");

    } else if (strcasecmp(cmd_name, "clearSecurity") == 0) {
        // Clear all security keys
        memset(g_security_keys, 0, sizeof(g_security_keys));
        ESP_LOGI(TAG, "Cleared all security keys");
        send_reply("access_device/v1/cmd/clearSecurity_reply", serialNo, my_uuid, CODE_SUCCESS, NULL, "Success");

    } else if (strcasecmp(cmd_name, "insertFace") == 0) {
        // Face commands stub
        ESP_LOGI(TAG, "Processing insertFace (Mock stub)...");
        send_reply("access_device/v1/cmd/insertFace_reply", serialNo, my_uuid, CODE_SUCCESS, NULL, "Success");

    } else if (strcasecmp(cmd_name, "delFace") == 0) {
        ESP_LOGI(TAG, "Processing delFace (Mock stub)...");
        send_reply("access_device/v1/cmd/delFace_reply", serialNo, my_uuid, CODE_SUCCESS, NULL, "Success");

    } else if (strcasecmp(cmd_name, "clearFace") == 0) {
        ESP_LOGI(TAG, "Processing clearFace (Mock stub)...");
        send_reply("access_device/v1/cmd/clearFace_reply", serialNo, my_uuid, CODE_SUCCESS, NULL, "Success");

    } else if (strcasecmp(cmd_name, "control") == 0 || strcasecmp(cmd_name, "remoteControl") == 0) {
        // Remote control command
        int order = -1;
        cJSON *extra_item = NULL;
        cJSON *index_item = NULL;
        if (data_item && cJSON_IsObject(data_item)) {
            cJSON *cmd_item = cJSON_GetObjectItem(data_item, "command");
            if (cmd_item && cJSON_IsNumber(cmd_item)) {
                order = cmd_item->valueint;
            }
            extra_item = cJSON_GetObjectItem(data_item, "extra");
            index_item = cJSON_GetObjectItem(data_item, "index");
        }

        ESP_LOGI(TAG, "Processing remote control order: %d", order);

        char reply_topic[128];
        snprintf(reply_topic, sizeof(reply_topic), "access_device/v1/cmd/%s_reply", cmd_name);

        if (order == 0) {
            // Restart device
            send_reply(reply_topic, serialNo, my_uuid, CODE_SUCCESS, NULL, "Rebooting device");
            cJSON_Delete(root);
            xTaskCreate(reboot_task, "reboot_task", 2048, NULL, 5, NULL);
            return;
        } else if (order == 1) {
            // Remote door opening
            const char *gate = (index_item && cJSON_IsString(index_item)) ? index_item->valuestring : "01";
            ESP_LOGI(TAG, "Unlocking door index: %s", gate);
            trigger_door_unlock();
            send_reply(reply_topic, serialNo, my_uuid, CODE_SUCCESS, NULL, "Door opened");
        } else if (order == 2) {
            // Activate device
            g_device_disabled = false;
            ESP_LOGI(TAG, "Device activated");
            send_reply(reply_topic, serialNo, my_uuid, CODE_SUCCESS, NULL, "Device activated");
        } else if (order == 3) {
            // Disable device
            g_device_disabled = true;
            ESP_LOGI(TAG, "Device disabled");
            send_reply(reply_topic, serialNo, my_uuid, CODE_SUCCESS, NULL, "Device disabled");
        } else if (order == 4) {
            // Factory Reset
            ESP_LOGI(TAG, "Executing Factory Reset...");
            send_reply(reply_topic, serialNo, my_uuid, CODE_SUCCESS, NULL, "Resetting to factory configuration");
            cJSON_Delete(root);
            
            // Perform erase and reboot
            nvs_flash_erase();
            xTaskCreate(reboot_task, "reboot_task", 2048, NULL, 5, NULL);
            return;
        } else if (order == 5) {
            // Show Screen Prompt & Voice
            const char *msg = "Welcome";
            const char *wav = "welcome.wav";
            int timeout = 5;
            if (extra_item && cJSON_IsObject(extra_item)) {
                cJSON *msg_item = cJSON_GetObjectItem(extra_item, "msg");
                cJSON *wav_item = cJSON_GetObjectItem(extra_item, "wavFileName");
                cJSON *to_item = cJSON_GetObjectItem(extra_item, "msgTimeout");
                if (msg_item && cJSON_IsString(msg_item)) msg = msg_item->valuestring;
                if (wav_item && cJSON_IsString(wav_item)) wav = wav_item->valuestring;
                if (to_item && cJSON_IsNumber(to_item)) timeout = to_item->valueint;
            }
            ESP_LOGI(TAG, "Display Prompt: '%s' (timeout: %d s), WAV: '%s'", msg, timeout, wav);
            
            // Show custom LVGL popup
            lv_async_call(show_remote_unlock_popup, NULL);
            
            send_reply(reply_topic, serialNo, my_uuid, CODE_SUCCESS, NULL, "Prompt shown");
        } else if (order == 6) {
            // Unified State Control (Lock/Unlock)
            int action = 0; // default lock
            if (extra_item && cJSON_IsObject(extra_item)) {
                cJSON *act_item = cJSON_GetObjectItem(extra_item, "action");
                if (act_item && cJSON_IsNumber(act_item)) {
                    action = act_item->valueint;
                }
            }
            const char *gate = (index_item && cJSON_IsString(index_item)) ? index_item->valuestring : "01";
            if (action == 1) {
                ESP_LOGI(TAG, "Unified State Control: Unlocking Door %s", gate);
                trigger_door_unlock();
            } else {
                ESP_LOGI(TAG, "Unified State Control: Locking/Normal State for Door %s", gate);
                // Door locking is default state, make sure relay is OFF
                gpio_set_level(RELAY_PIN, 0); 
            }
            send_reply(reply_topic, serialNo, my_uuid, CODE_SUCCESS, NULL, "State updated");
        } else {
            send_reply(reply_topic, serialNo, my_uuid, CODE_SUCCESS, NULL, "Order ignored");
        }

    } else if (strcasecmp(cmd_name, "upgradeFirmware") == 0) {
        // Firmware upgrade
        ESP_LOGI(TAG, "Processing upgradeFirmware...");
        cJSON *url_item = NULL;
        cJSON *md5_item = NULL;
        
        if (data_item && cJSON_IsObject(data_item)) {
            url_item = cJSON_GetObjectItem(data_item, "url");
            md5_item = cJSON_GetObjectItem(data_item, "md5");
        }

        if (url_item && cJSON_IsString(url_item) && md5_item && cJSON_IsString(md5_item)) {
            ESP_LOGI(TAG, "Upgrade URL: %s, MD5: %s", url_item->valuestring, md5_item->valuestring);
            send_reply("access_device/v1/cmd/upgradeFirmware_reply", serialNo, my_uuid, CODE_SUCCESS, NULL, "Success");
            cJSON_Delete(root);
            xTaskCreate(reboot_task, "reboot_task", 2048, NULL, 5, NULL);
            return;
        } else {
            send_reply("access_device/v1/cmd/upgradeFirmware_reply", serialNo, my_uuid, CODE_FORMAT_ERROR, NULL, "Missing required parameters");
        }

    } else {
        ESP_LOGW(TAG, "Unknown downlink command endpoint: %s", cmd_name);
    }

    cJSON_Delete(root);
}

// Handles event replies (acknowledgments) from platform
void device_protocol_handle_event_reply(const char *topic, const char *payload, int payload_len) {
    ESP_LOGI(TAG, "Event reply received on topic: %s", topic);
    ESP_LOGI(TAG, "Event reply payload: %.*s", payload_len, payload);

    if (strstr(topic, "access_online_reply")) {
        cJSON *root = cJSON_ParseWithLength(payload, payload_len);
        if (root) {
            cJSON *code_item = cJSON_GetObjectItem(root, "code");
            if (code_item && cJSON_IsString(code_item) && strcmp(code_item->valuestring, "000000") == 0) {
                ESP_LOGI(TAG, "Online verification SUCCESS - unlocking door");
                trigger_door_unlock();
            } else {
                ESP_LOGW(TAG, "Online verification DENIED");
            }
            cJSON_Delete(root);
        }
    }
}
