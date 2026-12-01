#pragma once
#include <Arduino.h>
#include <HardwareSerial.h>
#include <DFRobotDFPlayerMini.h>

// The DFPlayer is owned by a single FreeRTOS task. Other tasks never touch the
// module directly; they post commands to its queue with playerSend().

enum class PlayerCmdType : uint8_t {
  Next,
  Prev,
  Pause,
  Resume,
  VolumeUp,
  VolumeDown,
  PlayTrack,   // arg = track number (/MP3/NNNN.mp3)
};

struct PlayerCmd {
  PlayerCmdType type;
  int16_t arg;
};

// Playback state. Written only by the player task.
struct PlayerState {
  int volume;
  int currentTrack;
  int trackCount;
  uint32_t lastPlayMs;
};

// Everything the player task needs; must outlive the task (must be defined globally).
struct PlayerTaskArgs {
  QueueHandle_t cmdQueue;
  HardwareSerial* serial;
  DFRobotDFPlayerMini* dfPlayer;
  PlayerState* state;
  QueueHandle_t ledsQueue;   // playback events for the LED task (may be nullptr)
};

// FreeRTOS task entry. pvParameters must point to a PlayerTaskArgs.
void playerTask(void* pvParameters);

// Posts a command to the player queue. Returns false if it stayed full for `wait` ticks.
bool playerSend(QueueHandle_t queue, PlayerCmdType type, int16_t arg = 0, TickType_t wait = 0);
