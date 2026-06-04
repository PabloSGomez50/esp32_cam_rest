# Objetivos y Tareas: Implementación de WebSockets

Este documento es una lista de verificación (checklist) de alto nivel para llevar el control de la migración de tu proyecto de HTTP REST a WebSockets.

## 🎯 Objetivos Principales
- [ ] **Reducir la latencia:** Bajar el tiempo de recepción de frames de 60ms a ~40-45ms (aumentar los FPS).
- [ ] **Optimizar la red:** Reducir el ancho de banda desperdiciado eliminando las cabeceras HTTP repetitivas (overhead) de cada frame.
- [ ] **Mantener retrocompatibilidad:** No romper los endpoints HTTP actuales (`/image`, `/move`) durante la fase de desarrollo y pruebas.

---

## ✅ Lista de Tareas a Realizar (To-Do List)

### Fase 1: Preparación en la ESP32 (Código en C)
- [ ] **1. Habilitar soporte WebSocket en la configuración del servidor:**
  - Asegurarse de que al llamar a `httpd_start()`, la configuración del servidor soporta WebSockets (normalmente activado por defecto en versiones recientes de ESP-IDF).
- [ ] **2. Registrar el nuevo URI (Endpoint):**
  - Ir a `http_server_func.c`.
  - Crear un bloque `httpd_uri_t` con la ruta `"/ws"`, el método `HTTP_GET`, y marcar el flag `.is_websocket = true`.
  - Registrar el URI llamando a `httpd_register_uri_handler`.
- [ ] **3. Crear la función Manejadora (Handler):**
  - Escribir la función (ej. `ws_handler`) que se ejecutará cuando un cliente se conecte o envíe un mensaje al `/ws`.
  - Ignorar procesamientos pesados si la petición es solo el "Handshake" inicial (cuando no trae carga útil/payload).

### Fase 2: Lógica de Video en ESP32
- [ ] **4. Leer mensajes del cliente:**
  - Dentro del handler, usar `httpd_ws_recv_frame` para leer si el cliente (Python) envía una instrucción por texto (como la palabra `"FRAME"`).
- [ ] **5. Responder con la captura de la cámara:**
  - Si el texto recibido es `"FRAME"`, capturar una foto usando `esp_camera_fb_get()`.
  - Configurar un paquete WebSocket de tipo `HTTPD_WS_TYPE_BINARY`.
  - Asignar el buffer de la foto (`fb->buf`) al paquete.
  - Enviar el paquete binario de vuelta con `httpd_ws_send_frame`.
  - Liberar el buffer de la cámara con `esp_camera_fb_return()`.

### Fase 3: Lógica en Python (PC)
- [ ] **6. Preparar el entorno Python:**
  - Instalar dependencias: `pip install websockets opencv-python numpy`.
- [ ] **7. Crear el script cliente:**
  - Usar `asyncio` y `websockets.connect()` para conectarse a la IP de la ESP32 (ej: `ws://192.168.x.x/ws`).
  - Crear un bucle infinito que:
    1. Envíe el texto `"FRAME"`.
    2. Espere y reciba la imagen binaria (`await websocket.recv()`).
    3. Decodifique los bytes a imagen con Numpy/OpenCV.
    4. Muestre el video en pantalla con `cv2.imshow()`.

### Fase 4: Pruebas y Expansión (Opcional)
- [ ] **8. Medición de latencia:**
  - Agregar contadores de tiempo en Python (`time.time()`) para medir los milisegundos que tarda el ciclo completo y compararlo con los 60ms anteriores.
- [ ] **9. Migrar los motores (Pan/Tilt):**
  - Enviar coordenadas JSON a través del mismo WebSocket.
  - Modificar el handler en la ESP32 para leer esos JSON y actualizar las variables de los motores en tiempo real.
- [ ] **10. Limpieza (Refactor):**
  - Una vez validado todo, eliminar el código viejo que manejaba el `/image` y `/move` si ya no se usa.
