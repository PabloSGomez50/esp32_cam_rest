// ================================ CODE ======================================
#include <stdio.h>
#include <stdlib.h>
#include <esp_log.h>
#include <esp_system.h>
#include <nvs_flash.h>
#include <sys/param.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// support IDF 5.x
#ifndef portTICK_RATE_MS
#define portTICK_RATE_MS portTICK_PERIOD_MS
#endif

#include "esp_err.h"
#include "esp_camera.h"
#include "esp_psram.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_mac.h"
#include "Wireless/Wireless.h"

#include "http_server_func.h"
#include "espidf_pwm.h"

#define AP_SSID "ESP32-CAM"
#define AP_PASS "12345678"

static const char *TAG = "Esp32cam:Main";
ledc_channel_config_t ch_x;
ledc_channel_config_t ch_y;

#define SERVO_X_GPIO 12 
#define SERVO_Y_GPIO 13
 
#define BOARD_ESP32CAM_AITHINKER
// ESP32Cam (AiThinker) PIN Map
#ifdef BOARD_ESP32CAM_AITHINKER

#define CAM_PIN_PWDN 32
#define CAM_PIN_RESET -1 //software reset will be performed
#define CAM_PIN_XCLK 0
#define CAM_PIN_SIOD 26
#define CAM_PIN_SIOC 27

#define CAM_PIN_D7 35
#define CAM_PIN_D6 34
#define CAM_PIN_D5 39
#define CAM_PIN_D4 36
#define CAM_PIN_D3 21
#define CAM_PIN_D2 19
#define CAM_PIN_D1 18
#define CAM_PIN_D0 5
#define CAM_PIN_VSYNC 25
#define CAM_PIN_HREF 23
#define CAM_PIN_PCLK 22

#endif

void init_softap(void);
void init_camera(void)
// void camera_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Inicializando cámara...");

    camera_config_t config = {
        .pin_pwdn = CAM_PIN_PWDN,
        .pin_reset = CAM_PIN_RESET,
        .pin_xclk = CAM_PIN_XCLK,
        .pin_sccb_sda = CAM_PIN_SIOD,
        .pin_sccb_scl = CAM_PIN_SIOC,

        .pin_d7 = CAM_PIN_D7,
        .pin_d6 = CAM_PIN_D6,
        .pin_d5 = CAM_PIN_D5,
        .pin_d4 = CAM_PIN_D4,
        .pin_d3 = CAM_PIN_D3,
        .pin_d2 = CAM_PIN_D2,
        .pin_d1 = CAM_PIN_D1,
        .pin_d0 = CAM_PIN_D0,
        .pin_vsync = CAM_PIN_VSYNC,
        .pin_href = CAM_PIN_HREF,
        .pin_pclk = CAM_PIN_PCLK,

        .xclk_freq_hz = 20000000,
        .ledc_timer = LEDC_TIMER_0,
        .ledc_channel = LEDC_CHANNEL_0,

        // .pixel_format = PIXFORMAT_RGB565,
        .pixel_format = PIXFORMAT_JPEG,
        .frame_size = FRAMESIZE_VGA, // 640x480
        // .frame_size = FRAMESIZE_SVGA,

        .jpeg_quality = 12, // Menor número = Mejor calidad y menos bloques (10-63)
        .fb_count = 2,      // 2 buffers para evitar cuellos de botella
        // .grab_mode = CAMERA_GRAB_WHEN_EMPTY,
        .grab_mode = CAMERA_GRAB_LATEST // Obliga a entregar el cuadro más reciente (baja la latencia)
    };

    // Usa PSRAM si está disponible
    if (esp_psram_get_size() > 0) {
        config.fb_location = CAMERA_FB_IN_PSRAM;
        ESP_LOGI(TAG, "Usando PSRAM para los frame buffers");
    }

    esp_err_t err = esp_camera_init(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Fallo al iniciar la cámara: %s", esp_err_to_name(err));
        vTaskDelete(NULL);
    }

    // Configurar el sensor OV3660 para rotar la imagen 180 grados
    sensor_t *s = esp_camera_sensor_get();
    if (s != NULL) {
        s->set_vflip(s, 1);   // Voltear verticalmente
        s->set_hmirror(s, 1); // Espejo horizontal (para mantener izquierda/derecha correctas)
    }

    ESP_LOGI(TAG, "Cámara inicializada correctamente");
    vTaskDelete(NULL);
}

void http_server_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Inicializando Access Point...");
    // init_softap();
    connect_to_wifi();
    vTaskDelay(500 / portTICK_RATE_MS); // Espera un momento para que el AP esté listo
    ESP_LOGI(TAG, "Inicializando servidor HTTP...");
    start_webserver();
    start_control_server();
    vTaskDelay(500 / portTICK_RATE_MS); // Espera un momento para que el servidor esté listo
    init_camera();
    vTaskDelete(NULL);
}


void app_main(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    init_pwm_timer(PWM_TIMER_FREQ_HZ, PWM_TIMER_NUM);
    ESP_LOGI(TAG, "Inicializando canales PWM");
    init_pwm_channel(&ch_x, SERVO_X_GPIO, PWM_A_CHANNEL, PWM_TIMER_NUM);
    init_pwm_channel(&ch_y, SERVO_Y_GPIO, PWM_B_CHANNEL, PWM_TIMER_NUM);
    ESP_LOGI(TAG, "Inicio del sistema");
    // Tarea para el servidor
    xTaskCreatePinnedToCore(
        http_server_task,
        "HTTPServerTask",
        4096 * 2,
        NULL,
        3,
        NULL,
        1
    );

    uint8_t current_x = g_move_x;
    uint8_t current_y = g_move_y;
    int tick_count = 0;

    while(1) {
        if (tick_count % 66 == 0) { // Loguea aprox cada 1 segundo (66 * 15ms)
            ESP_LOGI(TAG, "Servo... current(%d, %d) -> target(%d, %d)", current_x, current_y, g_move_x, g_move_y);
        }
        tick_count++;

        // --- INTERPOLACIÓN PROPORCIONAL EJE X (Pan) ---
        int diff_x = g_move_x - current_x;
        int abs_diff_x = abs(diff_x);
        int step_x = 1; // Por defecto mueve despacio para ajustar

        // Suavizamos el tirón: máximo salta 3 grados en vez de 5
        if (abs_diff_x > 25) step_x = 3;
        else if (abs_diff_x > 10) step_x = 2;

        if (diff_x > 0) {
            current_x += step_x;
            if (current_x > g_move_x) current_x = g_move_x; // Evitar pasarse
        } else if (diff_x < 0) {
            current_x -= step_x;
            if (current_x < g_move_x) current_x = g_move_x;
        }

        // --- INTERPOLACIÓN PROPORCIONAL EJE Y (Tilt) ---
        int diff_y = g_move_y - current_y;
        int abs_diff_y = abs(diff_y);
        int step_y = 1;

        if (abs_diff_y > 25) step_y = 3;
        else if (abs_diff_y > 10) step_y = 2;

        if (diff_y > 0) {
            current_y += step_y;
            if (current_y > g_move_y) current_y = g_move_y;
        } else if (diff_y < 0) {
            current_y -= step_y;
            if (current_y < g_move_y) current_y = g_move_y;
        }

        set_pwm_duty(&ch_x, angle_to_wrap(current_x));
        set_pwm_duty(&ch_y, angle_to_wrap(current_y));
        
        // Relajamos el loop a 50ms para evitar picos de corriente (Brownout)
        vTaskDelay(50 / portTICK_RATE_MS);
    }
}



void init_softap(void)
{
    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);

    wifi_config_t ap_config = {
        .ap = {
            .ssid = AP_SSID,
            .ssid_len = strlen(AP_SSID),
            .password = AP_PASS,
            .max_connection = 4,
            .authmode = (strlen(AP_PASS) == 0) ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA_WPA2_PSK
        },
    };

    esp_wifi_set_mode(WIFI_MODE_AP);
    esp_wifi_set_config(WIFI_IF_AP, &ap_config);
    esp_wifi_start();

    ESP_LOGI("WiFi", "Access Point started. SSID:%s, Password:%s", AP_SSID, AP_PASS);
}