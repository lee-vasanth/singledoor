/*
 * Device Communication Implementation - Always On
 * Automatic device-to-device communication for access control
 */

#include "device_comm.h"
#include "esp_log.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "driver/gpio.h"
#include <string.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "mqtt_manager.h"
#include "modes.h"

static const char *TAG = "DEVICE_COMM";

// Module state - Always running once initialized
static bool module_active = false;
static device_comm_config_t current_config;
static char current_device_ip[16] = "0.0.0.0";

// Peer management
static peer_device_t discovered_peers[MAX_PEERS];
static int peer_count = 0;

// Access records from peer devices
static device_access_record_t peer_records[MAX_STORED_RECORDS];
static int peer_record_count = 0;

// Callbacks
static device_comm_data_received_callback_t data_callback = NULL;
static device_comm_peer_discovered_callback_t discovery_callback = NULL;

// Task handles
static TaskHandle_t tcp_server_task_handle = NULL;
static TaskHandle_t discovery_server_task_handle = NULL;
static TaskHandle_t discovery_broadcast_task_handle = NULL;
static TaskHandle_t gpio_monitor_task_handle = NULL;

// Forward declarations
static void tcp_server_task(void *pvParameters);
static void discovery_server_task(void *pvParameters);
static void discovery_broadcast_task(void *pvParameters);
static void gpio_monitor_task(void *pvParameters);

// === UTILITY FUNCTIONS ===

static void device_get_timestamp(char* timestamp_str) {
    static int counter = 0;
    counter = (counter + 1) % 1000;
    int timestamp_val = 121811 + counter;
    snprintf(timestamp_str, 7, "%06d", timestamp_val % 1000000);
}

static bool parse_access_data(const char* data, device_access_record_t* record) {
    char* data_copy = strdup(data);
    if (!data_copy) return false;
    
    char* user_id = strtok(data_copy, ",");
    char* timestamp_str = strtok(NULL, ",");
    char* door_str = strtok(NULL, ",");
    char* status_str = strtok(NULL, ",");
    
    if (user_id && timestamp_str && door_str && status_str) {
        if (strlen(user_id) <= 10) {
            strncpy(record->user_id, user_id, sizeof(record->user_id) - 1);
            record->user_id[sizeof(record->user_id) - 1] = '\0';
            
            strncpy(record->timestamp, timestamp_str, sizeof(record->timestamp) - 1);
            record->timestamp[sizeof(record->timestamp) - 1] = '\0';
            
            record->door = atoi(door_str);
            record->status = 1;
            record->access_level = 0x81;
            record->source_device = 0;
            
            free(data_copy);
            return true;
        }
    }
    
    free(data_copy);
    return false;
}

static uint8_t find_peer_device_by_ip(const char* ip_address) {
    for (int i = 0; i < peer_count; i++) {
        if (strcmp(discovered_peers[i].ip_address, ip_address) == 0) {
            return discovered_peers[i].device_id;
        }
    }
    return 0;
}

static void store_peer_record(const device_access_record_t* record) {
    if (peer_record_count < MAX_STORED_RECORDS) {
        peer_records[peer_record_count] = *record;
        peer_record_count++;
        
        ESP_LOGI(TAG, "Stored peer record #%d: User=%s, Door=%d, Device=%d", 
                 peer_record_count, record->user_id, record->door, record->source_device);
        
        // Notify via callback if set
        if (data_callback) {
            char data_str[64];
            snprintf(data_str, sizeof(data_str), "%s,%s,%d,IN", 
                     record->user_id, record->timestamp, record->door);
            data_callback(data_str, "peer");
        }
        
        // Also send to MQTT if available
        if (mqtt_is_connected() || mqtt_is_connected_ethernet()) {
            mqtt_publish_access_event(record->user_id, ACCESS_TYPE_RFID, ACCESS_GRANTED, 
                                     record->door, record->timestamp, false);
        }
    } else {
        ESP_LOGW(TAG, "Peer record storage full!");
    }
}

// === NETWORK TASKS ===

static void tcp_server_task(void *pvParameters) {
    char rx_buffer[128];
    char addr_str[128];
    int addr_family = AF_INET;
    int ip_protocol = IPPROTO_TCP;

    struct sockaddr_in dest_addr;
    dest_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(ACCESS_CONTROL_PORT);

    int listen_sock = socket(addr_family, SOCK_STREAM, ip_protocol);
    if (listen_sock < 0) {
        ESP_LOGE(TAG, "Unable to create socket: errno %d", errno);
        vTaskDelete(NULL);
        return;
    }

    int opt = 1;
    setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    ESP_LOGI(TAG, "TCP server socket created");

    int err = bind(listen_sock, (struct sockaddr *)&dest_addr, sizeof(dest_addr));
    if (err != 0) {
        ESP_LOGE(TAG, "Socket unable to bind: errno %d", errno);
        goto CLEAN_UP;
    }
    ESP_LOGI(TAG, "TCP server bound to port %d", ACCESS_CONTROL_PORT);

    err = listen(listen_sock, 1);
    if (err != 0) {
        ESP_LOGE(TAG, "Error occurred during listen: errno %d", errno);
        goto CLEAN_UP;
    }

    while (module_active) {
        ESP_LOGD(TAG, "Waiting for TCP connections...");

        struct sockaddr_storage source_addr;
        socklen_t addr_len = sizeof(source_addr);
        int sock = accept(listen_sock, (struct sockaddr *)&source_addr, &addr_len);
        if (sock < 0) {
            if (module_active) {
                ESP_LOGE(TAG, "Unable to accept connection: errno %d", errno);
            }
            break;
        }

        struct timeval timeout;
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

        if (source_addr.ss_family == PF_INET) {
            inet_ntoa_r(((struct sockaddr_in *)&source_addr)->sin_addr, addr_str, sizeof(addr_str) - 1);
        }
        ESP_LOGI(TAG, "Connection from: %s", addr_str);

        int len = recv(sock, rx_buffer, sizeof(rx_buffer) - 1, 0);
        if (len > 0) {
            rx_buffer[len] = 0;
            ESP_LOGI(TAG, "Received %d bytes: %s", len, rx_buffer);

            device_access_record_t record;
            if (parse_access_data(rx_buffer, &record)) {
                record.source_device = find_peer_device_by_ip(addr_str);
                if (record.source_device == 0) {
                    record.source_device = 99; // Unknown device
                }
                
                store_peer_record(&record);
                ESP_LOGI(TAG, "Parsed access from device %d: User=%s, Door=%d", 
                         record.source_device, record.user_id, record.door);
            }
        }

        shutdown(sock, 0);
        close(sock);
    }

CLEAN_UP:
    close(listen_sock);
    tcp_server_task_handle = NULL;
    vTaskDelete(NULL);
}

static void discovery_server_task(void *pvParameters) {
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "Unable to create discovery socket: errno %d", errno);
        discovery_server_task_handle = NULL;
        vTaskDelete(NULL);
        return;
    }
    
    struct sockaddr_in dest_addr;
    dest_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(DISCOVERY_PORT);
    
    int err = bind(sock, (struct sockaddr *)&dest_addr, sizeof(dest_addr));
    if (err != 0) {
        ESP_LOGE(TAG, "Discovery socket unable to bind: errno %d", errno);
        close(sock);
        discovery_server_task_handle = NULL;
        vTaskDelete(NULL);
        return;
    }
    
    ESP_LOGI(TAG, "Discovery server listening on port %d", DISCOVERY_PORT);
    
    char rx_buffer[128];
    struct sockaddr_in source_addr;
    socklen_t addr_len = sizeof(source_addr);
    
    while (module_active) {
        int len = recvfrom(sock, rx_buffer, sizeof(rx_buffer)-1, 0,
                          (struct sockaddr*)&source_addr, &addr_len);
        if (len > 0) {
            rx_buffer[len] = 0;
            
            char peer_ip[16];
            inet_ntoa_r(source_addr.sin_addr, peer_ip, sizeof(peer_ip));
            
            if (strncmp(rx_buffer, "ACCESS_DEVICE:", 14) == 0) {
                char* colon1 = strchr(rx_buffer + 14, ':');
                if (colon1) {
                    *colon1 = '\0';
                    int discovered_device_id = atoi(rx_buffer + 14);
                    char* discovered_ip = colon1 + 1;
                    
                    if (discovered_device_id == current_config.device_id) {
                        continue; // Skip our own broadcasts
                    }
                    
                    bool found = false;
                    for (int i = 0; i < peer_count; i++) {
                        if (discovered_peers[i].device_id == discovered_device_id) {
                            strcpy(discovered_peers[i].ip_address, discovered_ip);
                            discovered_peers[i].last_seen = xTaskGetTickCount();
                            discovered_peers[i].is_active = true;
                            found = true;
                            break;
                        }
                    }
                    
                    if (!found && peer_count < MAX_PEERS) {
                        strcpy(discovered_peers[peer_count].ip_address, discovered_ip);
                        discovered_peers[peer_count].device_id = discovered_device_id;
                        discovered_peers[peer_count].is_active = true;
                        discovered_peers[peer_count].last_seen = xTaskGetTickCount();
                        peer_count++;
                        
                        ESP_LOGI(TAG, "🔍 Discovered new device %d at %s", 
                                discovered_device_id, discovered_ip);
                        
                        // Notify via callback
                        if (discovery_callback) {
                            discovery_callback(discovered_device_id, discovered_ip);
                        }
                        
                        // Also publish to MQTT
                        if (mqtt_is_connected() || mqtt_is_connected_ethernet()) {
                            mqtt_publish_discovery(discovered_device_id, discovered_ip, false);
                        }
                    }
                }
            }
        }
        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
    
    close(sock);
    discovery_server_task_handle = NULL;
    vTaskDelete(NULL);
}

static void discovery_broadcast_task(void *pvParameters) {
    while (module_active) {
        if (strlen(current_device_ip) > 7) { // Valid IP check
            int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            if (sock >= 0) {
                int broadcast = 1;
                setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast));
                
                struct sockaddr_in dest_addr;
                dest_addr.sin_addr.s_addr = inet_addr("255.255.255.255");
                dest_addr.sin_family = AF_INET;
                dest_addr.sin_port = htons(DISCOVERY_PORT);
                
                char discovery_msg[64];
                snprintf(discovery_msg, sizeof(discovery_msg), "ACCESS_DEVICE:%d:%s", 
                         current_config.device_id, current_device_ip);
                
                int result = sendto(sock, discovery_msg, strlen(discovery_msg), 0, 
                                   (struct sockaddr*)&dest_addr, sizeof(dest_addr));
                
                if (result > 0) {
                    ESP_LOGD(TAG, "📡 Broadcast sent: %s", discovery_msg);
                }
                
                close(sock);
            }
        }
        vTaskDelay(30000 / portTICK_PERIOD_MS); // 30 seconds
    }
    
    discovery_broadcast_task_handle = NULL;
    vTaskDelete(NULL);
}

static void gpio_monitor_task(void *pvParameters) {
    const char* test_user_ids[] = {"1234567890", "0987654321"};
    
    while (module_active) {
        // Check Door 1 trigger
        if (current_config.door1_gpio > 0 && gpio_get_level(current_config.door1_gpio) == 0) {
            ESP_LOGI(TAG, "🚪 Device %d - Door 1 triggered!", current_config.device_id);
            
            device_comm_send_access_event(test_user_ids[0], 1, "GPIO");
            
            while (gpio_get_level(current_config.door1_gpio) == 0) {
                vTaskDelay(50 / portTICK_PERIOD_MS);
            }
        }
        
        // Check Door 2 trigger
        if (current_config.door2_gpio > 0 && gpio_get_level(current_config.door2_gpio) == 0) {
            ESP_LOGI(TAG, "🚪 Device %d - Door 2 triggered!", current_config.device_id);
            
            device_comm_send_access_event(test_user_ids[1], 2, "GPIO");
            
            while (gpio_get_level(current_config.door2_gpio) == 0) {
                vTaskDelay(50 / portTICK_PERIOD_MS);
            }
        }
        
        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
    
    gpio_monitor_task_handle = NULL;
    vTaskDelete(NULL);
}

// === PUBLIC FUNCTIONS - SIMPLIFIED ALWAYS-ON API ===

esp_err_t device_comm_init_and_start(device_comm_config_t *config) {
    if (module_active) {
        ESP_LOGW(TAG, "Device communication already active");
        return ESP_OK;
    }
    
    if (!config) {
        return ESP_ERR_INVALID_ARG;
    }
    
    memcpy(&current_config, config, sizeof(device_comm_config_t));
    
    // Configure GPIO if needed
    if (config->door1_gpio > 0 || config->door2_gpio > 0) {
        gpio_config_t gpio_conf = {0};
        
        if (config->door1_gpio > 0) {
            gpio_conf.pin_bit_mask |= (1ULL << config->door1_gpio);
        }
        if (config->door2_gpio > 0) {
            gpio_conf.pin_bit_mask |= (1ULL << config->door2_gpio);
        }
        
        if (gpio_conf.pin_bit_mask > 0) {
            gpio_conf.mode = GPIO_MODE_INPUT;
            gpio_conf.pull_up_en = GPIO_PULLUP_ENABLE;
            gpio_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
            gpio_conf.intr_type = GPIO_INTR_DISABLE;
            gpio_config(&gpio_conf);
        }
    }
    
    module_active = true;
    
    // Start all services immediately
    xTaskCreate(tcp_server_task, "device_tcp_server", 4096, NULL, 6, &tcp_server_task_handle);
    xTaskCreate(discovery_server_task, "device_discovery_srv", 4096, NULL, 3, &discovery_server_task_handle);
    xTaskCreate(discovery_broadcast_task, "device_discovery_bc", 2048, NULL, 2, &discovery_broadcast_task_handle);
    
    // Start GPIO monitoring only if GPIO pins are configured
    if (config->door1_gpio > 0 || config->door2_gpio > 0) {
        xTaskCreate(gpio_monitor_task, "device_gpio_monitor", 4096, NULL, 4, &gpio_monitor_task_handle);
        ESP_LOGI(TAG, "⚡ GPIO monitoring started for pins %d and %d", config->door1_gpio, config->door2_gpio);
    }
    
    ESP_LOGI(TAG, "🚀 Device communication started for device %d", config->device_id);
    ESP_LOGI(TAG, "📡 TCP server on port %d", ACCESS_CONTROL_PORT);
    ESP_LOGI(TAG, "🔍 Discovery on port %d", DISCOVERY_PORT);
    
    return ESP_OK;
}

esp_err_t device_comm_send_access_event(const char* user_id, uint8_t door, const char* access_type) {
    if (!module_active) {
        ESP_LOGW(TAG, "Device communication not active");
        return ESP_FAIL;
    }
    
    char timestamp[7];
    device_get_timestamp(timestamp);
    
    char access_data[64];
    snprintf(access_data, sizeof(access_data), "%s,%s,%d,IN", user_id, timestamp, door);
    
    ESP_LOGI(TAG, "📤 Sending access event: %s (via %s)", access_data, access_type);
    
    // Send to all discovered peers
    int sent_count = 0;
    for (int i = 0; i < peer_count; i++) {
        if (discovered_peers[i].is_active && discovered_peers[i].device_id != current_config.device_id) {
            int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            if (sock >= 0) {
                struct sockaddr_in dest_addr;
                dest_addr.sin_addr.s_addr = inet_addr(discovered_peers[i].ip_address);
                dest_addr.sin_family = AF_INET;
                dest_addr.sin_port = htons(ACCESS_CONTROL_PORT);

                if (connect(sock, (struct sockaddr *)&dest_addr, sizeof(dest_addr)) == 0) {
                    if (send(sock, access_data, strlen(access_data), 0) > 0) {
                        ESP_LOGI(TAG, "✅ Sent to device %d (%s)", 
                                discovered_peers[i].device_id, discovered_peers[i].ip_address);
                        sent_count++;
                    }
                } else {
                    ESP_LOGW(TAG, "❌ Failed to connect to device %d", discovered_peers[i].device_id);
                    discovered_peers[i].is_active = false;
                }
                close(sock);
            }
        }
    }
    
    // Also publish to MQTT
    if (mqtt_is_connected() || mqtt_is_connected_ethernet()) {
        device_access_type_t mqtt_type = DEVICE_ACCESS_TYPE_RFID; // Default
        if (strcmp(access_type, "FINGERPRINT") == 0) mqtt_type = DEVICE_ACCESS_TYPE_FINGERPRINT;
        else if (strcmp(access_type, "PIN") == 0) mqtt_type = DEVICE_ACCESS_TYPE_PIN;
        
        mqtt_publish_access_event(user_id, mqtt_type, ACCESS_GRANTED, door, timestamp, false);
    }
    
    ESP_LOGI(TAG, "📡 Access event sent to %d peers", sent_count);
    return ESP_OK;
}

int device_comm_get_peer_list(peer_device_t* peers, int max_peers) {
    int count = (peer_count < max_peers) ? peer_count : max_peers;
    for (int i = 0; i < count; i++) {
        peers[i] = discovered_peers[i];
    }
    return count;
}

int device_comm_get_peer_count(void) {
    return peer_count;
}

esp_err_t device_comm_get_current_ip(char* ip_buffer, size_t buffer_size) {
    if (strlen(current_device_ip) > 0) {
        strncpy(ip_buffer, current_device_ip, buffer_size - 1);
        ip_buffer[buffer_size - 1] = '\0';
        return ESP_OK;
    }
    
    // Try to get IP from network interface
    esp_netif_ip_info_t ip_info;
    esp_netif_t *netif = esp_netif_get_handle_from_ifkey("ETH_DEF");
    if (netif && esp_netif_get_ip_info(netif, &ip_info) == ESP_OK) {
        snprintf(current_device_ip, sizeof(current_device_ip), IPSTR, IP2STR(&ip_info.ip));
        strncpy(ip_buffer, current_device_ip, buffer_size - 1);
        ip_buffer[buffer_size - 1] = '\0';
        return ESP_OK;
    }
    
    // Try WiFi interface
    netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (netif && esp_netif_get_ip_info(netif, &ip_info) == ESP_OK) {
        snprintf(current_device_ip, sizeof(current_device_ip), IPSTR, IP2STR(&ip_info.ip));
        strncpy(ip_buffer, current_device_ip, buffer_size - 1);
        ip_buffer[buffer_size - 1] = '\0';
        return ESP_OK;
    }
    
    return ESP_FAIL;
}

void device_comm_set_data_callback(device_comm_data_received_callback_t callback) {
    data_callback = callback;
}

void device_comm_set_discovery_callback(device_comm_peer_discovered_callback_t callback) {
    discovery_callback = callback;
}

int device_comm_get_peer_records(device_access_record_t* records, int max_records) {
    int count = (peer_record_count < max_records) ? peer_record_count : max_records;
    for (int i = 0; i < count; i++) {
        records[i] = peer_records[i];
    }
    return count;
}

esp_err_t device_comm_send_command_to_peer(uint8_t peer_device_id, const char* command) {
    if (!module_active) {
        return ESP_FAIL;
    }
    
    // Find peer device
    for (int i = 0; i < peer_count; i++) {
        if (discovered_peers[i].device_id == peer_device_id && discovered_peers[i].is_active) {
            // Send command via MQTT if available
            if (mqtt_is_connected() || mqtt_is_connected_ethernet()) {
                mqtt_send_command(peer_device_id, command, NULL, false);
                ESP_LOGI(TAG, "📤 Command sent to device %d via MQTT: %s", peer_device_id, command);
                return ESP_OK;
            }
            
            // Fallback to direct TCP connection
            int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            if (sock >= 0) {
                struct sockaddr_in dest_addr;
                dest_addr.sin_addr.s_addr = inet_addr(discovered_peers[i].ip_address);
                dest_addr.sin_family = AF_INET;
                dest_addr.sin_port = htons(ACCESS_CONTROL_PORT);

                if (connect(sock, (struct sockaddr *)&dest_addr, sizeof(dest_addr)) == 0) {
                    char command_msg[128];
                    snprintf(command_msg, sizeof(command_msg), "CMD:%s", command);
                    
                    if (send(sock, command_msg, strlen(command_msg), 0) > 0) {
                        ESP_LOGI(TAG, "📤 Command sent to device %d: %s", peer_device_id, command);
                        close(sock);
                        return ESP_OK;
                    }
                }
                close(sock);
            }
            
            ESP_LOGW(TAG, "❌ Failed to send command to device %d", peer_device_id);
            return ESP_FAIL;
        }
    }
    
    ESP_LOGW(TAG, "❌ Device %d not found or not active", peer_device_id);
    return ESP_FAIL;
}

esp_err_t device_comm_unlock_remote_door(uint8_t peer_device_id, uint8_t door_number, uint8_t duration_seconds) {
    char command[64];
    snprintf(command, sizeof(command), "UNLOCK_DOOR:%d:%d", door_number, duration_seconds);
    
    ESP_LOGI(TAG, "🔓 Sending unlock command to device %d: Door %d for %d seconds", 
             peer_device_id, door_number, duration_seconds);
    
    return device_comm_send_command_to_peer(peer_device_id, command);
}

bool device_comm_is_active(void) {
    return module_active;
}