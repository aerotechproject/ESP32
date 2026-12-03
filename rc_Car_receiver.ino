#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

// =================================
// HAND CONTROLLED CAR
// ESP32 RECEIVER
// =================================

// L298N MOTOR PINS
#define IN1 26
#define IN2 27
#define IN3 32
#define IN4 33

// GESTURE SENSITIVITY
#define TILT_THRESHOLD 18

// FAILSAFE
#define FAILSAFE_TIME 500

struct GestureData {
  int8_t pitch;
  int8_t roll;
};

volatile int receivedPitch = 0;
volatile int receivedRoll = 0;
volatile bool newData = false;

unsigned long lastPacketTime = 0;

// =================================
// MOTOR FUNCTIONS
// =================================

void stopCar() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
}

void forward() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);

  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
}

void backward() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);

  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
}

void left() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);

  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
}

void right() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);

  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
}

// =================================
// ESP-NOW RECEIVE
// =================================

void onDataReceive(
  const esp_now_recv_info_t *info,
  const uint8_t *incomingData,
  int len
) {

  if (len != sizeof(GestureData)) return;

  GestureData packet;

  memcpy(&packet, incomingData, sizeof(packet));

  receivedPitch = packet.pitch;
  receivedRoll = packet.roll;

  lastPacketTime = millis();
  newData = true;
}

// =================================
// SETUP
// =================================

void setup() {

  Serial.begin(115200);

  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);

  stopCar();

  WiFi.mode(WIFI_STA);

  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW ERROR!");

    while (true) {
      stopCar();
      delay(1000);
    }
  }

  esp_now_register_recv_cb(onDataReceive);

  Serial.println("========================");
  Serial.println("HAND CONTROLLED CAR");
  Serial.println("Receiver Started!");
  Serial.println("========================");
}

// =================================
// MAIN LOOP
// =================================

void loop() {

  if (millis() - lastPacketTime > FAILSAFE_TIME) {
    stopCar();
    newData = false;
    return;
  }

  if (newData) {

    noInterrupts();

    int pitch = receivedPitch;
    int roll = receivedRoll;

    newData = false;

    interrupts();

    // PITCH CONTROLS LEFT / RIGHT
    if (pitch > TILT_THRESHOLD) {

      left();
      Serial.println("LEFT");

    }
    else if (pitch < -TILT_THRESHOLD) {

      right();
      Serial.println("RIGHT");

    }

    // ROLL CONTROLS FORWARD / BACKWARD
    else if (roll > TILT_THRESHOLD) {

      forward();
      Serial.println("FORWARD");

    }
    else if (roll < -TILT_THRESHOLD) {

      backward();
      Serial.println("BACKWARD");

    }

    else {

      stopCar();
      Serial.println("STOP");

    }
  }
}