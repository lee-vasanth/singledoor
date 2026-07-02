#include "modes.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "gui.h"  // Include gui.h to get the actual user_data_t definition

static const char *TAG = "DOOR_MODES";

// Forward declarations for internal functions
static void update_entry_exit_modes_from_door_mode(uint8_t door_mode);
static access_result_t process_fingerprint_authentication(const char* finger_id_str);
static access_result_t process_rfid_authentication(const char* rfid_card);
static esp_err_t save_door_mode_to_nvs(void);
static esp_err_t load_door_mode_from_nvs(void);
static void log_access_attempt(const char* direction, authentication_method_t method, 
                              const char* credential, access_result_t result);

// Global variables for current modes (remove static since they're declared extern in gui.h)
static uint8_t current_door_mode = DOOR_MODE_FP_IN_RFID_OUT;  // Default mode
// Remove static from these since they're declared extern in gui.h:
uint8_t current_entry_mode = ENTRY_MODE_FINGERPRINT;   // Default entry
uint8_t current_exit_mode = EXIT_MODE_RFID;            // Default exit

// NVS key for storing door mode
static const char* NVS_DOOR_MODE_KEY = "door_mode";
static const char* NVS_NAMESPACE = "door_config";

// Door mode descriptions for logging and display
static const char* door_mode_descriptions[] = {
    "Fingerprint IN + RFID OUT",
    "Fingerprint/RFID IN + RFID OUT", 
    "Fingerprint IN + Switch OUT",
    "Fingerprint/RFID IN + Switch OUT"
};

static const char* entry_mode_descriptions[] = {
    "Fingerprint Only",
    "RFID Only", 
    "Fingerprint OR RFID",
    "Switch/Button"
};

static const char* exit_mode_descriptions[] = {
    "RFID Only",
    "Switch/Button",
    "Free Exit"
};

// ===========================================
// Door Mode Management Functions
// ===========================================

esp_err_t init_door_modes(void) {
    ESP_LOGI(TAG, "🚪 Initializing door mode system...");
    
    // Initialize NVS if needed
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    
    // Load saved door mode from NVS
    ret = load_door_mode_from_nvs();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Failed to load door mode from NVS, using default");
        // Set default mode
        set_door_mode(DOOR_MODE_FP_IN_RFID_OUT);
    }
    
    ESP_LOGI(TAG, "✅ Door mode system initialized");
    ESP_LOGI(TAG, "📋 Current door mode: %s", get_door_mode_description(current_door_mode));
    ESP_LOGI(TAG, "🔑 Entry method: %s", get_entry_mode_description(current_entry_mode));
    ESP_LOGI(TAG, "🚪 Exit method: %s", get_exit_mode_description(current_exit_mode));
    
    return ESP_OK;
}

esp_err_t set_door_mode(uint8_t mode) {
    if (mode >= DOOR_MODE_MAX) {
        ESP_LOGE(TAG, "❌ Invalid door mode: %d", mode);
        return ESP_ERR_INVALID_ARG;
    }
    
    ESP_LOGI(TAG, "🔄 Changing door mode from %d to %d", current_door_mode, mode);
    
    current_door_mode = mode;
    
    // Update entry and exit modes based on door mode
    update_entry_exit_modes_from_door_mode(mode);
    
    // Save to NVS
    esp_err_t ret = save_door_mode_to_nvs();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ Failed to save door mode to NVS");
        return ret;
    }
    
    ESP_LOGI(TAG, "✅ Door mode changed successfully");
    ESP_LOGI(TAG, "📋 New configuration:");
    ESP_LOGI(TAG, "   Door Mode: %s", get_door_mode_description(current_door_mode));
    ESP_LOGI(TAG, "   Entry: %s", get_entry_mode_description(current_entry_mode));
    ESP_LOGI(TAG, "   Exit: %s", get_exit_mode_description(current_exit_mode));
    
    return ESP_OK;
}

uint8_t get_door_mode(void) {
    return current_door_mode;
}

uint8_t get_entry_mode(void) {
    return current_entry_mode;
}

uint8_t get_exit_mode(void) {
    return current_exit_mode;
}

const char* get_door_mode_description(uint8_t mode) {
    if (mode >= DOOR_MODE_MAX) {
        return "Unknown Mode";
    }
    return door_mode_descriptions[mode];
}

const char* get_entry_mode_description(uint8_t mode) {
    if (mode >= ENTRY_MODE_MAX) {
        return "Unknown Entry";
    }
    return entry_mode_descriptions[mode];
}

const char* get_exit_mode_description(uint8_t mode) {
    if (mode >= EXIT_MODE_MAX) {
        return "Unknown Exit";
    }
    return exit_mode_descriptions[mode];
}

// ===========================================
// Mode Logic Functions
// ===========================================

// Remove static keyword from internal functions that are called by macros
static void update_entry_exit_modes_from_door_mode(uint8_t door_mode) {
    switch (door_mode) {
        case DOOR_MODE_FP_IN_RFID_OUT:
            current_entry_mode = ENTRY_MODE_FINGERPRINT;
            current_exit_mode = EXIT_MODE_RFID;
            break;
            
        case DOOR_MODE_FP_OR_RFID_IN_RFID_OUT:
            current_entry_mode = ENTRY_MODE_FP_OR_RFID;
            current_exit_mode = EXIT_MODE_RFID;
            break;
            
        case DOOR_MODE_FP_IN_SWITCH_OUT:
            current_entry_mode = ENTRY_MODE_FINGERPRINT;
            current_exit_mode = EXIT_MODE_SWITCH;
            break;
            
        case DOOR_MODE_FP_OR_RFID_IN_SWITCH_OUT:
            current_entry_mode = ENTRY_MODE_FP_OR_RFID;
            current_exit_mode = EXIT_MODE_SWITCH;
            break;
            
        default:
            ESP_LOGW(TAG, "⚠️ Unknown door mode %d, using default", door_mode);
            current_entry_mode = ENTRY_MODE_FINGERPRINT;
            current_exit_mode = EXIT_MODE_RFID;
            break;
    }
}

bool is_entry_method_allowed(authentication_method_t method) {
    switch (current_entry_mode) {
        case ENTRY_MODE_FINGERPRINT:
            return (method == AUTH_METHOD_FINGERPRINT);
            
        case ENTRY_MODE_RFID:
            return (method == AUTH_METHOD_RFID);
            
        case ENTRY_MODE_FP_OR_RFID:
            return (method == AUTH_METHOD_FINGERPRINT || method == AUTH_METHOD_RFID);
            
        case ENTRY_MODE_SWITCH:
            return (method == AUTH_METHOD_SWITCH);
            
        default:
            ESP_LOGW(TAG, "⚠️ Unknown entry mode %d", current_entry_mode);
            return false;
    }
}

bool is_exit_method_allowed(authentication_method_t method) {
    switch (current_exit_mode) {
        case EXIT_MODE_RFID:
            return (method == AUTH_METHOD_RFID);
            
        case EXIT_MODE_SWITCH:
            return (method == AUTH_METHOD_SWITCH);
            
        case EXIT_MODE_FREE:
            return true;  // Any method allowed for free exit
            
        default:
            ESP_LOGW(TAG, "⚠️ Unknown exit mode %d", current_exit_mode);
            return false;
    }
}

// ===========================================
// Authentication Processing Functions
// ===========================================

access_result_t process_entry_authentication(authentication_method_t method, const char* credential) {
    ESP_LOGI(TAG, "🔑 Processing ENTRY authentication: method=%d, credential=%s", 
             method, credential ? credential : "NULL");
    
    // Check if this authentication method is allowed for entry
    if (!is_entry_method_allowed(method)) {
        ESP_LOGW(TAG, "❌ Authentication method %d not allowed for entry in current mode", method);
        return ACCESS_DENIED_WRONG_METHOD;
    }
    
    // Process the authentication based on method
    access_result_t result = ACCESS_DENIED_INVALID_CREDENTIAL;
    
    switch (method) {
        case AUTH_METHOD_FINGERPRINT:
            ESP_LOGI(TAG, "👆 Processing fingerprint entry authentication");
            result = process_fingerprint_authentication(credential);
            break;
            
        case AUTH_METHOD_RFID:
            ESP_LOGI(TAG, "💳 Processing RFID entry authentication");
            result = process_rfid_authentication(credential);
            break;
            
        case AUTH_METHOD_SWITCH:
            ESP_LOGI(TAG, "🔘 Processing switch entry authentication");
            result = ACCESS_GRANTED;  // Switch is always valid if enabled
            break;
            
        default:
            ESP_LOGE(TAG, "❌ Unknown authentication method: %d", method);
            result = ACCESS_DENIED_UNKNOWN_METHOD;
            break;
    }
    
    // Log the result
    log_access_attempt("ENTRY", method, credential, result);
    
    return result;
}

access_result_t process_exit_authentication(authentication_method_t method, const char* credential) {
    ESP_LOGI(TAG, "🚪 Processing EXIT authentication: method=%d, credential=%s", 
             method, credential ? credential : "NULL");
    
    // Check if this authentication method is allowed for exit
    if (!is_exit_method_allowed(method)) {
        ESP_LOGW(TAG, "❌ Authentication method %d not allowed for exit in current mode", method);
        return ACCESS_DENIED_WRONG_METHOD;
    }
    
    // Process the authentication based on method
    access_result_t result = ACCESS_DENIED_INVALID_CREDENTIAL;
    
    switch (method) {
        case AUTH_METHOD_RFID:
            ESP_LOGI(TAG, "💳 Processing RFID exit authentication");
            result = process_rfid_authentication(credential);
            break;
            
        case AUTH_METHOD_SWITCH:
            ESP_LOGI(TAG, "🔘 Processing switch exit authentication");
            result = ACCESS_GRANTED;  // Switch is always valid if enabled
            break;
            
        case AUTH_METHOD_FINGERPRINT:
            // Fingerprint might be allowed in some future modes
            ESP_LOGI(TAG, "👆 Processing fingerprint exit authentication");
            result = process_fingerprint_authentication(credential);
            break;
            
        default:
            ESP_LOGE(TAG, "❌ Unknown authentication method: %d", method);
            result = ACCESS_DENIED_UNKNOWN_METHOD;
            break;
    }
    
    // Log the result
    log_access_attempt("EXIT", method, credential, result);
    
    return result;
}

// ===========================================
// Individual Authentication Methods
// ===========================================

static access_result_t process_fingerprint_authentication(const char* finger_id_str) {
    // This would integrate with your existing fingerprint system
    ESP_LOGI(TAG, "👆 Authenticating fingerprint...");
    
    // For now, simulate by checking if we have a valid finger ID
    if (finger_id_str == NULL) {
        ESP_LOGW(TAG, "❌ No fingerprint ID provided");
        return ACCESS_DENIED_INVALID_CREDENTIAL;
    }
    
    // Convert finger ID and validate
    uint16_t finger_id = (uint16_t)atoi(finger_id_str);
    
    // Call your existing fingerprint validation function (matches gui.h signature)
    user_data_t user;
    if (find_user_by_finger_id(finger_id, &user)) {
        ESP_LOGI(TAG, "✅ Fingerprint authenticated for user: %s", user.name);
        return ACCESS_GRANTED;
    } else {
        ESP_LOGW(TAG, "❌ Invalid fingerprint ID: %d", finger_id);
        return ACCESS_DENIED_INVALID_CREDENTIAL;
    }
}

static access_result_t process_rfid_authentication(const char* rfid_card) {
    // This would integrate with your existing RFID system
    ESP_LOGI(TAG, "💳 Authenticating RFID card...");
    
    if (rfid_card == NULL || strlen(rfid_card) == 0) {
        ESP_LOGW(TAG, "❌ No RFID card provided");
        return ACCESS_DENIED_INVALID_CREDENTIAL;
    }
    
    // Convert string to uint32_t to match your function signature
    uint32_t card_number = (uint32_t)atol(rfid_card);
    
    // Call your existing RFID validation function
    user_data_t* user = find_user_by_rfid(card_number);
    if (user != NULL) {
        ESP_LOGI(TAG, "✅ RFID authenticated for user: %s", user->name);
        return ACCESS_GRANTED;
    } else {
        ESP_LOGW(TAG, "❌ Invalid RFID card: %s (number: %u)", rfid_card, card_number);
        return ACCESS_DENIED_INVALID_CREDENTIAL;
    }
}

// ===========================================
// NVS Storage Functions
// ===========================================

static esp_err_t save_door_mode_to_nvs(void) {
    nvs_handle_t nvs_handle;
    esp_err_t ret;
    
    ret = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ Failed to open NVS handle: %s", esp_err_to_name(ret));
        return ret;
    }
    
    ret = nvs_set_u8(nvs_handle, NVS_DOOR_MODE_KEY, current_door_mode);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ Failed to write door mode to NVS: %s", esp_err_to_name(ret));
        nvs_close(nvs_handle);
        return ret;
    }
    
    ret = nvs_commit(nvs_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ Failed to commit NVS: %s", esp_err_to_name(ret));
    } else {
        ESP_LOGI(TAG, "✅ Door mode saved to NVS: %d", current_door_mode);
    }
    
    nvs_close(nvs_handle);
    return ret;
}

static esp_err_t load_door_mode_from_nvs(void) {
    nvs_handle_t nvs_handle;
    esp_err_t ret;
    
    ret = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "⚠️ Failed to open NVS handle: %s", esp_err_to_name(ret));
        return ret;
    }
    
    uint8_t saved_mode;
    ret = nvs_get_u8(nvs_handle, NVS_DOOR_MODE_KEY, &saved_mode);
    if (ret == ESP_OK) {
        if (saved_mode < DOOR_MODE_MAX) {
            current_door_mode = saved_mode;
            update_entry_exit_modes_from_door_mode(current_door_mode);
            ESP_LOGI(TAG, "✅ Door mode loaded from NVS: %d", current_door_mode);
        } else {
            ESP_LOGW(TAG, "⚠️ Invalid door mode in NVS: %d", saved_mode);
            ret = ESP_ERR_INVALID_ARG;
        }
    } else if (ret == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGI(TAG, "ℹ️ No door mode found in NVS, using default");
    } else {
        ESP_LOGE(TAG, "❌ Failed to read door mode from NVS: %s", esp_err_to_name(ret));
    }
    
    nvs_close(nvs_handle);
    return ret;
}

// ===========================================
// Utility and Debug Functions
// ===========================================

static void log_access_attempt(const char* direction, authentication_method_t method, 
                               const char* credential, access_result_t result) {
    const char* method_str = "";
    const char* result_str = "";
    
    // Convert method to string
    switch (method) {
        case AUTH_METHOD_FINGERPRINT: method_str = "FINGERPRINT"; break;
        case AUTH_METHOD_RFID: method_str = "RFID"; break;
        case AUTH_METHOD_SWITCH: method_str = "SWITCH"; break;
        default: method_str = "UNKNOWN"; break;
    }
    
    // Convert result to string
    switch (result) {
        case ACCESS_GRANTED: result_str = "GRANTED"; break;
        case ACCESS_DENIED_INVALID_CREDENTIAL: result_str = "DENIED_INVALID"; break;
        case ACCESS_DENIED_WRONG_METHOD: result_str = "DENIED_METHOD"; break;
        case ACCESS_DENIED_UNKNOWN_METHOD: result_str = "DENIED_UNKNOWN"; break;
        default: result_str = "UNKNOWN_RESULT"; break;
    }
    
    ESP_LOGI(TAG, "📊 ACCESS LOG: %s | %s | %s | %s", 
             direction, method_str, credential ? credential : "N/A", result_str);
    
    // Here you could also call your existing logging functions
    // add_access_log(...);
}

void print_door_mode_status(void) {
    ESP_LOGI(TAG, "=====================================");
    ESP_LOGI(TAG, "🚪 DOOR MODE STATUS");
    ESP_LOGI(TAG, "=====================================");
    ESP_LOGI(TAG, "Current Door Mode: %d (%s)", current_door_mode, get_door_mode_description(current_door_mode));
    ESP_LOGI(TAG, "Entry Method: %d (%s)", current_entry_mode, get_entry_mode_description(current_entry_mode));
    ESP_LOGI(TAG, "Exit Method: %d (%s)", current_exit_mode, get_exit_mode_description(current_exit_mode));
    ESP_LOGI(TAG, "=====================================");
}

void test_door_modes(void) {
    ESP_LOGI(TAG, "🧪 Testing door mode system...");
    
    // Test each door mode
    for (uint8_t mode = 0; mode < DOOR_MODE_MAX; mode++) {
        ESP_LOGI(TAG, "Testing mode %d: %s", mode, get_door_mode_description(mode));
        set_door_mode(mode);
        
        // Test entry methods
        ESP_LOGI(TAG, "  Entry fingerprint allowed: %s", 
                 is_entry_method_allowed(AUTH_METHOD_FINGERPRINT) ? "YES" : "NO");
        ESP_LOGI(TAG, "  Entry RFID allowed: %s", 
                 is_entry_method_allowed(AUTH_METHOD_RFID) ? "YES" : "NO");
        
        // Test exit methods
        ESP_LOGI(TAG, "  Exit RFID allowed: %s", 
                 is_exit_method_allowed(AUTH_METHOD_RFID) ? "YES" : "NO");
        ESP_LOGI(TAG, "  Exit switch allowed: %s", 
                 is_exit_method_allowed(AUTH_METHOD_SWITCH) ? "YES" : "NO");
        
        ESP_LOGI(TAG, "  ----------------");
    }
    
    ESP_LOGI(TAG, "✅ Door mode testing complete");
}