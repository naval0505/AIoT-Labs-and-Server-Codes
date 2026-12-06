# ESP-SAT v1 — wireless telemetry baseline

Windows / three USB-connected ESP32 boards. SAT-01 COM3 (S3 16 MB flash, 8 MB PSRAM), GND-01 COM4 (ESP32 4 MB), SEC-01 COM6 (C3 4 MB). MACs are from your esptool output. Generic board profiles are used; PSRAM is not needed. Verify all three ports if Windows reassigns them.

## Setup
Extract this folder. Open PowerShell inside it (not System32). Close Arduino IDE serial monitors and other programs using the ports. Keep boards on a nonconductive surface.

```powershell
python -m pip install -U esptool pyserial platformio
powershell -NoProfile -ExecutionPolicy Bypass -File .\setup.ps1 backup
powershell -NoProfile -ExecutionPolicy Bypass -File .\setup.ps1 build
powershell -NoProfile -ExecutionPolicy Bypass -File .\setup.ps1 flash
powershell -NoProfile -ExecutionPolicy Bypass -File .\setup.ps1 run
```

Run each line separately. Stop if any stage fails. Backup reads the entire flash of each board and saves a SHA256 digest. Keep the backups private (they may contain Wi-Fi credentials or API tokens). The flash stage requires all backups and explicit FLASH confirmation. Replacing firmware can overwrite ESP-Claw and settings. Backups do not include eFuses and restoration is not guaranteed for encrypted or secure-boot devices; do not flash those without reviewing their configuration. No eFuses are modified intentionally.

Open http://127.0.0.1:8000. SAT should queue telemetry once per second; both receivers should show increasing sequence numbers. A queued transmission is not proof of RF delivery: check both receivers. Use Ctrl+C to stop. A browser-only demo can run with `python dashboard.py --demo` (stop it before running real mode).

## First test
Disconnect SAT-01 (COM3) for at least 6 seconds. The two receiver boards remain online by USB but their radio telemetry becomes stale and they log a link timeout. Reconnect SAT and observe radio recovery and a new session. This is a safe physical link-loss experiment, not RF interference.

## Troubleshooting
If a port changes, edit platformio.ini, setup.ps1 and dashboard.py to match (keep backups associated with the correct board). If flashing fails, close other serial programs, check USB data cables, and try BOOT/reset per board instructions. If no logs arrive, try tapping RESET and verify the correct USB port. Native USB CDC is enabled for S3 and C3. If a board reports mac_mismatch, check its Wi-Fi station MAC and update src/main.cpp only after confirming hardware identity. All radios use channel 6 and do not join a Wi-Fi access point. If upload succeeds but telemetry fails, inspect each port independently using `python -m platformio device monitor --port COM3 --baud 115200` (change port; stop the dashboard first).

## Scope and status
Real ESP-NOW wireless unicast from S3 to two known peers. C3 receives a separate copy; it is not a passive sniffer. Battery, temperature and altitude are synthetic; packet sequence and link status are based on real reception. The dashboard is read-only. This is a first-stage lab, not satellite-grade RF, CCSDS, authentication, attack tooling or actual ground-command control. No real spacecraft interactions. Firmware sources have not been compiled or tested on physical hardware in the authoring environment.

References: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32/api-reference/network/esp_now.html ; https://docs.espressif.com/projects/esptool/en/latest/esp32/esptool/basic-commands.html
