#pragma once

#include <Arduino.h>
#include <IPAddress.h>

namespace Discovery {

// Starts listening for the daemon's UDP discovery beacon.
void begin();

// Non-blocking. Returns true and fills daemonIp/daemonPort if a beacon
// packet was received since the last call.
bool poll(IPAddress &daemonIp, uint16_t &daemonPort);

}  // namespace Discovery
