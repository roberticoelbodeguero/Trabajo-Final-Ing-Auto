# leer_esp32.py
import serial
import serial.tools.list_ports

# Opcional: listar puertos disponibles
for p in serial.tools.list_ports.comports():
    print(p.device, "-", p.description)

# Ajusta COM y baudrate
PORT = 'COM5'
BAUD = 115200

ser = serial.Serial(PORT, BAUD, timeout=1)

try:
    print(f"Abierto {PORT} @ {BAUD}")
    while True:
        line = ser.readline().decode('utf-8', errors='ignore')
        if line:
            print(line, end='')
except KeyboardInterrupt:
    print("\nCerrando puerto")
    ser.close()
