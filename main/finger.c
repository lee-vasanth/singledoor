#include "finger.h"
#include "gui.h"
#include "log.h"
#include "peripheral.h"
#include "wiegand_rfid.h"
#include "device_protocol.h"
/* ESP32 UART with Fingerprint Sensor Integration 
 * Correctly handles hex format responses
 */
  // From finger.c
 typedef struct {
    char name[32];
    char time[20];
    char type[16];  // "AUTH" or "UNAUTH"
} simple_log_t;


simple_log_t access_logs[100];  // Simple array for 100 logs
int log_count = 0;
const uint8_t cmd_finger_found[] = {
    0xEF, 0x01,             // Header (Fixed)
    0x00, 0x00, 0x00, 0x00, // Address (Fixed)
    0x01, 0x00,             // Package ID and Type
    0x03, 0x01              // Length and Command (0x01 = GetImage)
};

  const uint8_t cmd_capture_finger[] = {
    0xEF, 0x01,             // Header
    0x00, 0x00, 0x00, 0x00, // Address
    0x01, 0x00,             // Package ID and Type
    0x03, 0x29              // Length and Command (0x29 = CaptureFinger)
};

  const uint8_t cmd_capture_template[] = {
    0xEF, 0x01,             // Header
    0x00, 0x00, 0x00, 0x00, // Address
    0x01, 0x00,             // Package ID and Type
    0x04, 0x02, 0x01        // Length, Command (0x02 = GenerateTemplate), and Buffer ID (0x01)
};

  const uint8_t cmd_duplicate_check[] = {
    0xEF, 0x01,             // Header
    0x00, 0x00, 0x00, 0x00, // Address
    0x01, 0x00,             // Package ID and Type
    0x08, 0x04, 0x01, 0x00, // Length, Command (0x04 = Search), Buffer ID (0x01)
    0x00, 0x0B, 0xB8        // Start Page, Page Number (3000 pages)
};
 
      const uint8_t cmd_capture_template2[] = {
        0xEF, 0x01,             // Header
        0x00, 0x00, 0x00, 0x00, // Address
        0x01, 0x00,             // Package ID and Type
        0x04, 0x02, 0x03        // Length, Command (0x02 = GenerateTemplate), Buffer ID (0x03)
    };
    
      const uint8_t cmd_duplicate_check2[] = {
        0xEF, 0x01,             // Header
        0x00, 0x00, 0x00, 0x00, // Address
        0x01, 0x00,             // Package ID and Type
        0x08, 0x04, 0x03, 0x00, // Length, Command (0x04 = Search), Buffer ID (0x03)
        0x00, 0x0B, 0xB8        // Start Page, Page Number (3000 pages)
    };
    
    // Define vendor check command
      const uint8_t checkDuplicateCmd1[] = {
        0xEF, 0x01,             // Header
        0x00, 0x00, 0x00, 0x00, // Address
        0x01, 0x00,             // Package ID and Type
        0x03, 0x05              // Length and Command (0x05 = VendorCheck)
    };

    
      const uint8_t cmd_capture_template1[] = {
        0xEF, 0x01,             // Header
        0x00, 0x00, 0x00, 0x00, // Address
        0x01, 0x00,             // Package ID and Type
        0x04, 0x02, 0x02        // Length, Command (0x02 = GenerateTemplate), Buffer ID (0x02)
    };
    
      const uint8_t cmd_duplicate_check1[] = {
        0xEF, 0x01,             // Header
        0x00, 0x00, 0x00, 0x00, // Address
        0x01, 0x00,             // Package ID and Type
        0x08, 0x04, 0x02, 0x00, // Length, Command (0x04 = Search), Buffer ID (0x02)
        0x00, 0x0B, 0xB8        // Start Page, Page Number (3000 pages)
    };
 uint32_t user_count = 0;  // Definition with initialization
// lv_obj_t* current_popup ;  
// gui.c
lv_obj_t *current_popup = NULL;

//  bool fingerprint_interrupt_triggered = false;
//  volatile bool fingerprint_interrupt_triggered = false; 

// static uint32_t last_interrupt_time = 0;
// #define DEBOUNCE_TIME_MS 1000  // 50ms debounce time

// Modified ISR handler with debouncing
// #define DEBOUNCE_TIME_MS 30  // Customize this
// Add these declarations to your gui.h file:
// void show_fingerprint_saved_popup(void* data);
// void show_duplicate_found_popup(void* data);
// void close_popup_timer_cb(lv_timer_t *timer);
// void close_popup_and_exit_timer_cb(lv_timer_t *timer);
#define DEBOUNCE_TIME_MS 30

static volatile uint32_t last_interrupt_time = 0;
volatile bool fingerprint_interrupt_triggered = false;

void IRAM_ATTR fingerprint_isr_handler(void* arg) {
    uint32_t current_time = xTaskGetTickCountFromISR() * portTICK_PERIOD_MS;

    if (current_time - last_interrupt_time < DEBOUNCE_TIME_MS) {
        return;
    }

    last_interrupt_time = current_time;
    fingerprint_interrupt_triggered = true;
}
 fsp_err_t send_uart_command(const uint8_t* command, size_t length)
{

    uint8_t* buffer = malloc(length + 2);
    if (buffer == NULL) {
        ESP_LOGE("FINGERPRINT", "Memory allocation failed");
        return ESP_FAIL;
    }
    memcpy(buffer, command, length);
    // Calculate checksum
    uint16_t checksum = 0;
    for (int i = 6; i < length; i++) {
        checksum += command[i];
    }
    // Add checksum bytes to the buffer
    buffer[length] = (checksum >> 8) & 0xFF;     // High byte
    buffer[length + 1] = checksum & 0xFF;        // Low byte
    // Send the command with checksum
    int txBytes = uart_write_bytes(UART_NUM_1, buffer, length + 2);
    // Free the buffer
    free(buffer);
    if (txBytes != length + 2) {
        return ESP_FAIL;
    }
    return ESP_OK;
}
// Receive response from fingerprint sensor
   fsp_err_t receive_uart_response(uint8_t* buffer, size_t length)
{
    int rxBytes = uart_read_bytes(UART_NUM_1, buffer, length, 1000 / portTICK_PERIOD_MS);
    if (rxBytes <= 0) {
        return ESP_FAIL;
    }
    return ESP_OK;
}
void add_simple_log(const char* name, const char* type) ;
void add_simple_log(const char* name, const char* type) {
    if (log_count >= 100) log_count = 0;  // Wrap around
    
    strncpy(access_logs[log_count].name, name, 31);
    strncpy(access_logs[log_count].type, type, 15);
    
    time_t now; time(&now);
    struct tm *tm = localtime(&now);
    sprintf(access_logs[log_count].time, "%02d:%02d:%02d", tm->tm_hour, tm->tm_min, tm->tm_sec);
    
    log_count++;
}
void show_authorized_callback(void* data)
{
    user_data_t* user = (user_data_t*)data;
    
    // Add SPIFFS log instead of simple array log
    add_access_log(user->name, user->rfid, user->user_id, "authorized");
    show_authorized_popup(user);
    // Play audio notification for authorized access
//    play_audio_once();
   


}

// Replace your existing show_unauthorized_callback function:
void show_unauthorized_callback(void* data)
{
    // Add SPIFFS log for unauthorized access
    add_access_log("Unknown", "", "UNKNOWN", "unauthorized");
    
    
    show_unauthorized_popup();
}

// 5. Optional: Add this function to print logs (for debugging):
void print_access_logs(void) {
    printf("\n=== ACCESS LOGS ===\n");
    for (int i = 0; i < log_count; i++) {
        printf("%s | %s | %s\n", access_logs[i].time, access_logs[i].type, access_logs[i].name);
    }
}
// Print data in hexadecimal format for debugging
   void print_hex(const char* label, const uint8_t* data, size_t length)
{
    printf("%s: ", label);
    for (size_t i = 0; i < length; i++) {
        printf("%02X ", data[i]);
    }
    printf("\n");
}
 void interpret_response(const uint8_t* response)
{
    // Print hex representation
    print_hex("Response", response, 12);   
    // Basic interpretation
    ESP_LOGI("FINGERPRINT", "Response confirmation code: 0x%02X", response[9]);
}
   void clear_interrupt_flag(void)
{
    fingerprint_interrupt_triggered = false;
    ESP_LOGI("FINGERPRINT", "Cleared interrupt flag");
}
// Check interrupt pin status directly from GPIO
   bool check_interrupt_status(void)
{
    // Read the current state of the INT pin
    int pin_level = gpio_get_level(INT_PIN);   
    // INT pin is active LOW, so a low level (0) indicates an active interrupt
    bool interrupt_active = (pin_level == 0);
    if (interrupt_active) {
        ESP_LOGI("FINGERPRINT", "Interrupt pin is active (LOW)");
    }
    return interrupt_active;
}
// Analyze response data and determine success
   bool analyze_response(const uint8_t* response, size_t length)
{
    // Print hex representation of the response
    print_hex("Response", response, length);   
    // Analyze response pattern
    if (length >= 12) {
        // Check header bytes
        if (response[0] == HEADER1 && response[1] == HEADER2) {
            ESP_LOGI("ANALYZE", "Proper response format with correct header");
            ESP_LOGI("ANALYZE", "Packet type: 0x%02X", response[6]);
            ESP_LOGI("ANALYZE", "Confirmation code: 0x%02X", response[9]);
            // Check for success patterns
            if (response[9] == RESP_SUCCESS) {
                ESP_LOGI("ANALYZE", "Standard success pattern detected");
                return true;
            }
            // Check for your specific success pattern
            if (response[6] == 0x07 && response[9] == 0x00) {
                ESP_LOGI("ANALYZE", "Custom success pattern detected (0x07/0x00)");
                return true;
            }
            // Log known error codes
            switch (response[9]) {
                case 0x01:
                    ESP_LOGI("ANALYZE", "Error: Command execution error");
                    break;
                case 0x02:
                    ESP_LOGI("ANALYZE", "Error: No finger detected");
                    break;
                default:
                    ESP_LOGI("ANALYZE", "Unknown response code: 0x%02X", response[9]);
                    break;
            }
        } else {
            ESP_LOGW("ANALYZE", "Unexpected response format - header mismatch");
        }
    } else {
        ESP_LOGW("ANALYZE", "Response too short (%d bytes)", length);
    }
    
    return false;
}
#include "finger.h"
#include "gui.h"
#include "log.h"

// Protocol constants based on Rs232Comm.cpp
#define CMPK_HEADER1            0xEF
#define CMPK_HEADER2            0x01
#define CMPK_KIND_CMD           0x01
#define CMPK_KIND_ANSE          0x07
#define CMPK_KIND_DATA          0x02
#define CMPK_KIND_DATA_END      0x08

#define DEVICE_ID               0x00000000  // Default device ID (4 bytes)
#define MAX_IGNORE_BYTES        100
#define HEADER_TIMEOUT_MS       3000
#define DATA_TIMEOUT_MS         100

// Enhanced send function following proper protocol structure
fsp_err_t send_uart_command_proper(uint8_t command, const uint8_t* data, uint16_t data_len)
{
    // Calculate total frame length
    uint16_t frame_length = 10 + data_len + 2;  // Header(2) + DevID(4) + Type(1) + Len(2) + Cmd(1) + Data + Checksum(2)
    uint16_t payload_length = data_len + 3;     // Command(1) + Data + Checksum(2)
    
    uint8_t* frame = malloc(frame_length);
    if (frame == NULL) {
        ESP_LOGE("FINGERPRINT", "Memory allocation failed for frame");
        return ESP_FAIL;
    }
    
    // Build frame according to proper structure
    frame[0] = CMPK_HEADER1;                    // EF
    frame[1] = CMPK_HEADER2;                    // 01
    frame[2] = (DEVICE_ID >> 24) & 0xFF;        // Device ID byte 3
    frame[3] = (DEVICE_ID >> 16) & 0xFF;        // Device ID byte 2
    frame[4] = (DEVICE_ID >> 8) & 0xFF;         // Device ID byte 1
    frame[5] = DEVICE_ID & 0xFF;                // Device ID byte 0
    frame[6] = CMPK_KIND_CMD;                   // 01 (Command packet type)
    frame[7] = (payload_length >> 8) & 0xFF;    // Length high byte
    frame[8] = payload_length & 0xFF;           // Length low byte
    frame[9] = command;                         // Command byte
    
    // Copy data payload if any
    if (data != NULL && data_len > 0) {
        memcpy(&frame[10], data, data_len);
    }
    
    // Calculate checksum (from packet type to end of data, excluding checksum itself)
    uint16_t checksum = 0;
    for (int i = 6; i < 10 + data_len; i++) {
        checksum += frame[i];
    }
    
    // Add checksum bytes
    frame[10 + data_len] = (checksum >> 8) & 0xFF;      // Checksum high byte
    frame[10 + data_len + 1] = checksum & 0xFF;         // Checksum low byte
    
    // Log the complete frame
    ESP_LOGI("FINGERPRINT", "Sending command frame:");
    print_hex("Command frame", frame, frame_length);
    
    // Flush UART before sending
    uart_flush(UART_NUM_1);
    
    // Send the complete frame
    int txBytes = uart_write_bytes(UART_NUM_1, frame, frame_length);
    uart_wait_tx_done(UART_NUM_1, 1000 / portTICK_PERIOD_MS);
    
    free(frame);
    
    if (txBytes != frame_length) {
        ESP_LOGE("FINGERPRINT", "UART send failed: sent %d, expected %d", txBytes, frame_length);
        return ESP_FAIL;
    }
    
    ESP_LOGI("FINGERPRINT", "Command sent successfully (%d bytes)", txBytes);
    return ESP_OK;
}

// Robust header synchronization (based on Rs232Comm ReceiveCommand_E)
fsp_err_t find_response_header(void)
{
    uint8_t byte;
    int ignore_count = MAX_IGNORE_BYTES;
    
    ESP_LOGI("FINGERPRINT", "Searching for response header...");
    
    while (ignore_count > 0) {
        // Read one byte with long timeout for header detection
        int bytes_read = uart_read_bytes(UART_NUM_1, &byte, 1, HEADER_TIMEOUT_MS / portTICK_PERIOD_MS);
        
        if (bytes_read != 1) {
            ESP_LOGE("FINGERPRINT", "Timeout waiting for header byte 1");
            return ESP_FAIL;
        }
        
        if (byte != CMPK_HEADER1) {
            ESP_LOGW("FINGERPRINT", "Ignoring garbage byte: 0x%02X", byte);
            ignore_count--;
            continue;
        }
        
        // Found first header byte, now look for second
        bytes_read = uart_read_bytes(UART_NUM_1, &byte, 1, DATA_TIMEOUT_MS / portTICK_PERIOD_MS);
        
        if (bytes_read != 1) {
            ESP_LOGE("FINGERPRINT", "Timeout waiting for header byte 2");
            return ESP_FAIL;
        }
        
        if (byte != CMPK_HEADER2) {
            ESP_LOGW("FINGERPRINT", "Invalid header byte 2: 0x%02X", byte);
            ignore_count--;
            continue;
        }
        
        // Found complete header
        ESP_LOGI("FINGERPRINT", "Valid header found after %d ignored bytes", MAX_IGNORE_BYTES - ignore_count);
        return ESP_OK;
    }
    
    ESP_LOGE("FINGERPRINT", "Header not found after ignoring %d bytes", MAX_IGNORE_BYTES);
    return ESP_FAIL;
}

// Enhanced receive function following proper protocol structure
fsp_err_t receive_uart_response_proper(uint8_t* response_data, uint16_t* response_length, uint16_t max_length)
{
    if (response_data == NULL || response_length == NULL) {
        ESP_LOGE("FINGERPRINT", "Invalid parameters");
        return ESP_FAIL;
    }
    
    *response_length = 0;
    
    // Step 1: Find valid header (EF 01)
    if (find_response_header() != ESP_OK) {
        return ESP_FAIL;
    }
    
    // Step 2: Read frame structure (DeviceID + Type + Length = 7 bytes)
    uint8_t frame_header[7];
    int bytes_read = uart_read_bytes(UART_NUM_1, frame_header, 7, DATA_TIMEOUT_MS * 7 / portTICK_PERIOD_MS);
    
    if (bytes_read != 7) {
        ESP_LOGE("FINGERPRINT", "Failed to read frame header: got %d bytes", bytes_read);
        return ESP_FAIL;
    }
    
    // Extract and validate frame info
    uint32_t device_id = (frame_header[0] << 24) | (frame_header[1] << 16) | 
                        (frame_header[2] << 8) | frame_header[3];
    uint8_t packet_type = frame_header[4];
    uint16_t payload_length = (frame_header[5] << 8) | frame_header[6];
    
    ESP_LOGI("FINGERPRINT", "Frame info - DevID: 0x%08X, Type: 0x%02X, PayloadLen: %d", 
             device_id, packet_type, payload_length);
    
    // Validate packet type
    if (packet_type != CMPK_KIND_ANSE) {
        ESP_LOGE("FINGERPRINT", "Invalid packet type: 0x%02X, expected 0x%02X", packet_type, CMPK_KIND_ANSE);
        return ESP_FAIL;
    }
    
    // Validate payload length
    if (payload_length < 2 || payload_length > max_length + 2) {  // +2 for checksum
        ESP_LOGE("FINGERPRINT", "Invalid payload length: %d", payload_length);
        return ESP_FAIL;
    }
    
    // Step 3: Read payload + checksum
    uint8_t* payload_buffer = malloc(payload_length);
    if (payload_buffer == NULL) {
        ESP_LOGE("FINGERPRINT", "Memory allocation failed for payload");
        return ESP_FAIL;
    }
    
    bytes_read = uart_read_bytes(UART_NUM_1, payload_buffer, payload_length, 
                                DATA_TIMEOUT_MS * payload_length / portTICK_PERIOD_MS);
    
    if (bytes_read != payload_length) {
        ESP_LOGE("FINGERPRINT", "Failed to read payload: got %d, expected %d", bytes_read, payload_length);
        free(payload_buffer);
        return ESP_FAIL;
    }
    
    // Step 4: Validate checksum
    uint16_t calculated_checksum = 0;
    
    // Include frame header in checksum calculation (from packet type)
    calculated_checksum += packet_type;
    calculated_checksum += frame_header[5];  // Length high byte
    calculated_checksum += frame_header[6];  // Length low byte
    
    // Include payload data (excluding checksum bytes)
    for (int i = 0; i < payload_length - 2; i++) {
        calculated_checksum += payload_buffer[i];
    }
    
    uint16_t received_checksum = (payload_buffer[payload_length - 2] << 8) | 
                                payload_buffer[payload_length - 1];
    
    if (calculated_checksum != received_checksum) {
        ESP_LOGE("FINGERPRINT", "Checksum mismatch: calc=0x%04X, recv=0x%04X", 
                calculated_checksum, received_checksum);
        free(payload_buffer);
        return ESP_FAIL;
    }
    
    // Step 5: Extract response data (excluding checksum)
    uint16_t data_length = payload_length - 2;
    memcpy(response_data, payload_buffer, data_length);
    *response_length = data_length;
    
    ESP_LOGI("FINGERPRINT", "Response received successfully - %d data bytes", data_length);
    print_hex("Response data", response_data, data_length);
    
    free(payload_buffer);
    return ESP_OK;
}

// Helper function for simple commands (no additional data)
fsp_err_t send_simple_command(uint8_t command, uint8_t* response, uint16_t* response_len, uint16_t max_response_len)
{
    // Send command with no additional data
    fsp_err_t result = send_uart_command_proper(command, NULL, 0);
    if (result != ESP_OK) {
        ESP_LOGE("FINGERPRINT", "Failed to send command 0x%02X", command);
        return result;
    }
    
    // Wait a bit for sensor to process
    vTaskDelay(pdMS_TO_TICKS(50));
    
    // Receive response
    result = receive_uart_response_proper(response, response_len, max_response_len);
    if (result != ESP_OK) {
        ESP_LOGE("FINGERPRINT", "Failed to receive response for command 0x%02X", command);
        return result;
    }
    
    return ESP_OK;
}
void capture_and_identify_finger(void)
{
    if (g_device_disabled) {
        ESP_LOGW("FINGERPRINT", "Access Denied - Device is disabled");
        lv_async_call(show_unauthorized_callback, NULL);
        play_audio_once2();
        device_protocol_publish_event_access("-1", CRED_TYPE_FINGERPRINT, "0", 0, "01");
        return;
    }
    uint8_t response[32];
    uint16_t response_len;
    fsp_err_t err;
    int attempt = 0;
    const int max_attempts = 6; // Only 3 attempts for ultra-fast mode

    ESP_LOGI("FINGERPRINT", "Starting ultra-fast fingerprint identification...");

    while (attempt < max_attempts) {
        // Step 1: Capture finger image
        err = send_simple_command(0x01, response, &response_len, sizeof(response));
        if (err == ESP_OK && response_len >= 1 && response[0] == 0x00) {
            
            // Step 2: Generate template - inline without extra checks
            uint8_t template_data[] = {0x01};
            if (send_uart_command_proper(0x02, template_data, sizeof(template_data)) == ESP_OK &&
                receive_uart_response_proper(response, &response_len, sizeof(response)) == ESP_OK &&
                response_len >= 1 && response[0] == 0x00) {
                
                // Step 3: Fast search with minimal range
                uint8_t search_data[] = {0x01, 0x00, 0x00, 0x00, 0x64}; // Very small search range
                if (send_uart_command_proper(0x04, search_data, sizeof(search_data)) == ESP_OK &&
                    receive_uart_response_proper(response, &response_len, sizeof(response)) == ESP_OK &&
                    response_len >= 3) {
                    
                    uint8_t search_result = response[0];
                    uint16_t finger_id = (response[1] << 8) | response[2];
                    
                    if (search_result == 0x00 && finger_id > 0) {
                        user_data_t matched_user;
                        if (find_user_by_finger_id(finger_id, &matched_user)) {
                            lv_async_call(show_authorized_callback, &matched_user);
                            play_audio_once1();
                            
                            // Publish access event (1 = granted)
                            char finger_str[32];
                            snprintf(finger_str, sizeof(finger_str), "%d", finger_id);
                            device_protocol_publish_event_access(matched_user.user_id, CRED_TYPE_FINGERPRINT, finger_str, 1, "01");

                            activate_relay();
                        } else {
                            lv_async_call(show_unauthorized_callback, NULL);
                            play_audio_once2();

                            // Publish access event (0 = denied)
                            char finger_str[32];
                            snprintf(finger_str, sizeof(finger_str), "%d", finger_id);
                            device_protocol_publish_event_access("-1", CRED_TYPE_FINGERPRINT, finger_str, 0, "01");
                        }
                    } else {
                        lv_async_call(show_unauthorized_callback, NULL);
                        play_audio_once2();

                        // Publish access event (0 = denied)
                        char finger_str[32];
                        snprintf(finger_str, sizeof(finger_str), "%d", finger_id);
                        device_protocol_publish_event_access("-1", CRED_TYPE_FINGERPRINT, finger_str, 0, "01");
                    }
                    return;
                }
            }
        }
        
        attempt++;
        if (attempt < max_attempts) {
            vTaskDelay(pdMS_TO_TICKS(50)); // Minimal retry delay
        }
    }
    
    ESP_LOGE("FINGERPRINT", "Ultra-fast identification failed after %d attempts", max_attempts);
    // lv_async_call(show_unauthorized_callback, NULL);
}



esp_err_t store_and_upload_template(uint16_t finger_id){
    uint8_t responseBuffer[16] = {0};

    ESP_LOGI("TEMPLATE", "Creating and uploading template for finger ID %d", finger_id);

    // STEP 1: Create Template at ID (StoreChar command - this was missing!)
    uint8_t store_char_cmd[] = {
        0xEF, 0x01, 0x00, 0x00, 0x00, 0x00,     // Header + Address
        0x01, 0x00, 0x06,                       // Packet ID + Length
        0x07,                                   // Command: StoreChar
        0x02,                                   // Buffer ID (CharBuffer2)
        (finger_id >> 8) & 0xFF,               // Target ID high byte
        finger_id & 0xFF                       // Target ID low byte
    };

    // Send StoreChar command
    send_uart_command(store_char_cmd, sizeof(store_char_cmd));

    // Receive StoreChar response
    receive_uart_response(responseBuffer, 12);

    if (responseBuffer[9] != 0x00) {
        ESP_LOGE("TEMPLATE", "StoreChar failed with code: 0x%02X", responseBuffer[9]);
        return ESP_FAIL;
    }

    ESP_LOGI("TEMPLATE", "Template stored successfully at ID %d", finger_id);

    // STEP 2: Upload Template Data (UpChar command)
    uint8_t upload_cmd[] = {
        0xEF, 0x01, 0x00, 0x00, 0x00, 0x00,     // Header + Address
        0x01, 0x00, 0x04,                       // Packet ID + Length
        0x08,                                   // Command: UpChar
        0x02                                    // CharBuffer2
    };

    // Send UpChar command
    send_uart_command(upload_cmd, sizeof(upload_cmd));

    // Receive UpChar response
    receive_uart_response(responseBuffer, 12);

    if (responseBuffer[9] != 0x00) {
        ESP_LOGE("TEMPLATE", "UpChar failed with code: 0x%02X", responseBuffer[9]);
        return ESP_FAIL;
    }

    // Read template data (the long packet)
    template_size = uart_read_bytes(UART_NUM_1, template_data, 650, 2000 / portTICK_PERIOD_MS);
    if (template_size > 12) {
    memmove(template_data, template_data + 12, template_size - 12);
    template_size -= 12;
    ESP_LOGI("TEMPLATE", "Removed 11-byte header, new template size: %d bytes", template_size);
} else {
    ESP_LOGW("TEMPLATE", "Template size too small to remove 11-byte header");
    return ESP_FAIL;
}

    ESP_LOGI("TEMPLATE", "Uploaded %d bytes template data for finger ID %d", template_size, finger_id);

    return ESP_OK;
}

// Capture fingerprint image
// Capture fingerprint image
// Optimized fingerprint capture with reduced attempts and faster timing
void capture_finger_image(void)
{
    fsp_err_t err;
    int attempt = 0;
    const int max_attempts = 15; // Reduced from 55 to 15
    uint8_t responseBuffer[32];
    
    ESP_LOGI("FINGERPRINT", "Starting Fast Finger Capture...");

    uint8_t captureImageCommand[] = {
        HEADER1, HEADER2, 0x00, 0x00, 0x00, 0x00, CMD_PACKET, 0x00, 0x03, CMD_CAPTURE_IMAGE
    };

    while (attempt < max_attempts)
    {
        ESP_LOGI("FINGERPRINT", "Attempt %d of %d", attempt + 1, max_attempts);

        print_hex("Sending Capture Image Command", captureImageCommand, sizeof(captureImageCommand));
        err = send_uart_command(captureImageCommand, sizeof(captureImageCommand));
        if (err != ESP_OK)
        {
            ESP_LOGE("FINGERPRINT", "Error: UART Send Failed");
            break;
        }

        memset(responseBuffer, 0, sizeof(responseBuffer));
        err = receive_uart_response(responseBuffer, 12);
        if (err != ESP_OK)
        {
            ESP_LOGE("FINGERPRINT", "Error: UART Receive Failed");
            break;
        }

        bool success = analyze_response(responseBuffer, 12);
        
        if (success) {
            ESP_LOGI("FINGERPRINT", "Finger Capture Successful on attempt %d", attempt + 1);
            break;
        }

        attempt++;
        vTaskDelay(pdMS_TO_TICKS(50)); // Reduced from 100ms to 50ms
    }

    if (attempt == max_attempts)
    {
        ESP_LOGE("FINGERPRINT", "Finger Capture Failed after %d attempts", max_attempts);
    }
}

// Optimized finger detection with faster polling and early success detection
static esp_err_t detect_finger(const char* stage_name) {
    uint8_t response[16];
    int attempt = 0;
    const int max_fast_attempts = 50; // Reduced attempts for faster detection
    
    ESP_LOGI("FINGERPRINT", "Fast finger detection for %s", stage_name);
    
    while (attempt < max_fast_attempts) {
        esp_err_t err = send_uart_command(cmd_finger_found, sizeof(cmd_finger_found));
        if (err != ESP_OK) {
            ESP_LOGE("FINGERPRINT", "Failed to send finger detection command");
            return err;
        }
        
        err = receive_uart_response(response, 12);
        if (err != ESP_OK) {
            ESP_LOGE("FINGERPRINT", "Failed to receive response");
            return err;
        }
        
        if (response[0] == 0xEF && response[1] == 0x01 && response[9] == 0x00) {
            ESP_LOGI("FINGERPRINT", "Finger detected for %s!", stage_name);
            return ESP_OK;
        }
        
        attempt++;
        vTaskDelay(pdMS_TO_TICKS(200)); // Reduced from 1000ms to 200ms
    }
    
    ESP_LOGE("FINGERPRINT", "Fast finger detection timeout for %s", stage_name);
    return ESP_FAIL;
}

// Optimized capture and template with reduced error checking overhead
static esp_err_t capture_and_template(const uint8_t* template_cmd, size_t template_cmd_size, const char* stage_name)
{
    uint8_t response[16];
    esp_err_t err;
    
    // Fast capture finger image
    err = send_uart_command(cmd_capture_finger, sizeof(cmd_capture_finger));
    if (err != ESP_OK) {
        ESP_LOGE("FINGERPRINT", "Failed to send capture finger command");
        return err;
    }
    
    err = receive_uart_response(response, 12);
    if (err != ESP_OK || response[9] != 0x00) {
        ESP_LOGE("FINGERPRINT", "Failed to capture %s image, error: %02X", stage_name, response[9]);
        return ESP_FAIL;
    }
    
    // Immediate template generation without extra delay
    err = send_uart_command(template_cmd, template_cmd_size);
    if (err != ESP_OK) {
        ESP_LOGE("FINGERPRINT", "Failed to send %s template command", stage_name);
        return err;
    }
    
    err = receive_uart_response(response, 12);
    if (err != ESP_OK || response[9] != 0x00) {
        ESP_LOGE("FINGERPRINT", "Failed to generate %s template, error: %02X", stage_name, response[9]);
        return ESP_FAIL;
    }
    
    ESP_LOGI("FINGERPRINT", "%s template generated", stage_name);
    return ESP_OK;
}

// Streamlined duplicate check with fewer retry attempts
static esp_err_t check_duplicates(const uint8_t* duplicate_cmd, size_t duplicate_cmd_size, const char* stage_name) {
    uint8_t response[16];
    esp_err_t err;
    
    // Single attempt for duplicate check to speed up process
    err = send_uart_command(duplicate_cmd, duplicate_cmd_size);
    if (err != ESP_OK) {
        ESP_LOGE("FINGERPRINT", "Failed to send duplicate check command");
        return err;
    }
    
    err = receive_uart_response(response, 16);
    if (err != ESP_OK) {
        ESP_LOGE("FINGERPRINT", "Failed to receive duplicate check response");
        return err;
    }
    
    if (response[9] == 0x09) {
        ESP_LOGI("FINGERPRINT", "No duplicate found for %s", stage_name);
        return ESP_OK;
    } else {
        ESP_LOGI("FINGERPRINT", "Duplicate found for %s", stage_name);
         lv_async_call(show_duplicate_found_popup, NULL);
        return ESP_FAIL;
    }
}

// Modified duplicate check function to show popup and exit
static esp_err_t check_duplicates_with_popup(const uint8_t* duplicate_cmd, size_t duplicate_cmd_size, const char* stage_name) 
{
    uint8_t response[16];
    esp_err_t err;
    
    err = send_uart_command(duplicate_cmd, duplicate_cmd_size);
    if (err != ESP_OK) {
        ESP_LOGE("FINGERPRINT", "Failed to send duplicate check command");
        return err;
    }
    
    err = receive_uart_response(response, 16);
    if (err != ESP_OK) {
        ESP_LOGE("FINGERPRINT", "Failed to receive duplicate check response");
        return err;
    }
    
    if (response[9] == 0x09) {
        ESP_LOGI("FINGERPRINT", "No duplicate found for %s", stage_name);
        return ESP_OK;
    } else {
        ESP_LOGI("FINGERPRINT", "Duplicate found for %s", stage_name);
        // Show duplicate popup and exit
        lv_async_call(show_duplicate_found_popup, NULL);
        return ESP_FAIL;
    }
}
// Fast fingerprint identification function (single sample)
esp_err_t fast_fingerprint_identify(void) {
    ESP_LOGI("FINGERPRINT", "Starting fast fingerprint identification");
    
    // Single stage identification - no enrollment, just match
    if (detect_finger("identification") != ESP_OK) {
        return ESP_FAIL;
    }
    
    // Capture and immediately try to match
    uint8_t response[16];
    esp_err_t err;
    
    // Capture image
    err = send_uart_command(cmd_capture_finger, sizeof(cmd_capture_finger));
    if (err != ESP_OK) {
        ESP_LOGE("FINGERPRINT", "Failed to capture finger for identification");
        return err;
    }
    
    err = receive_uart_response(response, 12);
    if (err != ESP_OK || response[9] != 0x00) {
        ESP_LOGE("FINGERPRINT", "Failed to capture identification image");
        return ESP_FAIL;
    }
    
    // Generate template for matching
    err = send_uart_command(cmd_capture_template, sizeof(cmd_capture_template));
    if (err != ESP_OK) {
        ESP_LOGE("FINGERPRINT", "Failed to generate identification template");
        return err;
    }
    
    err = receive_uart_response(response, 12);
    if (err != ESP_OK || response[9] != 0x00) {
        ESP_LOGE("FINGERPRINT", "Template generation failed for identification");
        return ESP_FAIL;
    }
    
    // Search for match in database
    uint8_t search_cmd[] = {
        HEADER1, HEADER2, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x08,
        0x04, 0x01, 0x00, 0x00, 0x00, 0x64  // Search from ID 0 to 100
    };
    
    err = send_uart_command(search_cmd, sizeof(search_cmd));
    if (err != ESP_OK) {
        ESP_LOGE("FINGERPRINT", "Failed to send search command");
        return err;
    }
    
    err = receive_uart_response(response, 16);
    if (err != ESP_OK) {
        ESP_LOGE("FINGERPRINT", "Failed to receive search response");
        return err;
    }
    
    if (response[9] == 0x00) {
        uint16_t matched_id = (response[10] << 8) | response[11];
        uint16_t confidence = (response[12] << 8) | response[13];
        ESP_LOGI("FINGERPRINT", "Match found! ID: %d, Confidence: %d", matched_id, confidence);
        return ESP_OK;
    } else {
        ESP_LOGI("FINGERPRINT", "No match found");
        return ESP_FAIL;
    }
}

// Main fingerprint enrollment function
esp_err_t process_fingerprint_sequence(uint16_t finger_id) {
    ESP_LOGI("FINGERPRINT", "Starting fingerprint processing sequence");
    
    // Stage 1: First sample
    if (detect_finger("first sample") != ESP_OK) return ESP_FAIL;
    if (capture_and_template(cmd_capture_template, sizeof(cmd_capture_template), "First") != ESP_OK) return ESP_FAIL;
    if (check_duplicates(cmd_duplicate_check, sizeof(cmd_duplicate_check), "first") != ESP_OK) return ESP_FAIL;
    
    vTaskDelay(pdMS_TO_TICKS(300)); // Reduced delay
    
    // Stage 2: Second sample
    ESP_LOGI("FINGERPRINT", "Starting second stage of fingerprint enrollment");
    if (detect_finger("second sample") != ESP_OK) return ESP_FAIL;
    if (capture_and_template(cmd_capture_template1, sizeof(cmd_capture_template1), "Second") != ESP_OK) return ESP_FAIL;
    if (check_duplicates(cmd_duplicate_check1, sizeof(cmd_duplicate_check1), "second") != ESP_OK) return ESP_FAIL;
    
    lv_async_call(update_enrollment_progress, (void*)(uintptr_t)1);
    vTaskDelay(pdMS_TO_TICKS(300)); // Reduced delay
    
    // Stage 3: Third sample
    ESP_LOGI("FINGERPRINT", "Starting third and final stage of fingerprint enrollment");
    if (detect_finger("final sample") != ESP_OK) return ESP_FAIL;
    if (capture_and_template(cmd_capture_template2, sizeof(cmd_capture_template2), "Third") != ESP_OK) return ESP_FAIL;
    if (check_duplicates(cmd_duplicate_check2, sizeof(cmd_duplicate_check2), "third") != ESP_OK) return ESP_FAIL;
    
    // Vendor check
    uint8_t response[16];
    esp_err_t err = send_uart_command(checkDuplicateCmd1, sizeof(checkDuplicateCmd1));
    if (err != ESP_OK) {
        ESP_LOGE("FINGERPRINT", "Failed to send vendor check command");
        return err;
    }
    
    err = receive_uart_response(response, 12);
    if (err != ESP_OK || response[9] != 0x00) {
        ESP_LOGE("FINGERPRINT", "Vendor check failed, error code: %02X", response[9]);
        return ESP_FAIL;
    }
    
    lv_async_call(update_enrollment_progress, (void*)(uintptr_t)2);
    return save_finger(finger_id);
}

esp_err_t save_finger(uint16_t finger_id) {
    uint8_t responseBuffer[12] = {0};
    
    vTaskDelay(pdMS_TO_TICKS(200)); // Reduced delay
    
    uint8_t save_finger_id[] = {
        HEADER1, HEADER2, 0x00, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x06, 0x06, 0x01, 0x00, (uint8_t)finger_id
    };
    
    esp_err_t err = send_uart_command(save_finger_id, sizeof(save_finger_id));
    if (err != ESP_OK) {
        ESP_LOGE("FINGERPRINT", "Save command failed");
        return err;
    }
    
    err = receive_uart_response(responseBuffer, 12);
    if (err != ESP_OK) {
        ESP_LOGE("FINGERPRINT", "Save response failed");
        return err;
    }
    
    if (responseBuffer[9] != 0x00) {
        ESP_LOGE("FINGERPRINT", "Save finger failed with code: 0x%02X", responseBuffer[9]);
        return ESP_FAIL;
    }
    
    lv_async_call(update_enrollment_progress, (void*)(uintptr_t)3);
    lv_async_call(show_fingerprint_saved_popup, NULL);
    ESP_LOGI("FINGERPRINT", "Fingerprint saved successfully with ID: %d", finger_id);
    
    return ESP_OK;
}

esp_err_t delete_finger(uint16_t finger_id) {
    uint8_t responseBuffer[16] = {0};
    uint8_t high_byte = (finger_id >> 8) & 0xFF;
    uint8_t low_byte = finger_id & 0xFF;

    vTaskDelay(pdMS_TO_TICKS(1000));

    uint8_t delete_finger_cmd[] = {
        0xEF, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01,
        0x00, 0x07, 0x0C, high_byte, low_byte, 0x00, 0x01
    };

    send_uart_command(delete_finger_cmd, sizeof(delete_finger_cmd));
    receive_uart_response(responseBuffer, 12);

    ESP_LOGI("FINGERPRINT", "Delete response:");
    for (int i = 0; i < 12; i++) {
        ESP_LOGI("FINGERPRINT", "%02X ", responseBuffer[i]);
    }

    return ESP_OK;
}

esp_err_t delete_all_fingers(void) {
    uint8_t responseBuffer[16] = {0};
    vTaskDelay(pdMS_TO_TICKS(1000));  // Optional delay before sending
    
    uint8_t delete_all_cmd[] = {
        0xEF, 0x01,              // Header
        0x00, 0x00, 0x00, 0x00,  // Address
        0x01,                    // Package identifier
        0x00, 0x03,              // Package length (3 bytes)
        0x0D,                    // Instruction code (delete all)
        0x00, 0x11               // Checksum
    };
    
    send_uart_command(delete_all_cmd, sizeof(delete_all_cmd));
    receive_uart_response(responseBuffer, 12);
    
    ESP_LOGI("FINGERPRINT", "Delete all response:");
    for (int i = 0; i < 12; i++) {
        ESP_LOGI("FINGERPRINT", "%02X ", responseBuffer[i]);
    }
    
    return ESP_OK;
}

esp_err_t store_and_upload_template1(uint16_t finger_id){
    uint8_t responseBuffer[16] = {0};
    extern uint8_t template_data[650];
    extern uint16_t template_size;

    ESP_LOGI("TEMPLATE", "Uploading template to sensor for finger ID %d (%d bytes)", finger_id, template_size);

    if (template_size == 0) {
        ESP_LOGE("TEMPLATE", "No template data to upload");
        return ESP_FAIL;
    }

    // STEP 1: Send PS_DownChar command (0x09)
    uint8_t down_char_cmd[] = {
        0xEF, 0x01, 0x00, 0x00, 0x00, 0x00,     // Header + Address  
        0x01, 0x00, 0x04,                       // Packet Type + Length (4 bytes)
        0x09,                                   // Command: PS_DownChar
        0x01                                    // Buffer ID (CharBuffer1)
    };

    send_uart_command(down_char_cmd, sizeof(down_char_cmd));
    receive_uart_response(responseBuffer, 12);

    if (responseBuffer[9] != 0x00) {
        ESP_LOGE("TEMPLATE", "PS_DownChar failed with code: 0x%02X", responseBuffer[9]);
        return ESP_FAIL;
    }

    ESP_LOGI("TEMPLATE", "PS_DownChar successful, sending template data as single packet...");

    // STEP 2: Send ALL template data in ONE packet with type 0x08 (end packet)
    // Calculate total packet size: header(9) + data + checksum(2)
    int total_packet_size = 9 + template_size + 2;
    uint8_t *data_packet = malloc(total_packet_size);
    if (!data_packet) {
        ESP_LOGE("TEMPLATE", "Memory allocation failed for %d bytes", total_packet_size);
        return ESP_FAIL;
    }
    
    // Build packet header
    data_packet[0] = 0xEF;
    data_packet[1] = 0x01;
    data_packet[2] = 0x00; data_packet[3] = 0x00; data_packet[4] = 0x00; data_packet[5] = 0x00;
    data_packet[6] = 0x08; // End packet (single packet with all data)
    
    // Length = template_size + 2 (checksum)
    uint16_t packet_length = template_size + 2;
    data_packet[7] = (packet_length >> 8) & 0xFF; // Length high 
    data_packet[8] = packet_length & 0xFF;        // Length low
    
    // Copy ALL template data
    memcpy(&data_packet[9], template_data, template_size);
    
    // Calculate checksum (from packet type to end of data)
    uint16_t checksum = 0;
    for (int i = 6; i < 9 + template_size; i++) {
        checksum += data_packet[i];
    }
    
    // Add checksum bytes
    data_packet[9 + template_size] = (checksum >> 8) & 0xFF;
    data_packet[9 + template_size + 1] = checksum & 0xFF;
    
    // Send complete packet using raw UART
    ESP_LOGI("TEMPLATE", "Sending complete template packet (%d bytes total)", total_packet_size);
    int txBytes = uart_write_bytes(UART_NUM_1, data_packet, total_packet_size);
    free(data_packet);
    
    if (txBytes != total_packet_size) {
        ESP_LOGE("TEMPLATE", "Failed to send template packet: sent %d, expected %d", txBytes, total_packet_size);
        return ESP_FAIL;
    }

    // STEP 3: Wait for upload responses (may get two responses like in your log)
    vTaskDelay(pdMS_TO_TICKS(100)); // Allow sensor time to process large packet
    
    // First response (might be error 0x01)
    memset(responseBuffer, 0, sizeof(responseBuffer));
    esp_err_t recv_result = receive_uart_response(responseBuffer, 14);
    
    if (recv_result == ESP_OK) {
        ESP_LOGI("TEMPLATE", "First response: [%02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X]",
                responseBuffer[0], responseBuffer[1], responseBuffer[2], responseBuffer[3],
                responseBuffer[4], responseBuffer[5], responseBuffer[6], responseBuffer[7], 
                responseBuffer[8], responseBuffer[9], responseBuffer[10], responseBuffer[11]);

        
        // If first response is error 0x01, wait for second response immediately
        if (responseBuffer[9] == 0x01) {
            ESP_LOGI("TEMPLATE", "Got first response with code 0x01, waiting for second response...");
            
            // No delay - second response comes immediately
            memset(responseBuffer, 0, sizeof(responseBuffer));
            recv_result = receive_uart_response(responseBuffer, 12);
            
            if (recv_result == ESP_OK) {
                ESP_LOGI("TEMPLATE", "Second response: [%02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X]",
                        responseBuffer[0], responseBuffer[1], responseBuffer[2], responseBuffer[3],
                        responseBuffer[4], responseBuffer[5], responseBuffer[6], responseBuffer[7], 
                        responseBuffer[8], responseBuffer[9], responseBuffer[10], responseBuffer[11]);
            } else {
                ESP_LOGE("TEMPLATE", "Failed to receive second response");
                return ESP_FAIL;
            }
        }
    } else {
        ESP_LOGE("TEMPLATE", "Failed to receive first response");
        return ESP_FAIL;
    }

    if (recv_result != ESP_OK) {
        ESP_LOGE("TEMPLATE", "Failed to receive template upload response");
        return ESP_FAIL;
    }
    
    if (responseBuffer[9] != 0x00) {
        ESP_LOGE("TEMPLATE", "Template upload failed with final code: 0x%02X", responseBuffer[9]);
        return ESP_FAIL;
    }

    ESP_LOGI("TEMPLATE", "Template data uploaded successfully");

    // STEP 4: Store template to flash using PS_StoreChar (0x06)
    uint8_t store_char_cmd[] = {
        0xEF, 0x01, 0x00, 0x00, 0x00, 0x00,     // Header + Address
        0x01, 0x00, 0x06,                       // Packet Type + Length (6 bytes)
        0x06,                                   // Command: PS_StoreChar  
        0x01,                                   // Buffer ID (CharBuffer1)
        (finger_id >> 8) & 0xFF,               // Target ID high byte
        finger_id & 0xFF                       // Target ID low byte
    };

    send_uart_command(store_char_cmd, sizeof(store_char_cmd));
    receive_uart_response(responseBuffer, 12);

    if (responseBuffer[9] != 0x00) {
        ESP_LOGE("TEMPLATE", "PS_StoreChar failed with code: 0x%02X", responseBuffer[9]);
        return ESP_FAIL;
    }

    ESP_LOGI("TEMPLATE", "Template uploaded and stored successfully at ID %d", finger_id);
    return ESP_OK;
}




esp_err_t store_fingerprint_template(uint16_t finger_id, const uint8_t* template_data, size_t template_size) {
    uint8_t responseBuffer[24] = {0};
    uint16_t fId = finger_id;
    
    // Validate input parameters
    if (template_data == NULL || template_size == 0) {
        ESP_LOGE("FINGERPRINT", "Invalid template data or size");
        return ESP_ERR_INVALID_ARG;
    }
    
    ESP_LOGI("FINGERPRINT", "Starting template storage for finger ID: %d, template size: %zu bytes", finger_id, template_size);
    
        ESP_LOGI("FINGERPRINT", "Deleting existing fingerprint for ID: %d", finger_id);
    esp_err_t delete_result = delete_finger(finger_id);
    if (delete_result != ESP_OK) {
        ESP_LOGW("FINGERPRINT", "Delete operation failed or no existing fingerprint for ID: %d", finger_id);
        // Continue with storage even if delete fails (might not exist)
    } else {
        ESP_LOGI("FINGERPRINT", "Successfully deleted existing fingerprint for ID: %d", finger_id);
    }
    
    // Add a small delay after delete operation
    vTaskDelay(pdMS_TO_TICKS(500));
    // Step 1: Send get image command
    uint8_t get_image_cmd[] = {
        0xef, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x04, 0x09, 0x01
    };
    
    ESP_LOGI("FINGERPRINT", "Sending get image command...");
    send_uart_command(get_image_cmd, sizeof(get_image_cmd));
    
    ESP_LOGI("FINGERPRINT", "Receiving get image response...");
    esp_err_t result = receive_uart_response(responseBuffer, 12);
    if (result == ESP_OK) {
        ESP_LOGI("FINGERPRINT", "Get image response: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X", 
                 responseBuffer[0], responseBuffer[1], responseBuffer[2], responseBuffer[3], 
                 responseBuffer[4], responseBuffer[5], responseBuffer[6], responseBuffer[7],
                 responseBuffer[8], responseBuffer[9], responseBuffer[10], responseBuffer[11]);
    } else {
        ESP_LOGE("FINGERPRINT", "Failed to receive get image response");
        return ESP_FAIL;
    }
    
    // Step 2: Send template data directly via UART
    ESP_LOGI("FINGERPRINT", "Sending template data directly (%zu bytes)...", template_size);
    int txBytes = uart_write_bytes(UART_NUM_1, template_data, template_size);
    ESP_LOGI("FINGERPRINT", "Template data sent: %d bytes", txBytes);
    
    if (txBytes != template_size) {
        ESP_LOGE("FINGERPRINT", "Failed to send complete template data. Expected: %zu, Sent: %d", template_size, txBytes);
        return ESP_FAIL;
    }
    
    ESP_LOGI("FINGERPRINT", "Receiving template response 1...");
    result = receive_uart_response(responseBuffer, 12);
    if (result == ESP_OK) {
        ESP_LOGI("FINGERPRINT", "Template response 1: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X", 
                 responseBuffer[0], responseBuffer[1], responseBuffer[2], responseBuffer[3], 
                 responseBuffer[4], responseBuffer[5], responseBuffer[6], responseBuffer[7],
                 responseBuffer[8], responseBuffer[9], responseBuffer[10], responseBuffer[11]);
    } else {
        ESP_LOGE("FINGERPRINT", "Failed to receive template response 1");
        return ESP_FAIL;
    }
    
    ESP_LOGI("FINGERPRINT", "Receiving template response 2...");
    result = receive_uart_response(responseBuffer, 12);
    if (result == ESP_OK) {
        ESP_LOGI("FINGERPRINT", "Template response 2: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X", 
                 responseBuffer[0], responseBuffer[1], responseBuffer[2], responseBuffer[3], 
                 responseBuffer[4], responseBuffer[5], responseBuffer[6], responseBuffer[7],
                 responseBuffer[8], responseBuffer[9], responseBuffer[10], responseBuffer[11]);
    } else {
        ESP_LOGE("FINGERPRINT", "Failed to receive template response 2");
        return ESP_FAIL;
    }
    
    // Step 3: Send store command with finger ID
    uint8_t store_cmd[] = {
        HEADER1, HEADER2, 0x00, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x06, 0x06, 0x01, 0x00, fId
    };

    ESP_LOGI("FINGERPRINT", "Sending store command for finger ID: %d", finger_id);
    for(int i = 0; i < sizeof(store_cmd); i++) {
        ESP_LOGI("FINGERPRINT", "store_cmd[%d]: %02X", i, store_cmd[i]);
    }
    
    send_uart_command(store_cmd, sizeof(store_cmd));
    
    ESP_LOGI("FINGERPRINT", "Receiving store response...");
    result = receive_uart_response(responseBuffer, 12);
    if (result == ESP_OK) {
        ESP_LOGI("FINGERPRINT", "Store response: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X", 
                 responseBuffer[0], responseBuffer[1], responseBuffer[2], responseBuffer[3], 
                 responseBuffer[4], responseBuffer[5], responseBuffer[6], responseBuffer[7],
                 responseBuffer[8], responseBuffer[9], responseBuffer[10], responseBuffer[11]);
        ESP_LOGI("FINGERPRINT", "Template stored successfully to finger ID: %d", finger_id);
    } else {
        ESP_LOGE("FINGERPRINT", "Failed to receive store response");
        return ESP_FAIL;
    }
    
    return ESP_OK;
}

// Example usage with your template data:
esp_err_t example_usage() {
    // Your template data
    uint8_t template_data[] = {
        0xef, 0x01, 0x00, 0x00, 0x00, 0x00, 0x08, 0x02, 0x66, 0x80, 0xcc, 0xb9, 0x04, 0x41, 0x47, 0x27,
        0x64, 0x54, 0x5d, 0x6c, 0x6c, 0x40, 0x43, 0xc0, 0x02, 0x02, 0x17, 0x00, 0x12, 0x04, 0x05, 0x06,
        0x0b, 0x09, 0x21, 0x11, 0x14, 0x0f, 0x1b, 0x18, 0x08, 0x1c, 0x0e, 0x0a, 0x20, 0xe8, 0x99, 0x5d,
        0xc6, 0x3c, 0x12, 0x3c, 0x81, 0x44, 0x94, 0x18, 0x18, 0x14, 0x1a, 0x19, 0x15, 0x17, 0x1c, 0x17,
        0x2b, 0x97, 0x59, 0x06, 0x53, 0xf7, 0xae, 0xf7, 0x48, 0x0a, 0x74, 0x10, 0x03, 0x17, 0x24, 0x1b,
        0x12, 0x1a, 0x1a, 0x10, 0x24, 0x03, 0x1b, 0x0b, 0x02, 0x18, 0x13, 0x04, 0x19, 0x02, 0x03, 0x1c,
        0x11, 0x10, 0x1a, 0x17, 0x02, 0x03, 0x24, 0x19, 0x06, 0x1c, 0x01, 0x00, 0x0f, 0x0a, 0x15, 0x0c,
        0x12, 0x16, 0x11, 0x1f, 0x02, 0x18, 0x0a, 0x04, 0x1e, 0x09, 0x13, 0x0f, 0x14, 0x1d, 0x1a, 0x20,
        0x25, 0x17, 0x1b, 0x06, 0x04, 0x19, 0x1e, 0x21, 0x23, 0x1c, 0x1d, 0x0e, 0x14, 0x26, 0x25, 0x09,
        0x0b, 0x3a, 0x27, 0x54, 0x4b, 0x3d, 0x66, 0x45, 0x1d, 0x2d, 0x1c, 0x44, 0x7c, 0xdf, 0x74, 0xfe,
        0x22, 0x08, 0x5e, 0xfe, 0xa4, 0x83, 0x8a, 0x65, 0x62, 0x7b, 0x69, 0x85, 0x9e, 0x60, 0x6c, 0x82,
        0x2f, 0x53, 0x26, 0x29, 0x97, 0x5a, 0x51, 0x4e, 0xa9, 0x46, 0x6b, 0x74, 0x54, 0x94, 0x90, 0x47,
        0x42, 0x9b, 0x47, 0x97, 0x46, 0x2e, 0x57, 0x49, 0x7b, 0x4d, 0x1d, 0x4a, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x75, 0x74, 0x70, 0x6b, 0x53, 0xa0, 0x44, 0xa5, 0xb3, 0x39, 0x33,
        0x5a, 0xc5, 0xa9, 0x3f, 0x72, 0x6b, 0x7d, 0x8d, 0x6a, 0x52, 0xc7, 0xd2, 0x65, 0x58, 0x4d, 0x64,
        0x76, 0x49, 0x3c, 0x26, 0xd1, 0x27, 0x33, 0x2c, 0x16, 0x68, 0x33, 0x15, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x30, 0x28, 0x29, 0x31, 0x40, 0x10, 0x40, 0x18, 0x81, 0x48, 0xc0,
        0x40, 0x81, 0xe9, 0x39, 0x28, 0x39, 0x10, 0x08, 0x20, 0xc1, 0x09, 0x81, 0x40, 0x30, 0x38, 0x49,
        0xe8, 0x30, 0xd9, 0x39, 0x01, 0x29, 0x62, 0xea, 0x53, 0x45, 0x45, 0x8d, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xaa, 0x0a, 0x54, 0x2a, 0xaa, 0xff, 0xff, 0xaa, 0xaa, 0x40,
        0x05, 0xaf, 0xf4, 0xff, 0x2f, 0x90, 0x0a, 0x54, 0x40, 0x00, 0xfe, 0xff, 0x01, 0x01, 0x00, 0x00,
        0x04, 0xa4, 0xfe, 0xab, 0x10, 0x00, 0x00, 0x40, 0x92, 0xea, 0xbf, 0x0a, 0x00, 0x00, 0x00, 0x50,
        0xe9, 0xff, 0xab, 0x00, 0x00, 0x00, 0x00, 0x90, 0xfb, 0xff, 0x00, 0x00, 0x00, 0x00, 0x40, 0xf9,
        0xfe, 0x0f, 0x00, 0x00, 0x00, 0x00, 0x69, 0xfb, 0xff, 0x00, 0x00, 0x00, 0x00, 0xa0, 0xfa, 0xff,
        0x0f, 0x00, 0x00, 0x00, 0x80, 0x9a, 0xff, 0xff, 0x00, 0x80, 0x00, 0x00, 0x00, 0xe8, 0xfe, 0x0f,
        0x00, 0x08, 0x00, 0x00, 0x80, 0xfa, 0xff, 0x00, 0x80, 0x00, 0x00, 0x00, 0xfa, 0xff, 0x0f, 0x00,
        0x00, 0x00, 0x00, 0xa0, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0xbe, 0xfe, 0x0f, 0x00, 0x00,
        0x00, 0x40, 0xe0, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x50, 0xbe, 0xfe, 0x0f, 0x00, 0x00, 0x00,
        0x00, 0xf8, 0xfb, 0xff, 0x00, 0x00, 0x00, 0x00, 0x80, 0xbf, 0xfe, 0x0f, 0x00, 0x00, 0x00, 0x00,
        0xbc, 0xea, 0xff, 0x00, 0x00, 0x00, 0x00, 0xa8, 0xfa, 0xfe, 0x3f, 0x00, 0x00, 0x00, 0x01, 0xfe,
        0xef, 0xff, 0x03, 0x00, 0x00, 0xa4, 0xe1, 0xff, 0xff, 0xbf, 0x00, 0x00, 0x00, 0x0a, 0xfe, 0xef,
        0xff, 0x5b, 0x00, 0x00, 0xa4, 0xe1, 0xff, 0xff, 0xbf, 0x0a, 0xa8, 0x80, 0xaa, 0xaa, 0xff, 0xff,
        0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
        0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x48, 0x6c, 0x18, 0x18, 0x00, 0x01, 0x00, 0xf9, 0xb1, 0xc5,
        0xd3, 0xd3, 0xb7, 0x2e, 0xe8, 0xa1, 0xd0, 0xf9, 0xf4, 0x1f, 0x03, 0x06, 0x00, 0x3b, 0xe1, 0xd9,
        0xe9, 0x45, 0xfc, 0xf2, 0x24, 0x39, 0x29, 0x0f, 0xe5, 0x26, 0x69, 0x1e, 0x63, 0xc2, 0x0b
    };
    
    // Store the template with finger ID 1
    return store_fingerprint_template(1, template_data, sizeof(template_data));
}