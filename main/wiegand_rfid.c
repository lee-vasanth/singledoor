#include "wiegand_rfid.h"
#include "gui.h"
#include "finger.h"
#include "device_protocol.h"
static const char *TAG = "WIEGAND_RFID";

// Wiegand data variables
volatile uint32_t wiegand_data = 0;
volatile uint8_t wiegand_bit_count = 0;
volatile uint32_t last_bit_time = 0;
volatile bool manual_switch_pressed = false;
volatile uint32_t last_switch_time = 0;

// ISR for D0 (Data 0 - represents bit 0)
static void IRAM_ATTR wiegand_d0_isr(void* arg) {
    wiegand_data <<= 1;  // Shift left and add 0
    wiegand_bit_count++;
    last_bit_time = xTaskGetTickCountFromISR();
}

// ISR for D1 (Data 1 - represents bit 1)
static void IRAM_ATTR wiegand_d1_isr(void* arg) {
    wiegand_data = (wiegand_data << 1) | 1;  // Shift left and add 1
    wiegand_bit_count++;
    last_bit_time = xTaskGetTickCountFromISR();
}

#include "nvs_flash.h"
#include "nvs.h"

uint32_t g_relay_active_time_ms = 5000; // 5 seconds default

void load_relay_active_time(void) {
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open("access_config", NVS_READONLY, &my_handle);
    if (err == ESP_OK) {
        uint32_t active_time = 5000;
        if (nvs_get_u32(my_handle, "door_delay_ms", &active_time) == ESP_OK) {
            g_relay_active_time_ms = active_time;
            ESP_LOGI(TAG, "Loaded relay active time from NVS: %d ms", (int)g_relay_active_time_ms);
        }
        nvs_close(my_handle);
    }
}

void save_relay_active_time(uint32_t ms) {
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open("access_config", NVS_READWRITE, &my_handle);
    if (err == ESP_OK) {
        nvs_set_u32(my_handle, "door_delay_ms", ms);
        nvs_commit(my_handle);
        nvs_close(my_handle);
        g_relay_active_time_ms = ms;
        ESP_LOGI(TAG, "Saved relay active time to NVS: %d ms", (int)ms);
    }
}

void relay_init(void) {
    load_relay_active_time();
    gpio_config_t relay_config = {
        .pin_bit_mask = (1ULL << RELAY_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&relay_config);
    gpio_set_level(RELAY_PIN, 0);  // Start with relay OFF
    ESP_LOGI(TAG, "Relay initialized on GPIO %d", RELAY_PIN);
}

// Add this function after relay_init()
void activate_relay(void) {
    ESP_LOGI(TAG, "🔓 RELAY ACTIVATED - Door unlocked");
    gpio_set_level(RELAY_PIN, 1);  // Turn relay ON
    
    // Auto-close after configured delay
    vTaskDelay(pdMS_TO_TICKS(g_relay_active_time_ms));
    
    gpio_set_level(RELAY_PIN, 0);  // Turn relay OFF
    ESP_LOGI(TAG, " RELAY DEACTIVATED - Door locked");
}
static void IRAM_ATTR manual_switch_isr(void* arg) {
    uint32_t current_time = xTaskGetTickCountFromISR();
    
    // Simple debounce check
    if ((current_time - last_switch_time) > pdMS_TO_TICKS(DEBOUNCE_DELAY_MS)) {
        manual_switch_pressed = true;
        last_switch_time = current_time;
    }
}

void manual_switch_init(void) {
    // Configure manual switch pin
    gpio_config_t switch_config = {
        .pin_bit_mask = (1ULL << MANUAL_SWITCH_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,  // Enable internal pullup
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE  // Trigger on button press (falling edge)
    };
    gpio_config(&switch_config);
    
    // Add ISR handler for manual switch
    gpio_isr_handler_add(MANUAL_SWITCH_PIN, manual_switch_isr, NULL);
    
    ESP_LOGI(TAG, "Manual relay switch initialized on GPIO %d", MANUAL_SWITCH_PIN);
}
// Initialize Wiegand GPIO and interrupts
void wiegand_init(void) {
    ESP_LOGI(TAG, "Initializing Wiegand RFID reader");
    
    // Configure D0 pin
    gpio_config_t d0_config = {
        .pin_bit_mask = (1ULL << WIEGAND_D0_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE  // Falling edge
    };
    gpio_config(&d0_config);
    
    // Configure D1 pin
    gpio_config_t d1_config = {
        .pin_bit_mask = (1ULL << WIEGAND_D1_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE  // Falling edge
    };
    gpio_config(&d1_config);
    
    // Install GPIO ISR service
    gpio_install_isr_service(0);
    
    // Add ISR handlers
    gpio_isr_handler_add(WIEGAND_D0_PIN, wiegand_d0_isr, NULL);
    gpio_isr_handler_add(WIEGAND_D1_PIN, wiegand_d1_isr, NULL);
      relay_init();
       manual_switch_init();  
    ESP_LOGI(TAG, "Wiegand RFID reader initialized on pins D0=%d, D1=%d", WIEGAND_D0_PIN, WIEGAND_D1_PIN);
}

// Check if RFID card number exists in user database
bool check_rfid_authorization(uint32_t card_number) {
    char card_str[16];
    snprintf(card_str, sizeof(card_str), "%u", card_number);
    
    ESP_LOGI(TAG, "Checking authorization for RFID: %s", card_str);
    
    // Search through all users for matching RFID
    for (uint32_t i = 0; i < user_count; i++) {
        if (strlen(users[i].rfid) > 0 && strcmp(users[i].rfid, card_str) == 0) {
            ESP_LOGI(TAG, "RFID authorized for user: %s", users[i].name);
            return true;
        }
    }
    
    ESP_LOGW(TAG, "RFID not authorized: %s", card_str);
    return false;
}

// Find user by RFID card number
user_data_t* find_user_by_rfid(uint32_t card_number) {
    char card_str[16];
    snprintf(card_str, sizeof(card_str), "%u", card_number);
    
    for (uint32_t i = 0; i < user_count; i++) {
        ESP_LOGI(TAG, "Checking DB user index %d: ID='%s', Name='%s', RFID='%s' (Comparing with scanned: '%s')", 
                 (int)i, users[i].user_id, users[i].name, users[i].rfid, card_str);
        if (strlen(users[i].rfid) > 0 && strcmp(users[i].rfid, card_str) == 0) {
            return &users[i];
        }
    }
    return NULL;
}

extern bool rfid_scan_in_progress;
extern void complete_rfid_registration(uint32_t card_number);

void wiegand_task(void *pvParameters) {
    ESP_LOGI(TAG, "Wiegand RFID task started - Tap your card or press switch");
    
    uint32_t last_check_time = 0;
    
    while (1) {
        uint32_t current_time = xTaskGetTickCount();
        
        // Manual switch only works for EXIT mode (not entry)
        if (manual_switch_pressed) {
            manual_switch_pressed = false;
            
            uint8_t exit_mode = get_exit_mode();
            if (exit_mode == 2) {  // Manual key mode for exit
                ESP_LOGI(TAG, "🔘 MANUAL EXIT - Opening relay");
                activate_relay();
            } else {
                ESP_LOGI(TAG, "Manual switch ignored - not in manual exit mode");
            }
        }
        
        // RFID card processing
        if (wiegand_bit_count > 0 && 
            (current_time - last_bit_time) > pdMS_TO_TICKS(WIEGAND_TIMEOUT_MS)) {
            
            if (wiegand_bit_count >= WIEGAND_MIN_BITS && wiegand_bit_count <= WIEGAND_MAX_BITS) {
                
                uint32_t card_number;
                if (wiegand_bit_count == 26) {
                    card_number = (wiegand_data >> 1) & 0xFFFFFF;
                } else {
                    card_number = wiegand_data;
                }
                
                ESP_LOGI(TAG, "RFID Card: %u", (unsigned int)card_number);
                
                if (rfid_scan_in_progress) {
                    complete_rfid_registration(card_number);
                } else {
                    // Check if RFID is enabled for entry or exit
                    uint8_t entry_mode = get_entry_mode();
                    uint8_t exit_mode = get_exit_mode();
                    
                    if (g_device_disabled) {
                        ESP_LOGW(TAG, "Access Denied - Device is disabled");
                        lv_async_call(show_unauthorized_callback, NULL);
                        char card_str[32];
                        snprintf(card_str, sizeof(card_str), "%u", (unsigned int)card_number);
                        device_protocol_publish_event_access("-1", CRED_TYPE_CARD, card_str, 0, "01");
                    } else if (entry_mode == 1 || exit_mode == 0) {  // RFID enabled for entry or exit
                        user_data_t* authorized_user = find_user_by_rfid(card_number);
                        if (authorized_user != NULL) {
                            ESP_LOGI(TAG, " RFID Access GRANTED for: %s", authorized_user->name);
                           
                            // show_authorized_popup(authorized_user);
                                lv_async_call(show_authorized_callback, authorized_user);
                            
                            // Publish access event (1 = granted)
                            char card_str[32];
                            snprintf(card_str, sizeof(card_str), "%u", (unsigned int)card_number);
                            device_protocol_publish_event_access(authorized_user->user_id, CRED_TYPE_CARD, card_str, 1, "01");

                            activate_relay();
                        } else {
                            ESP_LOGW(TAG, "RFID Access DENIED");
                            lv_async_call(show_unauthorized_callback, NULL); 

                            // Publish access event (0 = denied)
                            char card_str[32];
                            snprintf(card_str, sizeof(card_str), "%u", (unsigned int)card_number);
                            device_protocol_publish_event_access("-1", CRED_TYPE_CARD, card_str, 0, "01");
                        }
                    } else {
                        ESP_LOGI(TAG, "RFID card ignored - not enabled in current mode");
                    }
                }
            }
            
            wiegand_data = 0;
            wiegand_bit_count = 0;
        }
        
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
// Initialize and start Wiegand RFID system
void start_wiegand_rfid_system(void) {
    // Initialize Wiegand hardware
    wiegand_init();
    
    // Create Wiegand task
    xTaskCreate(wiegand_task,"wiegand_task",4096,NULL,configMAX_PRIORITIES - 3, NULL);
    
    ESP_LOGI(TAG, "Wiegand RFID system started successfully");
}
