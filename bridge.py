import asyncio
import threading
import serial
import websockets

WOKWI_URL = "rfc2217://localhost:4000"
BAUD_RATE = 115200
WS_PORT = 8765

ser = None
connected_clients = set()
main_loop = None

def read_from_wokwi():
    global ser
    while True:
        try:
            if ser is None or not ser.is_open:
                print(f"Connecting to Wokwi at {WOKWI_URL}...")
                ser = serial.serial_for_url(WOKWI_URL, baudrate=BAUD_RATE, timeout=0.1)
                print("Connected to Wokwi serial port!")

            line = ser.readline().decode("utf-8", errors="ignore").strip()
            if line and connected_clients and main_loop:
                asyncio.run_coroutine_threadsafe(broadcast(line), main_loop)
        except Exception as e:
            print(f"Wokwi connection error: {e}. Retrying in 2s...")
            if ser:
                try:
                    ser.close()
                except Exception:
                    pass
                ser = None
            import time
            time.sleep(2)

async def broadcast(message: str):
    if connected_clients:
        await asyncio.gather(
            *(client.send(message) for client in list(connected_clients)),
            return_exceptions=True
        )

async def ws_handler(websocket):
    connected_clients.add(websocket)
    print("Dashboard connected!")
    try:
        async for message in websocket:
            # Forward gear shift command ('P', 'R', 'N', 'D') to STM32
            if ser and ser.is_open and message:
                ser.write(message[0].encode("utf-8"))
                ser.flush()
                print(f"Sent gear command to STM32: {message[0]}")
    except websockets.ConnectionClosed:
        pass
    finally:
        connected_clients.discard(websocket)
        print("Dashboard disconnected.")

async def main():
    global main_loop
    main_loop = asyncio.get_running_loop()

    t = threading.Thread(target=read_from_wokwi, daemon=True)
    t.start()

    print(f"WebSocket bridge listening on ws://localhost:{WS_PORT}")
    async with websockets.serve(ws_handler, "localhost", WS_PORT):
        await asyncio.Future()

if __name__ == "__main__":
    asyncio.run(main())