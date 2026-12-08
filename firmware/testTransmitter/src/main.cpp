#include <Arduino.h>

// TRANSMITTER (always on, NO deep sleep) - link test version
// Same message format as the deep sleep version: "node,seq,reading\n"

// ---- Test profile: pick ONE ----
#define PROFILE_STRESS 1   // 5 s cycle: distance steps (50...500 m), ~300 packets per point
#define PROFILE_FIELD  2   // 60 s cycle: long-duration test at the final position
#define TEST_PROFILE   PROFILE_STRESS

#if TEST_PROFILE == PROFILE_STRESS
  #define CYCLE_SECONDS 5
#else
  #define CYCLE_SECONDS 60
#endif

#define SENSOR_PIN 34
#define NODE_ID    1

#define LORA_M0    21
#define LORA_M1    19
#define LORA_AUX   18

// Onboard LED: ON while transmitting, so you can confirm in the field that
// the node is alive. Set USE_LED to 0 for the final installation.
#define USE_LED    1
#define LED_PIN    2

#define ADC_SAMPLES     8
#define AUX_TIMEOUT_MS  2000

// Resets on power loss or reflash (no deep sleep, so no RTC memory needed).
// During the distance steps keep the node powered while moving it, so the
// sequence stays continuous (the bridge handles resets, but it is cleaner).
static uint32_t counter = 1;
static uint32_t nextTx = 0;   // millis() timestamp of the next transmission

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

  pinMode(LORA_AUX, INPUT_PULLUP);
  pinMode(LORA_M0, OUTPUT);
  pinMode(LORA_M1, OUTPUT);

#if USE_LED
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
#endif

  // Normal mode (M0=0, M1=0), kept for the whole run
  digitalWrite(LORA_M0, LOW);
  digitalWrite(LORA_M1, LOW);
  delay(50);
  waitAux();
  delay(10);

  Serial2.begin(9600, SERIAL_8N1, 16, 17);

  nextTx = millis();   // first packet right away
}

void loop() {
  // Signed difference keeps the schedule correct when millis() wraps around.
  if ((int32_t)(millis() - nextTx) < 0) return;

  // Fixed schedule: the cycle does not drift with the awake time.
  nextTx += (uint32_t)CYCLE_SECONDS * 1000UL;

#if USE_LED
  digitalWrite(LED_PIN, HIGH);
#endif

  int reading = readSensor();

  Serial2.printf("%d,%u,%d\n", NODE_ID, counter, reading);
  Serial2.flush();
  delay(20);
  waitAux();   // if AUX is not wired, use delay(1500) instead

#if USE_LED
  digitalWrite(LED_PIN, LOW);
#endif

  // Last seq sent is what you note at the end of each test point.
  Serial.printf("TX: %d,%u,%d (cycle %ds)\n", NODE_ID, counter, reading, CYCLE_SECONDS);

  counter++;
}