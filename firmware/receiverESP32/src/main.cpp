#include <Arduino.h>
#include "LoRa_E220.h"

#define LORA_AUX 18
#define LORA_M0  21
#define LORA_M1  19

#define LED_HIGH 25
#define LED_MID  26
#define LED_LOW  27

#define LIMIT_HIGH 2000
#define LIMIT_LOW  1000

LoRa_E220 e220ttl(&Serial2, LORA_AUX, LORA_M0, LORA_M1);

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

// Parses "node,seq,raw". Returns false if the line is invalid.
bool parseLine(const String &s, int &node, long &seq, int &raw) {
  int c1 = s.indexOf(',');
  int c2 = s.indexOf(',', c1 + 1);
  if (c1 <= 0 || c2 <= c1 + 1 || c2 >= (int)s.length() - 1) return false;

  node = s.substring(0, c1).toInt();
  seq  = s.substring(c1 + 1, c2).toInt();
  raw  = s.substring(c2 + 1).toInt();
  return true;
}

void setup() {
  Serial.begin(9600);

  pinMode(LED_HIGH, OUTPUT);
  pinMode(LED_MID, OUTPUT);
  pinMode(LED_LOW, OUTPUT);
  turnOffLeds();

  e220ttl.begin();   // starts Serial2 and the M0/M1/AUX pins
  Serial.println("# Started Receiver");   // '#' = debug, bridge.py ignores it
}

void loop() {
  if (e220ttl.available() > 1) {
    ResponseContainer rc = e220ttl.receiveMessageRSSI();

    if (rc.status.code != E220_SUCCESS) {
      Serial.print("# erro: ");
      Serial.println(rc.status.getResponseDescription());
      return;
    }

    String line = rc.data;
    line.trim();
    int rssiDbm = (int)rc.rssi - 256;   // dBm = -(256 - byte)

    int node, raw;
    long seq;
    if (parseLine(line, node, seq, raw)) {
      updateLeds(raw);
      Serial.printf("{\"node\":%d,\"seq\":%ld,\"raw\":%d,\"rssi\":%d}\n",
                    node, seq, raw, rssiDbm);
    } else {
      Serial.print("# linha invalida: ");
      Serial.println(line);
    }
  }
}