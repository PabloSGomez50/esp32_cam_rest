#ifndef HTTP_SERVER_FUNC_H
#define HTTP_SERVER_FUNC_H

#include <esp_log.h>
#include <esp_system.h>
#include <nvs_flash.h>
#include <esp_http_server.h>
#include <esp_camera.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

extern SemaphoreHandle_t servo_move_sem;
extern uint16_t g_time_value;
extern uint8_t g_move_x, g_move_y;
extern uint8_t g_rel_x, g_rel_y;


httpd_handle_t start_webserver(void);
httpd_handle_t start_control_server(void);
#endif // HTTP_SERVER_FUNC_H