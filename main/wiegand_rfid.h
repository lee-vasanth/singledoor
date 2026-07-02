// wiegand_rfid.h
#ifndef WIEGAND_RFID_H
#define WIEGAND_RFID_H

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "gui.h"
#include "finger.h"

// typedef struct user_data_t user_data_t;

// Wiegand GPIO pins (change these to match your hardware)
#define WIEGAND_D0_PIN GPIO_NUM_20   // Data 0 pin
#define WIEGAND_D1_PIN GPIO_NUM_21 // Data 1 pin

#define RELAY_PIN GPIO_NUM_5
#define RELAY_ACTIVE_TIME_MIN_MS 100
extern uint32_t g_relay_active_time_ms;


// Wiegand protocol constants
#define WIEGAND_TIMEOUT_MS 100      // Timeout between bits
#define WIEGAND_MIN_BITS 26         // Minimum valid bits
#define WIEGAND_MAX_BITS 32         // Maximum valid bits

#define MANUAL_SWITCH_PIN GPIO_NUM_25
#define DEBOUNCE_DELAY_MS 50 
// void show_rfid_scan_popup(user_data_t *user);
// Function declarations
void wiegand_init(void);
void wiegand_task(void *pvParameters);
bool check_rfid_authorization(uint32_t card_number);
void start_wiegand_rfid_system(void);
void activate_relay(void);
#endif
