# Documentación del Proyecto ESP32-CAM REST

## 1. Descripción General del Proyecto
El proyecto **ESP32-CAM REST** es una aplicación basada en ESP-IDF diseñada para ejecutarse en un módulo ESP32-CAM (específicamente la placa AiThinker). Configura el ESP32 como un Punto de Acceso Wi-Fi (SoftAP), inicializa la cámara integrada y ejecuta un servidor HTTP. El servidor proporciona una API RESTful para capturar imágenes y controlar dos servomotores (Pan/Tilt en los ejes X e Y) conectados a través de PWM.

## 2. Estructura del Proyecto
El proyecto sigue una estructura estándar de CMake de ESP-IDF:
- `CMakeLists.txt`: Configuración de CMake de nivel superior, que define el nombre del proyecto como `camera_test`.
- `README.md`: Descripción básica e instrucciones.
- `main/`: Contiene el código fuente de la aplicación.
  - `CMakeLists.txt`: Configuración de CMake para el componente principal.
  - `main.c`: El punto de entrada de la aplicación (`app_main`). Maneja la inicialización del sistema, configura el PWM para los servomotores y gestiona el bucle de ejecución principal. También contiene la lógica de inicialización para el AP Wi-Fi y la Cámara.
  - `http_server_func.c` / `http_server_func.h`: Implementación del servidor HTTP. Define los endpoints de la API REST y sus manejadores correspondientes.
  - `espidf_pwm.c` / `espidf_pwm.h`: Funciones auxiliares para configurar y controlar el periférico LEDC (PWM) del ESP32 para accionar los servomotores. Convierte ángulos a ciclos de trabajo PWM.

## 3. Flujo de Código y Arquitectura

### Inicialización del Sistema (`app_main`)
1. **Inicialización de NVS**: Inicializa el Almacenamiento No Volátil (NVS), que es requerido para el Wi-Fi.
2. **Configuración de PWM**: Inicializa el temporizador PWM (`PWM_TIMER_FREQ_HZ = 50Hz`) y configura dos canales PWM para los servomotores X e Y en los `GPIO 12` y `GPIO 13`.
3. **Creación de Tareas**: Crea una tarea de FreeRTOS dedicada llamada `http_server_task` en el Core 1 para manejar la red y la inicialización de la cámara.
4. **Bucle Principal**: Entra en un bucle infinito que actualiza constantemente los ciclos de trabajo PWM de los servomotores cada 500ms basándose en las variables globales `g_move_x` y `g_move_y`.

### Inicialización de Red y Cámara (`http_server_task`)
1. **Wi-Fi SoftAP**: Inicializa el ESP32 como un Punto de Acceso Wi-Fi con el SSID `ESP32-CAM` y la contraseña `12345678`.
2. **Servidor Web**: Llama a `start_webserver()` para iniciar el servidor HTTP y registrar los manejadores de URI.
3. **Configuración de la Cámara**: Inicializa la cámara del ESP32 utilizando PSRAM para los buffers de fotogramas y configura la cámara para el formato JPEG a resolución VGA.

### API REST HTTP
El servidor HTTP escucha las peticiones entrantes y activa manejadores específicos:
- `GET /image`: Captura un fotograma de la cámara y lo devuelve como un payload `image/jpeg`.
- `GET /time?value=<int>`: Actualiza la variable global `g_time_value`.
- `GET /move?x=<int>&y=<int>`: Actualiza las variables globales `g_move_x` y `g_move_y` (ángulos válidos: 0 a 180). Esto afecta directamente a las posiciones de los servomotores actualizadas en el bucle `app_main`.
- `POST /relative?x=<int>&y=<int>`: Actualiza las variables relativas globales `g_rel_x` y `g_rel_y`.

## 4. Guía sobre Cómo Implementar Cambios

### Añadir o Modificar Endpoints REST
1. Abre `main/http_server_func.c`.
2. Crea una nueva función manejadora con la firma `esp_err_t my_new_handler(httpd_req_t *req)`.
3. Lee los parámetros de consulta usando `httpd_req_get_url_query_str` y `httpd_query_key_value` si es necesario.
4. Envía una respuesta de vuelta usando `httpd_resp_sendstr(req, "Response")`.
5. Registra el manejador en `start_webserver()` definiendo una estructura `httpd_uri_t` y llamando a `httpd_register_uri_handler(server, &my_new_uri)`.

### Modificar Configuraciones de la Cámara
1. Abre `main/main.c`.
2. Localiza la función `init_camera()`.
3. Modifica los campos de la estructura `camera_config_t config`. Por ejemplo:
   - Cambia `.frame_size` a `FRAMESIZE_HD` o `FRAMESIZE_QVGA` para diferentes resoluciones.
   - Ajusta `.jpeg_quality` (un número menor significa mayor calidad pero tamaño más grande).

### Cambiar Credenciales Wi-Fi
1. Abre `main/main.c`.
2. Localiza las definiciones de macros en la parte superior del archivo:
   ```c
   #define AP_SSID "ESP32-CAM"
   #define AP_PASS "12345678"
   ```
3. Cambia estos a tu nombre de Punto de Acceso y contraseña deseados.

### Modificar Pines de Hardware de los Servomotores o Límites
1. Abre `main/main.c` para cambiar los pines GPIO:
   ```c
   #define SERVO_X_GPIO 12
   #define SERVO_Y_GPIO 13
   ```
2. Abre `main/espidf_pwm.h` para cambiar los límites del PWM (por ejemplo, si tus servomotores se comportan de manera diferente):
   ```c
   #define PWM_MAX_DUTY 2116
   #define PWM_MIN_WRAP 546
   ```

### Compilar y Flashear
Este proyecto usa el sistema de compilación ESP-IDF. Asegúrate de que tus variables de entorno estén configuradas (`get_idf`), luego ejecuta:
- **Compilar**: `idf.py build`
- **Flashear**: `idf.py -p (PORT) flash`
- **Monitorizar**: `idf.py -p (PORT) monitor`
