#include "http_server_func.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "Esp32cam:Server";

uint16_t g_time_value = 0;
uint8_t g_move_x = 100, g_move_y = 100;
uint8_t g_rel_x = 0, g_rel_y = 0;

// ==== Handlers HTTP ====
esp_err_t image_handler(httpd_req_t *req)
{
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) {
        ESP_LOGE(TAG, "Camera capture failed");
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Picture taken! Its size was: %zu bytes", fb->len);

    httpd_resp_set_type(req, "image/jpeg");
    httpd_resp_send(req, (const char *)fb->buf, fb->len);
    esp_camera_fb_return(fb);
    return ESP_OK;
}


esp_err_t time_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Time handler called");
    char param[16];
    if (httpd_req_get_url_query_str(req, param, sizeof(param)) == ESP_OK) {
        char value_str[8];
        if (httpd_query_key_value(param, "value", value_str, sizeof(value_str)) == ESP_OK) {
            g_time_value = (uint16_t)atoi(value_str);
            ESP_LOGI(TAG, "Time value set: %u", g_time_value);
        }
    }
    httpd_resp_sendstr(req, "OK");
    return ESP_OK;
}

esp_err_t ping_handler(httpd_req_t *req){
    httpd_resp_sendstr(req, "OK");
    return ESP_OK;
}

esp_err_t move_handler(httpd_req_t *req)
{
    char query[32];
    if(httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK) {
        char x_str[8], y_str[8];
        if (httpd_query_key_value(query, "x", x_str, sizeof(x_str)) == ESP_OK &&
            httpd_query_key_value(query, "y", y_str, sizeof(y_str)) == ESP_OK) {
            int target_x = atoi(x_str);
            int target_y = atoi(y_str);
            if (target_x < 0) target_x = 0;
            if (target_x > 180) target_x = 180;
            if (target_y < 0) target_y = 0;
            if (target_y > 180) target_y = 180;
            g_move_x = (uint8_t)target_x;
            g_move_y = (uint8_t)target_y;
            ESP_LOGI(TAG, "Move to: x=%u y=%u", g_move_x, g_move_y);
            if (servo_move_sem != NULL) {
                xSemaphoreGive(servo_move_sem);
            }
        }
    }   
    httpd_resp_sendstr(req, "OK");
    return ESP_OK;
}

esp_err_t relative_handler(httpd_req_t *req)
{
    char query[32];
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK) {
        char x_str[8], y_str[8];
        if (httpd_query_key_value(query, "x", x_str, sizeof(x_str)) == ESP_OK &&
            httpd_query_key_value(query, "y", y_str, sizeof(y_str)) == ESP_OK) {
            int offset_x = atoi(x_str);
            int offset_y = atoi(y_str);
            int new_x = (int)g_move_x + offset_x;
            int new_y = (int)g_move_y + offset_y;
            
            if (new_x < 0) new_x = 0;
            if (new_x > 180) new_x = 180;
            if (new_y < 0) new_y = 0;
            if (new_y > 180) new_y = 180;
            
            g_move_x = (uint8_t)new_x;
            g_move_y = (uint8_t)new_y;
            ESP_LOGI(TAG, "Relative move: offset_x=%d offset_y=%d -> x=%u y=%u", offset_x, offset_y, g_move_x, g_move_y);
            if (servo_move_sem != NULL) {
                xSemaphoreGive(servo_move_sem);
            }
        }
    }
    httpd_resp_sendstr(req, "OK");
    return ESP_OK;
}

esp_err_t stream_handler(httpd_req_t *req) {
    char part_buf[128];
    esp_err_t res = httpd_resp_set_type(req, "multipart/x-mixed-replace;boundary=123456789000000000000987654321");
    if (res != ESP_OK) return res;

    int fail_count = 0;
    while (true) {
        // --- NUEVO CODIGO (Medicion de Latencia) ---
        TickType_t start_cap = xTaskGetTickCount();
        camera_fb_t *fb = esp_camera_fb_get();
        TickType_t end_cap = xTaskGetTickCount();
        
        /* // ANTERIORMENTE ESTABA ASI:
        camera_fb_t *fb = esp_camera_fb_get();
        */
        // -------------------------------------------

        if (!fb) { 
            ESP_LOGE(TAG, "Stream: Fallo al capturar"); 
            fail_count++;
            if (fail_count > 3) { res = ESP_FAIL; break; }
            vTaskDelay(pdMS_TO_TICKS(30)); 
            continue; 
        }
        fail_count = 0;
        
        size_t hlen = snprintf(part_buf, 128, "\r\n--123456789000000000000987654321\r\nContent-Type: image/jpeg\r\nContent-Length: %zu\r\n\r\n", fb->len);
        
        // --- NUEVO CODIGO (Medicion de Latencia) ---
        TickType_t start_send = xTaskGetTickCount();
        res = httpd_resp_send_chunk(req, part_buf, hlen);
        if (res == ESP_OK) res = httpd_resp_send_chunk(req, (const char *)fb->buf, fb->len);
        TickType_t end_send = xTaskGetTickCount();
        
        uint32_t cap_ms = (end_cap - start_cap) * portTICK_PERIOD_MS;
        uint32_t send_ms = (end_send - start_send) * portTICK_PERIOD_MS;
        ESP_LOGI(TAG, "LATENCIA - Captura: %lu ms | Envio TCP: %lu ms", cap_ms, send_ms);
        
        /* // ANTERIORMENTE ESTABA ASI:
        res = httpd_resp_send_chunk(req, part_buf, hlen);
        if (res == ESP_OK) res = httpd_resp_send_chunk(req, (const char *)fb->buf, fb->len);
        */
        // -------------------------------------------
        
        esp_camera_fb_return(fb);

        if (res != ESP_OK) break; // Si el cliente se desconectó
        
        // PAUSA VITAL: Permite que el WiFi siga funcionando
        // Aumentado a 75ms (~13 FPS) para liberar totalmente el ancho de banda
        // y evitar saturación del buffer TCP.
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    return res;
}

// ==== Servidor Web ====

httpd_handle_t start_webserver(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 8192;
    config.max_open_sockets = 3;
    httpd_handle_t server = NULL;

    if (httpd_start(&server, &config) == ESP_OK) {
        httpd_uri_t image_uri = {
            .uri = "/image",
            .method = HTTP_GET,
            .handler = image_handler,
            .user_ctx = NULL};
        httpd_register_uri_handler(server, &image_uri);

        httpd_uri_t time_uri = {
            .uri = "/time",
            .method = HTTP_GET,
            .handler = time_handler,
            .user_ctx = NULL};
        httpd_register_uri_handler(server, &time_uri);

        httpd_uri_t move_uri = {
            .uri = "/move",
            .method = HTTP_GET,
            .handler = move_handler,
            .user_ctx = NULL};
        httpd_register_uri_handler(server, &move_uri);

        httpd_uri_t ping = {
            .uri = "/ping",
            .method = HTTP_GET,
            .handler = ping_handler,
            .user_ctx = NULL
        };
        httpd_register_uri_handler(server, &ping);

        httpd_uri_t stream_uri = {
            .uri = "/stream",
            .method = HTTP_GET,
            .handler = stream_handler,
            .user_ctx = NULL};
        httpd_register_uri_handler(server, &stream_uri);
    }

    return server;
}

    httpd_handle_t start_control_server(void)
    {
        httpd_config_t config = HTTPD_DEFAULT_CONFIG();
        config.server_port = 81;
        config.ctrl_port = 32769; // Evita conflicto de puertos internos
        httpd_handle_t server = NULL;

        if (httpd_start(&server, &config) == ESP_OK) {
            httpd_uri_t rel_uri = {
                .uri = "/relative",
                .method = HTTP_GET,
                .handler = relative_handler,
                .user_ctx = NULL};
            httpd_register_uri_handler(server, &rel_uri);
        }

        return server;
    }