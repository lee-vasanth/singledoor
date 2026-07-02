#ifndef GUI_H
#define GUI_H


#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/time.h>
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_check.h"
#include "esp_memory_utils.h"
#include "lvgl.h"
#include "bsp/esp-bsp.h"
#include "bsp/display.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "bsp/esp32_p4_function_ev_board.h"
#include <time.h>
#include "finger.h"
#include "ui/ui.h"
#include "ui/ui_helpers.h"
#include <ctype.h>
#include "wifi_manager.h"
#include "mqtt_manager.h"
#include "ethernet_manager.h"
#include "ethernet_init.h"
#include "ntp_time.h"
#include "wiegand_rfid.h"
#include "flow.h"
// User data structure
typedef struct {
    char user_id[32];
    time_t last_change_time;  // Unix timestamp
} user_list_item_t;

// Structure 2: Full User Data for device storage
typedef struct user_data {
    char user_id[32];
    char name[64];
    char rfid[32];
    uint8_t gender;
    uint16_t finger_id;
    uint16_t template_size;
    uint8_t template_data[650];
    time_t last_change_time;
    uint8_t access_level;  // Exactly one access level per user
} user_data_t;


#include "esp_spiffs.h"
#include <sys/stat.h>
#include <dirent.h>
// #define LV_FONT_MONTSERRAT_10 1

// #include "lv_qrcode.h"
// SPIFFS configuration
#define SPIFFS_BASE_PATH "/spiffs"
#define USER_DATA_FILE "/spiffs/users.dat"
#define USER_LIST_FILE "/spiffs/user_list.dat"  
#define USER_COUNT_FILE "/spiffs/user_count.dat"

#define MAX_USERS 3000
// #define NVS_NAMESPACE "user_storage"
extern uint16_t current_enrollment_finger_id;
#define LV_SYMBOL_CALENDAR  "\uF133"  // Unicode symbol from Font Awesome
#define LV_SYMBOL_CLOCK     "\uF017"
// static lv_obj_t *user_count_display_label = NULL;
// extern user_data_t users[MAX_USERS];  // ✅ Declare only
// In gui.h, change from:
// extern user_data_t users[MAX_USERS];
extern user_data_t *users;              // Dynamic allocation
extern user_list_item_t *user_list;     // Dynamic allocation
extern uint32_t user_count;             // Current number of users
extern uint32_t user_list_count;        // Current number of user list items
extern bool ethernet_connected;
// To:
// extern user_data_t *users;  // Dynamic allocation
  
typedef enum {
    FILTER_ALL = 0,
    FILTER_ENROLLED = 1,
    FILTER_NOT_ENROLLED = 2
} user_filter_type_t;

// In gui.h - change to extern declarations:
extern uint8_t current_device_mode;
extern const char* device_mode_options;
extern lv_obj_t *device_mode_dropdown;
extern lv_obj_t *add_user_button;
extern uint8_t current_entry_mode;
extern uint8_t current_exit_mode;
extern const char* entry_mode_options;
extern const char* exit_mode_options;
extern user_filter_type_t current_filter;
extern lv_obj_t *filter_dropdown;
extern const char* filter_options;
extern lv_obj_t *user_count_display_label;
extern lv_obj_t *user_details_popup;
extern bool rfid_scan_in_progress;
// extern user_list_item_t user_list[MAX_USERS];

// Global filter variables
// static user_filter_type_t current_filter = FILTER_ALL;
// static lv_obj_t *filter_dropdown = NULL;
//   const char* filter_options = "All Users\nEnrolled Users\nNot Enrolled Users";

typedef struct {
    user_data_t *user;
    lv_obj_t *modal_bg;
} delete_finger_data_t;
bool is_time_synchronized(void);
// Function declarations
void delete_finger_handler(lv_event_t *e);
void show_delete_finger_confirmation(user_data_t *user);
void delete_finger_yes_handler_safe(lv_event_t *e);
void delete_finger_no_handler_safe(lv_event_t *e);
void apply_user_filter_safe(void);
void show_fingerprint_saved_popup(void* data);
void show_duplicate_found_popup(void* data);
void close_popup_timer_cb(lv_timer_t *timer);
void close_popup_and_exit_timer_cb(lv_timer_t *timer);
void update_user_list_display_safe(void);
void delete_confirmed(lv_event_t *e);
  int find_user_by_id(const char *user_id);
bool remove_user_by_id(const char *user_id);
void delete_cancelled(lv_event_t *e);
void create_simple_user_card(lv_obj_t *parent, user_data_t *user, uint32_t card_index);
int custom_base64_encode(const uint8_t *input, size_t input_len, char *output, size_t output_size);
// Forward declarations
void save_users_to_spiffs(void);
void show_password_error(const char *msg);
void clear_password_error(void);
void show_connection_spinner(const char *msg);
static void wifi_connection_timer_cb(lv_timer_t *timer);
void wait_for_time_sync_safe(void);
void initialize_sntp_safe(void);
esp_err_t send_user_finger_update(const char *user_id);
void handle_server_response(const char* response, int request_type);
// Global variables
void timezone_changed_handler(lv_event_t *e);
void apply_timezone_setting(uint8_t timezone_index);
void save_timezone_to_nvs(uint8_t timezone);
void delete_finger_handler(lv_event_t *e);
void show_delete_finger_confirmation(user_data_t *user);
void delete_finger_yes_handler(lv_event_t *e);
void delete_finger_no_handler(lv_event_t *e);
uint8_t load_timezone_from_nvs(void);
void add_timezone_section_to_screen9(lv_obj_t *settings_container);
static void scan_timer_cb(lv_timer_t *timer);
static void wifi_operation_timer_cb(lv_timer_t *timer);
void show_wifi_spinner(const char *status_text);
void hide_wifi_spinner(void);
void wifi_scan_btn_handler(lv_event_t * e);
void init_timezone_settings(void);
void wifi_setup_btn_handler(lv_event_t * e);
// esp_err_t init_audio_system(void);
void play_authorized_sound(void);
static void play_sound_task(void *pvParameters);
void update_wifi_status_display(void);
     // Count of user list items
// uint32_t user_count = 0;                      // Count of full user data
  // lv_obj_t *user_details_popup = NULL;
static void close_btn_event_handler(lv_event_t * e);

extern uint32_t user_count;  // Just declaration, no initialization
extern lv_obj_t* current_popup;  // Just declaration, no initialization
  void show_delete_confirmation(int user_index);
  void sync_time_if_wifi_connected(void);
void show_user_details_popup(user_data_t *user);
  void add_entry_exit_mode_to_screen9(lv_obj_t *settings_container);

static void error_timer_cb(lv_timer_t *timer);
  void show_message(const char *msg);
  void search_btn_event_handler(lv_event_t * e);
  void clear_search_btn_event_handler(lv_event_t * e);
  void search_input_focused_handler(lv_event_t * e);
  uint8_t get_entry_mode(void);
  uint8_t get_exit_mode(void);
  void brightness_changed(lv_event_t * e);
  void settings_back_handler(lv_event_t * e);
  void search_input_event_handler(lv_event_t * e);
  void settings_back_handler(lv_event_t * e);
  void date_ok_handler(lv_event_t * e);
  void update_user_count_display(void);
  

  void show_rfid_scan_popup(user_data_t *user);
void cancel_rfid_scan_handler(lv_event_t *e);
void update_rfid_scan_status(const char *message, bool is_success);
void complete_rfid_registration(uint32_t card_number);
void scan_rfid_handler(lv_event_t *e);
static void close_rfid_popup_callback(lv_timer_t *timer);

  // Add missing prototypes
  void create_simple_user_card(lv_obj_t *parent, user_data_t *user, uint32_t card_index);
void user_card_clicked_simple(lv_event_t *e);
void show_user_details_popup(user_data_t *user);
// void refresh_user_list(lv_event_t * e);
void add_finger_handler(lv_event_t *e);
void close_popup_handler(lv_event_t *e);
void ui_event_Screen6_load_start(lv_event_t *e);
void device_mode_changed_handler(lv_event_t * e);
  void print_user_list_items(void);
void sync_user_list_from_user_data(void);
void save_user_list_to_spiffs(void);  // Or correct function name

void update_ui_for_device_mode(uint8_t mode);
   void filter_changed_handler(lv_event_t *e);
   void apply_user_filter(void);
   void update_filter_statistics(void);
   void init_user_filter_system(void);
   void search_users_with_filter(const char *search_text);
   void update_user_list_display_with_filter(void);
   void add_filter_to_screen3(void);  // Add this before main() or any function calls it


   void init_device_mode_ui_controls(void);
   
  void popup_cancel_handler(lv_event_t * e);
  void time_ok_handler(lv_event_t * e);
  void popup_cancel_handler(lv_event_t * e);
// Function prototypes
void mode_changed_handler(lv_event_t * e);
void show_url_config_popup(lv_event_t * e);
void save_url_config(lv_event_t * e);
void close_url_popup(lv_event_t * e);
void wifi_scan_btn_handler(lv_event_t * e);
void set_timezone_IST(void);
void wait_for_time_sync(void);
void initialize_sntp(void);


// Forward declarations (add before they're used)
void setup_new_search_handlers(void);
void search_users(const char *search_term);
bool does_user_match(const char *query, const user_data_t *user);
bool check_field_match(const char *field, const char *search_term, char *buffer, size_t buffer_size);
void show_no_results_message(lv_obj_t *container, const char *query);



void wifi_back_btn_handler(lv_event_t * e);
// At top of gui.c or in gui.h
void load_user_list_from_spiffs(void);
void update_user_list_item(const char *user_id, time_t change_time);
void init_interactive_wifi_symbol(void);
void update_wifi_symbol(void);
void wifi_symbol_timer_cb(lv_timer_t *timer);
void wifi_symbol_clicked(lv_event_t *e);
void rtc_backup_time_to_battery_domain(void);
void wifi_switch_handler(lv_event_t * e);
void save_datetime_handler(lv_event_t * e);
void wifi_connect_btn_handler(lv_event_t * e);
void wifi_cancel_btn_handler(lv_event_t * e);
void network_item_clicked(lv_event_t * e);
static void show_reset_confirmation_popup(lv_event_t *e);
static void close_reset_popup(lv_event_t *e);
static void confirm_reset_sensor(lv_event_t *e);
void update_user_template_async(void* data);
  void init_user_storage(void);
  void init_user_input_screen(void);
  void ui_Screen3_screen_init_with_search_delete(void);
  void print_users_to_console(void);
  void debug_user_management_system(void);
  void set_default_time(void);
void change_to_main_screen(lv_timer_t * timer);
void save_brightness_to_nvs(uint8_t brightness);
void update_datetime_from_ui(void);
void init_screen9_settings(void);
void update_time_cb(lv_timer_t * timer);
  void load_users_from_nvs(void);
  void save_users_to_nvs(void);
  void update_user_list_display(void);
  void init_screen8_ethernet(void);
  void init_screen7_wifi1(void);
//   void add_new_user(const char *user_id, const char *name, const char *rfid, uint8_t gender);
  void migrate_existing_users_to_new_format(void);
void add_new_user(const char *user_id, const char *name, const char *rfid, uint8_t gender, uint8_t access_level);
// Initialize NVS for user storage
esp_err_t store_template_in_sensor(uint16_t finger_id, const uint8_t *template_data, uint16_t template_size);
  uint16_t generate_unique_finger_id(void);
// Function declarations
void enrollment_task(void *pvParameters);
  void update_enrollment_ui(void* message);
  void enrollment_success_callback(void* data);
  void enrollment_failed_callback(void* data);
    void start_wifi_strength_monitoring(void);
  void stop_wifi_strength_monitoring(void);
// Event handler prototypes
void search_btn_event_handler(lv_event_t * e);
void clear_search_btn_event_handler(lv_event_t * e);
void delete_btn_event_handler(lv_event_t * e);
void init_screen3_user_management(void);
// Other function prototypes
void create_user_list_table_with_selection(lv_obj_t * parent);
void load_users_from_spiffs(void);  // Ensure this function exists

extern bool enrollment_in_progress;
esp_err_t create_safe_user_card(lv_obj_t *parent, user_data_t *user, uint32_t card_index);
extern uint16_t current_enrollment_finger_id;
void create_user_card(lv_obj_t *parent, user_data_t *user, uint32_t card_index);
bool user_matches_search(user_data_t *user, const char *search_text);
void cleanup_user_list_state(void);
 void show_authorized_popup(const user_data_t *user);
 void show_unauthorized_popup(void);
 void show_remote_unlock_popup(void* data);
 void show_remote_lock_popup(void* data);
 bool find_user_by_finger_id(uint16_t finger_id, user_data_t *result);
void update_enrollment_progress(void* data);
//  lv_obj_t *current_popup = NULL;
  void navigate_to_screen5_callback(void* data);
  void init_wifi_settings_screen(void);
  void add_wifi_button_to_main_screen(void);
  void wifi_connect_event_handler(lv_event_t * e);
void wifi_cancel_event_handler(lv_event_t * e);
void wifi_back_event_handler(lv_event_t * e);
void wifi_refresh_event_handler(lv_event_t * e);

#endif