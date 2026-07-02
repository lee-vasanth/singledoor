#ifndef LOG_H
#define LOG_H

#include <stdio.h>
#include <string.h>
#include <time.h>
#include "esp_err.h"
#include "esp_log.h"
#include "esp_spiffs.h"
#include "finger.h"

#define LOG_FILE_PATH "/spiffs/access.log"
#define MAX_LOG_LINE 128

typedef struct {
    char name[32];
    char rfid[32];
    char user_id[16];
    char timestamp[20];
    char date[12];
    char status[12];  // "AUTH" or "UNAUTH"
} log_entry_t;
// Add to log.h
#define LOG_QUEUE_SIZE 100

typedef struct {
    char name[32];
    char rfid[16];
    char user_id[16];
    char status[8];
    time_t timestamp;
} queued_log_t;

// Queue functions
static const char* get_current_device_ip(void);
esp_err_t init_log_queue(void);
esp_err_t queue_access_log(const char* name, const char* rfid, const char* user_id, const char* status);
void process_log_queue(void);
// Function declarations
esp_err_t init_spiffs_logging(void);
void add_access_log(const char* name, const char* rfid, const char* user_id, const char* status);
void display_logs(void);
void cleanup_spiffs_logging(void);

#endif // LOG_H