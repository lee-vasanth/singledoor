#ifndef PERIPHERAL_H
#define PERIPHERAL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "bsp/esp32_p4_function_ev_board.h"
#include "esp_codec_dev_defaults.h"
#include "lvgl.h"
#include <math.h>

// Display configuration
#define LCD_HOST    SPI2_HOST
#define DMA_CHAN    SPI_DMA_CH_AUTO

// GPIO pins based on schematic
#define PIN_NUM_MISO    -1
#define PIN_NUM_MOSI    GPIO_NUM_42
#define PIN_NUM_CLK     GPIO_NUM_43  
#define PIN_NUM_CS      GPIO_NUM_39
#define PIN_NUM_DC      GPIO_NUM_41
#define PIN_NUM_RST     GPIO_NUM_40
#define PIN_NUM_BCKL    GPIO_NUM_45

// I2C pins for touch panel
#define I2C_MASTER_SCL_IO    GPIO_NUM_8
#define I2C_MASTER_SDA_IO    GPIO_NUM_7
#define I2C_MASTER_NUM       I2C_NUM_0
#define I2C_MASTER_FREQ_HZ   400000
#define I2C_MASTER_TX_BUF_DISABLE 0
#define I2C_MASTER_RX_BUF_DISABLE 0
#define I2C_MASTER_TIMEOUT_MS 1000

// Touch panel control pins
#define PIN_TOUCH_RESET      GPIO_NUM_47
#define PIN_TOUCH_INT        GPIO_NUM_46

// FT6336U Touch Controller registers
#define FT6336U_ADDR         0x38
#define FT6336U_REG_NUM_TOUCHES 0x02
#define FT6336U_REG_P1_XH    0x03
#define FT6336U_REG_P1_XL    0x04
#define FT6336U_REG_P1_YH    0x05
#define FT6336U_REG_P1_YL    0x06
#define FT6336U_REG_CHIPID   0xA3
#define FT6336U_REG_FIRMID   0xA6
#define FT6336U_REG_VENDID   0xA8

// Display dimensions
#define LCD_WIDTH   240
#define LCD_HEIGHT  320

// LVGL configuration
#define LVGL_TICK_PERIOD_MS 1
#define LVGL_BUFFER_SIZE    (LCD_WIDTH * 80)

// Audio configuration
#define AUDIO_SAMPLE_RATE    16000
#define AUDIO_BITS_PER_SAMPLE 16
#define AUDIO_CHANNELS       1
#define AUDIO_CHUNK_SIZE     (1024 * 8)

// ST7789 Commands
#define ST7789_SWRESET     0x01
#define ST7789_SLPOUT      0x11
#define ST7789_NORON       0x13
#define ST7789_MADCTL      0x36
#define ST7789_COLMOD      0x3A
#define ST7789_PORCTRL     0xB2
#define ST7789_GCTRL       0xB7
#define ST7789_VCOMS       0xBB
#define ST7789_LCMCTRL     0xC0
#define ST7789_VDVVRHEN    0xC2
#define ST7789_VRHS        0xC3
#define ST7789_VDVS        0xC4
#define ST7789_FRAMECTRL2  0xC6
#define ST7789_PWCTRL1     0xD0
#define ST7789_PVGAMCTRL   0xE0
#define ST7789_NVGAMCTRL   0xE1
#define ST7789_INVON       0x21
#define ST7789_CASET       0x2A
#define ST7789_RASET       0x2B
#define ST7789_RAMWR       0x2C
#define ST7789_DISPON      0x29

// Colors (RGB565 format)
#define COLOR_WHITE     0xFFFF
#define COLOR_BLACK     0x0000
#define COLOR_RED       0xF800
#define COLOR_GREEN     0x07E0
#define COLOR_BLUE      0x001F

// Touch point structure
typedef struct {
    uint16_t x;
    uint16_t y;
    bool touched;
} touch_point_t;

typedef struct {
    bool touched;
    uint16_t x;
    uint16_t y;
} touch_state_t;

// Global variables exposed to main
extern lv_display_t *lvgl_display;
extern lv_indev_t *lvgl_touch_indev;

// Display functions
void init_gpio(void);
void init_spi(void);
void lcd_init(void);
void lcd_cmd(const uint8_t cmd);
void lcd_data(const uint8_t *data, int len);
void lcd_set_addr_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
void lcd_clear_screen(uint16_t color);

// Touch functions
void init_touch_gpio(void);
esp_err_t init_touch_i2c_device(void);
void touch_reset(void);
esp_err_t touch_init(void);
esp_err_t touch_read(touch_point_t *touch);
void touch_task(void *pvParameters);
esp_err_t my_i2c_read(uint8_t device_addr, uint8_t reg_addr, uint8_t *data, size_t data_len);
esp_err_t my_i2c_write(uint8_t device_addr, uint8_t reg_addr, uint8_t *data, size_t data_len);

// LVGL functions
void lvgl_init(void);

// Audio functions
esp_err_t init_audio_codec(void);
esp_err_t start_audio_playback(void);
esp_err_t play_audio_once(void);
esp_err_t play_audio_once1(void);
void init_audio_in_main(void);
void debug_audio_file(void);
void test_audio_with_tone(void);
void test_pcm_file_segments(void);
esp_err_t play_audio_once2(void);
void safe_peripheral_init(void);
void check_task_stack(const char* task_name);
void print_heap_info(const char* location);
// Utility functions
void i2c_scan_devices(void);

// External audio data declarations
extern const uint8_t music_pcm_start[] asm("_binary_welcome_pcm_start");
extern const uint8_t music_pcm_end[]   asm("_binary_welcome_pcm_end");

extern const uint8_t music1_pcm_start[] asm("_binary_welc_pcm_start");
extern const uint8_t music1_pcm_end[]   asm("_binary_welc_pcm_end");

extern const uint8_t music2_pcm_start[] asm("_binary_un_pcm_start");
extern const uint8_t music2_pcm_end[]   asm("_binary_un_pcm_end");
#endif // PERIPHERAL_H