#include <Arduino.h>

// RECEIVER Module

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

// reads "node,seq,raw" Return false if the line is unvalid
bool parseLine(const String &s, int &node, long &seq, int &raw){
    int c1 = s.indexOf(',');
    int c2 = s.indexOf(',', c1+1);
    if (c1 <= 0 || c2 <= c1+1 || c2 >= (int)s.length() - 1) return false;

    node = s.substring(0, c1).toInt();
    seq  = s.substring(c1+1, c2).toInt();
    raw  = s.substring(c2+1).toInt();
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

void loop(){
    while (Serial2.available()){
        char c = Serial2.read();

        if (c == '\n'){
            int node, raw;
            long seq;
            if (parseLine(line, node, seq, raw)){
                updateLeds(raw);
                Serial.printf("{\"node\":%d,\"seq\":%ld,\"raw\":%d}\n", node, seq, raw);
        } else if (line.length() >0){
            Serial.print("unvalid line: ");
        }
        line = "";
    }   else if (c != '\r'){
        line += c;
        if (line.length() > 40) line = "";
        }
    }
}
