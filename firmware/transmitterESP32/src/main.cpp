#include <Arduino.h>

// TRANSMITTER

#define SENSOR_PIN 34
#define NODE_ID    1
#define LORA_M0    21
#define LORA_M1    19

uint32_t counter = 1;

void setup() {
  Serial.begin(9600);

  pinMode(LORA_M0, OUTPUT); digitalWrite(LORA_M0, LOW);
  pinMode(LORA_M1, OUTPUT); digitalWrite(LORA_M1, LOW);
  delay(100);

  Serial2.begin(9600, SERIAL_8N1, 16, 17);
  Serial.println("Started Transmitter");
}

void loop() {
  int reading = analogRead(SENSOR_PIN);

  Serial2.printf("%d,%u,%d\n", NODE_ID, counter, reading);
  Serial.printf("TX: %d,%u,%d\n", NODE_ID, counter, reading);

  counter++;
  delay(5000);
}