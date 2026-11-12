#include <Arduino.h>

#define LED_HIGH    25
#define LED_MID  26
#define LED_LOW   27

#define LIMIT_HIGH 2000
#define LIMIT_LOW  1000

String line = "";

void turnOffLeds() {
  digitalWrite(LED_HIGH, LOW);
  digitalWrite(LED_MID, LOW);
  digitalWrite(LED_LOW, LOW);
}

void updateLeds(int reading) {
  turnOffLeds();
  if (reading > LIMIT_HIGH)        digitalWrite(LED_HIGH, HIGH);
  else if (reading >= LIMIT_LOW)   digitalWrite(LED_MID, HIGH);
  else                             digitalWrite(LED_LOW, HIGH);
}

// Gets the first integer in the line ("1800" or "Moisture: 1800")
bool extractNumber(const String &s, int &value) {
  int i = 0;
  while (i < (int)s.length() && !isDigit(s[i])) i++;
  if (i >= (int)s.length()) return false;
  value = s.substring(i).toInt();
  return true;
}

void setup() {
  Serial.begin(9600);
  Serial2.begin(9600, SERIAL_8N1, 16, 17);

  pinMode(LED_HIGH, OUTPUT);
  pinMode(LED_MID, OUTPUT);
  pinMode(LED_LOW, OUTPUT);
  turnOffLeds();

  Serial.println("Started Receiver");
}

void loop() {
  while (Serial2.available()) {
    char c = Serial2.read();
    Serial.write(c);                    // original behavior: mirror to serial monitor

    if (c == '\n') {                    // end of line: process it
      int reading;
      if (extractNumber(line, reading)) {
        updateLeds(reading);
      }
      line = "";
    } else if (c != '\r') {
      line += c;
      if (line.length() > 40) line = "";   // protection against garbage data
    }
  }
}

