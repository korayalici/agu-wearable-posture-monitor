
#include <M5Unified.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h> // Library for parsing JSON
#include <math.h>

using namespace m5;

// ==== CONFIGURATION ====
static unsigned long lastMetricsPost = 0;
static const unsigned long METRICS_INTERVAL = 200;  // ms

// 1) Posture thresholds (degrees)
const float MAX_PITCH_DEG    = 10.0f;
const float MAX_ROLL_DEG     = 10.0f;
static unsigned long badPostureSince = 0;

// 2) Sampling & idle/motion window
static const int SAMPLE_HZ      = 50;
static const int SAMPLE_PERIOD  = 1000 / SAMPLE_HZ; // ms
static const int WINDOW_SEC     = 1;
static const int WINDOW_SIZE    = SAMPLE_HZ * WINDOW_SEC;

// 3) Detection thresholds for idle/motion
static const float ACC_VAR_THRESH  = 0.05f;  // g
static const float GYRO_MAX_THRESH = 5.0f;   // °/s

// 4) Wi-Fi credentials
const char* WIFI_SSID = "YOUR_WIFI_SSID";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";

// 5) HTTP endpoint
const char* SERVER_URL = "http://YOUR_SERVER_IP:5000/state";

// ==== GLOBAL BUFFERS & STATE ====
float accBuf[WINDOW_SIZE];
float gyrBuf[WINDOW_SIZE];
int   bufIndex      = 0;
bool  bufferFilled  = false;
bool  lastIdleState = true;

// ==== POSTURE CALIBRATION GLOBALS ====
const int CALIB_SAMPLES = 50;
float pitchOffset = 0, rollOffset = 0;
bool  calibrated  = false;

// ==== TILT-MATH HELPERS ====

// Container for pitch/roll
struct Tilt {
  float pitch;
  float roll;
};

// Detect which axis is closest to ±1g
int detectUpAxis(float ax, float ay, float az) {
  ax = fabs(ax); ay = fabs(ay); az = fabs(az);
  if (ax > ay && ax > az)      return 0;  // X up
  else if (ay > az)            return 1;  // Y up
  else                          return 2;  // Z up
}

// Compute raw pitch & roll given accel + upAxis
Tilt computeRawTilt(float ax, float ay, float az, int upAxis) {
  Tilt t;
  switch (upAxis) {
    case 0: // X up
      t.pitch = atan2( ay, sqrt(ax*ax + az*az) ) * 57.2958f;
      t.roll  = atan2( az, sqrt(ax*ax + ay*ay) ) * 57.2958f;
      break;
    case 1: // Y up
      t.pitch = atan2( ax, sqrt(ay*ay + az*az) ) * 57.2958f;
      t.roll  = atan2( az, sqrt(ax*ax + ay*ay) ) * 57.2958f;
      break;
    case 2: // Z up
    default:
      t.pitch = atan2( ax, sqrt(ay*ay + az*az) ) * 57.2958f;
      t.roll  = atan2( ay, az                 ) * 57.2958f;
      break;
  }
  return t;
}

// ==== CALIBRATION ROUTINE ====
void calibratePosture() {
  M5.Display.clear(TFT_BLACK);
  M5.Display.setCursor(10, 40);
  M5.Display.setTextSize(2);
  M5.Display.println("Calibrating...");
  Serial.println("Calibrating posture… hold still");
  
  float sumP = 0, sumR = 0;
  for (int i = 0; i < CALIB_SAMPLES; ++i) {
    float ax, ay, az;
    M5.Imu.getAccelData(&ax, &ay, &az);
    int ua = detectUpAxis(ax, ay, az);
    Tilt t = computeRawTilt(ax, ay, az, ua);
    sumP += t.pitch;
    sumR += t.roll;
    delay(50);
  }
  pitchOffset = sumP / CALIB_SAMPLES;
  rollOffset  = sumR / CALIB_SAMPLES;
  calibrated  = true;
  Serial.printf("Offsets set: pitch=%.2f° roll=%.2f°\n", pitchOffset, rollOffset);
}


// ==== SETUP ====
void setup() {
  Serial.begin(115200);
  while (!Serial) delay(10);

  // Initialize M5 and IMU
  auto cfg = M5.config();
  M5.begin(cfg);
  delay(200);
  if (!M5.Imu.init()) {
    Serial.println("IMU FAIL"); while (true) delay(1000);
  }

  // Pre-fill idle/motion buffers
  for (int i = 0; i < WINDOW_SIZE; ++i) {
    accBuf[i] = 1.0f;
    gyrBuf[i] = 0.0f;
  }
  bufferFilled = true;

  // 1. Connect to Wi-Fi
  M5.Display.clear(TFT_BLACK);
  M5.Display.setCursor(10, 40);
  M5.Display.setTextSize(2);
  M5.Display.println("Connecting to WiFi...");
  Serial.print("Connecting to Wi-Fi");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  int retry = 0;
  while (WiFi.status() != WL_CONNECTED && retry < 20) {
    delay(500);
    Serial.print(".");
    M5.Display.print(".");
    retry++;
  }
  Serial.println();

  if (WiFi.status() != WL_CONNECTED) {
    M5.Display.clear(TFT_BLACK);
    M5.Display.setTextColor(TFT_RED);
    M5.Display.println("WiFi FAIL");
    Serial.println("Wi-Fi connection failed");
    while(true) delay(1000); // Halt on failure
  }

  M5.Display.clear(TFT_BLACK);
  M5.Display.setTextColor(TFT_GREEN);
  M5.Display.println("WiFi OK");
  Serial.printf("Connected: IP=%s\n", WiFi.localIP().toString().c_str());
  delay(1000);

  // 2. Fetch pairing code and prompt for calibration
  M5.Display.fillScreen(TFT_BLUE);
  M5.Display.setTextColor(TFT_WHITE);
  M5.Display.setTextSize(2);
  M5.Display.setCursor(10, 10);
  M5.Display.println("Pairing Code:");
  M5.Display.setCursor(10, 100);
  M5.Display.println("Press A to calibrate");

  while (!M5.BtnA.wasPressed()) {
    M5.update();
    HTTPClient http;
    http.begin(SERVER_URL);
    http.addHeader("Content-Type", "application/json"); // FIX: Add header here
    int httpResponseCode = http.POST("{}"); // Send empty post to get status

    if (httpResponseCode == 200) {
      String responsePayload = http.getString();
      JsonDocument doc;
      deserializeJson(doc, responsePayload);

      if (doc["status"] == "not_paired") {
        const char* code = doc["pairing_code"];
        M5.Display.fillRect(0, 40, M5.Display.width(), 50, TFT_BLUE); // Clear old code
        M5.Display.setTextSize(4);
        M5.Display.setCursor(30, 50);
        M5.Display.println(code);
      }
    } else if (httpResponseCode == 204) {
      // Paired successfully!
      M5.Display.fillRect(0, 40, M5.Display.width(), 50, TFT_BLUE);
      M5.Display.setTextSize(2);
      M5.Display.setCursor(10, 50);
      M5.Display.println("   PAIRED!");
    } else {
      M5.Display.fillRect(0, 40, M5.Display.width(), 50, TFT_BLUE);
      M5.Display.setTextSize(2);
      M5.Display.setCursor(10, 50);
      M5.Display.printf("Server Err: %d", httpResponseCode);
    }
    http.end();
    delay(2000); // Check for code/status every 2s
  }
  
  // 3. Run calibration after button press
  calibratePosture();
  M5.Display.clear(TFT_BLACK);
  M5.Display.setTextColor(TFT_GREEN);
  M5.Display.setCursor(10, 40);
  M5.Display.setTextSize(2);
  M5.Display.println("Setup Complete!");
  delay(1000);
}

// ==== MAIN LOOP ====
void loop() {
  M5.update();

  if (WiFi.status() != WL_CONNECTED) {
      M5.Display.fillScreen(TFT_RED);
      M5.Display.setCursor(10, 40);
      M5.Display.setTextSize(2);
      M5.Display.println("WiFi disconnected.\nReconnecting...");
      WiFi.reconnect();
      delay(1000);
      return;
  }

  // 1) Read IMU data
  float ax, ay, az, gx, gy, gz;
  M5.Imu.getAccelData(&ax,&ay,&az);
  M5.Imu.getGyroData(&gx,&gy,&gz);

  // 2) Compute tilt
  int upAxis = detectUpAxis(ax, ay, az);
  Tilt t    = computeRawTilt(ax, ay, az, upAxis);
  float pitch = calibrated ? t.pitch - pitchOffset : t.pitch;
  float roll  = calibrated ? t.roll  - rollOffset  : t.roll;
  
  // 3) POST data to the server
  HTTPClient http;
  http.begin(SERVER_URL);
  http.addHeader("Content-Type","application/json");

  String payload = String("{") +
    "\"pitch\":" + String(pitch,2) + "," +
    "\"roll\":"  + String(roll,2) +
  "}";
  
  int httpResponseCode = http.POST(payload);

  if (httpResponseCode == 204) {
      // Success, No Content - this is the normal "paired" state
      bool goodPosture = fabs(pitch) < MAX_PITCH_DEG && fabs(roll) < MAX_ROLL_DEG;
      M5.Display.fillScreen(TFT_BLACK);
      M5.Display.setCursor(10, 70);
      M5.Display.setTextSize(2);
      M5.Display.setTextColor(goodPosture ? TFT_WHITE : TFT_YELLOW);
      M5.Display.printf("Pitch:%+4.1f\nRoll:%+4.1f", pitch, roll);
      Serial.printf("PAIRED. upAxis=%d pitch=%+.2f roll=%+.2f\n", upAxis, pitch, roll);
  } else if (httpResponseCode == 200) {
      // This means the server has lost its pairing and sent back a new code.
      // The device should technically restart or go back to pairing mode, but
      // for now, we'll just show the code.
      String responsePayload = http.getString();
      JsonDocument doc;
      deserializeJson(doc, responsePayload);

      if (doc["status"] == "not_paired") {
          const char* code = doc["pairing_code"];
          M5.Display.fillScreen(TFT_BLUE);
          M5.Display.setTextColor(TFT_WHITE);
          M5.Display.setTextSize(2);
          M5.Display.setCursor(10, 20);
          M5.Display.println("Pairing Lost:");
          M5.Display.setTextSize(4);
          M5.Display.setCursor(30, 60);
          M5.Display.println(code);
      }
  } else {
      // Handle other HTTP errors
      M5.Display.fillScreen(TFT_ORANGE);
      M5.Display.setTextColor(TFT_BLACK);
      M5.Display.setTextSize(2);
      M5.Display.setCursor(10, 20);
      M5.Display.println("Server Error:");
      M5.Display.printf("Code: %d\n", httpResponseCode);
      Serial.printf("Server error, code: %d\n", httpResponseCode);
  }
  
  http.end();
  
  delay(2000); // Send data to server every 2 seconds
}

    