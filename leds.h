#pragma once
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

// Audio-reactive LED task: samples the DFPlayer's analog output on AUDIO_PIN,
// extracts overall level and bass energy, and renders a VU bar on the strip
// that flashes and shifts hue on every detected beat.
// It only reads the ADC and drives the strip, so it shares no state with the
// player task.

// Must outlive the task (define it globally).
struct LedsTaskArgs {
  Adafruit_NeoPixel* strip;
};

// FreeRTOS task entry. pvParameters must point to a LedsTaskArgs.
void ledsTask(void* pvParameters);
