#include "console.h"
#include "player.h"

static void handleChar(QueueHandle_t q, char c) {
  switch (c) {
    case 'n': playerSend(q, PlayerCmdType::Next);       break;
    case 'p': playerSend(q, PlayerCmdType::Prev);       break;
    case 's': playerSend(q, PlayerCmdType::Pause);      break;
    case 'r': playerSend(q, PlayerCmdType::Resume);     break;
    case '+': playerSend(q, PlayerCmdType::VolumeUp);   break;
    case '-': playerSend(q, PlayerCmdType::VolumeDown); break;
    case '1': case '2': case '3': case '4': case '5':
    case '6': case '7': case '8': case '9':
      playerSend(q, PlayerCmdType::PlayTrack, c - '0');
      break;
    default: break;  // ignore newlines and unknown keys
  }
}

void consoleTask(void* pvParameters) {
  const ConsoleTaskArgs& a = *static_cast<ConsoleTaskArgs*>(pvParameters);

  for (;;) {
    while (Serial.available()) {
      handleChar(a.playerQueue, (char)Serial.read());
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}
