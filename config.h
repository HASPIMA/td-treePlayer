#pragma once

// ---------- DFPlayer wiring ----------
#define DF_TX_PIN   43   // ESP32 TX -> DFPlayer RX (through 1k resistor)
#define DF_RX_PIN   44   // ESP32 RX <- DFPlayer TX
#define DF_BAUD     9600

// ---------- Playback defaults ----------
#define DEFAULT_VOLUME       15  // 0..30
#define VOLUME_STEP          2
#define FALLBACK_TRACK_COUNT 5   // used when the module can't report its file count

// ---------- FreeRTOS ----------
// The S3 is dual-core. The player owns the DFPlayer UART (its interrupt is
// installed on the core that calls begin()), so it gets core 1 to itself;
// the console only polls USB Serial and runs on core 0.
#define PLAYER_TASK_CORE      1
#define PLAYER_TASK_STACK     4096
#define PLAYER_TASK_PRIORITY  2
#define PLAYER_QUEUE_LEN      8

#define CONSOLE_TASK_CORE     0
#define CONSOLE_TASK_STACK    3072
#define CONSOLE_TASK_PRIORITY 1

// ---------- Audio-reactive LEDs ----------
// The DFPlayer can't report beats over serial, so its DAC_L output is sampled
// with the ADC (biased to ~1.65 V, see treePlayer.ino for the circuit).
#define AUDIO_PIN       7       // ADC1_CH6
#define LED_PIN         8       // WS2812B DIN (through 330 ohm)
#define NUM_LEDS        4
#define LED_BRIGHTNESS  80      // 0..255 (keep low when powering from USB)

#define SAMPLE_US       125     // 8 kHz sampling
#define WINDOW          128     // samples per analysis window (~16 ms)
#define BASS_ALPHA      0.11f   // one-pole low-pass, cutoff ~140 Hz
#define NOISE_GATE      12.0f   // RMS (ADC counts) below this = silence
#define BEAT_RATIO      1.4f    // bass must exceed its average by this factor
#define BEAT_MIN_BASS   25.0f   // absolute minimum bass RMS to count as a beat
#define BEAT_HOLDOFF_MS 180     // minimum time between beats
#define DEBUG_LEVELS    0       // 1 = print level/bass/agc to Serial for tuning

// Sampling busy-waits for ~16 ms per frame, so it lives on core 0 next to the
// (lightweight) console, leaving core 1 to the DFPlayer.
#define LEDS_TASK_CORE      0
#define LEDS_TASK_STACK     4096
#define LEDS_TASK_PRIORITY  1
