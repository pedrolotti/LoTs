#include <Arduino.h>

int counter = 0;

void setup() {
  Serial.begin(9600);
  Serial2.begin(9600, SERIAL_8N1, 16, 17);  // serial do E220
  Serial.println("Started Transmitter");
}

void loop() {
  Serial2.print("Received: ping ");
  Serial2.println(counter);
  Serial.print("Sent: ping ");
  Serial.println(counter);
  counter++;
  delay(500);
}

