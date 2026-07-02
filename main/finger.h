#ifndef FINGER_H
#define FINGER_H
// void my_function(void);
#include "gui.h"
#include "esp_system.h"
#include "driver/uart.h"
#include "string.h"
#include "driver/gpio.h"
#include "wifi_manager.h"
// Global variables for enrollment control

// extern int RX_BUF_SIZE;  // ✅ Declaration only
#define RX_BUF_SIZE 1024  // ✅ Safe to use in headers if never redefined

typedef esp_err_t fsp_err_t;
#define FSP_SUCCESS ESP_OK
#define TXD_PIN (GPIO_NUM_22)
#define RXD_PIN (GPIO_NUM_23)
#define INT_PIN (GPIO_NUM_3)  // Interrupt pin from fingerprint sensor
// finger.h
extern volatile bool fingerprint_interrupt_triggered;

#define HEADER1 0xEF
#define HEADER2 0x01
#define CMD_PACKET 0x01
#define CMD_CAPTURE_IMAGE 0x01
#define RESP_SUCCESS 0x00
#define MAX_DUPLICATE_CHECK_ATTEMPTS 3
#define MAX_ATTEMPTS 50
extern uint16_t template_size;        // From finger.c
extern uint8_t template_data[650];  

 
   void IRAM_ATTR fingerprint_isr_handler(void* arg);

typedef struct {
    int slider_value;
    int stage;
    char stage_text[64];
} progress_data_t;

// Enrollment management functions
// void disable_fingerprint_interrupt(void);
// void enable_fingerprint_interrupt(void);
// void update_enrollment_progress(int stage);
// void start_fingerprint_enrollment_task(uint16_t finger_id);
void fingerprint_enrollment_task(void *pvParameters);
// size_t base64_encode(const uint8_t *data, size_t input_length, uint8_t *encoded_data, size_t output_length);
// UI callback functions
   // void update_ui_progress(void* data);
   // void enrollment_success_callback(void* data);
   // void enrollment_failed_callback(void* data);
   // void enable_button_callback(lv_timer_t *timer);
   // void navigate_to_screen5_callback(lv_timer_t *timer);

// Modified fingerprint task
void fingerprint_task_modified(void *pvParameters);
esp_err_t upload_all_templates_to_sensor(void);
esp_err_t upload_user_template_to_sensor(uint16_t flash_id);
// esp_err_t store_fingerprint_template(uint16_t finger_id);
esp_err_t example_usage();
esp_err_t store_fingerprint_template(uint16_t finger_id, const uint8_t* template_data, size_t template_size);
// External UI elements (make sure these are declared in ui.h)
extern lv_obj_t *ui_Slider1;
extern lv_obj_t *ui_Label9;
extern lv_obj_t *ui_Button10;
extern lv_obj_t *ui_Screen5;
esp_err_t store_and_upload_template1(uint16_t finger_id);

// Constants for enrollment stages

// #define ENROLLMENT_STAGE_START 0
// #define ENROLLMENT_STAGE_FIRST 1
// #define ENROLLMENT_STAGE_SECOND 2
// #define ENROLLMENT_STAGE_COMPLETE 3

// ISR (Interrupt Service Routine) for the fingerprint sensor

// Fingerprint sensor command definitions
esp_err_t store_and_upload_template(uint16_t finger_id);
esp_err_t upload_template_to_sensor(uint8_t *template_data, uint16_t template_size, uint16_t flash_id);
// Function prototypes
   fsp_err_t send_uart_command(const uint8_t* command, size_t length);
   
   fsp_err_t receive_uart_response(uint8_t* buffer, size_t length);
   void print_hex(const char* label, const uint8_t* data, size_t length);
   void capture_and_identify_finger(void);
   bool analyze_response(const uint8_t* response, size_t length);
 void interpret_response(const uint8_t* response);
   void clear_interrupt_flag(void);
   bool check_interrupt_status(void);
   esp_err_t process_fingerprint_sequence(uint16_t finger_id);
   esp_err_t process_fingerprint_sequence1(uint16_t finger_id);
   esp_err_t process_fingerprint_sequence2(uint16_t finger_id);
void show_unauthorized_callback(void* data);
void show_authorized_callback(void* data);
 esp_err_t save_finger(uint16_t finger_id);
 esp_err_t delete_finger(uint16_t finger_id);
 esp_err_t delete_all_fingers(void);
#endif