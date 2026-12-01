#include "player.h"
#include "config.h"
#include "leds.h"

// ---------- Helpers ----------
static void playTrack(PlayerTaskArgs& a, int n) {
  PlayerState& s = *a.state;
  if (n > s.trackCount) n = 1;
  if (n < 1)            n = s.trackCount;

  s.currentTrack = n;
  s.lastPlayMs = millis();
  a.dfPlayer->playMp3Folder(n);   // plays /MP3/NNNN.mp3
  ledsSend(a.ledsQueue, LedsEvent::Playing);
  Serial.printf("Playing /MP3/%04d.mp3 (%d/%d)\n", n, n, s.trackCount);
}

static void setVolume(PlayerTaskArgs& a, int v) {
  a.state->volume = constrain(v, 0, 30);
  a.dfPlayer->volume(a.state->volume);
  ledsSend(a.ledsQueue, LedsEvent::VolumeChanged);
  Serial.printf("Volume: %d\n", a.state->volume);
}

// Many MP3-TF-16P clones don't answer this query (-1), so fall back to a constant.
static void detectTrackCount(PlayerTaskArgs& a) {
  int count = -1;
  for (int i = 0; i < 3 && count < 1; i++) {
    count = a.dfPlayer->readFileCounts();
    if (count < 1) vTaskDelay(pdMS_TO_TICKS(500));
  }
  if (count < 1) {
    a.state->trackCount = FALLBACK_TRACK_COUNT;
    Serial.printf("File count not supported by this module, assuming %d.\n", a.state->trackCount);
  } else {
    a.state->trackCount = count;
    Serial.printf("Files on SD: %d\n", a.state->trackCount);
  }
}

static void initPlayer(PlayerTaskArgs& a) {
  // Called from the task so the UART interrupt lands on the player's core.
  a.serial->begin(DF_BAUD, SERIAL_8N1, DF_RX_PIN, DF_TX_PIN);

  Serial.println(F("Initializing DFPlayer..."));
  while (!a.dfPlayer->begin(*a.serial, true, true)) {
    Serial.println(F("DFPlayer init failed. Check wiring, 5V power and SD card (FAT32). Retrying..."));
    vTaskDelay(pdMS_TO_TICKS(2000));
  }
  Serial.println(F("DFPlayer online."));

  a.dfPlayer->setTimeOut(500);
  a.dfPlayer->outputDevice(DFPLAYER_DEVICE_SD);
  vTaskDelay(pdMS_TO_TICKS(1000));   // let the module settle after selecting the SD card
  a.dfPlayer->volume(a.state->volume);
  a.dfPlayer->EQ(DFPLAYER_EQ_NORMAL);

  detectTrackCount(a);
}

static void handleCommand(PlayerTaskArgs& a, const PlayerCmd& cmd) {
  PlayerState& s = *a.state;
  switch (cmd.type) {
    case PlayerCmdType::Next:       playTrack(a, s.currentTrack + 1);    break;
    case PlayerCmdType::Prev:       playTrack(a, s.currentTrack - 1);    break;
    case PlayerCmdType::Pause:
      a.dfPlayer->pause();
      ledsSend(a.ledsQueue, LedsEvent::Paused);
      break;
    case PlayerCmdType::Resume:
      a.dfPlayer->start();
      ledsSend(a.ledsQueue, LedsEvent::Playing);
      break;
    case PlayerCmdType::VolumeUp:   setVolume(a, s.volume + VOLUME_STEP); break;
    case PlayerCmdType::VolumeDown: setVolume(a, s.volume - VOLUME_STEP); break;
    case PlayerCmdType::PlayTrack:  playTrack(a, cmd.arg);               break;
  }
}

static void handleEvent(PlayerTaskArgs& a, uint8_t type, int value) {
  switch (type) {
    case TimeOut:              Serial.println(F("Time out!"));      break;
    case WrongStack:           Serial.println(F("Stack wrong!"));   break;
    case DFPlayerCardInserted: Serial.println(F("Card inserted.")); break;
    case DFPlayerCardRemoved:  Serial.println(F("Card removed."));  break;
    case DFPlayerCardOnline:   Serial.println(F("Card online."));   break;
    case DFPlayerPlayFinished:
      Serial.printf("Track %d finished.\n", value);
      // Some modules send this event twice; ignore repeats within 1 s
      if (millis() - a.state->lastPlayMs > 1000) playTrack(a, a.state->currentTrack + 1);
      break;
    case DFPlayerError:
      Serial.print(F("DFPlayerError: "));
      switch (value) {
        case Busy:             Serial.println(F("Card not found"));          break;
        case Sleeping:         Serial.println(F("Sleeping"));                break;
        case SerialWrongStack: Serial.println(F("Wrong stack"));             break;
        case CheckSumNotMatch: Serial.println(F("Checksum mismatch"));       break;
        case FileIndexOut:     Serial.println(F("File index out of range")); break;
        case FileMismatch:     Serial.println(F("File not found"));          break;
        case Advertise:        Serial.println(F("In advertise mode"));       break;
        default:               Serial.println(value);                        break;
      }
      break;
    default: break;
  }
}

// ---------- Task ----------
void playerTask(void* pvParameters) {
  PlayerTaskArgs& a = *static_cast<PlayerTaskArgs*>(pvParameters);

  initPlayer(a);
  playTrack(a, 1);

  PlayerCmd cmd;
  for (;;) {
    // Block for commands, but wake periodically to poll DFPlayer events.
    if (xQueueReceive(a.cmdQueue, &cmd, pdMS_TO_TICKS(20)) == pdTRUE) {
      handleCommand(a, cmd);
    }
    if (a.dfPlayer->available()) {
      handleEvent(a, a.dfPlayer->readType(), a.dfPlayer->read());
    }
  }
}

bool playerSend(QueueHandle_t queue, PlayerCmdType type, int16_t arg, TickType_t wait) {
  if (!queue) return false;
  PlayerCmd cmd{type, arg};
  return xQueueSend(queue, &cmd, wait) == pdTRUE;
}
