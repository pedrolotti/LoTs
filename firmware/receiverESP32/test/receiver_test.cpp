#include <Arduino.h>

void setup() {
  Serial.begin(9600);
  Serial2.begin(9600, SERIAL_8N1, 16, 17);
  Serial.println("Started Receiver");
}

void loop() {
  while (Serial2.available()) {
    Serial.write(Serial2.read());
  }
}
