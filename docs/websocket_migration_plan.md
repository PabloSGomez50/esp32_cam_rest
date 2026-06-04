# Plan de Ataque: Migración a WebSockets

## 1. Propuesta (Proposal)
**Objetivo:** Reducir la latencia de transmisión de video y control de la ESP32-CAM reemplazando el ciclo `HTTP GET` por una conexión persistente bidireccional usando WebSockets.

**Alcance:**
- Crear un nuevo endpoint `/ws` en la ESP32.
- El cliente (Python) se conectará a este endpoint una sola vez.
- El cliente enviará comandos simples por texto (ej. `"FRAME"`, o JSON para mover motores).
- La ESP32 responderá inyectando tramas binarias (JPEG) o respuestas de estado directamente por la conexión abierta.

---

## 2. Especificación Técnica (Design Specs)
Para implementar WebSockets en ESP-IDF (`esp_http_server`):
*   La estructura del endpoint (`httpd_uri_t`) requiere tener la bandera `.is_websocket = true`.
*   Las tramas WebSocket tienen tipos: usaremos `HTTPD_WS_TYPE_TEXT` para recibir comandos desde Python y `HTTPD_WS_TYPE_BINARY` para enviar los bytes de la imagen de vuelta.
*   **Gestión de memoria:** Dado que la imagen VGA pesa bastante, enviaremos el buffer original de la cámara (`fb->buf`) directamente a la función de envío WebSocket sin hacer copias intermedias para ahorrar RAM.

---

## 3. Desglose de Tareas (Tasks) - Guía Paso a Paso

### Tarea 1: Configurar el Endpoint en `http_server_func.c`
Debes registrar la nueva ruta en la función donde inicializas tu servidor (probablemente `start_webserver`).

1. Define la estructura URI para el WebSocket:
```c
httpd_uri_t ws = {
    .uri        = "/ws",
    .method     = HTTP_GET,
    .handler    = ws_handler, // La función que crearemos
    .user_ctx   = NULL,
    .is_websocket = true      // ¡Clave para habilitar WebSockets!
};
```
2. Registra el URI llamando a `httpd_register_uri_handler(server, &ws);`.

### Tarea 2: Crear el Manejador (Handler) del WebSocket
En ESP-IDF, la misma función maneja tanto el "Handshake" inicial como los mensajes entrantes posteriores.

1. Crea la función `esp_err_t ws_handler(httpd_req_t *req)`.
2. Dentro de la función, verifica si es un Handshake inicial (cuando `req->method == HTTP_GET` y no trae datos extra). Si es así, simplemente retorna `ESP_OK`.
3. Si trae datos, usa `httpd_ws_recv_frame()` para leer el paquete entrante.

### Tarea 3: Implementar la Lógica de Recepción y Envío
Dentro de tu `ws_handler`, cuando recibas un paquete de texto desde Python, debes evaluarlo:

1. **Leer el comando:**
```c
httpd_ws_frame_t ws_pkt;
memset(&ws_pkt, 0, sizeof(httpd_ws_frame_t));
ws_pkt.type = HTTPD_WS_TYPE_TEXT;
// Leer máximo 128 bytes de texto
esp_err_t ret = httpd_ws_recv_frame(req, &ws_pkt, 128); 
```

2. **Procesar "FRAME" y responder con Imagen:**
Si el texto recibido dice `"FRAME"`, capturas la foto y la envías como binario:
```c
if (ret == ESP_OK && ws_pkt.len > 0) {
    // Aquí puedes comparar si ws_pkt.payload contiene "FRAME"
    camera_fb_t * fb = esp_camera_fb_get();
    if (fb) {
        httpd_ws_frame_t ws_pic;
        memset(&ws_pic, 0, sizeof(httpd_ws_frame_t));
        ws_pic.payload = fb->buf;
        ws_pic.len = fb->len;
        ws_pic.type = HTTPD_WS_TYPE_BINARY; // Tipo binario para la foto
        
        httpd_ws_send_frame(req, &ws_pic);
        esp_camera_fb_return(fb);
    }
}
```

### Tarea 4: Actualizar la Lógica de los Servomotores (Opcional pero recomendado)
Ya que tienes el WebSocket abierto, puedes usarlo para recibir comandos de movimiento de los servomotores mucho más rápido que con el `GET /move`.
*   Si Python envía `{"x": 90, "y": 45}`, lo parseas con cJSON directamente en el mismo `ws_handler` y actualizas tus variables globales `g_move_x` y `g_move_y`.

### Tarea 5: El Script Cliente en Python
Del lado de la PC, necesitarás un script simple para conectarte al WebSocket y consumir el video.

1. Instala la librería: `pip install websockets opencv-python numpy`
2. Implementa un bucle similar a este:
```python
import asyncio
import websockets
import cv2
import numpy as np

async def stream():
    # Cambia la IP por la de tu ESP32
    uri = "ws://192.168.1.100/ws" 
    
    async with websockets.connect(uri) as websocket:
        while True:
            # 1. Pedimos un frame a la ESP32
            await websocket.send("FRAME")
            
            # 2. Recibimos la imagen binaria (el JPEG)
            image_bytes = await websocket.recv()
            
            # 3. Decodificamos y mostramos con OpenCV
            np_arr = np.frombuffer(image_bytes, np.uint8)
            img = cv2.imdecode(np_arr, cv2.IMREAD_COLOR)
            
            if img is not None:
                cv2.imshow("ESP32-CAM Stream", img)
            
            # Salir con la tecla 'q'
            if cv2.waitKey(1) & 0xFF == ord('q'):
                break

if __name__ == "__main__":
    asyncio.run(stream())
```

---

## 4. Estrategia de Implementación Segura
1. **Mantén el REST:** No borres tus endpoints REST actuales (`/image`, `/move`, etc.). 
2. **Convivencia:** Empieza por **añadir** el handler del `/ws` y haz que conviva con los demás. 
3. **Prueba A/B:** Una vez pruebes el script en Python y confirmes la mejora en los tiempos de latencia y FPS usando `"FRAME"`, puedes empezar a migrar gradualmente el envío de coordenadas del pan/tilt al WebSocket.
4. **Limpieza:** Finalmente, cuando todo funcione perfecto por WebSockets, puedes eliminar el código viejo de los GET endpoints.
