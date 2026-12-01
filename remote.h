#pragma once
#include <Arduino.h>

// ESP-NOW receiver for the remote control (esp_remote). Packets follow
// remote_protocol.h; each valid one is translated to a PlayerCmd and posted to
// the player queue, exactly like a key press on the serial console.
//
// Reception runs in the Wi-Fi driver's task (core 0); there is no extra task.

// Starts Wi-Fi in station mode and ESP-NOW, and prints this board's MAC (the
// remote needs it in RECEIVER_MAC). Returns false if ESP-NOW failed to start.
bool remoteBegin(QueueHandle_t playerQueue);
