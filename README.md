# AGU Wearable Posture Monitor

An ESP32-based wearable prototype for posture monitoring, developed during Koray Alici's Summer 2025 research internship at Aoyama Gakuin University (Wearable Intelligence Lab, supervised by Prof. Guillaume F. Lopez), Japan.

This repository preserves the recovered internship code and contains a **separately identified restoration** of the firmware and local dashboard. It does not represent a verbatim recovery of the missing 2025 source. The restored firmware compiles successfully in GitHub Actions; physical hardware validation remains pending.

> **Archive versus restoration:** Koray wrote the original 2025 ESP32 Arduino sketch and Python/Flask server during his AGU research internship. The development work recovered under `archive/2025/` includes threshold-based IMU tilt, neutral calibration, Wi-Fi/HTTP transmission, and Flask/Firebase server variants. The separate December 2026 restoration was developed with AI assistance and reviewed by Koray; it is not 2025 internship work. Its timing targets, FreeRTOS architecture, buzzer/timer logic, local database/dashboard and host tests describe the restored implementation, not measured 2025 hardware performance. Hardware operation and sampling targets of the restoration are not independently verified.
>
> The recovered 2025 sketch declares a 50 Hz target but waits 2000 ms per loop plus HTTP overhead; it does not demonstrate 50 Hz sampling or a five-second alert.

## System architecture — December 2026 restoration

```mermaid
flowchart LR
    A[MPU6886 IMU] --> B[ESP32: tilt and calibration]
    B --> C[Motion gate and 5 s state machine]
    C --> D[Display and buzzer]
    C --> E[Latest-reading queue]
    E -->|HTTP JSON| F[Python receiver]
    F --> G[(SQLite)]
    G --> H[Local browser dashboard]
```

### Design targets — December 2026 restoration

- M5StickC Plus 2 with integrated six-axis IMU, LCD, buzzer and Wi-Fi.
- 50 Hz nominal sensor updates; 5 Hz nominal telemetry independently scheduled.
- User-triggered calibration with 50 consecutive stationary samples.
- Relative pitch/roll estimation, ±10° threshold and persistent-deviation detection after five seconds; motion resets the timer.
- Latest-value network queue keeps blocking network requests outside the sensor loop.
- Local browser dashboard with pitch/roll traces, posture state, sensor magnitudes and stale-reading indication.

## Original work versus restoration

| Component | Source |
| --- | --- |
| Original M5StickC Plus 2 Arduino sketch | Recovered and sanitized; `archive/2025/` |
| Three original Flask/Firebase server variants | Recovered and sanitized; `archive/2025/` |
| Calibration, HTTP telemetry and threshold ideas | Original internship design |
| Fixed mounting axis, motion window, timing, state machine, offline monitoring | Restoration, not verified original code |
| Local SQLite receiver and browser dashboard | New replacement for missing frontend; dependency-free Python |
| Host tests / CI | New |
| Original Firebase Studio frontend, original validation data | Missing; not claimed as restored |

The historical Firebase server remains archived for reference. The restored version deliberately works locally without Firebase; it does not implement cloud pairing, Firebase login or multi-user accounts. See [recovery notes](docs/recovery.md).

## December 2026 restoration — quick start: dashboard demo (no hardware)

Requires Python 3.9+; no packages to install.

```sh
python3 -m server.app --demo
```

Open http://127.0.0.1:5000. The dashboard marks generated telemetry as **synthetic demo data**. It is not saved to disk and is not experimental evidence.

## December 2026 restoration — hardware setup

1. Install the Arduino IDE, ESP32 board support and the M5Unified library (including its M5GFX dependency). Select the M5StickC Plus 2-compatible ESP32 board from your installed board package.
2. Generate a random device token, and start the receiver on a trusted network:

   ```sh
   export DEVICE_TOKEN="$(python3 -c 'import secrets; print(secrets.token_hex(24))')"
   python3 -m server.app --host 0.0.0.0
   ```

3. Copy `firmware/PostureMonitor/config.example.h` to `firmware/PostureMonitor/posture_device_config.h`. Enter your Wi-Fi network, password, the computer's LAN IP in `SERVER_URL`, and the same `DEVICE_TOKEN` (retrieve it in your terminal with `printf '%s\n' "$DEVICE_TOKEN"`).
4. Open `firmware/PostureMonitor/PostureMonitor.ino`, compile and upload. The device calibrates on startup; hold it still in a neutral position. Press button A to recalibrate.
5. Open the browser dashboard on the receiver computer. Use the same trusted LAN for ESP32 and server. Readings are stored locally in `readings.sqlite3` (ignored by Git).

The receiver is intentionally a single-device LAN development service: HTTP is unencrypted, the dashboard itself has no authentication, and the database grows until removed or archived. Do not expose port 5000 to the public internet or use it for sensitive monitoring. Never commit real credentials or personal data.

### PlatformIO alternative

A build configuration is provided using the [M5Stack hardware guide](https://docs.m5stack.com/en/core/StickC-Plus2) as a baseline. Install PlatformIO and run:

```sh
pio run
pio run --target upload
pio device monitor
```

The pinned library combination compiled successfully with ESP32 Arduino core 2.0.16, M5Unified 0.2.20 and M5GFX 0.2.27. See [the verified CI run](https://github.com/korayalici/agu-wearable-posture-monitor/actions/runs/52777973682). Hardware upload and behavior remain unverified.

## December 2026 restoration — tests

```sh
python3 -m unittest discover -s tests -v
c++ -std=c++11 -Wall -Wextra -Werror tests/posture_test.cpp -o /tmp/posture_test
/tmp/posture_test
```

The C++ tests run the hardware-independent tilt, motion and timer logic. Python tests exercise the actual HTTP request handler in memory and SQLite persistence/history. These do not verify a physical ESP32, Wi-Fi, buzzer, sensor timestamps, board-specific SDK compatibility or accuracy. See [validation plan](docs/validation.md).

## December 2026 restoration — results

| Build verification | Result |
| --- | --- |
| Python HTTP handler and persistence | 7 tests passed |
| C++ posture logic | Passed |
| PlatformIO ESP32 release build | Passed |
| Static RAM (build report) | 50,920 / 327,680 bytes (15.5%) |
| Application flash (build report) | 1,116,817 / 3,145,728 bytes (35.5%) |
| Physical device validation | Pending |

The build sizes are compiler reports for the restored sketch with placeholder configuration, not measurements of runtime memory or battery life.

No original raw datasets were recovered. No accuracy, latency, sampling performance, or battery-life benchmark is asserted for the restoration. The prototype is not a medical device.

## Author

Koray Alici — Computer Engineering, Texas Tech University  
Research internship, Aoyama Gakuin University, Japan · Summer 2025

