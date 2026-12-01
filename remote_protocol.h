#pragma once
#include <stdint.h>

// ESP-NOW wire protocol between the remote (esp_remote) and the tree player.
//
// treePlayer is the source of truth: each command maps 1:1 to a PlayerCmdType
// in player.h, and nothing outside this list is accepted over the air. The
// remote keeps an identical copy of this file; change it here first, then copy
// it to esp_remote/remote_protocol.h.
//
// The numeric values are the wire format: never renumber, only append.

enum RemoteCmd : uint8_t {
  REMOTE_CMD_NONE        = 0,  // reserved, rejected by the receiver
  REMOTE_CMD_NEXT        = 1,  // PlayerCmdType::Next
  REMOTE_CMD_PREV        = 2,  // PlayerCmdType::Prev
  REMOTE_CMD_PAUSE       = 3,  // PlayerCmdType::Pause
  REMOTE_CMD_RESUME      = 4,  // PlayerCmdType::Resume
  REMOTE_CMD_VOLUME_UP   = 5,  // PlayerCmdType::VolumeUp
  REMOTE_CMD_VOLUME_DOWN = 6,  // PlayerCmdType::VolumeDown
  REMOTE_CMD_PLAY_TRACK  = 7,  // PlayerCmdType::PlayTrack, arg = track number (/MP3/NNNN.mp3)
};

typedef struct __attribute__((packed)) {
  uint8_t cmd;   // RemoteCmd
  uint8_t seq;   // sender's packet counter, wraps after 255
  int16_t arg;   // command argument (REMOTE_CMD_PLAY_TRACK), 0 otherwise
} RemotePacket;
