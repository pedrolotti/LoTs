#include <Arduino.h>
#include "driver/gpio.h"
#include "esp_sleep.h"
#include "esp_timer.h"

// TRANSMITTER (deep sleep)

#define SENSOR_PIN 34
#define NODE_ID    1

#define LORA_M0    21
#define LORA_M1    19
#define LORA_AUX   18

#define CYCLE_SECONDS   60
#define ADC_SAMPLES     8
#define AUX_TIMEOUT_MS  2000

// Survives deep sleep; resets only on power loss.
RTC_DATA_ATTR uint32_t counter = 1;

// AUX LOW = module busy.
void waitAux() {
  uint32_t t0 = millis();
  while (digitalRead(LORA_AUX) == LOW && millis() - t0 < AUX_TIMEOUT_MS) {
    delay(1);
  }
}

int readSensor() {
  uint32_t sum = 0;
  for (int i = 0; i < ADC_SAMPLES; i++) {
    sum += analogRead(SENSOR_PIN);
    delay(2);
  }
  return (int)(sum / ADC_SAMPLES);
}

void setup() {
  Serial.begin(9600);

  // Release M0/M1 pins held during deep sleep.
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis((gpio_num_t)LORA_M0);
  gpio_hold_dis((gpio_num_t)LORA_M1);

  pinMode(LORA_AUX, INPUT_PULLUP);
  pinMode(LORA_M0, OUTPUT);
  pinMode(LORA_M1, OUTPUT);

  int reading = readSensor();

  // Normal mode (M0=0, M1=0)
  digitalWrite(LORA_M0, LOW);
  digitalWrite(LORA_M1, LOW);
  delay(50);
  waitAux();
  delay(10);

  Serial2.begin(9600, SERIAL_8N1, 16, 17);
  Serial2.printf("%d,%u,%d\n", NODE_ID, counter, reading);
  Serial2.flush();
  delay(20);
  waitAux();   // if AUX is not wired, use delay(1500) instead

  Serial.printf("TX: %d,%u,%d\n", NODE_ID, counter, reading);
  Serial.flush();

  // Sleep mode (M0=1, M1=1), keep pins held during deep sleep
  digitalWrite(LORA_M0, HIGH);
  digitalWrite(LORA_M1, HIGH);
  delay(10);
  gpio_hold_en((gpio_num_t)LORA_M0);
  gpio_hold_en((gpio_num_t)LORA_M1);
  gpio_deep_sleep_hold_en();

  counter++;

  // Subtract awake time to keep the cycle close to CYCLE_SECONDS.
  int64_t sleepUs = (int64_t)CYCLE_SECONDS * 1000000LL - esp_timer_get_time();
  if (sleepUs < 1000000LL) sleepUs = 1000000LL;

  esp_sleep_enable_timer_wakeup((uint64_t)sleepUs);
  esp_deep_sleep_start();
}

void loop() {}
