// Card-based Layout Device Info Popup for LVGL
// Clean design without Memory and Version information
// Focuses on essential device data: Status, Users, Controller ID, Door Mode, Tenant, Branch

#include "ui.h"
#include "cJSON.h"
#include "device_protocol.h"
#include "mqtt_manager.h"

lv_obj_t *ui_DeviceInfoPopup = NULL;
lv_obj_t *ui_DeviceInfoCard = NULL;
lv_obj_t *ui_InfoButton = NULL;
// Replaced flow_sys reference

#define MIN_TOUCH_SIZE 44

// Card-based device info popup
void show_device_info(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    
    // Create overlay background
    ui_DeviceInfoPopup = lv_obj_create(lv_scr_act());
    lv_obj_set_size(ui_DeviceInfoPopup, 240, 320);
    lv_obj_set_style_bg_color(ui_DeviceInfoPopup, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(ui_DeviceInfoPopup, 180, 0);
    lv_obj_set_style_border_width(ui_DeviceInfoPopup, 0, 0);
    lv_obj_set_style_pad_all(ui_DeviceInfoPopup, 0, 0);
    
    // Main popup container
    lv_obj_t *popup_container = lv_obj_create(ui_DeviceInfoPopup);
    lv_obj_set_size(popup_container, 200, 240);
    lv_obj_center(popup_container);
    lv_obj_set_style_bg_color(popup_container, lv_color_white(), 0);
    lv_obj_set_style_radius(popup_container, 16, 0);
    lv_obj_set_style_border_width(popup_container, 0, 0);
    lv_obj_set_style_shadow_width(popup_container, 8, 0);
    lv_obj_set_style_shadow_opa(popup_container, LV_OPA_30, 0);
    lv_obj_set_style_pad_all(popup_container, 0, 0);
    
    // Header section with gradient-like effect
    lv_obj_t *header_section = lv_obj_create(popup_container);
    lv_obj_set_size(header_section, 220, 45);
    lv_obj_align(header_section, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(header_section, lv_color_hex(0x667eea), 0); // Purple gradient start
    lv_obj_set_style_radius(header_section, 16, 0);
    lv_obj_set_style_border_width(header_section, 0, 0);
    lv_obj_set_style_pad_all(header_section, 12, 0);
    
    // Title
    lv_obj_t *title = lv_label_create(header_section);
    lv_label_set_text(title, "Device Info");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 0, 0);
    
    // Close button
    lv_obj_t *close_btn = lv_button_create(header_section);
    lv_obj_set_size(close_btn, 24, 24);
    lv_obj_align(close_btn, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(close_btn, lv_color_hex(0xFF4757), 0); // Red close button
    lv_obj_set_style_radius(close_btn, 12, 0);
    lv_obj_set_style_border_width(close_btn, 0, 0);
    lv_obj_set_style_shadow_width(close_btn, 0, 0);
    lv_obj_add_event_cb(close_btn, close_device_info, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t *close_icon = lv_label_create(close_btn);
    lv_label_set_text(close_icon, LV_SYMBOL_CLOSE);
    lv_obj_set_style_text_color(close_icon, lv_color_white(), 0);
    lv_obj_set_style_text_font(close_icon, &lv_font_montserrat_12, 0);
    lv_obj_center(close_icon);
    
    // Cards container
    lv_obj_t *cards_container = lv_obj_create(popup_container);
    lv_obj_set_scrollbar_mode(cards_container, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(cards_container, 200, 175);
    lv_obj_align(cards_container, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_set_style_bg_opa(cards_container, 0, 0);
    lv_obj_set_style_border_width(cards_container, 0, 0);
    lv_obj_set_style_pad_all(cards_container, 16, 0);
    lv_obj_set_scrollbar_mode(cards_container, LV_SCROLLBAR_MODE_OFF);
    
    // Card dimensions and positions
    int card_width = 70;
    int card_height = 45;
    int card_spacing = 8;
    
    // Status Card (Top Left)
    lv_obj_t *status_card = lv_obj_create(cards_container);
    lv_obj_set_scrollbar_mode(status_card, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(status_card, card_width, card_height);
    lv_obj_set_pos(status_card, 0, 0);
    lv_obj_set_style_bg_color(status_card, lv_color_hex(0xf8f9ff), 0);
    lv_obj_set_style_radius(status_card, 12, 0);
    lv_obj_set_style_border_width(status_card, 0, 0);
    lv_obj_set_style_border_color(status_card, lv_color_hex(0x667eea), 0);
    lv_obj_set_style_border_side(status_card, LV_BORDER_SIDE_LEFT, 0);
    lv_obj_set_style_border_width(status_card, 3, 0);
    lv_obj_set_style_pad_all(status_card, 8, 0);
    
    lv_obj_t *status_label = lv_label_create(status_card);
    lv_label_set_text(status_label, "STATUS");
    lv_obj_set_style_text_font(status_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(status_label, lv_color_hex(0x666666), 0);
    lv_obj_align(status_label, LV_ALIGN_TOP_MID, 0, 0);
    
    lv_obj_t *status_value = lv_label_create(status_card);
    bool is_online = mqtt_is_connected() || mqtt_is_connected_ethernet();
    lv_label_set_text(status_value, is_online ? "Online" : "Offline");
    lv_obj_set_style_text_font(status_value, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(status_value, lv_color_hex(0x333333), 0);
    lv_obj_align(status_value, LV_ALIGN_CENTER, 0, 8);
    
    // Users Card (Top Right)
    lv_obj_t *users_card = lv_obj_create(cards_container);
    lv_obj_set_scrollbar_mode(users_card, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(users_card, card_width, card_height);
    lv_obj_set_pos(users_card, card_width + card_spacing, 0);
    lv_obj_set_style_bg_color(users_card, lv_color_hex(0xf8f9ff), 0);
    lv_obj_set_style_radius(users_card, 12, 0);
    lv_obj_set_style_border_width(users_card, 0, 0);
    lv_obj_set_style_border_color(users_card, lv_color_hex(0x667eea), 0);
    lv_obj_set_style_border_side(users_card, LV_BORDER_SIDE_LEFT, 0);
    lv_obj_set_style_border_width(users_card, 3, 0);
    lv_obj_set_style_pad_all(users_card, 8, 0);
    
    lv_obj_t *users_label = lv_label_create(users_card);
    lv_label_set_text(users_label, "USERS");
    lv_obj_set_style_text_font(users_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(users_label, lv_color_hex(0x666666), 0);
    lv_obj_align(users_label, LV_ALIGN_TOP_MID, 0, 0);
    
    lv_obj_t *users_value = lv_label_create(users_card);
    char users_text[16];
    snprintf(users_text, sizeof(users_text), "%d", user_count);
    lv_label_set_text(users_value, users_text);
    lv_obj_set_style_text_font(users_value, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(users_value, lv_color_hex(0x333333), 0);
    lv_obj_align(users_value, LV_ALIGN_CENTER, 0, 8);
    
    // Controller ID Card (Full Width)
    lv_obj_t *controller_card = lv_obj_create(cards_container);
    lv_obj_set_scrollbar_mode(controller_card, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(controller_card, (card_width * 2) + card_spacing, card_height);
    lv_obj_set_pos(controller_card, 0, card_height + card_spacing);
    lv_obj_set_style_bg_color(controller_card, lv_color_hex(0xf8f9ff), 0);
    lv_obj_set_style_radius(controller_card, 12, 0);
    lv_obj_set_style_border_width(controller_card, 0, 0);
    lv_obj_set_style_border_color(controller_card, lv_color_hex(0x667eea), 0);
    lv_obj_set_style_border_side(controller_card, LV_BORDER_SIDE_LEFT, 0);
    lv_obj_set_style_border_width(controller_card, 3, 0);
    lv_obj_set_style_pad_all(controller_card, 8, 0);
    
    lv_obj_t *controller_label = lv_label_create(controller_card);
    lv_label_set_text(controller_label, "CONTROLLER ID");
    lv_obj_set_style_text_font(controller_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(controller_label, lv_color_hex(0x666666), 0);
    lv_obj_align(controller_label, LV_ALIGN_TOP_MID, 0, 0);
    
    lv_obj_t *controller_value = lv_label_create(controller_card);
    char my_uuid[32] = "Unknown";
    device_protocol_get_uuid(my_uuid, sizeof(my_uuid));
    lv_label_set_text(controller_value, my_uuid);

    lv_obj_set_style_text_font(controller_value, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(controller_value, lv_color_hex(0x333333), 0);
    lv_obj_align(controller_value, LV_ALIGN_CENTER, 0, 8);
    
    // Get additional info from config file
    char door_mode_text[32] = "Unknown";
    char tenant_text[64] = "Not Set";
    char branch_text[64] = "Not Set";
    
    FILE *config_file = fopen("/spiffs/controller_config.json", "r");
    if (config_file) {
        fseek(config_file, 0, SEEK_END);
        long file_size = ftell(config_file);
        fseek(config_file, 0, SEEK_SET);
        
        if (file_size > 0 && file_size < 2048) {
            char *file_buffer = malloc(file_size + 1);
            if (file_buffer) {
                fread(file_buffer, 1, file_size, config_file);
                file_buffer[file_size] = '\0';
                
                cJSON *config_json = cJSON_Parse(file_buffer);
                if (config_json) {
                    cJSON *door_mode = cJSON_GetObjectItem(config_json, "doorMode");
                    cJSON *tenant_info = cJSON_GetObjectItem(config_json, "tenant");
                    cJSON *branch_info = cJSON_GetObjectItem(config_json, "branch");
                    
                    if (door_mode && cJSON_IsString(door_mode)) {
                        strncpy(door_mode_text, door_mode->valuestring, sizeof(door_mode_text) - 1);
                    }
                    
                    if (tenant_info) {
                        cJSON *tenant_name = cJSON_GetObjectItem(tenant_info, "tenantName");
                        if (tenant_name && cJSON_IsString(tenant_name)) {
                            strncpy(tenant_text, tenant_name->valuestring, sizeof(tenant_text) - 1);
                        }
                    }
                    
                    if (branch_info) {
                        cJSON *branch_name = cJSON_GetObjectItem(branch_info, "branchName");
                        if (branch_name && cJSON_IsString(branch_name)) {
                            strncpy(branch_text, branch_name->valuestring, sizeof(branch_text) - 1);
                        }
                    }
                    
                    cJSON_Delete(config_json);
                }
                free(file_buffer);
            }
        }
        fclose(config_file);
    }
    
    // Door Mode Card (Bottom Left)
    lv_obj_t *mode_card = lv_obj_create(cards_container);
    lv_obj_set_scrollbar_mode(mode_card, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(mode_card, card_width, card_height);
    lv_obj_set_pos(mode_card, 0, (card_height + card_spacing) * 2);
    lv_obj_set_style_bg_color(mode_card, lv_color_hex(0xf8f9ff), 0);
    lv_obj_set_style_radius(mode_card, 12, 0);
    lv_obj_set_style_border_width(mode_card, 0, 0);
    lv_obj_set_style_border_color(mode_card, lv_color_hex(0x667eea), 0);
    lv_obj_set_style_border_side(mode_card, LV_BORDER_SIDE_LEFT, 0);
    lv_obj_set_style_border_width(mode_card, 3, 0);
    lv_obj_set_style_pad_all(mode_card, 8, 0);
    
    lv_obj_t *mode_label = lv_label_create(mode_card);
    lv_label_set_text(mode_label, "MODE");
    lv_obj_set_style_text_font(mode_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(mode_label, lv_color_hex(0x666666), 0);
    lv_obj_align(mode_label, LV_ALIGN_TOP_MID, 0, 0);
    
    lv_obj_t *mode_value = lv_label_create(mode_card);
    lv_label_set_text(mode_value, door_mode_text);
    lv_obj_set_style_text_font(mode_value, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(mode_value, lv_color_hex(0x333333), 0);
    lv_obj_align(mode_value, LV_ALIGN_CENTER, 0, 8);
    
    // Tenant Card (Bottom Right) - only show if we have tenant info
    if (strcmp(tenant_text, "Not Set") != 0) {
        lv_obj_t *tenant_card = lv_obj_create(cards_container);
        lv_obj_set_scrollbar_mode(tenant_card, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_size(tenant_card, card_width, card_height);
        lv_obj_set_pos(tenant_card, card_width + card_spacing, (card_height + card_spacing) * 2);
        lv_obj_set_style_bg_color(tenant_card, lv_color_hex(0xf8f9ff), 0);
        lv_obj_set_style_radius(tenant_card, 12, 0);
        lv_obj_set_style_border_width(tenant_card, 0, 0);
        lv_obj_set_style_border_color(tenant_card, lv_color_hex(0x667eea), 0);
        lv_obj_set_style_border_side(tenant_card, LV_BORDER_SIDE_LEFT, 0);
        lv_obj_set_style_border_width(tenant_card, 3, 0);
        lv_obj_set_style_pad_all(tenant_card, 8, 0);
        
        lv_obj_t *tenant_label = lv_label_create(tenant_card);
        lv_label_set_text(tenant_label, "TENANT");
        lv_obj_set_style_text_font(tenant_label, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(tenant_label, lv_color_hex(0x666666), 0);
        lv_obj_align(tenant_label, LV_ALIGN_TOP_MID, 0, 0);
        
        lv_obj_t *tenant_value = lv_label_create(tenant_card);
        // Truncate long tenant names
        if (strlen(tenant_text) > 12) {
            tenant_text[9] = '.';
            tenant_text[10] = '.';
            tenant_text[11] = '.';
            tenant_text[12] = '\0';
        }
        lv_label_set_text(tenant_value, tenant_text);
        lv_obj_set_style_text_font(tenant_value, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(tenant_value, lv_color_hex(0x333333), 0);
        lv_obj_align(tenant_value, LV_ALIGN_CENTER, 0, 8);
    }
}

void close_device_info(lv_event_t *e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && ui_DeviceInfoPopup) {
        lv_obj_delete(ui_DeviceInfoPopup);
        ui_DeviceInfoPopup = NULL;
    }
}

void ui_Screen4_screen_init(void)
{
    ui_Screen4 = lv_obj_create(NULL);
    lv_obj_remove_flag(ui_Screen4, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_bg_color(ui_Screen4, lv_color_hex(0xF2F2F7), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen4, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Header Section
    lv_obj_t *header = lv_obj_create(ui_Screen4);
    lv_obj_set_size(header, 240, 26);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x007AFF), 0);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_shadow_width(header, 2, 0);
    lv_obj_set_style_shadow_opa(header, LV_OPA_10, 0);

    // Back button
    ui_Button2 = lv_button_create(header);
    lv_obj_set_size(ui_Button2, MIN_TOUCH_SIZE, MIN_TOUCH_SIZE);
    lv_obj_align(ui_Button2, LV_ALIGN_LEFT_MID, 5, 0);
    lv_obj_set_style_bg_color(ui_Button2, lv_color_hex(0x34C759), 0);
    lv_obj_set_style_border_width(ui_Button2, 0, 0);
    lv_obj_set_style_shadow_width(ui_Button2, 0, 0);
    
    lv_obj_t *back_icon = lv_label_create(ui_Button2);
    lv_label_set_text(back_icon, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_font(back_icon, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(back_icon, lv_color_white(), 0);
    lv_obj_center(back_icon);

    // Header title
    lv_obj_t *header_title = lv_label_create(header);
    lv_label_set_text(header_title, "Dashboard");
    lv_obj_set_style_text_font(header_title, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(header_title, lv_color_white(), 0);
    lv_obj_center(header_title);

    // Status indicator
    lv_obj_t *status_dot = lv_obj_create(header);
    lv_obj_set_size(status_dot, 8, 8);
    lv_obj_align(status_dot, LV_ALIGN_RIGHT_MID, -12, 0);
    lv_obj_set_style_bg_color(status_dot, lv_color_hex(0x34C759), 0);
    lv_obj_set_style_radius(status_dot, 4, 0);
    lv_obj_set_style_border_width(status_dot, 0, 0);

    // Main Content Container (Scrollable for 5 cards)
    lv_obj_t *content_container = lv_obj_create(ui_Screen4);
    lv_obj_set_scrollbar_mode(content_container, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_size(content_container, 220, 280);
    lv_obj_align(content_container, LV_ALIGN_TOP_MID, 0, 36);
    lv_obj_set_style_bg_color(content_container, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_radius(content_container, 12, 0);
    lv_obj_set_style_border_width(content_container, 0, 0);
    lv_obj_set_style_shadow_width(content_container, 4, 0);
    lv_obj_set_style_shadow_opa(content_container, LV_OPA_10, 0);
    lv_obj_set_style_pad_all(content_container, 20, 0);

    // Grid container for cards (2x3 layout to accommodate 5 cards)
    lv_obj_t *grid_container = lv_obj_create(content_container);
    lv_obj_set_size(grid_container, 180, 240);
    lv_obj_align(grid_container, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_opa(grid_container, 0, 0);
    lv_obj_set_style_border_width(grid_container, 0, 0);
    lv_obj_set_style_pad_all(grid_container, 0, 0);

    // Card dimensions
    int card_width = 80;
    int card_height = 70;

    // User List Card (Position: 0, 0)
    lv_obj_t *user_list_card = lv_obj_create(grid_container);
    lv_obj_set_scrollbar_mode(user_list_card, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(user_list_card, card_width, card_height);
    lv_obj_set_pos(user_list_card, 0, 0);
    lv_obj_set_style_bg_color(user_list_card, lv_color_hex(0x34C759), 0);
    lv_obj_set_style_radius(user_list_card, 12, 0);
    lv_obj_set_style_border_width(user_list_card, 0, 0);
    lv_obj_set_style_shadow_width(user_list_card, 2, 0);
    lv_obj_set_style_shadow_opa(user_list_card, LV_OPA_20, 0);

    ui_Button12 = lv_button_create(user_list_card);
    lv_obj_set_size(ui_Button12, card_width, card_height);
    lv_obj_center(ui_Button12);
    lv_obj_set_style_bg_opa(ui_Button12, 0, 0);
    lv_obj_set_style_border_width(ui_Button12, 0, 0);
    lv_obj_set_style_shadow_width(ui_Button12, 0, 0);

    lv_obj_t *user_list_icon = lv_label_create(ui_Button12);
    lv_label_set_text(user_list_icon, LV_SYMBOL_LIST);
    lv_obj_set_style_text_font(user_list_icon, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(user_list_icon, lv_color_white(), 0);
    lv_obj_align(user_list_icon, LV_ALIGN_CENTER, 0, -8);

    ui_Label28 = lv_label_create(ui_Button12);
    lv_label_set_text(ui_Label28, "User List");
    lv_obj_set_style_text_font(ui_Label28, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(ui_Label28, lv_color_white(), 0);
    lv_obj_align(ui_Label28, LV_ALIGN_CENTER, 0, 12);
    
    // Network Card (Position: 100, 0)
    lv_obj_t *network_card = lv_obj_create(grid_container);
    lv_obj_set_scrollbar_mode(network_card, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(network_card, card_width, card_height);
    lv_obj_set_pos(network_card, 100, 0);
    lv_obj_set_style_bg_color(network_card, lv_color_hex(0xFF9500), 0);
    lv_obj_set_style_radius(network_card, 12, 0);
    lv_obj_set_style_border_width(network_card, 0, 0);
    lv_obj_set_style_shadow_width(network_card, 2, 0);
    lv_obj_set_style_shadow_opa(network_card, LV_OPA_20, 0);

    ui_Button17 = lv_button_create(network_card);
    lv_obj_set_size(ui_Button17, card_width, card_height);
    lv_obj_center(ui_Button17);
    lv_obj_set_style_bg_opa(ui_Button17, 0, 0);
    lv_obj_set_style_border_width(ui_Button17, 0, 0);
    lv_obj_set_style_shadow_width(ui_Button17, 0, 0);

    lv_obj_t *network_icon = lv_label_create(ui_Button17);
    lv_label_set_text(network_icon, LV_SYMBOL_WIFI);
    lv_obj_set_style_text_font(network_icon, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(network_icon, lv_color_white(), 0);
    lv_obj_align(network_icon, LV_ALIGN_CENTER, 0, -8);

    ui_Label29 = lv_label_create(ui_Button17);
    lv_label_set_text(ui_Label29, "Network");
    lv_obj_set_style_text_font(ui_Label29, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(ui_Label29, lv_color_white(), 0);
    lv_obj_align(ui_Label29, LV_ALIGN_CENTER, 0, 12);
    
    // Settings Card (Position: 0, 85)
    lv_obj_t *settings_card = lv_obj_create(grid_container);
    lv_obj_set_scrollbar_mode(settings_card, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(settings_card, card_width, card_height);
    lv_obj_set_pos(settings_card, 0, 85);
    lv_obj_set_style_bg_color(settings_card, lv_color_hex(0x5856D6), 0);
    lv_obj_set_style_radius(settings_card, 12, 0);
    lv_obj_set_style_border_width(settings_card, 0, 0);
    lv_obj_set_style_shadow_width(settings_card, 2, 0);
    lv_obj_set_style_shadow_opa(settings_card, LV_OPA_20, 0);

    ui_Button15 = lv_button_create(settings_card);
    lv_obj_set_size(ui_Button15, card_width, card_height);
    lv_obj_center(ui_Button15);
    lv_obj_set_style_bg_opa(ui_Button15, 0, 0);
    lv_obj_set_style_border_width(ui_Button15, 0, 0);
    lv_obj_set_style_shadow_width(ui_Button15, 0, 0);

    lv_obj_t *settings_icon = lv_label_create(ui_Button15);
    lv_label_set_text(settings_icon, LV_SYMBOL_SETTINGS);
    lv_obj_set_style_text_font(settings_icon, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(settings_icon, lv_color_white(), 0);
    lv_obj_align(settings_icon, LV_ALIGN_CENTER, 0, -8);

    ui_Label8 = lv_label_create(ui_Button15);
    lv_label_set_text(ui_Label8, "Settings");
    lv_obj_set_style_text_font(ui_Label8, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(ui_Label8, lv_color_white(), 0);
    lv_obj_align(ui_Label8, LV_ALIGN_CENTER, 0, 12);
// Device Info Card (Position: 100, 85) - Now in Add User's original position
    ui_DeviceInfoCard = lv_obj_create(grid_container);
    lv_obj_set_scrollbar_mode(ui_DeviceInfoCard, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(ui_DeviceInfoCard, card_width, card_height);
    lv_obj_set_pos(ui_DeviceInfoCard, 100, 85);
    lv_obj_set_style_bg_color(ui_DeviceInfoCard, lv_color_hex(0xFF2D92), 0); // iOS pink/magenta
    lv_obj_set_style_radius(ui_DeviceInfoCard, 12, 0);
    lv_obj_set_style_border_width(ui_DeviceInfoCard, 0, 0);
    lv_obj_set_style_shadow_width(ui_DeviceInfoCard, 2, 0);
    lv_obj_set_style_shadow_opa(ui_DeviceInfoCard, LV_OPA_20, 0);

    ui_InfoButton = lv_button_create(ui_DeviceInfoCard);
    lv_obj_set_size(ui_InfoButton, card_width, card_height);
    lv_obj_center(ui_InfoButton);
    lv_obj_set_style_bg_opa(ui_InfoButton, 0, 0);
    lv_obj_set_style_border_width(ui_InfoButton, 0, 0);
    lv_obj_set_style_shadow_width(ui_InfoButton, 0, 0);
    lv_obj_add_event_cb(ui_InfoButton, show_device_info, LV_EVENT_CLICKED, NULL);

    lv_obj_t *info_icon = lv_label_create(ui_InfoButton);
    lv_label_set_text(info_icon, LV_SYMBOL_EYE_OPEN);
    lv_obj_set_style_text_font(info_icon, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(info_icon, lv_color_white(), 0);
    lv_obj_align(info_icon, LV_ALIGN_CENTER, 0, -8);

    lv_obj_t *info_label = lv_label_create(ui_InfoButton);
    lv_label_set_text(info_label, "Device Info");
    lv_obj_set_style_text_font(info_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(info_label, lv_color_white(), 0);
    lv_obj_align(info_label, LV_ALIGN_CENTER, 0, 12);

    // Add User Card (Position: 50, 170) - Now in Device Info's original position
    add_user_card = lv_obj_create(grid_container);
    lv_obj_set_scrollbar_mode(add_user_card, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(add_user_card, card_width, card_height);
    lv_obj_set_pos(add_user_card, 50, 170);
    lv_obj_set_style_bg_color(add_user_card, lv_color_hex(0x007AFF), 0);
    lv_obj_set_style_radius(add_user_card, 12, 0);
    lv_obj_set_style_border_width(add_user_card, 0, 0);
    lv_obj_set_style_shadow_width(add_user_card, 2, 0);
    lv_obj_set_style_shadow_opa(add_user_card, LV_OPA_20, 0);

    ui_Button5 = lv_button_create(add_user_card);
    lv_obj_set_size(ui_Button5, card_width, card_height);
    lv_obj_center(ui_Button5);
    lv_obj_set_style_bg_opa(ui_Button5, 0, 0);
    lv_obj_set_style_border_width(ui_Button5, 0, 0);
    lv_obj_set_style_shadow_width(ui_Button5, 0, 0);

    lv_obj_t *add_user_icon = lv_label_create(ui_Button5);
    lv_label_set_text(add_user_icon, LV_SYMBOL_PLUS);
    lv_obj_set_style_text_font(add_user_icon, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(add_user_icon, lv_color_white(), 0);
    lv_obj_align(add_user_icon, LV_ALIGN_CENTER, 0, -8);

    ui_Label27 = lv_label_create(ui_Button5);
    lv_label_set_text(ui_Label27, "Add User");
    lv_obj_set_style_text_font(ui_Label27, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(ui_Label27, lv_color_white(), 0);
    lv_obj_align(ui_Label27, LV_ALIGN_CENTER, 0, 12);

    // Add event handlers for existing buttons
    lv_obj_add_event_cb(ui_Button5, ui_event_Button5, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Button12, ui_event_Button12, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Button2, ui_event_Button2, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Button15, ui_event_Button15, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Button17, ui_event_Button17, LV_EVENT_ALL, NULL);
}