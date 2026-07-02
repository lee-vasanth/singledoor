#include "peripheral.h"

// Static variables for display
static spi_device_handle_t spi;
static volatile bool touch_interrupt_flag = false;
  lv_display_t *lvgl_display;
  lv_indev_t *lvgl_touch_indev;

// Static variables for touch
static i2c_master_dev_handle_t ft6336u_handle = NULL;
static bool touch_device_initialized = false;
static volatile touch_state_t g_touch_state = {0};

// Static variables for audio
static esp_codec_dev_handle_t speaker_codec = NULL;

// LVGL display buffers
static lv_color_t buf1[LVGL_BUFFER_SIZE];

// Touch interrupt handler
static void IRAM_ATTR touch_interrupt_handler(void* arg) {
    touch_interrupt_flag = true;
}

// LVGL tick callback
static void lv_tick_task(void *arg) {
    (void) arg;
    lv_tick_inc(LVGL_TICK_PERIOD_MS);
}

// ===========================================
// Display Functions
// ===========================================

void init_gpio(void) {
    gpio_config_t io_conf = {};
    
    // Configure DC pin
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = (1ULL << PIN_NUM_DC);
    io_conf.pull_down_en = 0;
    io_conf.pull_up_en = 0;
    gpio_config(&io_conf);
    
    // Configure RST pin
    io_conf.pin_bit_mask = (1ULL << PIN_NUM_RST);
    gpio_config(&io_conf);
    
    // Configure backlight pin
    io_conf.pin_bit_mask = (1ULL << PIN_NUM_BCKL);
    gpio_config(&io_conf);
    
    // Turn on backlight
    gpio_set_level(PIN_NUM_BCKL, 1);
    
    ESP_LOGI("ST7789_LVGL_DISPLAY", "GPIO initialized");
}

void init_spi(void) {
    esp_err_t ret;
    
    // Use zero initialization to clear all fields first
    spi_bus_config_t buscfg = {0};
    buscfg.miso_io_num = PIN_NUM_MISO;
    buscfg.mosi_io_num = PIN_NUM_MOSI;
    buscfg.sclk_io_num = PIN_NUM_CLK;
    buscfg.quadwp_io_num = -1;
    buscfg.quadhd_io_num = -1;
    buscfg.max_transfer_sz = LCD_WIDTH * LCD_HEIGHT * 2;
    buscfg.flags = 0; // Explicitly set flags
    buscfg.intr_flags = 0; // Explicitly set interrupt flags
    
    // Use zero initialization to clear all callback pointers
    spi_device_interface_config_t devcfg = {0};
    devcfg.clock_speed_hz = 4 * 1000 * 1000;  // 4 MHz
    devcfg.mode = 0;                           // SPI mode 0
    devcfg.spics_io_num = PIN_NUM_CS;
    devcfg.queue_size = 16;
    devcfg.pre_cb = NULL;  // Explicitly set to NULL
    devcfg.post_cb = NULL; // Explicitly set to NULL
    devcfg.flags = 0;      // Explicitly set flags
    devcfg.command_bits = 0;
    devcfg.address_bits = 0;
    devcfg.dummy_bits = 0;
    devcfg.duty_cycle_pos = 0;
    devcfg.cs_ena_pretrans = 0;
    devcfg.cs_ena_posttrans = 0;
    devcfg.input_delay_ns = 0;
    
    // Initialize the SPI bus
    ret = spi_bus_initialize(LCD_HOST, &buscfg, DMA_CHAN);
    if (ret != ESP_OK) {
        ESP_LOGE("ST7789_LVGL_DISPLAY", "SPI bus initialization failed: %s", esp_err_to_name(ret));
        return;
    }
    ESP_LOGI("ST7789_LVGL_DISPLAY", "SPI bus initialized successfully");
    
    // Attach the LCD to the SPI bus
    ret = spi_bus_add_device(LCD_HOST, &devcfg, &spi);
    if (ret != ESP_OK) {
        ESP_LOGE("ST7789_LVGL_DISPLAY", "SPI device addition failed: %s", esp_err_to_name(ret));
        return;
    }
    
    ESP_LOGI("ST7789_LVGL_DISPLAY", "SPI initialized successfully");
}

void lcd_cmd(const uint8_t cmd) {
    if (spi == NULL) {
        ESP_LOGE("ST7789_LVGL_DISPLAY", "SPI not initialized!");
        return;
    }
    
    esp_err_t ret;
    spi_transaction_t t = {0}; // Zero initialize the entire structure
    
    t.length = 8;                    // Length in bits
    t.tx_data[0] = cmd;
    t.flags = SPI_TRANS_USE_TXDATA;  // Use tx_data instead of tx_buffer
    
    // Set DC line to command mode
    gpio_set_level(PIN_NUM_DC, 0);
    
    ret = spi_device_polling_transmit(spi, &t);
    if (ret != ESP_OK) {
        ESP_LOGE("ST7789_LVGL_DISPLAY", "SPI command transmission failed: %s", esp_err_to_name(ret));
        return;
    }
}
void lcd_data(const uint8_t *data, int len) {
    if (len == 0 || data == NULL) return;
    
    if (spi == NULL) {
        ESP_LOGE("ST7789_LVGL_DISPLAY", "SPI not initialized!");
        return;
    }

    esp_err_t ret;
    spi_transaction_t t = {0}; // Zero initialize the entire structure

    t.length = len * 8;        // Length in bits
    t.tx_buffer = data;        // Use tx_buffer for larger data
    t.flags = 0;               // No special flags for tx_buffer
    
    // Set DC line to data mode
    gpio_set_level(PIN_NUM_DC, 1);

    ret = spi_device_polling_transmit(spi, &t);
    if (ret != ESP_OK) {
        ESP_LOGE("ST7789_LVGL_DISPLAY", "SPI data transmission failed: %s", esp_err_to_name(ret));
        return;
    }
}
void safe_peripheral_init(void) {
    ESP_LOGI("ST7789_LVGL_DISPLAY", "Starting safe peripheral initialization...");
    
    // Initialize in correct order
    init_gpio();
    vTaskDelay(pdMS_TO_TICKS(10)); // Small delay between steps
    
    init_spi();  
    vTaskDelay(pdMS_TO_TICKS(10));
    
    lcd_init();
    vTaskDelay(pdMS_TO_TICKS(100));
    
    ESP_LOGI("ST7789_LVGL_DISPLAY", "Safe peripheral initialization completed");
}

void lcd_init(void) {
    // Reset display
    gpio_set_level(PIN_NUM_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_level(PIN_NUM_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(150));  // Increased delay

    // Software reset
    lcd_cmd(ST7789_SWRESET);
    vTaskDelay(pdMS_TO_TICKS(150));  // Increased delay

    // Sleep out
    lcd_cmd(ST7789_SLPOUT);
    vTaskDelay(pdMS_TO_TICKS(120));  // Increased delay

    // Color mode - 16bit/pixel
    lcd_cmd(ST7789_COLMOD);
    uint8_t data = 0x05;  // 16-bit color
    lcd_data(&data, 1);

    // Memory access control
    lcd_cmd(ST7789_MADCTL);
    data = 0x00;  // Normal orientation
    lcd_data(&data, 1);

    // Inversion on
    lcd_cmd(ST7789_INVON);

    // Normal display on
    lcd_cmd(ST7789_NORON);
    vTaskDelay(pdMS_TO_TICKS(10));

    // Display on
    lcd_cmd(ST7789_DISPON);
    vTaskDelay(pdMS_TO_TICKS(50));  // Increased delay

    // Set full screen area
    lcd_set_addr_window(0, 0, LCD_WIDTH - 1, LCD_HEIGHT - 1);

    // Clear screen to black (0x0000)
    ESP_LOGI("ST7789_LVGL_DISPLAY", "Clearing display memory...");
    lcd_clear_screen(0xFFFF);  // Fill entire screen with black

    ESP_LOGI("ST7789_LVGL_DISPLAY", "ST7789 initialized successfully");
}

void lcd_set_addr_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    // Column address set
    lcd_cmd(ST7789_CASET);
    uint8_t data[4];
    data[0] = (x0 >> 8) & 0xFF;
    data[1] = x0 & 0xFF;
    data[2] = (x1 >> 8) & 0xFF;
    data[3] = x1 & 0xFF;
    lcd_data(data, 4);

    // Row address set  
    lcd_cmd(ST7789_RASET);
    data[0] = (y0 >> 8) & 0xFF;
    data[1] = y0 & 0xFF;
    data[2] = (y1 >> 8) & 0xFF;
    data[3] = y1 & 0xFF;
    lcd_data(data, 4);

    // Write to RAM
    lcd_cmd(ST7789_RAMWR);
}

void lcd_clear_screen(uint16_t color)
{
    ESP_LOGI("DISPLAY", "Clearing screen to color 0x%04X", color);
    
    lcd_set_addr_window(0, 0, LCD_WIDTH - 1, LCD_HEIGHT - 1);

    // Use larger batch size for faster clearing
    const int BATCH_PIXELS = 50;  // Increased from 10
    const int BATCH_BYTES = BATCH_PIXELS * 2;
    uint8_t batch[BATCH_BYTES];
    
    // Prepare batch buffer
    for (int i = 0; i < BATCH_PIXELS; ++i) {
        batch[i * 2]     = color >> 8;
        batch[i * 2 + 1] = color & 0xFF;
    }

    int total_pixels = LCD_WIDTH * LCD_HEIGHT;
    int remaining_pixels = total_pixels;
    
    while (remaining_pixels > 0) {
        int pixels_to_send = (remaining_pixels >= BATCH_PIXELS) ? BATCH_PIXELS : remaining_pixels;
        int bytes_to_send = pixels_to_send * 2;
        
        // Only send the exact number of bytes needed
        lcd_data(batch, bytes_to_send);
        remaining_pixels -= pixels_to_send;
    }
    
    ESP_LOGI("DISPLAY", "Screen cleared successfully");
}

// ===========================================
// Touch Functions
// ===========================================

void init_touch_gpio(void) {
    // Configure touch reset pin
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = (1ULL << PIN_TOUCH_RESET);
    io_conf.pull_down_en = 0;
    io_conf.pull_up_en = 0;
    gpio_config(&io_conf);
    
    // Configure touch interrupt pin
    io_conf.intr_type = GPIO_INTR_NEGEDGE;  // Interrupt on falling edge
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pin_bit_mask = (1ULL << PIN_TOUCH_INT);
    io_conf.pull_up_en = 1;  // Enable pull-up
    gpio_config(&io_conf);
    
    // Install interrupt handler
    gpio_install_isr_service(0);
    gpio_isr_handler_add(PIN_TOUCH_INT, touch_interrupt_handler, NULL);
    
    ESP_LOGI("ST7789_LVGL_DISPLAY", "Touch GPIO initialized");
}

void touch_reset(void) {
    // Pull reset low for 10ms
    gpio_set_level(PIN_TOUCH_RESET, 0);
    vTaskDelay(pdMS_TO_TICKS(1));
    
    // Release reset and wait for controller to initialize
    gpio_set_level(PIN_TOUCH_RESET, 1);
    vTaskDelay(pdMS_TO_TICKS(1));
    
    ESP_LOGI("ST7789_LVGL_DISPLAY", "Touch controller reset completed");
}

esp_err_t my_i2c_read(uint8_t device_addr, uint8_t reg_addr, uint8_t *data, size_t data_len) {
    if (!touch_device_initialized) {
        ESP_LOGE("TOUCH", "Touch device not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t ret;
    
    // First, write the register address
    ret = i2c_master_transmit(ft6336u_handle, &reg_addr, 1, 1000);
    if (ret != ESP_OK) {
        ESP_LOGD("TOUCH", "Failed to write register address 0x%02X: %s", reg_addr, esp_err_to_name(ret));
        return ret;
    }
    
    // Then, read the data
    ret = i2c_master_receive(ft6336u_handle, data, data_len, 1000);
    if (ret != ESP_OK) {
        ESP_LOGD("TOUCH", "Failed to read from register 0x%02X: %s", reg_addr, esp_err_to_name(ret));
    }
    
    return ret;
}

esp_err_t my_i2c_write(uint8_t device_addr, uint8_t reg_addr, uint8_t *data, size_t data_len) {
    if (!touch_device_initialized) {
        ESP_LOGE("TOUCH", "Touch device not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t ret;
    uint8_t write_buf[data_len + 1];
    
    write_buf[0] = reg_addr;
    if (data_len > 0) {
        memcpy(&write_buf[1], data, data_len);
    }
    
    ret = i2c_master_transmit(ft6336u_handle, write_buf, data_len + 1, 1000);
    if (ret != ESP_OK) {
        ESP_LOGD("TOUCH", "Failed to write to register 0x%02X: %s", reg_addr, esp_err_to_name(ret));
    }
    
    return ret;
}

esp_err_t init_touch_i2c_device(void) {
    if (touch_device_initialized) {
        return ESP_OK;
    }

    // Make sure BSP I2C is initialized first
    esp_err_t ret = bsp_i2c_init();
    if (ret != ESP_OK) {
        ESP_LOGE("TOUCH", "Failed to initialize BSP I2C: %s", esp_err_to_name(ret));
        return ret;
    }

    // Get the BSP I2C handle
    i2c_master_bus_handle_t bsp_i2c_handle = bsp_i2c_get_handle();
    if (bsp_i2c_handle == NULL) {
        ESP_LOGE("TOUCH", "BSP I2C handle is NULL");
        return ESP_FAIL;
    }

    // Configure FT6336U device on the BSP I2C bus
    i2c_device_config_t ft6336u_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = FT6336U_ADDR,
        .scl_speed_hz = 400000,  // Match your desired speed
    };

    // Add FT6336U device to the BSP I2C bus
    ret = i2c_master_bus_add_device(bsp_i2c_handle, &ft6336u_cfg, &ft6336u_handle);
    if (ret != ESP_OK) {
        ESP_LOGE("TOUCH", "Failed to add FT6336U to BSP I2C bus: %s", esp_err_to_name(ret));
        return ret;
    }

    touch_device_initialized = true;
    ESP_LOGI("TOUCH", "Touch device added to BSP I2C bus successfully");
    return ESP_OK;
}

esp_err_t touch_init(void) {
    // Initialize touch device on BSP I2C bus
    esp_err_t ret = init_touch_i2c_device();
    if (ret != ESP_OK) {
        ESP_LOGE("TOUCH", "Failed to initialize touch I2C device");
        return ret;
    }

    // Reset the touch controller first
    touch_reset();
    
    // Read chip ID to verify communication
    uint8_t chip_id;
    ret = my_i2c_read(FT6336U_ADDR, FT6336U_REG_CHIPID, &chip_id, 1);
    if (ret != ESP_OK) {
        ESP_LOGE("TOUCH", "Failed to read touch chip ID: %s", esp_err_to_name(ret));
        return ret;
    }
    
    ESP_LOGI("TOUCH", "Touch chip ID: 0x%02X", chip_id);
    
    // Verify expected chip ID for FT6336U (typical values: 0x64 or 0x36)
    if (chip_id != 0x64 && chip_id != 0x36) {
        ESP_LOGW("TOUCH", "Unexpected chip ID, but continuing initialization");
    }
    
    // Read firmware version
    uint8_t firm_id;
    ret = my_i2c_read(FT6336U_ADDR, FT6336U_REG_FIRMID, &firm_id, 1);
    if (ret == ESP_OK) {
        ESP_LOGI("TOUCH", "Touch firmware ID: 0x%02X", firm_id);
    }
    
    // Read vendor ID
    uint8_t vend_id;
    ret = my_i2c_read(FT6336U_ADDR, FT6336U_REG_VENDID, &vend_id, 1);
    if (ret == ESP_OK) {
        ESP_LOGI("TOUCH", "Touch vendor ID: 0x%02X", vend_id);
    }
    
    ESP_LOGI("TOUCH", "Touch controller initialized successfully");
    return ESP_OK;
}

esp_err_t touch_read(touch_point_t *touch) {
    if (touch == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    uint8_t data[4];
    
    // Read number of touches
    uint8_t num_touches;
    esp_err_t ret = my_i2c_read(FT6336U_ADDR, FT6336U_REG_NUM_TOUCHES, &num_touches, 1);
    if (ret != ESP_OK) {
        return ret;
    }
    
    if (num_touches > 0) {
        // Read touch point data
        ret = my_i2c_read(FT6336U_ADDR, FT6336U_REG_P1_XH, data, 4);
        if (ret != ESP_OK) {
            return ret;
        }
        
        // Parse touch coordinates with bounds checking
        uint16_t raw_x = ((data[0] & 0x0F) << 8) | data[1];
        uint16_t raw_y = ((data[2] & 0x0F) << 8) | data[3];
        
        // Clamp coordinates to screen bounds
        touch->x = (raw_x < LCD_WIDTH) ? raw_x : LCD_WIDTH - 1;
        touch->y = (raw_y < LCD_HEIGHT) ? raw_y : LCD_HEIGHT - 1;
        touch->touched = true;
        
        // ESP_LOGD("ST7789_LVGL_DISPLAY", "Touch detected at (%d, %d)", touch->x, touch->y);
    } else {
        touch->touched = false;
        touch->x = 0;
        touch->y = 0;
    }
    
    return ESP_OK;
}
// 6. Add heap monitoring function
void print_heap_info(const char* location) {
    multi_heap_info_t info;
    heap_caps_get_info(&info, MALLOC_CAP_DEFAULT);
    
    ESP_LOGI("HEAP", "%s - Free: %d, Largest: %d, Min Free: %d", 
             location, info.total_free_bytes, info.largest_free_block, info.minimum_free_bytes);
             
    // Check for heap corruption
    if (!heap_caps_check_integrity_all(true)) {
        ESP_LOGE("HEAP", "HEAP CORRUPTION DETECTED at %s!", location);
    }
}

// 7. Add task stack monitoring
void check_task_stack(const char* task_name) {
    UBaseType_t stack_remaining = uxTaskGetStackHighWaterMark(NULL);
    // ESP_LOGI("STACK", "%s stack remaining: %d bytes", task_name, stack_remaining * sizeof(StackType_t));
    
    if (stack_remaining < 100) {  // Less than 400 bytes remaining
        ESP_LOGW("STACK", "LOW STACK WARNING in %s!", task_name);
    }
}

// Add to your touch_task
void touch_task(void *pvParameters)
{
    touch_point_t point;
    print_heap_info("touch_task_start");
    
    while (1) {
        check_task_stack("touch_task");
        
        if (touch_read(&point) == ESP_OK) {
            g_touch_state.touched = point.touched;
            g_touch_state.x = point.x;
            g_touch_state.y = point.y;
        } else {
            g_touch_state.touched = false;
        }

        vTaskDelay(pdMS_TO_TICKS(10));
        
        // Check heap every 100 iterations (3 seconds)
        static int heap_check_counter = 0;
        if (++heap_check_counter >= 100) {
            print_heap_info("touch_task_periodic");
            heap_check_counter = 0;
        }
    }
}

// Add to your lvgl_task1
void lvgl_task1(void *pvParameters) {
    print_heap_info("lvgl_task_start");
    
    while (1) {
        check_task_stack("lvgl_task");
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(10));
        
        // Check heap every 500 iterations (5 seconds)
        static int heap_check_counter = 0;
        if (++heap_check_counter >= 500) {
            print_heap_info("lvgl_task_periodic");
            heap_check_counter = 0;
        }
    }
}

// ===========================================
// LVGL Functions
// ===========================================

static void lvgl_display_flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    int w = (area->x2 - area->x1 + 1);
    int h = (area->y2 - area->y1 + 1);
    int total_pixels = w * h;

    lcd_set_addr_window(area->x1, area->y1, area->x2, area->y2);

    uint16_t *color_data = (uint16_t *)px_map;
    const int BATCH_PIXELS = 5;
    uint8_t batch[BATCH_PIXELS * 2];  // Exactly sized buffer
    
    int i = 0;
    while (i < total_pixels) {
        int pixels_in_batch = 0;
        int bytes = 0;
        
        // Fill batch with available pixels (up to BATCH_PIXELS)
        while (pixels_in_batch < BATCH_PIXELS && i < total_pixels) {
            batch[bytes++] = (color_data[i] >> 8) & 0xFF;
            batch[bytes++] = color_data[i] & 0xFF;
            pixels_in_batch++;
            i++;
        }
        
        // Send only the bytes we actually filled
        lcd_data(batch, bytes);
    }

    lv_display_flush_ready(disp);
}

static void lvgl_touch_read(lv_indev_t *indev, lv_indev_data_t *data)
{
    if (g_touch_state.touched) {
        data->state = LV_INDEV_STATE_PRESSED;
        data->point.x = g_touch_state.x;
        data->point.y = g_touch_state.y;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

void lvgl_init(void) {
    ESP_LOGI("ST7789_LVGL_DISPLAY", "Initializing LVGL");
    
    // Initialize LVGL
    lv_init();

    // Create display
    lvgl_display = lv_display_create(LCD_WIDTH, LCD_HEIGHT);
    lv_display_set_flush_cb(lvgl_display, lvgl_display_flush);
    lv_display_set_buffers(lvgl_display, buf1, NULL, LVGL_BUFFER_SIZE * sizeof(lv_color_t), LV_DISPLAY_RENDER_MODE_PARTIAL);
    
    // Create touch input device
    lvgl_touch_indev = lv_indev_create();
    lv_indev_set_type(lvgl_touch_indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(lvgl_touch_indev, lvgl_touch_read);
    
    // Create LVGL tick timer
    const esp_timer_create_args_t lvgl_tick_timer_args = {
        .callback = &lv_tick_task,
        .name = "lvgl_tick"
    };
    esp_timer_handle_t lvgl_tick_timer;
    esp_timer_create(&lvgl_tick_timer_args, &lvgl_tick_timer);
    esp_timer_start_periodic(lvgl_tick_timer, LVGL_TICK_PERIOD_MS * 1000);
    
    ESP_LOGI("ST7789_LVGL_DISPLAY", "LVGL initialized successfully");
}

// void lvgl_task1(void *pvParameters) {
//     while (1) {
//         // Handle LVGL tasks
//         lv_timer_handler();
//         vTaskDelay(pdMS_TO_TICKS(10));
//     }
// }

// ===========================================
// Audio Functions
// ===========================================

esp_err_t init_audio_codec(void)
{
    if (speaker_codec != NULL) {
        ESP_LOGI("AUDIO", "Audio codec already initialized");
        return ESP_OK;
    }

    // Initialize I2S with correct configuration
    i2s_std_config_t i2s_config = {
        .clk_cfg = {
            .sample_rate_hz = AUDIO_SAMPLE_RATE,
            .clk_src = I2S_CLK_SRC_DEFAULT,
            .mclk_multiple = I2S_MCLK_MULTIPLE_256,
        },
        .slot_cfg = I2S_STD_PHILIP_SLOT_DEFAULT_CONFIG(
            (i2s_data_bit_width_t)AUDIO_BITS_PER_SAMPLE, 
            (i2s_slot_mode_t)AUDIO_CHANNELS
        ),
        .gpio_cfg = {
            .mclk = BSP_I2S_MCLK,
            .bclk = BSP_I2S_SCLK,
            .ws = BSP_I2S_LCLK,
            .dout = BSP_I2S_DOUT,
            .din = BSP_I2S_DSIN,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };

    // Initialize BSP audio with correct config
    esp_err_t ret = bsp_audio_init(&i2s_config);
    if (ret != ESP_OK) {
        ESP_LOGE("AUDIO", "Failed to initialize BSP audio: %s", esp_err_to_name(ret));
        return ret;
    }

    // Initialize speaker codec
    speaker_codec = bsp_audio_codec_speaker_init();
    if (speaker_codec == NULL) {
        ESP_LOGE("AUDIO", "Failed to initialize speaker codec");
        return ESP_FAIL;
    }

    // Open the codec with proper sample rate
    esp_codec_dev_sample_info_t fs = {
        .sample_rate = AUDIO_SAMPLE_RATE,
        .channel = AUDIO_CHANNELS,
        .bits_per_sample = AUDIO_BITS_PER_SAMPLE,
    };

    ret = esp_codec_dev_open(speaker_codec, &fs);
    if (ret != ESP_OK) {
        ESP_LOGE("AUDIO", "Failed to open codec: %s", esp_err_to_name(ret));
        return ret;
    }

    // Set reasonable volume (0-100)
    ret = esp_codec_dev_set_out_vol(speaker_codec, 60);
    if (ret != ESP_OK) {
        ESP_LOGW("AUDIO", "Failed to set volume: %s", esp_err_to_name(ret));
    }

    ESP_LOGI("AUDIO", "Audio codec initialized successfully");
    ESP_LOGI("AUDIO", "Sample rate: %d Hz, Channels: %d, Bits: %d", 
             AUDIO_SAMPLE_RATE, AUDIO_CHANNELS, AUDIO_BITS_PER_SAMPLE);

    return ESP_OK;
}

// Audio playback task
static void audio_playback_task(void *args)
{
    ESP_LOGI("AUDIO", "Audio playback task started");
    
    // Calculate audio data size
    size_t audio_data_size = music_pcm_end - music_pcm_start;
    ESP_LOGI("AUDIO", "Audio data size: %d bytes", audio_data_size);
    
    if (audio_data_size == 0) {
        ESP_LOGE("AUDIO", "No audio data found!");
        vTaskDelete(NULL);
        return;
    }
    
    // Initialize codec if not already done
    if (speaker_codec == NULL) {
        esp_err_t ret = init_audio_codec();
        if (ret != ESP_OK) {
            ESP_LOGE("AUDIO", "Failed to initialize audio codec in task");
            vTaskDelete(NULL);
            return;
        }
    }
    
    ESP_LOGI("AUDIO", "Starting audio playback...");
    
    // Playback loop
    while (1) {
        ESP_LOGI("AUDIO", "Playing audio file (%d bytes)", audio_data_size);
        
        // Write entire audio data at once
        int bytes_written = esp_codec_dev_write(speaker_codec, (uint8_t *)music_pcm_start, audio_data_size);
        
        if (bytes_written < 0) {
            ESP_LOGE("AUDIO", "Audio write error: %d", bytes_written);
        } else if (bytes_written != audio_data_size) {
            ESP_LOGW("AUDIO", "Partial write: %d/%d bytes", bytes_written, audio_data_size);
        } else {
            ESP_LOGI("AUDIO", "Audio playback completed. Written: %d bytes", bytes_written);
        }
        
        // Wait 5 seconds before next playback
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

esp_err_t start_audio_playback(void)
{
    // Initialize audio codec first
    esp_err_t ret = init_audio_codec();
    if (ret != ESP_OK) {
        return ret;
    }

    // Create audio playback task
    BaseType_t task_ret = xTaskCreate(
        audio_playback_task,
        "audio_playback", 
        8192,              // Increased stack size
        NULL, 
        5,                 // Medium priority
        NULL
    );

    if (task_ret != pdTRUE) {
        ESP_LOGE("AUDIO", "Failed to create audio playback task");
        return ESP_FAIL;
    }

    ESP_LOGI("AUDIO", "Audio playback task created successfully");
    return ESP_OK;
}


esp_err_t play_audio_once_safe(const uint8_t* audio_start, const uint8_t* audio_end)
{
    if (speaker_codec == NULL) {
        esp_err_t ret = init_audio_codec();
        if (ret != ESP_OK) {
            return ret;
        }
    }

    if (audio_start == NULL || audio_end == NULL || audio_end <= audio_start) {
        ESP_LOGE("AUDIO", "Invalid audio pointers");
        return ESP_ERR_INVALID_ARG;
    }

    size_t audio_data_size = audio_end - audio_start;
    if (audio_data_size == 0) {
        ESP_LOGE("AUDIO", "No audio data available");
        return ESP_FAIL;
    }

    // Ensure size is reasonable (less than 1MB for safety)
    if (audio_data_size > (1024 * 1024)) {
        ESP_LOGE("AUDIO", "Audio data too large: %d bytes", audio_data_size);
        return ESP_ERR_INVALID_SIZE;
    }

    ESP_LOGI("AUDIO", "Playing audio once (%d bytes)", audio_data_size);

    int bytes_written = esp_codec_dev_write(speaker_codec, (uint8_t *)audio_start, audio_data_size);
    
    if (bytes_written < 0) {
        ESP_LOGE("AUDIO", "Write error: %d", bytes_written);
        return ESP_FAIL;
    }

    if (bytes_written != audio_data_size) {
        ESP_LOGW("AUDIO", "Warning: Only wrote %d of %d bytes", bytes_written, audio_data_size);
    }

    ESP_LOGI("AUDIO", "Audio playback completed successfully");
    return ESP_OK;
}
esp_err_t play_audio_once(void) {
    return play_audio_once_safe(music_pcm_start, music_pcm_end);
}

esp_err_t play_audio_once1(void) {
    return play_audio_once_safe(music1_pcm_start, music1_pcm_end);
}

esp_err_t play_audio_once2(void) {
    return play_audio_once_safe(music2_pcm_start, music2_pcm_end);
}

// void init_audio_in_main(void)
// {
//     ESP_LOGI("MAIN", "Initializing audio system...");
    
//     // Initialize audio codec
//     esp_err_t ret = init_audio_codec();
//     if (ret != ESP_OK) {
//         ESP_LOGE("MAIN", "Failed to initialize audio codec");
//         return;
//     }

//     // Start audio playback task
//     ret = start_audio_playback();
//     if (ret != ESP_OK) {
//         ESP_LOGE("MAIN", "Failed to start audio playback");
//     } else {
//         ESP_LOGI("MAIN", "✅ Audio system initialized successfully");
//     }
// }



// ===========================================
// Utility Functions
// ===========================================

