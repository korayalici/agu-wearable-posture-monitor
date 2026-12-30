#include <M5Unified.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include "posture.h"
#if __has_include("posture_device_config.h")
#include "posture_device_config.h"
#else
#include "config.example.h"
#endif

constexpr uint32_t SAMPLE_MS = 20, POST_MS = 200, DISPLAY_MS = 200;
constexpr int CALIB_SAMPLES = 50;
struct Reading {
    uint32_t timestamp_ms;
    float pitch, roll, acc_norm, gyro_norm;
    posture::State state;
};
QueueHandle_t queue;
posture::Detector detector;
posture::MotionWindow motion;
posture::Vec3 gravitySum{0,0,0};
posture::Tilt reference{0,0};
int samples = 0, upAxis = 2;
float upSign = 1;
bool calibrated = false;
uint32_t lastSample = 0, lastPost = 0, lastDisplay = 0;
posture::State previousState = posture::State::Calibrating;

void beginCalibration() {
    samples = 0; gravitySum = {0,0,0}; calibrated = false;
    detector.reset(); motion.reset();
    previousState = posture::State::Calibrating;
    if (queue) xQueueReset(queue);
}

// All potentially blocking Wi-Fi and HTTP calls run outside the IMU loop.
// A one-element queue deliberately drops stale telemetry when offline.
void networkTask(void*) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    uint32_t lastRetry = millis();
    for (;;) {
        Reading r;
        if (xQueueReceive(queue, &r, pdMS_TO_TICKS(200)) != pdTRUE) continue;
        if (WiFi.status() != WL_CONNECTED) {
            if (millis()-lastRetry >= 5000) { WiFi.reconnect(); lastRetry = millis(); }
            continue;
        }
        HTTPClient http;
        http.setConnectTimeout(1000);
        http.setTimeout(1000);
        if (!http.begin(SERVER_URL)) continue;
        http.addHeader("Content-Type", "application/json");
        http.addHeader("X-Device-Token", DEVICE_TOKEN);
        char body[256];
        snprintf(body, sizeof(body),
            "{\"timestamp_ms\":%lu,\"pitch\":%.2f,\"roll\":%.2f,\"acc_norm\":%.3f,\"gyro_norm\":%.2f,\"state\":\"%s\"}",
            (unsigned long)r.timestamp_ms, r.pitch, r.roll, r.acc_norm, r.gyro_norm,
            posture::stateName(r.state));
        int status = http.POST(String(body));
        if (status != 204) Serial.printf("HTTP status: %d\n", status);
        http.end();
    }
}

void setup() {
    Serial.begin(115200);
    auto cfg = M5.config();
    M5.begin(cfg);
    M5.Display.setRotation(1);
    M5.Display.setTextSize(2);
    if (!M5.Imu.isEnabled()) {
        M5.Display.println("IMU failed");
        while (true) delay(1000);
    }
    queue = xQueueCreate(1, sizeof(Reading));
    if (queue && xTaskCreate(networkTask, "telemetry", 8192, nullptr, 1, nullptr) != pdPASS) {
        Serial.println("Network task unavailable; local monitoring only.");
        vQueueDelete(queue); queue = nullptr;
    }
    beginCalibration();
}

void loop() {
    M5.update();
    if (M5.BtnA.wasPressed()) beginCalibration();
    uint32_t now = millis();
    if (now-lastSample < SAMPLE_MS) { delay(1); return; }
    // A long or failed sample gap cannot count toward sustained slouch.
    if (now-lastSample > 5*SAMPLE_MS) {
        detector.reset(); motion.reset();
        if (!calibrated) { samples = 0; gravitySum = {0,0,0}; }
    }
    lastSample = now;
    float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0;
    if (!M5.Imu.getAccelData(&ax, &ay, &az) ||
        !M5.Imu.getGyroData(&gx, &gy, &gz)) {
        detector.reset(); motion.reset();
        if (!calibrated) { samples = 0; gravitySum = {0,0,0}; }
        return;
    }
    posture::Vec3 accel{ax,ay,az};
    const float accNorm = posture::norm(accel), gyroNorm = posture::norm({gx,gy,gz});
    if (!std::isfinite(accNorm) || !std::isfinite(gyroNorm) || accNorm < 0.01f) {
        detector.reset(); motion.reset();
        if (!calibrated) { samples = 0; gravitySum = {0,0,0}; }
        return;
    }
    if (!calibrated) {
        // Require consecutive stationary samples for the neutral reference.
        if (std::fabs(accNorm-1.0f) > 0.15f || gyroNorm > 5.0f) {
            samples = 0; gravitySum = {0,0,0};
        } else {
            gravitySum.x += ax; gravitySum.y += ay; gravitySum.z += az;
            if (++samples == CALIB_SAMPLES) {
                posture::Vec3 mean{gravitySum.x/CALIB_SAMPLES, gravitySum.y/CALIB_SAMPLES, gravitySum.z/CALIB_SAMPLES};
                upAxis = posture::dominantAxis(mean);
                upSign = posture::axisValue(mean, upAxis) < 0 ? -1.0f : 1.0f;
                reference = posture::tilt(mean, upAxis, upSign);
                calibrated = true; motion.reset();
            }
        }
    }
    posture::Tilt delta{0,0};
    posture::State state = posture::State::Calibrating;
    if (calibrated) {
        auto raw = posture::tilt(accel, upAxis, upSign);
        delta = {posture::angleDifference(raw.pitch, reference.pitch),
                 posture::angleDifference(raw.roll, reference.roll)};
        bool moving = motion.update(accNorm, gyroNorm);
        state = detector.update(delta, moving, now);
        if (state == posture::State::Slouch && previousState != state)
            M5.Speaker.tone(2000, 200);
    }
    previousState = state;
    if (now-lastPost >= POST_MS) {
        lastPost = now;
        if (queue) {
            Reading r{now, delta.pitch, delta.roll, accNorm, gyroNorm, state};
            xQueueOverwrite(queue, &r);
        }
    }
    if (now-lastDisplay >= DISPLAY_MS) {
        lastDisplay = now;
        M5.Display.fillScreen(TFT_BLACK);
        M5.Display.setCursor(4, 8);
        M5.Display.setTextColor(state == posture::State::Slouch ? TFT_RED : TFT_WHITE);
        M5.Display.printf("%s\nPitch: %+.1f\nRoll: %+.1f\nA: calibrate", posture::stateName(state), delta.pitch, delta.roll);
    }
}
