#include <ArduinoJson.h>
#include <ArduinoJson.hpp>
#include <math.h>

JsonDocument doc;

/*_____________________________________________________ADAPTIVE_SPEED_______________________________________________________
  Instead of fixed thresholds, we keep a running estimate of the sender's "dit" length (ditMs).
  Standard Morse timing, in dit units:
     dit = 1, dah = 3, gap inside a letter = 1, gap between letters = 3, gap between words = 7

  Press lengths are buffered and classified as a group:
   - If the letter has clearly long AND short presses (longest >= 2.5x shortest), split them
     halfway between shortest and longest. This works at ANY speed, so a new sender is
     picked up within a letter or two.
   - Otherwise (all presses about the same, e.g. "S" or "O"), compare against 2x ditMs.
  The letter in progress is re-checked after every press (localDitMs), so the "end of letter"
  gap follows a speed change right away. ditMs is updated once each letter is finished.
  After a long idle period (new kid at the key), the estimate resets to the default.
____________________________________________________________________________________________________________________________*/

const float DEFAULT_DIT_MS   = 150.0;  // starting guess (8 WPM, a typical beginner)
const float MIN_DIT_MS       = 35.0;   // ~34 WPM, fastest we will track
const float MAX_DIT_MS       = 450.0;  // ~3 WPM, slowest we will track
const float ADAPT_RATE       = 0.25;   // 0..1, how quickly the estimate follows a new speed
const float MIXED_RATIO      = 2.5;    // longest/shortest press ratio that means "letter has dits AND dahs"
const float MAX_GAP_STRETCH  = 3.5;    // a slow "thinker" can stretch the end-of-letter gap up to this many dits
const unsigned long IDLE_RESET_MS = 15000; // idle this long -> forget the speed (next sender)
const int MAX_ELEMENTS       = 10;     // longest Morse character we buffer

float ditMs = DEFAULT_DIT_MS;          // learned dit length, in ms
float localDitMs = DEFAULT_DIT_MS;     // dit length suggested by the letter in progress
float elementGapMs = DEFAULT_DIT_MS;   // running average of the gap between presses inside a letter

unsigned long pressStart = 0;
unsigned long releaseStart = 0;
bool letterPending = false;            // presses waiting to be decoded into a letter
bool wordPending = false;              // letters waiting for a word break

unsigned long elements[MAX_ELEMENTS];  // press durations of the current letter
int elementCount = 0;

// PARIS standard: words per minute = 1200 / dit length in ms
int currentWpm() {
  return (int)(1200.0 / ditMs + 0.5);
}

float clampDit(float v) {
  if (v < MIN_DIT_MS) return MIN_DIT_MS;
  if (v > MAX_DIT_MS) return MAX_DIT_MS;
  return v;
}

// Gap that ends a letter: 2 dits (halfway between the 1-dit and 3-dit gaps),
// stretched for senders who pause a long time between presses
float letterGapMs() {
  return fmaxf(2.0 * localDitMs, fminf(2.0 * elementGapMs, MAX_GAP_STRETCH * localDitMs));
}

// Gap that ends a word (~5 dits, halfway between the 3-dit and 7-dit gaps)
float wordGapMs() {
  return letterGapMs() * 2.5;
}

void resetSpeed() {
  ditMs = DEFAULT_DIT_MS;
  localDitMs = DEFAULT_DIT_MS;
  elementGapMs = DEFAULT_DIT_MS;
  Serial.println("\r\n[speed reset]");
  sendSpeed(0);   // 0 = no speed yet, the page shows "--"
}

// Classify the buffered presses into dits/dahs and return the code (e.g. ".-").
// Always updates localDitMs; when learn is true also updates the long-term ditMs.
String classifyLetter(bool learn) {
  unsigned long shortest = elements[0], longest = elements[0];
  for (int i = 1; i < elementCount; i++) {
    if (elements[i] < shortest) shortest = elements[i];
    if (elements[i] > longest) longest = elements[i];
  }

  float threshold;
  if ((float)longest >= MIXED_RATIO * (float)shortest) {
    // Letter contains both: split halfway (geometrically) between short and long
    threshold = sqrtf((float)shortest * (float)longest);
  } else {
    // All presses alike: use the learned speed (dah is 3 dits, so split at 2)
    threshold = 2.0 * ditMs;
  }

  String code = "";
  float totalMs = 0;
  int totalUnits = 0;
  for (int i = 0; i < elementCount; i++) {
    float d = (float)elements[i];
    int units = (d < threshold) ? 1 : 3;     // dit = 1 unit, dah = 3 units
    code += (units == 1) ? "." : "-";
    totalMs += d;
    totalUnits += units;
    if (learn) {
      ditMs = clampDit(ditMs + ADAPT_RATE * (d / units - ditMs));
    }
  }
  localDitMs = clampDit(totalMs / totalUnits);
  return code;
}

/*_____________________________________________________MORSE_FUNCTIONS______________________________________________________*/

// Key Pressed Down
void startButtonPress() {
  unsigned long now = millis();
  if (letterPending) {
    // Gap inside a letter: learn how long this sender pauses between presses
    elementGapMs = clampDit(elementGapMs + ADAPT_RATE * ((float)(now - releaseStart) - elementGapMs));
  } else if (!wordPending && releaseStart != 0 && now - releaseStart > IDLE_RESET_MS) {
    // Nobody has keyed for a while - probably a new sender
    resetSpeed();
  }
  pressStart = now;
  buttonPressed = true;
}

// Key Up - record how long it was held and re-check the letter in progress
void endButtonPress() {
  unsigned long now = millis();
  if (elementCount < MAX_ELEMENTS) {
    elements[elementCount++] = now - pressStart;
    classifyLetter(false);
  }
  letterPending = true;
  buttonPressed = false;
  releaseStart = now;
}

void checkNewLetter() {
  if (buttonPressed || !letterPending) return;
  if ((float)(millis() - releaseStart) <= letterGapMs()) return;

  cBuffer = classifyLetter(true);
  elementCount = 0;
  localDitMs = ditMs;
  letterPending = false;

  // Determine Character
  const char* c = doc[cBuffer];
  String letter = String(c);
  letter.toUpperCase();

  Serial.print(cBuffer);
  Serial.print("|");
  cBuffer = "";

  // If we have a real letter, then broadcast it over websockets
  if (letter != "") {
    sendBroadcast(letter);
  }
  // Send the updated speed estimate to the web page
  sendSpeed(currentWpm());
  // Add letter to the word buffer
  wBuffer += letter;
  wordPending = true;
}

void checkNewWord() {
  if (buttonPressed || letterPending || !wordPending) return;
  if ((float)(millis() - releaseStart) <= wordGapMs()) return;

  wordPending = false;
  Serial.println("");
  Serial.print(wBuffer);
  Serial.print("   (~");
  Serial.print(currentWpm());
  Serial.println(" WPM)");
  wBuffer = "";
}

void handleKey() {
  // Debouncing
  if (millis() - lastTimeKeyStateChanged > debounceDuration) {
    // Read Key State
    byte keyState = digitalRead(CW_KEY);
    // If Keystate changed
    if (keyState != lastKeyState) {
      // Note the time last keystate changed since we are past the debounce threshold
      lastTimeKeyStateChanged = millis();
      // Set lastKeyState
      lastKeyState = keyState;
      // If Key is pressed (brought to ground aka Low)
      if (keyState == LOW) {
        if (buttonPressed == false) {
          startButtonPress();
        }
        digitalWrite(LED_BUILTIN, HIGH);
        digitalWrite(CW_TONE, HIGH);
      } else {
        if (buttonPressed == true) {
          endButtonPress();
        }
        digitalWrite(LED_BUILTIN, LOW);
        digitalWrite(CW_TONE, LOW);
      }
    }
  }
}
