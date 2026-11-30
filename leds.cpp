#include "leds.h"
#include "config.h"

// ---------- Audio analysis ----------
static uint16_t samples[WINDOW];

// Captures one WINDOW at SAMPLE_US and returns the RMS of the whole signal and
// of its low-passed (bass) component, both in ADC counts.
static void analyzeAudio(float& level, float& bass) {
  // vTaskDelay() can't do 125 us, so pace the ADC with a short busy-wait.
  uint32_t next = micros();
  for (int i = 0; i < WINDOW; i++) {
    while ((int32_t)(micros() - next) < 0) { }
    samples[i] = analogRead(AUDIO_PIN);
    next += SAMPLE_US;
  }

  static float dc = 2048;
  static float lp = 0;
  float sumAll = 0, sumBass = 0;

  for (int i = 0; i < WINDOW; i++) {
    float s = samples[i];
    dc += (s - dc) * 0.0005f;          // slow DC (bias) tracker
    float x = s - dc;
    lp += BASS_ALPHA * (x - lp);       // bass component
    sumAll  += x * x;
    sumBass += lp * lp;
  }
  level = sqrtf(sumAll / WINDOW);
  bass  = sqrtf(sumBass / WINDOW);
}

// ---------- LED rendering ----------
static void updateLeds(Adafruit_NeoPixel& strip, float level, float bass) {
  static float agc = 100, bassAvg = 0, smooth = 0, flash = 0;
  static uint16_t baseHue = 0;
  static uint32_t lastBeat = 0;

  // Automatic gain: follows the loudest recent level, decays slowly
  agc = max(level, agc * 0.996f);
  if (agc < 40) agc = 40;

  float norm = constrain(level / agc, 0.0f, 1.0f);
  if (level < NOISE_GATE) norm = 0;

  // Fast attack, slow release
  if (norm > smooth) smooth += (norm - smooth) * 0.6f;
  else               smooth += (norm - smooth) * 0.12f;

  // Beat detection on bass energy
  bassAvg += (bass - bassAvg) * 0.06f;
  bool beat = (bass > bassAvg * BEAT_RATIO) && (bass > BEAT_MIN_BASS) &&
              (millis() - lastBeat > BEAT_HOLDOFF_MS);
  if (beat) {
    lastBeat = millis();
    flash = 1.0f;
    baseHue += 6000;                   // shift colors on every beat
  }
  flash *= 0.85f;

  int lit = (int)(smooth * NUM_LEDS + 0.5f);
  uint8_t v = (uint8_t)min(255.0f, 110.0f + flash * 145.0f);

  for (int i = 0; i < NUM_LEDS; i++) {
    if (i < lit) {
      uint16_t hue = baseHue + i * (uint16_t)(20000 / NUM_LEDS);
      strip.setPixelColor(i, strip.gamma32(strip.ColorHSV(hue, 255, v)));
    } else {
      strip.setPixelColor(i, 0);
    }
  }
  strip.show();

#if DEBUG_LEVELS
  static uint32_t lastPrint = 0;
  if (millis() - lastPrint > 100) {
    lastPrint = millis();
    Serial.printf("level=%.1f bass=%.1f agc=%.1f norm=%.2f\n", level, bass, agc, norm);
  }
#endif
}

// ---------- Task ----------
void ledsTask(void* pvParameters) {
  Adafruit_NeoPixel& strip = *static_cast<LedsTaskArgs*>(pvParameters)->strip;

  strip.begin();
  strip.setBrightness(LED_BRIGHTNESS);
  strip.clear();
  strip.show();

  analogReadResolution(12);
  analogSetPinAttenuation(AUDIO_PIN, ADC_11db);

  for (;;) {
    float level, bass;
    analyzeAudio(level, bass);
    updateLeds(strip, level, bass);
    // Sampling busy-waits, so block for a tick to let the console and the
    // idle task (task watchdog) run on this core.
    vTaskDelay(1);
  }
}
