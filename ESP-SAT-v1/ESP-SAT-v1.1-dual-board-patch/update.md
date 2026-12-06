# 🛰️ ESP-SAT — Satellite Cybersecurity Lab

ESP-SAT is a hardware-based satellite cybersecurity testbed developed using ESP32 microcontrollers, ESP-NOW wireless communication, custom firmware, and a Python-based Mission Control Dashboard.

The project demonstrates satellite communication, telemetry monitoring, security anomaly detection, availability monitoring, and communication recovery within a controlled laboratory environment.

## Hardware Requirements

- ESP32-S3 N16R8
- ESP32 WROOM
- ESP32-C3 Super Mini (Optional — used in the initial version)
- USB data cables
- Windows laptop or desktop

## Hardware Configuration

| Device | COM Port | Responsibility |
|---|---|---|
| ESP32-S3 N16R8 | COM3 | Satellite Onboard Computer |
| ESP32 WROOM | COM4 | Ground Station + Security Monitoring |
| ESP32-C3 Super Mini | COM6 | Optional Independent Security Node |
| Laptop | Localhost:8000 | Mission Control Dashboard |

> COM ports may differ depending on your system.

## Software Requirements

- Python
- PlatformIO
- Esptool
- PySerial
- Windows PowerShell
- Web Browser

## Step 1 — Install Dependencies

```powershell
python -m pip install -U esptool pyserial platformio
```

## Step 2 — Identify Connected Devices

```powershell
python -m serial.tools.list_ports -v
```

Alternatively:

```powershell
[System.IO.Ports.SerialPort]::GetPortNames()
```

## Step 3 — Identify ESP32 Hardware

Identify the chipset, MAC address and flash memory size.

```powershell
python -m esptool --port COM3 flash-id
python -m esptool --port COM4 flash-id
python -m esptool --port COM6 flash-id
```

COM6 is optional in the current dual-board configuration.

## Step 4 — Navigate to the Project Directory

```powershell
cd "$HOME\Downloads\ESP-SAT-v1\ESP-SAT-v1"
```

Modify the path according to your extracted project location.

## Step 5 — Back Up Existing Firmware

### Original Three-Board Configuration

```powershell
powershell -ExecutionPolicy Bypass -File .\setup.ps1 backup
```

### Current Two-Board Configuration

If the ESP32-C3 is disconnected, back up the two boards individually.

```powershell
New-Item -ItemType Directory -Force backups

python -m esptool --port COM3 read-flash 0x0 0x1000000 backups/satellite-COM3.bin

python -m esptool --port COM4 read-flash 0x0 0x400000 backups/ground-COM4.bin
```

Generate SHA256 hashes for backup verification:

```powershell
Get-FileHash .\backups\*.bin -Algorithm SHA256
```

Keep these backups private because they may contain credentials and sensitive configuration data.

## Step 6 — Compile Firmware

### Original Three-Board Build

```powershell
powershell -ExecutionPolicy Bypass -File .\setup.ps1 build
```

### Current Two-Board Build

```powershell
python -m platformio run -e satellite
python -m platformio run -e ground
```

## Step 7 — Flash Firmware

WARNING: Flashing replaces the existing firmware on the selected ESP32.

### Original Three-Board Flashing Method

```powershell
powershell -ExecutionPolicy Bypass -File .\setup.ps1 flash
```

When prompted, enter:

```text
FLASH
```

### Current Two-Board Flashing Method (Recommended)

Flash the ESP32-S3 satellite:

```powershell
python -m platformio run -e satellite -t upload --upload-port COM3
```

Flash the ESP32 WROOM ground station:

```powershell
python -m platformio run -e ground -t upload --upload-port COM4
```

### Optional ESP32-C3 Security Node

```powershell
python -m platformio run -e security -t upload --upload-port COM6
```

The current ESP-SAT v1.1 dashboard integrates security monitoring into the ground station. Therefore, the ESP32-C3 is no longer required.

## Step 8 — Launch Mission Control Dashboard

Ensure the ESP-SAT v1.1 dual-board patch has been applied.

```powershell
python dashboard.py
```

Open the following URL:

```text
http://127.0.0.1:8000
```

To stop the dashboard, press Ctrl+C.

## Step 9 — Dashboard Demo Mode

Test the dashboard without connecting physical hardware.

```powershell
python dashboard.py --demo
```

Demo mode uses simulated telemetry.

## Step 10 — Monitor Raw Serial Telemetry

Stop the Python dashboard before opening serial monitoring tools.

### Satellite

```powershell
python -m serial.tools.miniterm COM3 115200
```

### Ground Station

```powershell
python -m serial.tools.miniterm COM4 115200
```

### Optional Security Node

```powershell
python -m serial.tools.miniterm COM6 115200 --dtr 0 --rts 0
```

Press Ctrl+] to exit miniterm.

## Project Structure

```text
ESP-SAT-v1/
├── src/
│   └── main.cpp
├── platformio.ini
├── dashboard.py
├── index.html
├── setup.ps1
├── README.md
└── backups/
```

## System Architecture

```text
+---------------------------+
| ESP32-S3 N16R8            |
| Satellite Computer        |
| COM3                      |
+-------------+-------------+
              |
              | ESP-NOW Wireless Telemetry
              |
              v
+---------------------------+
| ESP32 WROOM               |
| Ground Station            |
| Integrated Security Node  |
| COM4                      |
+-------------+-------------+
              |
              | USB Serial Communication
              |
              v
+---------------------------+
| Python Backend            |
| Mission Control Dashboard |
| http://127.0.0.1:8000     |
+---------------------------+
```

## Implemented Features

- Real ESP-NOW wireless communication
- Satellite telemetry transmission
- Simulated battery and temperature readings
- Satellite uptime monitoring
- Packet sequence monitoring
- Missing packet detection
- Duplicate packet detection
- Invalid packet detection
- Satellite restart detection
- Communication timeout detection
- Communication recovery monitoring
- Integrated security monitoring
- Real-time mission event logs
- Local Mission Control Dashboard
- Firmware backup and flashing automation

## Security Experiment 1 — Unexpected Satellite Reboot

1. Start the Mission Control Dashboard.
2. Verify that the satellite and ground station are online.
3. Press the RST button on the ESP32-S3.
4. Observe the satellite restart counter.
5. Analyze the mission event logs.
6. Verify that telemetry transmission resumes.

### Expected Results

- Satellite uptime resets.
- Packet sequence resets.
- Satellite session identifier changes.
- Ground station detects the satellite restart.
- Communication resumes after reboot.

## Security Experiment 2 — Availability Disruption Simulation

1. Keep the dashboard running.
2. Disconnect the ESP32-S3 satellite.
3. Observe the communication timeout.
4. Analyze the security alerts.
5. Reconnect the satellite.
6. Observe communication recovery.

This experiment demonstrates the observable impact of a DoS-style service outage through a controlled physical disconnection.

It is not an actual DoS or DDoS network attack.

## Cybersecurity Concepts

- CIA Triad — Availability
- Security Anomaly Detection
- Telemetry Monitoring
- Communication Integrity Monitoring
- Incident Detection
- Incident Recovery
- Cyber Resilience
- Embedded Systems Security
- Wireless Communication Security
- Hardware Security Research

## Future Roadmap

- [x] Satellite telemetry transmission
- [x] Ground station implementation
- [x] Mission Control Dashboard
- [x] Integrated security monitoring
- [x] Satellite reboot detection
- [x] Communication blackout detection
- [ ] Bidirectional satellite communication
- [ ] Satellite command authentication
- [ ] Controlled replay attack testing
- [ ] Telemetry spoofing simulation
- [ ] Encrypted communication
- [ ] CCSDS-inspired packet protocol
- [ ] Red Team vs Blue Team console
- [ ] Virtual orbital simulation
- [ ] AI-powered Satellite SOC
- [ ] LoRa-based communication
- [ ] Physical CubeSat enclosure

## Technologies Used

- ESP32
- ESP32-S3
- C/C++
- Arduino Framework
- PlatformIO
- Python
- HTML
- CSS
- JavaScript
- ESP-NOW
- PySerial
- Esptool
- PowerShell

## Disclaimer

ESP-SAT is an educational and research-oriented terrestrial satellite cybersecurity testbed.

This project does not communicate with actual orbital satellites or interfere with operational satellite infrastructure.

All security experiments are conducted on privately owned and authorized hardware within a controlled laboratory environment.

Physical resets and communication blackouts simulate the effects of availability-related security incidents and should not be misrepresented as actual DoS or DDoS attacks.

## Author

Developed as part of the CyberOrCoffee Ultimate Project Series.

Exploring the intersection of Cybersecurity, Embedded Systems, Hardware Security, Artificial Intelligence and Space Technology.

## Support

If you find this project interesting:

- Star this repository.
- Fork the project.
- Report bugs.
- Suggest new features.
- Contribute to future development.

🛰️ Building the future of satellite cybersecurity research, one ESP32 at a time.

# Jai Shri Ram
