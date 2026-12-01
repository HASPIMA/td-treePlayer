#include "remote.h"
#include "player.h"
#include "remote_protocol.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

static QueueHandle_t s_playerQueue = nullptr;

// Only commands the player implements are accepted over the air.
static bool toPlayerCmd(uint8_t cmd, PlayerCmdType& out) {
  switch (cmd) {
    case REMOTE_CMD_NEXT:        out = PlayerCmdType::Next;       return true;
    case REMOTE_CMD_PREV:        out = PlayerCmdType::Prev;       return true;
    case REMOTE_CMD_PAUSE:       out = PlayerCmdType::Pause;      return true;
    case REMOTE_CMD_RESUME:      out = PlayerCmdType::Resume;     return true;
    case REMOTE_CMD_VOLUME_UP:   out = PlayerCmdType::VolumeUp;   return true;
    case REMOTE_CMD_VOLUME_DOWN: out = PlayerCmdType::VolumeDown; return true;
    case REMOTE_CMD_PLAY_TRACK:  out = PlayerCmdType::PlayTrack;  return true;
    default:                     return false;
  }
}

// Runs in the Wi-Fi task: keep it short and never block.
static void onReceive(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  if (len != sizeof(RemotePacket)) {
    Serial.printf("Remote: ignored %d-byte packet (expected %u)\n", len, (unsigned)sizeof(RemotePacket));
    return;
  }
  RemotePacket pkt;
  memcpy(&pkt, data, sizeof(pkt));

  PlayerCmdType type;
  if (!toPlayerCmd(pkt.cmd, type)) {
    Serial.printf("Remote: ignored unknown command %u (seq %u)\n", pkt.cmd, pkt.seq);
    return;
  }

  Serial.printf("Remote: command %u arg %d (seq %u)\n", pkt.cmd, pkt.arg, pkt.seq);
  if (!playerSend(s_playerQueue, type, pkt.arg)) {
    Serial.println(F("Remote: player queue full, command dropped"));
  }
}

bool remoteBegin(QueueHandle_t playerQueue) {
  s_playerQueue = playerQueue;

  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) {
    Serial.println(F("ESP-NOW init failed; the remote won't work."));
    return false;
  }
  if (esp_now_register_recv_cb(onReceive) != ESP_OK) {
    Serial.println(F("ESP-NOW receive callback failed; the remote won't work."));
    return false;
  }

  // WiFi.macAddress() can return zeros right after WiFi.mode(); ask the driver.
  uint8_t mac[6];
  esp_wifi_get_mac(WIFI_IF_STA, mac);
  Serial.printf("ESP-NOW ready. Tree player MAC (RECEIVER_MAC on the remote): %02X:%02X:%02X:%02X:%02X:%02X\n",
                mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  return true;
}
