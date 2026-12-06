#include <Arduino.h>

#define SENSOR_PIN 34
#define NODE_ID 1

// TRANSMITTER

uint32_t counter = 0;

void setup() {
  Serial.begin(9600);
  Serial2.begin(9600, SERIAL_8N1, 16, 17);
  Serial.println("Started Transmitter");
}

void loop() {
  int reading = analogRead(SENSOR_PIN);

  Serial2.printf("%d,%u,%d\n", NODE_ID, counter, reading); // sent over LoRa
  Serial.printf("TX: %d,%u,%d\n", NODE_ID, counter, reading); // local monitor

  counter++;
  delay(1000);
}
