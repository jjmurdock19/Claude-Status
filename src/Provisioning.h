#pragma once

#include <Arduino.h>

namespace Provisioning {

// Starts BLE Wi-Fi provisioning via the "ESP BLE Provisioning" app, or
// reconnects immediately using stored credentials if already provisioned.
// forceReset erases any previously stored Wi-Fi credentials first (used to
// let the user re-run setup later without reflashing).
void begin(bool forceReset);

bool isConnected();

}  // namespace Provisioning
