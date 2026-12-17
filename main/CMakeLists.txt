idf_component_register(
    SRCS
        "main.c"
        "app/lv_mem_psram.c"
        "app/settings.c"
        "app/status.c"
        "board/doit_s31_panel.c"
        "board/display.c"
        "board/touch.c"
        "ha/demo.c"
        "ha/ha_client.c"
        "ha/ha_proto.c"
        "ha/model.c"
        "net/portal.c"
        "net/wifi.c"
        "ui/ui.c"
        "ui/ui_common.c"
        "ui/ui_dash.c"
        "ui/ui_detail.c"
        "ui/ui_i18n.c"
        "ui/ui_setup.c"
        "fonts/font_clock_96.c"
        "fonts/font_clock_150.c"
        "fonts/font_extra_16.c"
        "fonts/font_extra_20.c"
        "fonts/font_extra_28.c"
        "fonts/font_extra_40.c"
        "fonts/font_icons_24.c"
        "fonts/font_icons_40.c"
        "fonts/font_noto_sc_16.c"
        "fonts/font_noto_sc_22.c"
    INCLUDE_DIRS "." "app" "board" "ha" "net" "ui"
    EMBED_TXTFILES "net/portal.html"
    PRIV_REQUIRES
        esp_lcd esp_driver_gpio esp_driver_i2c esp_driver_ledc esp_timer
        esp_hw_support esp_system esp_rom nvs_flash
        esp_wifi esp_netif esp_event esp_http_server tcp_transport esp-tls mbedtls
)

# snprintf() into fixed UI buffers truncates on purpose (long names get cut, never overflow).
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-format-truncation)

# LVGL (linked after main) calls the allocator in app/lv_mem_psram.c: pull it in.
target_link_libraries(${COMPONENT_LIB} INTERFACE "-u lv_mem_init")
