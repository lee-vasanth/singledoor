#ifndef MODES_H
#define MODES_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// ===========================================
// Door Mode Definitions
// ===========================================

/**
 * @brief Door operation modes
 * These define the combination of entry and exit authentication methods
 */
typedef enum {
    DOOR_MODE_FP_IN_RFID_OUT = 0,        /**< Fingerprint IN + RFID OUT */
    DOOR_MODE_FP_OR_RFID_IN_RFID_OUT,    /**< Fingerprint OR RFID IN + RFID OUT */
    DOOR_MODE_FP_IN_SWITCH_OUT,          /**< Fingerprint IN + Switch OUT */
    DOOR_MODE_FP_OR_RFID_IN_SWITCH_OUT,  /**< Fingerprint OR RFID IN + Switch OUT */
    DOOR_MODE_MAX                         /**< Maximum number of door modes */
} door_mode_t;

/**
 * @brief Entry authentication modes
 */
typedef enum {
    ENTRY_MODE_FINGERPRINT = 0,  /**< Fingerprint only */
    ENTRY_MODE_RFID,            /**< RFID only */
    ENTRY_MODE_FP_OR_RFID,      /**< Fingerprint OR RFID */
    ENTRY_MODE_SWITCH,          /**< Switch/Button */
    ENTRY_MODE_MAX              /**< Maximum number of entry modes */
} entry_mode_t;

/**
 * @brief Exit authentication modes
 */
typedef enum {
    EXIT_MODE_RFID = 0,     /**< RFID card required */
    EXIT_MODE_SWITCH,       /**< Switch/Button */
    EXIT_MODE_FREE,         /**< Free exit (any method) */
    EXIT_MODE_MAX           /**< Maximum number of exit modes */
} exit_mode_t;

/**
 * @brief Authentication methods
 */
typedef enum {
    AUTH_METHOD_FINGERPRINT = 0,  /**< Fingerprint authentication */
    AUTH_METHOD_RFID,            /**< RFID card authentication */
    AUTH_METHOD_SWITCH,          /**< Switch/Button authentication */
    AUTH_METHOD_MAX              /**< Maximum number of authentication methods */
} authentication_method_t;

/**
 * @brief Access control results
 */
typedef enum {
    ACCESS_GRANTED = 0,                    /**< Access granted */
    ACCESS_DENIED_INVALID_CREDENTIAL,      /**< Invalid fingerprint/RFID */
    ACCESS_DENIED_WRONG_METHOD,           /**< Wrong authentication method for current mode */
    ACCESS_DENIED_UNKNOWN_METHOD,         /**< Unknown authentication method */
    ACCESS_RESULT_MAX                     /**< Maximum number of access results */
} access_result_t;

// ===========================================
// Function Declarations
// ===========================================

/**
 * @brief Initialize the door mode system
 * 
 * This function initializes the door mode system, loads saved configuration
 * from NVS, and sets up default modes if no configuration exists.
 * 
 * @return ESP_OK on success, error code otherwise
 */
esp_err_t init_door_modes(void);

/**
 * @brief Set the current door mode
 * 
 * Changes the door operation mode and automatically updates entry/exit modes.
 * The new configuration is saved to NVS for persistence.
 * 
 * @param mode The door mode to set (0-3)
 * @return ESP_OK on success, ESP_ERR_INVALID_ARG for invalid mode
 */
esp_err_t set_door_mode(uint8_t mode);

/**
 * @brief Get the current door mode
 * 
 * @return Current door mode (0-3)
 */
uint8_t get_door_mode(void);

/**
 * @brief Get the current entry authentication mode
 * 
 * @return Current entry mode
 */
uint8_t get_entry_mode(void);

/**
 * @brief Get the current exit authentication mode
 * 
 * @return Current exit mode  
 */
uint8_t get_exit_mode(void);

/**
 * @brief Get human-readable description of door mode
 * 
 * @param mode Door mode to describe
 * @return String description of the mode
 */
const char* get_door_mode_description(uint8_t mode);

/**
 * @brief Get human-readable description of entry mode
 * 
 * @param mode Entry mode to describe
 * @return String description of the mode
 */
const char* get_entry_mode_description(uint8_t mode);

/**
 * @brief Get human-readable description of exit mode
 * 
 * @param mode Exit mode to describe
 * @return String description of the mode
 */
const char* get_exit_mode_description(uint8_t mode);

/**
 * @brief Check if authentication method is allowed for entry
 * 
 * @param method Authentication method to check
 * @return true if method is allowed, false otherwise
 */
bool is_entry_method_allowed(authentication_method_t method);

/**
 * @brief Check if authentication method is allowed for exit
 * 
 * @param method Authentication method to check
 * @return true if method is allowed, false otherwise
 */
bool is_exit_method_allowed(authentication_method_t method);

/**
 * @brief Process entry authentication attempt
 * 
 * This function handles entry authentication based on the current door mode.
 * It validates the authentication method and credential, then returns the result.
 * 
 * @param method Authentication method used
 * @param credential Credential string (finger ID, RFID card, etc.)
 * @return Access result (granted/denied with reason)
 */
access_result_t process_entry_authentication(authentication_method_t method, const char* credential);

/**
 * @brief Process exit authentication attempt
 * 
 * This function handles exit authentication based on the current door mode.
 * It validates the authentication method and credential, then returns the result.
 * 
 * @param method Authentication method used
 * @param credential Credential string (finger ID, RFID card, etc.)
 * @return Access result (granted/denied with reason)
 */
access_result_t process_exit_authentication(authentication_method_t method, const char* credential);

/**
 * @brief Print current door mode status to console
 * 
 * Useful for debugging and system status monitoring.
 */
void print_door_mode_status(void);

/**
 * @brief Test all door modes and their authentication methods
 * 
 * This function tests all door modes and prints which authentication
 * methods are allowed for each mode. Useful for system validation.
 */
void test_door_modes(void);

// ===========================================
// Internal Function Declarations (for integration)
// ===========================================

// Internal function declarations (implemented in modes.c)
// Note: These are NOT static because they need to be accessible from modes.c

// ===========================================
// Integration Macros (for easy migration)
// ===========================================

/**
 * @brief Macro to check if fingerprint entry is allowed
 */
#define IS_FINGERPRINT_ENTRY_ALLOWED() is_entry_method_allowed(AUTH_METHOD_FINGERPRINT)

/**
 * @brief Macro to check if RFID entry is allowed
 */
#define IS_RFID_ENTRY_ALLOWED() is_entry_method_allowed(AUTH_METHOD_RFID)

/**
 * @brief Macro to check if RFID exit is allowed
 */
#define IS_RFID_EXIT_ALLOWED() is_exit_method_allowed(AUTH_METHOD_RFID)

/**
 * @brief Macro to check if switch exit is allowed
 */
#define IS_SWITCH_EXIT_ALLOWED() is_exit_method_allowed(AUTH_METHOD_SWITCH)

// ===========================================
// External Dependencies 
// ===========================================

// Forward declarations to avoid circular includes
// Note: gui.h already defines user_data_t and find_user_by_finger_id
// We just need to declare them here without including gui.h

struct user_data;  // Forward declaration
typedef struct user_data user_data_t;  // Forward declaration

/**
 * @brief External function to find user by finger ID (defined in gui.h)
 * 
 * @param finger_id Fingerprint ID to search for
 * @param result Pointer to user_data_t structure to fill
 * @return true if user found, false otherwise
 */
extern bool find_user_by_finger_id(uint16_t finger_id, user_data_t *result);

/**
 * @brief External function to find user by RFID card number (defined in wiegand_rfid.c)
 * 
 * @param card_number RFID card number
 * @return Pointer to user_data_t if found, NULL otherwise
 */
extern user_data_t* find_user_by_rfid(uint32_t card_number);

#ifdef __cplusplus
}
#endif

#endif /* MODES_H */