#include "ui.h"

void ui_Screen5_screen_init(void)
{
    ui_Screen5 = lv_obj_create(NULL);
    lv_obj_remove_flag(ui_Screen5, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui_Screen5, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen5, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Simple Header Bar
    lv_obj_t *header_bar = lv_obj_create(ui_Screen5);
    lv_obj_set_size(header_bar, 240, 1);
    lv_obj_align(header_bar, LV_ALIGN_TOP_MID, 0, 40);
    lv_obj_set_style_bg_color(header_bar, lv_color_hex(0xE0E0E0), 0);
    lv_obj_set_style_radius(header_bar, 0, 0);

    // Page Title - Smaller font
    lv_obj_t *page_title = lv_label_create(ui_Screen5);
    lv_label_set_text(page_title, "Add User");
    lv_obj_set_style_text_font(page_title, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(page_title, lv_color_hex(0x1A1A1A), 0);
    lv_obj_align(page_title, LV_ALIGN_TOP_MID, 0, 12);

    // Cancel Button - Top left
    ui_Button3 = lv_button_create(ui_Screen5);
    lv_obj_set_size(ui_Button3, 60, 32);
    lv_obj_align(ui_Button3, LV_ALIGN_TOP_LEFT, 10, 8);
    lv_obj_set_style_bg_color(ui_Button3, lv_color_hex(0xF8F9FA), 0);
    lv_obj_set_style_border_width(ui_Button3, 1, 0);
    lv_obj_set_style_border_color(ui_Button3, lv_color_hex(0xDEE2E6), 0);
    lv_obj_set_style_shadow_width(ui_Button3, 0, 0);
    lv_obj_set_style_radius(ui_Button3, 4, 0);
    
    lv_obj_t *cancel_label = lv_label_create(ui_Button3);
    lv_label_set_text(cancel_label, "Cancel");
    lv_obj_set_style_text_font(cancel_label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(cancel_label, lv_color_hex(0x666666), 0);
    lv_obj_center(cancel_label);

    // Save Button - Top right
    ui_Button7 = lv_button_create(ui_Screen5);
    lv_obj_set_size(ui_Button7, 60, 32);
    lv_obj_align(ui_Button7, LV_ALIGN_TOP_RIGHT, -10, 8);
    lv_obj_set_style_bg_color(ui_Button7, lv_color_hex(0x28A745), 0);
    lv_obj_set_style_radius(ui_Button7, 4, 0);
    lv_obj_set_style_border_width(ui_Button7, 0, 0);
    lv_obj_set_style_shadow_width(ui_Button7, 0, 0);

    ui_Label19 = lv_label_create(ui_Button7);
    lv_label_set_text(ui_Label19, "Save");
    lv_obj_set_style_text_font(ui_Label19, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ui_Label19, lv_color_white(), 0);
    lv_obj_center(ui_Label19);

    // User ID Field - Side by side layout
    ui_Label3 = lv_label_create(ui_Screen5);
    lv_label_set_text(ui_Label3, "ID");
    lv_obj_set_style_text_font(ui_Label3, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ui_Label3, lv_color_hex(0x666666), 0);
    lv_obj_align(ui_Label3, LV_ALIGN_TOP_LEFT, 10, 55);

    ui_Label18 = lv_label_create(ui_Screen5);
    lv_label_set_text(ui_Label18, "*");
    lv_obj_set_style_text_color(ui_Label18, lv_color_hex(0xFF4444), 0);
    lv_obj_set_style_text_font(ui_Label18, &lv_font_montserrat_12, 0);
    lv_obj_align(ui_Label18, LV_ALIGN_TOP_LEFT, 28, 55);

    ui_TextArea1 = lv_textarea_create(ui_Screen5);
    lv_obj_set_size(ui_TextArea1, 180, 32);
    lv_obj_align(ui_TextArea1, LV_ALIGN_TOP_LEFT, 50, 50);
    lv_textarea_set_placeholder_text(ui_TextArea1, "Enter user ID");
    lv_textarea_set_one_line(ui_TextArea1, true);
    lv_obj_set_style_bg_color(ui_TextArea1, lv_color_hex(0xF8F9FA), 0);
    lv_obj_set_style_border_width(ui_TextArea1, 1, 0);
    lv_obj_set_style_border_color(ui_TextArea1, lv_color_hex(0xDEE2E6), 0);
    lv_obj_set_style_radius(ui_TextArea1, 4, 0);
    lv_obj_set_style_text_font(ui_TextArea1, &lv_font_montserrat_12, 0);
    lv_obj_set_style_pad_all(ui_TextArea1, 8, 0);

    // Name Field - Side by side layout
    ui_Label4 = lv_label_create(ui_Screen5);
    lv_label_set_text(ui_Label4, "Name");
    lv_obj_set_style_text_font(ui_Label4, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ui_Label4, lv_color_hex(0x666666), 0);
    lv_obj_align(ui_Label4, LV_ALIGN_TOP_LEFT, 10, 95);

    ui_Label16 = lv_label_create(ui_Screen5);
    lv_label_set_text(ui_Label16, "*");
    lv_obj_set_style_text_color(ui_Label16, lv_color_hex(0xFF4444), 0);
    lv_obj_set_style_text_font(ui_Label16, &lv_font_montserrat_12, 0);
    lv_obj_align(ui_Label16, LV_ALIGN_TOP_LEFT, 43, 95);

    ui_TextArea2 = lv_textarea_create(ui_Screen5);
    lv_obj_set_size(ui_TextArea2, 180, 32);
    lv_obj_align(ui_TextArea2, LV_ALIGN_TOP_LEFT, 50, 90);
    lv_textarea_set_placeholder_text(ui_TextArea2, "Enter full name");
    lv_textarea_set_one_line(ui_TextArea2, true);
    lv_obj_set_style_bg_color(ui_TextArea2, lv_color_hex(0xF8F9FA), 0);
    lv_obj_set_style_border_width(ui_TextArea2, 1, 0);
    lv_obj_set_style_border_color(ui_TextArea2, lv_color_hex(0xDEE2E6), 0);
    lv_obj_set_style_radius(ui_TextArea2, 4, 0);
    lv_obj_set_style_text_font(ui_TextArea2, &lv_font_montserrat_12, 0);
    lv_obj_set_style_pad_all(ui_TextArea2, 8, 0);

    // Gender Field - Side by side layout (moved up to replace RFID position)
    ui_Label6 = lv_label_create(ui_Screen5);
    lv_label_set_text(ui_Label6, "Gender");
    lv_obj_set_style_text_font(ui_Label6, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ui_Label6, lv_color_hex(0x666666), 0);
    lv_obj_align(ui_Label6, LV_ALIGN_TOP_LEFT, 10, 135);

    ui_Dropdown1 = lv_dropdown_create(ui_Screen5);
    lv_dropdown_set_options(ui_Dropdown1, "Male\nFemale\nOthers");
    lv_obj_set_size(ui_Dropdown1, 180, 32);
    lv_obj_align(ui_Dropdown1, LV_ALIGN_TOP_LEFT, 50, 130);
    lv_obj_set_style_bg_color(ui_Dropdown1, lv_color_hex(0xF8F9FA), 0);
    lv_obj_set_style_border_width(ui_Dropdown1, 1, 0);
    lv_obj_set_style_border_color(ui_Dropdown1, lv_color_hex(0xDEE2E6), 0);
    lv_obj_set_style_radius(ui_Dropdown1, 4, 0);
    lv_obj_set_style_text_font(ui_Dropdown1, &lv_font_montserrat_12, 0);
    lv_obj_set_style_pad_left(ui_Dropdown1, 8, 0);

    // Confirmation Modal - Scaled for 240x320
    ui_Panel1 = lv_obj_create(ui_Screen5);
    lv_obj_set_size(ui_Panel1, 240, 320);
    lv_obj_set_style_bg_color(ui_Panel1, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(ui_Panel1, LV_OPA_50, 0);
    lv_obj_center(ui_Panel1);
    lv_obj_add_flag(ui_Panel1, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_border_width(ui_Panel1, 0, 0);
    lv_obj_set_style_radius(ui_Panel1, 0, 0);

    // Confirmation Dialog - Smaller for 240x320
    lv_obj_t *confirm_box = lv_obj_create(ui_Panel1);
    lv_obj_set_size(confirm_box, 200, 140);
    lv_obj_center(confirm_box);
    lv_obj_set_style_bg_color(confirm_box, lv_color_white(), 0);
    lv_obj_set_style_radius(confirm_box, 8, 0);
    lv_obj_set_style_border_width(confirm_box, 0, 0);

    ui_Label13 = lv_label_create(confirm_box);
    lv_label_set_text(ui_Label13, "Confirm Registration?");
    lv_obj_set_style_text_font(ui_Label13, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(ui_Label13, lv_color_hex(0x1A1A1A), 0);
    lv_obj_align(ui_Label13, LV_ALIGN_TOP_MID, 0, 20);

    lv_obj_t *confirm_text = lv_label_create(confirm_box);
    lv_label_set_text(confirm_text, "Add new user to system?");
    lv_obj_set_style_text_font(confirm_text, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(confirm_text, lv_color_hex(0x666666), 0);
    lv_obj_align(confirm_text, LV_ALIGN_TOP_MID, 0, 45);

    // Cancel Button - Touch-friendly size
    ui_Button8 = lv_button_create(confirm_box);
    lv_obj_set_size(ui_Button8, 80, 35);
    lv_obj_align(ui_Button8, LV_ALIGN_BOTTOM_LEFT, 15, -15);
    lv_obj_set_style_bg_color(ui_Button8, lv_color_hex(0xF8F9FA), 0);
    lv_obj_set_style_border_width(ui_Button8, 1, 0);
    lv_obj_set_style_border_color(ui_Button8, lv_color_hex(0xDEE2E6), 0);
    lv_obj_set_style_radius(ui_Button8, 4, 0);

    ui_Label14 = lv_label_create(ui_Button8);
    lv_label_set_text(ui_Label14, "Cancel");
    lv_obj_set_style_text_font(ui_Label14, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ui_Label14, lv_color_hex(0x666666), 0);
    lv_obj_center(ui_Label14);

    // Confirm Button - Touch-friendly size
    ui_Button9 = lv_button_create(confirm_box);
    lv_obj_set_size(ui_Button9, 80, 35);
    lv_obj_align(ui_Button9, LV_ALIGN_BOTTOM_RIGHT, -15, -15);
    lv_obj_set_style_bg_color(ui_Button9, lv_color_hex(0x28A745), 0);
    lv_obj_set_style_radius(ui_Button9, 4, 0);
    lv_obj_set_style_border_width(ui_Button9, 0, 0);

    ui_Label15 = lv_label_create(ui_Button9);
    lv_label_set_text(ui_Label15, "Confirm");
    lv_obj_set_style_text_font(ui_Label15, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ui_Label15, lv_color_white(), 0);
    lv_obj_center(ui_Label15);

    // Keyboard - Smaller for 240x320
    ui_Keyboard1 = lv_keyboard_create(ui_Screen5);
    lv_obj_set_size(ui_Keyboard1, 240, 160);
    lv_obj_align(ui_Keyboard1, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(ui_Keyboard1, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_radius(ui_Keyboard1, 0, 0);

    // Event handlers (removed ui_TextArea3 event handler)
    lv_obj_add_event_cb(ui_TextArea1, ui_event_TextArea1, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_TextArea2, ui_event_TextArea2, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Button7, ui_event_Button7, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Button9, ui_event_Button9, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Button3, ui_event_Button3, LV_EVENT_ALL, NULL);
}