#include <Arduino.h>

int counter = 0;

void setup() {
  Serial.begin(9600);
  Serial2.begin(9600, SERIAL_8N1, 16, 17);
  Serial.println("Started Transmitter");
}

void loop() {
    Serial2.print("RX: ");
    Serial2.println(analogRead(34));
    Serial.print("TX: ");
    Serial.print(analogRead(34));
    Serial.print("\n");
    delay(1000);
}

