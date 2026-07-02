// access.c - Configuration Management for Communication Mode and URLs

#include "access.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include <string.h>
#include "gui.h"
static const char *TAG = "ACCESS_CONFIG";
static const char *NVS_NAMESPACE = "access_config";

// Configuration storage - Updated for multiple modes
typedef struct {
    uint8_t communication_mode;  // 0=HTTPS, 1=MQTT, 2=HTTP
    uint8_t device_mode;  
    // HTTPS URLs
    char https_heartbeat_url[256];
    char https_usercount_url[256];
    char https_userdetails_url[256];
    char https_attendance_url[256];
    
    // MQTT Settings
    char mqtt_broker_url[256];
    char mqtt_heartbeat_topic[128];
    char mqtt_usercount_topic[128];
    char mqtt_userdetails_topic[128];
    char mqtt_attendance_topic[128];
    
    // HTTP URLs (non-secure)
    char http_heartbeat_url[256];
    char http_usercount_url[256];
    char http_userdetails_url[256];
    char http_attendance_url[256];
} access_config_t;

static access_config_t config = {
    .communication_mode = 1,  // Default to MQTT
    
    // HTTPS URLs (unused in local MQTT mode, pointed to local placeholders)
    .https_heartbeat_url = "http://127.0.0.1/heartbeat",
    .https_usercount_url = "http://127.0.0.1/usercount",
    .https_userdetails_url = "http://127.0.0.1/userdetails",
    .https_attendance_url = "http://127.0.0.1/attendance",
    
    // MQTT Settings (default local broker and topics)
    .mqtt_broker_url = "mqtt://mqtt.fieldseasy.com:1883",
    .mqtt_heartbeat_topic = "esp32/access/heartbeat",
    .mqtt_usercount_topic = "esp32/access/usercount",
    .mqtt_userdetails_topic = "esp32/access/userdetails",
    .mqtt_attendance_topic = "esp32/access/attendance",
    
    // HTTP URLs (unused, pointed to local placeholders)
    .http_heartbeat_url = "http://127.0.0.1/heartbeat",
    .http_usercount_url = "http://127.0.0.1/usercount",
    .http_userdetails_url = "http://127.0.0.1/userdetails",
    .http_attendance_url = "http://127.0.0.1/attendance"
};

static bool config_initialized = false;
static nvs_handle_t access_nvs_handle;

// Initialize configuration system
uint8_t access_get_device_mode(void) {
    return config.device_mode;
}

esp_err_t access_set_device_mode(uint8_t mode) {
    if (mode > 1) {  // 0=SERVER_ONLY, 1=MANUAL_ENROLL
        ESP_LOGE(TAG, "Invalid device mode: %d", mode);
        return ESP_ERR_INVALID_ARG;
    }
    
    config.device_mode = mode;
    const char* mode_names[] = {"Server Only", "Manual Enroll"};
    ESP_LOGI(TAG, "Device mode set to: %s", mode_names[mode]);
    
    return access_config_save();
}
const char* access_get_device_mode_string(void) {
    const char* mode_strings[] = {"Server Only", "Manual Enroll"};
    if (config.device_mode <= 1) {
        return mode_strings[config.device_mode];
    }
    return "UNKNOWN";
}

// Check if manual enrollment is enabled
bool access_is_manual_enroll_enabled(void) {
    return config.device_mode == 1;
}

esp_err_t access_config_init(void) {
    if (config_initialized) {
        return ESP_OK;
    }
    
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &access_nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS handle: %s", esp_err_to_name(err));
        return err;
    }
    
    // Load configuration from NVS
    size_t required_size = sizeof(access_config_t);
    err = nvs_get_blob(access_nvs_handle, "config", &config, &required_size);
    
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGI(TAG, "Configuration not found, using defaults");
        // Save default configuration
        access_config_save();
    } else if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error reading config from NVS: %s", esp_err_to_name(err));
        return err;
    } else {
        ESP_LOGI(TAG, "Configuration loaded from NVS");
    }
    
    config_initialized = true;
    ESP_LOGI(TAG, "Access configuration initialized");

    // Migrate old default IPs to production broker
    if (strstr(config.mqtt_broker_url, "192.168.1.100") != NULL ||
        strstr(config.mqtt_broker_url, "test.mosquitto.org") != NULL) {
        ESP_LOGI(TAG, "Migrating old default broker IP (%s) to mqtt.fieldseasy.com", config.mqtt_broker_url);
        strncpy(config.mqtt_broker_url, "mqtt://mqtt.fieldseasy.com:1883", sizeof(config.mqtt_broker_url) - 1);
        config.mqtt_broker_url[sizeof(config.mqtt_broker_url) - 1] = '\0';
        access_config_save();
    }

    return ESP_OK;
}

// Save configuration to NVS
esp_err_t access_config_save(void) {
    if (!config_initialized) {
        return ESP_ERR_INVALID_STATE;
    }
    
    esp_err_t err = nvs_set_blob(access_nvs_handle, "config", &config, sizeof(access_config_t));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error saving config to NVS: %s", esp_err_to_name(err));
        return err;
    }
    
    err = nvs_commit(access_nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error committing NVS: %s", esp_err_to_name(err));
        return err;
    }
    
    ESP_LOGI(TAG, "Configuration saved to NVS");
    return ESP_OK;
}

// Cleanup configuration
void access_config_cleanup(void) {
    if (config_initialized) {
        nvs_close(access_nvs_handle);
        config_initialized = false;
        ESP_LOGI(TAG, "Access configuration cleaned up");
    }
}

// Communication Mode Functions
uint8_t access_get_communication_mode(void) {
    return config.communication_mode;
}

esp_err_t access_set_communication_mode(uint8_t mode) {
    if (mode > 2) {  // 0=HTTPS, 1=MQTT, 2=HTTP
        ESP_LOGE(TAG, "Invalid communication mode: %d", mode);
        return ESP_ERR_INVALID_ARG;
    }
    
    config.communication_mode = mode;
    const char* mode_names[] = {"HTTPS", "MQTT", "HTTP"};
    ESP_LOGI(TAG, "Communication mode set to: %s", mode_names[mode]);
    
    return access_config_save();
}

// URL Configuration Functions - Updated for mode-specific URLs
const char* access_get_heartbeat_url(void) {
    switch (config.communication_mode) {
        case ACCESS_MODE_HTTPS:
            return config.https_heartbeat_url;
        case ACCESS_MODE_MQTT:
            return config.mqtt_heartbeat_topic;  // For MQTT, return topic
        case ACCESS_MODE_HTTP:
            return config.http_heartbeat_url;
        default:
            return config.https_heartbeat_url;
    }
}

esp_err_t access_set_heartbeat_url(const char* url) {
    if (url == NULL) {
        ESP_LOGE(TAG, "Invalid heartbeat URL");
        return ESP_ERR_INVALID_ARG;
    }
    
    switch (config.communication_mode) {
        case ACCESS_MODE_HTTPS:
            if (strlen(url) >= sizeof(config.https_heartbeat_url)) return ESP_ERR_INVALID_ARG;
            strncpy(config.https_heartbeat_url, url, sizeof(config.https_heartbeat_url) - 1);
            config.https_heartbeat_url[sizeof(config.https_heartbeat_url) - 1] = '\0';
            break;
        case ACCESS_MODE_MQTT:
            if (strlen(url) >= sizeof(config.mqtt_heartbeat_topic)) return ESP_ERR_INVALID_ARG;
            strncpy(config.mqtt_heartbeat_topic, url, sizeof(config.mqtt_heartbeat_topic) - 1);
            config.mqtt_heartbeat_topic[sizeof(config.mqtt_heartbeat_topic) - 1] = '\0';
            break;
        case ACCESS_MODE_HTTP:
            if (strlen(url) >= sizeof(config.http_heartbeat_url)) return ESP_ERR_INVALID_ARG;
            strncpy(config.http_heartbeat_url, url, sizeof(config.http_heartbeat_url) - 1);
            config.http_heartbeat_url[sizeof(config.http_heartbeat_url) - 1] = '\0';
            break;
        default:
            return ESP_ERR_INVALID_ARG;
    }
    
    ESP_LOGI(TAG, "Heartbeat URL/Topic updated for mode %s", access_get_mode_string());
    return access_config_save();
}

const char* access_get_usercount_url(void) {
    switch (config.communication_mode) {
        case ACCESS_MODE_HTTPS:
            return config.https_usercount_url;
        case ACCESS_MODE_MQTT:
            return config.mqtt_usercount_topic;
        case ACCESS_MODE_HTTP:
            return config.http_usercount_url;
        default:
            return config.https_usercount_url;
    }
}

esp_err_t access_set_usercount_url(const char* url) {
    if (url == NULL) {
        ESP_LOGE(TAG, "Invalid user count URL");
        return ESP_ERR_INVALID_ARG;
    }
    
    switch (config.communication_mode) {
        case ACCESS_MODE_HTTPS:
            if (strlen(url) >= sizeof(config.https_usercount_url)) return ESP_ERR_INVALID_ARG;
            strncpy(config.https_usercount_url, url, sizeof(config.https_usercount_url) - 1);
            config.https_usercount_url[sizeof(config.https_usercount_url) - 1] = '\0';
            break;
        case ACCESS_MODE_MQTT:
            if (strlen(url) >= sizeof(config.mqtt_usercount_topic)) return ESP_ERR_INVALID_ARG;
            strncpy(config.mqtt_usercount_topic, url, sizeof(config.mqtt_usercount_topic) - 1);
            config.mqtt_usercount_topic[sizeof(config.mqtt_usercount_topic) - 1] = '\0';
            break;
        case ACCESS_MODE_HTTP:
            if (strlen(url) >= sizeof(config.http_usercount_url)) return ESP_ERR_INVALID_ARG;
            strncpy(config.http_usercount_url, url, sizeof(config.http_usercount_url) - 1);
            config.http_usercount_url[sizeof(config.http_usercount_url) - 1] = '\0';
            break;
        default:
            return ESP_ERR_INVALID_ARG;
    }
    
    ESP_LOGI(TAG, "User count URL/Topic updated for mode %s", access_get_mode_string());
    return access_config_save();
}

const char* access_get_userdetails_url(void) {
    switch (config.communication_mode) {
        case ACCESS_MODE_HTTPS:
            return config.https_userdetails_url;
        case ACCESS_MODE_MQTT:
            return config.mqtt_userdetails_topic;
        case ACCESS_MODE_HTTP:
            return config.http_userdetails_url;
        default:
            return config.https_userdetails_url;
    }
}

esp_err_t access_set_userdetails_url(const char* url) {
    if (url == NULL) {
        ESP_LOGE(TAG, "Invalid user details URL");
        return ESP_ERR_INVALID_ARG;
    }
    
    switch (config.communication_mode) {
        case ACCESS_MODE_HTTPS:
            if (strlen(url) >= sizeof(config.https_userdetails_url)) return ESP_ERR_INVALID_ARG;
            strncpy(config.https_userdetails_url, url, sizeof(config.https_userdetails_url) - 1);
            config.https_userdetails_url[sizeof(config.https_userdetails_url) - 1] = '\0';
            break;
        case ACCESS_MODE_MQTT:
            if (strlen(url) >= sizeof(config.mqtt_userdetails_topic)) return ESP_ERR_INVALID_ARG;
            strncpy(config.mqtt_userdetails_topic, url, sizeof(config.mqtt_userdetails_topic) - 1);
            config.mqtt_userdetails_topic[sizeof(config.mqtt_userdetails_topic) - 1] = '\0';
            break;
        case ACCESS_MODE_HTTP:
            if (strlen(url) >= sizeof(config.http_userdetails_url)) return ESP_ERR_INVALID_ARG;
            strncpy(config.http_userdetails_url, url, sizeof(config.http_userdetails_url) - 1);
            config.http_userdetails_url[sizeof(config.http_userdetails_url) - 1] = '\0';
            break;
        default:
            return ESP_ERR_INVALID_ARG;
    }
    
    ESP_LOGI(TAG, "User details URL/Topic updated for mode %s", access_get_mode_string());
    return access_config_save();
}

const char* access_get_attendance_url(void) {
    switch (config.communication_mode) {
        case ACCESS_MODE_HTTPS:
            return config.https_attendance_url;
        case ACCESS_MODE_MQTT:
            return config.mqtt_attendance_topic;
        case ACCESS_MODE_HTTP:
            return config.http_attendance_url;
        default:
            return config.https_attendance_url;
    }
}

esp_err_t access_set_attendance_url(const char* url) {
    if (url == NULL) {
        ESP_LOGE(TAG, "Invalid attendance URL");
        return ESP_ERR_INVALID_ARG;
    }
    
    switch (config.communication_mode) {
        case ACCESS_MODE_HTTPS:
            if (strlen(url) >= sizeof(config.https_attendance_url)) return ESP_ERR_INVALID_ARG;
            strncpy(config.https_attendance_url, url, sizeof(config.https_attendance_url) - 1);
            config.https_attendance_url[sizeof(config.https_attendance_url) - 1] = '\0';
            break;
        case ACCESS_MODE_MQTT:
            if (strlen(url) >= sizeof(config.mqtt_attendance_topic)) return ESP_ERR_INVALID_ARG;
            strncpy(config.mqtt_attendance_topic, url, sizeof(config.mqtt_attendance_topic) - 1);
            config.mqtt_attendance_topic[sizeof(config.mqtt_attendance_topic) - 1] = '\0';
            break;
        case ACCESS_MODE_HTTP:
            if (strlen(url) >= sizeof(config.http_attendance_url)) return ESP_ERR_INVALID_ARG;
            strncpy(config.http_attendance_url, url, sizeof(config.http_attendance_url) - 1);
            config.http_attendance_url[sizeof(config.http_attendance_url) - 1] = '\0';
            break;
        default:
            return ESP_ERR_INVALID_ARG;
    }
    
    ESP_LOGI(TAG, "Attendance URL/Topic updated for mode %s", access_get_mode_string());
    return access_config_save();
}

// Get current mode as string
const char* access_get_mode_string(void) {
    const char* mode_strings[] = {"HTTPS", "MQTT", "HTTP"};
    if (config.communication_mode <= 2) {
        return mode_strings[config.communication_mode];
    }
    return "UNKNOWN";
}

// Get URL based on function type
const char* access_get_url_by_type(access_url_type_t type) {
    switch (type) {
        case ACCESS_URL_HEARTBEAT:
            return access_get_heartbeat_url();
        case ACCESS_URL_USERCOUNT:
            return access_get_usercount_url();
        case ACCESS_URL_USERDETAILS:
            return access_get_userdetails_url();
        case ACCESS_URL_ATTENDANCE:
            return access_get_attendance_url();
        default:
            ESP_LOGE(TAG, "Invalid URL type: %d", type);
            return NULL;
    }
}

// NEW: Get MQTT broker URL
const char* access_get_mqtt_broker_url(void) {
    return config.mqtt_broker_url;
}

esp_err_t access_set_mqtt_broker_url(const char* url) {
    if (url == NULL || strlen(url) >= sizeof(config.mqtt_broker_url)) {
        ESP_LOGE(TAG, "Invalid MQTT broker URL");
        return ESP_ERR_INVALID_ARG;
    }
    
    strncpy(config.mqtt_broker_url, url, sizeof(config.mqtt_broker_url) - 1);
    config.mqtt_broker_url[sizeof(config.mqtt_broker_url) - 1] = '\0';
    ESP_LOGI(TAG, "MQTT broker URL updated");
    
    return access_config_save();
}

// Print current configuration
void access_config_print(void) {
    ESP_LOGI(TAG, "=== ACCESS CONFIGURATION ===");
    ESP_LOGI(TAG, "Communication Mode: %s (%d)", access_get_mode_string(), config.communication_mode);
    
    if (config.communication_mode == ACCESS_MODE_HTTPS) {
        ESP_LOGI(TAG, "HTTPS URLs:");
        ESP_LOGI(TAG, "  Heartbeat: %s", config.https_heartbeat_url);
        ESP_LOGI(TAG, "  User Count: %s", config.https_usercount_url);
        ESP_LOGI(TAG, "  User Details: %s", config.https_userdetails_url);
        ESP_LOGI(TAG, "  Attendance: %s", config.https_attendance_url);
    } else if (config.communication_mode == ACCESS_MODE_MQTT) {
        ESP_LOGI(TAG, "MQTT Configuration:");
        ESP_LOGI(TAG, "  Broker: %s", config.mqtt_broker_url);
        ESP_LOGI(TAG, "  Heartbeat Topic: %s", config.mqtt_heartbeat_topic);
        ESP_LOGI(TAG, "  User Count Topic: %s", config.mqtt_usercount_topic);
        ESP_LOGI(TAG, "  User Details Topic: %s", config.mqtt_userdetails_topic);
        ESP_LOGI(TAG, "  Attendance Topic: %s", config.mqtt_attendance_topic);
    } else if (config.communication_mode == ACCESS_MODE_HTTP) {
        ESP_LOGI(TAG, "HTTP URLs:");
        ESP_LOGI(TAG, "  Heartbeat: %s", config.http_heartbeat_url);
        ESP_LOGI(TAG, "  User Count: %s", config.http_usercount_url);
        ESP_LOGI(TAG, "  User Details: %s", config.http_userdetails_url);
        ESP_LOGI(TAG, "  Attendance: %s", config.http_attendance_url);
    }
    ESP_LOGI(TAG, "============================");
}

// Reset to default configuration
esp_err_t access_config_reset_defaults(void) {
    config.communication_mode = 1;  // MQTT
    
    // Reset HTTPS URLs to local placeholders
    strncpy(config.https_heartbeat_url, "http://127.0.0.1/heartbeat", sizeof(config.https_heartbeat_url) - 1);
    strncpy(config.https_usercount_url, "http://127.0.0.1/usercount", sizeof(config.https_usercount_url) - 1);
    strncpy(config.https_userdetails_url, "http://127.0.0.1/userdetails", sizeof(config.https_userdetails_url) - 1);
    strncpy(config.https_attendance_url, "http://127.0.0.1/attendance", sizeof(config.https_attendance_url) - 1);
    
    // Reset MQTT settings to local broker
    strncpy(config.mqtt_broker_url, "mqtt://mqtt.fieldseasy.com:1883", sizeof(config.mqtt_broker_url) - 1);
    strncpy(config.mqtt_heartbeat_topic, "esp32/access/heartbeat", sizeof(config.mqtt_heartbeat_topic) - 1);
    strncpy(config.mqtt_usercount_topic, "esp32/access/usercount", sizeof(config.mqtt_usercount_topic) - 1);
    strncpy(config.mqtt_userdetails_topic, "esp32/access/userdetails", sizeof(config.mqtt_userdetails_topic) - 1);
    strncpy(config.mqtt_attendance_topic, "esp32/access/attendance", sizeof(config.mqtt_attendance_topic) - 1);
    
    // Reset HTTP URLs to local placeholders
    strncpy(config.http_heartbeat_url, "http://127.0.0.1/heartbeat", sizeof(config.http_heartbeat_url) - 1);
    strncpy(config.http_usercount_url, "http://127.0.0.1/usercount", sizeof(config.http_usercount_url) - 1);
    strncpy(config.http_userdetails_url, "http://127.0.0.1/userdetails", sizeof(config.http_userdetails_url) - 1);
    strncpy(config.http_attendance_url, "http://127.0.0.1/attendance", sizeof(config.http_attendance_url) - 1);
    
    ESP_LOGI(TAG, "Configuration reset to defaults");
    return access_config_save();
}