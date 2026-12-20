# STM32 Reverse Parking Assistant (RPAS)

A simulated reverse-parking assistant built with an STM32F103C8 (Blue Pill), an HC-SR04 ultrasonic sensor, indicator LEDs, and a buzzer. A local web dashboard displays the measured distance and lets you select gears. The project can also be run in dashboard-only demo mode without the simulator.

## Features

- Reads distance from an HC-SR04 sensor while reverse is engaged.
- Shows SAFE, CAUTION, WARNING, or DANGER status using LEDs and a buzzer.
- Sends sensor readings to a browser dashboard over a local WebSocket bridge.
- Includes a Wokwi circuit and a dashboard-only slider demo.

## Project files

| File | Purpose |
| --- | --- |
| `src/main.c` | STM32 firmware and distance/status logic |
| `platformio.ini` | PlatformIO board and framework configuration |
| `diagram.json` | Wokwi circuit layout and connections |
| `wokwi.toml` | Wokwi firmware paths and RFC2217 serial port configuration |
| `bridge.py` | Forwards serial data between Wokwi and the dashboard |
| `dashbord.html` | Browser dashboard (filename is intentionally as currently named) |

## Requirements

For the full simulation:

- Windows, macOS, or Linux
- [Visual Studio Code](https://code.visualstudio.com/)
- [PlatformIO IDE](https://platformio.org/install/ide?install=vscode) extension
- [Wokwi for VS Code](https://wokwi.com/vscode) extension and a Wokwi account if prompted
- Python 3.9 or newer
- A modern browser

You do not need a physical STM32 board for the Wokwi simulation. PlatformIO downloads the STM32 platform/framework the first time you build, so that first build needs an internet connection.

## Run the full Wokwi simulation

### 1. Get the project

Clone your friend's repository, or download it as a ZIP from GitHub and extract it. In VS Code, choose **File → Open Folder** and open the project folder containing `platformio.ini`.

### 2. Build the firmware

Wait for PlatformIO to initialize, then use the PlatformIO **Build** button or run `PlatformIO: Build` from the VS Code Command Palette (`Ctrl+Shift+P`). The Wokwi configuration expects these generated files:

- `.pio/build/bluepill_f103c8/firmware.elf`
- `.pio/build/bluepill_f103c8/firmware.bin`

### 3. Start Wokwi

Open `diagram.json`, then start the simulator using the Wokwi controls/command in VS Code. The simulator must be running with its RFC2217 serial server available on port **4000**, as configured in `wokwi.toml`.

### 4. Set up and start the serial bridge

Open a terminal in the project folder. On Windows PowerShell, create and activate a virtual environment and install the dependencies:

```powershell
py -3 -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install -r requirements.txt
python bridge.py
```

If PowerShell blocks activation, use Command Prompt instead:

```bat
py -3 -m venv .venv
.venv\Scripts\activate.bat
python -m pip install -r requirements.txt
python bridge.py
```

On macOS/Linux, use:

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r requirements.txt
python bridge.py
```

Keep this terminal open. It should report that it connected to the Wokwi serial port and that the WebSocket bridge is listening on `ws://localhost:8765`.

### 5. Open the dashboard

Open `dashbord.html` in a browser (double-click it or use **File → Open File**). Click **Connect Wokwi**. The dashboard should change from demo mode to connected mode. Select **R** to engage reverse and interact with the distance slider in Wokwi to test obstacle responses.

The dashboard's **Enable Sound** button is separate from the simulated hardware buzzer: it enables browser audio, which may require permission or a click gesture.

## Dashboard-only demo

You can try the interface without PlatformIO, Wokwi, or Python: open `dashbord.html` in a browser, leave it disconnected, select **R**, and move the **Test Distance** slider. The slider drives the dashboard display and audible browser beeps (after enabling sound), but does not run the STM32 firmware.

## Circuit pin reference

| Part / signal | STM32 pin | Notes |
| --- | --- | --- |
| HC-SR04 TRIG | PA1 | Trigger output |
| HC-SR04 ECHO | PA2 | Echo input |
| Serial TX / RX | PA9 / PA10 | USART1, 115200 baud |
| Green LED | PB0 | SAFE indication |
| Yellow LED | PB1 | CAUTION/WARNING indication |
| Red LED | PB10 | DANGER indication |
| Buzzer | PB11 | Audible warning output |
| Reverse switch | PB12 | Active-low input with internal pull-up |
| On-board status LED | PC13 | Turns on while reverse is inactive |

In the firmware, reverse is engaged either by selecting **R** in the dashboard or activating the PB12 switch. Dashboard gear commands are `P`, `R`, `N`, and `D`.

## Distance status behavior

| Measured distance | Status | Indicator |
| --- | --- | --- |
| No echo (`0`) or above 150 cm | SAFE | Green LED; buzzer off |
| 81–150 cm | CAUTION | Yellow LED; slow beep |
| 31–80 cm | WARNING | Yellow LED; faster beep |
| 0–30 cm (nonzero) | DANGER - STOP | Red LED; continuous buzzer |

## Troubleshooting

- **The bridge cannot connect to Wokwi:** Start the Wokwi simulation first and verify its RFC2217 server is on port 4000. Check that no other process is using that port.
- **The dashboard says it cannot reach the bridge:** Keep `python bridge.py` running, then try **Connect Wokwi** again. The bridge listens on port 8765.
- **The dashboard stays in demo mode:** Demo mode is expected until you click **Connect Wokwi**. The local slider works only while no serial connection is active.
- **Python cannot find `serial` or `websockets`:** Activate the project virtual environment and run `python -m pip install -r requirements.txt` again.
- **Wokwi has no firmware to run:** Build the project with PlatformIO and verify that the `.pio/build/bluepill_f103c8/` firmware files exist.

## Notes

- The bridge and dashboard use localhost ports 4000 and 8765; allow local connections if your firewall asks.
- This repository is configured for the Wokwi/PlatformIO simulation. Uploading to a physical board may require a programmer, board-specific upload settings, and safe sensor voltage levels.
- Do not commit your virtual environment, local editor settings, or generated PlatformIO build files. The repository `.gitignore` excludes these local/generated files.
