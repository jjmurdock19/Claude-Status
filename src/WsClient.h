#pragma once

#include <Arduino.h>
#include <IPAddress.h>

namespace WsClient {

void begin();

// Point the client at a daemon. Safe to call repeatedly with the same
// ip/port - only re-initiates a connection when the target actually changes.
void connectTo(IPAddress ip, uint16_t port);

// Call every loop() iteration; pumps the WebSocket connection and applies
// any received messages to g_state.
void loop();

bool isConnected();

}  // namespace WsClient
