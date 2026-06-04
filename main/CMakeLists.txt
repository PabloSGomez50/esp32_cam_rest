idf_component_register(
    SRCS    "main.c"   
            "http_server_func.c" 
            "espidf_pwm.c"
            "Wireless/Wireless.c"


    INCLUDE_DIRS "."
    "./Wireless"
    REQUIRES esp32-camera
    esp_wifi 
    nvs_flash
    esp_http_server
    esp_psram
)