
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <Wire.h>
#include <math.h>

// =================================
// AEROTECHPROJECT - GLOVE TRANSMITTER
// =================================

#define MPU_ADDR 0x68
#define SDA_PIN 21
#define SCL_PIN 22

// ESP-NOW broadcast address
uint8_t broadcastAddress[] = {
  0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
};

struct GestureData {
  int8_t pitch;
  int8_t roll;
};

GestureData data;

float pitchOffset = 0;
float rollOffset = 0;

float smoothPitch = 0;
float smoothRoll = 0;

const float FILTER_ALPHA = 0.25;

unsigned long lastSend = 0;

// =================================
// MPU6050 FUNCTIONS
// =================================

bool writeMPU(byte reg, byte value) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool readMPU(int16_t &ax, int16_t &ay, int16_t &az) {

  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);

  if (Wire.endTransmission(false) != 0) {
    return false;
  }

  if (Wire.requestFrom(MPU_ADDR, 6) != 6) {
    return false;
  }

  ax = (Wire.read() << 8) | Wire.read();
  ay = (Wire.read() << 8) | Wire.read();
  az = (Wire.read() << 8) | Wire.read();

  return true;
}

// =================================
// CALIBRATION
// =================================

void calibrateHand() {

  Serial.println("Keep your hand STRAIGHT!");
  Serial.println("Calibrating in 3 seconds...");

  delay(3000);

  float totalPitch = 0;
  float totalRoll = 0;

  int count = 0;

  for (int i = 0; i < 100; i++) {

    int16_t ax, ay, az;

    if (readMPU(ax, ay, az)) {

      float pitch = atan2(
        -ax,
        sqrt((float)ay * ay + (float)az * az)
      ) * 180.0 / PI;

      float roll = atan2(
        ay, az
      ) * 180.0 / PI;

      totalPitch += pitch;
      totalRoll += roll;

      count++;
    }

    delay(20);
  }

  if (count > 0) {
    pitchOffset = totalPitch / count;
    rollOffset = totalRoll / count;
  }

  Serial.println("Calibration completed!");
}

// =================================
// SETUP
// =================================

void setup() {

  Serial.begin(115200);

  Wire.begin(SDA_PIN, SCL_PIN);

  // Wake up MPU6050
  if (!writeMPU(0x6B, 0x00)) {
    Serial.println("MPU6050 I2C ERROR!");
    while (true) delay(1000);
  }

  // Accelerometer range: +/- 2g
  writeMPU(0x1C, 0x00);

  delay(100);

  // ESP-NOW initialization
  WiFi.mode(WIFI_STA);

  esp_wifi_set_channel(
    1, WIFI_SECOND_CHAN_NONE
  );

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW ERROR!");
    while (true) delay(1000);
  }

  esp_now_peer_info_t peerInfo = {};

  memcpy(
    peerInfo.peer_addr,
    broadcastAddress,
    6
  );

  peerInfo.channel = 1;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Peer error!");
    while (true) delay(1000);
  }

  Serial.println("AeroTechProject Glove Started!");

  calibrateHand();
}

// =================================
// MAIN LOOP
// =================================

void loop() {

  int16_t ax, ay, az;

  if (!readMPU(ax, ay, az)) {
    delay(20);
    return;
  }

  float pitch = atan2(
    -ax,
    sqrt((float)ay * ay + (float)az * az)
  ) * 180.0 / PI;

  float roll = atan2(
    ay, az
  ) * 180.0 / PI;

  // Remove neutral hand position
  pitch -= pitchOffset;
  roll -= rollOffset;

  // Smooth sensor values
  smoothPitch += FILTER_ALPHA *
    (pitch - smoothPitch);

  smoothRoll += FILTER_ALPHA *
    (roll - smoothRoll);

  data.pitch = constrain(
    (int)round(smoothPitch), -90, 90
  );

  data.roll = constrain(
    (int)round(smoothRoll), -90, 90
  );

  // Send every 40 milliseconds
  if (millis() - lastSend >= 40) {

    lastSend = millis();

    esp_err_t result = esp_now_send(
      broadcastAddress,
      (uint8_t *)&data,
      sizeof(data)
    );

    Serial.print("Pitch: ");
    Serial.print(data.pitch);

    Serial.print(" | Roll: ");
    Serial.print(data.roll);

    Serial.print(" | Send: ");
    Serial.println(result == ESP_OK ? "OK" : "ERROR");
  }

  delay(5);
}
