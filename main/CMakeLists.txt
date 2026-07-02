# set(LV_DEMO_DIR ../managed_components/lvgl__lvgl/demos)
# file(GLOB_RECURSE LV_DEMOS_SOURCES ${LV_DEMO_DIR}/*.c)
file(GLOB_RECURSE UI_SOURCES "ui/*.c")
idf_component_register(
    SRCS main.c finger.c gui.c log.c device_protocol.c wifi_manager.c mqtt_manager.c ethernet_manager.c ethernet_init.c ntp_time.c access.c wiegand_rfid.c peripheral.c memory_monitor.c device_comm.c modes.c
    # ${LV_DEMOS_SOURCES}
    ${UI_SOURCES}
    INCLUDE_DIRS . "ui" 
     EMBED_FILES "welcome.pcm" "welc.pcm" "un.pcm"
    )

idf_component_get_property(LVGL_LIB lvgl__lvgl COMPONENT_LIB)
target_compile_options(
    ${LVGL_LIB} 
    PRIVATE
        -DLV_LVGL_H_INCLUDE_SIMPLE
        -DLV_USE_DEMO_MUSIC
)
