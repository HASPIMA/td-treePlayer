#pragma once
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

// Audio-reactive LED task: samples the DFPlayer's analog output on AUDIO_PIN,
// extracts overall level and bass energy, and renders a VU bar on the strip
// that flashes and shifts hue on every detected beat.
//
// The player posts playback events to the task's queue so the analysis can
// react to discontinuities it can't hear reliably: it resets its automatic
// gain on play/volume changes (and skips the DFPlayer's start-up pop), and
// blanks the strip while paused.

enum class LedsEvent : uint8_t {
  Playing,        // a track started or playback resumed
  Paused,
  VolumeChanged,
};

// Must outlive the task (define it globally).
struct LedsTaskArgs {
  Adafruit_NeoPixel* strip;
  QueueHandle_t eventQueue;
};

// FreeRTOS task entry. pvParameters must point to a LedsTaskArgs.
void ledsTask(void* pvParameters);

// Posts an event to the LED queue without blocking. Returns false if it was full.
bool ledsSend(QueueHandle_t queue, LedsEvent ev);
