#include "ui.h"

void ui_Screen2_screen_init(void)
{
    ui_Screen2 = lv_obj_create(NULL);
    lv_obj_remove_flag(ui_Screen2, LV_OBJ_FLAG_SCROLLABLE);      /// Flags
    lv_obj_set_style_bg_color(ui_Screen2, lv_color_hex(0xF6F6F6), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(ui_Screen2, lv_color_hex(0xCDD2D5), LV_PART_MAIN | LV_STATE_DEFAULT);

    // Time Label - Properly sized for 240x320
    ui_Label1 = lv_label_create(ui_Screen2);
    lv_obj_set_width(ui_Label1, LV_SIZE_CONTENT);   /// 1
    lv_obj_set_height(ui_Label1, LV_SIZE_CONTENT);    /// 1
    lv_obj_set_x(ui_Label1, 0);
    lv_obj_set_y(ui_Label1, -60);  // Higher up on smaller screen
    lv_obj_set_align(ui_Label1, LV_ALIGN_CENTER);
    lv_obj_set_flex_flow(ui_Label1, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ui_Label1, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_label_set_text(ui_Label1, "15:51");
    lv_obj_set_style_text_color(ui_Label1, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_Label1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(ui_Label1, &lv_font_montserrat_28, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Date Label - Include day and positioned properly
    ui_Label2 = lv_label_create(ui_Screen2);
    lv_obj_set_width(ui_Label2, LV_SIZE_CONTENT);   /// 1
    lv_obj_set_height(ui_Label2, LV_SIZE_CONTENT);    /// 1
    lv_obj_set_x(ui_Label2, 0);
    lv_obj_set_y(ui_Label2, -25);  // Positioned below time
    lv_obj_set_align(ui_Label2, LV_ALIGN_CENTER);
    lv_label_set_text(ui_Label2, "14-05-2025  Wednesday");  // Include day
    lv_obj_set_style_text_color(ui_Label2, lv_color_hex(0x666666), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_Label2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(ui_Label2, &lv_font_montserrat_10, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Welcome Label - Add and position properly
    ui_Label3 = lv_label_create(ui_Screen2);
    lv_obj_set_width(ui_Label3, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_Label3, LV_SIZE_CONTENT);
    lv_obj_set_x(ui_Label3, 0);
    lv_obj_set_y(ui_Label3, -5);  // Below date
    lv_obj_set_align(ui_Label3, LV_ALIGN_CENTER);
    lv_label_set_text(ui_Label3, "Welcome");
    lv_obj_set_style_text_color(ui_Label3, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_Label3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(ui_Label3, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Status Bar Elements - REMOVED
    // ui_Panel2, ui_Slider3, ui_Panel4, ui_Image3 - All status bar related elements removed
    
    // Create minimal placeholder panels to maintain widget names but hide them
    ui_Panel2 = lv_obj_create(ui_Screen2);
    lv_obj_set_width(ui_Panel2, 1);
    lv_obj_set_height(ui_Panel2, 1);
    lv_obj_set_x(ui_Panel2, -1000);  // Off screen
    lv_obj_set_y(ui_Panel2, -1000);
    lv_obj_add_flag(ui_Panel2, LV_OBJ_FLAG_HIDDEN);
    
    ui_Slider3 = lv_slider_create(ui_Panel2);
    lv_obj_set_width(ui_Slider3, 1);
    lv_obj_set_height(ui_Slider3, 1);
    lv_obj_add_flag(ui_Slider3, LV_OBJ_FLAG_HIDDEN);
    
    ui_Panel4 = lv_obj_create(ui_Screen2);
    lv_obj_set_width(ui_Panel4, 1);
    lv_obj_set_height(ui_Panel4, 1);
    lv_obj_set_x(ui_Panel4, -1000);
    lv_obj_set_y(ui_Panel4, -1000);
    lv_obj_add_flag(ui_Panel4, LV_OBJ_FLAG_HIDDEN);

    ui_Image3 = lv_image_create(ui_Panel4);
    lv_image_set_src(ui_Image3, &ui_img_1901524283);
    lv_obj_add_flag(ui_Image3, LV_OBJ_FLAG_HIDDEN);


    ui_Button4 = lv_button_create(ui_Screen2);
    lv_obj_set_width(ui_Button4, 46);
    lv_obj_set_height(ui_Button4, 46);
    lv_obj_set_x(ui_Button4, 2);
    lv_obj_set_y(ui_Button4, 117);
    lv_obj_set_align(ui_Button4, LV_ALIGN_CENTER);
    lv_obj_add_flag(ui_Button4, LV_OBJ_FLAG_SCROLL_ON_FOCUS);     /// Flags
    lv_obj_remove_flag(ui_Button4, LV_OBJ_FLAG_SCROLLABLE);      /// Flags
    lv_obj_set_style_radius(ui_Button4, 100, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Button4, lv_color_hex(0xB4B4B4), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Button4, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_image_src(ui_Button4, &ui_img_1986409700, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_image_recolor(ui_Button4, lv_color_hex(0xA3A3A7), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_image_recolor_opa(ui_Button4, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // PIN Entry Panel - Full screen size for accessibility
    ui_Panel5 = lv_obj_create(ui_Screen2);
    lv_obj_set_width(ui_Panel5, 220);  // Almost full width (240px screen)
    lv_obj_set_height(ui_Panel5, 140); // Larger height for accessibility
    lv_obj_set_x(ui_Panel5, 0);
    lv_obj_set_y(ui_Panel5, -30);      // Slightly above center
    lv_obj_set_align(ui_Panel5, LV_ALIGN_CENTER);
    lv_obj_add_flag(ui_Panel5, LV_OBJ_FLAG_HIDDEN);     /// Flags
    lv_obj_remove_flag(ui_Panel5, LV_OBJ_FLAG_SCROLLABLE);      /// Flags
    lv_obj_set_style_radius(ui_Panel5, 15, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Panel5, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Panel5, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(ui_Panel5, lv_color_hex(0xCCCCCC), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(ui_Panel5, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_Panel5, 2, LV_PART_MAIN | LV_STATE_DEFAULT);

    // PIN Label - larger and more accessible
    ui_Label10 = lv_label_create(ui_Panel5);
    lv_obj_set_width(ui_Label10, LV_SIZE_CONTENT);   /// 1
    lv_obj_set_height(ui_Label10, LV_SIZE_CONTENT);    /// 1
    lv_obj_set_x(ui_Label10, -70);  // Left side of larger panel
    lv_obj_set_y(ui_Label10, -40);  // Top area of panel
    lv_obj_set_align(ui_Label10, LV_ALIGN_CENTER);
    lv_label_set_text(ui_Label10, "Pin:");
    lv_obj_set_style_text_font(ui_Label10, &lv_font_montserrat_16, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui_Label10, lv_color_hex(0x333333), LV_PART_MAIN | LV_STATE_DEFAULT);

    // PIN TextArea - much larger for accessibility
    ui_TextArea4 = lv_textarea_create(ui_Panel5);
    lv_obj_set_width(ui_TextArea4, 140);  // Much larger for easy access
    lv_obj_set_height(ui_TextArea4, 35);  // Taller for better touch targets
    lv_obj_set_x(ui_TextArea4, 15);   // Right of label
    lv_obj_set_y(ui_TextArea4, -40);  // Top area of panel
    lv_obj_set_align(ui_TextArea4, LV_ALIGN_CENTER);
    lv_textarea_set_placeholder_text(ui_TextArea4, "Enter pin...");
    lv_textarea_set_one_line(ui_TextArea4, true);
    lv_textarea_set_password_mode(ui_TextArea4, true);
    lv_obj_set_style_text_font(ui_TextArea4, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(ui_TextArea4, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(ui_TextArea4, 8, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Cancel Button - larger for accessibility
    ui_Button13 = lv_button_create(ui_Panel5);
    lv_obj_set_width(ui_Button13, 80);  // Much larger for touch
    lv_obj_set_height(ui_Button13, 35); // Taller for better accessibility
    lv_obj_set_x(ui_Button13, -45);     // Left side of panel
    lv_obj_set_y(ui_Button13, 25);      // Bottom area of panel
    lv_obj_set_align(ui_Button13, LV_ALIGN_CENTER);
    lv_obj_add_flag(ui_Button13, LV_OBJ_FLAG_SCROLL_ON_FOCUS);     /// Flags
    lv_obj_remove_flag(ui_Button13, LV_OBJ_FLAG_SCROLLABLE);      /// Flags
    lv_obj_set_style_bg_color(ui_Button13, lv_color_hex(0xF0F0F0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Button13, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Cancel Label
    ui_Label11 = lv_label_create(ui_Button13);
    lv_obj_set_width(ui_Label11, LV_SIZE_CONTENT);   /// 1
    lv_obj_set_height(ui_Label11, LV_SIZE_CONTENT);    /// 1
    lv_obj_set_x(ui_Label11, 0);
    lv_obj_set_y(ui_Label11, 0);
    lv_obj_set_align(ui_Label11, LV_ALIGN_CENTER);
    lv_label_set_text(ui_Label11, "Cancel");
    lv_obj_set_style_text_font(ui_Label11, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui_Label11, lv_color_hex(0x333333), LV_PART_MAIN | LV_STATE_DEFAULT);

    // OK Button - larger for accessibility
    ui_Button14 = lv_button_create(ui_Panel5);
    lv_obj_set_width(ui_Button14, 80);  // Much larger for touch
    lv_obj_set_height(ui_Button14, 35); // Taller for better accessibility
    lv_obj_set_x(ui_Button14, 45);      // Right side of panel
    lv_obj_set_y(ui_Button14, 25);      // Bottom area of panel
    lv_obj_set_align(ui_Button14, LV_ALIGN_CENTER);
    lv_obj_add_flag(ui_Button14, LV_OBJ_FLAG_SCROLL_ON_FOCUS);     /// Flags
    lv_obj_remove_flag(ui_Button14, LV_OBJ_FLAG_SCROLLABLE);      /// Flags
    lv_obj_set_style_bg_color(ui_Button14, lv_color_hex(0x3571CD), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Button14, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // OK Label
    ui_Label12 = lv_label_create(ui_Button14);
    lv_obj_set_width(ui_Label12, LV_SIZE_CONTENT);   /// 1
    lv_obj_set_height(ui_Label12, LV_SIZE_CONTENT);    /// 1
    lv_obj_set_x(ui_Label12, 0);
    lv_obj_set_y(ui_Label12, 0);
    lv_obj_set_align(ui_Label12, LV_ALIGN_CENTER);
    lv_label_set_text(ui_Label12, "OK");
    lv_obj_set_style_text_font(ui_Label12, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui_Label12, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);

    // Keyboard - much smaller for 240x320 display
    ui_Keyboard2 = lv_keyboard_create(ui_Screen2);
    lv_keyboard_set_mode(ui_Keyboard2, LV_KEYBOARD_MODE_NUMBER);
    lv_obj_set_width(ui_Keyboard2, 230);
    lv_obj_set_height(ui_Keyboard2, 140);
    lv_obj_set_x(ui_Keyboard2, 0);
    lv_obj_set_y(ui_Keyboard2, 100);
    lv_obj_set_align(ui_Keyboard2, LV_ALIGN_CENTER);
    lv_obj_add_flag(ui_Keyboard2, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(ui_Keyboard2, lv_color_hex(0xE5E9F0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(ui_Keyboard2, 10, LV_PART_MAIN | LV_STATE_DEFAULT);

ui_wifist = lv_obj_create(ui_Screen2);
lv_obj_set_scrollbar_mode(ui_wifist, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_width(ui_wifist, 39);
    lv_obj_set_height(ui_wifist, 39);
    lv_obj_set_x(ui_wifist, 108);
    lv_obj_set_y(ui_wifist, -147);
lv_obj_set_align(ui_wifist, LV_ALIGN_CENTER);
lv_obj_add_flag(ui_wifist, LV_OBJ_FLAG_HIDDEN);     /// Flags
// lv_obj_remove_flag(ui_wifist, LV_OBJ_FLAG_SCROLLABLE);      /// Flags
lv_obj_set_style_bg_color(ui_wifist, lv_color_hex(0xA44F4F), LV_PART_MAIN | LV_STATE_DEFAULT);
lv_obj_set_style_bg_opa(ui_wifist, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
lv_obj_set_style_border_color(ui_wifist, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
lv_obj_set_style_border_opa(ui_wifist, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

// WiFi Symbol Label
ui_wifi_symbol = lv_label_create(ui_wifist);
lv_obj_set_width(ui_wifi_symbol, LV_SIZE_CONTENT);
lv_obj_set_height(ui_wifi_symbol, LV_SIZE_CONTENT);
lv_obj_set_align(ui_wifi_symbol, LV_ALIGN_CENTER);
lv_label_set_text(ui_wifi_symbol, LV_SYMBOL_WIFI);
lv_obj_set_style_text_color(ui_wifi_symbol, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
lv_obj_set_style_text_opa(ui_wifi_symbol, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
lv_obj_set_style_text_font(ui_wifi_symbol, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);


// Ethernet Status Object  
    ui_etherst = lv_obj_create(ui_Screen2);
    lv_obj_set_width(ui_etherst, 39);
    lv_obj_set_height(ui_etherst, 39);
    lv_obj_set_x(ui_etherst, 84);
    lv_obj_set_y(ui_etherst, -142);
    lv_obj_set_align(ui_etherst, LV_ALIGN_CENTER);
    lv_obj_add_flag(ui_etherst, LV_OBJ_FLAG_HIDDEN);     /// Flags
    // lv_obj_remove_flag(ui_etherst, LV_OBJ_FLAG_SCROLLABLE);      /// Flags
    lv_obj_set_style_bg_color(ui_etherst, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_etherst, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_image_src(ui_etherst, &ui_img_1901524283, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(ui_etherst, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(ui_etherst, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_transform_scale(ui_etherst, 180, LV_PART_MAIN | LV_STATE_DEFAULT);

    
    // Event callbacks - keep all existing functionality
    lv_obj_add_event_cb(ui_Button4, ui_event_Button4, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_TextArea4, ui_event_TextArea4, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Button13, ui_event_Button13, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Button14, ui_event_Button14, LV_EVENT_ALL, NULL);
    lv_keyboard_set_textarea(ui_Keyboard2, ui_TextArea4);
    lv_obj_add_event_cb(ui_Keyboard2, ui_event_Keyboard2, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Image3, ui_event_Image3, LV_EVENT_ALL, NULL);
}