import requests

url = "http://192.168.1.54"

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

move_servos(
    169,
    67
)