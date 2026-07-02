#include "ui.h"
#include "gui.h"
#include "finger.h"

// Global UI objects
static lv_obj_t *search_container = NULL;
static lv_obj_t *keyboard_container = NULL;
static lv_obj_t *search_input = NULL;
static lv_obj_t *filter_tabs[3] = {NULL, NULL, NULL};
static lv_obj_t *user_list_container = NULL;
static lv_obj_t *pagination_container = NULL;
static lv_obj_t *page_label = NULL;
static lv_obj_t *prev_btn = NULL;
static lv_obj_t *next_btn = NULL;
// static lv_obj_t *user_details_popup = NULL;
// static int current_filter = 0; // 0=All, 1=Enrolled, 2=Not Enrolled
static bool search_active = false;

// Pagination variables
static int current_page = 1;
static int total_pages = 1;
static int users_per_page = 4; // Show 4 users per page
static int filtered_user_count = 0;

// Function prototypes
static void toggle_search_handler(lv_event_t *e);
static void close_search_handler(lv_event_t *e);
static void search_handler(lv_event_t *e);
static void user_item_clicked(lv_event_t *e);
static void filter_tab_handler(lv_event_t *e);
static void enroll_finger_handler(lv_event_t *e);
static void create_user_item(user_data_t *user, int y_pos);
static void apply_filters(void);
static void prev_page_handler(lv_event_t *e);
static void next_page_handler(lv_event_t *e);
static void update_pagination(void);

void ui_Screen3_screen_init(void)
{
    ui_Screen3 = lv_obj_create(NULL);
    lv_obj_remove_flag(ui_Screen3, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui_Screen3, lv_color_hex(0xF5F5F5), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    // ========================================================================
    // HEADER SECTION (0-40px)
    // ========================================================================
    lv_obj_t *header = lv_obj_create(ui_Screen3);
    lv_obj_set_scrollbar_mode(header, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(header, 240, 40);
    lv_obj_set_pos(header, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x2563EB), 0);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);

    // Back button
    ui_Button18 = lv_button_create(header);
    lv_obj_set_size(ui_Button18, 32, 28);
    lv_obj_set_pos(ui_Button18, 8, 6);
    lv_obj_set_style_bg_color(ui_Button18, lv_color_hex(0x1D4ED8), 0);
    lv_obj_set_style_radius(ui_Button18, 4, 0);
    lv_obj_set_style_border_width(ui_Button18, 0, 0);
    lv_obj_add_event_cb(ui_Button18, refresh_handler, LV_EVENT_CLICKED, NULL);

    lv_obj_t *back_icon = lv_label_create(ui_Button18);
    lv_label_set_text(back_icon, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_font(back_icon, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(back_icon, lv_color_white(), 0);
    lv_obj_center(back_icon);

    // Header title (centered)
    lv_obj_t *header_title = lv_label_create(header);
    lv_label_set_text(header_title, "User Management");
    lv_obj_set_style_text_font(header_title, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(header_title, lv_color_white(), 0);
    lv_obj_set_pos(header_title, 80, 20);
    lv_obj_set_style_text_align(header_title, LV_TEXT_ALIGN_CENTER, 0);

    // ========================================================================
    // TOOLBAR SECTION (45-75px)
    // ========================================================================
    lv_obj_t *toolbar = lv_obj_create(ui_Screen3);
    lv_obj_clear_flag(toolbar, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_set_size(toolbar, 240, 30);
    lv_obj_set_pos(toolbar, 0, 45);
    lv_obj_set_style_bg_color(toolbar, lv_color_hex(0xF8F9FA), 0);
    lv_obj_set_style_radius(toolbar, 0, 0);
    lv_obj_set_style_border_width(toolbar, 0, 0);
    lv_obj_set_style_border_color(toolbar, lv_color_hex(0xE5E7EB), 0);
    lv_obj_set_style_border_side(toolbar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_pad_all(toolbar, 6, 0);

    // Refresh button
    ui_refresh = lv_button_create(toolbar);
    lv_obj_set_size(ui_refresh, 65, 18);
    lv_obj_set_pos(ui_refresh, 8, 6);
    lv_obj_set_style_bg_color(ui_refresh, lv_color_hex(0x3B82F6), 0);
    lv_obj_set_style_radius(ui_refresh, 3, 0);
    lv_obj_set_style_border_width(ui_refresh, 0, 0);

    lv_obj_t *refresh_label = lv_label_create(ui_refresh);
    lv_label_set_text(refresh_label, LV_SYMBOL_REFRESH " Refresh");
    lv_obj_set_style_text_font(refresh_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(refresh_label, lv_color_white(), 0);
    lv_obj_center(refresh_label);
    lv_obj_add_event_cb(ui_refresh, refresh_handler, LV_EVENT_CLICKED, NULL);

    // Search button
    lv_obj_t *search_btn = lv_button_create(toolbar);
    lv_obj_set_size(search_btn, 65, 18);
    lv_obj_set_pos(search_btn, 87, 6);
    lv_obj_set_style_bg_color(search_btn, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_radius(search_btn, 3, 0);
    lv_obj_set_style_border_width(search_btn, 0, 0);

    lv_obj_t *search_label = lv_label_create(search_btn);
    lv_label_set_text(search_label, LV_SYMBOL_SAVE " Search");
    lv_obj_set_style_text_font(search_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(search_label, lv_color_white(), 0);
    lv_obj_center(search_label);
    lv_obj_add_event_cb(search_btn, toggle_search_handler, LV_EVENT_CLICKED, NULL);

    // Export button
    lv_obj_t *export_btn = lv_button_create(toolbar);
    lv_obj_set_size(export_btn, 65, 18);
    lv_obj_set_pos(export_btn, 166, 6);
    lv_obj_set_style_bg_color(export_btn, lv_color_hex(0x8B5CF6), 0);
    lv_obj_set_style_radius(export_btn, 3, 0);
    lv_obj_set_style_border_width(export_btn, 0, 0);

    lv_obj_t *export_label = lv_label_create(export_btn);
    lv_label_set_text(export_label, LV_SYMBOL_DOWNLOAD " Export");
    lv_obj_set_style_text_font(export_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(export_label, lv_color_white(), 0);
    lv_obj_center(export_label);
    // lv_obj_add_event_cb(export_btn, export_label, LV_EVENT_CLICKED, NULL);

    // ========================================================================
    // SEARCH CONTAINER (HIDDEN BY DEFAULT)
    // ========================================================================
    search_container = lv_obj_create(ui_Screen3);
    lv_obj_set_scrollbar_mode(search_container, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(search_container, 240, 30);
    lv_obj_set_pos(search_container, 0, 75);
    lv_obj_set_style_bg_color(search_container, lv_color_hex(0xF8F9FA), 0);
    lv_obj_set_style_radius(search_container, 0, 0);
    lv_obj_set_style_border_width(search_container, 1, 0);
    lv_obj_set_style_border_color(search_container, lv_color_hex(0xE5E7EB), 0);
    lv_obj_set_style_border_side(search_container, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_pad_all(search_container, 6, 0);
    lv_obj_add_flag(search_container, LV_OBJ_FLAG_HIDDEN);

    // Search input
    search_input = lv_textarea_create(search_container);
    lv_obj_set_size(search_input, 150, 18);
    lv_obj_set_pos(search_input, 6, 6);
    lv_textarea_set_one_line(search_input, true);
    lv_textarea_set_placeholder_text(search_input, "Search users...");
    lv_obj_set_style_bg_color(search_input, lv_color_white(), 0);
    lv_obj_set_style_border_width(search_input, 1, 0);
    lv_obj_set_style_border_color(search_input, lv_color_hex(0xD1D5DB), 0);
    lv_obj_set_style_radius(search_input, 4, 0);
    lv_obj_set_style_text_font(search_input, &lv_font_montserrat_10, 0);
    lv_obj_set_style_pad_all(search_input, 4, 0);
    lv_obj_set_style_text_color(search_input, lv_color_hex(0x1F2937), 0);
    lv_obj_remove_flag(search_input, LV_OBJ_FLAG_SCROLLABLE);  // Prevent scrolling issues
    
    // Add event handler for search input - REMOVED AUTO-SEARCH
    lv_obj_add_event_cb(search_input, search_input_event_handler, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(search_input, search_input_event_handler, LV_EVENT_DEFOCUSED, NULL);
    // REMOVED: LV_EVENT_VALUE_CHANGED to disable auto-search

    // Search Go button
    lv_obj_t *search_go_btn = lv_button_create(search_container);
    lv_obj_set_scrollbar_mode(search_go_btn, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(search_go_btn, 30, 18);
    lv_obj_set_pos(search_go_btn, 165, 6);
    lv_obj_set_style_bg_color(search_go_btn, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_radius(search_go_btn, 4, 0);
    lv_obj_set_style_border_width(search_go_btn, 0, 0);

    lv_obj_t *go_label = lv_label_create(search_go_btn);
    lv_label_set_text(go_label, "Go");
    lv_obj_set_style_text_font(go_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(go_label, lv_color_white(), 0);
    lv_obj_center(go_label);
    lv_obj_add_event_cb(search_go_btn, search_handler, LV_EVENT_CLICKED, NULL);

    // Search close button
    lv_obj_t *search_close_btn = lv_button_create(search_container);
    lv_obj_set_size(search_close_btn, 30, 18);
    lv_obj_set_pos(search_close_btn, 204, 6);
    lv_obj_set_style_bg_color(search_close_btn, lv_color_hex(0xEF4444), 0);
    lv_obj_set_style_radius(search_close_btn, 4, 0);
    lv_obj_set_style_border_width(search_close_btn, 0, 0);

    lv_obj_t *close_label = lv_label_create(search_close_btn);
    lv_label_set_text(close_label, LV_SYMBOL_CLOSE);
    lv_obj_set_style_text_font(close_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(close_label, lv_color_white(), 0);
    lv_obj_center(close_label);
    lv_obj_add_event_cb(search_close_btn, close_search_handler, LV_EVENT_CLICKED, NULL);

    // ========================================================================
    // FILTER TABS SECTION (80-110px when search hidden, 110-140px when search shown)
    // ========================================================================
    lv_obj_t *filter_container = lv_obj_create(ui_Screen3);
    lv_obj_set_scrollbar_mode(filter_container, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(filter_container, 240, 30);
    lv_obj_set_pos(filter_container, 0, 80);
    lv_obj_set_style_bg_color(filter_container, lv_color_hex(0xF8F9FA), 0);
    lv_obj_set_style_radius(filter_container, 0, 0);
    lv_obj_set_style_border_width(filter_container, 1, 0);
    lv_obj_set_style_border_color(filter_container, lv_color_hex(0xE5E7EB), 0);
    lv_obj_set_style_border_side(filter_container, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_pad_all(filter_container, 0, 0);

    // Filter tabs
    const char *tab_texts[] = {"All", "Enrolled", "Not Enrolled"};
    for (int i = 0; i < 3; i++) {
        filter_tabs[i] = lv_button_create(filter_container);
        lv_obj_set_size(filter_tabs[i], 80, 30);
        lv_obj_set_pos(filter_tabs[i], i * 80, 0);
        lv_obj_set_style_bg_color(filter_tabs[i], lv_color_hex(0xF8F9FA), 0);
        lv_obj_set_style_radius(filter_tabs[i], 0, 0);
        lv_obj_set_style_border_width(filter_tabs[i], 0, 0);
        lv_obj_set_style_border_color(filter_tabs[i], lv_color_hex(0x2563EB), 0);
        lv_obj_set_style_border_side(filter_tabs[i], LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(filter_tabs[i], i == 0 ? 2 : 0, 0); // Active tab

        lv_obj_t *tab_label = lv_label_create(filter_tabs[i]);
        lv_label_set_text(tab_label, tab_texts[i]);
        lv_obj_set_style_text_font(tab_label, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(tab_label, i == 0 ? lv_color_hex(0x2563EB) : lv_color_hex(0x6B7280), 0);
        lv_obj_center(tab_label);
        lv_obj_add_event_cb(filter_tabs[i], filter_tab_handler, LV_EVENT_CLICKED, (void*)(intptr_t)i);
    }

    // ========================================================================
    // USER LIST CONTAINER (115-275px) - Fixed height, no scrolling
    // ========================================================================
    user_list_container = lv_obj_create(ui_Screen3);
    lv_obj_set_scrollbar_mode(user_list_container, LV_SCROLLBAR_MODE_OFF); // Disable scrolling
    lv_obj_set_size(user_list_container, 240, 160); // Fixed height for 4 users (4 * 40px)
    lv_obj_set_pos(user_list_container, 0, 115);
    lv_obj_set_style_bg_color(user_list_container, lv_color_white(), 0);
    lv_obj_set_style_radius(user_list_container, 0, 0);
    lv_obj_set_style_border_width(user_list_container, 0, 0);
    lv_obj_set_style_pad_all(user_list_container, 0, 0);

    // ========================================================================
    // PAGINATION SECTION (275-310px)
    // ========================================================================
    pagination_container = lv_obj_create(ui_Screen3);
    lv_obj_set_scrollbar_mode(pagination_container, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(pagination_container, 240, 35);
    lv_obj_set_pos(pagination_container, 0, 275);
    lv_obj_set_style_bg_color(pagination_container, lv_color_hex(0xF8F9FA), 0);
    lv_obj_set_style_radius(pagination_container, 0, 0);
    lv_obj_set_style_border_width(pagination_container, 1, 0);
    lv_obj_set_style_border_color(pagination_container, lv_color_hex(0xE5E7EB), 0);
    lv_obj_set_style_border_side(pagination_container, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_pad_all(pagination_container, 8, 0);

    // Previous button
    prev_btn = lv_button_create(pagination_container);
    lv_obj_set_size(prev_btn, 50, 20);
    lv_obj_set_pos(prev_btn, 15, 7);
    lv_obj_set_style_bg_color(prev_btn, lv_color_hex(0x6B7280), 0);
    lv_obj_set_style_radius(prev_btn, 4, 0);
    lv_obj_set_style_border_width(prev_btn, 0, 0);

    lv_obj_t *prev_label = lv_label_create(prev_btn);
    lv_label_set_text(prev_label, LV_SYMBOL_LEFT " Prev");
    lv_obj_set_style_text_font(prev_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(prev_label, lv_color_white(), 0);
    lv_obj_center(prev_label);
    lv_obj_add_event_cb(prev_btn, prev_page_handler, LV_EVENT_CLICKED, NULL);

    // Page info label (centered)
    page_label = lv_label_create(pagination_container);
    lv_label_set_text(page_label, "1 / 3");
    lv_obj_set_style_text_font(page_label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(page_label, lv_color_hex(0x1F2937), 0);
    lv_obj_set_pos(page_label, 120, 17);
    lv_obj_set_style_text_align(page_label, LV_TEXT_ALIGN_CENTER, 0);

    // Next button
    next_btn = lv_button_create(pagination_container);
    lv_obj_set_size(next_btn, 50, 20);
    lv_obj_set_pos(next_btn, 175, 7);
    lv_obj_set_style_bg_color(next_btn, lv_color_hex(0x3B82F6), 0);
    lv_obj_set_style_radius(next_btn, 4, 0);
    lv_obj_set_style_border_width(next_btn, 0, 0);

    lv_obj_t *next_label = lv_label_create(next_btn);
    lv_label_set_text(next_label, "Next " LV_SYMBOL_RIGHT);
    lv_obj_set_style_text_font(next_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(next_label, lv_color_white(), 0);
    lv_obj_center(next_label);
    lv_obj_add_event_cb(next_btn, next_page_handler, LV_EVENT_CLICKED, NULL);

    // ========================================================================
    // KEYBOARD (HIDDEN BY DEFAULT)
    // ========================================================================
    keyboard_container = lv_obj_create(ui_Screen3);
    lv_obj_set_scrollbar_mode(keyboard_container, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(keyboard_container, 240, 120);
    lv_obj_set_pos(keyboard_container, 0, 200);
    lv_obj_set_style_bg_color(keyboard_container, lv_color_hex(0xF8F9FA), 0);
    lv_obj_set_style_radius(keyboard_container, 0, 0);
    lv_obj_set_style_border_width(keyboard_container, 1, 0);
    lv_obj_set_style_border_color(keyboard_container, lv_color_hex(0xE5E7EB), 0);
    lv_obj_set_style_border_side(keyboard_container, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_pad_all(keyboard_container, 4, 0);
    lv_obj_add_flag(keyboard_container, LV_OBJ_FLAG_HIDDEN);

    ui_Keyboard4 = lv_keyboard_create(keyboard_container);
    lv_obj_set_size(ui_Keyboard4, 232, 112);
    lv_obj_set_pos(ui_Keyboard4, 4, 4);
    lv_obj_set_style_text_font(ui_Keyboard4, &lv_font_montserrat_10, 0);
    // Don't set textarea here - will be set when search is activated
    
    // Remove any existing event handlers that might interfere
    lv_obj_remove_event_cb(ui_Keyboard4, NULL);

    // ========================================================================
    // EVENT HANDLERS
    // ========================================================================
    lv_obj_add_event_cb(ui_Button18, ui_event_Button18, LV_EVENT_ALL, NULL);
    // REMOVED: lv_obj_add_event_cb(ui_Keyboard4, ui_event_Keyboard4, LV_EVENT_ALL, NULL);
    // The keyboard should handle text input automatically without custom handlers

    // Initialize user list
    refresh_user_list();
}

// ========================================================================
// EVENT HANDLERS
// ========================================================================

static void toggle_search_handler(lv_event_t *e) {
    if (search_active) {
        // Hide search completely
        lv_obj_add_flag(search_container, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(keyboard_container, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(user_list_container, 0, 115);
        lv_obj_set_height(user_list_container, 160); // Back to full height
        lv_obj_set_pos(pagination_container, 0, 275); // Back to original position
        search_active = false;
        
        // Move filter container back to original position
        lv_obj_t *filter_container = lv_obj_get_child(ui_Screen3, 3); // Assuming filter is 4th child
        lv_obj_set_pos(filter_container, 0, 80);
        
        // Clear search and refresh
        lv_textarea_set_text(search_input, "");
        apply_filters();
    } else {
        // Show search bar (keyboard will show when textarea is focused)
        lv_obj_remove_flag(search_container, LV_OBJ_FLAG_HIDDEN);
        
        // Move filter container down to make room for search bar
        lv_obj_t *filter_container = lv_obj_get_child(ui_Screen3, 3); // Assuming filter is 4th child
        lv_obj_set_pos(filter_container, 0, 110);
        
        // Adjust user list position (keyboard will be shown when user focuses on input)
        lv_obj_set_pos(user_list_container, 0, 145);
        lv_obj_set_height(user_list_container, 130); // Medium height initially
        lv_obj_set_pos(pagination_container, 0, 275); // Keep pagination at bottom
        
        search_active = true;
        
        // Set up keyboard connection
        lv_keyboard_set_textarea(ui_Keyboard4, search_input);
        
        // Show keyboard and focus input
        lv_obj_remove_flag(keyboard_container, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_height(user_list_container, 55); // Smaller when keyboard is shown
        
        // Focus the textarea AFTER setting up the keyboard
        lv_obj_add_state(search_input, LV_STATE_FOCUSED);
    }
}

static void close_search_handler(lv_event_t *e) {
    lv_obj_add_flag(search_container, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(keyboard_container, LV_OBJ_FLAG_HIDDEN);
    
    // Reset filter container position
    lv_obj_t *filter_container = lv_obj_get_child(ui_Screen3, 3);
    lv_obj_set_pos(filter_container, 0, 80);
    
    // Reset user list
    lv_obj_set_pos(user_list_container, 0, 115);
    lv_obj_set_height(user_list_container, 160);
    lv_obj_set_pos(pagination_container, 0, 275);
    
    // Clear search
    lv_textarea_set_text(search_input, "");
    search_active = false;
    apply_filters();
}

static void search_handler(lv_event_t *e) {
    // Get current search text and apply filters
    const char *search_text = lv_textarea_get_text(search_input);
    ESP_LOGI("SEARCH", "Search text: '%s'", search_text);
    current_page = 1; // Reset to first page on search
    apply_filters();
    
    // Hide keyboard and expand user list after search
    lv_obj_add_flag(keyboard_container, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_height(user_list_container, 130);
    
    // Remove focus from textarea
    lv_obj_remove_state(search_input, LV_STATE_FOCUSED);
    
    ESP_LOGI("SEARCH", "Search executed - hiding keyboard");
}

// MODIFIED: Simplified event handler to avoid focus issues
void search_input_event_handler(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e); 
    
    if (code == LV_EVENT_DEFOCUSED) {
        // User clicked away from textarea - hide keyboard but keep search bar
        ESP_LOGI("SEARCH", "Text area defocused");
        lv_obj_add_flag(keyboard_container, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_height(user_list_container, 130); // More space without keyboard
    }
    else if (code == LV_EVENT_FOCUSED) {
        // User clicked on textarea - show keyboard
        ESP_LOGI("SEARCH", "Text area focused");
        lv_keyboard_set_textarea(ui_Keyboard4, search_input);
        lv_obj_remove_flag(keyboard_container, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_height(user_list_container, 55);
    }
}

static void filter_tab_handler(lv_event_t *e) {
    int new_filter = (int)(intptr_t)lv_event_get_user_data(e);
    
    // Update tab appearance
    for (int i = 0; i < 3; i++) {
        lv_obj_t *label = lv_obj_get_child(filter_tabs[i], 0);
        if (i == new_filter) {
            lv_obj_set_style_border_width(filter_tabs[i], 2, 0);
            lv_obj_set_style_text_color(label, lv_color_hex(0x2563EB), 0);
        } else {
            lv_obj_set_style_border_width(filter_tabs[i], 0, 0);
            lv_obj_set_style_text_color(label, lv_color_hex(0x6B7280), 0);
        }
    }
    
    current_filter = new_filter;
    current_page = 1; // Reset to first page when filter changes
    apply_filters();
}

void refresh_handler(lv_event_t *e) {
    current_filter = 0;
    current_page = 1;
    
    // Reset tabs
    for (int i = 0; i < 3; i++) {
        lv_obj_t *label = lv_obj_get_child(filter_tabs[i], 0);
        if (i == 0) {
            lv_obj_set_style_border_width(filter_tabs[i], 2, 0);
            lv_obj_set_style_text_color(label, lv_color_hex(0x2563EB), 0);
        } else {
            lv_obj_set_style_border_width(filter_tabs[i], 0, 0);
            lv_obj_set_style_text_color(label, lv_color_hex(0x6B7280), 0);
        }
    }
    
    // Close search if open
    if (search_active) {
        close_search_handler(NULL);
    }
    
    refresh_user_list();
}

static void prev_page_handler(lv_event_t *e) {
    if (current_page > 1) {
        current_page--;
        apply_filters();
    }
}

static void next_page_handler(lv_event_t *e) {
    if (current_page < total_pages) {
        current_page++;
        apply_filters();
    }
}

static void update_pagination(void) {
    // Calculate total pages based on filtered user count
    total_pages = (filtered_user_count + users_per_page - 1) / users_per_page;
    if (total_pages == 0) total_pages = 1;
    
    // Update page label
    char page_text[16];
    snprintf(page_text, sizeof(page_text), "%d / %d", current_page, total_pages);
    lv_label_set_text(page_label, page_text);
    
    // Update button states
    if (current_page <= 1) {
        lv_obj_set_style_bg_color(prev_btn, lv_color_hex(0x9CA3AF), 0); // Disabled color
        lv_obj_add_state(prev_btn, LV_STATE_DISABLED);
    } else {
        lv_obj_set_style_bg_color(prev_btn, lv_color_hex(0x6B7280), 0); // Enabled color
        lv_obj_remove_state(prev_btn, LV_STATE_DISABLED);
    }
    
    if (current_page >= total_pages) {
        lv_obj_set_style_bg_color(next_btn, lv_color_hex(0x9CA3AF), 0); // Disabled color
        lv_obj_add_state(next_btn, LV_STATE_DISABLED);
    } else {
        lv_obj_set_style_bg_color(next_btn, lv_color_hex(0x3B82F6), 0); // Enabled color
        lv_obj_remove_state(next_btn, LV_STATE_DISABLED);
    }
}

static void apply_filters(void) {
    // Clear current list
    lv_obj_clean(user_list_container);
    
    const char *search_text = lv_textarea_get_text(search_input);
    int y_pos = 0;
    filtered_user_count = 0;
    
    ESP_LOGI("FILTER", "Applying filters - Search: '%s', Filter: %d, Page: %d", 
             search_text ? search_text : "NULL", current_filter, current_page);
    
    // First pass: count filtered users
    for (int i = 0; i < user_count; i++) {
        bool show_user = true;
        
        // Apply enrollment filter
        if (current_filter == 1 && users[i].template_size == 0) show_user = false;
        if (current_filter == 2 && users[i].template_size > 0) show_user = false;
        
        // Apply search filter
        if (search_text && strlen(search_text) > 0) {
            // Convert search text to lowercase for case-insensitive search
            char search_lower[64];
            strncpy(search_lower, search_text, sizeof(search_lower) - 1);
            search_lower[sizeof(search_lower) - 1] = '\0';
            for (int j = 0; search_lower[j]; j++) {
                search_lower[j] = tolower((unsigned char)search_lower[j]);
            }
            
            // Convert user name to lowercase for comparison
            char name_lower[64];
            strncpy(name_lower, users[i].name, sizeof(name_lower) - 1);
            name_lower[sizeof(name_lower) - 1] = '\0';
            for (int j = 0; name_lower[j]; j++) {
                name_lower[j] = tolower((unsigned char)name_lower[j]);
            }
            
            // Convert user ID to lowercase for comparison
            char userid_lower[32];
            strncpy(userid_lower, users[i].user_id, sizeof(userid_lower) - 1);
            userid_lower[sizeof(userid_lower) - 1] = '\0';
            for (int j = 0; userid_lower[j]; j++) {
                userid_lower[j] = tolower((unsigned char)userid_lower[j]);
            }
            
            // Check if search text is found in name or user ID
            if (strstr(name_lower, search_lower) == NULL && 
                strstr(userid_lower, search_lower) == NULL) {
                show_user = false;
            }
        }
        
        if (show_user) {
            filtered_user_count++;
        }
    }
    
    // Update pagination info
    update_pagination();
    
    // Second pass: display users for current page
    int displayed_users = 0;
    int start_index = (current_page - 1) * users_per_page;
    int end_index = start_index + users_per_page;
    int current_filtered_index = 0;
    
    for (int i = 0; i < user_count && displayed_users < users_per_page; i++) {
        bool show_user = true;
        
        // Apply enrollment filter
        if (current_filter == 1 && users[i].template_size == 0) show_user = false;
        if (current_filter == 2 && users[i].template_size > 0) show_user = false;
        
        // Apply search filter
        if (search_text && strlen(search_text) > 0) {
            // Convert search text to lowercase for case-insensitive search
            char search_lower[64];
            strncpy(search_lower, search_text, sizeof(search_lower) - 1);
            search_lower[sizeof(search_lower) - 1] = '\0';
            for (int j = 0; search_lower[j]; j++) {
                search_lower[j] = tolower((unsigned char)search_lower[j]);
            }
            
            // Convert user name to lowercase for comparison
            char name_lower[64];
            strncpy(name_lower, users[i].name, sizeof(name_lower) - 1);
            name_lower[sizeof(name_lower) - 1] = '\0';
            for (int j = 0; name_lower[j]; j++) {
                name_lower[j] = tolower((unsigned char)name_lower[j]);
            }
            
            // Convert user ID to lowercase for comparison
            char userid_lower[32];
            strncpy(userid_lower, users[i].user_id, sizeof(userid_lower) - 1);
            userid_lower[sizeof(userid_lower) - 1] = '\0';
            for (int j = 0; userid_lower[j]; j++) {
                userid_lower[j] = tolower((unsigned char)userid_lower[j]);
            }
            
            // Check if search text is found in name or user ID
            if (strstr(name_lower, search_lower) == NULL && 
                strstr(userid_lower, search_lower) == NULL) {
                show_user = false;
            }
        }
        
        if (show_user) {
            // Check if this user should be displayed on current page
            if (current_filtered_index >= start_index && current_filtered_index < end_index) {
                create_user_item(&users[i], y_pos);
                y_pos += 40; // 40px spacing between items (4 items in 160px height)
                displayed_users++;
            }
            current_filtered_index++;
        }
    }
    
    ESP_LOGI("FILTER", "Page %d/%d - Showing %d users (Total filtered: %d)", 
             current_page, total_pages, displayed_users, filtered_user_count);
    
    // If no users found, show message
    if (filtered_user_count == 0) {
        lv_obj_t *no_users_label = lv_label_create(user_list_container);
        lv_label_set_text(no_users_label, "No users found");
        lv_obj_set_style_text_font(no_users_label, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(no_users_label, lv_color_hex(0x6B7280), 0);
        lv_obj_center(no_users_label);
    }
}

static void create_user_item(user_data_t *user, int y_pos) {
    lv_obj_t *user_item = lv_obj_create(user_list_container);
    lv_obj_clear_flag(user_item, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(user_item, 240, 35); // Reduced height to fit 4 items in 160px
    lv_obj_set_pos(user_item, 0, y_pos);
    lv_obj_set_style_bg_color(user_item, lv_color_white(), 0);
    lv_obj_set_style_radius(user_item, 0, 0);
    
    // Add border styling
    lv_obj_set_style_border_width(user_item, 1, 0);
    lv_obj_set_style_border_color(user_item, lv_color_hex(0xE5E7EB), 0);  // Light gray border
    lv_obj_set_style_border_opa(user_item, LV_OPA_COVER, 0);
    
    lv_obj_set_style_pad_all(user_item, 6, 0); // Reduced padding
    lv_obj_add_flag(user_item, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(user_item, user_item_clicked, LV_EVENT_CLICKED, user);

    // User name (clickable) - centered vertically in smaller item
    lv_obj_t *name_label = lv_label_create(user_item);
    lv_obj_set_scrollbar_mode(name_label, LV_SCROLLBAR_MODE_OFF);
    lv_label_set_text(name_label, user->name);
    lv_obj_set_style_text_font(name_label, &lv_font_montserrat_12, 0); // Smaller font
    lv_obj_set_style_text_color(name_label, lv_color_hex(0x1F2937), 0);
    lv_obj_set_pos(name_label, 0, 11); // Centered in 35px height

    // Enrollment status badge - centered vertically
    lv_obj_t *status_badge = lv_label_create(user_item);
    lv_obj_set_scrollbar_mode(status_badge, LV_SCROLLBAR_MODE_OFF);
    if (user->template_size > 0) {
        lv_label_set_text(status_badge, "Enrolled");
        lv_obj_set_style_text_color(status_badge, lv_color_hex(0x166534), 0);
        lv_obj_set_style_bg_color(status_badge, lv_color_hex(0xDCFCE7), 0);
    } else {
        lv_label_set_text(status_badge, "Not Enrolled");
        lv_obj_set_style_text_color(status_badge, lv_color_hex(0x991B1B), 0);
        lv_obj_set_style_bg_color(status_badge, lv_color_hex(0xFEF2F2), 0);
    }
    lv_obj_set_style_text_font(status_badge, &lv_font_montserrat_10, 0);
    lv_obj_set_style_bg_opa(status_badge, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(status_badge, 8, 0); // Smaller radius
    lv_obj_set_style_pad_hor(status_badge, 6, 0);  // Less padding
    lv_obj_set_style_pad_ver(status_badge, 2, 0);   // Less padding
    lv_obj_set_pos(status_badge, 160, 8); // Centered vertically
}

static void user_item_clicked(lv_event_t *e) {
    user_data_t *user = (user_data_t *)lv_event_get_user_data(e);
    show_user_details_popup(user);
}

void refresh_user_list(void) {
    current_filter = 0;
    current_page = 1;
    lv_textarea_set_text(search_input, "");
    apply_filters();
}