# Diseño de Sistema (SDD): Refactor del Cliente Python a MJPEG

## 1. Propuesta (Proposal)
**Objetivo:** Eliminar la complejidad, los problemas de sincronización asíncrona y la pérdida de frames (tirones) en la aplicación cliente de Python, migrando la recepción de video de WebSockets a un flujo nativo MJPEG (HTTP Multipart).
**Alcance:**
- Eliminar la dependencia de la librería `websockets` y `asyncio` para la transmisión de video.
- Delegar el trabajo de red y decodificación de video completamente a los binarios optimizados en C de OpenCV (`cv2.VideoCapture`).
- Mantener la estructura orientada a objetos de la clase `Esp32_cam` para que siga actualizando `self.current_frame` en segundo plano.

---

## 2. Especificaciones Técnicas (Design Specs)
*   **Protocolo de Video:** HTTP GET multipart/x-mixed-replace (MJPEG).
*   **Endpoint de Video:** `http://<IP_ESP32>/stream`
*   **Gestión de Red:** OpenCV abstrae internamente la conexión TCP. Si el router fragmenta el paquete, OpenCV lo reensambla sin fallar.
*   **Concurrencia:** En lugar de un Event Loop asíncrono, se usará un `threading.Thread` tradicional puro que actualice el buffer del frame, dejando el hilo principal libre para la GUI o procesamiento.

---

## 3. Desglose de Tareas (Tasks)

### Tarea 1: Limpieza de Dependencias
- Eliminar los `import asyncio` e `import websockets`.
- Mantener `import cv2`, `import numpy as np`, `import threading` y `import time`.

### Tarea 2: Refactor de la Clase `Esp32_cam`
Debes reescribir tu clase original. Las modificaciones clave son:
1. Eliminar por completo los métodos asíncronos (`_ws_thread_loop` y `_ws_loop`).
2. Reemplazarlos por un único método tradicional `_stream_loop(self)` que correrá en el Thread.

### Tarea 3: Implementar la Lectura MJPEG
Dentro de `_stream_loop(self)`:
1. Instanciar `cap = cv2.VideoCapture(self.stream_url)`.
2. Crear un bucle `while self._running:`.
3. Leer el frame con `ret, frame = cap.read()`.
4. Si `ret` es verdadero, actualizar `self.current_frame = frame`.

---

## 4. Código de Referencia (Implementación Final)

Así es como debería quedar tu clase de Python tras aplicar este SDD:

```python
import cv2
import numpy as np
import threading
import time
import requests # Necesario si quieres enviar comandos a /move o /relative

class ReqStatus:
    disconnected = 0
    connected = 1

class Esp32_cam:
    def __init__(self, server_ip="192.168.1.54"):
        self.server_ip = server_ip
        # URL base y endpoint del stream MJPEG
        self.stream_url = f"http://{self.server_ip}/stream"
        self.base_url = f"http://{self.server_ip}/"
        
        self.status = ReqStatus.disconnected
        self.current_frame = np.zeros((480, 640, 3), dtype=np.uint8)
        self._running = True
        
        # Opcional: Puedes hacer un ping HTTP rápido aquí para validar conexión inicial
        try:
            r = requests.get(self.base_url + "ping", timeout=2)
            if r.status_code == 200:
                self.status = ReqStatus.connected
        except:
            self.status = ReqStatus.disconnected
            print("No se pudo conectar a la ESP32 inicialmente.")
            
        # Lanzamos el hilo que captura el stream
        self.thread = threading.Thread(target=self._stream_loop, daemon=True)
        self.thread.start()

    def _stream_loop(self):
        while self._running:
            # Abrir conexión nativa de OpenCV al endpoint MJPEG
            cap = cv2.VideoCapture(self.stream_url)
            
            if not cap.isOpened():
                self.status = ReqStatus.disconnected
                time.sleep(2) # Esperar antes de intentar reconectar
                continue
                
            self.status = ReqStatus.connected
            
            while self._running:
                # read() se pausa automáticamente hasta que la ESP32 envía el frame
                ret, frame = cap.read() 
                
                if ret:
                    self.current_frame = frame
                else:
                    # Si ret es False, la conexión HTTP se cortó (ej. ESP32 reiniciada)
                    print("Stream desconectado, intentando reconectar...")
                    break 

            # Liberar la cámara al salir del bucle interno para poder reconectar
            cap.release()

    def stop(self):
        self._running = False
        if self.thread.is_alive():
            self.thread.join()
```

### ¿Cómo consumir esta clase?
En tu programa principal, solo necesitas hacer:

```python
camara = Esp32_cam("192.168.1.54")

while True:
    # Mostramos el frame almacenado por el hilo en segundo plano
    cv2.imshow("Video ESP32", camara.current_frame)
    
    if cv2.waitKey(1) & 0xFF == ord('q'):
        camara.stop()
        break
        
cv2.destroyAllWindows()
```
