#include <Arduino.h>

// -------- Pins --------
static const uint8_t PIN_SIG = 2;   // TCRT S -> D2 (INT0)

// -------- Windowing --------
static const unsigned long WINDOW_MS = 2000; // 2s classification window

// -------- Glitch filter --------
static const unsigned long MIN_EDGE_SPACING_US = 3000; // 3ms; raise if chattery

// -------- Thresholds (tuned from your data) --------
static const uint16_t THR_SOME   = 2;   // 0-1 => NO_BREEZE
static const uint16_t THR_STRONG = 15;  // 15+ => STRONG_BREEZE

// -------- State confirmation --------
static const uint8_t CONFIRM_WINDOWS = 2; // require 2 consecutive windows to switch

enum BreezeState : uint8_t { NO_BREEZE=0, SOME_BREEZE=1, STRONG_BREEZE=2 };

volatile uint32_t g_edgeCount = 0;
volatile unsigned long g_lastEdgeUs = 0;

void isrOnChange() {
  const unsigned long nowUs = micros();
  if (nowUs - g_lastEdgeUs >= MIN_EDGE_SPACING_US) {
    g_edgeCount++;
    g_lastEdgeUs = nowUs;
  }
}

const char* stateName(BreezeState s) {
  switch (s) {
    case NO_BREEZE:     return "NO_BREEZE";
    case SOME_BREEZE:   return "SOME_BREEZE";
    case STRONG_BREEZE: return "STRONG_BREEZE";
    default:            return "?";
  }
}

BreezeState classifyEdges(uint32_t edges) {
  if (edges < THR_SOME)   return NO_BREEZE;
  if (edges < THR_STRONG) return SOME_BREEZE;
  return STRONG_BREEZE;
}

void setup() {
  Serial.begin(115200);
  delay(250);

  pinMode(PIN_SIG, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_SIG), isrOnChange, CHANGE);

  Serial.println();
  Serial.println(F("Breeze Detector v1 (TCRT5000 digital-only)"));
  Serial.println(F("Reports every 2s: raw pin, edges/2s, instant state, stable state"));
  Serial.print(F("THR_SOME=")); Serial.print(THR_SOME);
  Serial.print(F("  THR_STRONG=")); Serial.print(THR_STRONG);
  Serial.print(F("  CONFIRM_WINDOWS=")); Serial.println(CONFIRM_WINDOWS);
  Serial.println();
}

void loop() {
  static unsigned long lastMs = 0;

  // Stable-state tracker
  static BreezeState stableState = NO_BREEZE;
  static BreezeState candidateState = NO_BREEZE;
  static uint8_t candidateCount = 0;

  const unsigned long nowMs = millis();
  if (nowMs - lastMs < WINDOW_MS) return;
  lastMs = nowMs;

  noInterrupts();
  const uint32_t edges = g_edgeCount;
  g_edgeCount = 0;
  interrupts();

  const int raw = digitalRead(PIN_SIG);
  const BreezeState instant = classifyEdges(edges);

  // 2-window confirmation logic
  if (instant == stableState) {
    candidateState = stableState;
    candidateCount = 0;
  } else {
    if (instant == candidateState) {
      candidateCount++;
    } else {
      candidateState = instant;
      candidateCount = 1;
    }

    if (candidateCount >= CONFIRM_WINDOWS) {
      stableState = candidateState;
      candidateCount = 0;
    }
  }

  Serial.print(F("raw="));
  Serial.print(raw);
  Serial.print(F("  edges/2s="));
  Serial.print(edges);
  Serial.print(F("  instant="));
  Serial.print(stateName(instant));
  Serial.print(F("  stable="));
  Serial.println(stateName(stableState));
}

