ESP-SAT v1.1 — two-board dashboard patch
1. Stop dashboard.py with Ctrl+C and close any serial monitors.
2. Unplug COM6 (C3) only. Keep COM3 and COM4 plugged in.
3. Copy dashboard.py and index.html from this ZIP into your existing ESP-SAT-v1 project folder, replacing those two files. Keep backups, setup.ps1, platformio.ini and src untouched.
4. Run python dashboard.py from the project directory and open http://127.0.0.1:8000. Refresh the browser with Ctrl+F5.
No firmware upload required. Do not run setup.ps1 flash again; it is still the original three-board uploader.
The original S3 firmware still queues a second telemetry copy to the old C3 MAC; this does not prevent the ground receiver from receiving its own copy. tx_queued is not proof of delivery. Security is shared with COM4, not a separate sensor. Invalid-length or unexpected-source frames are silently discarded by the original firmware, so the invalid payload counter only covers emitted invalid_packet events. No cryptographic authentication. Counters reset on dashboard restart.
