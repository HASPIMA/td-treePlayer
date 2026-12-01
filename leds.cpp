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

// ---------- Visualizer state (owned by the LED task) ----------
struct Visualizer {
  float noise = -1;           // noise floors (RMS counts), -1 = not measured yet
  float bassNoise = -1;
  float agc = 0;
  float bassAvg = 0;
  float smooth = 0;
  float flash = 0;
  uint16_t baseHue = 0;
  uint32_t lastBeat = 0;

  bool paused = false;
  uint32_t settleUntil = 0;   // audio is ignored until millis() reaches this

  // Forget the old loudness so a quieter source is visible right away.
  void resetGain() {
    agc = 0;
    bassAvg = 0;
  }
};

static void handleEvent(Visualizer& vz, LedsEvent ev) {
  switch (ev) {
    case LedsEvent::Playing:
      vz.paused = false;
      vz.resetGain();
      vz.settleUntil = millis() + SETTLE_MS;   // skip the start-up pop
      break;
    case LedsEvent::Paused:
      vz.paused = true;
      break;
    case LedsEvent::VolumeChanged:
      vz.resetGain();
      break;
  }
}

// Minimum follower: drops quickly to quiet frames (gaps between notes, pauses)
// and creeps up slowly, so it settles on the noise floor.
static void trackFloor(float& floor, float x) {
  if (floor < 0)      floor = x;
  else if (x < floor) floor += (x - floor) * 0.2f;
  else                floor += (x - floor) * FLOOR_RISE;
}

// RMS left after removing uncorrelated noise of RMS `noise`.
static float aboveNoise(float x, float noise) {
  float d = x * x - noise * noise;
  return d > 0 ? sqrtf(d) : 0;
}

// ---------- LED rendering ----------
static void updateLeds(Adafruit_NeoPixel& strip, Visualizer& vz, float level, float bass) {
  trackFloor(vz.noise, level);
  trackFloor(vz.bassNoise, bass);

  level = aboveNoise(level, vz.noise * NOISE_MARGIN);
  bass  = aboveNoise(bass,  vz.bassNoise * NOISE_MARGIN);

  // While paused or settling, render silence so the bar fades out instead of
  // the AGC latching onto a pop.
  if (vz.paused || (int32_t)(millis() - vz.settleUntil) < 0) {
    level = 0;
    bass = 0;
  }

  // Automatic gain: follows the loudest recent level, decays slowly
  vz.agc = max(level, vz.agc * AGC_DECAY);
  vz.agc = max(vz.agc, vz.noise * AGC_FLOOR_SNR);

  float norm = vz.agc > 0 ? constrain(level / vz.agc, 0.0f, 1.0f) : 0;

  // Fast attack, slow release
  if (norm > vz.smooth) vz.smooth += (norm - vz.smooth) * 0.6f;
  else                  vz.smooth += (norm - vz.smooth) * 0.12f;

  // Beat detection on bass energy
  vz.bassAvg += (bass - vz.bassAvg) * 0.06f;
  bool beat = (bass > vz.bassAvg * BEAT_RATIO) && (bass > vz.bassNoise * BEAT_MIN_SNR) &&
              (millis() - vz.lastBeat > BEAT_HOLDOFF_MS);
  if (beat) {
    vz.lastBeat = millis();
    vz.flash = 1.0f;
    vz.baseHue += 6000;                // shift colors on every beat
  }
  vz.flash *= 0.85f;

  int lit = (int)(vz.smooth * NUM_LEDS + 0.5f);
  uint8_t v = (uint8_t)min(255.0f, 110.0f + vz.flash * 145.0f);

  for (int i = 0; i < NUM_LEDS; i++) {
    if (i < lit) {
      uint16_t hue = vz.baseHue + i * (uint16_t)(20000 / NUM_LEDS);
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
    Serial.printf("level=%.1f bass=%.1f noise=%.1f/%.1f agc=%.1f norm=%.2f paused=%d\n",
                  level, bass, vz.noise, vz.bassNoise, vz.agc, norm, vz.paused);
  }
#endif
}

// ---------- Task ----------
void ledsTask(void* pvParameters) {
  const LedsTaskArgs& a = *static_cast<LedsTaskArgs*>(pvParameters);
  Adafruit_NeoPixel& strip = *a.strip;
  Visualizer vz;

  strip.begin();
  strip.setBrightness(LED_BRIGHTNESS);
  strip.clear();
  strip.show();

  analogReadResolution(12);
  analogSetPinAttenuation(AUDIO_PIN, ADC_11db);

  for (;;) {
    LedsEvent ev;
    while (a.eventQueue && xQueueReceive(a.eventQueue, &ev, 0) == pdTRUE) {
      handleEvent(vz, ev);
    }

    float level, bass;
    analyzeAudio(level, bass);
    updateLeds(strip, vz, level, bass);
    // Sampling busy-waits, so block for a tick to let the console and the
    // idle task (task watchdog) run on this core.
    vTaskDelay(1);
  }
}

bool ledsSend(QueueHandle_t queue, LedsEvent ev) {
  if (!queue) return false;
  return xQueueSend(queue, &ev, 0) == pdTRUE;
}
