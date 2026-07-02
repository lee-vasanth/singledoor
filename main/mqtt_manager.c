/*
 * Enhanced MQTT Manager Implementation - BACKWARD COMPATIBLE
 * All existing functionality preserved, new features added as optional
 */

#include "mqtt_manager.h"
#include "esp_log.h"
#include "wifi_manager.h"
#include "ethernet_manager.h"
#include "esp_http_client.h"
#include "cJSON.h"
#include "esp_timer.h"
#include <string.h>
#include <time.h>
#include <sys/time.h>

// Forward declarations to decouple components
#include "device_protocol.h"
extern const char* access_get_mqtt_broker_url(void);

static const char *TAG = "MQTT_MANAGER";
static const char *TAG_HTTPS = "HTTPS_MANAGER";

// MQTT client handles
static esp_mqtt_client_handle_t mqtt_client_wifi = NULL;
static esp_mqtt_client_handle_t mqtt_client_ethernet = NULL;

// Connection states
static bool mqtt_connected_wifi = false;
static bool mqtt_connected_ethernet = false;

// Device communication features (optional)
static bool device_communication_enabled = false;
static uint8_t current_device_id = 0;
static char mqtt_client_id_wifi[32];
static char mqtt_client_id_ethernet[32];

// Callbacks
static mqtt_data_callback_t data_callback = NULL;
static device_discovery_callback_t discovery_callback = NULL;
static command_callback_t command_callback = NULL;

// HTTPS response handling
static char *https_response_buffer = NULL;
static size_t https_response_buffer_size = 0;
static size_t https_response_data_len = 0;

// === INTERNAL HELPER FUNCTIONS ===

static void cleanup_https_buffer(void) {
    if (https_response_buffer) {
        free(https_response_buffer);
        https_response_buffer = NULL;
    }
    https_response_buffer_size = 0;
    https_response_data_len = 0;
}

static void process_received_message(const char* topic, const char* data, int data_len) {
    ESP_LOGI(TAG, "Processing message on topic: %s", topic);
    
    // Call user data callback if any
    if (data_callback) {
        data_callback(topic, data, data_len);
    }
    
    // Route V1.0.6 Device Protocol topics
    if (strstr(topic, "access_device/v1/cmd/")) {
        device_protocol_handle_command(topic, data, data_len);
        return;
    }
    if (strstr(topic, "/event/") && strstr(topic, "_reply")) {
        device_protocol_handle_event_reply(topic, data, data_len);
        return;
    }
}

// === MQTT TOPIC SUBSCRIPTION HELPERS ===

static void subscribe_to_all_topics(esp_mqtt_client_handle_t client, const char *uuid) {
    char topic[196];
    
    // Command topics (Platform -> Device)
    const char* cmd_subtopics[] = {
        "getConfig", "setConfig", "insertPermission", "delPermission",
        "clearPermission", "getPermission", "insertFace", "delFace",
        "clearFace", "remoteControl", "security", "upgradeFirmware"
    };
    for (size_t i = 0; i < sizeof(cmd_subtopics)/sizeof(cmd_subtopics[0]); i++) {
        snprintf(topic, sizeof(topic), "access_device/v1/cmd/%s/%s", uuid, cmd_subtopics[i]);
        int msg_id = esp_mqtt_client_subscribe(client, topic, 1);
        ESP_LOGI(TAG, "Subscribed to explicit topic: %s (msg_id=%d)", topic, msg_id);
    }
    
    // Event replies (Platform -> Device)
    const char* event_subtopics[] = {
        "connect_reply", "access_record_reply", "access_online_reply", "alarm_reply"
    };
    for (size_t i = 0; i < sizeof(event_subtopics)/sizeof(event_subtopics[0]); i++) {
        snprintf(topic, sizeof(topic), "access_device/v1/event/%s/%s", uuid, event_subtopics[i]);
        int msg_id = esp_mqtt_client_subscribe(client, topic, 1);
        ESP_LOGI(TAG, "Subscribed to explicit topic: %s (msg_id=%d)", topic, msg_id);
    }

    // Keep wildcard subscriptions as fallback in case wildcarding is permitted
    char cmd_topic[128];
    snprintf(cmd_topic, sizeof(cmd_topic), "access_device/v1/cmd/%s/#", uuid);
    esp_mqtt_client_subscribe(client, cmd_topic, 1);
    ESP_LOGI(TAG, "Subscribed to wildcard cmd topic: %s", cmd_topic);

    char event_reply_topic[128];
    snprintf(event_reply_topic, sizeof(event_reply_topic), "access_device/v1/event/%s/#", uuid);
    esp_mqtt_client_subscribe(client, event_reply_topic, 1);
    ESP_LOGI(TAG, "Subscribed to wildcard event reply topic: %s", event_reply_topic);
}

// === MQTT EVENT HANDLERS ===

static void mqtt_event_handler_wifi(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    esp_mqtt_event_handle_t event = event_data;
    
    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "WiFi MQTT Connected");
        mqtt_connected_wifi = true;
        
        char uuid[32] = {0};
        device_protocol_get_uuid(uuid, sizeof(uuid));

        subscribe_to_all_topics(event->client, uuid);

        // Publish connect event to announce dynamic device status
        device_protocol_publish_event_connect();
        break;
        
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "WiFi MQTT Disconnected");
        mqtt_connected_wifi = false;
        break;
        
    case MQTT_EVENT_DATA:
        ESP_LOGI(TAG, "WiFi MQTT Data received");
        
        char *dyn_topic = malloc(event->topic_len + 1);
        char *dyn_data = malloc(event->data_len + 1);
        
        if (dyn_topic && dyn_data) {
            memcpy(dyn_topic, event->topic, event->topic_len);
            dyn_topic[event->topic_len] = '\0';
            
            memcpy(dyn_data, event->data, event->data_len);
            dyn_data[event->data_len] = '\0';
            
            process_received_message(dyn_topic, dyn_data, event->data_len);
        } else {
            ESP_LOGE(TAG, "Failed to allocate memory for received WiFi MQTT payload");
        }
        
        if (dyn_topic) free(dyn_topic);
        if (dyn_data) free(dyn_data);
        break;
        
    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "WiFi MQTT Error");
        break;
        
    default:
        ESP_LOGD(TAG, "WiFi MQTT Event: %d", event->event_id);
        break;
    }
}

static void mqtt_event_handler_ethernet(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    esp_mqtt_event_handle_t event = event_data;
    
    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "Ethernet MQTT Connected");
        mqtt_connected_ethernet = true;
        
        char uuid[32] = {0};
        device_protocol_get_uuid(uuid, sizeof(uuid));

        subscribe_to_all_topics(event->client, uuid);

        // Publish connect event to announce dynamic device status
        device_protocol_publish_event_connect();
        break;
        
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "Ethernet MQTT Disconnected");
        mqtt_connected_ethernet = false;
        break;
        
    case MQTT_EVENT_DATA:
        ESP_LOGI(TAG, "Ethernet MQTT Data received");
        
        char *dyn_topic = malloc(event->topic_len + 1);
        char *dyn_data = malloc(event->data_len + 1);
        
        if (dyn_topic && dyn_data) {
            memcpy(dyn_topic, event->topic, event->topic_len);
            dyn_topic[event->topic_len] = '\0';
            
            memcpy(dyn_data, event->data, event->data_len);
            dyn_data[event->data_len] = '\0';
            
            process_received_message(dyn_topic, dyn_data, event->data_len);
        } else {
            ESP_LOGE(TAG, "Failed to allocate memory for received Ethernet MQTT payload");
        }
        
        if (dyn_topic) free(dyn_topic);
        if (dyn_data) free(dyn_data);
        break;
        
    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "Ethernet MQTT Error");
        break;
        
    default:
        ESP_LOGD(TAG, "Ethernet MQTT Event: %d", event->event_id);
        break;
    }
}

// === HTTPS EVENT HANDLER ===

esp_err_t https_event_handler(esp_http_client_event_t *evt) {
    switch (evt->event_id) {
        case HTTP_EVENT_ON_CONNECTED:
            ESP_LOGI(TAG_HTTPS, "HTTPS Connected");
            cleanup_https_buffer();
            break;

        case HTTP_EVENT_ON_HEADER:
            if (strcasecmp(evt->header_key, "content-length") == 0) {
                int content_len = atoi(evt->header_value);
                if (content_len > 0 && content_len < 16 * 1024) {
                    cleanup_https_buffer();
                    https_response_buffer = malloc(content_len + 1);
                    if (https_response_buffer) {
                        https_response_buffer_size = content_len + 1;
                        https_response_data_len = 0;
                    }
                }
            }
            break;

        case HTTP_EVENT_ON_DATA:
            if (!https_response_buffer) {
                https_response_buffer_size = 4096;
                https_response_buffer = malloc(https_response_buffer_size);
                https_response_data_len = 0;
            }

            if (https_response_buffer) {
                size_t required = https_response_data_len + evt->data_len + 1;
                if (required > https_response_buffer_size) {
                    size_t new_size = required * 2;
                    char *new_buffer = realloc(https_response_buffer, new_size);
                    if (new_buffer) {
                        https_response_buffer = new_buffer;
                        https_response_buffer_size = new_size;
                    }
                }

                memcpy(https_response_buffer + https_response_data_len, evt->data, evt->data_len);
                https_response_data_len += evt->data_len;
                https_response_buffer[https_response_data_len] = '\0';
            }
            break;

        case HTTP_EVENT_ON_FINISH:
            if (https_response_buffer && https_response_data_len > 0) {
                ESP_LOGI(TAG_HTTPS, "Response: %s", https_response_buffer);
                // flow_handle_response(https_response_buffer, https_response_data_len);
            }
            break;

        case HTTP_EVENT_DISCONNECTED:
            cleanup_https_buffer();
            break;

        default:
            break;
    }
    return ESP_OK;
}

// === UTILITY FUNCTIONS ===

static void get_timestamp(char *timestamp, size_t size) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    
    struct tm timeinfo;
    localtime_r(&tv.tv_sec, &timeinfo);
    
    strftime(timestamp, size, "%Y-%m-%dT%H:%M:%S", &timeinfo);
    
    char ms_str[12];
    long ms = tv.tv_usec / 1000;
    if (ms < 0) ms = 0;
    if (ms > 999) ms = 999;
    snprintf(ms_str, sizeof(ms_str), ".%03ldZ", ms);
    strcat(timestamp, ms_str);
}

void get_device_ip(char *ip_str, size_t size, bool use_ethernet) {
    esp_netif_ip_info_t ip_info;
    esp_err_t ret = ESP_FAIL;
    
    if (use_ethernet && ethernet_is_connected()) {
        esp_netif_t *eth_netif = ethernet_get_netif();
        if (eth_netif) {
            ret = esp_netif_get_ip_info(eth_netif, &ip_info);
        }
    } else if (!use_ethernet && wifi_is_connected()) {
        ret = esp_netif_get_ip_info(esp_netif_get_handle_from_ifkey("WIFI_STA_DEF"), &ip_info);
    }
    
    if (ret == ESP_OK) {
        snprintf(ip_str, size, IPSTR, IP2STR(&ip_info.ip));
    } else {
        strncpy(ip_str, "0.0.0.0", size);
    }
}

static cJSON* create_post_call_json_payload(const char *url, const char *data, bool is_duplicate, bool use_ethernet) {
    cJSON *json = cJSON_CreateObject();
    
    cJSON_AddStringToObject(json, "data", data);
    
    char timestamp[32];
    get_timestamp(timestamp, sizeof(timestamp));
    cJSON_AddStringToObject(json, "timestamp", timestamp);
    
    cJSON_AddStringToObject(json, "device_id", DEVICE_ID1);
    cJSON_AddStringToObject(json, "location", LOCATION);
    cJSON_AddBoolToObject(json, "is_duplicate", is_duplicate);
    
    char ip_str[16];
    get_device_ip(ip_str, sizeof(ip_str), use_ethernet);
    cJSON_AddStringToObject(json, "device_ip", ip_str);
    cJSON_AddStringToObject(json, "connection_type", use_ethernet ? "Ethernet" : "WiFi");
    
    return json;
}

// === EXISTING FUNCTIONS - UNCHANGED FOR BACKWARD COMPATIBILITY ===

esp_err_t mqtt_init(void) {
    if (mqtt_client_wifi != NULL) {
        ESP_LOGI(TAG, "WiFi MQTT client already initialized");
        return ESP_OK;
    }
    const char *broker_uri = access_get_mqtt_broker_url();
    if (!broker_uri || strlen(broker_uri) == 0) {
        broker_uri = MQTT_BROKER_URI;
    }
    
    char uuid[32] = {0};
    device_protocol_get_uuid(uuid, sizeof(uuid));
    snprintf(mqtt_client_id_wifi, sizeof(mqtt_client_id_wifi), "access_wifi_%s", uuid);
    
    ESP_LOGI(TAG, "Initializing WiFi MQTT client pointing to broker: %s with Client ID: %s", broker_uri, mqtt_client_id_wifi);

    esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address = {
                .uri = broker_uri
            }
        },
        .credentials = {
            .client_id = mqtt_client_id_wifi,
            .username = MQTT_USERNAME,
            .authentication = {
                .password = MQTT_PASSWORD
            }
        },
        .buffer = {
            .size = 10240
        }
    };
    
    mqtt_client_wifi = esp_mqtt_client_init(&mqtt_cfg);
    if (mqtt_client_wifi == NULL) {
        ESP_LOGE(TAG, "Failed to initialize MQTT WiFi client");
        return ESP_FAIL;
    }
    
    esp_mqtt_client_register_event(mqtt_client_wifi, ESP_EVENT_ANY_ID, mqtt_event_handler_wifi, NULL);
    
    esp_err_t err = esp_mqtt_client_start(mqtt_client_wifi);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start MQTT WiFi client: %s", esp_err_to_name(err));
        return err;
    }
    
    ESP_LOGI(TAG, "MQTT WiFi client initialized and started");
    return ESP_OK;
}

esp_err_t mqtt_init_ethernet(void) {
    if (mqtt_client_ethernet != NULL) {
        ESP_LOGI(TAG, "Ethernet MQTT client already initialized");
        return ESP_OK;
    }
    const char *broker_uri = access_get_mqtt_broker_url();
    if (!broker_uri || strlen(broker_uri) == 0) {
        broker_uri = MQTT_BROKER_URI;
    }
    
    char uuid[32] = {0};
    device_protocol_get_uuid(uuid, sizeof(uuid));
    snprintf(mqtt_client_id_ethernet, sizeof(mqtt_client_id_ethernet), "access_eth_%s", uuid);
    
    ESP_LOGI(TAG, "Initializing Ethernet MQTT client pointing to broker: %s with Client ID: %s", broker_uri, mqtt_client_id_ethernet);

    esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address = {
                .uri = broker_uri
            }
        },
        .credentials = {
            .client_id = mqtt_client_id_ethernet,
            .username = MQTT_USERNAME,
            .authentication = {
                .password = MQTT_PASSWORD
            }
        },
        .buffer = {
            .size = 10240
        }
    };
    
    mqtt_client_ethernet = esp_mqtt_client_init(&mqtt_cfg);
    if (mqtt_client_ethernet == NULL) {
        ESP_LOGE(TAG, "Failed to initialize MQTT Ethernet client");
        return ESP_FAIL;
    }
    
    esp_mqtt_client_register_event(mqtt_client_ethernet, ESP_EVENT_ANY_ID, mqtt_event_handler_ethernet, NULL);
    
    esp_err_t err = esp_mqtt_client_start(mqtt_client_ethernet);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start MQTT Ethernet client: %s", esp_err_to_name(err));
        return err;
    }
    
    ESP_LOGI(TAG, "MQTT Ethernet client initialized and started");
    return ESP_OK;
}

bool mqtt_is_connected(void) {
    return mqtt_connected_wifi;
}

bool mqtt_is_connected_ethernet(void) {
    return mqtt_connected_ethernet;
}

esp_err_t mqtt_publish_request(const char *payload) {
    if (!payload) return ESP_ERR_INVALID_ARG;
    
    char uuid[32] = {0};
    device_protocol_get_uuid(uuid, sizeof(uuid));

    char req_topic[128];
    snprintf(req_topic, sizeof(req_topic), "access_control/device/%s/request", uuid);
    
    return mqtt_publish_to_topic(req_topic, payload);
}

esp_err_t send_post_call_to_https_server_via_connection(const char *url, const char *data, bool is_duplicate, bool use_ethernet) {
    bool connection_ok = use_ethernet ? ethernet_is_connected() : wifi_is_connected();
    const char *conn_type = use_ethernet ? "Ethernet" : "WiFi";

    if (!connection_ok) {
        ESP_LOGE(TAG_HTTPS, "Cannot send to HTTPS server - %s not connected", conn_type);
        return ESP_FAIL;
    }

    ESP_LOGI(TAG_HTTPS, "Sending post_call JSON directly to HTTPS server via %s...", conn_type);

    cJSON *json = cJSON_Parse(data);
    if (json == NULL) {
        ESP_LOGE(TAG_HTTPS, "Failed to parse data as JSON");
        return ESP_FAIL;
    }

    char *json_string = cJSON_PrintUnformatted(json);
    if (json_string == NULL) {
        ESP_LOGE(TAG_HTTPS, "Failed to create JSON string");
        cJSON_Delete(json);
        return ESP_FAIL;
    }

    ESP_LOGI(TAG_HTTPS, "Sending JSON to HTTPS endpoint: %s", url);
    ESP_LOGI(TAG_HTTPS, "JSON payload: %s", json_string);

    esp_http_client_config_t https_config = {
        .url = url,
        .event_handler = https_event_handler,
        .timeout_ms = 20000,
        .buffer_size = 4096,
        .transport_type = HTTP_TRANSPORT_OVER_SSL,
        .skip_cert_common_name_check = true,
    };

    esp_http_client_handle_t https_client = esp_http_client_init(&https_config);
    if (https_client == NULL) {
        ESP_LOGE(TAG_HTTPS, "Failed to init HTTP client");
        cJSON_free(json_string);
        cJSON_Delete(json);
        return ESP_FAIL;
    }

    esp_http_client_set_method(https_client, HTTP_METHOD_POST);
    esp_http_client_set_header(https_client, "Content-Type", "application/json");
    esp_http_client_set_header(https_client, "User-Agent", "ESP32-finger-HTTPS/1.0");
    esp_http_client_set_header(https_client, "Connection", "close");
    esp_http_client_set_post_field(https_client, json_string, strlen(json_string));

    esp_err_t err = esp_http_client_perform(https_client);

    if (err == ESP_OK) {
        int status_code = esp_http_client_get_status_code(https_client);
        int content_length = esp_http_client_get_content_length(https_client);

        ESP_LOGI(TAG_HTTPS, "HTTPS response via %s - Status: %d, Length: %d", conn_type, status_code, content_length);

        if (status_code >= 200 && status_code < 300) {
            ESP_LOGI(TAG_HTTPS, "post_call data sent successfully via %s", conn_type);
        } else {
            ESP_LOGE(TAG_HTTPS, "HTTPS Server error status: %d", status_code);
            err = ESP_FAIL;
        }
    } else {
        ESP_LOGE(TAG_HTTPS, "HTTPS request failed via %s: %s", conn_type, esp_err_to_name(err));
    }

    esp_http_client_cleanup(https_client);
    cJSON_free(json_string);
    cJSON_Delete(json);

    return err;
}

esp_err_t send_post_call_to_https_server(const char *url, const char *data, bool is_duplicate) {
    return send_post_call_to_https_server_via_connection(url, data, is_duplicate, false);
}

esp_err_t send_post_call_to_https_server_ethernet(const char *url, const char *data, bool is_duplicate) {
    return send_post_call_to_https_server_via_connection(url, data, is_duplicate, true);
}

esp_err_t mqtt_publish_post_call_with_info(const char *url, const char *data, bool is_duplicate) {
    bool mqtt_success = false;
    
    if (mqtt_is_connected()) {
        cJSON *json = create_post_call_json_payload(url, data, is_duplicate, false);
        
        char *json_string = cJSON_Print(json);
        if (json_string != NULL) {
            const char *topic = "esp32/post_callscanner/data/wifi";
            int msg_id = esp_mqtt_client_publish(mqtt_client_wifi, topic, json_string, 0, 1, 0);
            
            if (msg_id >= 0) {
                ESP_LOGI(TAG, "post_call JSON published to MQTT WiFi, msg_id=%d", msg_id);
                ESP_LOGI(TAG, "MQTT WiFi JSON: %s", json_string);
                mqtt_success = true;
            } else {
                ESP_LOGE(TAG, "Failed to publish post_call JSON to MQTT WiFi");
            }
            
            free(json_string);
        }
        
        cJSON_Delete(json);
    } else {
        ESP_LOGE(TAG, "Cannot publish to MQTT WiFi - not connected");
    }
    
    return mqtt_success ? ESP_OK : ESP_FAIL;
}

esp_err_t mqtt_publish_post_call_with_info_ethernet(const char *url, const char *data, bool is_duplicate) {
    bool mqtt_success = false;
    
    if (mqtt_is_connected_ethernet()) {
        cJSON *json = create_post_call_json_payload(url, data, is_duplicate, true);
        
        char *json_string = cJSON_Print(json);
        if (json_string != NULL) {
            const char *topic = "esp32/post_callscanner/data/ethernet";
            int msg_id = esp_mqtt_client_publish(mqtt_client_ethernet, topic, json_string, 0, 1, 0);
            
            if (msg_id >= 0) {
                ESP_LOGI(TAG, "post_call JSON published to MQTT Ethernet, msg_id=%d", msg_id);
                ESP_LOGI(TAG, "MQTT Ethernet JSON: %s", json_string);
                mqtt_success = true;
            } else {
                ESP_LOGE(TAG, "Failed to publish post_call JSON to MQTT Ethernet");
            }
            
            free(json_string);
        }
        
        cJSON_Delete(json);
    } else {
        ESP_LOGE(TAG, "Cannot publish to MQTT Ethernet - not connected");
    }
    
    return mqtt_success ? ESP_OK : ESP_FAIL;
}

// === NEW DEVICE COMMUNICATION FUNCTIONS - OPTIONAL ===

esp_err_t mqtt_device_communication_init(uint8_t device_id) {
    current_device_id = device_id;
    device_communication_enabled = true;
    
    snprintf(mqtt_client_id_wifi, sizeof(mqtt_client_id_wifi), "%s%d_WIFI", MQTT_CLIENT_ID_PREFIX, device_id);
    snprintf(mqtt_client_id_ethernet, sizeof(mqtt_client_id_ethernet), "%s%d_ETH", MQTT_CLIENT_ID_PREFIX, device_id);
    
    ESP_LOGI(TAG, "Device communication enabled for device %d", device_id);
    return ESP_OK;
}

esp_err_t mqtt_device_communication_start(void) {
    if (!device_communication_enabled) {
        ESP_LOGW(TAG, "Device communication not initialized");
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "Device communication features started");
    return ESP_OK;
}

esp_err_t mqtt_set_data_callback(mqtt_data_callback_t callback) {
    data_callback = callback;
    return ESP_OK;
}

esp_err_t mqtt_set_discovery_callback(device_discovery_callback_t callback) {
    discovery_callback = callback;
    return ESP_OK;
}

esp_err_t mqtt_set_command_callback(command_callback_t callback) {
    command_callback = callback;
    return ESP_OK;
}

static cJSON* create_base_payload(void) {
    cJSON *json = cJSON_CreateObject();
    
    char timestamp[32];
    get_timestamp(timestamp, sizeof(timestamp));
    cJSON_AddStringToObject(json, "timestamp", timestamp);
    
    cJSON_AddNumberToObject(json, "device_id", current_device_id);
    cJSON_AddStringToObject(json, "device_name", DEVICE_ID1);
    cJSON_AddStringToObject(json, "location", LOCATION);
    
    return json;
}

esp_err_t mqtt_publish_access_event(const char* user_id, 
                                   access_type_t access_type,
                                   int status,
                                   uint8_t door_id,
                                   const char* timestamp,
                                   bool use_ethernet) {
    
    if (!device_communication_enabled) {
        ESP_LOGW(TAG, "Device communication not enabled");
        return ESP_FAIL;
    }
    
    bool success = false;
    cJSON *json = create_base_payload();
    
    cJSON_AddStringToObject(json, "user_id", user_id);
    cJSON_AddNumberToObject(json, "access_type", access_type);
    cJSON_AddNumberToObject(json, "status", status);
    cJSON_AddNumberToObject(json, "door_id", door_id);
    if (timestamp) {
        cJSON_AddStringToObject(json, "event_timestamp", timestamp);
    }
    
    char *json_string = cJSON_Print(json);
    if (json_string) {
        if (use_ethernet && mqtt_connected_ethernet) {
            int msg_id = esp_mqtt_client_publish(mqtt_client_ethernet, MQTT_TOPIC_ACCESS_LOGS, json_string, 0, 1, 0);
            if (msg_id >= 0) {
                ESP_LOGI(TAG, "Access event published via Ethernet");
                success = true;
            }
        } else if (!use_ethernet && mqtt_connected_wifi) {
            int msg_id = esp_mqtt_client_publish(mqtt_client_wifi, MQTT_TOPIC_ACCESS_LOGS, json_string, 0, 1, 0);
            if (msg_id >= 0) {
                ESP_LOGI(TAG, "Access event published via WiFi");
                success = true;
            }
        }
        
        free(json_string);
    }
    
    cJSON_Delete(json);
    return success ? ESP_OK : ESP_FAIL;
}

esp_err_t mqtt_publish_device_status(const char* device_ip, 
                                    uint8_t peer_count,
                                    bool use_ethernet) {
    
    if (!device_communication_enabled) {
        return ESP_OK; // Allow this for basic functionality
    }
    
    bool success = false;
    cJSON *json = create_base_payload();
    
    char ip_str[16];
    if (device_ip && strlen(device_ip) > 0) {
        cJSON_AddStringToObject(json, "ip_address", device_ip);
    } else {
        get_device_ip(ip_str, sizeof(ip_str), use_ethernet);
        cJSON_AddStringToObject(json, "ip_address", ip_str);
    }
    
    cJSON_AddNumberToObject(json, "peer_count", peer_count);
    cJSON_AddNumberToObject(json, "uptime_seconds", esp_timer_get_time() / 1000000);
    cJSON_AddStringToObject(json, "status", "online");
    
    char *json_string = cJSON_Print(json);
    if (json_string) {
        char topic[128];
        snprintf(topic, sizeof(topic), "%s/device_%d", MQTT_TOPIC_DEVICE_STATUS, current_device_id);
        
        if (use_ethernet && mqtt_connected_ethernet) {
            int msg_id = esp_mqtt_client_publish(mqtt_client_ethernet, topic, json_string, 0, 1, 0);
            if (msg_id >= 0) {
                ESP_LOGI(TAG, "Device status published via Ethernet");
                success = true;
            }
        } else if (!use_ethernet && mqtt_connected_wifi) {
            int msg_id = esp_mqtt_client_publish(mqtt_client_wifi, topic, json_string, 0, 1, 0);
            if (msg_id >= 0) {
                ESP_LOGI(TAG, "Device status published via WiFi");
                success = true;
            }
        }
        
        free(json_string);
    }
    
    cJSON_Delete(json);
    return success ? ESP_OK : ESP_FAIL;
}

esp_err_t mqtt_publish_discovery(uint8_t device_id, 
                                const char* device_ip,
                                bool use_ethernet) {
    
    if (!device_communication_enabled) {
        ESP_LOGW(TAG, "Device communication not enabled");
        return ESP_FAIL;
    }
    
    bool success = false;
    cJSON *json = cJSON_CreateObject();
    
    cJSON_AddNumberToObject(json, "device_id", device_id);
    cJSON_AddStringToObject(json, "ip_address", device_ip);
    cJSON_AddNumberToObject(json, "timestamp", esp_timer_get_time() / 1000000);
    cJSON_AddStringToObject(json, "device_type", "access_control");
    
    char *json_string = cJSON_Print(json);
    if (json_string) {
        if (use_ethernet && mqtt_connected_ethernet) {
            int msg_id = esp_mqtt_client_publish(mqtt_client_ethernet, MQTT_TOPIC_DEVICE_DISCOVERY, json_string, 0, 1, 0);
            if (msg_id >= 0) {
                ESP_LOGI(TAG, "Discovery published via Ethernet");
                success = true;
            }
        } else if (!use_ethernet && mqtt_connected_wifi) {
            int msg_id = esp_mqtt_client_publish(mqtt_client_wifi, MQTT_TOPIC_DEVICE_DISCOVERY, json_string, 0, 1, 0);
            if (msg_id >= 0) {
                ESP_LOGI(TAG, "Discovery published via WiFi");
                success = true;
            }
        }
        
        free(json_string);
    }
    
    cJSON_Delete(json);
    return success ? ESP_OK : ESP_FAIL;
}

esp_err_t mqtt_send_command(uint8_t target_device_id,
                           const char* command,
                           const char* params,
                           bool use_ethernet) {
    
    if (!device_communication_enabled) {
        ESP_LOGW(TAG, "Device communication not enabled");
        return ESP_FAIL;
    }
    
    bool success = false;
    cJSON *json = cJSON_CreateObject();
    
    cJSON_AddNumberToObject(json, "source_device_id", current_device_id);
    cJSON_AddNumberToObject(json, "target_device_id", target_device_id);
    cJSON_AddStringToObject(json, "command", command);
    
    if (params) {
        cJSON *params_json = cJSON_Parse(params);
        if (params_json) {
            cJSON_AddItemToObject(json, "params", params_json);
        } else {
            cJSON_AddStringToObject(json, "params", params);
        }
    }
    
    char timestamp[32];
    get_timestamp(timestamp, sizeof(timestamp));
    cJSON_AddStringToObject(json, "timestamp", timestamp);
    
    char *json_string = cJSON_Print(json);
    if (json_string) {
        char topic[128];
        snprintf(topic, sizeof(topic), "%s/device_%d", MQTT_TOPIC_DEVICE_COMMAND, target_device_id);
        
        if (use_ethernet && mqtt_connected_ethernet) {
            int msg_id = esp_mqtt_client_publish(mqtt_client_ethernet, topic, json_string, 0, 1, 0);
            if (msg_id >= 0) {
                ESP_LOGI(TAG, "Command sent via Ethernet to device %d", target_device_id);
                success = true;
            }
        } else if (!use_ethernet && mqtt_connected_wifi) {
            int msg_id = esp_mqtt_client_publish(mqtt_client_wifi, topic, json_string, 0, 1, 0);
            if (msg_id >= 0) {
                ESP_LOGI(TAG, "Command sent via WiFi to device %d", target_device_id);
                success = true;
            }
        }
        
        free(json_string);
    }
    
    cJSON_Delete(json);
    return success ? ESP_OK : ESP_FAIL;
}

esp_err_t mqtt_publish_to_topic(const char *topic, const char *payload) {
    if (!topic || !payload) return ESP_ERR_INVALID_ARG;
    
    esp_mqtt_client_handle_t active_client = NULL;
    const char *conn_type = "None";
    
    if (mqtt_connected_ethernet && mqtt_client_ethernet) {
        active_client = mqtt_client_ethernet;
        conn_type = "Ethernet";
    } else if (mqtt_connected_wifi && mqtt_client_wifi) {
        active_client = mqtt_client_wifi;
        conn_type = "WiFi";
    }
    
    if (!active_client) {
        ESP_LOGE(TAG, "Cannot publish to %s - MQTT client not connected", topic);
        return ESP_FAIL;
    }
    
    int msg_id = esp_mqtt_client_publish(active_client, topic, payload, 0, 1, 0);
    if (msg_id < 0) {
        ESP_LOGE(TAG, "Failed to publish to topic %s via %s (msg_id: %d)", topic, conn_type, msg_id);
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "MQTT published successfully to %s via %s, msg_id: %d", topic, conn_type, msg_id);
    return ESP_OK;
}