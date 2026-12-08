#include <Arduino.h>

#define LED_PIN 2

void setup(){
    Serial.begin(9600);
    pinMode(LED_PIN, OUTPUT);
    Serial.println("Blink iniciado");
}

void loop(){
    digitalWrite(LED_PIN, HIGH);
    Serial.println("LED ON");
    delay(1000);

    digitalWrite(LED_PIN, LOW);
    Serial.println("LED OFF");
    delay(20000);
}
