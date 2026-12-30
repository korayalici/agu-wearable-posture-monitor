# Hardware validation checklist

Hardware tests are pending; host tests and compilation are not evidence of on-device operation. The PlatformIO build and host tests passed in [GitHub Actions run 52777973682](https://github.com/korayalici/agu-wearable-posture-monitor/actions/runs/52777973682).

1. Flash the compiled firmware on an M5StickC Plus 2. The CI build uses ESP32 Arduino core 2.0.16, M5Unified 0.2.20 and M5GFX 0.2.27; record the actual board and upload environment.
2. Confirm accelerometer/gyroscope units and screen orientation, and verify that A starts calibration. Test all supported mounting directions.
3. With a known angle fixture, compare neutral, ±5°, ±10°, ±15° and ±30° pitch/roll to a reference; record error and repeatability.
4. Check the alert occurs once after ≥5 seconds of continuous stationary deviation, not during dynamic movement or after returning to neutral.
5. Measure actual sample intervals and receiver arrival times for at least ten minutes, with and without Wi-Fi. Confirm that network outages do not stop local feedback.
6. Verify dashboard traces, state, offline indicator, persistence and device-token rejection with real telemetry.
7. Measure battery runtime, calibration repeatability, false alarms and classification performance using consented, labeled observations. Report actual results, protocol and limitations separately from synthetic demo data.
8. Recheck hardware safety, credential hygiene and data handling before field use.

Suggested results table:

| Test | Target | Measured |
| --- | --- | --- |
| Nominal sample period | 20 ms | Pending |
| Nominal telemetry period | 200 ms | Pending |
| Sustained deviation | ≥5 s | Pending |
| Neutral orientation error | Record measured value | Pending |
| Battery life | Record measured value | Pending |
