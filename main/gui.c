#include "finger.h"
#include "access.h"
#include "gui.h"
#include "wifi_manager.h"
#include "log.h"
#include "flow.h"
#define TIMEZONE_INDIA  0
#define TIMEZONE_USA    1
#define TIMEZONE_CHINA  2

static lv_obj_t *wifi_symbol_label = NULL;
// static lv_obj_t *user_details_popup = NULL;
static lv_timer_t *wifi_symbol_timer = NULL;
//    uint32_t user_count = 0;
static bool wifi_operation_in_progress = false;
static lv_timer_t *wifi_operation_timer = NULL;
  lv_obj_t *search_input = NULL;
     bool spiffs_initialized = false;
  lv_obj_t *search_btn = NULL;
  lv_obj_t *delete_btn = NULL;
  lv_obj_t *clear_search_btn = NULL;
  int selected_user_index = -1;
  bool search_active = false;
//   extern ethernet_connected;
//   user_list_item_t user_list[MAX_USERS];  // This defines the array
       // For server comparison
// user_data_t users[MAX_USERS];                 // For local storage
uint32_t user_list_count = 0;            
  char search_term[64] = {0};
    // nvs_handle_t user_nvs_handle;  // Changed from nvs_handle to avoid conflict
// Removed flow_sys reference
static uint8_t current_mode = 0; // 0=HTTPS, 1=MQTT, 2=HTTP
static lv_obj_t *mode_dropdown = NULL;
static lv_obj_t *url_config_btn = NULL;
static lv_obj_t *url_popup = NULL;
uint8_t target_door_id = 1;
// URL configuration popup variables
static lv_obj_t *heartbeat_input = NULL;
static lv_obj_t *usercount_input = NULL;
static lv_obj_t *userdetails_input = NULL;
static lv_obj_t *attendance_input = NULL;



user_data_t *users = NULL;  // Dynamic allocation instead of static array
user_list_item_t *user_list = NULL;  // Dynamic allocation
static uint32_t max_users_allocated = 0;  // Track allocated size
static uint32_t max_user_list_allocated = 0;  // Track user list allocated size



// Initial allocation size (can grow as needed)
#define INITIAL_USER_ALLOCATION 100
#define USER_GROWTH_INCREMENT 500

// In gui.c - add these definitions at the top:
uint8_t current_device_mode = 0;
const char* device_mode_options = "Server Only\nManual Enroll";
lv_obj_t *device_mode_dropdown = NULL;
lv_obj_t *add_user_button = NULL;
uint8_t current_entry_mode = 0;
uint8_t current_exit_mode = 0;
const char* entry_mode_options = "Fingerprint\nRFID\nQR Code";
const char* exit_mode_options = "RFID\nQR Code\nManual Key";
user_filter_type_t current_filter = FILTER_ALL;
lv_obj_t *filter_dropdown = NULL;
const char* filter_options = "All Users\nEnrolled Users\nNot Enrolled Users";
lv_obj_t *user_count_display_label = NULL;
lv_obj_t *user_details_popup = NULL;
typedef struct {
    char ssid[33];
    char password[64];
} wifi_connection_data_t;

static bool wifi_connection_in_progress = false;
static lv_timer_t *wifi_connection_timer = NULL;

// Forward declarations
bool rfid_scan_in_progress = false;
static lv_obj_t *rfid_scan_popup = NULL;
// static bool rfid_scan_in_progress = false;
static user_data_t *current_rfid_user = NULL;

  static lv_obj_t *currently_selected_card = NULL;
static bool delete_dialog_open = false;
static lv_obj_t *user_list_container = NULL;
  int persistent_delete_index = -1;  // 
// extern uint32_t user_count = 0;
  lv_obj_t *user_list_table = NULL;
const char *TAG = "Main";
// int persistent_delete_index = -1;
 uint16_t template_size;        // From finger.c
 uint8_t template_data[650];  
// Timezone definitions

// Global variables for timezone
static uint8_t current_timezone = TIMEZONE_INDIA; // Default to India
static lv_obj_t *timezone_dropdown = NULL;
static const char *timezone_options = "India (IST)\nUSA (EST)\nChina (CST)";

// Timezone strings for setenv
static const char* timezone_strings[] = {
   "GMT-5:30",          // India Standard Time
    "EST5EDT,M3.2.0,M11.1.0", // USA Eastern Time (with DST)
    "CST-8"               // China Standard Time
};

static const char* timezone_names[] = {
    "India (IST)",
    "USA (EST)", 
    "China (CST)"
};

//  user_data_t users[MAX_USERS];  // ✅ Declare only


  void close_popup_timer_cb(lv_timer_t *timer) {
    if (current_popup != NULL) {
        lv_obj_del(current_popup);
        current_popup = NULL;
    }
}
void update_user_count_display(void) {
    if (user_count_display_label != NULL) {
        lv_label_set_text_fmt(user_count_display_label, "%d Users", user_count);
    }
}

void init_user_filter_system(void) {
    current_filter = FILTER_ALL;
    
    // Add filter dropdown to existing Screen3

    
    ESP_LOGI("FILTER", "User filter system initialized");
}
void get_filter_counts(uint32_t *total, uint32_t *enrolled, uint32_t *not_enrolled) {
    *total = user_count;
    *enrolled = 0;
    *not_enrolled = 0;
    
    for (uint32_t i = 0; i < user_count; i++) {
        if (users[i].template_size > 0) {
            (*enrolled)++;
        } else {
            (*not_enrolled)++;
        }
    }
}


static esp_err_t ensure_user_capacity(uint32_t required_count) {
    if (required_count <= max_users_allocated) {
        return ESP_OK;  // Already have enough capacity
    }
    
    // Calculate new size with growth increment
    uint32_t new_size = ((required_count / USER_GROWTH_INCREMENT) + 1) * USER_GROWTH_INCREMENT;
    
    ESP_LOGI(TAG, "Expanding user capacity from %d to %d", max_users_allocated, new_size);
    
    // Reallocate memory
    user_data_t *new_users = (user_data_t*)realloc(users, new_size * sizeof(user_data_t));
    if (new_users == NULL) {
        ESP_LOGE(TAG, "Failed to allocate memory for %d users", new_size);
        return ESP_ERR_NO_MEM;
    }
    
    // Clear new memory
    if (new_size > max_users_allocated) {
        memset(&new_users[max_users_allocated], 0, 
               (new_size - max_users_allocated) * sizeof(user_data_t));
    }
    
    users = new_users;
    max_users_allocated = new_size;
    
    ESP_LOGI(TAG, "User capacity expanded to %d (%.1f KB)", 
             max_users_allocated, (max_users_allocated * sizeof(user_data_t)) / 1024.0f);
    
    return ESP_OK;
}

// Function to ensure user list has enough capacity
static esp_err_t ensure_user_list_capacity(uint32_t required_count) {
    if (required_count <= max_user_list_allocated) {
        return ESP_OK;
    }
    
    uint32_t new_size = ((required_count / USER_GROWTH_INCREMENT) + 1) * USER_GROWTH_INCREMENT;
    
    user_list_item_t *new_user_list = (user_list_item_t*)realloc(user_list, 
                                                                 new_size * sizeof(user_list_item_t));
    if (new_user_list == NULL) {
        ESP_LOGE(TAG, "Failed to allocate memory for %d user list items", new_size);
        return ESP_ERR_NO_MEM;
    }
    
    if (new_size > max_user_list_allocated) {
        memset(&new_user_list[max_user_list_allocated], 0, 
               (new_size - max_user_list_allocated) * sizeof(user_list_item_t));
    }
    
    user_list = new_user_list;
    max_user_list_allocated = new_size;
    
    return ESP_OK;
}


void reset_user_filter(void) {
    current_filter = FILTER_ALL;
    if (filter_dropdown != NULL) {
        lv_dropdown_set_selected(filter_dropdown, FILTER_ALL);
    }
    apply_user_filter();
    update_filter_statistics();
    ESP_LOGI("FILTER", "Filter reset to All Users");
}
void init_user_storage(void)
{
    ESP_LOGI(TAG, "Initializing dynamic user storage using existing SPIFFS mount");
    
    // Initialize dynamic arrays with initial capacity
    if (users == NULL) {
        if (ensure_user_capacity(INITIAL_USER_ALLOCATION) != ESP_OK) {
            ESP_LOGE(TAG, "Failed to allocate initial user memory");
            return;
        }
    }
    
    if (user_list == NULL) {
        if (ensure_user_list_capacity(INITIAL_USER_ALLOCATION) != ESP_OK) {
            ESP_LOGE(TAG, "Failed to allocate initial user list memory");
            return;
        }
    }
    
    // Check if SPIFFS is already mounted by testing file access
    FILE *test_file = fopen("/spiffs/test_mount.tmp", "w");
    if (test_file != NULL) {
        fclose(test_file);
        remove("/spiffs/test_mount.tmp");
        spiffs_initialized = true;
        ESP_LOGI(TAG, "SPIFFS already mounted and accessible");
    } else {
        ESP_LOGE(TAG, "SPIFFS not accessible - make sure init_spiffs_logging() was called first");
        return;
    }
    
    // Get SPIFFS info
    size_t total = 0, used = 0;
    esp_err_t ret = esp_spiffs_info(NULL, &total, &used);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to get SPIFFS partition information (%s)", esp_err_to_name(ret));
    } else {
        ESP_LOGI(TAG, "SPIFFS partition size: total: %d, used: %d", total, used);
    }
    
    // Load existing users from SPIFFS
    load_users_from_spiffs(); 
    load_user_list_from_spiffs();    // Load user list
    
    // Sync user list if missing or corrupted
    if (user_list_count == 0 && user_count > 0) {
        ESP_LOGI(TAG, "User list missing, rebuilding from user data");
        sync_user_list_from_user_data();
    }
    
    // Migrate existing users to new format if needed
    migrate_existing_users_to_new_format();
    
    ESP_LOGI(TAG, "Dynamic user storage initialized - Current: %d users, Capacity: %d users (%.1f KB)", 
             user_count, max_users_allocated, 
             (max_users_allocated * sizeof(user_data_t)) / 1024.0f);
}
void load_users_from_spiffs(void)
{
    if (!spiffs_initialized) {
        ESP_LOGE(TAG, "SPIFFS not initialized");
        user_count = 0;
        return;
    }
    
    // Load user count first
    FILE *count_file = fopen(USER_COUNT_FILE, "rb");
    if (count_file == NULL) {
        ESP_LOGI(TAG, "No user count file found, starting with 0 users");
        user_count = 0;
        return;
    }
    
    size_t read_count = fread(&user_count, sizeof(uint32_t), 1, count_file);
    fclose(count_file);
    
    if (read_count != 1) {
        ESP_LOGE(TAG, "Failed to read user count");
        user_count = 0;
        return;
    }
    
    ESP_LOGI(TAG, "Loading %d users from SPIFFS", user_count);
    
    // Ensure we have enough memory for all users
    if (ensure_user_capacity(user_count) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to allocate memory for %d users", user_count);
        user_count = 0;
        return;
    }
    
    // Load user data
    FILE *users_file = fopen(USER_DATA_FILE, "rb");
    if (users_file == NULL) {
        ESP_LOGE(TAG, "Failed to open users data file");
        user_count = 0;
        return;
    }
    
    size_t users_read = fread(users, sizeof(user_data_t), user_count, users_file);
    fclose(users_file);
    
    if (users_read != user_count) {
        ESP_LOGE(TAG, "Failed to read all users. Expected: %d, Read: %d", user_count, users_read);
        user_count = users_read; // Use what we successfully read
    }
    
    ESP_LOGI(TAG, "Loaded %d users from SPIFFS (using %.1f KB)", 
             user_count, (user_count * sizeof(user_data_t)) / 1024.0f);
}

void save_users_to_spiffs(void)
{
    if (!spiffs_initialized) {
        ESP_LOGE(TAG, "SPIFFS not initialized");
        return;
    }

    // Validate users array
    if (users == NULL) {
        ESP_LOGE(TAG, "Users array is NULL");
        return;
    }

    if (user_count == 0) {
        ESP_LOGW(TAG, "No users to save");
        return;
    }

    ESP_LOGI(TAG, "Saving %d users to SPIFFS (%.1f KB)", 
             user_count, (user_count * sizeof(user_data_t)) / 1024.0f);

    // Save user count first
    FILE *count_file = fopen(USER_COUNT_FILE, "wb");
    if (count_file == NULL) {
        ESP_LOGE(TAG, "Failed to open user count file for writing: %s", strerror(errno));
        return;
    }

    size_t written_count = fwrite(&user_count, sizeof(uint32_t), 1, count_file);
    int count_file_error = ferror(count_file);
    fclose(count_file);
    
    if (written_count != 1) {
        ESP_LOGE(TAG, "Failed to write user count. Written: %zu, Error: %s", 
                 written_count, count_file_error ? strerror(count_file_error) : "Unknown");
        return;
    }

    // Save users data
    FILE *users_file = fopen(USER_DATA_FILE, "wb");
    if (users_file == NULL) {
        ESP_LOGE(TAG, "Failed to open users data file for writing: %s", strerror(errno));
        return;
    }

    // Check available space before writing
    fseek(users_file, 0, SEEK_END);
    long file_pos = ftell(users_file);
    fseek(users_file, 0, SEEK_SET);
    
    size_t required_size = user_count * sizeof(user_data_t);
    ESP_LOGI(TAG, "Required space: %zu bytes, Current file position: %ld", required_size, file_pos);
    
    // Write users in chunks to handle large datasets better
    size_t chunk_size = 10; // Write 10 users at a time
    size_t users_written = 0;
    
    for (size_t i = 0; i < user_count; i += chunk_size) {
        size_t remaining = user_count - i;
        size_t current_chunk = (remaining < chunk_size) ? remaining : chunk_size;
        
        size_t chunk_written = fwrite(&users[i], sizeof(user_data_t), current_chunk, users_file);
        users_written += chunk_written;
        
        if (chunk_written != current_chunk) {
            int file_error = ferror(users_file);
            ESP_LOGE(TAG, "Failed to write user chunk at index %zu. Expected: %zu, Written: %zu, Error: %s", 
                     i, current_chunk, chunk_written, file_error ? strerror(file_error) : "Unknown");
            break;
        }
        
        // Flush periodically
        if ((i + chunk_size) % 50 == 0) {
            fflush(users_file);
            ESP_LOGI(TAG, "Progress: %zu/%d users written", users_written, user_count);
        }
    }
    
    int final_error = ferror(users_file);
    fflush(users_file);
    fclose(users_file);
    
    if (users_written != user_count) {
        ESP_LOGE(TAG, "Failed to write all users. Expected: %d, Written: %zu, Error: %s", 
                 user_count, users_written, final_error ? strerror(final_error) : "Write incomplete");
        
        // Try to get SPIFFS stats for debugging
        struct stat st;
        if (stat(USER_DATA_FILE, &st) == 0) {
            ESP_LOGI(TAG, "File size after failed write: %ld bytes", st.st_size);
        }
        return;
    }
    
    ESP_LOGI(TAG, "Successfully saved %d users to SPIFFS", user_count);
    
    // Verify the write by checking file size
    struct stat st;
    if (stat(USER_DATA_FILE, &st) == 0) {
        size_t expected_size = user_count * sizeof(user_data_t);
        ESP_LOGI(TAG, "File verification - Expected: %zu bytes, Actual: %ld bytes", 
                 expected_size, st.st_size);
        
        if (st.st_size != expected_size) {
            ESP_LOGW(TAG, "File size mismatch detected!");
        }
    }
}

void sync_user_list_from_user_data(void) {
    user_list_count = 0;
    
    // Ensure user list capacity
    if (ensure_user_list_capacity(user_count) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to allocate memory for user list sync");
        return;
    }
    
    for (uint32_t i = 0; i < user_count; i++) {
        if (user_list_count < max_user_list_allocated) {
            // Clear the destination first
            memset(user_list[user_list_count].user_id, 0, sizeof(user_list[user_list_count].user_id));
            
            // Copy the string safely
            size_t copy_len = strlen(users[i].user_id);
            if (copy_len >= sizeof(user_list[user_list_count].user_id)) {
                copy_len = sizeof(user_list[user_list_count].user_id) - 1;
            }
            memcpy(user_list[user_list_count].user_id, users[i].user_id, copy_len);
            user_list[user_list_count].user_id[copy_len] = '\0';
            
            user_list[user_list_count].last_change_time = users[i].last_change_time;
            user_list_count++;
        }
    }
    
    save_user_list_to_spiffs();
    ESP_LOGI(TAG, "Synced user list from user data: %d items", user_list_count);
}

void scan_rfid_handler(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    user_data_t *user = (user_data_t*)lv_event_get_user_data(e);
    
    // Close user details popup
    if (user_details_popup != NULL) {
        lv_obj_delete(lv_obj_get_parent(user_details_popup));
        user_details_popup = NULL;
    }
    
    // Show RFID scan popup
    show_rfid_scan_popup(user);
}
// Update user data timestamp (when template or other data changes)
void update_user_data_timestamp(const char *user_id) {
    time_t now;
    time(&now);
    
    for (uint32_t i = 0; i < user_count; i++) {
        if (strcmp(users[i].user_id, user_id) == 0) {
            users[i].last_change_time = now;
            save_users_to_spiffs();
            update_user_list_item(user_id, now);
            ESP_LOGI(TAG, "Updated timestamp for user: %s", user_id);
            return;
        }
    }
}

// Get user data timestamp
time_t get_user_data_timestamp(const char *user_id) {
    for (uint32_t i = 0; i < user_count; i++) {
        if (strcmp(users[i].user_id, user_id) == 0) {
            return users[i].last_change_time;
        }
    }
    return 0; // User not found
}
void debug_user_management_system(void)
{
    ESP_LOGI(TAG, "=== DYNAMIC USER MANAGEMENT DEBUG ===");
    
    // Memory statistics
    ESP_LOGI(TAG, "1. Memory Statistics:");
    ESP_LOGI(TAG, "   Users: %d/%d allocated", user_count, max_users_allocated);
    ESP_LOGI(TAG, "   User data memory: %.1f KB used, %.1f KB allocated", 
             (user_count * sizeof(user_data_t)) / 1024.0f,
             (max_users_allocated * sizeof(user_data_t)) / 1024.0f);
    ESP_LOGI(TAG, "   User list: %d/%d allocated", user_list_count, max_user_list_allocated);
    ESP_LOGI(TAG, "   User list memory: %.1f KB used, %.1f KB allocated",
             (user_list_count * sizeof(user_list_item_t)) / 1024.0f,
             (max_user_list_allocated * sizeof(user_list_item_t)) / 1024.0f);
    
    // Check SPIFFS status
    ESP_LOGI(TAG, "2. Checking SPIFFS status...");
    if (spiffs_initialized) {
        size_t total = 0, used = 0;
        esp_err_t err = esp_spiffs_info(NULL, &total, &used);
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "SPIFFS Stats - Total: %d, Used: %d, Free: %d", 
                     total, used, total - used);
        } else {
            ESP_LOGE(TAG, "Failed to get SPIFFS stats: %s", esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "SPIFFS not initialized");
    }
    
    // Check UI elements initialization
    ESP_LOGI(TAG, "3. Checking UI elements...");
    ESP_LOGI(TAG, "Screen1: %s", ui_Screen1 ? "OK" : "NULL");
    ESP_LOGI(TAG, "Screen2: %s", ui_Screen2 ? "OK" : "NULL");
    ESP_LOGI(TAG, "Screen3: %s", ui_Screen3 ? "OK" : "NULL");
    ESP_LOGI(TAG, "Screen5: %s", ui_Screen5 ? "OK" : "NULL");
    ESP_LOGI(TAG, "Table: %s", user_list_table ? "OK" : "NULL");
    
    ESP_LOGI(TAG, "=== DYNAMIC DEBUG COMPLETE ===");
}
// Custom base64 encoding function
static const char base64_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

int custom_base64_encode(const uint8_t *input, size_t input_len, char *output, size_t output_size) {
    size_t i = 0, j = 0;
    uint8_t array3[3];
    uint8_t array4[4];
    

    while (input_len--) {
        array3[i++] = *(input++);
        if (i == 3) {
            array4[0] = (array3[0] & 0xfc) >> 2;
            array4[1] = ((array3[0] & 0x03) << 4) + ((array3[1] & 0xf0) >> 4);
            array4[2] = ((array3[1] & 0x0f) << 2) + ((array3[2] & 0xc0) >> 6);
            array4[3] = array3[2] & 0x3f;

            for (i = 0; i < 4; i++) {
                if (j < output_size - 1)
                    output[j++] = base64_chars[array4[i]];
                else
                    return -1; // Output buffer overflow
            }
            i = 0;
        }
    }

    if (i > 0) {
        for (size_t k = i; k < 3; k++)
            array3[k] = '\0';

        array4[0] = (array3[0] & 0xfc) >> 2;
        array4[1] = ((array3[0] & 0x03) << 4) + ((array3[1] & 0xf0) >> 4);
        array4[2] = ((array3[1] & 0x0f) << 2) + ((array3[2] & 0xc0) >> 6);
        array4[3] = array3[2] & 0x3f;

        for (size_t k = 0; k < i + 1; k++) {
            if (j < output_size - 1)
                output[j++] = base64_chars[array4[k]];
            else
                return -1;
        }

        while (i++ < 3) {
            if (j < output_size - 1)
                output[j++] = '=';
            else
                return -1;
        }
    }

    if (j < output_size)
        output[j] = '\0';
    else
        return -1;

    return j; // return output length
}

void update_user_template_async(void* data) {
    uint16_t finger_id = (uint16_t)(uintptr_t)data;
    
    ESP_LOGI(TAG, "Updating template for finger ID: %d (async)", finger_id);
    
    for (uint32_t i = 0; i < user_count; i++) {
        if (users[i].finger_id == finger_id) {
            if (template_size > 0 && template_size <= sizeof(users[i].template_data)) {
                users[i].template_size = template_size;
                memcpy(users[i].template_data, template_data, template_size);

                // Encode to Base64 and store
                static char template_base64[1024];
                int base64_len = custom_base64_encode(template_data, template_size, template_base64, sizeof(template_base64));
                if (base64_len > 0) {
                    ESP_LOGI(TAG, "Base64 encoded template (%d bytes): %s", base64_len, template_base64);
                } else {
                    ESP_LOGE(TAG, "Base64 encoding failed due to insufficient buffer.");
                }

                save_users_to_spiffs();  // Save updated data
                ESP_LOGI(TAG, "✅ Template stored for user: %s (%d bytes)", users[i].name, template_size);
                
                update_user_data_timestamp(users[i].user_id);
                
                // Replaced Sensen template upload
                /*
                esp_err_t upload_result = flow_upload_fingerprint_template(users[i].user_id, template_data, template_size);
                if (upload_result == ESP_OK) {
                    ESP_LOGI(TAG, "🚀 Fingerprint upload queued for user: %s", users[i].name);
                } else {
                    ESP_LOGW(TAG, "⚠️ Failed to queue fingerprint upload for user: %s", users[i].name);
                }
                */
                
                return;
            } else {
                ESP_LOGW(TAG, "Invalid template size: %d for user: %s", template_size, users[i].name);
                return;
            }
        }
    }
    ESP_LOGW(TAG, "No user found with finger ID: %d to update template", finger_id);
}

// Find user by finger ID using global access level
bool find_user_by_finger_id(uint16_t finger_id, user_data_t *result) {
    ESP_LOGI("FINGERPRINT", "Searching for user with finger ID: %d for door %d", finger_id, target_door_id);

    // Check users
    for (uint32_t i = 0; i < user_count; i++) {
        if (users[i].finger_id == finger_id) {
            if (result != NULL) {
                memcpy(result, &users[i], sizeof(user_data_t));
            }
            ESP_LOGI("FINGERPRINT", "User found with finger ID %d: %s, Access level %d", 
                     finger_id, users[i].name, users[i].access_level);
            return true;
        }
    }

    ESP_LOGI("FINGERPRINT", "No user found with finger ID %d", finger_id);
    return false;
}


void add_filter_to_screen3(void) {
    // Find the controls container (or create if needed)
    lv_obj_t *controls_container = NULL;
    
    // Search for existing controls container in Screen3
    for (uint32_t i = 0; i < lv_obj_get_child_count(ui_Screen3); i++) {
        lv_obj_t *child = lv_obj_get_child(ui_Screen3, i);
        if (lv_obj_get_height(child) == 120) { // Controls container height
            controls_container = child;
            break;
        }
    }
    
    if (controls_container == NULL) {
        ESP_LOGE("FILTER", "Controls container not found");
        return;
    }
    
    // Add filter label
    lv_obj_t *filter_label = lv_label_create(controls_container);
    lv_label_set_text(filter_label, "Filter:");
    lv_obj_set_style_text_font(filter_label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(filter_label, lv_color_hex(0x6B7280), 0);
    lv_obj_align(filter_label, LV_ALIGN_TOP_LEFT, 0, 85);
    
    // Add filter dropdown
    filter_dropdown = lv_dropdown_create(controls_container);
    lv_obj_set_size(filter_dropdown, 150, 50);
    lv_obj_align(filter_dropdown, LV_ALIGN_TOP_LEFT, 50, 80);
    lv_dropdown_set_options(filter_dropdown, filter_options);
    lv_dropdown_set_selected(filter_dropdown, FILTER_ALL);
    lv_obj_set_style_bg_color(filter_dropdown, lv_color_hex(0xF9FAFB), 0);
    lv_obj_set_style_border_width(filter_dropdown, 1, 0);
    lv_obj_set_style_border_color(filter_dropdown, lv_color_hex(0xD1D5DB), 0);
    lv_obj_set_style_radius(filter_dropdown, 6, 0);
    lv_obj_set_style_text_font(filter_dropdown, &lv_font_montserrat_12, 0);
    
    // Connect event handler
    lv_obj_add_event_cb(filter_dropdown, filter_changed_handler, LV_EVENT_VALUE_CHANGED, NULL);
    
    // Add filter statistics
    lv_obj_t *filter_stats = lv_label_create(controls_container);
    lv_label_set_text(filter_stats, "");
    lv_obj_set_style_text_font(filter_stats, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(filter_stats, lv_color_hex(0x6B7280), 0);
    lv_obj_align(filter_stats, LV_ALIGN_TOP_RIGHT, -10, 85);
    
    update_filter_statistics();
    
    ESP_LOGI("FILTER", "Filter dropdown added to Screen3");
}

// Filter change handler
void filter_changed_handler(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
    
    // Get the dropdown from the event target instead of global variable
    lv_obj_t *dropdown = lv_event_get_target(e);
    if (dropdown == NULL) {
        ESP_LOGE("FILTER", "Dropdown is NULL");
        return;
    }
    
    current_filter = (user_filter_type_t)lv_dropdown_get_selected(dropdown);
    
    const char* filter_names[] = {"All Users", "Enrolled Users", "Not Enrolled Users"};
    ESP_LOGI("FILTER", "Filter changed to: %s", filter_names[current_filter]);
    
    apply_user_filter();
    update_filter_statistics();
}
// Apply current filter to user list
void apply_user_filter(void) {
    ESP_LOGI("FILTER", "Applying filter: %d", current_filter);
    
    if (ui_TabView1 == NULL) {
        ESP_LOGE("FILTER", "TabView1 is NULL");
        return;
    }
    
    currently_selected_card = NULL;
    selected_user_index = -1;
    
    lv_obj_t *tab_content = lv_tabview_get_content(ui_TabView1);
    if (tab_content == NULL) {
        lv_obj_t *user_tab = lv_tabview_add_tab(ui_TabView1, "Users");
        tab_content = user_tab;
    } else {
        lv_obj_clean(tab_content);
    }
    
    // Create container
    user_list_container = lv_obj_create(tab_content);
    lv_obj_set_size(user_list_container, 540, 550);
    lv_obj_center(user_list_container);
    lv_obj_set_style_bg_opa(user_list_container, 0, 0);
    lv_obj_set_style_border_width(user_list_container, 0, 0);
    lv_obj_set_style_pad_all(user_list_container, 5, 0);
    
    // Filter and display users
    uint32_t card_index = 0;
    uint32_t filtered_count = 0;
    
    for (uint32_t i = 0; i < user_count; i++) {
        bool include_user = false;
        
        switch (current_filter) {
            case FILTER_ALL:
                include_user = true;
                break;
                
            case FILTER_ENROLLED:
                include_user = (users[i].template_size > 0);
                break;
                
            case FILTER_NOT_ENROLLED:
                include_user = (users[i].template_size == 0);
                break;
        }
        
        if (include_user) {
            create_simple_user_card(user_list_container, &users[i], card_index);
            card_index++;
            filtered_count++;
        }
    }
    
    // Show "no results" if empty
    if (filtered_count == 0) {
        lv_obj_t *no_results = lv_label_create(user_list_container);
        const char* no_results_text[] = {
            "No users found",
            "No enrolled users found",
            "No users without fingerprints found"
        };
        lv_label_set_text(no_results, no_results_text[current_filter]);
        lv_obj_set_style_text_font(no_results, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(no_results, lv_color_hex(0x6B7280), 0);
        lv_obj_center(no_results);
    }
    
    ESP_LOGI("FILTER", "Filter applied - showing %d of %d users", filtered_count, user_count);
}



void show_fingerprint_saved_popup(void* data)
{
    if (current_popup != NULL) {
        lv_obj_delete(current_popup);
        current_popup = NULL;
    }

    // Create popup container
    current_popup = lv_obj_create(lv_screen_active());
    lv_obj_set_size(current_popup, 300, 200);
    lv_obj_set_align(current_popup, LV_ALIGN_CENTER);
    lv_obj_set_style_bg_color(current_popup, lv_color_hex(0x2E7D32), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(current_popup, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(current_popup, 15, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(current_popup, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(current_popup, 80, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Success icon (checkmark)
    lv_obj_t *icon = lv_label_create(current_popup);
    lv_label_set_text(icon, LV_SYMBOL_OK);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_48, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(icon, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(icon, LV_ALIGN_CENTER);
    lv_obj_set_y(icon, -30);

    // Success message
    lv_obj_t *label = lv_label_create(current_popup);
    lv_label_set_text(label, "Fingerprint saved\nsuccessfully!");
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_16, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(label, LV_ALIGN_CENTER);
    lv_obj_set_y(label, 20);

    // Auto-close timer (3 seconds)
    lv_timer_t *timer = lv_timer_create(close_popup_timer_cb, 3000, NULL);
    lv_timer_set_repeat_count(timer, 1);
}

void show_duplicate_found_popup(void* data)
{
    if (current_popup != NULL) {
        lv_obj_delete(current_popup);
        current_popup = NULL;
    }

    // Create popup container
    current_popup = lv_obj_create(lv_screen_active());
    lv_obj_set_size(current_popup, 300, 200);
    lv_obj_set_align(current_popup, LV_ALIGN_CENTER);
    lv_obj_set_style_bg_color(current_popup, lv_color_hex(0xD32F2F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(current_popup, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(current_popup, 15, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(current_popup, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(current_popup, 80, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Warning icon
    lv_obj_t *icon = lv_label_create(current_popup);
    lv_label_set_text(icon, LV_SYMBOL_WARNING);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_48, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(icon, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(icon, LV_ALIGN_CENTER);
    lv_obj_set_y(icon, -30);

    // Error message
    lv_obj_t *label = lv_label_create(current_popup);
    lv_label_set_text(label, "Duplicate found!\nFingerprint already\nexists in database");
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(label, LV_ALIGN_CENTER);
    lv_obj_set_y(label, 20);

    // Auto-close timer and exit page (2 seconds)
    lv_timer_t *timer = lv_timer_create(close_popup_and_exit_timer_cb, 2000, NULL);
    lv_timer_set_repeat_count(timer, 1);
}

// Timer callback for normal popup close
// void close_popup_timer_cb(lv_timer_t *timer)
// {
//     if (current_popup != NULL) {
//         lv_obj_delete(current_popup);
//         current_popup = NULL;
//     }
//     lv_timer_delete(timer);
// }

// Timer callback for duplicate popup - closes popup and exits page
void close_popup_and_exit_timer_cb(lv_timer_t *timer)
{
    if (current_popup != NULL) {
        lv_obj_delete(current_popup);
        current_popup = NULL;
    }
    
    // Exit to main screen or previous screen
    lv_screen_load_anim(ui_Screen3, LV_SCR_LOAD_ANIM_FADE_IN, 300, 0, false);
    
    lv_timer_delete(timer);
}
// Update filter statistics
void update_filter_statistics(void) {
    uint32_t enrolled_count = 0;
    uint32_t not_enrolled_count = 0;
    
    // Count users by enrollment status
    for (uint32_t i = 0; i < user_count; i++) {
        if (users[i].template_size > 0) {
            enrolled_count++;
        } else {
            not_enrolled_count++;
        }
    }
    
    // Find stats label and update
    if (filter_dropdown != NULL) {
        lv_obj_t *parent = lv_obj_get_parent(filter_dropdown);
        
        // Find the stats label (last child with specific alignment)
        for (int i = lv_obj_get_child_count(parent) - 1; i >= 0; i--) {
            lv_obj_t *child = lv_obj_get_child(parent, i);
            if (lv_obj_check_type(child, &lv_label_class)) {
                // Check if it's our stats label (positioned on right)
                lv_align_t align = lv_obj_get_style_align(child, 0);
                if (align == LV_ALIGN_TOP_RIGHT) {
                    lv_label_set_text_fmt(child, "✓%d ⚠%d", enrolled_count, not_enrolled_count);
                    break;
                }
            }
        }
    }
    
    // Update header user count with filter info
    const char* filter_names[] = {"All", "Enrolled", "Missing FP"};
    uint32_t display_count = 0;
    
    switch (current_filter) {
        case FILTER_ALL:
            display_count = user_count;
            break;
        case FILTER_ENROLLED:
            display_count = enrolled_count;
            break;
        case FILTER_NOT_ENROLLED:
            display_count = not_enrolled_count;
            break;
    }
    
    ESP_LOGI("FILTER", "Stats updated - Total: %d, Enrolled: %d, Not Enrolled: %d, Filtered(%s): %d", 
             (int)user_count, (int)enrolled_count, (int)not_enrolled_count, filter_names[current_filter], (int)display_count);
}
void init_user_input_screen(void)
{
    ESP_LOGI(TAG, "Initializing user input screen");
    
    // The screen should already be initialized by ui_init()
    // We just need to ensure event handlers are connected
    
    // Connect event handlers if not already connected
    if (ui_Button9 != NULL) {
        // Remove any existing callbacks to avoid duplicates
        lv_obj_remove_event_cb(ui_Button9, NULL);
        // Add the event callback
        lv_obj_add_event_cb(ui_Button9, ui_event_Button9, LV_EVENT_CLICKED, NULL);
        ESP_LOGI(TAG, "Connected Button9 (Confirm) event handler");
    } else {
        ESP_LOGE(TAG, "ui_Button9 is NULL - cannot connect event handler");
    }
    
    if (ui_Button7 != NULL) {
        lv_obj_remove_event_cb(ui_Button7, NULL);
        lv_obj_add_event_cb(ui_Button7, ui_event_Button7, LV_EVENT_CLICKED, NULL);
        ESP_LOGI(TAG, "Connected Button7 (OK) event handler");
    }
    
    // if (ui_Button8 != NULL) {
    //     lv_obj_remove_event_cb(ui_Button8, NULL);
    //     lv_obj_add_event_cb(ui_Button8, ui_event_Button8, LV_EVENT_CLICKED, NULL);
    //     ESP_LOGI(TAG, "Connected Button8 (Cancel) event handler");
    // }
    
    // Connect Screen 6 reset handler on load start
    if (ui_Screen6 != NULL) {
        lv_obj_add_event_cb(ui_Screen6, ui_event_Screen6_load_start, LV_EVENT_SCREEN_LOAD_START, NULL);
        ESP_LOGI(TAG, "Connected Screen6 load start event handler");
    } else {
        ESP_LOGE(TAG, "ui_Screen6 is NULL - cannot connect event handler");
    }
    
    ESP_LOGI(TAG, "User input screen initialization complete");
}

// Load users from NVS
//   void load_users_from_nvs(void)
// {
//     size_t length = sizeof(uint32_t);
//     esp_err_t ret = nvs_get_blob(user_nvs_handle, "user_count", &user_count, &length);
    
//     if (ret != ESP_OK) {
//         ESP_LOGI(TAG, "No users found in NVS");
//         user_count = 0;
//         return;
//     }
    
//     // Load user data
//     char key[16];
//     for (uint32_t i = 0; i < user_count && i < MAX_USERS; i++) {
//         sprintf(key, "user_%d", i);
//         length = sizeof(user_data_t);
//         ret = nvs_get_blob(user_nvs_handle, key, &users[i], &length);
//         if (ret != ESP_OK) {
//             ESP_LOGE(TAG, "Error loading user %d", i);
//         }
//     }
    
//     ESP_LOGI(TAG, "Loaded %d users from NVS", user_count);
// }
void save_users_to_nvs(void) {
    save_users_to_spiffs();
}
// Save users to NVS


// Add new user
// Helper function to find existing user by ID
  int find_user_by_id(const char *user_id) {
    // extern user_data_t users[];  // Use your actual user array type
    // extern uint16_t user_count;   // Use your actual user count variable
    
    for (uint16_t i = 0; i < user_count; i++) {
        if (strcmp(users[i].user_id, user_id) == 0) {
            return i; // Return index of found user
        }
    }
    return -1; // User not found
}

// Enhanced add_new_user function with duplicate checking
// Enhanced add_new_user function with duplicate checking
void add_new_user(const char *user_id, const char *name, const char *rfid, uint8_t gender, uint8_t access_level) {
    if (!user_id || !name) {
        ESP_LOGE(TAG, "Invalid user data provided");
        return;
    }
    
    ESP_LOGI(TAG, "=== ADD USER DEBUG START ===");
    ESP_LOGI(TAG, "users pointer: %p, user_count: %d, max_allocated: %d", 
             (void*)users, user_count, max_users_allocated);
    
    // Ensure users array is allocated FIRST
    if (users == NULL) {
        ESP_LOGW(TAG, "Users array is NULL, initializing...");
        if (ensure_user_capacity(1) != ESP_OK) {
            ESP_LOGE(TAG, "Failed to initialize users array");
            return;
        }
    }
    
    // Double-check allocation
    if (users == NULL) {
        ESP_LOGE(TAG, "Users array is still NULL after allocation attempt");
        return;
    }
    
    // Check for existing user first
    int existing_user_index = find_user_by_id(user_id);
    
    if (existing_user_index >= 0) {
        // User exists, update existing entry
        ESP_LOGI(TAG, "User %s already exists at index %d, updating...", user_id, existing_user_index);
        
        // Validate array bounds
        if (existing_user_index >= user_count || existing_user_index >= max_users_allocated) {
            ESP_LOGE(TAG, "Invalid existing user index: %d (count: %d, max: %d)", 
                     existing_user_index, user_count, max_users_allocated);
            return;
        }
        
        // Update existing user data
        strncpy(users[existing_user_index].name, name, sizeof(users[existing_user_index].name) - 1);
        users[existing_user_index].name[sizeof(users[existing_user_index].name) - 1] = '\0';
        
        strncpy(users[existing_user_index].rfid, rfid ? rfid : "", sizeof(users[existing_user_index].rfid) - 1);
        users[existing_user_index].rfid[sizeof(users[existing_user_index].rfid) - 1] = '\0';
        
        users[existing_user_index].gender = gender;
        users[existing_user_index].access_level = access_level;
        
        // Update timestamp
        time_t now;
        time(&now);
        users[existing_user_index].last_change_time = now;
        
        // Update template if new template data is available
        if (template_size > 0 && template_size <= sizeof(users[user_count].template_data))  {
            users[existing_user_index].template_size = template_size;
            memcpy(users[existing_user_index].template_data, template_data, template_size);
            
            ESP_LOGI(TAG, "Updated user template: %s (%d bytes, finger ID: %d, access level: %d)",
                     name, template_size, users[existing_user_index].finger_id, access_level);
        } else {
            ESP_LOGW(TAG, "No valid template data for update (size: %d, data: %p)", 
                     template_size, (void*)template_data);
        }
        
        ESP_LOGI(TAG, "About to save updated user data...");
        save_users_to_spiffs();
        update_user_list_item(user_id, now);
        update_user_list_display();
        
        ESP_LOGI(TAG, "Updated existing user: %s (finger ID: %d)", name, users[existing_user_index].finger_id);
        return;
    }
    
    // User doesn't exist, add new user
    ESP_LOGI(TAG, "Adding new user: %s (current count: %d)", user_id, user_count);
    
    // Ensure we have capacity for one more user
    if (ensure_user_capacity(user_count + 1) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to allocate memory for new user (current: %d)", user_count);
        return;
    }
    
    // Validate allocation again after ensure_user_capacity
    if (users == NULL || user_count >= max_users_allocated) {
        ESP_LOGE(TAG, "Invalid state after capacity check: users=%p, count=%d, max=%d", 
                 (void*)users, user_count, max_users_allocated);
        return;
    }
    
    uint16_t finger_id = generate_unique_finger_id();
    if (finger_id == 0) {
        ESP_LOGE(TAG, "Failed to generate valid fingerprint ID");
        return;
    }
    
    ESP_LOGI(TAG, "Generated finger ID: %d for user: %s", finger_id, user_id);
    
    // Get current timestamp
    time_t now;
    time(&now);
    
    // Clear the new user slot first
    memset(&users[user_count], 0, sizeof(user_data_t));
    
    // Add new user data with bounds checking
    strncpy(users[user_count].user_id, user_id, sizeof(users[user_count].user_id) - 1);
    users[user_count].user_id[sizeof(users[user_count].user_id) - 1] = '\0';
    
    strncpy(users[user_count].name, name, sizeof(users[user_count].name) - 1);
    users[user_count].name[sizeof(users[user_count].name) - 1] = '\0';
    
    strncpy(users[user_count].rfid, rfid ? rfid : "", sizeof(users[user_count].rfid) - 1);
    users[user_count].rfid[sizeof(users[user_count].rfid) - 1] = '\0';
    
    users[user_count].gender = gender;
    users[user_count].finger_id = finger_id;
    users[user_count].last_change_time = now;
    users[user_count].access_level = access_level;
    
    // Add template data if available
    if (template_size > 0 && template_size <= sizeof(users[user_count].template_data))  {
        users[user_count].template_size = template_size;
        memcpy(users[user_count].template_data, template_data, template_size);
        ESP_LOGI(TAG, "Added finger template (%d bytes) for new user %s", template_size, user_id);
    } else {
        users[user_count].template_size = 0;
        ESP_LOGI(TAG, "No finger template data for new user %s (size: %d, data: %p)", 
                 user_id, template_size, (void*)template_data);
    }
    
    // Validate the new user data before incrementing count
    ESP_LOGI(TAG, "New user data: ID='%s', Name='%s', FingerID=%d, TemplateSize=%d", 
             users[user_count].user_id, users[user_count].name, 
             users[user_count].finger_id, users[user_count].template_size);
    
    user_count++;
    ESP_LOGI(TAG, "Incremented user_count to: %d", user_count);
    
    ESP_LOGI(TAG, "About to save new user data to SPIFFS...");
    save_users_to_spiffs();
    
    // Update user list and display
    update_user_list_item(user_id, now);
    update_user_count_display();
    update_user_list_display();
    
    ESP_LOGI(TAG, "Added new user: %s with fingerprint ID: %d and access level: %d (total users: %d/%d)",
             name, finger_id, access_level, user_count, max_users_allocated);
    ESP_LOGI(TAG, "=== ADD USER DEBUG END ===");
}

// Optional: Function to check if user exists
bool user_exists(const char *user_id) {
    return find_user_by_id(user_id) >= 0;
}

// Optional: Function to remove user by ID  
bool remove_user_by_id(const char *user_id) {
    int index = find_user_by_id(user_id);
    if (index < 0) {
        ESP_LOGW(TAG, "User %s not found for removal", user_id);
        return false;
    }
    
    ESP_LOGI(TAG, "Removing user %s (finger ID: %d)", users[index].name, users[index].finger_id);
    
    // Shift all users after this index down by one
    for (uint32_t i = index; i < user_count - 1; i++) {
        memcpy(&users[i], &users[i + 1], sizeof(user_data_t));
    }
    
    user_count--;
    
    // Clear the last entry
    memset(&users[user_count], 0, sizeof(user_data_t));
    
    // Save updated data
    save_users_to_spiffs();
    update_user_count_display();
    update_user_list_display();
    
    ESP_LOGI(TAG, "User %s removed successfully (remaining users: %d/%d)", 
             user_id, user_count, max_users_allocated);
    return true;
}
void get_user_memory_stats(uint32_t *used_kb, uint32_t *allocated_kb, uint32_t *users_count) {
    if (used_kb) *used_kb = (user_count * sizeof(user_data_t)) / 1024;
    if (allocated_kb) *allocated_kb = (max_users_allocated * sizeof(user_data_t)) / 1024;
    if (users_count) *users_count = user_count;
}

esp_err_t get_user_template(uint16_t finger_id, uint8_t **template_out, uint16_t *size_out) {
    for (uint32_t i = 0; i < user_count; i++) {
        if (users[i].finger_id == finger_id && users[i].template_size > 0) {
            *template_out = users[i].template_data;
            *size_out = users[i].template_size;
            ESP_LOGI(TAG, "Found template for finger ID %d: %d bytes", finger_id, users[i].template_size);
            return ESP_OK;
        }
    }
    ESP_LOGW(TAG, "No template found for finger ID: %d", finger_id);
    return ESP_FAIL;
}

// Modified enrollment completion callback
void enrollment_completed_callback(uint16_t finger_id) {
    ESP_LOGI("ENROLLMENT", "Enrollment completed for finger ID: %d", finger_id);
    
    // Store and upload template (your existing function)
    if (store_and_upload_template(finger_id) == ESP_OK) {
        ESP_LOGI("ENROLLMENT", "Template stored and uploaded successfully");
        
        // Find the user with this finger_id and update their template
        for (uint32_t i = 0; i < user_count; i++) {
            if (users[i].finger_id == finger_id) {
                if (template_size > 0 && template_size <= sizeof(users[i].template_data)) {
                    users[i].template_size = template_size;
                    memcpy(users[i].template_data, template_data, template_size);
                    save_users_to_spiffs();  // Save updated data
                    //  flow_add_fingerprint_log(&users[i], template_data, template_size);
           
                    ESP_LOGI("ENROLLMENT", "Updated template for user: %s", users[i].name);
            //  update_user_data_timestamp(user_id);
                }
                break;
            }
        }
    } else {
        ESP_LOGE("ENROLLMENT", "Failed to store template for finger ID: %d", finger_id);
    }
}
// Create user list table in TabView
//   void create_user_list_table(lv_obj_t *parent)
// {
//     // Create table
//     user_list_table = lv_table_create(parent);
//     lv_obj_set_size(user_list_table, 557, 392);
//     lv_obj_center(user_list_table);
    
//     // Set column count and headers
//     lv_table_set_col_cnt(user_list_table, 4);
//     lv_table_set_cell_value(user_list_table, 0, 0, "User ID");
//     lv_table_set_cell_value(user_list_table, 0, 1, "Name");
//     lv_table_set_cell_value(user_list_table, 0, 2, "RFID");
//     lv_table_set_cell_value(user_list_table, 0, 3, "Gender");
    
//     // Set column widths
//     lv_table_set_col_width(user_list_table, 0, 80);   // User ID
//     lv_table_set_col_width(user_list_table, 1, 180);  // Name
//     lv_table_set_col_width(user_list_table, 2, 160);  // RFID
//     lv_table_set_col_width(user_list_table, 3, 100);  // Gender
    
//     // Update with existing data
//     update_user_list_display();
// }
void user_card_clicked_simple(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    lv_obj_t *card = lv_event_get_target(e);
    uint16_t finger_id = (uint16_t)(uintptr_t)lv_obj_get_user_data(card);
    
    // Find user by finger_id
    int found_index = -1;
    for (uint32_t i = 0; i < user_count; i++) {
        if (users[i].finger_id == finger_id) {
            found_index = i;
            break;
        }
    }
    
    if (found_index == -1) return;
    
    // Update selection
    selected_user_index = found_index;
    if (currently_selected_card != NULL) {
        lv_obj_set_style_border_color(currently_selected_card, lv_color_hex(0xE5E7EB), 0);
    }
    currently_selected_card = card;
    lv_obj_set_style_border_color(card, lv_color_hex(0x3B82F6), 0);
    
    // Show user details popup
    show_user_details_popup(&users[found_index]);
}
void show_user_details_popup(user_data_t *user) {
    // Close existing popup
    if (user_details_popup != NULL) {
        lv_obj_delete(user_details_popup);
        user_details_popup = NULL;
    }

    // Create modal background
    lv_obj_t *modal_bg = lv_obj_create(ui_Screen3);
    lv_obj_set_size(modal_bg, 240, 320);
    lv_obj_set_style_bg_color(modal_bg, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(modal_bg, LV_OPA_60, 0);
    lv_obj_center(modal_bg);

    // Popup container
    user_details_popup = lv_obj_create(modal_bg);
    lv_obj_set_scrollbar_mode(user_details_popup, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(user_details_popup, 200, 240);
    lv_obj_center(user_details_popup);
    lv_obj_set_style_radius(user_details_popup, 8, 0);
    lv_obj_set_style_bg_color(user_details_popup, lv_color_white(), 0);
    lv_obj_set_style_border_width(user_details_popup, 0, 0);
    lv_obj_set_style_pad_all(user_details_popup, 15, 0);

    // Header
    lv_obj_t *header = lv_label_create(user_details_popup);
    lv_label_set_text(header, user->name);
    lv_obj_set_style_text_font(header, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(header, lv_color_hex(0x1F2937), 0);
    lv_obj_set_pos(header, 0, 0);

    int y_pos = 30;

    // User details
    lv_obj_t *name_detail = lv_label_create(user_details_popup);
    lv_label_set_text_fmt(name_detail, "Name: %s", user->name);
    lv_obj_set_style_text_font(name_detail, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(name_detail, lv_color_hex(0x374151), 0);
    lv_obj_set_pos(name_detail, 0, y_pos);
    y_pos += 25;

    lv_obj_t *rfid_detail = lv_label_create(user_details_popup);
    lv_label_set_text_fmt(rfid_detail, "RFID: %s", strlen(user->rfid) > 0 ? user->rfid : "N/A");
    lv_obj_set_style_text_font(rfid_detail, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(rfid_detail, lv_color_hex(0x374151), 0);
    lv_obj_set_pos(rfid_detail, 0, y_pos);
    y_pos += 25;

    lv_obj_t *userid_detail = lv_label_create(user_details_popup);
    lv_label_set_text_fmt(userid_detail, "User ID: %s", user->user_id);
    lv_obj_set_style_text_font(userid_detail, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(userid_detail, lv_color_hex(0x374151), 0);
    lv_obj_set_pos(userid_detail, 0, y_pos);
    y_pos += 25;

    lv_obj_t *finger_detail = lv_label_create(user_details_popup);
    lv_label_set_text_fmt(finger_detail, "Finger ID: %s", 
        user->template_size > 0 ? "Enrolled" : "Not enrolled");
    lv_obj_set_style_text_font(finger_detail, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(finger_detail, lv_color_hex(0x374151), 0);
    lv_obj_set_pos(finger_detail, 0, y_pos);
    y_pos += 35;

    // Action buttons based on enrollment status
    if (user->template_size == 0) {
        // Not enrolled - show Enroll and Scan buttons
        lv_obj_t *enroll_btn = lv_button_create(user_details_popup);
        lv_obj_set_size(enroll_btn, 80, 30);
        lv_obj_set_pos(enroll_btn, 0, y_pos);
        lv_obj_set_style_bg_color(enroll_btn, lv_color_hex(0x10B981), 0);
        lv_obj_set_style_radius(enroll_btn, 4, 0);
        lv_obj_set_style_border_width(enroll_btn, 0, 0);

        lv_obj_t *enroll_label = lv_label_create(enroll_btn);
        lv_label_set_text(enroll_label, "Enroll Finger");
        lv_obj_set_style_text_font(enroll_label, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(enroll_label, lv_color_white(), 0);
        lv_obj_center(enroll_label);
        lv_obj_add_event_cb(enroll_btn, add_finger_handler, LV_EVENT_CLICKED, user);

        lv_obj_t *scan_btn = lv_button_create(user_details_popup);
        lv_obj_set_size(scan_btn, 80, 30);
        lv_obj_set_pos(scan_btn, 90, y_pos);
        lv_obj_set_style_bg_color(scan_btn, lv_color_hex(0x3B82F6), 0);
        lv_obj_set_style_radius(scan_btn, 4, 0);
        lv_obj_set_style_border_width(scan_btn, 0, 0);

        lv_obj_t *scan_label = lv_label_create(scan_btn);
        lv_label_set_text(scan_label, "Scan RFID");
        lv_obj_set_style_text_font(scan_label, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(scan_label, lv_color_white(), 0);
        lv_obj_center(scan_label);
        lv_obj_add_event_cb(scan_btn, scan_rfid_handler, LV_EVENT_CLICKED, user);
    } else {
        // Enrolled - show Scan and Delete buttons
        lv_obj_t *scan_btn = lv_button_create(user_details_popup);
        lv_obj_set_size(scan_btn, 80, 30);
        lv_obj_set_pos(scan_btn, 0, y_pos);
        lv_obj_set_style_bg_color(scan_btn, lv_color_hex(0x3B82F6), 0);
        lv_obj_set_style_radius(scan_btn, 4, 0);
        lv_obj_set_style_border_width(scan_btn, 0, 0);

        lv_obj_t *scan_label = lv_label_create(scan_btn);
        lv_label_set_text(scan_label, "Scan RFID");
        lv_obj_set_style_text_font(scan_label, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(scan_label, lv_color_white(), 0);
        lv_obj_center(scan_label);
        lv_obj_add_event_cb(scan_btn, scan_rfid_handler, LV_EVENT_CLICKED, user);

        lv_obj_t *delete_btn = lv_button_create(user_details_popup);
        lv_obj_set_size(delete_btn, 80, 30);
        lv_obj_set_pos(delete_btn, 90, y_pos);
        lv_obj_set_style_bg_color(delete_btn, lv_color_hex(0xEF4444), 0);
        lv_obj_set_style_radius(delete_btn, 4, 0);
        lv_obj_set_style_border_width(delete_btn, 0, 0);

        lv_obj_t *delete_label = lv_label_create(delete_btn);
        lv_label_set_text(delete_label, "Delete Finger");
        lv_obj_set_style_text_font(delete_label, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(delete_label, lv_color_white(), 0);
        lv_obj_center(delete_label);
        lv_obj_add_event_cb(delete_btn, delete_finger_handler, LV_EVENT_CLICKED, user);
    }

    // Close button
    lv_obj_t *close_btn = lv_button_create(user_details_popup);
    lv_obj_set_size(close_btn, 60, 25);
    lv_obj_set_pos(close_btn, 120, 200);
    lv_obj_set_style_bg_color(close_btn, lv_color_hex(0x6B7280), 0);
    lv_obj_set_style_radius(close_btn, 4, 0);
    lv_obj_set_style_border_width(close_btn, 0, 0);

    lv_obj_t *close_label = lv_label_create(close_btn);
    lv_label_set_text(close_label, "Close");
    lv_obj_set_style_text_font(close_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(close_label, lv_color_white(), 0);
    lv_obj_center(close_label);
    lv_obj_add_event_cb(close_btn, close_popup_handler, LV_EVENT_CLICKED, modal_bg);
}
void delete_finger_handler(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    user_data_t *user = (user_data_t*)lv_event_get_user_data(e);
    if (user == NULL) return;
    
    // Close user details popup
    if (user_details_popup != NULL) {
        lv_obj_delete(lv_obj_get_parent(user_details_popup));
        user_details_popup = NULL;
    }
    
    // Create confirmation popup
    lv_obj_t *modal = lv_obj_create(ui_Screen3);
    lv_obj_set_size(modal, 240, 320);
    lv_obj_set_style_bg_color(modal, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(modal, LV_OPA_50, 0);
    lv_obj_center(modal);
    
    lv_obj_t *popup = lv_obj_create(modal);
    lv_obj_set_size(popup, 180, 120);
    lv_obj_center(popup);
    lv_obj_set_style_radius(popup, 8, 0);
    lv_obj_set_style_bg_color(popup, lv_color_white(), 0);
    
    // Warning icon
    lv_obj_t *icon = lv_label_create(popup);
    lv_label_set_text(icon, LV_SYMBOL_WARNING);
    lv_obj_set_style_text_color(icon, lv_color_hex(0xEF4444), 0);
    lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 8);
    
    // Text
    lv_obj_t *text = lv_label_create(popup);
    lv_label_set_text_fmt(text, "Delete fingerprint\nfor %s?", user->name);
    lv_obj_set_style_text_font(text, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_align(text, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(text, LV_ALIGN_CENTER, 0, -5);
    
    // Yes button
    lv_obj_t *yes_btn = lv_button_create(popup);
    lv_obj_set_size(yes_btn, 60, 25);
    lv_obj_align(yes_btn, LV_ALIGN_BOTTOM_LEFT, 15, -8);
    lv_obj_set_style_bg_color(yes_btn, lv_color_hex(0xEF4444), 0);
    
    lv_obj_t *yes_lbl = lv_label_create(yes_btn);
    lv_label_set_text(yes_lbl, "Delete");
    lv_obj_set_style_text_font(yes_lbl, &lv_font_montserrat_10, 0);
    lv_obj_center(yes_lbl);
    
    // No button
    lv_obj_t *no_btn = lv_button_create(popup);
    lv_obj_set_size(no_btn, 60, 25);
    lv_obj_align(no_btn, LV_ALIGN_BOTTOM_RIGHT, -15, -8);
    lv_obj_set_style_bg_color(no_btn, lv_color_hex(0x6B7280), 0);
    
    lv_obj_t *no_lbl = lv_label_create(no_btn);
    lv_label_set_text(no_lbl, "Cancel");
    lv_obj_set_style_text_font(no_lbl, &lv_font_montserrat_10, 0);
    lv_obj_center(no_lbl);
    
    // Event handlers
    lv_obj_set_user_data(yes_btn, user);
    lv_obj_add_event_cb(yes_btn, delete_confirmed, LV_EVENT_CLICKED, modal);
    lv_obj_add_event_cb(no_btn, delete_cancelled, LV_EVENT_CLICKED, modal);
}

void delete_confirmed(lv_event_t *e) {
    user_data_t *user = (user_data_t*)lv_obj_get_user_data(lv_event_get_target(e));
    lv_obj_t *modal = (lv_obj_t*)lv_event_get_user_data(e);
    
    lv_obj_delete(modal);
    
    // Delete finger and clear template
    esp_err_t result = delete_finger(user->finger_id);
    
    if (result == ESP_OK) {
        user->template_size = 0;
        memset(user->template_data, 0, sizeof(user->template_data));
        save_users_to_spiffs();
        update_user_data_timestamp(user->user_id);
        apply_user_filter();
        show_message("Fingerprint deleted!");
    } else {
        show_message("Delete failed!");
    }
}

void delete_cancelled(lv_event_t *e) {
    lv_obj_t *modal = (lv_obj_t*)lv_event_get_user_data(e);
    lv_obj_delete(modal);
}
void create_simple_user_card(lv_obj_t *parent, user_data_t *user, uint32_t card_index) {
    if (parent == NULL || user == NULL) {
        ESP_LOGE("CARD", "Invalid parameters");
        return;
    }

    // SAFETY: Validate user data
    if (user->name[0] == '\0' || user->finger_id == 0) {
        ESP_LOGW("CARD", "Invalid user data");
        return;
    }

    // Create card
    lv_obj_t *user_card = lv_obj_create(parent);
    if (user_card == NULL) {
        ESP_LOGE("CARD", "Failed to create card");
        return;
    }
    lv_obj_clear_flag(user_card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(user_card, 220, 40); // Reduced size for 240x320
    lv_obj_align(user_card, LV_ALIGN_TOP_MID, 0, card_index * 48); // 48px spacing for touch
    lv_obj_set_style_bg_color(user_card, lv_color_hex(0xFAFBFC), 0);
    lv_obj_set_style_radius(user_card, 6, 0);
    lv_obj_set_style_border_width(user_card, 1, 0);
    lv_obj_set_style_border_color(user_card, lv_color_hex(0xE5E7EB), 0);

    // Make clickable
    lv_obj_add_flag(user_card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_user_data(user_card, (void*)(uintptr_t)user->finger_id);
    lv_obj_add_event_cb(user_card, user_card_clicked_simple, LV_EVENT_CLICKED, NULL);

    // Avatar
    lv_obj_t *avatar = lv_obj_create(user_card);
    if (avatar == NULL) return;
    lv_obj_set_size(avatar, 28, 28); // Smaller avatar
    lv_obj_align(avatar, LV_ALIGN_LEFT_MID, 8, 0);
    lv_obj_set_style_bg_color(avatar, lv_color_hex(0x3B82F6), 0);
    lv_obj_set_style_radius(avatar, 14, 0);
    lv_obj_set_style_border_width(avatar, 0, 0);

    // Avatar text
    lv_obj_t *avatar_text = lv_label_create(avatar);
    if (avatar_text != NULL && strlen(user->name) > 0) {
        char initial[2] = {user->name[0], '\0'};
        lv_label_set_text(avatar_text, initial);
        lv_obj_set_style_text_font(avatar_text, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(avatar_text, lv_color_white(), 0);
        lv_obj_center(avatar_text);
    }

    // User name
    lv_obj_t *user_name = lv_label_create(user_card);
    if (user_name != NULL) {
        lv_label_set_text(user_name, user->name);
        lv_obj_set_style_text_font(user_name, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(user_name, lv_color_hex(0x1F2937), 0);
        lv_obj_align(user_name, LV_ALIGN_LEFT_MID, 44, 0);
    }

    // Status icon
    if (user->template_size > 0) {
        lv_obj_t *check_icon = lv_label_create(user_card);
        if (check_icon != NULL) {
            lv_label_set_text(check_icon, LV_SYMBOL_OK);
            lv_obj_set_style_text_font(check_icon, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(check_icon, lv_color_hex(0x10B981), 0);
            lv_obj_align(check_icon, LV_ALIGN_RIGHT_MID, -8, 0);
        }
    } else {
        lv_obj_t *warn_icon = lv_label_create(user_card);
        if (warn_icon != NULL) {
            lv_label_set_text(warn_icon, LV_SYMBOL_WARNING);
            lv_obj_set_style_text_font(warn_icon, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(warn_icon, lv_color_hex(0xF59E0B), 0);
            lv_obj_align(warn_icon, LV_ALIGN_RIGHT_MID, -8, 0);
        }
    }
}

// Update user list display
void update_user_list_display(void) {
    if (ui_TabView1 == NULL) return;

    currently_selected_card = NULL;
    selected_user_index = -1;

    // Ensure the "Users" tab exists and get its content container
    lv_obj_t *tab_content = lv_tabview_get_content(ui_TabView1);
    if (tab_content == NULL || lv_obj_get_child_count(ui_TabView1) == 0) {
        tab_content = lv_tabview_add_tab(ui_TabView1, "Users");
    }
    lv_obj_clean(tab_content);

    // Create container that fits properly in the TabView (220x125 from layout)
   user_list_container = lv_obj_create(tab_content);
    lv_obj_set_size(user_list_container, 200, 100);      // Smaller to fit in TabView
    lv_obj_set_pos(user_list_container, 0, 0);           // Position at top of tab content
    lv_obj_set_style_bg_opa(user_list_container, 0, 0);
    lv_obj_set_style_border_width(user_list_container, 0, 0);
    lv_obj_set_style_pad_all(user_list_container, 2, 0);     // Minimal padding
    lv_obj_set_scroll_dir(user_list_container, LV_DIR_VER); // Enable vertical scrolling
    lv_obj_remove_flag(user_list_container, LV_OBJ_FLAG_SCROLLABLE); // Remove if causing issues
    lv_obj_add_flag(user_list_container, LV_OBJ_FLAG_SCROLLABLE);    // Re-add scrolling

    // Populate with user cards
    for (uint32_t i = 0; i < user_count; i++) {
        create_simple_user_card(user_list_container, &users[i], i);
    }

    update_user_count_display();
    ESP_LOGI("USER_LIST", "Updated user list with %d users", user_count);
}





    void close_popup_event_handler(lv_event_t *e)
{
    if (current_popup != NULL) {
        lv_obj_del(current_popup);
        current_popup = NULL;
    }
}

// Show authorized popup with user details
void show_authorized_popup(const user_data_t *user)
{
    // Delete any existing popup
    if (current_popup != NULL) {
        lv_obj_del(current_popup);
        current_popup = NULL;
    }
    
    // Create new popup - increased height for better spacing
    current_popup = lv_obj_create(lv_scr_act());
    lv_obj_set_scrollbar_mode(current_popup, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(current_popup, 200, 200);  // Increased height
    lv_obj_center(current_popup);
    lv_obj_set_style_bg_color(current_popup, lv_color_hex(0xF8F9FA), LV_PART_MAIN); // Light gray background
    lv_obj_set_style_border_width(current_popup, 0, LV_PART_MAIN); // No border for cleaner look
    lv_obj_set_style_radius(current_popup, 12, LV_PART_MAIN); // More rounded corners
    lv_obj_set_style_shadow_width(current_popup, 8, LV_PART_MAIN); // Subtle shadow
    lv_obj_set_style_shadow_color(current_popup, lv_color_hex(0x000000), LV_PART_MAIN);
    lv_obj_set_style_shadow_opa(current_popup, 80, LV_PART_MAIN);
    
    // Success icon at the top
    lv_obj_t *icon_label = lv_label_create(current_popup);
    lv_obj_set_style_text_font(icon_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(icon_label, lv_color_hex(0x28A745), 0); // Bootstrap success green
    lv_label_set_text(icon_label, LV_SYMBOL_OK);
    lv_obj_align(icon_label, LV_ALIGN_TOP_MID, 0, 15);
    
    // User name with emphasis
    lv_obj_t *name_label = lv_label_create(current_popup);
    lv_obj_set_style_text_font(name_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(name_label, lv_color_hex(0x212529), 0); // Dark text
    lv_label_set_text_fmt(name_label, "%s", user->name);
    lv_obj_align(name_label, LV_ALIGN_TOP_MID, 0, 50);
    lv_obj_set_width(name_label, 180);
    lv_obj_set_style_text_align(name_label, LV_TEXT_ALIGN_CENTER, 0);
    
    // Get current time
    time_t now;
    struct tm timeinfo;
    char time_str[20];
    time(&now);
    localtime_r(&now, &timeinfo);
    strftime(time_str, sizeof(time_str), "%H:%M:%S", &timeinfo);
    
    // Time display
    lv_obj_t *time_label = lv_label_create(current_popup);
    lv_obj_set_style_text_font(time_label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(time_label, lv_color_hex(0x6C757D), 0); // Muted gray
    lv_label_set_text_fmt(time_label, "%s", time_str);
    lv_obj_align(time_label, LV_ALIGN_TOP_MID, 0, 90);
    lv_obj_set_style_text_align(time_label, LV_TEXT_ALIGN_CENTER, 0);
    
    // Status text with background
    lv_obj_t *status_bg = lv_obj_create(current_popup);
    lv_obj_set_scrollbar_mode(status_bg, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(status_bg, 140, 30);
    lv_obj_align(status_bg, LV_ALIGN_BOTTOM_MID, 0, -25);
    lv_obj_set_style_bg_color(status_bg, lv_color_hex(0xD4EDDA), LV_PART_MAIN); // Light green background
    lv_obj_set_style_border_width(status_bg, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(status_bg, 8, LV_PART_MAIN);
    
    lv_obj_t *status_label = lv_label_create(status_bg);
    lv_obj_set_style_text_font(status_label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(status_label, lv_color_hex(0x155724), 0); // Dark green text
    lv_label_set_text(status_label, "AUTHORIZED");
    lv_obj_center(status_label);
    
    // Auto-close timer - 4 seconds for quick display
    lv_timer_t *close_timer = lv_timer_create(close_popup_timer_cb, 4000, NULL);
    lv_timer_set_repeat_count(close_timer, 1);
}
// Show unauthorized popup
void show_unauthorized_popup(void)
{
    // Delete any existing popup
    if (current_popup != NULL) {
        lv_obj_del(current_popup);
        current_popup = NULL;
    }
    
    // Create new popup - compact design matching authorized popup
    current_popup = lv_obj_create(lv_scr_act());
    lv_obj_set_size(current_popup, 200, 140);  // Smaller since no user name
    lv_obj_center(current_popup);
    lv_obj_set_style_bg_color(current_popup, lv_color_hex(0xFDF2F2), LV_PART_MAIN); // Light red background
    lv_obj_set_style_border_width(current_popup, 0, LV_PART_MAIN); // No border for clean look
    lv_obj_set_style_radius(current_popup, 12, LV_PART_MAIN); // Rounded corners
    lv_obj_set_style_shadow_width(current_popup, 8, LV_PART_MAIN); // Subtle shadow
    lv_obj_set_style_shadow_color(current_popup, lv_color_hex(0x000000), LV_PART_MAIN);
    lv_obj_set_style_shadow_opa(current_popup, 80, LV_PART_MAIN);
    
    // Warning icon at the top
    lv_obj_t *icon_label = lv_label_create(current_popup);
    lv_obj_set_style_text_font(icon_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(icon_label, lv_color_hex(0xDC3545), 0); // Bootstrap danger red
    lv_label_set_text(icon_label, LV_SYMBOL_WARNING);
    lv_obj_align(icon_label, LV_ALIGN_TOP_MID, 0, 15);
    
    // "ACCESS DENIED" text
    lv_obj_t *title_label = lv_label_create(current_popup);
    lv_obj_set_style_text_font(title_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(title_label, lv_color_hex(0x721C24), 0); // Dark red
    lv_label_set_text(title_label, "ACCESS DENIED");
    lv_obj_align(title_label, LV_ALIGN_TOP_MID, 0, 45);
    lv_obj_set_style_text_align(title_label, LV_TEXT_ALIGN_CENTER, 0);
    
    // Get current time
    time_t now;
    struct tm timeinfo;
    char time_str[20];
    time(&now);
    localtime_r(&now, &timeinfo);
    strftime(time_str, sizeof(time_str), "%H:%M:%S", &timeinfo);
    
    // Time display
    lv_obj_t *time_label = lv_label_create(current_popup);
    lv_obj_set_style_text_font(time_label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(time_label, lv_color_hex(0x6C757D), 0); // Muted gray
    lv_label_set_text_fmt(time_label, "%s", time_str);
    lv_obj_align(time_label, LV_ALIGN_TOP_MID, 0, 70);
    lv_obj_set_style_text_align(time_label, LV_TEXT_ALIGN_CENTER, 0);
    
    // Status background and text
    lv_obj_t *status_bg = lv_obj_create(current_popup);
    lv_obj_set_size(status_bg, 140, 30);
    lv_obj_align(status_bg, LV_ALIGN_BOTTOM_MID, 0, -15);
    lv_obj_set_style_bg_color(status_bg, lv_color_hex(0xF8D7DA), LV_PART_MAIN); // Light red background
    lv_obj_set_style_border_width(status_bg, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(status_bg, 8, LV_PART_MAIN);
    
    lv_obj_t *status_label = lv_label_create(status_bg);
    lv_obj_set_scrollbar_mode(status_label, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_text_font(status_label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(status_label, lv_color_hex(0x721C24), 0); // Dark red text
    lv_label_set_text(status_label, "UNAUTHORIZED");
    lv_obj_center(status_label);
    
    // Auto-close timer - 3 seconds for unauthorized (shorter than authorized)
    lv_timer_t *close_timer = lv_timer_create(close_popup_timer_cb, 3000, NULL);
    lv_timer_set_repeat_count(close_timer, 1);
}
void load_user_list_from_spiffs(void) {
    if (!spiffs_initialized) {
        ESP_LOGE(TAG, "SPIFFS not initialized");
        user_list_count = 0;
        return;
    }
    
    FILE *list_file = fopen("/spiffs/user_list.dat", "rb");
    if (list_file == NULL) {
        ESP_LOGI(TAG, "No user list file found");
        user_list_count = 0;
        return;
    }
    
    // Read count
    fread(&user_list_count, sizeof(uint32_t), 1, list_file);
    if (user_list_count > MAX_USERS) user_list_count = MAX_USERS;
    
    // Read list data
    fread(user_list, sizeof(user_list_item_t), user_list_count, list_file);
    fclose(list_file);
    
    ESP_LOGI(TAG, "Loaded %d user list items", user_list_count);
}

// Save user list to SPIFFS
void save_user_list_to_spiffs(void) {
    if (!spiffs_initialized) return;
    
    FILE *list_file = fopen("/spiffs/user_list.dat", "wb");
    if (list_file == NULL) {
        ESP_LOGE(TAG, "Failed to open user list file for writing");
        return;
    }
    
    fwrite(&user_list_count, sizeof(uint32_t), 1, list_file);
    fwrite(user_list, sizeof(user_list_item_t), user_list_count, list_file);
    fclose(list_file);
    
    ESP_LOGI(TAG, "Saved %d user list items", user_list_count);
}

// Compare user lists (for server sync)
bool user_lists_differ(user_list_item_t *server_list, uint32_t server_count) {
    if (server_count != user_list_count) return true;
    
    for (uint32_t i = 0; i < server_count; i++) {
        bool found = false;
        for (uint32_t j = 0; j < user_list_count; j++) {
            if (strcmp(server_list[i].user_id, user_list[j].user_id) == 0) {
                if (server_list[i].last_change_time != user_list[j].last_change_time) {
                    return true; // Different timestamp
                }
                found = true;
                break;
            }
        }
        if (!found) return true; // User not found locally
    }
    return false;
}

// Update user list item
void update_user_list_item(const char *user_id, time_t change_time) {
    // Find existing or add new
    for (uint32_t i = 0; i < user_list_count; i++) {
        if (strcmp(user_list[i].user_id, user_id) == 0) {
            user_list[i].last_change_time = change_time;
            save_user_list_to_spiffs();
            return;
        }
    }
    
    // Add new if space available
    if (user_list_count < MAX_USERS) {
        snprintf(user_list[user_list_count].user_id, 
                sizeof(user_list[user_list_count].user_id), 
                "%s", user_id);
        
        user_list[user_list_count].last_change_time = change_time;
        user_list_count++;
        save_user_list_to_spiffs();
    }
}
// Remove user from list
void remove_user_from_list(const char *user_id) {
    for (uint32_t i = 0; i < user_list_count; i++) {
        if (strcmp(user_list[i].user_id, user_id) == 0) {
            // Shift remaining items
            for (uint32_t j = i; j < user_list_count - 1; j++) {
                memcpy(&user_list[j], &user_list[j + 1], sizeof(user_list_item_t));
            }
            user_list_count--;
            save_user_list_to_spiffs();
            return;
        }
    }
}
void close_popup_handler(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    lv_obj_t *modal_bg = (lv_obj_t*)lv_event_get_user_data(e);
    lv_obj_delete(modal_bg);
    user_details_popup = NULL;
}
void add_finger_handler(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    user_data_t *user = (user_data_t*)lv_event_get_user_data(e);
    
    // Close popup
    if (user_details_popup != NULL) {
        lv_obj_delete(lv_obj_get_parent(user_details_popup));
        user_details_popup = NULL;
    }
    
    // Set current enrollment finger ID
    current_enrollment_finger_id = user->finger_id;
    enrollment_in_progress = true;
    
    // Navigate to enrollment screen
    lv_scr_load(ui_Screen6);
    
    // Start enrollment task
    xTaskCreate(fingerprint_enrollment_task, "enrollment_task", 4096, 
               (void*)(uintptr_t)user->finger_id, configMAX_PRIORITIES - 2, NULL);
    
    ESP_LOGI("ADD_FINGER", "Starting enrollment for existing user: %s (ID: %d)", 
             user->name, user->finger_id);
}
void print_user_list_items(void) {
    ESP_LOGI(TAG, "=== USER LIST ITEMS ===");
    ESP_LOGI(TAG, "Total user list items: %d", user_list_count);
    
    if (user_list_count == 0) {
        ESP_LOGI(TAG, "No user list items found");
        return;
    }
    
    for (uint32_t i = 0; i < user_list_count; i++) {
        // Convert timestamp to readable format
        struct tm timeinfo;
        char time_str[64];
        
        if (user_list[i].last_change_time > 0) {
            localtime_r(&user_list[i].last_change_time, &timeinfo);
            strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", &timeinfo);
        } else {
            strcpy(time_str, "Invalid/Not Set");
        }
        
        ESP_LOGI(TAG, "List Item %d:", i + 1);
        ESP_LOGI(TAG, "  User ID: %s", user_list[i].user_id);
        ESP_LOGI(TAG, "  Last Change: %s (Unix: %ld)", time_str, (long)user_list[i].last_change_time);
        ESP_LOGI(TAG, "---");
    }
}
// Event handler for confirm button
void handle_confirm_button(lv_event_t * e)
{
    // Get user input from UI elements
    const char *user_id = lv_textarea_get_text(ui_TextArea1);
    const char *name = lv_textarea_get_text(ui_TextArea2);
    uint8_t gender = lv_dropdown_get_selected(ui_Dropdown1);
    
    // Get current system access level, fallback to 1 if not initialized
    uint8_t access_level = 1;
    
    // Validate required fields
    if (strlen(user_id) == 0 || strlen(name) == 0) {
        ESP_LOGE(TAG, "User ID and Name are required");
        // You can show an error message here
        return;
    }
    
    // Add the user (pass NULL or empty string for RFID if the function still expects it)
    add_new_user(user_id, name, "", gender, access_level);
    
    // Clear input fields
    lv_textarea_set_text(ui_TextArea1, "");
    lv_textarea_set_text(ui_TextArea2, "");
    lv_dropdown_set_selected(ui_Dropdown1, 0);
    
    // Hide the confirmation panel
    lv_obj_add_flag(ui_Panel1, LV_OBJ_FLAG_HIDDEN);
    
    // Navigate to the user list screen
    lv_scr_load(ui_Screen4);
}

// Event handler for navigating to user list from main screen
void navigate_to_user_list(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_CLICKED) {
        lv_scr_load(ui_Screen3);
    }
}

// Event handler to navigate back to main screen
void navigate_to_main_screen(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_CLICKED) {
        lv_scr_load(ui_Screen4);
    }
}

// Event handler to refresh the user list
// void refresh_user_list(lv_event_t * e)
// {
//     lv_event_code_t code = lv_event_get_code(e);
//     if(code == LV_EVENT_CLICKED) {
//         // Reload from NVS
//         load_users_from_spiffs();
        
//         // Update display
//         update_user_list_display();
//     }
// }

// Add a button to main screen (Screen2) to view users
// void add_view_users_button(void)
// {
//     lv_obj_t *view_users_btn = lv_button_create(ui_Screen2);
//     lv_obj_set_size(view_users_btn, 150, 60);
//     lv_obj_align(view_users_btn, LV_ALIGN_CENTER, 0, 100);
    
//     lv_obj_t *label = lv_label_create(view_users_btn);
//     lv_label_set_text(label, "View Users");
//     lv_obj_center(label);
    
//     lv_obj_add_event_cb(view_users_btn, navigate_to_user_list, LV_EVENT_CLICKED, NULL);
// }

// Function to print user list to console (for debugging)
void print_users_to_console(void)
{
    ESP_LOGI(TAG, "=== Stored Users ===");
    ESP_LOGI(TAG, "Total users: %d", user_count);
    
    const char *gender_str[] = {"Male", "Female", "Others"};
    
    for (uint32_t i = 0; i < user_count; i++) {
        ESP_LOGI(TAG, "User %d:", i + 1);
        ESP_LOGI(TAG, "  ID: %s", users[i].user_id);
        ESP_LOGI(TAG, "  Name: %s", users[i].name);
            ESP_LOGI(TAG, "  RFID: %s", users[i].rfid);
        ESP_LOGI(TAG, "  AccessLevel: %d", users[i].access_level);
        ESP_LOGI(TAG, "  Finger ID: %d", users[i].finger_id);
        ESP_LOGI(TAG, "  Gender: %s", gender_str[users[i].gender]);
        ESP_LOGI(TAG, "---");
    }
}

  void migrate_existing_users_to_new_format(void)
{
    ESP_LOGI(TAG, "Checking if user migration is needed...");
    
    // Check if we need to assign finger IDs to existing users
    bool migration_needed = false;
    for (uint32_t i = 0; i < user_count; i++) {
        if (users[i].finger_id == 0) {
            migration_needed = true;
            break;
        }
    }
    
    if (!migration_needed) {
        ESP_LOGI(TAG, "No migration needed, all users have finger IDs");
        return;
    }
    
    ESP_LOGI(TAG, "Migrating existing users to include finger IDs");
    
    // Assign unique finger IDs to all users that don't have one
    for (uint32_t i = 0; i < user_count; i++) {
        if (users[i].finger_id == 0) {
            users[i].finger_id = generate_unique_finger_id();
            ESP_LOGI(TAG, "Assigned finger ID %d to user: %s", users[i].finger_id, users[i].name);
        }
    }
    
    // Save updated user data to SPIFFS
    save_users_to_spiffs();
    
    ESP_LOGI(TAG, "User migration completed");
}
void cleanup_user_storage(void) {
    if (users != NULL) {
        free(users);
        users = NULL;
    }
    if (user_list != NULL) {
        free(user_list);
        user_list = NULL;
    }
    max_users_allocated = 0;
    max_user_list_allocated = 0;
    user_count = 0;
    user_list_count = 0;
    ESP_LOGI(TAG, "User storage memory cleaned up");
}

void init_screen3_user_management(void) {
    ESP_LOGI("GUI", "Initializing Screen3 user management");
    
    // Only button-based search - NO real-time search
    if (ui_search != NULL) {
        lv_obj_add_event_cb(ui_search, search_btn_event_handler, LV_EVENT_CLICKED, NULL);
        ESP_LOGI("GUI", "Search button connected");
    }
    
    if (ui_clear != NULL) {
        lv_obj_add_event_cb(ui_clear, clear_search_btn_event_handler, LV_EVENT_CLICKED, NULL);
        ESP_LOGI("GUI", "Clear button connected");
    }
    
    // Other buttons...
    // if (ui_refresh != NULL) {
    //     lv_obj_add_event_cb(ui_refresh, refresh_user_list, LV_EVENT_CLICKED, NULL);
    // }
    
    if (ui_Button27 != NULL) {
        lv_obj_add_event_cb(ui_Button27, delete_btn_event_handler, LV_EVENT_CLICKED, NULL);
    }
    
    init_user_filter_system();
    load_users_from_spiffs();
    update_user_list_display();
    
    ESP_LOGI("GUI", "Screen3 initialized with %d users", user_count);
}
// Modified Screen3 initialization with navigation back button
// void ui_Screen3_screen_init_with_navigation(void)
// {
//     // Call the original init
//     ui_Screen3_screen_init();
    
//     // Add a "Back" button to return to main screen
//     lv_obj_t *back_btn = lv_button_create(ui_Screen3);
//     lv_obj_set_size(back_btn, 100, 50);
//     lv_obj_align(back_btn, LV_ALIGN_TOP_LEFT, 10, 10);
    
//     lv_obj_t *back_label = lv_label_create(back_btn);
//     lv_label_set_text(back_label, LV_SYMBOL_LEFT " Back");
//     lv_obj_center(back_label);
    
//     lv_obj_add_event_cb(back_btn, navigate_to_main_screen, LV_EVENT_CLICKED, NULL);
    
//     // Add tabs to TabView
//     lv_obj_t *tab1 = lv_tabview_add_tab(ui_TabView1, "User List");
    
//     // Create table in first tab
//     create_user_list_table(tab1);
    
//     // Add refresh button
//     lv_obj_t *refresh_btn = lv_button_create(ui_Screen3);
//     lv_obj_set_size(refresh_btn, 100, 50);
//     lv_obj_align(refresh_btn, LV_ALIGN_TOP_RIGHT, -10, 10);
    
//     lv_obj_t *refresh_label = lv_label_create(refresh_btn);
//     lv_label_set_text(refresh_label, LV_SYMBOL_REFRESH " Refresh");
//     lv_obj_center(refresh_label);
    
//     lv_obj_add_event_cb(refresh_btn, refresh_user_list, LV_EVENT_CLICKED, NULL);
// }

//   void delete_yes_event_handler(lv_event_t * e);
//   void delete_no_event_handler(lv_event_t * e);

// Search function to filter users
// 1. REMOVE duplicate declaration at line 18 (keep only one)
// Delete this line: user_data_t users[MAX_USERS];

// 2. Fixed search_users function (keep same name)
void search_users(const char *search_text) {
    ESP_LOGI("SEARCH", "Search called with: '%s'", search_text ? search_text : "NULL");
    
    // Safety checks
    if (ui_TabView1 == NULL) {
        ESP_LOGE("SEARCH", "TabView1 is NULL");
        return;
    }
    
    if (search_text == NULL) {
        ESP_LOGE("SEARCH", "Search text is NULL");
        return;
    }
    
    // If empty search, show all users
    if (strlen(search_text) == 0) {
        ESP_LOGI("SEARCH", "Empty search - showing all users");
        search_active = false;
        update_user_list_display();  // Use existing function instead of apply_user_filter
        return;
    }
    
    // Don't manipulate TabView - just update the existing container
    if (user_list_container == NULL) {
        ESP_LOGE("SEARCH", "user_list_container is NULL");
        update_user_list_display();  // Create it first
        if (user_list_container == NULL) return;
    }
    
    search_active = true;
    
    // Clear existing cards
    lv_obj_clean(user_list_container);
    
    // Search and create cards
    uint32_t found_count = 0;
    for (uint32_t i = 0; i < user_count; i++) {
        // Simple case-sensitive search in name and user_id
        if (strstr(users[i].name, search_text) != NULL || 
            strstr(users[i].user_id, search_text) != NULL) {
            
            create_simple_user_card(user_list_container, &users[i], found_count);
            found_count++;
        }
    }
    
    // Show "no results" if empty
    if (found_count == 0) {
        lv_obj_t *no_results = lv_label_create(user_list_container);
        lv_label_set_text(no_results, "No users found");
        lv_obj_set_style_text_font(no_results, &lv_font_montserrat_16, 0);
        lv_obj_center(no_results);
    }
    
    ESP_LOGI("SEARCH", "Search completed - found %d users", found_count);
}
// void search_input_event_handler(lv_event_t * e) {
//     lv_event_code_t code = lv_event_get_code(e);
    
//     if(code == LV_EVENT_VALUE_CHANGED) {
//         lv_obj_t *textarea = lv_event_get_target(e);
//         if (textarea == NULL) return;
        
//         const char *text = lv_textarea_get_text(textarea);
//         if (text == NULL) return;
        
//         int len = strlen(text);
//         if (len >= 2) { 
//             search_users(text);
//         } else if (len == 0) {
//             search_active = false;
//             apply_user_filter();
//         }
//     }
// }
esp_err_t create_safe_user_card(lv_obj_t *parent, user_data_t *user, uint32_t card_index) {
    // SAFETY CHECK: Validate inputs
    if (parent == NULL) {
        ESP_LOGE("GUI", "create_safe_user_card: parent is NULL");
        return ESP_FAIL;
    }
    
    if (user == NULL) {
        ESP_LOGE("GUI", "create_safe_user_card: user is NULL");
        return ESP_FAIL;
    }
    
    ESP_LOGI("GUI", "Creating safe user card for: %s", user->name);
    
    const char *gender_str[] = {"Male", "Female", "Others"};
    
    // Validate gender index
    uint8_t safe_gender = user->gender;
    if (safe_gender >= 3) {
        ESP_LOGW("GUI", "Invalid gender value %d, using 0", safe_gender);
        safe_gender = 0;
    }
    
    // User card container - sized to fit within 210px wide container
    lv_obj_t *user_card = lv_obj_create(parent);
    if (user_card == NULL) {
        ESP_LOGE("GUI", "Failed to create user card object");
        return ESP_FAIL;
    }
    
    lv_obj_set_size(user_card, 190, 40);  // Fits within 210px container (with padding)
    lv_obj_set_pos(user_card, 0, card_index * 45);  // Position relative to parent
    lv_obj_set_style_bg_color(user_card, lv_color_hex(0xFAFBFC), 0);
    lv_obj_set_style_radius(user_card, 6, 0);
    lv_obj_set_style_border_width(user_card, 1, 0);
    lv_obj_set_style_border_color(user_card, lv_color_hex(0xE5E7EB), 0);
    lv_obj_set_style_shadow_width(user_card, 2, 0);
    lv_obj_set_style_shadow_opa(user_card, LV_OPA_10, 0);
    lv_obj_set_style_pad_all(user_card, 0, 0);  // No internal padding
    
    // Make card clickable for selection - CRITICAL: Store finger_id instead of array index
    lv_obj_add_flag(user_card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_user_data(user_card, (void*)(uintptr_t)user->finger_id);  // Use finger_id!
    lv_obj_add_event_cb(user_card, user_card_clicked_simple, LV_EVENT_CLICKED, NULL);

    // User avatar/initial circle - positioned within card bounds
    lv_obj_t *avatar = lv_obj_create(user_card);
    if (avatar == NULL) {
        ESP_LOGE("GUI", "Failed to create avatar");
        return ESP_FAIL;
    }
    
    lv_obj_set_size(avatar, 24, 24);  // Smaller avatar for 40px card height
    lv_obj_set_pos(avatar, 8, 8);    // Fixed position from top-left
    lv_obj_set_style_bg_color(avatar, lv_color_hex(0x3B82F6), 0);
    lv_obj_set_style_radius(avatar, 12, 0);
    lv_obj_set_style_border_width(avatar, 0, 0);

    // Avatar text (first letter of name) - SAFE string access
    lv_obj_t *avatar_text = lv_label_create(avatar);
    if (avatar_text != NULL && strlen(user->name) > 0) {
        char initial[2] = {user->name[0], '\0'};
        lv_label_set_text(avatar_text, initial);
        lv_obj_set_style_text_font(avatar_text, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(avatar_text, lv_color_white(), 0);
        lv_obj_center(avatar_text);
    }

    // User name (main text) - positioned within card bounds
    lv_obj_t *user_name = lv_label_create(user_card);
    if (user_name != NULL) {
        lv_label_set_text(user_name, user->name);
        lv_obj_set_style_text_font(user_name, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(user_name, lv_color_hex(0x1F2937), 0);
        lv_obj_set_pos(user_name, 38, 6);  // Fixed position from top-left
    }

    // User details (ID, Finger ID) - positioned within card bounds
    lv_obj_t *user_details = lv_label_create(user_card);
    if (user_details != NULL) {
        lv_label_set_text_fmt(user_details, "ID:%s F:%d %c", 
                              user->user_id, 
                              user->finger_id,
                              gender_str[safe_gender][0]);  // Just first letter of gender
        lv_obj_set_style_text_font(user_details, &lv_font_montserrat_8, 0);
        lv_obj_set_style_text_color(user_details, lv_color_hex(0x6B7280), 0);
        lv_obj_set_pos(user_details, 38, 22);  // Fixed position from top-left
    }

    // Status indicator - positioned within card bounds
    lv_obj_t *status_dot = lv_obj_create(user_card);
    if (status_dot != NULL) {
        lv_obj_set_size(status_dot, 6, 6);
        lv_obj_set_pos(status_dot, 170, 8);  // Fixed position from top-left
        lv_obj_set_style_bg_color(status_dot, lv_color_hex(0x10B981), 0);
        lv_obj_set_style_radius(status_dot, 3, 0);
        lv_obj_set_style_border_width(status_dot, 0, 0);
    }

    // RFID info (if available) - positioned within card bounds
    if (strlen(user->rfid) > 0) {
        lv_obj_t *rfid_badge = lv_obj_create(user_card);
        if (rfid_badge != NULL) {
            lv_obj_set_size(rfid_badge, 18, 10);
            lv_obj_set_pos(rfid_badge, 165, 22);  // Fixed position from top-left
            lv_obj_set_style_bg_color(rfid_badge, lv_color_hex(0xDCFDF7), 0);
            lv_obj_set_style_radius(rfid_badge, 5, 0);
            lv_obj_set_style_border_width(rfid_badge, 0, 0);

            lv_obj_t *rfid_text = lv_label_create(rfid_badge);
            if (rfid_text != NULL) {
                lv_label_set_text(rfid_text, "R");
                lv_obj_set_style_text_font(rfid_text, &lv_font_montserrat_8, 0);
                lv_obj_set_style_text_color(rfid_text, lv_color_hex(0x047857), 0);
                lv_obj_center(rfid_text);
            }
        }
    }
    
    ESP_LOGI("GUI", "Safe user card created successfully for: %s", user->name);
    return ESP_OK;
}

bool user_matches_search(user_data_t *user, const char *search_text) {
    if (!user || !search_text) return false;
    
    int search_len = strlen(search_text);
    if (search_len == 0) return false;
    
    // Limit search length for safety
    if (search_len > 30) search_len = 30;
    
    // Convert search to lowercase
    char search_lower[32];
    for (int i = 0; i < search_len; i++) {
        search_lower[i] = tolower((unsigned char)search_text[i]);
    }
    search_lower[search_len] = '\0';
    
    // Check user ID
    if (user->user_id[0] != '\0') {
        char temp[64];
        int len = strlen(user->user_id);
        if (len < sizeof(temp)) {
            for (int i = 0; i < len; i++) {
                temp[i] = tolower((unsigned char)user->user_id[i]);
            }
            temp[len] = '\0';
            if (strstr(temp, search_lower)) return true;
        }
    }
    
    // Check name
    if (user->name[0] != '\0') {
        char temp[64];
        int len = strlen(user->name);
        if (len < sizeof(temp)) {
            for (int i = 0; i < len; i++) {
                temp[i] = tolower((unsigned char)user->name[i]);
            }
            temp[len] = '\0';
            if (strstr(temp, search_lower)) return true;
        }
    }
    
    // Check RFID
    if (user->rfid[0] != '\0') {
        char temp[32];
        int len = strlen(user->rfid);
        if (len < sizeof(temp)) {
            for (int i = 0; i < len; i++) {
                temp[i] = tolower((unsigned char)user->rfid[i]);
            }
            temp[len] = '\0';
            if (strstr(temp, search_lower)) return true;
        }
    }
    
    return false;
}
void cleanup_search_state(void) {
    search_active = false;
    memset(search_term, 0, sizeof(search_term));
    selected_user_index = -1;
    currently_selected_card = NULL;
    
    // Clear search input if it exists
    if (ui_TextArea6 != NULL) {
        lv_textarea_set_text(ui_TextArea6, "");
    }
    
    ESP_LOGI("SEARCH", "Search state cleaned up");
}
// Delete user function
// Delete user function - Updated for SPIFFS
void delete_user(uint32_t index) {
    ESP_LOGI(TAG, "delete_user called with index: %d, user_count: %d", index, user_count);
    
    if (index >= user_count) {
        ESP_LOGE(TAG, "Invalid user index for deletion: index=%d, user_count=%d", index, user_count);
        return;
    }
    
    if (user_count == 0) {
        ESP_LOGE(TAG, "No users to delete");
        return;
    }
    
    ESP_LOGI(TAG, "Deleting user at index %d: %s (finger_id: %d)", 
             index, users[index].name, users[index].finger_id);
    
    // Delete from fingerprint sensor first
    if (users[index].finger_id > 0) {
        delete_finger(users[index].finger_id);
        ESP_LOGI(TAG, "Deleted fingerprint ID %d from sensor", users[index].finger_id);
    }
    
    // Remove from user list (NEW: using user_id)
    remove_user_from_list(users[index].user_id);
    
    // Clear selection if we're deleting the selected user
    if (selected_user_index == index) {
        selected_user_index = -1;
        currently_selected_card = NULL;
    } else if (selected_user_index > index) {
        // Adjust selected index if it's after the deleted user
        selected_user_index--;
    }
    
    // Shift all users after the deleted one
    for (uint32_t i = index; i < user_count - 1; i++) {
        memcpy(&users[i], &users[i + 1], sizeof(user_data_t));
    }
    
    // Clear the last user slot
    memset(&users[user_count - 1], 0, sizeof(user_data_t));
    
    // Decrease user count
    user_count--;
    
    ESP_LOGI(TAG, "User count decreased to: %d", user_count);
    update_user_count_display();
    // Save to SPIFFS
    save_users_to_spiffs();
    
    // Update display based on current view state
    if (search_active && strlen(search_term) > 0) {
        ESP_LOGI(TAG, "Updating search results after deletion");
        search_users(search_term);
    } else {
        ESP_LOGI(TAG, "Updating full user list after deletion");
        update_user_list_display();
    }
    
    ESP_LOGI(TAG, "User deleted successfully. Total users: %d", user_count);
}

void user_card_clicked_selection_only(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    lv_obj_t *card = lv_event_get_target(e);
    uint16_t finger_id = (uint16_t)(uintptr_t)lv_obj_get_user_data(card);
    
    // Find user by finger_id
    int found_index = -1;
    for (uint32_t i = 0; i < user_count; i++) {
        if (users[i].finger_id == finger_id) {
            found_index = i;
            break;
        }
    }
    
    if (found_index == -1) return;
    
    // Update selection for delete functionality
    selected_user_index = found_index;
    
    // Visual selection feedback
    if (currently_selected_card != NULL) {
        lv_obj_set_style_border_color(currently_selected_card, lv_color_hex(0xE5E7EB), 0);
        lv_obj_set_style_border_width(currently_selected_card, 1, 0);
    }
    currently_selected_card = card;
    lv_obj_set_style_border_color(card, lv_color_hex(0x3B82F6), 0);
    lv_obj_set_style_border_width(card, 2, 0);
    
    ESP_LOGI("USER_SELECTION", "Selected user: %s (index: %d, finger_id: %d)", 
             users[found_index].name, found_index, finger_id);
    
    // NO popup - just selection for delete functionality
}
void ui_event_Button14(lv_event_t * e)
{
    lv_event_code_t event = lv_event_get_code(e);
    lv_obj_t * obj = lv_event_get_target(e);
    (void)obj; // Suppress unused variable warning

    if (event == LV_EVENT_CLICKED)
    {
        const char * entered_password = lv_textarea_get_text(ui_TextArea4);

        if (strcmp(entered_password, "1234") == 0)
        {
            lv_scr_load(ui_Screen4); // Password is correct
             lv_textarea_set_text(ui_TextArea4, "");
             _ui_flag_modify(ui_Panel5, LV_OBJ_FLAG_HIDDEN, _UI_MODIFY_FLAG_ADD);
                _ui_flag_modify(ui_Keyboard2, LV_OBJ_FLAG_HIDDEN, _UI_MODIFY_FLAG_ADD);
        }
        else
        {
            lv_textarea_set_text(ui_TextArea4, ""); // Clear input
            lv_obj_set_style_border_color(ui_TextArea4, lv_color_hex(0xFF0000), LV_PART_MAIN); // Red border
        }
    }
}
void search_btn_event_handler(lv_event_t * e) {
    ESP_LOGI("SEARCH", "Search button event triggered");
    
    if(lv_event_get_code(e) != LV_EVENT_CLICKED) {
        ESP_LOGI("SEARCH", "Not a click event");
        return;
    }
    
    if (ui_TextArea6 == NULL) {
        ESP_LOGE("SEARCH", "TextArea6 is NULL");
        return;
    }
    
    const char *text = lv_textarea_get_text(ui_TextArea6);
    if (text == NULL) {
        ESP_LOGE("SEARCH", "Failed to get text from TextArea6");
        return;
    }
    
    ESP_LOGI("SEARCH", "Searching for: '%s'", text);
    search_users(text);
}

// Replace your clear button handler:
void clear_search_btn_event_handler(lv_event_t * e) {
    ESP_LOGI("SEARCH", "Clear button event triggered");
    
    if(lv_event_get_code(e) != LV_EVENT_CLICKED) {
        return;
    }
    
    if (ui_TextArea6 != NULL) {
        lv_textarea_set_text(ui_TextArea6, "");
    }
    
    search_active = false;
    update_user_list_display();  // Show all users
    
    ESP_LOGI("SEARCH", "Search cleared");
}
// Event handler for clear search button
// void clear_search_btn_event_handler(lv_event_t * e) {
//     if(lv_event_get_code(e) == LV_EVENT_CLICKED) {
//         lv_textarea_set_text(ui_TextArea6, "");
//         search_active = false;
//         apply_user_filter(); // Return to current filter mode
//     }
// }
// Event handler for delete button
void delete_btn_event_handler(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_CLICKED) {
        ESP_LOGI(TAG, "Delete button clicked. selected_user_index: %d, user_count: %d", 
                 selected_user_index, user_count);
        
        // Check if a user is selected
        if (selected_user_index >= 0 && selected_user_index < user_count) {
            ESP_LOGI(TAG, "Valid selection - confirming deletion of user: %s at index %d", 
                     users[selected_user_index].name, selected_user_index);
            show_delete_confirmation(selected_user_index);
        } else {
            ESP_LOGW(TAG, "No user selected for deletion. Please select a user first.");
            
            // Show message to user
            show_message("Please select a user first by tapping on their name");
        }
    }
}

// Event handler for delete confirmation YES button
void delete_yes_event_handler(lv_event_t * e) {
    ESP_LOGI(TAG, "Delete YES clicked. persistent_index: %d", persistent_delete_index);
    
    if (persistent_delete_index >= 0 && persistent_delete_index < user_count) {
        ESP_LOGI(TAG, "Proceeding with deletion of user at index: %d", persistent_delete_index);
        
        // Call the existing delete_user function
        delete_user(persistent_delete_index);
        
        // Show success message
        show_message("User deleted successfully");
    } else {
        ESP_LOGE(TAG, "Invalid persistent delete index: %d (user_count: %d)", 
                 persistent_delete_index, user_count);
        show_message("Error: Invalid user selection");
    }
    
    // Close modal and reset
    lv_obj_t *modal_bg = (lv_obj_t*)lv_event_get_user_data(e);
    lv_obj_delete(modal_bg);
    
    // Reset state
    selected_user_index = -1;
    currently_selected_card = NULL;
    persistent_delete_index = -1;
    delete_dialog_open = false;
}
// Event handler for delete confirmation NO button
void delete_no_event_handler(lv_event_t * e) {
    ESP_LOGI(TAG, "Delete cancelled");
    
    // Close modal
    lv_obj_t *modal_bg = (lv_obj_t*)lv_event_get_user_data(e);
    lv_obj_delete(modal_bg);
    
    // Reset state
    persistent_delete_index = -1;
    delete_dialog_open = false;
    
    // Keep user selection for potential retry
    ESP_LOGI(TAG, "User selection maintained for potential retry");
}

void ui_event_Button18(lv_event_t * e)
{
    lv_event_code_t event_code = lv_event_get_code(e);

    if(event_code == LV_EVENT_CLICKED) {
        _ui_screen_change(&ui_Screen4, LV_SCR_LOAD_ANIM_FADE_ON, 500, 0, &ui_Screen4_screen_init);
        cleanup_user_list_state();
    }
}
void cleanup_user_list_state(void) {
    search_active = false;
    search_term[0] = '\0';
    selected_user_index = -1;
    currently_selected_card = NULL;
    delete_dialog_open = false;
    persistent_delete_index = -1;
    
    if (ui_TextArea6) {
        lv_textarea_set_text(ui_TextArea6, "");
    }
    
    ESP_LOGI(TAG, "User list state cleaned up");
}
  uint16_t generate_unique_finger_id(void)
{
    // Start with a default range of 1-2000
    uint16_t min_id = 1;
    uint16_t max_id = 2000;
    
    // Create an array to track used IDs (using calloc to initialize to 0)
    bool *used_ids = calloc(max_id + 1, sizeof(bool));
    if (used_ids == NULL) {
        ESP_LOGE(TAG, "Memory allocation failed for fingerprint ID tracking");
        return 0; // Return 0 to indicate error
    }
    
    // Mark all existing fingerprint IDs as used
    for (uint32_t i = 0; i < user_count; i++) {
        if (users[i].finger_id >= min_id && users[i].finger_id <= max_id) {
            used_ids[users[i].finger_id] = true;
        }
    }
    
    // Find the first available ID
    uint16_t new_id = 0;
    for (uint16_t i = min_id; i <= max_id; i++) {
        if (!used_ids[i]) {
            new_id = i;
            break;
        }
    }
    
    // Free the temporary array
    free(used_ids);
    
    // If no ID is available, return 0 to indicate error
    if (new_id == 0) {
        ESP_LOGE(TAG, "No available fingerprint IDs in range 1-2000");
    } else {
        ESP_LOGI(TAG, "Generated unique fingerprint ID: %d", new_id);
    }
    
    return new_id;
}

// Show delete confirmation dialog
void show_delete_confirmation(int user_index) {
    // Prevent multiple delete dialogs
    if (delete_dialog_open) {
        ESP_LOGW(TAG, "Delete dialog already open");
        return;
    }
    
    if (user_index < 0 || user_index >= user_count) {
        ESP_LOGE(TAG, "Invalid user index for delete confirmation: %d", user_index);
        return;
    }
    
    delete_dialog_open = true;
    persistent_delete_index = user_index;
    
    ESP_LOGI(TAG, "Setting up delete confirmation for user index: %d (%s)", 
             user_index, users[user_index].name);
    
    // Create modal background covering Screen3
    lv_obj_t *modal_bg = lv_obj_create(ui_Screen3);
    lv_obj_set_size(modal_bg, 600, 1024);
    lv_obj_set_style_bg_color(modal_bg, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(modal_bg, LV_OPA_50, 0);
    lv_obj_center(modal_bg);
    
    // Create confirmation panel
    lv_obj_t *confirm_panel = lv_obj_create(modal_bg);
    lv_obj_set_size(confirm_panel, 450, 280);
    lv_obj_center(confirm_panel);
    lv_obj_set_style_radius(confirm_panel, 20, 0);
    lv_obj_set_style_bg_color(confirm_panel, lv_color_white(), 0);
    
    // Warning header
    lv_obj_t *header = lv_obj_create(confirm_panel);
    lv_obj_set_size(header, 450, 50);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(0xEF4444), 0);
    lv_obj_set_style_radius(header, 20, 0);
    
    lv_obj_t *warning_icon = lv_label_create(header);
    lv_label_set_text(warning_icon, LV_SYMBOL_WARNING " Delete User");
    lv_obj_set_style_text_font(warning_icon, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(warning_icon, lv_color_white(), 0);
    lv_obj_center(warning_icon);
    
    // Confirmation text with user details
    lv_obj_t *confirm_text = lv_label_create(confirm_panel);
    lv_obj_set_style_text_font(confirm_text, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(confirm_text, lv_color_hex(0x1F2937), 0);
    lv_label_set_text(confirm_text, "Are you sure you want to delete this user?");
    lv_obj_align(confirm_text, LV_ALIGN_TOP_MID, 0, 70);
    lv_obj_set_style_text_align(confirm_text, LV_TEXT_ALIGN_CENTER, 0);
    
    // User info to be deleted
    lv_obj_t *user_info = lv_label_create(confirm_panel);
    lv_obj_set_style_text_font(user_info, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(user_info, lv_color_hex(0x6B7280), 0);
    lv_label_set_text_fmt(user_info, "Name: %s\nUser ID: %s\nFinger ID: %d", 
                          users[user_index].name, 
                          users[user_index].user_id,
                          users[user_index].finger_id);
    lv_obj_align(user_info, LV_ALIGN_TOP_MID, 0, 110);
    lv_obj_set_style_text_align(user_info, LV_TEXT_ALIGN_CENTER, 0);
    
    // Warning message
    lv_obj_t *warning_msg = lv_label_create(confirm_panel);
    lv_obj_set_style_text_font(warning_msg, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(warning_msg, lv_color_hex(0xEF4444), 0);
    lv_label_set_text(warning_msg, "This action cannot be undone!");
    lv_obj_align(warning_msg, LV_ALIGN_TOP_MID, 0, 180);
    lv_obj_set_style_text_align(warning_msg, LV_TEXT_ALIGN_CENTER, 0);
    
    // Yes button (Delete)
    lv_obj_t *yes_btn = lv_button_create(confirm_panel);
    lv_obj_set_size(yes_btn, 120, 45);
    lv_obj_align(yes_btn, LV_ALIGN_BOTTOM_LEFT, 40, -20);
    lv_obj_set_style_bg_color(yes_btn, lv_color_hex(0xEF4444), 0);
    lv_obj_set_style_radius(yes_btn, 8, 0);
    
    lv_obj_t *yes_label = lv_label_create(yes_btn);
    lv_obj_set_style_text_font(yes_label, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(yes_label, lv_color_white(), 0);
    lv_label_set_text(yes_label, "Delete");
    lv_obj_center(yes_label);
    
    // No button (Cancel)
    lv_obj_t *no_btn = lv_button_create(confirm_panel);
    lv_obj_set_size(no_btn, 120, 45);
    lv_obj_align(no_btn, LV_ALIGN_BOTTOM_RIGHT, -40, -20);
    lv_obj_set_style_bg_color(no_btn, lv_color_hex(0x6B7280), 0);
    lv_obj_set_style_radius(no_btn, 8, 0);
    
    lv_obj_t *no_label = lv_label_create(no_btn);
    lv_obj_set_style_text_font(no_label, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(no_label, lv_color_white(), 0);
    lv_label_set_text(no_label, "Cancel");
    lv_obj_center(no_label);
    
    // Event handlers with modal_bg as user data
    lv_obj_add_event_cb(yes_btn, delete_yes_event_handler, LV_EVENT_CLICKED, modal_bg);
    lv_obj_add_event_cb(no_btn, delete_no_event_handler, LV_EVENT_CLICKED, modal_bg);
}
  void close_msgbox_event_handler(lv_event_t * e)
{
    lv_obj_delete(lv_obj_get_parent(lv_event_get_target(e)));
}

// Show message function
void show_message(const char *msg) {
    // Create message box on Screen3
    lv_obj_t *msgbox = lv_obj_create(ui_Screen3);
    lv_obj_set_size(msgbox, 400, 200);
    lv_obj_center(msgbox);
    lv_obj_set_style_radius(msgbox, 20, 0);
    lv_obj_set_style_bg_color(msgbox, lv_color_white(), 0);
    
    lv_obj_t *label = lv_label_create(msgbox);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_18, 0);
    lv_label_set_text(label, msg);
    lv_obj_align(label, LV_ALIGN_CENTER, 0, -20);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    
    lv_obj_t *close_btn = lv_button_create(msgbox);
    lv_obj_set_size(close_btn, 120, 50);
    lv_obj_align(close_btn, LV_ALIGN_BOTTOM_MID, 0, -20);
    
    lv_obj_t *close_label = lv_label_create(close_btn);
    lv_obj_set_style_text_font(close_label, &lv_font_montserrat_16, 0);
    lv_label_set_text(close_label, "OK");
    lv_obj_center(close_label);
    
    lv_obj_add_event_cb(close_btn, close_msgbox_event_handler, LV_EVENT_CLICKED, NULL);
}
// Event handler for message box close


// Table row selection event handler
void table_event_handler(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *obj = lv_event_get_target(e);
    
    if(code == LV_EVENT_VALUE_CHANGED) {
        uint32_t row, col;
        lv_table_get_selected_cell(obj, &row, &col);
        
        ESP_LOGI(TAG, "Table selection: row %d, col %d", row, col);
        
        if (row > 0) { // Skip header row
            // Get the actual user index from the hidden column (column 5)
            const char *index_str = lv_table_get_cell_value(obj, row, 5);
            
            if (index_str && strlen(index_str) > 0) {
                int temp_index = atoi(index_str);
                
                // IMPROVED: Validate the index before using it
                if (temp_index >= 0 && temp_index < user_count) {
                    selected_user_index = temp_index;
                    
                    const char *user_name = lv_table_get_cell_value(obj, row, 1);
                    ESP_LOGI(TAG, "Valid selection - Row: %d, Index: %d, User: %s", 
                             row, selected_user_index, user_name);
                } else {
                    ESP_LOGW(TAG, "Invalid index from table: %d (user_count: %d)", temp_index, user_count);
                    selected_user_index = -1;
                }
            } else {
                ESP_LOGW(TAG, "No index found in hidden column for row %d", row);
                selected_user_index = -1;
            }
        } else {
            selected_user_index = -1;
        }
    }
}

// Enhanced table creation with selection support


  void change_to_main_screen(lv_timer_t * timer)
{
    lv_scr_load(ui_Screen2);
}

// Add these functions to update the UI text during enrollment
void update_enrollment_text(const char* text) {
    lv_label_set_text(ui_Label9, text);
}

void update_enrollment_progress(void* progress_stage) {
    int stage = (int)(uintptr_t)progress_stage;
    
    switch(stage) {
        case 0:
            lv_label_set_text(ui_Label9, "Place finger on sensor");
            lv_slider_set_value(ui_Slider1, 33, LV_ANIM_ON);
            break;
        case 1:
            lv_label_set_text(ui_Label9, "Don't remove your finger");
            lv_slider_set_value(ui_Slider1, 66, LV_ANIM_ON);
            break;
        case 2:
            lv_label_set_text(ui_Label9, "Final scan");
            lv_slider_set_value(ui_Slider1, 90, LV_ANIM_ON);
            break;
        case 3:
            lv_label_set_text(ui_Label9, "Enrollment successful!");
            lv_slider_set_value(ui_Slider1, 101, LV_ANIM_ON);
            vTaskDelay(pdMS_TO_TICKS(100));
            lv_slider_set_value(ui_Slider1, 0, LV_ANIM_ON);
            break;
        case 4:
            lv_label_set_text(ui_Label9, "Enrollment successful!");
            lv_slider_set_value(ui_Slider1, 0, LV_ANIM_ON);
            break;
        case 5:
            lv_label_set_text(ui_Label9, "Enrollment failed!");
            lv_slider_set_value(ui_Slider1, 0, LV_ANIM_ON);
            lv_label_set_text(ui_Label9, "Put your finger on sensor");
        break;
        default:
            lv_label_set_text(ui_Label9, "En");
            break;
    }
}

void ui_Screen6_update_sync_state(bool is_syncing) {
    if (is_syncing) {
        // Hide fingerprint enrollment UI
        lv_obj_add_flag(ui_Panel3, LV_OBJ_FLAG_HIDDEN);
        
        // Update label to show sync message
        lv_label_set_text(ui_Label9, "Syncing data...\nPlease wait");
        lv_obj_set_style_text_color(ui_Label9, lv_color_hex(0xFFAA00), LV_PART_MAIN | LV_STATE_DEFAULT);
        
        // Disable the cancel button during sync
        lv_obj_add_state(ui_Button16, LV_STATE_DISABLED);
        
    } else {
        // Show fingerprint enrollment UI
        lv_obj_remove_flag(ui_Panel3, LV_OBJ_FLAG_HIDDEN);
        
        // Reset label to normal message
        lv_label_set_text(ui_Label9, "Put your finger on sensor");
        lv_obj_set_style_text_color(ui_Label9, lv_color_hex(0xF9F9F9), LV_PART_MAIN | LV_STATE_DEFAULT);
        
        // Re-enable the cancel button
        lv_obj_remove_state(ui_Button16, LV_STATE_DISABLED);
    }
}

void ui_event_Screen6_load_start(lv_event_t *e) {
    if (lv_event_get_code(e) == LV_EVENT_SCREEN_LOAD_START) {
        ESP_LOGI("SCREEN6", "Screen 6 loading - resetting UI state");
        // Reset progress text
        lv_label_set_text(ui_Label9, "Put your finger on sensor");
        // Reset text color to default
        lv_obj_set_style_text_color(ui_Label9, lv_color_hex(0xF9F9F9), LV_PART_MAIN | LV_STATE_DEFAULT);
        // Reset slider progress
        lv_slider_set_value(ui_Slider1, 0, LV_ANIM_OFF);
        // Ensure the enrollment panel is visible
        lv_obj_remove_flag(ui_Panel3, LV_OBJ_FLAG_HIDDEN);
        // Re-enable the cancel button
        lv_obj_remove_state(ui_Button16, LV_STATE_DISABLED);
    }
}

  void navigate_to_screen5_callback(void* data) {
    lv_scr_load(ui_Screen3);
}
void ui_event_Button10(lv_event_t * e) {
    lv_event_code_t event = lv_event_get_code(e);
    
    if (event == LV_EVENT_CLICKED) {
        ESP_LOGI("ENROLLMENT", "Button10 clicked - Starting enrollment");
        
        // Check if enrollment is already in progress
        if (enrollment_in_progress) {
            ESP_LOGW("ENROLLMENT", "Enrollment already in progress");
            return;
        }
        
        // Generate unique finger ID for new enrollment
        current_enrollment_finger_id = generate_unique_finger_id();
        if (current_enrollment_finger_id == 0) {
            ESP_LOGE("ENROLLMENT", "Failed to generate unique finger ID");
            return;
        }
        
        // Set enrollment flag
        enrollment_in_progress = true;
        
        // Reset slider to 0
        lv_slider_set_value(ui_Slider1, 0, LV_ANIM_OFF);
        
        // Create enrollment task
        xTaskCreate(fingerprint_enrollment_task, 
                   "enrollment_task", 
                   4096, 
                   (void*)(uintptr_t)current_enrollment_finger_id, 
                   configMAX_PRIORITIES - 2, 
                   NULL);
        
        ESP_LOGI("ENROLLMENT", "Enrollment task created for finger ID: %d", current_enrollment_finger_id);
    }
}


void update_time_cb(lv_timer_t * timer) {
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);

    // Format time with AM/PM
    char time_str[16];
    strftime(time_str, sizeof(time_str), "%I:%M:%S %p", &timeinfo);
    lv_label_set_text(ui_Label1, time_str);

    // Format date
    char date_str[16];
    strftime(date_str, sizeof(date_str), "%d-%m-%Y", &timeinfo);
    lv_label_set_text(ui_Label2, date_str);
    
    // Optional: Add sync status indicator
    static uint32_t last_check = 0;
    uint32_t current_tick = xTaskGetTickCount();
    
    if (current_tick - last_check > pdMS_TO_TICKS(60000)) { // Check every minute
        if (is_time_synchronized()) {
            ESP_LOGD("TIME", "Time display updated (synced)");
        } else {
            ESP_LOGD("TIME", "Time display updated (not synced)");
        }
        last_check = current_tick;
    }
}
void ui_event_Button9(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    ESP_LOGI(TAG, "Button9 event received: %d", code);
    
    if(code == LV_EVENT_CLICKED) {
        ESP_LOGI(TAG, "Button9 (Confirm) clicked");
        handle_confirm_button(e);
    }
}

void ui_event_Button7(lv_event_t * e)
{
    
    lv_event_code_t code = lv_event_get_code(e);
    ESP_LOGI(TAG, "Button7 event received: %d", code);
    
    if(code == LV_EVENT_CLICKED) {
        ESP_LOGI(TAG, "Button7 (OK) clicked");
        
        // Validate required fields
        const char *user_id = lv_textarea_get_text(ui_TextArea1);
        const char *name = lv_textarea_get_text(ui_TextArea2);
        
        ESP_LOGI(TAG, "Validation - ID: '%s', Name: '%s'", user_id, name);
        
        if (strlen(user_id) == 0 || strlen(name) == 0) {
            // ESP_LOGE(TAG, "Validation failed - User ID and Name are required");
            // You could show an error message here
            return;
        }
        
        // Show confirmation panel
        ESP_LOGI(TAG, "Showing confirmation panel");
        lv_obj_remove_flag(ui_Panel1, LV_OBJ_FLAG_HIDDEN);
    }
}
void set_default_time()
{
    // Only set if absolutely no valid time exists
    time_t now;
    time(&now);
     ESP_LOGI("RTC", "Raw timestamp: %ld", now);
    if (now < 946684800) { // Before 2000
        ESP_LOGW("RTC", "RTC lost power - time invalid");
        struct tm tm = {
            .tm_year = 2025 - 1900,
            .tm_mon = 4,
            .tm_mday = 14,
            .tm_hour = 10,
            .tm_min = 30,
            .tm_sec = 0
        };
        time_t t = mktime(&tm);
        struct timeval now = { .tv_sec = t };
        settimeofday(&now, NULL);
    }
}
// Add to gui.c
// Add to gui.c - WiFi Screen7 Integration

#include "wifi_manager.h"

// WiFi screen variables for Screen7
  wifi_network_info_t networks[MAX_SCAN_NETWORKS];
  uint16_t network_count = 0;
  char selected_ssid[33] = {0};

// Forward declarations

// Scan WiFi networks and populate TabView
void scan_and_populate_tabview(void) {
    ESP_LOGI("WIFI_GUI", "Starting network scan for small screen");
    
    // Clear existing tab content
    lv_obj_t *tab_content = lv_tabview_get_content(ui_TabView2);
    if (tab_content) {
        lv_obj_clean(tab_content);
    }
    
    // Add "Networks" tab
    lv_obj_t *tab1 = lv_tabview_add_tab(ui_TabView2, "Networks");
    if (tab1 == NULL) {
        ESP_LOGE("WIFI_GUI", "Failed to create Networks tab");
        return;
    }
    
    // Scan networks
    esp_err_t err = wifi_get_network_list(networks, MAX_SCAN_NETWORKS, &network_count);
    
    if (err != ESP_OK) {
        ESP_LOGE("WIFI_GUI", "WiFi scan failed: %d", err);
        lv_obj_t *no_networks = lv_label_create(tab1);
        lv_label_set_text(no_networks, "Scan failed");
        lv_obj_set_style_text_font(no_networks, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(no_networks, lv_color_hex(0xEF4444), 0); // Red
        lv_obj_center(no_networks);
        return;
    }
    
    if (network_count == 0) {
        ESP_LOGW("WIFI_GUI", "No networks found");
        lv_obj_t *no_networks = lv_label_create(tab1);
        lv_label_set_text(no_networks, "No networks found");
        lv_obj_set_style_text_font(no_networks, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(no_networks, lv_color_hex(0x6B7280), 0);
        lv_obj_center(no_networks);
        return;
    }
    
    ESP_LOGI("WIFI_GUI", "Found %d networks", network_count);
    
    // Create scrollable list for networks
    lv_obj_t *list = lv_list_create(tab1);
    lv_obj_set_size(list, 210, 190);
    lv_obj_center(list);
    lv_obj_set_style_bg_color(list, lv_color_white(), 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_radius(list, 4, 0);
    
    // IMPORTANT: Make sure this array is properly allocated
    static uint32_t network_indices[MAX_SCAN_NETWORKS]; // Use static to ensure it persists
    
    for (int i = 0; i < network_count; i++) {
        char network_info[60];
        const char* security_icon;
        
        // Choose security icon
        if (networks[i].authmode == WIFI_AUTH_OPEN) {
            security_icon = LV_SYMBOL_WIFI;
        } else {
            security_icon = LV_SYMBOL_SETTINGS;
        }
        
        // Format network info
        snprintf(network_info, sizeof(network_info), "%s\n%d dBm", 
                networks[i].ssid, networks[i].rssi);
        
        lv_obj_t *btn = lv_list_add_btn(list, security_icon, network_info);
        if (btn == NULL) {
            ESP_LOGE("WIFI_GUI", "Failed to create network button %d", i);
            continue;
        }
        
        // Store index - CRITICAL: Use static array
        network_indices[i] = i;
        lv_obj_set_user_data(btn, &network_indices[i]);
        
        // Set styling
        lv_obj_set_style_text_font(btn, &lv_font_montserrat_10, 0);
        lv_obj_set_style_min_height(btn, 45, 0);
        lv_obj_set_style_pad_all(btn, 6, 0);
        
        // Color by signal strength
        if (networks[i].rssi > -50) {
            lv_obj_set_style_text_color(btn, lv_palette_main(LV_PALETTE_GREEN), 0);
        } else if (networks[i].rssi > -70) {
            lv_obj_set_style_text_color(btn, lv_palette_main(LV_PALETTE_ORANGE), 0);
        } else {
            lv_obj_set_style_text_color(btn, lv_palette_main(LV_PALETTE_RED), 0);
        }
        
        // Add event callback - CRITICAL: Make sure this is called
        lv_obj_add_event_cb(btn, network_item_clicked, LV_EVENT_CLICKED, NULL);
        
        ESP_LOGI("WIFI_GUI", "Created button for network %d: %s", i, networks[i].ssid);
    }
    
    ESP_LOGI("WIFI_GUI", "Network list populated with %d items", network_count);
}
// Network item clicked handler
void network_item_clicked(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        lv_obj_t *btn = lv_event_get_target(e);
        uint32_t *idx = (uint32_t*)lv_obj_get_user_data(btn);
        
        // Debug: Print to console to verify function is called
        ESP_LOGI("WIFI_GUI", "Network item clicked - checking data");
        
        if (idx == NULL) {
            ESP_LOGE("WIFI_GUI", "Network index is NULL!");
            return;
        }
        
        if (*idx >= network_count) {
            ESP_LOGE("WIFI_GUI", "Invalid network index: %d, count: %d", *idx, network_count);
            return;
        }
        
        // Debug: Print network info
        ESP_LOGI("WIFI_GUI", "Selected network: %s, auth: %d", networks[*idx].ssid, networks[*idx].authmode);
        
        // Copy selected SSID
        strcpy(selected_ssid, networks[*idx].ssid);
        
        if (networks[*idx].authmode == WIFI_AUTH_OPEN) {
            ESP_LOGI("WIFI_GUI", "Open network - connecting directly");
            esp_err_t result = wifi_connect(selected_ssid, NULL);
            
            if (result == ESP_OK) {
                lv_label_set_text(ui_Label22, "WiFi: Connected");
                lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0x10B981), 0); // Green
                
                // Start monitoring WiFi strength
                start_wifi_strength_monitoring();
                
                // Hide WiFi popup
                lv_obj_add_flag(ui_wifi_popup, LV_OBJ_FLAG_HIDDEN);
            } else {
                ESP_LOGE("WIFI_GUI", "Failed to connect to open network: %d", result);
                lv_label_set_text(ui_Label22, "WiFi: Connection failed");
                lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0xEF4444), 0); // Red
            }
        } else {
            ESP_LOGI("WIFI_GUI", "Secured network - showing password popup");
            
            // Show password popup - Debug each step
            if (ui_Label24 == NULL) {
                ESP_LOGE("WIFI_GUI", "ui_Label24 is NULL!");
                return;
            }
            
            if (ui_wifi_password_popup == NULL) {
                ESP_LOGE("WIFI_GUI", "ui_wifi_password_popup is NULL!");
                return;
            }
            
            if (ui_TextArea5 == NULL) {
                ESP_LOGE("WIFI_GUI", "ui_TextArea5 is NULL!");
                return;
            }
            
            if (ui_Keyboard3 == NULL) {
                ESP_LOGE("WIFI_GUI", "ui_Keyboard3 is NULL!");
                return;
            }
            
            // Set the network name in password popup
            lv_label_set_text_fmt(ui_Label24, "Connect to:%s", selected_ssid);
            
            // Clear previous password
            lv_textarea_set_text(ui_TextArea5, "");
            
            // Show password popup
            lv_obj_remove_flag(ui_wifi_password_popup, LV_OBJ_FLAG_HIDDEN);
            
            // Show keyboard
            lv_obj_remove_flag(ui_Keyboard3, LV_OBJ_FLAG_HIDDEN);
            lv_keyboard_set_textarea(ui_Keyboard3, ui_TextArea5);
            
            ESP_LOGI("WIFI_GUI", "Password popup should now be visible");
        }
    }
}
// WiFi connect button handler
void wifi_connect_btn_handler(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        if (wifi_connection_in_progress) {
            ESP_LOGW("WIFI_GUI", "WiFi connection already in progress");
            return;
        }
        
        const char *password = lv_textarea_get_text(ui_TextArea5);
        
        if (strlen(selected_ssid) == 0) {
            show_password_error("No network selected!");
            return;
        }
        
        clear_password_error();
        
        wifi_connection_data_t *conn_data = malloc(sizeof(wifi_connection_data_t));
        if (conn_data == NULL) {
            ESP_LOGE("WIFI_GUI", "Failed to allocate memory");
            show_password_error("Memory error!");
            return;
        }
        
        strncpy(conn_data->ssid, selected_ssid, sizeof(conn_data->ssid) - 1);
        conn_data->ssid[sizeof(conn_data->ssid) - 1] = '\0';
        
        strncpy(conn_data->password, password, sizeof(conn_data->password) - 1);
        conn_data->password[sizeof(conn_data->password) - 1] = '\0';
        
        ESP_LOGI("WIFI_GUI", "Connecting to: %s", conn_data->ssid);
        
        // Show connecting status
        show_connection_spinner("WiFi: Connecting...");
        
        wifi_connection_timer = lv_timer_create(wifi_connection_timer_cb, 2000, conn_data);
        lv_timer_set_repeat_count(wifi_connection_timer, 1);
    }
}
void wifi_setup_btn_handler(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        if (!wifi_is_initialized()) {
            lv_label_set_text(ui_Label22, "WiFi: Enable WiFi first");
            lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0xF59E0B), 0);
            return;
        }
        
        lv_obj_remove_flag(ui_wifi_popup, LV_OBJ_FLAG_HIDDEN);
        
        // Auto-scan when popup opens
        scan_and_populate_tabview();
    }
}

// WiFi cancel button handler
void wifi_cancel_btn_handler(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        lv_obj_add_flag(ui_wifi_password_popup, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(ui_Keyboard3, LV_OBJ_FLAG_HIDDEN);
        lv_textarea_set_text(ui_TextArea5, "");
    }
}

// WiFi scan button handler
void wifi_scan_btn_handler(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        if (!wifi_is_initialized()) {
            lv_label_set_text(ui_Label22, "WiFi: Enable WiFi first");
            lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0xF59E0B), 0);
            return;
        }
        
        // Show scanning status
        show_wifi_spinner("WiFi: Scanning...");
        lv_label_set_text(ui_Label22, "WiFi: Scanning...");
        lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0xF59E0B), 0);
        
        // Start scan in background
        scan_and_populate_tabview();
        
        // Hide spinner after scan completes
        lv_timer_t *scan_timer = lv_timer_create(scan_timer_cb, 2000, NULL);
        lv_timer_set_repeat_count(scan_timer, 1);
    }
}
static void scan_timer_cb(lv_timer_t *timer) {
    hide_wifi_spinner();

    if (wifi_is_connected()) {
        lv_label_set_text(ui_Label22, "WiFi: Connected");
        lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0x10B981), 0);
    } else {
        lv_label_set_text(ui_Label22, "WiFi: Ready");
        lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0x3B82F6), 0);
    }

    lv_timer_del(timer);
}

// WiFi back button handler
void wifi_back_btn_handler(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        lv_obj_add_flag(ui_wifi_popup, LV_OBJ_FLAG_HIDDEN);
    }
}

// WiFi switch handler
void wifi_switch_handler(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        if (lv_obj_has_state(ui_Switch1, LV_STATE_CHECKED)) {
            lv_obj_remove_flag(ui_wifi_popup, LV_OBJ_FLAG_HIDDEN);
            
            if (wifi_is_connected()) {
                start_wifi_strength_monitoring();  // Start monitoring if already connected
                lv_label_set_text(ui_Label22, "Connected");
                lv_obj_set_style_text_color(ui_Label22, lv_palette_main(LV_PALETTE_GREEN), 0);
            } else {
                lv_label_set_text(ui_Label22, "Disconnected");
                lv_obj_set_style_text_color(ui_Label22, lv_palette_main(LV_PALETTE_RED), 0);
            }
            
            // scan_and_populate_tabview();
        } else {
            // WiFi disabled
            stop_wifi_strength_monitoring();  // Stop monitoring
            lv_obj_add_flag(ui_wifi_popup, LV_OBJ_FLAG_HIDDEN);
        }
    }
}
// Update the existing event handlers in ui_events.c or add to gui.c:

void ui_event_Switch1(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    
    if (code == LV_EVENT_VALUE_CHANGED) {
        // Prevent multiple operations
        if (wifi_operation_in_progress) {
            ESP_LOGW("WIFI_GUI", "WiFi operation already in progress");
            return;
        }
        
        bool wifi_enabled = lv_obj_has_state(ui_Switch1, LV_STATE_CHECKED);
        ESP_LOGI("WIFI_GUI", "WiFi switch %s", wifi_enabled ? "ON" : "OFF");
        
        // Allocate memory for operation data
        bool *operation_data = malloc(sizeof(bool));
        if (operation_data == NULL) {
            ESP_LOGE("WIFI_GUI", "Failed to allocate memory for WiFi operation");
            return;
        }
        *operation_data = wifi_enabled;
        
        // Show appropriate status and spinner
        if (wifi_enabled) {
            show_wifi_spinner("WiFi: Starting...");
        } else {
            show_wifi_spinner("WiFi: Stopping...");
        }
        
        // Create timer for delayed operation (1.5 seconds delay for user feedback)
        wifi_operation_timer = lv_timer_create(wifi_operation_timer_cb, 1500, operation_data);
        lv_timer_set_repeat_count(wifi_operation_timer, 1);
    }
}

void show_wifi_spinner(const char *status_text) {
    if (ui_Spinner3 != NULL) {
        lv_obj_remove_flag(ui_Spinner3, LV_OBJ_FLAG_HIDDEN);
    }
    
    // Update status label if needed
    if (ui_Label22 != NULL) {
        lv_label_set_text(ui_Label22, status_text);
        lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0xF59E0B), 0); // Orange for processing
    }
    
    wifi_operation_in_progress = true;
}

// Hide WiFi operation spinner
void hide_wifi_spinner(void) {
    if (ui_Spinner3 != NULL) {
        lv_obj_add_flag(ui_Spinner3, LV_OBJ_FLAG_HIDDEN);
    }
    
    wifi_operation_in_progress = false;
}

// Timer callback for WiFi operations
void wifi_operation_timer_cb(lv_timer_t *timer) {
    bool *operation_data = (bool*)lv_timer_get_user_data(timer);
    bool enable_wifi = *operation_data;
    
    esp_err_t result = ESP_OK;
    
    if (enable_wifi) {
        // Start WiFi operation
        result = wifi_start();
        
        if (result == ESP_OK) {
            // Update UI for WiFi enabled state
            lv_obj_remove_flag(ui_wifi_popup, LV_OBJ_FLAG_HIDDEN);
            
            if (wifi_is_connected()) {
                start_wifi_strength_monitoring();
                lv_label_set_text(ui_Label22, "WiFi: Connected");
                lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0x10B981), 0); // Green
                process_log_queue();
            } else {
                lv_label_set_text(ui_Label22, "WiFi: Ready to connect");
                lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0x3B82F6), 0); // Blue
            }
            
            // Auto-scan for networks
            // scan_and_populate_tabview();
            
            ESP_LOGI("WIFI_GUI", "WiFi enabled successfully");
        } else {
            // WiFi start failed - revert switch
            lv_obj_remove_state(ui_Switch1, LV_STATE_CHECKED);
            lv_label_set_text(ui_Label22, "WiFi: Failed to start");
            lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0xEF4444), 0); // Red
            ESP_LOGE("WIFI_GUI", "Failed to start WiFi");
        }
        
    } else {
        // Stop WiFi operation
        stop_wifi_strength_monitoring();
        
        result = wifi_stop();
        
        if (result == ESP_OK) {
            // Update UI for WiFi disabled state
            lv_obj_add_flag(ui_wifi_popup, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(ui_Label22, "WiFi: Disabled");
            lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0x6B7280), 0); // Gray
            
            // Reset WiFi strength slider
            if (ui_Slider3) {
                lv_slider_set_value(ui_Slider3, 0, LV_ANIM_ON);
            }
            
            ESP_LOGI("WIFI_GUI", "WiFi disabled successfully");
        } else {
            // WiFi stop failed - revert switch
            lv_obj_add_state(ui_Switch1, LV_STATE_CHECKED);
            lv_label_set_text(ui_Label22, "WiFi: Failed to stop");
            lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0xEF4444), 0); // Red
            ESP_LOGE("WIFI_GUI", "Failed to stop WiFi");
        }
    }
    
    // Hide spinner and cleanup
    hide_wifi_spinner();
    
    // Cleanup timer
    if (wifi_operation_timer != NULL) {
        lv_timer_del(wifi_operation_timer);
        wifi_operation_timer = NULL;
    }
    
    // Free the operation data
    free(operation_data);
}
void ui_event_TextArea5(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    
    if (code == LV_EVENT_FOCUSED) {
        lv_obj_remove_flag(ui_Keyboard3, LV_OBJ_FLAG_HIDDEN);
        lv_keyboard_set_textarea(ui_Keyboard3, ui_TextArea5);
        
        // Clear any password errors when user starts typing
        clear_password_error();
    }
}

// Initialize WiFi functionality for Screen7
void init_screen7_wifi1(void) {
    // Connect event handlers for small screen
    lv_obj_add_event_cb(ui_Button19, wifi_scan_btn_handler, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(ui_Button22, wifi_back_btn_handler, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(ui_Button20, wifi_connect_btn_handler, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(ui_Button21, wifi_cancel_btn_handler, LV_EVENT_CLICKED, NULL);
    
    // Set compact status messages for small screen
    if (wifi_is_initialized() && wifi_is_connected()) {
        lv_obj_add_state(ui_Switch1, LV_STATE_CHECKED);
        lv_label_set_text(ui_Label22, "WiFi: Connected");
        lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0x10B981), 0);
        start_wifi_strength_monitoring();
    } else if (wifi_is_initialized()) {
        lv_obj_add_state(ui_Switch1, LV_STATE_CHECKED);
        lv_label_set_text(ui_Label22, "WiFi: Ready");
        lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0x3B82F6), 0);
    } else {
        lv_obj_remove_state(ui_Switch1, LV_STATE_CHECKED);
        lv_label_set_text(ui_Label22, "WiFi: Off");
        lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0x6B7280), 0);
    }
    
    if (ethernet_is_connected()) {
        lv_obj_add_state(ui_Switch3, LV_STATE_CHECKED);
    } else {
        lv_obj_remove_state(ui_Switch3, LV_STATE_CHECKED);
    }
}
// Add to gui.c - Global WiFi strength tracking

// Global variables for WiFi strength
  int8_t current_wifi_rssi = -100;
  bool wifi_strength_monitoring = false;
  lv_timer_t *wifi_strength_timer = NULL;
int8_t wifi_get_current_rssi(void);
// Update WiFi strength globally
int8_t wifi_get_current_rssi(void) {
    if (!wifi_is_connected()) {
        return -100; // No signal
    }
    
    wifi_ap_record_t ap_info;
    esp_err_t ret = esp_wifi_sta_get_ap_info(&ap_info);
    
    if (ret == ESP_OK) {
        return ap_info.rssi;
    }
    
    return -100; // Error case
}
void update_global_wifi_strength(void) {
      current_wifi_rssi = wifi_get_current_rssi();
}

// Convert RSSI to slider value (0-100)
int rssi_to_slider_value(int8_t rssi) {
    // RSSI range: -100 (worst) to -30 (best)
    if (rssi >= -30) return 100;      // Excellent
    if (rssi <= -100) return 0;       // No signal
    
    // Linear mapping: -100 to -30 = 0 to 100
    return (int)((rssi + 100) * 100 / 70);
}

// Update Slider3 with WiFi strength
void update_wifi_strength_slider(void) {
    if (ui_Slider3 == NULL) return;
    
    update_global_wifi_strength();
    int slider_value = rssi_to_slider_value(current_wifi_rssi);
    
    // Set slider value
    lv_slider_set_value(ui_Slider3, slider_value, LV_ANIM_ON);
    
    // Optional: Color coding
    if (current_wifi_rssi > -50) {
        lv_obj_set_style_bg_color(ui_Slider3, lv_palette_main(LV_PALETTE_GREEN), LV_PART_INDICATOR);
    } else if (current_wifi_rssi > -70) {
        lv_obj_set_style_bg_color(ui_Slider3, lv_palette_main(LV_PALETTE_ORANGE), LV_PART_INDICATOR);
    } else {
        lv_obj_set_style_bg_color(ui_Slider3, lv_palette_main(LV_PALETTE_RED), LV_PART_INDICATOR);
    }
}

// Timer callback for WiFi strength monitoring
void wifi_strength_timer_cb(lv_timer_t * timer) {
    update_wifi_strength_slider();
}

// Start WiFi strength monitoring
void start_wifi_strength_monitoring(void) {
    if (wifi_strength_timer == NULL) {
        // Update every 3 seconds to reduce lag
        wifi_strength_timer = lv_timer_create(wifi_strength_timer_cb, 3000, NULL);
        wifi_strength_monitoring = true;
        ESP_LOGI("WIFI_GUI", "WiFi strength monitoring started");
    }
}

// Stop WiFi strength monitoring
void stop_wifi_strength_monitoring(void) {
    if (wifi_strength_timer != NULL) {
        lv_timer_del(wifi_strength_timer);
        wifi_strength_timer = NULL;
        wifi_strength_monitoring = false;
        
        // Reset slider to 0
        if (ui_Slider3) {
            lv_slider_set_value(ui_Slider3, 0, LV_ANIM_ON);
        }
    }
}

static bool ethernet_auto_connect = true;
static bool ethernet_connecting = false;

// Show/hide spinner with connection status
void set_ethernet_connecting_state(bool connecting) {
    ethernet_connecting = connecting;
    if (connecting) {
        lv_obj_remove_flag(ui_Spinner2, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(ui_Spinner2, LV_OBJ_FLAG_HIDDEN);
    }
}

// Auto connect function
void ethernet_auto_connect_handler(void) {
    ESP_LOGI("ETH_GUI", "Auto connecting Ethernet...");
    set_ethernet_connecting_state(true);
    
    // Check current status first
    eth_status_t status = ethernet_get_status();
    esp_err_t result = ESP_OK;
    
    if (status == ETH_CONNECTED) {
        ESP_LOGI("ETH_GUI", "Ethernet already connected");
    } else if (status == ETH_DISCONNECTED) {
        result = ethernet_connect();
    } else {
        // If connecting or error state, wait and try again
        vTaskDelay(pdMS_TO_TICKS(1000));
        result = ethernet_connect();
    }
    
    set_ethernet_connecting_state(false);
    
    if (result == ESP_OK || ethernet_is_connected()) {
        ESP_LOGI("ETH_GUI", "Ethernet auto connect successful");
        ethernet_connected = true ;
        show_message("Ethernet Connected Successfully!");
    } else {
        ESP_LOGE("ETH_GUI", "Ethernet auto connect failed");
        ethernet_connected = false;
        show_message("Ethernet Connection Failed!");
    }
}

// Manual connect with custom settings
void ethernet_manual_connect_handler(void) {
    const char *ip = lv_textarea_get_text(ui_TextArea9);
    const char *subnet = lv_textarea_get_text(ui_TextArea10);
    const char *gateway = lv_textarea_get_text(ui_TextArea8);
    const char *dns = lv_textarea_get_text(ui_TextArea11);
    
    ESP_LOGI("ETH_GUI", "Manual connect - IP: %s, Subnet: %s, Gateway: %s, DNS: %s", 
             ip, subnet, gateway, dns);
    
    set_ethernet_connecting_state(true);
    
    // Check current status first
    eth_status_t status = ethernet_get_status();
    esp_err_t result = ESP_OK;
    
    // Configure static IP if provided
    if (strlen(ip) > 0 && strlen(subnet) > 0 && strlen(gateway) > 0) {
        esp_netif_t *eth_netif = ethernet_get_netif();
        if (eth_netif) {
            esp_netif_dhcp_status_t dhcp_status;
            esp_netif_dhcpc_get_status(eth_netif, &dhcp_status);
            if (dhcp_status == ESP_NETIF_DHCP_STARTED) {
                esp_netif_dhcpc_stop(eth_netif);
            }
            
            esp_netif_ip_info_t ip_info;
            esp_netif_str_to_ip4(ip, &ip_info.ip);
            esp_netif_str_to_ip4(subnet, &ip_info.netmask);
            esp_netif_str_to_ip4(gateway, &ip_info.gw);
            
            esp_netif_set_ip_info(eth_netif, &ip_info);
            
            if (strlen(dns) > 0) {
                esp_netif_dns_info_t dns_info;
                esp_netif_str_to_ip4(dns, &dns_info.ip.u_addr.ip4);
                esp_netif_set_dns_info(eth_netif, ESP_NETIF_DNS_MAIN, &dns_info);
            }
        }
    }
    
    if (status == ETH_CONNECTED) {
        ESP_LOGI("ETH_GUI", "Ethernet already connected");
    } else if (status == ETH_DISCONNECTED) {
        result = ethernet_connect();
    } else {
        // If connecting or error state, wait and try again
        vTaskDelay(pdMS_TO_TICKS(1000));
        result = ethernet_connect();
    }
    
    set_ethernet_connecting_state(false);
    
    if (result == ESP_OK || ethernet_is_connected()) {
        ESP_LOGI("ETH_GUI", "Ethernet manual connect successful");
        show_message("Ethernet Connected with Custom Settings!");
    } else {
        ESP_LOGE("ETH_GUI", "Ethernet manual connect failed");
        show_message("Ethernet Connection Failed!");
    }
}


// Switch event handler
void ui_event_Switch2(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        ethernet_auto_connect = lv_obj_has_state(ui_Switch2, LV_STATE_CHECKED);
        ESP_LOGI("ETH_GUI", "Auto connect %s", ethernet_auto_connect ? "enabled" : "disabled");
        
        if (ethernet_auto_connect) {
            // Auto connect immediately when enabled
            ethernet_auto_connect_handler();
        }
    }
}

// Connect button handler
void ui_event_Button25(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        if (ethernet_connecting) {
            ESP_LOGW("ETH_GUI", "Connection already in progress");
            return;
        }
        
        if (ethernet_auto_connect) {
            ethernet_auto_connect_handler();
        } else {
            ethernet_manual_connect_handler();
        }
    }
}

// Back button handler
// void ui_event_Button24(lv_event_t * e) {
//     if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
//         lv_scr_load(ui_Screen2); // Navigate back to main screen
//     }
// }

// // Keyboard handlers for text areas
// void ui_event_TextArea8(lv_event_t * e) {
//     if (lv_event_get_code(e) == LV_EVENT_FOCUSED) {
//         lv_obj_remove_flag(ui_Keyboard5, LV_OBJ_FLAG_HIDDEN);
//         lv_keyboard_set_textarea(ui_Keyboard5, ui_TextArea8);
//     }
// }

// void ui_event_TextArea9(lv_event_t * e) {
//     if (lv_event_get_code(e) == LV_EVENT_FOCUSED) {
//         lv_obj_remove_flag(ui_Keyboard5, LV_OBJ_FLAG_HIDDEN);
//         lv_keyboard_set_textarea(ui_Keyboard5, ui_TextArea9);
//     }
// }

// void ui_event_TextArea10(lv_event_t * e) {
//     if (lv_event_get_code(e) == LV_EVENT_FOCUSED) {
//         lv_obj_remove_flag(ui_Keyboard5, LV_OBJ_FLAG_HIDDEN);
//         lv_keyboard_set_textarea(ui_Keyboard5, ui_TextArea10);
//     }
// }

// void ui_event_TextArea11(lv_event_t * e) {
//     if (lv_event_get_code(e) == LV_EVENT_FOCUSED) {
//         lv_obj_remove_flag(ui_Keyboard5, LV_OBJ_FLAG_HIDDEN);
//         lv_keyboard_set_textarea(ui_Keyboard5, ui_TextArea11);
//     }
// }

// Initialize Screen 8 Ethernet functionality
void init_screen8_ethernet(void) {
    // Set initial switch state
    if (ethernet_auto_connect) {
        lv_obj_add_state(ui_Switch2, LV_STATE_CHECKED);
    }
    
    // Connect event handlers
    lv_obj_add_event_cb(ui_Switch2, ui_event_Switch2, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(ui_Button25, ui_event_Button25, LV_EVENT_CLICKED, NULL);
    
    // Hide spinner initially
    lv_obj_add_flag(ui_Spinner2, LV_OBJ_FLAG_HIDDEN);
    
    ESP_LOGI("ETH_GUI", "Screen 8 Ethernet functionality initialized");
}

// Add to gui.c - Screen 9 Settings Implementation

// Settings variables
// Add to gui.c - Screen 9 Settings Implementation

// Settings variables
static uint8_t current_brightness = 80;
static nvs_handle_t settings_nvs_handle;
static bool settings_nvs_initialized = false;

// Global variables for UI elements
lv_obj_t *ui_current_date_label = NULL;
lv_obj_t *ui_current_time_label = NULL;
lv_obj_t *ui_day_roller = NULL;
lv_obj_t *ui_month_roller = NULL;
lv_obj_t *ui_year_roller = NULL;
lv_obj_t *ui_hour_roller = NULL;
lv_obj_t *ui_minute_roller = NULL;
lv_obj_t *ui_second_roller = NULL;

// Initialize NVS for settings
void init_settings_nvs(void) {
    if (settings_nvs_initialized) return;
    
    esp_err_t err = nvs_open("settings", NVS_READWRITE, &settings_nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE("SETTINGS", "Error opening NVS handle: %s", esp_err_to_name(err));
        return;
    }
    
    // Load brightness
    size_t required_size = sizeof(uint8_t);
    nvs_get_blob(settings_nvs_handle, "brightness", &current_brightness, &required_size);
    
    settings_nvs_initialized = true;
    ESP_LOGI("SETTINGS", "Settings NVS initialized");
}

// Save brightness to NVS
void save_brightness_to_nvs(uint8_t brightness) {
    if (!settings_nvs_initialized) return;
    
    esp_err_t err = nvs_set_blob(settings_nvs_handle, "brightness", &brightness, sizeof(uint8_t));
    if (err == ESP_OK) {
        nvs_commit(settings_nvs_handle);
        current_brightness = brightness;
        ESP_LOGI("SETTINGS", "Brightness saved: %d", brightness);
    }
}

// Save date/time to NVS  
void save_datetime_to_nvs(struct tm *timeinfo) {
    if (!settings_nvs_initialized) return;
    
    esp_err_t err = nvs_set_blob(settings_nvs_handle, "datetime", timeinfo, sizeof(struct tm));
    if (err == ESP_OK) {
        nvs_commit(settings_nvs_handle);
        
        // Set system time
        time_t t = mktime(timeinfo);
        struct timeval now = { .tv_sec = t };
        settimeofday(&now, NULL);
        
        ESP_LOGI("SETTINGS", "Date/time saved and set");
    }
}

// Load saved date/time from NVS
bool load_datetime_from_nvs(struct tm *timeinfo) {
    if (!settings_nvs_initialized) return false;
    
    size_t required_size = sizeof(struct tm);
    esp_err_t err = nvs_get_blob(settings_nvs_handle, "datetime", timeinfo, &required_size);
    
    if (err == ESP_OK) {
        time_t t = mktime(timeinfo);
        struct timeval now = { .tv_sec = t };
        settimeofday(&now, NULL);
        return true;
    }
    return false;
}

// Date popup with rollers

void show_date_popup(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    // Create modal background
    lv_obj_t *modal_bg = lv_obj_create(ui_Screen9);
    lv_obj_set_size(modal_bg, 240, 320);
    lv_obj_set_style_bg_color(modal_bg, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(modal_bg, LV_OPA_50, 0);
    lv_obj_center(modal_bg);
    
    // Date picker popup - made smaller and more compact
    lv_obj_t *date_popup = lv_obj_create(modal_bg);
    lv_obj_set_scrollbar_mode(date_popup, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(date_popup, 220, 280);
    lv_obj_center(date_popup);
    lv_obj_set_style_radius(date_popup, 8, 0);
    
    // Title
    lv_obj_t *title = lv_label_create(date_popup);
    lv_label_set_text(title, "Set Date");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_14, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);
    
    // Rollers arranged more compactly
    ui_day_roller = lv_roller_create(date_popup);
    lv_obj_set_size(ui_day_roller, 50, 80);
    lv_obj_align(ui_day_roller, LV_ALIGN_CENTER, -60, -10);
    lv_roller_set_options(ui_day_roller, "01\n02\n03\n04\n05\n06\n07\n08\n09\n10\n11\n12\n13\n14\n15\n16\n17\n18\n19\n20\n21\n22\n23\n24\n25\n26\n27\n28\n29\n30\n31", LV_ROLLER_MODE_INFINITE);
    lv_roller_set_selected(ui_day_roller, 3, LV_ANIM_OFF);
    
    ui_month_roller = lv_roller_create(date_popup);
    lv_obj_set_size(ui_month_roller, 50, 80);
    lv_obj_align(ui_month_roller, LV_ALIGN_CENTER, 0, -10);
    lv_roller_set_options(ui_month_roller, "01\n02\n03\n04\n05\n06\n07\n08\n09\n10\n11\n12", LV_ROLLER_MODE_INFINITE);
    lv_roller_set_selected(ui_month_roller, 5, LV_ANIM_OFF);
    
    ui_year_roller = lv_roller_create(date_popup);
    lv_obj_set_size(ui_year_roller, 60, 80);
    lv_obj_align(ui_year_roller, LV_ALIGN_CENTER, 60, -10);
    lv_roller_set_options(ui_year_roller, "2020\n2021\n2022\n2023\n2024\n2025\n2026\n2027\n2028\n2029\n2030", LV_ROLLER_MODE_INFINITE);
    lv_roller_set_selected(ui_year_roller, 5, LV_ANIM_OFF);
    
    // Labels - smaller font
    lv_obj_t *day_label = lv_label_create(date_popup);
    lv_label_set_text(day_label, "Day");
    lv_obj_set_style_text_font(day_label, &lv_font_montserrat_10, 0);
    lv_obj_align(day_label, LV_ALIGN_CENTER, -60, -55);
    
    lv_obj_t *month_label = lv_label_create(date_popup);
    lv_label_set_text(month_label, "Month");
    lv_obj_set_style_text_font(month_label, &lv_font_montserrat_10, 0);
    lv_obj_align(month_label, LV_ALIGN_CENTER, 0, -55);
    
    lv_obj_t *year_label = lv_label_create(date_popup);
    lv_label_set_text(year_label, "Year");
    lv_obj_set_style_text_font(year_label, &lv_font_montserrat_10, 0);
    lv_obj_align(year_label, LV_ALIGN_CENTER, 60, -55);
    
    // Buttons - smaller and repositioned
    lv_obj_t *ok_btn = lv_button_create(date_popup);
    lv_obj_set_size(ok_btn, 80, 30);
    lv_obj_align(ok_btn, LV_ALIGN_BOTTOM_LEFT, 20, -15);
    lv_obj_set_style_bg_color(ok_btn, lv_color_hex(0x4CAF50), 0);
    
    lv_obj_t *ok_label = lv_label_create(ok_btn);
    lv_label_set_text(ok_label, "OK");
    lv_obj_set_style_text_font(ok_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(ok_label, lv_color_white(), 0);
    lv_obj_center(ok_label);
    lv_obj_add_event_cb(ok_btn, date_ok_handler, LV_EVENT_CLICKED, modal_bg);
    
    lv_obj_t *cancel_btn = lv_button_create(date_popup);
    lv_obj_set_size(cancel_btn, 80, 30);
    lv_obj_align(cancel_btn, LV_ALIGN_BOTTOM_RIGHT, -20, -15);
    lv_obj_set_style_bg_color(cancel_btn, lv_color_hex(0xF44336), 0);
    
    lv_obj_t *cancel_label = lv_label_create(cancel_btn);
    lv_label_set_text(cancel_label, "Cancel");
    lv_obj_set_style_text_font(cancel_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(cancel_label, lv_color_white(), 0);
    lv_obj_center(cancel_label);
    lv_obj_add_event_cb(cancel_btn, popup_cancel_handler, LV_EVENT_CLICKED, modal_bg);
}

// Time popup with rollers
void show_time_popup(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    // Create modal background
    lv_obj_t *modal_bg = lv_obj_create(ui_Screen9);
    lv_obj_set_size(modal_bg, 240, 320);
    lv_obj_set_style_bg_color(modal_bg, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(modal_bg, LV_OPA_50, 0);
    lv_obj_center(modal_bg);
    
    // Time picker popup
    lv_obj_t *time_popup = lv_obj_create(modal_bg);
    lv_obj_set_scrollbar_mode(time_popup, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(time_popup, 220, 280);
    lv_obj_center(time_popup);
    lv_obj_set_style_radius(time_popup, 8, 0);
    
    // Title
    lv_obj_t *title = lv_label_create(time_popup);
    lv_label_set_text(title, "Set Time");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_14, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);
    
    // Time rollers - more compact
    ui_hour_roller = lv_roller_create(time_popup);
    lv_obj_set_size(ui_hour_roller, 50, 80);
    lv_obj_align(ui_hour_roller, LV_ALIGN_CENTER, -60, -10);
    lv_roller_set_options(ui_hour_roller, "00\n01\n02\n03\n04\n05\n06\n07\n08\n09\n10\n11\n12\n13\n14\n15\n16\n17\n18\n19\n20\n21\n22\n23", LV_ROLLER_MODE_INFINITE);
    lv_roller_set_selected(ui_hour_roller, 10, LV_ANIM_OFF);
    
    ui_minute_roller = lv_roller_create(time_popup);
    lv_obj_set_size(ui_minute_roller, 50, 80);
    lv_obj_align(ui_minute_roller, LV_ALIGN_CENTER, 0, -10);
    lv_roller_set_options(ui_minute_roller, "00\n01\n02\n03\n04\n05\n06\n07\n08\n09\n10\n11\n12\n13\n14\n15\n16\n17\n18\n19\n20\n21\n22\n23\n24\n25\n26\n27\n28\n29\n30\n31\n32\n33\n34\n35\n36\n37\n38\n39\n40\n41\n42\n43\n44\n45\n46\n47\n48\n49\n50\n51\n52\n53\n54\n55\n56\n57\n58\n59", LV_ROLLER_MODE_INFINITE);
    lv_roller_set_selected(ui_minute_roller, 30, LV_ANIM_OFF);
    
    ui_second_roller = lv_roller_create(time_popup);
    lv_obj_set_size(ui_second_roller, 50, 80);
    lv_obj_align(ui_second_roller, LV_ALIGN_CENTER, 60, -10);
    lv_roller_set_options(ui_second_roller, "00\n01\n02\n03\n04\n05\n06\n07\n08\n09\n10\n11\n12\n13\n14\n15\n16\n17\n18\n19\n20\n21\n22\n23\n24\n25\n26\n27\n28\n29\n30\n31\n32\n33\n34\n35\n36\n37\n38\n39\n40\n41\n42\n43\n44\n45\n46\n47\n48\n49\n50\n51\n52\n53\n54\n55\n56\n57\n58\n59", LV_ROLLER_MODE_INFINITE);
    lv_roller_set_selected(ui_second_roller, 0, LV_ANIM_OFF);
    
    // Labels
    lv_obj_t *hour_label = lv_label_create(time_popup);
    lv_label_set_text(hour_label, "Hr");
    lv_obj_set_style_text_font(hour_label, &lv_font_montserrat_10, 0);
    lv_obj_align(hour_label, LV_ALIGN_CENTER, -60, -55);
    
    lv_obj_t *minute_label = lv_label_create(time_popup);
    lv_label_set_text(minute_label, "Min");
    lv_obj_set_style_text_font(minute_label, &lv_font_montserrat_10, 0);
    lv_obj_align(minute_label, LV_ALIGN_CENTER, 0, -55);
    
    lv_obj_t *second_label = lv_label_create(time_popup);
    lv_label_set_text(second_label, "Sec");
    lv_obj_set_style_text_font(second_label, &lv_font_montserrat_10, 0);
    lv_obj_align(second_label, LV_ALIGN_CENTER, 60, -55);
    
    // Buttons
    lv_obj_t *ok_btn = lv_button_create(time_popup);
    lv_obj_set_size(ok_btn, 80, 30);
    lv_obj_align(ok_btn, LV_ALIGN_BOTTOM_LEFT, 20, -15);
    lv_obj_set_style_bg_color(ok_btn, lv_color_hex(0x4CAF50), 0);
    
    lv_obj_t *ok_label = lv_label_create(ok_btn);
    lv_label_set_text(ok_label, "OK");
    lv_obj_set_style_text_font(ok_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(ok_label, lv_color_white(), 0);
    lv_obj_center(ok_label);
    lv_obj_add_event_cb(ok_btn, time_ok_handler, LV_EVENT_CLICKED, modal_bg);
    
    lv_obj_t *cancel_btn = lv_button_create(time_popup);
    lv_obj_set_size(cancel_btn, 80, 30);
    lv_obj_align(cancel_btn, LV_ALIGN_BOTTOM_RIGHT, -20, -15);
    lv_obj_set_style_bg_color(cancel_btn, lv_color_hex(0xF44336), 0);
    
    lv_obj_t *cancel_label = lv_label_create(cancel_btn);
    lv_label_set_text(cancel_label, "Cancel");
    lv_obj_set_style_text_font(cancel_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(cancel_label, lv_color_white(), 0);
    lv_obj_center(cancel_label);
    lv_obj_add_event_cb(cancel_btn, popup_cancel_handler, LV_EVENT_CLICKED, modal_bg);
}

// Event handlers for popups
void date_ok_handler(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    uint16_t day = lv_roller_get_selected(ui_day_roller) + 1;
    uint16_t month = lv_roller_get_selected(ui_month_roller) + 1;
    uint16_t year = 2020 + lv_roller_get_selected(ui_year_roller);
    
    struct tm timeinfo = {0};
    timeinfo.tm_mday = day;
    timeinfo.tm_mon = month - 1;
    timeinfo.tm_year = year - 1900;
    
    // Get current time to preserve it
    time_t now;
    struct tm current_time;
    time(&now);
    localtime_r(&now, &current_time);
    
    timeinfo.tm_hour = current_time.tm_hour;
    timeinfo.tm_min = current_time.tm_min;
    timeinfo.tm_sec = current_time.tm_sec;
    
    save_datetime_to_nvs(&timeinfo);
    
    // Update display label
    lv_label_set_text_fmt(ui_current_date_label, "%02d/%02d/%d", day, month, year);
    
    // Close popup
    lv_obj_t *modal_bg = (lv_obj_t*)lv_event_get_user_data(e);
    lv_obj_delete(modal_bg);
}

void time_ok_handler(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    uint16_t hour = lv_roller_get_selected(ui_hour_roller);
    uint16_t minute = lv_roller_get_selected(ui_minute_roller);
    uint16_t second = lv_roller_get_selected(ui_second_roller);
    
    struct tm timeinfo = {0};
    timeinfo.tm_hour = hour;
    timeinfo.tm_min = minute;
    timeinfo.tm_sec = second;
    
    // Get current date to preserve it
    time_t now;
    struct tm current_time;
    time(&now);
    localtime_r(&now, &current_time);
    
    timeinfo.tm_mday = current_time.tm_mday;
    timeinfo.tm_mon = current_time.tm_mon;
    timeinfo.tm_year = current_time.tm_year;
    
    save_datetime_to_nvs(&timeinfo);
    
    // Update display label
    lv_label_set_text_fmt(ui_current_time_label, "%02d:%02d:%02d", hour, minute, second);
    
    // Close popup
    lv_obj_t *modal_bg = (lv_obj_t*)lv_event_get_user_data(e);
    lv_obj_delete(modal_bg);
}

void popup_cancel_handler(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    lv_obj_t *modal_bg = (lv_obj_t*)lv_event_get_user_data(e);
    lv_obj_delete(modal_bg);
}

// Settings event handlers
void settings_back_handler(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        lv_scr_load(ui_Screen4);
    }
}

void brightness_changed(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        lv_obj_t *slider = lv_event_get_target(e);
        uint8_t brightness = (uint8_t)lv_slider_get_value(slider);
        
        // Apply brightness
        bsp_display_brightness_set(brightness);
        
        // Save to NVS
        save_brightness_to_nvs(brightness);
    }
}
// Add mode selection section to existing create_screen9_settings()
// Add mode selection section to existing create_screen9_settings()
void add_mode_selection_to_screen9(lv_obj_t *settings_container) {
    // Mode Selection Section - scaled down (positioned at Y=92, after time section)
    lv_obj_t *device_mode_section = lv_obj_create(settings_container);
    lv_obj_set_size(device_mode_section, 210, 35);
    lv_obj_align(device_mode_section, LV_ALIGN_TOP_MID, 0, 92); // Changed from 85 to 92
    lv_obj_set_style_bg_color(device_mode_section, lv_color_hex(0xFAFAFA), 0);
    lv_obj_set_style_radius(device_mode_section, 5, 0);
    
    lv_obj_t *device_mode_icon = lv_label_create(device_mode_section);
    lv_label_set_text(device_mode_icon, LV_SYMBOL_SETTINGS);
    lv_obj_set_style_text_font(device_mode_icon, &lv_font_montserrat_12, 0);
    lv_obj_align(device_mode_icon, LV_ALIGN_LEFT_MID, 8, 0);
    
    lv_obj_t *device_mode_label = lv_label_create(device_mode_section);
    lv_label_set_text(device_mode_label, "Mode");
    lv_obj_set_style_text_font(device_mode_label, &lv_font_montserrat_10, 0);
    lv_obj_align(device_mode_label, LV_ALIGN_LEFT_MID, 25, 0);
    
    device_mode_dropdown = lv_dropdown_create(device_mode_section);
    lv_obj_set_size(device_mode_dropdown, 80, 25);
    lv_obj_align(device_mode_dropdown, LV_ALIGN_RIGHT_MID, -8, 0);
    lv_dropdown_set_options(device_mode_dropdown, device_mode_options);
    lv_dropdown_set_selected(device_mode_dropdown, current_device_mode);

    // Set font for the dropdown button itself
    lv_obj_set_style_text_font(device_mode_dropdown, &lv_font_montserrat_10, 0);

    lv_obj_add_event_cb(device_mode_dropdown, device_mode_changed_handler, LV_EVENT_VALUE_CHANGED, NULL);
}

void device_mode_changed_handler(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        current_device_mode = lv_dropdown_get_selected(device_mode_dropdown);
        access_set_device_mode(current_device_mode);
        
        const char* mode_names[] = {"Server Only", "Manual Enroll"};
        ESP_LOGI("SETTINGS", "Device mode changed to: %s", mode_names[current_device_mode]);
        
        // Update UI based on mode
        update_ui_for_device_mode(current_device_mode);
    }
}
void update_ui_for_device_mode(uint8_t mode) {
    // This function will be called from gui.c to show/hide add user button
    extern void set_add_user_button_visibility(bool visible);
    
    if (mode == ACCESS_DEVICE_MODE_MANUAL) {
        set_add_user_button_visibility(true);  // Show add user button
        ESP_LOGI("UI", "Manual mode - Add user button enabled");
    } else {
        set_add_user_button_visibility(false); // Hide add user button
        ESP_LOGI("UI", "Server mode - Add user button disabled");
    }
}

void set_add_user_button_visibility(bool visible) {
    // Find the add user button if not already referenced
    // This assumes you have an add user button in Screen4 or wherever
    // You'll need to set add_user_button = your_button during UI init
    
    if (ui_Button5 != NULL) {
        if (visible) {
            lv_obj_remove_flag(ui_Button5, LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(add_user_card, LV_OBJ_FLAG_HIDDEN);
            ESP_LOGI("UI", "Add user button shown (Manual mode)");
        } else {
            lv_obj_add_flag(ui_Button5, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(add_user_card, LV_OBJ_FLAG_HIDDEN);
            ESP_LOGI("UI", "Add user button hidden (Server mode)");
        }
    }
}

// Mode selection event handler
void mode_changed_handler(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        current_mode = lv_dropdown_get_selected(mode_dropdown);
        
        // Save to access.c configuration
        access_set_communication_mode(current_mode);
        
        const char* mode_names[] = {"HTTPS", "MQTT", "HTTP"};
        ESP_LOGI("SETTINGS", "Communication mode changed to: %s", mode_names[current_mode]);
        
        // Update URL configuration button text based on mode
        if (url_config_btn) {
            lv_obj_t *btn_label = lv_obj_get_child(url_config_btn, 0);
            if (current_mode == ACCESS_MODE_MQTT) {
                lv_label_set_text(btn_label, "Config MQTT");
            } else {
                lv_label_set_text(btn_label, "Config URLs");
            }
        }
    }
}

// URL configuration popup
// Complete show_url_config_popup function with MQTT broker support
void show_url_config_popup(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    // Create modal background
    lv_obj_t *modal_bg = lv_obj_create(ui_Screen9);
    lv_obj_set_size(modal_bg, 600, 1024);
    lv_obj_set_style_bg_color(modal_bg, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(modal_bg, LV_OPA_50, 0);
    lv_obj_center(modal_bg);
    
    // URL configuration popup
    url_popup = lv_obj_create(modal_bg);
    lv_obj_set_size(url_popup, 580, 650);  // Increased height for MQTT broker
    lv_obj_center(url_popup);
    lv_obj_set_style_radius(url_popup, 20, 0);
    lv_obj_set_style_bg_color(url_popup, lv_color_white(), 0);
    
    // Title
    lv_obj_t *title = lv_label_create(url_popup);
    const char* mode_names[] = {"HTTPS", "MQTT", "HTTP"};
    lv_label_set_text_fmt(title, "Configure %s Settings", mode_names[current_mode]);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0x2196F3), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);
    
    int y_offset = 70;
    lv_obj_t *broker_input = NULL;  // Store reference for MQTT broker
    
    // For MQTT mode, show broker URL first
    if (current_mode == ACCESS_MODE_MQTT) {
        lv_obj_t *broker_label = lv_label_create(url_popup);
        lv_label_set_text(broker_label, "MQTT Broker URL:");
        lv_obj_set_style_text_font(broker_label, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(broker_label, lv_color_hex(0x333333), 0);
        lv_obj_align(broker_label, LV_ALIGN_TOP_LEFT, 20, y_offset);
        
        broker_input = lv_textarea_create(url_popup);
        lv_obj_set_size(broker_input, 540, 50);
        lv_obj_align(broker_input, LV_ALIGN_TOP_LEFT, 20, y_offset + 25);
        lv_textarea_set_text(broker_input, access_get_mqtt_broker_url());
        lv_textarea_set_one_line(broker_input, true);
        lv_obj_set_style_text_font(broker_input, &lv_font_montserrat_12, 0);
        
        y_offset += 85;
    }
    
    // Field labels based on mode
    const char* field_labels[4];
    if (current_mode == ACCESS_MODE_MQTT) {
        field_labels[0] = "1. Heartbeat Topic:";
        field_labels[1] = "2. User Count Topic:";
        field_labels[2] = "3. User Details Topic:";
        field_labels[3] = "4. Attendance Topic:";
    } else {
        field_labels[0] = "1. Heartbeat Server:";
        field_labels[1] = "2. Get User Count:";
        field_labels[2] = "3. Get User Details:";
        field_labels[3] = "4. Post Attendance:";
    }
    
    // Heartbeat URL/Topic
    lv_obj_t *heartbeat_label = lv_label_create(url_popup);
    lv_label_set_text(heartbeat_label, field_labels[0]);
    lv_obj_set_style_text_font(heartbeat_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(heartbeat_label, lv_color_hex(0x333333), 0);
    lv_obj_align(heartbeat_label, LV_ALIGN_TOP_LEFT, 20, y_offset);
    
    heartbeat_input = lv_textarea_create(url_popup);
    lv_obj_set_size(heartbeat_input, 540, 50);
    lv_obj_align(heartbeat_input, LV_ALIGN_TOP_LEFT, 20, y_offset + 25);
    lv_textarea_set_text(heartbeat_input, access_get_heartbeat_url());
    lv_textarea_set_one_line(heartbeat_input, true);
    lv_obj_set_style_text_font(heartbeat_input, &lv_font_montserrat_12, 0);
    y_offset += 80;
    
    // User Count URL/Topic
    lv_obj_t *usercount_label = lv_label_create(url_popup);
    lv_label_set_text(usercount_label, field_labels[1]);
    lv_obj_set_style_text_font(usercount_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(usercount_label, lv_color_hex(0x333333), 0);
    lv_obj_align(usercount_label, LV_ALIGN_TOP_LEFT, 20, y_offset);
    
    usercount_input = lv_textarea_create(url_popup);
    lv_obj_set_size(usercount_input, 540, 50);
    lv_obj_align(usercount_input, LV_ALIGN_TOP_LEFT, 20, y_offset + 25);
    lv_textarea_set_text(usercount_input, access_get_usercount_url());
    lv_textarea_set_one_line(usercount_input, true);
    lv_obj_set_style_text_font(usercount_input, &lv_font_montserrat_12, 0);
    y_offset += 80;
    
    // User Details URL/Topic
    lv_obj_t *userdetails_label = lv_label_create(url_popup);
    lv_label_set_text(userdetails_label, field_labels[2]);
    lv_obj_set_style_text_font(userdetails_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(userdetails_label, lv_color_hex(0x333333), 0);
    lv_obj_align(userdetails_label, LV_ALIGN_TOP_LEFT, 20, y_offset);
    
    userdetails_input = lv_textarea_create(url_popup);
    lv_obj_set_size(userdetails_input, 540, 50);
    lv_obj_align(userdetails_input, LV_ALIGN_TOP_LEFT, 20, y_offset + 25);
    lv_textarea_set_text(userdetails_input, access_get_userdetails_url());
    lv_textarea_set_one_line(userdetails_input, true);
    lv_obj_set_style_text_font(userdetails_input, &lv_font_montserrat_12, 0);
    y_offset += 80;
    
    // Attendance URL/Topic
    lv_obj_t *attendance_label = lv_label_create(url_popup);
    lv_label_set_text(attendance_label, field_labels[3]);
    lv_obj_set_style_text_font(attendance_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(attendance_label, lv_color_hex(0x333333), 0);
    lv_obj_align(attendance_label, LV_ALIGN_TOP_LEFT, 20, y_offset);
    
    attendance_input = lv_textarea_create(url_popup);
    lv_obj_set_size(attendance_input, 540, 50);
    lv_obj_align(attendance_input, LV_ALIGN_TOP_LEFT, 20, y_offset + 25);
    lv_textarea_set_text(attendance_input, access_get_attendance_url());
    lv_textarea_set_one_line(attendance_input, true);
    lv_obj_set_style_text_font(attendance_input, &lv_font_montserrat_12, 0);
    
    // Save button
    lv_obj_t *save_btn = lv_btn_create(url_popup);
    lv_obj_set_size(save_btn, 120, 50);
    lv_obj_align(save_btn, LV_ALIGN_BOTTOM_LEFT, 50, -30);
    lv_obj_set_style_bg_color(save_btn, lv_color_hex(0x4CAF50), 0);
    lv_obj_set_style_radius(save_btn, 8, 0);
    
    lv_obj_t *save_label = lv_label_create(save_btn);
    lv_label_set_text(save_label, "Save");
    lv_obj_set_style_text_font(save_label, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(save_label, lv_color_white(), 0);
    lv_obj_center(save_label);
    
    // Store broker_input reference in user_data for save function
    lv_obj_set_user_data(save_btn, broker_input);
    lv_obj_add_event_cb(save_btn, save_url_config, LV_EVENT_CLICKED, modal_bg);
    
    // Cancel button
    lv_obj_t *cancel_btn = lv_btn_create(url_popup);
    lv_obj_set_size(cancel_btn, 120, 50);
    lv_obj_align(cancel_btn, LV_ALIGN_BOTTOM_RIGHT, -50, -30);
    lv_obj_set_style_bg_color(cancel_btn, lv_color_hex(0xF44336), 0);
    lv_obj_set_style_radius(cancel_btn, 8, 0);
    
    lv_obj_t *cancel_label = lv_label_create(cancel_btn);
    lv_label_set_text(cancel_label, "Cancel");
    lv_obj_set_style_text_font(cancel_label, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(cancel_label, lv_color_white(), 0);
    lv_obj_center(cancel_label);
    lv_obj_add_event_cb(cancel_btn, close_url_popup, LV_EVENT_CLICKED, modal_bg);
}
// Save URL configuration
void save_url_config(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    // Get URLs from text areas
    const char *heartbeat = lv_textarea_get_text(heartbeat_input);
    const char *usercount = lv_textarea_get_text(usercount_input);
    const char *userdetails = lv_textarea_get_text(userdetails_input);
    const char *attendance = lv_textarea_get_text(attendance_input);
    
    // Save to access.c configuration
    access_set_heartbeat_url(heartbeat);
    access_set_usercount_url(usercount);
    access_set_userdetails_url(userdetails);
    access_set_attendance_url(attendance);
    
    ESP_LOGI("SETTINGS", "URLs saved successfully");
    
    // Close popup
    lv_obj_t *modal_bg = (lv_obj_t*)lv_event_get_user_data(e);
    lv_obj_delete(modal_bg);
}

// Close URL popup
void close_url_popup(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    lv_obj_t *modal_bg = (lv_obj_t*)lv_event_get_user_data(e);
    lv_obj_delete(modal_bg);
}
// Create Screen 9 Settings UI
void create_screen9_settings(void) {
    // Main container (240x320)
    ui_Screen9 = lv_obj_create(NULL);
    // lv_obj_remove_flag(ui_Screen9, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(ui_Screen9, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_bg_color(ui_Screen9, lv_color_hex(0xF5F5F5), 0);
    
    // Header - scaled down
    lv_obj_t *header = lv_obj_create(ui_Screen9);
    lv_obj_set_scrollbar_mode(header, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(header, 240, 35);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x2196F3), 0);
    lv_obj_set_style_radius(header, 0, 0);
    
    // Back button - smaller
    lv_obj_t *back_btn = lv_button_create(header);
    lv_obj_set_size(back_btn, 30, 25);
    lv_obj_align(back_btn, LV_ALIGN_LEFT_MID, 5, 0);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x1976D2), 0);
    
    lv_obj_t *back_label = lv_label_create(back_btn);
    lv_label_set_text(back_label, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_font(back_label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(back_label, lv_color_white(), 0);
    lv_obj_center(back_label);
    lv_obj_add_event_cb(back_btn, settings_back_handler, LV_EVENT_CLICKED, NULL);
    
    // Title
    lv_obj_t *title = lv_label_create(header);
    lv_label_set_text(title, "Settings");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_center(title);
    
    // Settings container - made scrollable for small screen
    lv_obj_t *settings_container = lv_obj_create(ui_Screen9);
    lv_obj_set_scrollbar_mode(settings_container, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_scroll_dir(settings_container, LV_DIR_VER);
    lv_obj_set_size(settings_container, 220, 280);
    lv_obj_align(settings_container, LV_ALIGN_TOP_MID, 0, 40);
    lv_obj_set_style_bg_color(settings_container, lv_color_white(), 0);
    lv_obj_set_style_radius(settings_container, 8, 0);
    lv_obj_set_style_shadow_width(settings_container, 5, 0);
    lv_obj_set_style_shadow_opa(settings_container, LV_OPA_20, 0);
    
    // Date Section - compact
    lv_obj_t *date_section = lv_obj_create(settings_container);
    lv_obj_set_scrollbar_mode(date_section, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(date_section, 210, 35);
    lv_obj_align(date_section, LV_ALIGN_TOP_MID, 0, 8);
    lv_obj_set_style_bg_color(date_section, lv_color_hex(0xFAFAFA), 0);
    lv_obj_set_style_radius(date_section, 5, 0);
    lv_obj_add_event_cb(date_section, show_date_popup, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t *date_icon = lv_label_create(date_section);
    lv_label_set_text(date_icon, LV_SYMBOL_SETTINGS);
    lv_obj_set_style_text_font(date_icon, &lv_font_montserrat_12, 0);
    lv_obj_align(date_icon, LV_ALIGN_LEFT_MID, 8, 0);
    
    lv_obj_t *date_label = lv_label_create(date_section);
    lv_label_set_text(date_label, "Date");
    lv_obj_set_style_text_font(date_label, &lv_font_montserrat_10, 0);
    lv_obj_align(date_label, LV_ALIGN_LEFT_MID, 25, 0);
    
    ui_current_date_label = lv_label_create(date_section);
    lv_label_set_text(ui_current_date_label, "04/06/2025");
    lv_obj_set_style_text_font(ui_current_date_label, &lv_font_montserrat_10, 0);
    lv_obj_align(ui_current_date_label, LV_ALIGN_RIGHT_MID, -8, 0);
    
    // Time Section - compact
    lv_obj_t *time_section = lv_obj_create(settings_container);
    lv_obj_set_scrollbar_mode(time_section, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(time_section, 210, 35);
    lv_obj_align(time_section, LV_ALIGN_TOP_MID, 0, 50);
    lv_obj_set_style_bg_color(time_section, lv_color_hex(0xFAFAFA), 0);
    lv_obj_set_style_radius(time_section, 5, 0);
    lv_obj_add_event_cb(time_section, show_time_popup, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t *time_icon = lv_label_create(time_section);
    lv_label_set_text(time_icon, LV_SYMBOL_SETTINGS);
    lv_obj_set_style_text_font(time_icon, &lv_font_montserrat_12, 0);
    lv_obj_align(time_icon, LV_ALIGN_LEFT_MID, 8, 0);
    
    lv_obj_t *time_label = lv_label_create(time_section);
    lv_obj_set_scrollbar_mode(time_label, LV_SCROLLBAR_MODE_OFF);
    lv_label_set_text(time_label, "Time");
    lv_obj_set_style_text_font(time_label, &lv_font_montserrat_10, 0);
    lv_obj_align(time_label, LV_ALIGN_LEFT_MID, 25, 0);
    
    ui_current_time_label = lv_label_create(time_section);
    lv_label_set_text(ui_current_time_label, "10:30:00");
    lv_obj_set_style_text_font(ui_current_time_label, &lv_font_montserrat_10, 0);
    lv_obj_align(ui_current_time_label, LV_ALIGN_RIGHT_MID, -8, 0);
    
    // Add mode selection first (at Y=92)
    add_mode_selection_to_screen9(settings_container);
    
    // Reset Sensor Section - compact (positioned after mode selection at Y=134)
    lv_obj_t *reset_section = lv_obj_create(settings_container);
    lv_obj_set_scrollbar_mode(reset_section, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(reset_section, 210, 35);
    lv_obj_align(reset_section, LV_ALIGN_TOP_MID, 0, 134);
    lv_obj_set_style_bg_color(reset_section, lv_color_hex(0xFFEBEE), 0); // Light red background
    lv_obj_set_style_radius(reset_section, 5, 0);
    lv_obj_add_event_cb(reset_section, show_reset_confirmation_popup, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t *reset_icon = lv_label_create(reset_section);
    lv_label_set_text(reset_icon, LV_SYMBOL_REFRESH);
    lv_obj_set_style_text_font(reset_icon, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(reset_icon, lv_color_hex(0xD32F2F), 0); // Red color
    lv_obj_align(reset_icon, LV_ALIGN_LEFT_MID, 8, 0);
    
    lv_obj_t *reset_label = lv_label_create(reset_section);
    lv_label_set_text(reset_label, "Reset Sensor");
    lv_obj_set_style_text_font(reset_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(reset_label, lv_color_hex(0xD32F2F), 0); // Red color
    lv_obj_align(reset_label, LV_ALIGN_LEFT_MID, 25, 0);
    
    lv_obj_t *reset_info = lv_label_create(reset_section);
    lv_label_set_text(reset_info, "Clear All");
    lv_obj_set_style_text_font(reset_info, &lv_font_montserrat_8, 0);
    lv_obj_set_style_text_color(reset_info, lv_color_hex(0x757575), 0); // Gray color
    lv_obj_align(reset_info, LV_ALIGN_RIGHT_MID, -8, 0);
    // add_entry_exit_mode_to_screen9(settings_container); 
    // add_timezone_section_to_screen9(settings_container);
}

// Event handler for reset confirmation popup
static void show_reset_confirmation_popup(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        // Create modal background
        lv_obj_t *modal_bg = lv_obj_create(lv_screen_active());
        lv_obj_set_size(modal_bg, LV_PCT(100), LV_PCT(100));
        lv_obj_set_style_bg_color(modal_bg, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(modal_bg, LV_OPA_50, 0);
        lv_obj_set_style_radius(modal_bg, 0, 0);
        lv_obj_set_style_border_width(modal_bg, 0, 0);
        
        // Create popup container
        lv_obj_t *popup = lv_obj_create(modal_bg);
        lv_obj_set_size(popup, 200, 150);
        lv_obj_center(popup);
        lv_obj_set_style_bg_color(popup, lv_color_white(), 0);
        lv_obj_set_style_radius(popup, 10, 0);
        lv_obj_set_style_shadow_width(popup, 10, 0);
        lv_obj_set_style_shadow_opa(popup, LV_OPA_30, 0);
        
        // Warning icon
        lv_obj_t *warning_icon = lv_label_create(popup);
        lv_label_set_text(warning_icon, LV_SYMBOL_WARNING);
        lv_obj_set_style_text_font(warning_icon, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(warning_icon, lv_color_hex(0xFF9800), 0);
        lv_obj_align(warning_icon, LV_ALIGN_TOP_MID, 0, 10);
        
        // Title
        lv_obj_t *title = lv_label_create(popup);
        lv_label_set_text(title, "Reset Sensor?");
        lv_obj_set_style_text_font(title, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(title, lv_color_hex(0x333333), 0);
        lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 35);
        
        // Message
        lv_obj_t *message = lv_label_create(popup);
        lv_label_set_text(message, "This will delete all\nfingerprints. Continue?");
        lv_obj_set_style_text_font(message, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(message, lv_color_hex(0x666666), 0);
        lv_obj_set_style_text_align(message, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(message, LV_ALIGN_CENTER, 0, 5);
        
        // Cancel button
        lv_obj_t *cancel_btn = lv_button_create(popup);
        lv_obj_set_size(cancel_btn, 70, 25);
        lv_obj_align(cancel_btn, LV_ALIGN_BOTTOM_LEFT, 15, -10);
        lv_obj_set_style_bg_color(cancel_btn, lv_color_hex(0x757575), 0);
        
        lv_obj_t *cancel_label = lv_label_create(cancel_btn);
        lv_label_set_text(cancel_label, "Cancel");
        lv_obj_set_style_text_font(cancel_label, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(cancel_label, lv_color_white(), 0);
        lv_obj_center(cancel_label);
        lv_obj_add_event_cb(cancel_btn, close_reset_popup, LV_EVENT_CLICKED, modal_bg);
        
        // Confirm button
        lv_obj_t *confirm_btn = lv_button_create(popup);
        lv_obj_set_size(confirm_btn, 70, 25);
        lv_obj_align(confirm_btn, LV_ALIGN_BOTTOM_RIGHT, -15, -10);
        lv_obj_set_style_bg_color(confirm_btn, lv_color_hex(0xD32F2F), 0);
        
        lv_obj_t *confirm_label = lv_label_create(confirm_btn);
        lv_label_set_text(confirm_label, "Reset");
        lv_obj_set_style_text_font(confirm_label, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(confirm_label, lv_color_white(), 0);
        lv_obj_center(confirm_label);
        lv_obj_add_event_cb(confirm_btn, confirm_reset_sensor, LV_EVENT_CLICKED, modal_bg);
    }
}

// Event handler to close popup
static void close_reset_popup(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        lv_obj_t *modal_bg = (lv_obj_t*)lv_event_get_user_data(e);
        lv_obj_delete(modal_bg);
    }
}

// Event handler to confirm reset
static void confirm_reset_sensor(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        lv_obj_t *modal_bg = (lv_obj_t*)lv_event_get_user_data(e);
        
        // Call the delete_all_fingers function
        esp_err_t result = delete_all_fingers();
        
        // Close the popup
        lv_obj_delete(modal_bg);
        
        // Show result message (optional)
        if (result == ESP_OK) {
            ESP_LOGI("SETTINGS", "Sensor reset completed successfully");
            // You can add a success message popup here if needed
        } else {
            ESP_LOGE("SETTINGS", "Sensor reset failed");
            // You can add an error message popup here if needed
        }
    }
}

// Your delete_all_fingers function (make sure this is declared in your header file)
// esp_err_t delete_all_fingers(void) {
//     uint8_t responseBuffer[16] = {0};
//     vTaskDelay(pdMS_TO_TICKS(1000));  // Optional delay before sending
    
//     uint8_t delete_all_cmd[] = {
//         0xEF, 0x01,              // Header
//         0x00, 0x00, 0x00, 0x00,  // Address
//         0x01,                    // Package identifier
//         0x00, 0x03,              // Package length (3 bytes)
//         0x0D,                    // Instruction code (delete all)
//         0x00, 0x11               // Checksum
//     };
    
//     send_uart_command(delete_all_cmd, sizeof(delete_all_cmd));
//     receive_uart_response(responseBuffer, 12);
    
//     ESP_LOGI("FINGERPRINT", "Delete all response:");
//     for (int i = 0; i < 12; i++) {
//         ESP_LOGI("FINGERPRINT", "%02X ", responseBuffer[i]);
//     }
    
//     return ESP_OK;
// }
void init_device_mode_ui_controls(void) {
    // Set initial visibility based on saved device mode
    uint8_t device_mode = access_get_device_mode();
    update_ui_for_device_mode(device_mode);
    
    ESP_LOGI("UI", "Device mode UI controls initialized: %s", 
             access_get_device_mode_string());
}
void set_add_user_button_reference(lv_obj_t *button) {
    add_user_button = button;
    ESP_LOGI("UI", "Add user button reference set");
}
// Initialize Screen 9
void init_screen9_settings(void) {
    init_settings_nvs();
    create_screen9_settings();
    
    // Load saved datetime on startup
       current_mode = access_get_communication_mode();
        current_device_mode = access_get_device_mode();

    if (mode_dropdown) {
        lv_dropdown_set_selected(mode_dropdown, current_mode);
    }
     if (device_mode_dropdown) {
        lv_dropdown_set_selected(device_mode_dropdown, current_device_mode);
    }
     update_ui_for_device_mode(current_device_mode);
    // Load saved datetime on startup
    struct tm saved_time;
    if (load_datetime_from_nvs(&saved_time)) {
        ESP_LOGI("SETTINGS", "Loaded saved date/time from NVS");
        
        // Update display labels with loaded time
        lv_label_set_text_fmt(ui_current_date_label, "%02d/%02d/%d", 
                              saved_time.tm_mday, saved_time.tm_mon + 1, saved_time.tm_year + 1900);
        lv_label_set_text_fmt(ui_current_time_label, "%02d:%02d:%02d", 
                              saved_time.tm_hour, saved_time.tm_min, saved_time.tm_sec);
    }
    
    // Apply saved brightness
    // if (current_brightness > 0) {
    //     bsp_display_brightness_set(current_brightness);
    // }
    init_timezone_settings();
    ESP_LOGI("SETTINGS", "Screen 9 settings with mode selection initialized");
}


// Add this function to gui.c - RFID scanning popup
void show_rfid_scan_popup(user_data_t *user) {
    if (rfid_scan_popup != NULL) {
        lv_obj_delete(rfid_scan_popup);
        rfid_scan_popup = NULL;
    }
    
    current_rfid_user = user;
    rfid_scan_in_progress = true;
    
    // Create modal background
    lv_obj_t *modal_bg = lv_obj_create(ui_Screen3);
    lv_obj_set_size(modal_bg, 600, 1024);
    lv_obj_set_style_bg_color(modal_bg, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(modal_bg, LV_OPA_50, 0);
    lv_obj_center(modal_bg);
    
    // RFID scan popup
    rfid_scan_popup = lv_obj_create(modal_bg);
    lv_obj_set_size(rfid_scan_popup, 450, 350);
    lv_obj_center(rfid_scan_popup);
    lv_obj_set_style_radius(rfid_scan_popup, 20, 0);
    lv_obj_set_style_bg_color(rfid_scan_popup, lv_color_white(), 0);
    
    // Header
    lv_obj_t *header = lv_obj_create(rfid_scan_popup);
    lv_obj_set_size(header, 450, 60);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x2196F3), 0);
    lv_obj_set_style_radius(header, 20, 0);
    
    lv_obj_t *title = lv_label_create(header);
    lv_label_set_text(title, "RFID Card Registration");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_center(title);
    
    // User info
    lv_obj_t *user_info = lv_label_create(rfid_scan_popup);
    lv_label_set_text_fmt(user_info, "User: %s\nID: %s", user->name, user->user_id);
    lv_obj_set_style_text_font(user_info, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(user_info, lv_color_hex(0x1F2937), 0);
    lv_obj_align(user_info, LV_ALIGN_TOP_MID, 0, 80);
    lv_obj_set_style_text_align(user_info, LV_TEXT_ALIGN_CENTER, 0);
    
    // RFID card icon
    lv_obj_t *card_icon = lv_label_create(rfid_scan_popup);
    lv_label_set_text(card_icon, LV_SYMBOL_SD_CARD);
    lv_obj_set_style_text_font(card_icon, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(card_icon, lv_color_hex(0x2196F3), 0);
    lv_obj_align(card_icon, LV_ALIGN_CENTER, 0, -10);
    
    // Instruction text
    lv_obj_t *instruction = lv_label_create(rfid_scan_popup);
    lv_label_set_text(instruction, "Please tap your RFID card\non the reader now");
    lv_obj_set_style_text_font(instruction, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(instruction, lv_color_hex(0x6B7280), 0);
    lv_obj_align(instruction, LV_ALIGN_CENTER, 0, 50);
    lv_obj_set_style_text_align(instruction, LV_TEXT_ALIGN_CENTER, 0);
    
    // Status label (for success/error messages)
    lv_obj_t *status_label = lv_label_create(rfid_scan_popup);
    lv_label_set_text(status_label, "Waiting for card...");
    lv_obj_set_style_text_font(status_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(status_label, lv_color_hex(0xF59E0B), 0);
    lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -80);
    lv_obj_set_style_text_align(status_label, LV_TEXT_ALIGN_CENTER, 0);
    
    // Cancel button
    lv_obj_t *cancel_btn = lv_button_create(rfid_scan_popup);
    lv_obj_set_size(cancel_btn, 120, 40);
    lv_obj_align(cancel_btn, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_obj_set_style_bg_color(cancel_btn, lv_color_hex(0x6B7280), 0);
    lv_obj_set_style_radius(cancel_btn, 8, 0);
    
    lv_obj_t *cancel_label = lv_label_create(cancel_btn);
    lv_label_set_text(cancel_label, "Cancel");
    lv_obj_set_style_text_color(cancel_label, lv_color_white(), 0);
    lv_obj_center(cancel_label);
    lv_obj_add_event_cb(cancel_btn, cancel_rfid_scan_handler, LV_EVENT_CLICKED, modal_bg);
    
    ESP_LOGI("RFID_SCAN", "RFID scan popup shown for user: %s", user->name);
}

// Add this function to gui.c - Cancel RFID scan
void cancel_rfid_scan_handler(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    lv_obj_t *modal_bg = (lv_obj_t*)lv_event_get_user_data(e);
    lv_obj_delete(modal_bg);
    rfid_scan_popup = NULL;
    rfid_scan_in_progress = false;
    current_rfid_user = NULL;
    
    ESP_LOGI("RFID_SCAN", "RFID scan cancelled");
}

// Add this function to gui.c - Update RFID scan status
void update_rfid_scan_status(const char *message, bool is_success) {
    if (rfid_scan_popup == NULL) return;
    
    // Find status label in popup
    lv_obj_t *status_label = NULL;
    for (uint32_t i = 0; i < lv_obj_get_child_count(rfid_scan_popup); i++) {
        lv_obj_t *child = lv_obj_get_child(rfid_scan_popup, i);
        if (lv_obj_check_type(child, &lv_label_class)) {
            // Check if it's positioned at bottom (status label)
            if (lv_obj_get_y(child) > 200) {
                status_label = child;
                break;
            }
        }
    }
    
    if (status_label != NULL) {
        lv_label_set_text(status_label, message);
        if (is_success) {
            lv_obj_set_style_text_color(status_label, lv_color_hex(0x10B981), 0); // Green
        } else {
            lv_obj_set_style_text_color(status_label, lv_color_hex(0xEF4444), 0); // Red
        }
    }
}

// Add this function to gui.c - Complete RFID registration
void complete_rfid_registration(uint32_t card_number) {
    if (!rfid_scan_in_progress || current_rfid_user == NULL) return;
    
    // Convert card number to string
    char card_str[16];
    snprintf(card_str, sizeof(card_str), "%u", card_number);
    
    // Check if card is already used by another user
    for (uint32_t i = 0; i < user_count; i++) {
        if (strcmp(users[i].rfid, card_str) == 0 && 
            strcmp(users[i].user_id, current_rfid_user->user_id) != 0) {
            update_rfid_scan_status("Card already registered!", false);
            return;
        }
    }
    
    // Update user's RFID
    strncpy(current_rfid_user->rfid, card_str, sizeof(current_rfid_user->rfid) - 1);
    current_rfid_user->rfid[sizeof(current_rfid_user->rfid) - 1] = '\0';
    
    // Save to SPIFFS
    save_users_to_spiffs();
    update_user_data_timestamp(current_rfid_user->user_id);
    
    ESP_LOGI("RFID_SCAN", "✅ RFID card %s registered for user: %s", 
             card_str, current_rfid_user->name);
    
    // Show success message
    update_rfid_scan_status("✅ Card registered successfully!", true);
    
    // Auto-close after 2 seconds
    lv_timer_t *close_timer = lv_timer_create(close_rfid_popup_callback, 2000, NULL);
lv_timer_set_repeat_count(close_timer, 1);

}
static void close_rfid_popup_callback(lv_timer_t *timer)
{
    if (rfid_scan_popup != NULL) {
        lv_obj_delete(lv_obj_get_parent(rfid_scan_popup));
        rfid_scan_popup = NULL;
        rfid_scan_in_progress = false;
        current_rfid_user = NULL;

        // Refresh user list to show new RFID
        if (search_active) {
            search_users(search_term);
        } else {
            apply_user_filter();
        }
    }
}
lv_obj_t *entry_mode_dropdown = NULL;
lv_obj_t *exit_mode_dropdown = NULL;

void entry_mode_changed_handler(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        current_entry_mode = lv_dropdown_get_selected(entry_mode_dropdown);
        const char* mode_names[] = {"Fingerprint", "RFID", "QR Code"};
        ESP_LOGI("SETTINGS", "Entry mode changed to: %s", mode_names[current_entry_mode]);
    }
}

void exit_mode_changed_handler(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        current_exit_mode = lv_dropdown_get_selected(exit_mode_dropdown);
        const char* mode_names[] = {"RFID", "QR Code", "Manual Key"};
        ESP_LOGI("SETTINGS", "Exit mode changed to: %s", mode_names[current_exit_mode]);
    }
}
uint8_t get_entry_mode(void) {
    return current_entry_mode;
}

uint8_t get_exit_mode(void) {
    return current_exit_mode;
}

void add_entry_exit_mode_to_screen9(lv_obj_t *settings_container) {
    // Entry Mode Section (Fingerprint is default)
    lv_obj_t *entry_section = lv_obj_create(settings_container);
    lv_obj_set_size(entry_section, 560, 80);
    lv_obj_align(entry_section, LV_ALIGN_TOP_MID, 0, 585);
    lv_obj_set_style_bg_color(entry_section, lv_color_hex(0xFAFAFA), 0);
    lv_obj_set_style_radius(entry_section, 10, 0);
    
    lv_obj_t *entry_icon = lv_label_create(entry_section);
    lv_label_set_text(entry_icon, LV_SYMBOL_RIGHT);
    lv_obj_set_style_text_font(entry_icon, &lv_font_montserrat_18, 0);
    lv_obj_align(entry_icon, LV_ALIGN_LEFT_MID, 15, 0);
    
    lv_obj_t *entry_label = lv_label_create(entry_section);
    lv_label_set_text(entry_label, "Entry Mode");
    lv_obj_set_style_text_font(entry_label, &lv_font_montserrat_16, 0);
    lv_obj_align(entry_label, LV_ALIGN_LEFT_MID, 50, 0);
    
    entry_mode_dropdown = lv_dropdown_create(entry_section);
    lv_obj_set_size(entry_mode_dropdown, 120, 40);
    lv_obj_align(entry_mode_dropdown, LV_ALIGN_RIGHT_MID, -15, 0);
    lv_dropdown_set_options(entry_mode_dropdown, entry_mode_options);
    lv_dropdown_set_selected(entry_mode_dropdown, current_entry_mode);
    lv_obj_add_event_cb(entry_mode_dropdown, entry_mode_changed_handler, LV_EVENT_VALUE_CHANGED, NULL);
    
    // Exit Mode Section (No fingerprint option)
    lv_obj_t *exit_section = lv_obj_create(settings_container);
    lv_obj_set_size(exit_section, 560, 80);
    lv_obj_align(exit_section, LV_ALIGN_TOP_MID, 0, 680);
    lv_obj_set_style_bg_color(exit_section, lv_color_hex(0xFAFAFA), 0);
    lv_obj_set_style_radius(exit_section, 10, 0);
    
    lv_obj_t *exit_icon = lv_label_create(exit_section);
    lv_label_set_text(exit_icon, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_font(exit_icon, &lv_font_montserrat_18, 0);
    lv_obj_align(exit_icon, LV_ALIGN_LEFT_MID, 15, 0);
    
    lv_obj_t *exit_label = lv_label_create(exit_section);
    lv_label_set_text(exit_label, "Exit Mode");
    lv_obj_set_style_text_font(exit_label, &lv_font_montserrat_16, 0);
    lv_obj_align(exit_label, LV_ALIGN_LEFT_MID, 50, 0);
    
    exit_mode_dropdown = lv_dropdown_create(exit_section);
    lv_obj_set_size(exit_mode_dropdown, 120, 40);
    lv_obj_align(exit_mode_dropdown, LV_ALIGN_RIGHT_MID, -15, 0);
    lv_dropdown_set_options(exit_mode_dropdown, exit_mode_options);
    lv_dropdown_set_selected(exit_mode_dropdown, current_exit_mode);
    lv_obj_add_event_cb(exit_mode_dropdown, exit_mode_changed_handler, LV_EVENT_VALUE_CHANGED, NULL);
}



// Function declarations


// Timezone change handler
void timezone_changed_handler(lv_event_t *e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        current_timezone = lv_dropdown_get_selected(timezone_dropdown);
        
        ESP_LOGI("SETTINGS", "Timezone changed to: %s", timezone_names[current_timezone]);
        
        // Apply the timezone immediately
        apply_timezone_setting(current_timezone);
        
        // Save to NVS
        save_timezone_to_nvs(current_timezone);
        
        // Update the current time display immediately
        struct tm timeinfo;
        time_t now;
        time(&now);
        localtime_r(&now, &timeinfo);
        
        if (ui_current_time_label) {
            lv_label_set_text_fmt(ui_current_time_label, "%02d:%02d:%02d", 
                                  timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
        }
        if (ui_current_date_label) {
            lv_label_set_text_fmt(ui_current_date_label, "%02d/%02d/%d", 
                                  timeinfo.tm_mday, timeinfo.tm_mon + 1, timeinfo.tm_year + 1900);
        }
    }
}
void init_timezone_settings(void) {
    // Load saved timezone from NVS
    current_timezone = load_timezone_from_nvs();
    
    // Apply the loaded timezone
    apply_timezone_setting(current_timezone);
    
    ESP_LOGI("SETTINGS", "Timezone settings initialized: %s", timezone_names[current_timezone]);
}

// Apply timezone setting
void apply_timezone_setting(uint8_t timezone_index) {
    if (timezone_index >= 3) {
        ESP_LOGW("SETTINGS", "Invalid timezone index: %d", timezone_index);
        return;
    }
    
    // Set the timezone environment variable
    setenv("TZ", timezone_strings[timezone_index], 1);
    tzset(); // Apply the timezone change
    
    ESP_LOGI("SETTINGS", "Applied timezone: %s (%s)", 
             timezone_names[timezone_index], timezone_strings[timezone_index]);
}

// Save timezone to NVS
void save_timezone_to_nvs(uint8_t timezone) {
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open("settings", NVS_READWRITE, &nvs_handle);
    if (err == ESP_OK) {
        err = nvs_set_u8(nvs_handle, "timezone", timezone);
        if (err == ESP_OK) {
            nvs_commit(nvs_handle);
            ESP_LOGI("SETTINGS", "Timezone saved to NVS: %s", timezone_names[timezone]);
        } else {
            ESP_LOGE("SETTINGS", "Failed to save timezone to NVS");
        }
        nvs_close(nvs_handle);
    }
}

// Load timezone from NVS
uint8_t load_timezone_from_nvs(void) {
    nvs_handle_t nvs_handle;
    uint8_t timezone = TIMEZONE_INDIA; // Default
    
    esp_err_t err = nvs_open("settings", NVS_READONLY, &nvs_handle);
    if (err == ESP_OK) {
        err = nvs_get_u8(nvs_handle, "timezone", &timezone);
        if (err == ESP_OK) {
            ESP_LOGI("SETTINGS", "Loaded timezone from NVS: %s", timezone_names[timezone]);
        } else if (err == ESP_ERR_NVS_NOT_FOUND) {
            ESP_LOGI("SETTINGS", "Timezone not found in NVS, using default: %s", timezone_names[timezone]);
        }
        nvs_close(nvs_handle);
    }
    
    // Validate the loaded timezone
    if (timezone >= 3) {
        ESP_LOGW("SETTINGS", "Invalid timezone in NVS, using default");
        timezone = TIMEZONE_INDIA;
    }
    
    return timezone;
}

// Get current timezone (for external access)
uint8_t get_current_timezone(void) {
    return current_timezone;
}

// Add timezone section to settings screen
void add_timezone_section_to_screen9(lv_obj_t *settings_container) {
    // Timezone Section
    lv_obj_t *timezone_section = lv_obj_create(settings_container);
    lv_obj_set_size(timezone_section, 560, 80);
    lv_obj_align(timezone_section, LV_ALIGN_TOP_MID, 0, 775); // Position after exit mode section
    lv_obj_set_style_bg_color(timezone_section, lv_color_hex(0xFAFAFA), 0);
    lv_obj_set_style_radius(timezone_section, 10, 0);
    
    // Timezone icon
    lv_obj_t *timezone_icon = lv_label_create(timezone_section);
    lv_label_set_text(timezone_icon, LV_SYMBOL_GPS); // Using GPS symbol for timezone
    lv_obj_set_style_text_font(timezone_icon, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(timezone_icon, lv_color_hex(0x2196F3), 0);
    lv_obj_align(timezone_icon, LV_ALIGN_LEFT_MID, 15, 0);
    
    // Timezone label
    lv_obj_t *timezone_label = lv_label_create(timezone_section);
    lv_label_set_text(timezone_label, "Timezone");
    lv_obj_set_style_text_font(timezone_label, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(timezone_label, lv_color_hex(0x1F2937), 0);
    lv_obj_align(timezone_label, LV_ALIGN_LEFT_MID, 50, 0);
    
    // Timezone dropdown
    timezone_dropdown = lv_dropdown_create(timezone_section);
    lv_obj_set_size(timezone_dropdown, 140, 40);
    lv_obj_align(timezone_dropdown, LV_ALIGN_RIGHT_MID, -15, 0);
    lv_dropdown_set_options(timezone_dropdown, timezone_options);
    lv_dropdown_set_selected(timezone_dropdown, current_timezone);
    lv_obj_add_event_cb(timezone_dropdown, timezone_changed_handler, LV_EVENT_VALUE_CHANGED, NULL);
    
    ESP_LOGI("SETTINGS", "Timezone section added to Screen9");
}

void show_connection_spinner(const char *status_text) {
    if (ui_Spinner3 != NULL) {
        lv_obj_remove_flag(ui_Spinner3, LV_OBJ_FLAG_HIDDEN);
    }
    
    if (ui_Label22 != NULL) {
        lv_label_set_text(ui_Label22, status_text);
        lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0xF59E0B), 0);
    }
    
    wifi_connection_in_progress = true;
}
// Hide connection spinner
void hide_connection_spinner(void) {
    if (ui_Spinner3 != NULL) {
        lv_obj_add_flag(ui_Spinner3, LV_OBJ_FLAG_HIDDEN);
    }
    
    wifi_connection_in_progress = false;
}
void show_password_error(const char *error_message) {
    // Find or create error label in password popup
    static lv_obj_t *error_label = NULL;
    
    if (error_label == NULL && ui_wifi_password_popup != NULL) {
        error_label = lv_label_create(ui_wifi_password_popup);
        lv_obj_set_size(error_label, 400, LV_SIZE_CONTENT);
        lv_obj_align(error_label, LV_ALIGN_CENTER, 0, 30);
        lv_obj_set_style_text_font(error_label, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_align(error_label, LV_TEXT_ALIGN_CENTER, 0);
    }
    
    if (error_label != NULL) {
        lv_label_set_text(error_label, error_message);
        lv_obj_set_style_text_color(error_label, lv_color_hex(0xEF4444), 0); // Red for errors
        lv_obj_remove_flag(error_label, LV_OBJ_FLAG_HIDDEN);
        
        // Auto-hide error after 5 seconds
        lv_timer_t *error_timer = lv_timer_create(error_timer_cb, 5000, error_label);
lv_timer_set_repeat_count(error_timer, 1);

    }
}
void ui_event_Switch3(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        bool eth_enabled = lv_obj_has_state(ui_Switch3, LV_STATE_CHECKED);
        
        if (eth_enabled) {
            ESP_LOGI("ETH_GUI", "Starting Ethernet...");
            // ethernet_start_driver();
            ethernet_connect();
        } else {
            ESP_LOGI("ETH_GUI", "Stopping Ethernet...");
            ethernet_stop();
        }
    }
}

static void error_timer_cb(lv_timer_t *timer) {
    lv_obj_t *label = (lv_obj_t *) lv_timer_get_user_data(timer);
    if (label != NULL) {
        lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
    }
    lv_timer_del(timer);
}

// Clear password error
void clear_password_error(void) {
    // Find error label and hide it
    if (ui_wifi_password_popup != NULL) {
        for (uint32_t i = 0; i < lv_obj_get_child_count(ui_wifi_password_popup); i++) {
            lv_obj_t *child = lv_obj_get_child(ui_wifi_password_popup, i);
            if (lv_obj_check_type(child, &lv_label_class)) {
                // Check if it's positioned at center (error label position)
                if (lv_obj_get_y(child) > 0) {
                    lv_obj_add_flag(child, LV_OBJ_FLAG_HIDDEN);
                }
            }
        }
    }
}

void wifi_connection_timer_cb(lv_timer_t *timer) {
    wifi_connection_data_t *conn_data = (wifi_connection_data_t*)lv_timer_get_user_data(timer);
    
    ESP_LOGI("WIFI_GUI", "Attempting connection to: %s", conn_data->ssid);
    
    // Attempt connection
    wifi_connect_result_t result = wifi_connect_with_result(conn_data->ssid, conn_data->password);
    
    // Handle connection result
    switch (result) {
        case WIFI_CONNECT_SUCCESS:
            ESP_LOGI("WIFI_GUI", "✅ WiFi connection successful");
            
            // Hide password popup
            lv_obj_add_flag(ui_wifi_password_popup, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(ui_Keyboard3, LV_OBJ_FLAG_HIDDEN);
            lv_textarea_set_text(ui_TextArea5, "");
            clear_password_error();
            
            // Update status
            lv_label_set_text(ui_Label22, "WiFi: Connected Successfully");
            lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0x10B981), 0); // Green
            
            // Start WiFi strength monitoring
            start_wifi_strength_monitoring();
            break;
            
        case WIFI_CONNECT_WRONG_PASSWORD:
            ESP_LOGE("WIFI_GUI", "  Wrong WiFi password");
            
            // Show error in password popup (don't hide popup)
            show_password_error("  Wrong password! Please try again.");
            
            // Clear password field and refocus
            lv_textarea_set_text(ui_TextArea5, "");
            lv_obj_add_state(ui_TextArea5, LV_STATE_FOCUSED);
            
            // Update status
            lv_label_set_text(ui_Label22, "WiFi: Authentication Failed");
            lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0xEF4444), 0); // Red
            break;
            
        case WIFI_CONNECT_NETWORK_NOT_FOUND:
            ESP_LOGE("WIFI_GUI", "  Network not found");
            
            show_password_error("  Network not found! Please scan again.");
            
            // Hide password popup
            lv_obj_add_flag(ui_wifi_password_popup, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(ui_Keyboard3, LV_OBJ_FLAG_HIDDEN);
            lv_textarea_set_text(ui_TextArea5, "");
            
            lv_label_set_text(ui_Label22, "WiFi: Network Not Found");
            lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0xEF4444), 0); // Red
            break;
            
        case WIFI_CONNECT_TIMEOUT:
            ESP_LOGE("WIFI_GUI", "  Connection timeout");
            
            show_password_error("  Connection timeout! Please try again.");
            
            lv_label_set_text(ui_Label22, "WiFi: Connection Timeout");
            lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0xF59E0B), 0); // Orange
            break;
            
        default:
            ESP_LOGE("WIFI_GUI", "  Unknown connection error");
            
            show_password_error("  Connection failed! Please try again.");
            
            lv_label_set_text(ui_Label22, "WiFi: Connection Failed");
            lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0xEF4444), 0); // Red
            break;
    }
    
    // Hide spinner and cleanup
    hide_connection_spinner();
    
    // Cleanup timer and data
    if (wifi_connection_timer != NULL) {
        lv_timer_del(wifi_connection_timer);
        wifi_connection_timer = NULL;
    }
    
    free(conn_data);
}
void modify_panel2_for_wifi_symbol(void) {
    if (ui_Panel2 == NULL) {
        ESP_LOGE("WIFI_SYMBOL", "Panel2 not found");
        return;
    }
    
    // Hide the existing slider
    if (ui_Slider3 != NULL) {
        lv_obj_add_flag(ui_Slider3, LV_OBJ_FLAG_HIDDEN);
    }
    
    // Clear panel background image
    lv_obj_set_style_bg_image_src(ui_Panel2, NULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    
    // Create WiFi symbol inside Panel2
    wifi_symbol_label = lv_label_create(ui_Panel2);
    lv_obj_set_width(wifi_symbol_label, LV_SIZE_CONTENT);
    lv_obj_set_height(wifi_symbol_label, LV_SIZE_CONTENT);
    lv_obj_center(wifi_symbol_label);
    
    // Set WiFi symbol
    lv_label_set_text(wifi_symbol_label, LV_SYMBOL_WIFI);
    lv_obj_set_style_text_font(wifi_symbol_label, &lv_font_montserrat_24, 0);
    
    // Initial update
    update_wifi_symbol();
    
    // Start timer
    wifi_symbol_timer = lv_timer_create(wifi_symbol_timer_cb, 5000, NULL);
    
    ESP_LOGI("WIFI_SYMBOL", "Panel2 modified for WiFi symbol");
}


// WiFi strength levels and corresponding colors
typedef enum {
    WIFI_STRENGTH_NONE = 0,     // No connection
    WIFI_STRENGTH_WEAK = 1,     // -100 to -80 dBm
    WIFI_STRENGTH_FAIR = 2,     // -80 to -60 dBm  
    WIFI_STRENGTH_GOOD = 3,     // -60 to -40 dBm
    WIFI_STRENGTH_EXCELLENT = 4 // -40 dBm and above
} wifi_strength_level_t;

// Convert RSSI to strength level
wifi_strength_level_t get_wifi_strength_level(int8_t rssi) {
    if (rssi >= -40) return WIFI_STRENGTH_EXCELLENT;
    if (rssi >= -60) return WIFI_STRENGTH_GOOD;
    if (rssi >= -80) return WIFI_STRENGTH_FAIR;
    if (rssi >= -100) return WIFI_STRENGTH_WEAK;
    return WIFI_STRENGTH_NONE;
}

// Get color for strength level
lv_color_t get_wifi_strength_color(wifi_strength_level_t level) {
    switch (level) {
        case WIFI_STRENGTH_EXCELLENT:
            return lv_color_hex(0x000000); // Green
        case WIFI_STRENGTH_GOOD:
            return lv_color_hex(0x000000); // Lime Green
        case WIFI_STRENGTH_FAIR:
            return lv_color_hex(0x000000); // Gold
        case WIFI_STRENGTH_WEAK:
            return lv_color_hex(0x000000); // Orange Red
        case WIFI_STRENGTH_NONE:
        default:
            return lv_color_hex(0x808080); // Gray
    }
}

// Update WiFi symbol based on current connection
void update_wifi_symbol(void) {
    if (wifi_symbol_label == NULL) return;
    
    if (!wifi_is_connected()) {
        // No WiFi connection - show grayed out symbol
        lv_label_set_text(wifi_symbol_label, LV_SYMBOL_WIFI);
        lv_obj_set_style_text_color(wifi_symbol_label, lv_color_hex(0x808080), 0); // Gray
        return;
    }
    
    // Get current WiFi strength
    update_global_wifi_strength(); // Your existing function
    wifi_strength_level_t level = get_wifi_strength_level(current_wifi_rssi);
    
    // Update symbol and color
    lv_label_set_text(wifi_symbol_label, LV_SYMBOL_WIFI);
    lv_obj_set_style_text_color(wifi_symbol_label, get_wifi_strength_color(level), 0);
    
    ESP_LOGI("WIFI_SYMBOL", "WiFi strength: %d dBm, Level: %d", current_wifi_rssi, level);
}

// Timer callback for WiFi symbol updates
void wifi_symbol_timer_cb(lv_timer_t * timer) {
    update_wifi_symbol();
}

// Initialize WiFi symbol in Screen2
void init_wifi_symbol_screen2(void) {
    if (ui_Screen2 == NULL) {
        ESP_LOGE("WIFI_SYMBOL", "Screen2 not initialized");
        return;
    }
    
    // Create WiFi symbol label (replace or modify existing Panel2)
    wifi_symbol_label = lv_label_create(ui_Screen2);
    lv_obj_set_width(wifi_symbol_label, LV_SIZE_CONTENT);
    lv_obj_set_height(wifi_symbol_label, LV_SIZE_CONTENT);
    lv_obj_set_x(wifi_symbol_label, 241);  // Same position as Panel2
    lv_obj_set_y(wifi_symbol_label, -483);
    lv_obj_set_align(wifi_symbol_label, LV_ALIGN_CENTER);
    
    // Set WiFi symbol
    lv_label_set_text(wifi_symbol_label, LV_SYMBOL_WIFI);
    lv_obj_set_style_text_font(wifi_symbol_label, &lv_font_montserrat_24, 0); // Large font
    
    // Initial update
    update_wifi_symbol();
    
    // Start timer for periodic updates (every 5 seconds)
    wifi_symbol_timer = lv_timer_create(wifi_symbol_timer_cb, 5000, NULL);
    
    ESP_LOGI("WIFI_SYMBOL", "WiFi symbol initialized in Screen2");
}

// Clean up WiFi symbol timer
void cleanup_wifi_symbol_screen2(void) {
    if (wifi_symbol_timer != NULL) {
        lv_timer_del(wifi_symbol_timer);
        wifi_symbol_timer = NULL;
    }
    wifi_symbol_label = NULL;
}

void init_interactive_wifi_symbol(void) {
    // Use the modify panel approach
    modify_panel2_for_wifi_symbol();
    
    // Add click event
    if (wifi_symbol_label != NULL) {
        lv_obj_add_flag(wifi_symbol_label, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(wifi_symbol_label, wifi_symbol_clicked, LV_EVENT_CLICKED, NULL);
    }
    
    ESP_LOGI("WIFI_SYMBOL", "Interactive WiFi symbol initialized");
}
void wifi_symbol_clicked(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        if (wifi_is_connected()) {
            // Show WiFi details popup or navigate to WiFi settings
            ESP_LOGI("WIFI_SYMBOL", "WiFi symbol clicked - RSSI: %d dBm", current_wifi_rssi);
            
            // Option 1: Show quick info
            char wifi_info[100];
            snprintf(wifi_info, sizeof(wifi_info), "WiFi Signal: %d dBm\nStatus: Connected", current_wifi_rssi);
            show_message(wifi_info);
            
            // Option 2: Navigate to WiFi settings
            // lv_scr_load(ui_Screen7);
        } else {
            show_message("WiFi Not Connected\nTap to open WiFi settings");
            // Optionally navigate to WiFi settings
            // lv_scr_load(ui_Screen7);
        }
    }
}

// Show remote unlock popup
void show_remote_unlock_popup(void* data) {
    if (current_popup != NULL) {
        lv_obj_del(current_popup);
        current_popup = NULL;
    }
    
    current_popup = lv_obj_create(lv_scr_act());
    lv_obj_set_scrollbar_mode(current_popup, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(current_popup, 200, 160);
    lv_obj_center(current_popup);
    lv_obj_set_style_bg_color(current_popup, lv_color_hex(0xF8F9FA), LV_PART_MAIN);
    lv_obj_set_style_border_width(current_popup, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(current_popup, 12, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(current_popup, 8, LV_PART_MAIN);
    lv_obj_set_style_shadow_color(current_popup, lv_color_hex(0x000000), LV_PART_MAIN);
    lv_obj_set_style_shadow_opa(current_popup, 80, LV_PART_MAIN);
    
    lv_obj_t *icon_label = lv_label_create(current_popup);
    lv_obj_set_style_text_font(icon_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(icon_label, lv_color_hex(0x28A745), 0); // Green
    lv_label_set_text(icon_label, LV_SYMBOL_OK);
    lv_obj_align(icon_label, LV_ALIGN_TOP_MID, 0, 15);
    
    lv_obj_t *name_label = lv_label_create(current_popup);
    lv_obj_set_style_text_font(name_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(name_label, lv_color_hex(0x212529), 0);
    lv_label_set_text(name_label, "Remote Access");
    lv_obj_align(name_label, LV_ALIGN_TOP_MID, 0, 50);
    lv_obj_set_width(name_label, 180);
    lv_obj_set_style_text_align(name_label, LV_TEXT_ALIGN_CENTER, 0);
    
    lv_obj_t *status_bg = lv_obj_create(current_popup);
    lv_obj_set_scrollbar_mode(status_bg, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(status_bg, 140, 30);
    lv_obj_align(status_bg, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_obj_set_style_bg_color(status_bg, lv_color_hex(0xD4EDDA), LV_PART_MAIN);
    lv_obj_set_style_border_width(status_bg, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(status_bg, 8, LV_PART_MAIN);
    
    lv_obj_t *status_label = lv_label_create(status_bg);
    lv_obj_set_style_text_font(status_label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(status_label, lv_color_hex(0x155724), 0);
    lv_label_set_text(status_label, "DOOR OPENED");
    lv_obj_center(status_label);
    
    lv_timer_t *close_timer = lv_timer_create(close_popup_timer_cb, 4000, NULL);
    lv_timer_set_repeat_count(close_timer, 1);
}

// Show remote lock popup
void show_remote_lock_popup(void* data) {
    if (current_popup != NULL) {
        lv_obj_del(current_popup);
        current_popup = NULL;
    }
    
    current_popup = lv_obj_create(lv_scr_act());
    lv_obj_set_scrollbar_mode(current_popup, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(current_popup, 200, 160);
    lv_obj_center(current_popup);
    lv_obj_set_style_bg_color(current_popup, lv_color_hex(0xF8F9FA), LV_PART_MAIN);
    lv_obj_set_style_border_width(current_popup, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(current_popup, 12, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(current_popup, 8, LV_PART_MAIN);
    lv_obj_set_style_shadow_color(current_popup, lv_color_hex(0x000000), LV_PART_MAIN);
    lv_obj_set_style_shadow_opa(current_popup, 80, LV_PART_MAIN);
    
    lv_obj_t *icon_label = lv_label_create(current_popup);
    lv_obj_set_style_text_font(icon_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(icon_label, lv_color_hex(0xDC3545), 0); // Red
    lv_label_set_text(icon_label, LV_SYMBOL_CLOSE);
    lv_obj_align(icon_label, LV_ALIGN_TOP_MID, 0, 15);
    
    lv_obj_t *name_label = lv_label_create(current_popup);
    lv_obj_set_style_text_font(name_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(name_label, lv_color_hex(0x212529), 0);
    lv_label_set_text(name_label, "System Status");
    lv_obj_align(name_label, LV_ALIGN_TOP_MID, 0, 50);
    lv_obj_set_width(name_label, 180);
    lv_obj_set_style_text_align(name_label, LV_TEXT_ALIGN_CENTER, 0);
    
    lv_obj_t *status_bg = lv_obj_create(current_popup);
    lv_obj_set_scrollbar_mode(status_bg, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(status_bg, 140, 30);
    lv_obj_align(status_bg, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_obj_set_style_bg_color(status_bg, lv_color_hex(0xF8D7DA), LV_PART_MAIN);
    lv_obj_set_style_border_width(status_bg, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(status_bg, 8, LV_PART_MAIN);
    
    lv_obj_t *status_label = lv_label_create(status_bg);
    lv_obj_set_style_text_font(status_label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(status_label, lv_color_hex(0x721C24), 0);
    lv_label_set_text(status_label, "DOOR CLOSED");
    lv_obj_center(status_label);
    
    lv_timer_t *close_timer = lv_timer_create(close_popup_timer_cb, 2000, NULL);
    lv_timer_set_repeat_count(close_timer, 1);
}