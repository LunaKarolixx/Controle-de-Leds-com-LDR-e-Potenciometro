#include <Arduino.h>

// ---- Pinos ----
const int PIN_POT  = 32;   // pot1:SIG
const int PIN_LDR  = 34;   // pot2:SIG
const int PIN_BTN  = 26;   // pushbutton -> GND
const int PIN_LED1 = 19;   // LED1 (PWM via analogWrite)
const int PIN_LED2 = 18;   // LED2 (pisca)

// ---- ADC ----
const int ADC_MAX = 4095;
const int SAMPLES = 8;  // média simples para reduzir ruído

// ---- Pisca LED2 ----
const uint16_t BLINK_MIN_MS = 100;
const uint16_t BLINK_MAX_MS = 1000;
unsigned long nextToggleMs = 0;
bool led2State = false;

// ---- Botão ----
bool btnLastRead = HIGH, btnStable = HIGH;
unsigned long lastDebounce = 0;
const unsigned long DEBOUNCE_MS = 60;  // controle de vezes que o botão foi pressionado.

// ---- Modos ----
enum Modo { MANUAL = 0, AUTOMATICO = 1 };
Modo modo = MANUAL;

// ---------- funções auxiliares ----------
int analogReadAvg(int pin) {
  long acc = 0;
  for (int i = 0; i < SAMPLES; i++) { acc += analogRead(pin); delayMicroseconds(200); }
  return (int)(acc / SAMPLES);
}
float norm01(int raw) {  // 0.0... 1.0
  float n = (float)raw / (float)ADC_MAX;
  if (n < 0) n = 0; if (n > 1) n = 1;
  return n;
}
void handleButtonMode() {
  bool reading = digitalRead(PIN_BTN);
  if (reading != btnLastRead) { lastDebounce = millis(); btnLastRead = reading; }
  if (millis() - lastDebounce > DEBOUNCE_MS) {
    if (reading != btnStable) {
      btnStable = reading;
      if (btnStable == LOW) { 
        modo = (modo == MANUAL) ? AUTOMATICO : MANUAL;
        Serial.println(modo == MANUAL ? ">> Modo: MANUAL (POT GPIO32)"
                                      : ">> Modo: AUTOMATICO (LDR GPIO34)");
      }
    }
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(PIN_LED1, OUTPUT);
  pinMode(PIN_LED2, OUTPUT);
  digitalWrite(PIN_LED1, LOW);
  digitalWrite(PIN_LED2, LOW);

  pinMode(PIN_BTN, INPUT_PULLUP);

  Serial.println("Vamos começar: MODO MANUAL");
}

void loop() {
  handleButtonMode();

  int raw = (modo == MANUAL) ? analogReadAvg(PIN_POT)
                             : analogReadAvg(PIN_LDR);
  float n = norm01(raw);  // converte para valor normalizado 0...1

  // ---- LED1 (PWM 0..255) ----
  // mapeia raw(0..ADC_MAX) -> duty8(0..255) com arredondamento inteiro
  int duty8 = (int)(( (long)raw * 255 + (ADC_MAX/2) ) / ADC_MAX);
  duty8 = constrain(duty8, 0, 255);
  analogWrite(PIN_LED1, duty8);

  // ---- LED2: período mapeado diretamente de raw (raw baixo -> lento, raw alto -> rápido) ----
  // usamos unsigned long para segurança com millis()
  unsigned long periodMs = (unsigned long) map(raw, 0, ADC_MAX, BLINK_MAX_MS, BLINK_MIN_MS);
  if (periodMs < BLINK_MIN_MS) periodMs = BLINK_MIN_MS;
  if (periodMs > BLINK_MAX_MS) periodMs = BLINK_MAX_MS;

  unsigned long now = millis();
  if (now >= nextToggleMs) {
    led2State = !led2State;
    digitalWrite(PIN_LED2, led2State ? HIGH : LOW);
    nextToggleMs = now + periodMs / 2; 
  }

  // --- Monitor ---
  static unsigned long lastPrint = 0;
  if (now - lastPrint > 250) {
    lastPrint = now;
    Serial.printf("%s RAW=%4d n=%.3f PWM8=%3d Blink=%4lu ms\n",
                  (modo==MANUAL? "[MANUAL]":"[AUTO]  "),
                  raw, n, duty8, periodMs);
  }
}
