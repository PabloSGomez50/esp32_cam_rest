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

esp_err_t stream_handler(httpd_req_t *req) {
    ESP_LOGI(TAG, "Entrando al stream_handler");
    char part_buf[128];
    esp_err_t res = ESP_OK;
    res = httpd_resp_set_type(req, "multipart/x-mixed-replace;boundary=123456789000000000000987654321");
    if (res != ESP_OK) return res;

    while (true) {
        camera_fb_t *fb = esp_camera_fb_get();
        if (!fb) { 
            ESP_LOGE(TAG, "Camera capture failed"); 
            vTaskDelay(50 / portTICK_PERIOD_MS); 
            continue; 
        }
        
        size_t hlen = snprintf(part_buf, 128, "\r\n--123456789000000000000987654321\r\nContent-Type: image/jpeg\r\nContent-Length: %zu\r\n\r\n", fb->len);
        res = httpd_resp_send_chunk(req, part_buf, hlen);
        if (res == ESP_OK) res = httpd_resp_send_chunk(req, (const char *)fb->buf, fb->len);
        esp_camera_fb_return(fb);

        if (res != ESP_OK) break;
    }
    return res;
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
        if (httpd_query_key_value(query, "pan", x_str, sizeof(x_str)) == ESP_OK &&
            httpd_query_key_value(query, "tilt", y_str, sizeof(y_str)) == ESP_OK) {
            int target_x = atoi(x_str);
            int target_y = atoi(y_str);
            if (target_x < 0) target_x = 0;
            if (target_x > 180) target_x = 180;
            if (target_y < 0) target_y = 0;
            if (target_y > 180) target_y = 180;
            g_move_x = (uint8_t)target_x;
            g_move_y = (uint8_t)target_y;
            ESP_LOGI(TAG, "Move to: pan=%u tilt=%u", g_move_x, g_move_y);
        }
    }   
    httpd_resp_sendstr(req, "OK");
    return ESP_OK;
}

esp_err_t relative_handler(httpd_req_t *req)
{
    char query[32];
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK) {
        ESP_LOGI("lol", "llego angulo");
        char pan_str[8], tilt_str[8];
        if (httpd_query_key_value(query, "pan", pan_str, sizeof(pan_str)) == ESP_OK &&
            httpd_query_key_value(query, "tilt", tilt_str, sizeof(tilt_str)) == ESP_OK) {
            int pan_offset = atoi(pan_str);
            int tilt_offset = atoi(tilt_str);
            int new_x = g_move_x + pan_offset;
            int new_y = g_move_y + tilt_offset;

            if(new_x < 0){
                new_x = 0;
            }
            if(new_x > 180){
                new_x = 180;
            }
            if(new_y < 0){
                new_y = 0;
            }
            if(new_y > 180){
                new_y = 180;
            }
            g_move_x = new_x;
            g_move_y = new_y;
            ESP_LOGI(TAG, "Relative move: pan_offset=%d tilt_offset=%d -> new_x=%u new_y=%u", pan_offset, tilt_offset, g_move_x, g_move_y);
        }
    }
    httpd_resp_sendstr(req, "OK");
    return ESP_OK;
}



// ==== Servidor Web ====

httpd_handle_t start_webserver(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 12; // Increase limit to prevent 404 when registering multiple endpoints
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

        httpd_uri_t stream_uri = {
            .uri = "/stream",
            .method = HTTP_GET,
            .handler = stream_handler,
            .user_ctx = NULL};
        httpd_register_uri_handler(server, &stream_uri);

        httpd_uri_t ping = {
            .uri = "/ping",
            .method = HTTP_GET,
            .handler = ping_handler,
            .user_ctx = NULL
        };
        httpd_register_uri_handler(server, &ping);

        ESP_LOGI(TAG, "Registro de rutas exitoso en puerto 80");
    }

    return server;
}

httpd_handle_t start_control_server(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 81;
    config.ctrl_port = 32769; // Use a different control port for the second server
    httpd_handle_t server = NULL;

    if (httpd_start(&server, &config) == ESP_OK) {
        httpd_uri_t move_uri = {
            .uri = "/move",
            .method = HTTP_GET,
            .handler = move_handler,
            .user_ctx = NULL};
        httpd_register_uri_handler(server, &move_uri);

        httpd_uri_t rel_uri = {
            .uri = "/relative",
            .method = HTTP_GET,
            .handler = relative_handler,
            .user_ctx = NULL};
        httpd_register_uri_handler(server, &rel_uri);

        ESP_LOGI(TAG, "Registro de rutas de control exitoso en puerto 81");
    }

    return server;
}