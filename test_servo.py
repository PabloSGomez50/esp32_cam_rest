import requests

url = "http://192.168.1.54"
control_url = "http://192.168.1.54:81"

def move_servos(angle_x: int, angle_y: int):
    print("Send data")
    r = requests.get(
        url + "/move",
        params={
            "x": angle_x,
            "y": angle_y
        }
    )
    if r.ok:
        print("Se realizo el movimiento", r.text)
    else:
        print("Error en movimiento")

def move_servos_relative(offset_x: int, offset_y: int):
    print(f"Enviando movimiento relativo: x={offset_x}, y={offset_y}")
    r = requests.post(
        control_url + "/relative",
        params={
            "x": offset_x,
            "y": offset_y
        }
    )
    if r.ok:
        print("Movimiento relativo exitoso:", r.text)
    else:
        print(f"Error en movimiento relativo: {r.status_code}")

# move_servos(169, 67)

move_servos_relative(10, -10)