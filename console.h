#pragma once
#include <Arduino.h>

// Serial console task: reads single-character commands from USB Serial and
// forwards them to the player queue.
//   n = next, p = previous, s = pause, r = resume,
//   + = volume up, - = volume down, 1..9 = play /MP3/000N.mp3

// Must outlive the task (define it globally).
struct ConsoleTaskArgs {
  QueueHandle_t playerQueue;
};

// FreeRTOS task entry. pvParameters must point to a ConsoleTaskArgs.
void consoleTask(void* pvParameters);
