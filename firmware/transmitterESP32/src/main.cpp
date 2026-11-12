#include <Arduino.h>

#define SENSOR_PIN 34
#define MOTOR_PIN  32

#define LIMIT_LOW  1000   // below this: soaked (motor OFF)

void setup() {
  Serial.begin(9600);
  Serial2.begin(9600, SERIAL_8N1, 16, 17);

  pinMode(MOTOR_PIN, OUTPUT);
  digitalWrite(MOTOR_PIN, LOW);

  Serial.println("Started Transmitter");
}

void loop() {
  int reading = analogRead(SENSOR_PIN);   // read the sensor only once

  // Motor ON when reading is 1000 or more (red or green zone), OFF below (blue zone)
  if (reading >= LIMIT_LOW) {
    digitalWrite(MOTOR_PIN, HIGH);
  } else {
    digitalWrite(MOTOR_PIN, LOW);
  }

  Serial2.print("RX: ");
  Serial2.println(reading);               // sent over LoRa, ends with newline

  Serial.print("TX: ");
  Serial.println(reading);                // local serial monitor

  delay(1000);
}
