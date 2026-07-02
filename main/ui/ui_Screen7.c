#include "ui.h"
#include "gui.h"
#include "finger.h"

void ui_Screen7_screen_init(void)
{
    ui_Screen7 = lv_obj_create(NULL);
    lv_obj_remove_flag(ui_Screen7, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui_Screen7, lv_color_hex(0xF8FAFC), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen7, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Header Section - Compact for 240x320
    lv_obj_t *header = lv_obj_create(ui_Screen7);
    lv_obj_set_size(header, 240, 35);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x1E40AF), 0);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_shadow_width(header, 3, 0);
    lv_obj_set_style_shadow_opa(header, LV_OPA_10, 0);

    // Back button - Small
    ui_Button23 = lv_button_create(header);
    lv_obj_set_size(ui_Button23, 25, 20);
    lv_obj_align(ui_Button23, LV_ALIGN_LEFT_MID, 5, 0);
    lv_obj_set_style_bg_color(ui_Button23, lv_color_hex(0x1D4ED8), 0);
    lv_obj_set_style_radius(ui_Button23, 3, 0);
    lv_obj_set_style_border_width(ui_Button23, 0, 0);
    lv_obj_set_style_shadow_width(ui_Button23, 0, 0);
    
    lv_obj_t *back_icon = lv_label_create(ui_Button23);
    lv_label_set_text(back_icon, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_font(back_icon, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(back_icon, lv_color_white(), 0);
    lv_obj_center(back_icon);

    // Header title - Compact
    lv_obj_t *header_title = lv_label_create(header);
    lv_label_set_text(header_title, "Network");
    lv_obj_set_style_text_font(header_title, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(header_title, lv_color_white(), 0);
    lv_obj_center(header_title);

    // Connection status indicator
    lv_obj_t *status_dot = lv_obj_create(header);
    lv_obj_set_size(status_dot, 6, 6);
    lv_obj_align(status_dot, LV_ALIGN_RIGHT_MID, -8, 0);
    lv_obj_set_style_bg_color(status_dot, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_radius(status_dot, 3, 0);
    lv_obj_set_style_border_width(status_dot, 0, 0);

    // Main Content Container - Scrollable
    lv_obj_t *content_container = lv_obj_create(ui_Screen7);
    lv_obj_set_size(content_container, 230, 275);
    lv_obj_align(content_container, LV_ALIGN_TOP_MID, 0, 40);
    lv_obj_set_style_bg_color(content_container, lv_color_white(), 0);
    lv_obj_set_style_radius(content_container, 6, 0);
    lv_obj_set_style_border_width(content_container, 0, 0);
    lv_obj_set_style_shadow_width(content_container, 4, 0);
    lv_obj_set_style_shadow_opa(content_container, LV_OPA_10, 0);
    lv_obj_set_style_pad_all(content_container, 8, 0);
    
    // Enable scrolling
    lv_obj_set_scroll_dir(content_container, LV_DIR_VER);
    lv_obj_set_style_pad_row(content_container, 6, 0);

    // WiFi Section - Compact
    lv_obj_t *wifi_section = lv_obj_create(content_container);
    lv_obj_set_size(wifi_section, 214, 55);
    lv_obj_align(wifi_section, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(wifi_section, lv_color_hex(0xF0F9FF), 0);
    lv_obj_set_style_radius(wifi_section, 6, 0);
    lv_obj_set_style_border_width(wifi_section, 1, 0);
    lv_obj_set_style_border_color(wifi_section, lv_color_hex(0xBAE6FD), 0);
    lv_obj_set_style_pad_all(wifi_section, 6, 0);

    // WiFi icon and label
    lv_obj_t *wifi_icon = lv_label_create(wifi_section);
    lv_label_set_text(wifi_icon, LV_SYMBOL_WIFI);
    lv_obj_set_style_text_font(wifi_icon, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(wifi_icon, lv_color_hex(0x0284C7), 0);
    lv_obj_align(wifi_icon, LV_ALIGN_LEFT_MID, 3, -8);

    ui_Label7 = lv_label_create(wifi_section);
    lv_label_set_text(ui_Label7, "WiFi");
    lv_obj_set_style_text_font(ui_Label7, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ui_Label7, lv_color_hex(0x1F2937), 0);
    lv_obj_align(ui_Label7, LV_ALIGN_LEFT_MID, 25, -8);

    // WiFi status
    lv_obj_t *wifi_status = lv_label_create(wifi_section);
    lv_label_set_text(wifi_status, "Wireless network");
    lv_obj_set_style_text_font(wifi_status, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(wifi_status, lv_color_hex(0x6B7280), 0);
    lv_obj_align(wifi_status, LV_ALIGN_LEFT_MID, 25, 6);

    // WiFi switch - Smaller
    ui_Switch1 = lv_switch_create(wifi_section);
    lv_obj_set_size(ui_Switch1, 35, 18);
    lv_obj_align(ui_Switch1, LV_ALIGN_RIGHT_MID, -3, 0);
    lv_obj_set_style_bg_color(ui_Switch1, lv_color_hex(0xE5E7EB), 0);
    lv_obj_set_style_border_width(ui_Switch1, 0, 0);
    lv_obj_set_style_bg_color(ui_Switch1, lv_color_hex(0x3B82F6), LV_PART_INDICATOR | LV_STATE_CHECKED);

    // WiFi strength indicator - Compact
    ui_Slider3 = lv_slider_create(wifi_section);
    lv_obj_set_size(ui_Slider3, 40, 5);
    lv_obj_align(ui_Slider3, LV_ALIGN_RIGHT_MID, -45, 0);
    lv_slider_set_range(ui_Slider3, 0, 100);
    lv_slider_set_value(ui_Slider3, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(ui_Slider3, lv_color_hex(0xE5E7EB), 0);
    lv_obj_set_style_bg_color(ui_Slider3, lv_color_hex(0x10B981), LV_PART_INDICATOR);
    lv_obj_add_flag(ui_Slider3, LV_OBJ_FLAG_ADV_HITTEST);

    // Ethernet Section - Compact
    lv_obj_t *ethernet_section = lv_obj_create(content_container);
    lv_obj_set_size(ethernet_section, 214, 55);
    lv_obj_align(ethernet_section, LV_ALIGN_TOP_MID, 0, 65);
    lv_obj_set_style_bg_color(ethernet_section, lv_color_hex(0xF0FDF4), 0);
    lv_obj_set_style_radius(ethernet_section, 6, 0);
    lv_obj_set_style_border_width(ethernet_section, 1, 0);
    lv_obj_set_style_border_color(ethernet_section, lv_color_hex(0xBBF7D0), 0);
    lv_obj_set_style_pad_all(ethernet_section, 6, 0);

    // Ethernet icon and label
    lv_obj_t *eth_icon = lv_label_create(ethernet_section);
    lv_label_set_text(eth_icon, LV_SYMBOL_USB);
    lv_obj_set_style_text_font(eth_icon, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(eth_icon, lv_color_hex(0x16A34A), 0);
    lv_obj_align(eth_icon, LV_ALIGN_LEFT_MID, 3, -8);

    ui_Label21 = lv_label_create(ethernet_section);
    lv_label_set_text(ui_Label21, "Ethernet");
    lv_obj_set_style_text_font(ui_Label21, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ui_Label21, lv_color_hex(0x1F2937), 0);
    lv_obj_align(ui_Label21, LV_ALIGN_LEFT_MID, 25, -8);

    // Ethernet status
    lv_obj_t *eth_status = lv_label_create(ethernet_section);
    lv_label_set_text(eth_status, "Wired network");
    lv_obj_set_style_text_font(eth_status, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(eth_status, lv_color_hex(0x6B7280), 0);
    lv_obj_align(eth_status, LV_ALIGN_LEFT_MID, 25, 6);

    ui_Switch3 = lv_switch_create(ethernet_section);
    lv_obj_set_size(ui_Switch3, 35, 18);
    lv_obj_align(ui_Switch3, LV_ALIGN_RIGHT_MID, -3, 0);
    lv_obj_set_style_bg_color(ui_Switch3, lv_color_hex(0xE5E7EB), 0);
    lv_obj_set_style_border_width(ui_Switch3, 0, 0);
    lv_obj_set_style_bg_color(ui_Switch3, lv_color_hex(0x10B981), LV_PART_INDICATOR | LV_STATE_CHECKED);

    // Connection Status Section - Compact
    lv_obj_t *status_section = lv_obj_create(content_container);
    lv_obj_set_size(status_section, 214, 40);
    lv_obj_align(status_section, LV_ALIGN_TOP_MID, 0, 130);
    lv_obj_set_style_bg_color(status_section, lv_color_hex(0xFEF3C7), 0);
    lv_obj_set_style_radius(status_section, 6, 0);
    lv_obj_set_style_border_width(status_section, 1, 0);
    lv_obj_set_style_border_color(status_section, lv_color_hex(0xFDE047), 0);
    lv_obj_set_style_pad_all(status_section, 6, 0);

    lv_obj_t *status_icon = lv_label_create(status_section);
    lv_label_set_text(status_icon, LV_SYMBOL_WARNING);
    lv_obj_set_style_text_font(status_icon, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(status_icon, lv_color_hex(0xD97706), 0);
    lv_obj_align(status_icon, LV_ALIGN_LEFT_MID, 3, 0);

    ui_Label22 = lv_label_create(status_section);
    lv_label_set_text(ui_Label22, "Status: Disconnected");
    lv_obj_set_style_text_font(ui_Label22, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(ui_Label22, lv_color_hex(0x92400E), 0);
    lv_obj_align(ui_Label22, LV_ALIGN_LEFT_MID, 20, 0);

    // Quick Action Buttons - Compact
    lv_obj_t *actions_section = lv_obj_create(content_container);
    lv_obj_set_size(actions_section, 214, 35);
    lv_obj_align(actions_section, LV_ALIGN_TOP_MID, 0, 180);
    lv_obj_set_style_bg_opa(actions_section, 0, 0);
    lv_obj_set_style_border_width(actions_section, 0, 0);
    lv_obj_set_style_pad_all(actions_section, 3, 0);

    // WiFi Setup Button
    lv_obj_t *wifi_setup_btn = lv_button_create(actions_section);
    lv_obj_set_size(wifi_setup_btn, 100, 28);
    lv_obj_align(wifi_setup_btn, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_color(wifi_setup_btn, lv_color_hex(0x3B82F6), 0);
    lv_obj_set_style_radius(wifi_setup_btn, 4, 0);
    lv_obj_set_style_border_width(wifi_setup_btn, 0, 0);

    lv_obj_t *wifi_btn_label = lv_label_create(wifi_setup_btn);
    lv_label_set_text(wifi_btn_label, "WiFi Setup");
    lv_obj_set_style_text_font(wifi_btn_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(wifi_btn_label, lv_color_white(), 0);
    lv_obj_center(wifi_btn_label);

    // Add event for WiFi setup button to show popup
    lv_obj_add_event_cb(wifi_setup_btn, wifi_setup_btn_handler, LV_EVENT_CLICKED, NULL);

    // Ethernet Setup Button
    lv_obj_t *eth_setup_btn = lv_button_create(actions_section);
    lv_obj_set_size(eth_setup_btn, 100, 28);
    lv_obj_align(eth_setup_btn, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(eth_setup_btn, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_radius(eth_setup_btn, 4, 0);
    lv_obj_set_style_border_width(eth_setup_btn, 0, 0);

    lv_obj_t *eth_btn_label = lv_label_create(eth_setup_btn);
    lv_label_set_text(eth_btn_label, "Eth Setup");
    lv_obj_set_style_text_font(eth_btn_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(eth_btn_label, lv_color_white(), 0);
    lv_obj_center(eth_btn_label);

    // WiFi Popup - Resized for 240x320 with proper layering
    ui_wifi_popup = lv_obj_create(ui_Screen7);
    lv_obj_set_size(ui_wifi_popup, 230, 300);
    lv_obj_center(ui_wifi_popup);
    lv_obj_add_flag(ui_wifi_popup, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(ui_wifi_popup, lv_color_white(), 0);
    lv_obj_set_style_radius(ui_wifi_popup, 6, 0);
    lv_obj_set_style_border_width(ui_wifi_popup, 0, 0);
    lv_obj_set_style_shadow_width(ui_wifi_popup, 6, 0);
    lv_obj_set_style_shadow_opa(ui_wifi_popup, LV_OPA_20, 0);
    lv_obj_set_style_pad_all(ui_wifi_popup, 0, 0);

    // WiFi popup header - Fixed at top
    lv_obj_t *wifi_header = lv_obj_create(ui_wifi_popup);
    lv_obj_set_size(wifi_header, 230, 30);
    lv_obj_align(wifi_header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(wifi_header, lv_color_hex(0x3B82F6), 0);
    lv_obj_set_style_radius(wifi_header, 6, 0);
    lv_obj_set_style_border_width(wifi_header, 0, 0);
    lv_obj_set_style_pad_all(wifi_header, 0, 0);

    ui_Label23 = lv_label_create(wifi_header);
    lv_label_set_text(ui_Label23, "WiFi Settings");
    lv_obj_set_style_text_font(ui_Label23, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ui_Label23, lv_color_white(), 0);
    lv_obj_center(ui_Label23);

    // WiFi controls - Fixed positioning with higher z-index
    lv_obj_t *wifi_controls = lv_obj_create(ui_wifi_popup);
    lv_obj_set_size(wifi_controls, 230, 35);
    lv_obj_align(wifi_controls, LV_ALIGN_TOP_MID, 0, 30);
    lv_obj_set_style_bg_color(wifi_controls, lv_color_hex(0xF8F9FA), 0);
    lv_obj_set_style_border_width(wifi_controls, 0, 0);
    lv_obj_set_style_border_color(wifi_controls, lv_color_hex(0xE5E7EB), LV_PART_MAIN);
    lv_obj_set_style_border_width(wifi_controls, 1, LV_PART_MAIN);
    lv_obj_set_style_border_side(wifi_controls, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN);
    lv_obj_set_style_pad_all(wifi_controls, 5, 0);

    // Back button - Ensure it's visible and clickable
    ui_Button22 = lv_button_create(wifi_controls);
    lv_obj_set_size(ui_Button22, 50, 25);
    lv_obj_align(ui_Button22, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_color(ui_Button22, lv_color_hex(0x6B7280), 0);
    lv_obj_set_style_radius(ui_Button22, 4, 0);
    lv_obj_set_style_border_width(ui_Button22, 0, 0);
    lv_obj_set_style_shadow_width(ui_Button22, 2, 0);
    lv_obj_set_style_shadow_opa(ui_Button22, LV_OPA_30, 0);
    lv_obj_remove_flag(ui_Button22, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui_Button22, LV_OBJ_FLAG_CLICKABLE);

    ui_Label30 = lv_label_create(ui_Button22);
    lv_label_set_text(ui_Label30, "Back");
    lv_obj_set_style_text_font(ui_Label30, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(ui_Label30, lv_color_white(), 0);
    lv_obj_center(ui_Label30);

    // Scan button - Right side
    ui_Button19 = lv_button_create(wifi_controls);
    lv_obj_set_size(ui_Button19, 50, 25);
    lv_obj_align(ui_Button19, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(ui_Button19, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_radius(ui_Button19, 4, 0);
    lv_obj_set_style_border_width(ui_Button19, 0, 0);
    lv_obj_set_style_shadow_width(ui_Button19, 2, 0);
    lv_obj_set_style_shadow_opa(ui_Button19, LV_OPA_30, 0);
    lv_obj_remove_flag(ui_Button19, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui_Button19, LV_OBJ_FLAG_CLICKABLE);

    ui_Label31 = lv_label_create(ui_Button19);
    lv_label_set_text(ui_Label31, "Scan");
    lv_obj_set_style_text_font(ui_Label31, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(ui_Label31, lv_color_white(), 0);
    lv_obj_center(ui_Label31);

    // TabView for WiFi networks - NO tab bar to remove "Networks" title
    ui_TabView2 = lv_tabview_create(ui_wifi_popup);
    lv_tabview_set_tab_bar_size(ui_TabView2, 0); // Set to 0 to hide tab bar completely
    lv_obj_set_size(ui_TabView2, 230, 235);
    lv_obj_align(ui_TabView2, LV_ALIGN_TOP_MID, 0, 65);
    lv_obj_set_style_bg_color(ui_TabView2, lv_color_white(), 0);
    lv_obj_set_style_radius(ui_TabView2, 0, 0);
    lv_obj_set_style_border_width(ui_TabView2, 0, 0);
    lv_obj_set_style_pad_all(ui_TabView2, 0, 0);

    // IMPROVED WiFi Password Popup - Better positioned and sized
    ui_wifi_password_popup = lv_obj_create(ui_Screen7);
    lv_obj_set_size(ui_wifi_password_popup, 220, 120); // Reduced height
    lv_obj_align(ui_wifi_password_popup, LV_ALIGN_CENTER, 0, -30); // Moved up to leave space for keyboard
    lv_obj_add_flag(ui_wifi_password_popup, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(ui_wifi_password_popup, lv_color_white(), 0);
    lv_obj_set_style_radius(ui_wifi_password_popup, 8, 0);
    lv_obj_set_style_border_width(ui_wifi_password_popup, 1, 0);
    lv_obj_set_style_border_color(ui_wifi_password_popup, lv_color_hex(0xE5E7EB), 0);
    lv_obj_set_style_shadow_width(ui_wifi_password_popup, 8, 0);
    lv_obj_set_style_shadow_opa(ui_wifi_password_popup, LV_OPA_20, 0);
    lv_obj_set_style_pad_all(ui_wifi_password_popup, 5, 0);

    // Password popup title
    ui_Label24 = lv_label_create(ui_wifi_password_popup);
    lv_label_set_text(ui_Label24, "Enter WiFi Password");
    lv_obj_set_style_text_font(ui_Label24, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ui_Label24, lv_color_hex(0x1F2937), 0);
    lv_obj_align(ui_Label24, LV_ALIGN_TOP_MID, 0, 8);

    // Password input field
    ui_TextArea5 = lv_textarea_create(ui_wifi_password_popup);
    lv_obj_set_size(ui_TextArea5, 200, 32);
    lv_obj_align(ui_TextArea5, LV_ALIGN_TOP_MID, 0, 32);
    lv_textarea_set_placeholder_text(ui_TextArea5, "Enter password");
    lv_textarea_set_one_line(ui_TextArea5, true);
    lv_textarea_set_password_mode(ui_TextArea5, true);
    lv_obj_set_style_bg_color(ui_TextArea5, lv_color_hex(0xF9FAFB), 0);
    lv_obj_set_style_border_width(ui_TextArea5, 1, 0);
    lv_obj_set_style_border_color(ui_TextArea5, lv_color_hex(0xD1D5DB), 0);
    lv_obj_set_style_radius(ui_TextArea5, 6, 0);
    lv_obj_set_style_pad_all(ui_TextArea5, 8, 0);

    // Cancel button
    ui_Button21 = lv_button_create(ui_wifi_password_popup);
    lv_obj_set_size(ui_Button21, 80, 30);
    lv_obj_align(ui_Button21, LV_ALIGN_BOTTOM_LEFT, 15, -10);
    lv_obj_set_style_bg_color(ui_Button21, lv_color_hex(0xF3F4F6), 0);
    lv_obj_set_style_border_width(ui_Button21, 1, 0);
    lv_obj_set_style_border_color(ui_Button21, lv_color_hex(0xD1D5DB), 0);
    lv_obj_set_style_radius(ui_Button21, 6, 0);

    ui_Label26 = lv_label_create(ui_Button21);
    lv_label_set_text(ui_Label26, "Cancel");
    lv_obj_set_style_text_font(ui_Label26, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(ui_Label26, lv_color_hex(0x6B7280), 0);
    lv_obj_center(ui_Label26);

    // Connect button
    ui_Button20 = lv_button_create(ui_wifi_password_popup);
    lv_obj_set_size(ui_Button20, 80, 30);
    lv_obj_align(ui_Button20, LV_ALIGN_BOTTOM_RIGHT, -15, -10);
    lv_obj_set_style_bg_color(ui_Button20, lv_color_hex(0x3B82F6), 0);
    lv_obj_set_style_radius(ui_Button20, 6, 0);
    lv_obj_set_style_border_width(ui_Button20, 0, 0);

    ui_Label25 = lv_label_create(ui_Button20);
    lv_label_set_text(ui_Label25, "Connect");
    lv_obj_set_style_text_font(ui_Label25, &lv_font_montserrat_10, 0);
    // lv_obj_set_style_text_color(ui_Label25, lv_color_white(),
    lv_obj_set_style_text_color(ui_Label25, lv_color_white(), 0);
    lv_obj_center(ui_Label25);

    // Ethernet Popup - Compact
    ui_Ethernet_popup = lv_obj_create(ui_Screen7);
    lv_obj_set_size(ui_Ethernet_popup, 220, 180);
    lv_obj_center(ui_Ethernet_popup);
    lv_obj_add_flag(ui_Ethernet_popup, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(ui_Ethernet_popup, lv_color_white(), 0);
    lv_obj_set_style_radius(ui_Ethernet_popup, 6, 0);
    lv_obj_set_style_border_width(ui_Ethernet_popup, 0, 0);
    lv_obj_set_style_shadow_width(ui_Ethernet_popup, 6, 0);
    lv_obj_set_style_shadow_opa(ui_Ethernet_popup, LV_OPA_20, 0);

    // Keyboard - Compact for small screen
    ui_Keyboard3 = lv_keyboard_create(ui_Screen7);
    lv_obj_set_size(ui_Keyboard3, 240, 110);
    lv_obj_align(ui_Keyboard3, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(ui_Keyboard3, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_radius(ui_Keyboard3, 6, 0);

    // Spinner - Smaller
    ui_Spinner3 = lv_spinner_create(ui_Screen7);
    lv_obj_set_size(ui_Spinner3, 25, 25);
    lv_obj_center(ui_Spinner3);
    lv_obj_add_flag(ui_Spinner3, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(ui_Spinner3, LV_OBJ_FLAG_CLICKABLE);

    // Event handlers
    lv_obj_add_event_cb(ui_Switch1, ui_event_Switch1, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Switch3, ui_event_Switch3, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Button22, wifi_back_btn_handler, LV_EVENT_CLICKED, NULL);  // WiFi popup back button
    lv_obj_add_event_cb(ui_TextArea5, ui_event_TextArea5, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Button23, ui_event_Button23, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Button19, wifi_scan_btn_handler, LV_EVENT_CLICKED, NULL);  // Scan button
    lv_obj_add_event_cb(ui_Button20, wifi_connect_btn_handler, LV_EVENT_CLICKED, NULL); // Connect button
    lv_obj_add_event_cb(ui_Button21, wifi_cancel_btn_handler, LV_EVENT_CLICKED, NULL);  // Cancel button
}
