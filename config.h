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
