/*
  ESP32-S3 SuperMini + DFPlayer Mini (MP3-TF-16P V3.0)
  Library: DFRobotDFPlayerMini

  Wiring:
    ESP32 TX (GPIO43) -> 1k resistor -> DFPlayer RX
    ESP32 RX (GPIO44) <- DFPlayer TX
    ESP32 5V          -> DFPlayer VCC
    ESP32 GND         -> DFPlayer GND
    Speaker (8 ohm)   -> DFPlayer SPK1 and SPK2

  SD card (FAT32): /MP3/0001.mp3 ... /MP3/NNNN.mp3

  Serial commands (115200 baud):
    n = next, p = previous, s = pause, r = resume,
    + = volume up, - = volume down, 1..9 = play /MP3/000N.mp3

  FreeRTOS tasks:
    player  (core 1) - owns the DFPlayer: runs commands from its queue, polls module events
    console (core 0) - reads Serial and posts commands to the player queue
*/

#include <Arduino.h>
#include "config.h"
#include "player.h"
#include "console.h"

// ---------- Hardware ----------
HardwareSerial dfSerial(1);
DFRobotDFPlayerMini dfPlayer;

// ---------- Queues ----------
QueueHandle_t playerQueue = nullptr;

// ---------- State ----------
PlayerState playerState = {
  .volume = DEFAULT_VOLUME,
  .currentTrack = 1,
  .trackCount = FALLBACK_TRACK_COUNT,
  .lastPlayMs = 0,
};

// ---------- Task handles & arguments (must outlive the tasks) ----------
TaskHandle_t playerTaskHandle = nullptr;
TaskHandle_t consoleTaskHandle = nullptr;

PlayerTaskArgs playerArgs = { nullptr, &dfSerial, &dfPlayer, &playerState };
ConsoleTaskArgs consoleArgs = { nullptr };

static void halt(const __FlashStringHelper* msg) {
  Serial.println(msg);
  for (;;) delay(1000);
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println();

  // Queues
  playerQueue = xQueueCreate(PLAYER_QUEUE_LEN, sizeof(PlayerCmd));
  if (!playerQueue) halt(F("Failed to create player queue!"));

  playerArgs.cmdQueue = playerQueue;
  consoleArgs.playerQueue = playerQueue;

  // Tasks
  if (
    xTaskCreatePinnedToCore(playerTask,
                            "player",
                            PLAYER_TASK_STACK,
                            &playerArgs,
                            PLAYER_TASK_PRIORITY,
                            &playerTaskHandle,
                            PLAYER_TASK_CORE)
    != pdPASS) {
    halt(F("Failed to start player task!"));
  }

  if (
    xTaskCreatePinnedToCore(consoleTask,
                            "console",
                            CONSOLE_TASK_STACK,
                            &consoleArgs,
                            CONSOLE_TASK_PRIORITY,
                            &consoleTaskHandle,
                            CONSOLE_TASK_CORE)
    != pdPASS) {
    halt(F("Failed to start console task!"));
  }
}

void loop() {
  // All work happens in FreeRTOS tasks; remove the Arduino loop task.
  vTaskDelete(NULL);
}
