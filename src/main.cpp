#include <Arduino.h>
#if defined(ESP8266)
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif
#include <time.h>

#include "AppState.h"
#include "Config.h"
#include "Discovery.h"
#include "Provisioning.h"
#include "StatusDisplay.h"
#include "WsClient.h"

AppState g_state;

namespace {
bool wifiWasConnected = false;
}

void setup() {
  Serial.begin(115200);
  delay(200);

  pinMode(PIN_BOOT_BUTTON, INPUT_PULLUP);
  bool forceReprovision = (digitalRead(PIN_BOOT_BUTTON) == LOW);
  if (forceReprovision) {
    Serial.println(F("[Boot] BOOT button held - clearing Wi-Fi credentials, re-entering provisioning"));
  }

  StatusDisplay::begin();
  StatusDisplay::showMessage("Setup Mode", "See serial/app");
  Provisioning::begin(forceReprovision);
  WsClient::begin();
}

void loop() {
  bool wifiConnected = Provisioning::isConnected();

  if (wifiConnected && !wifiWasConnected) {
    Serial.println(F("[Main] Wi-Fi connected - syncing time and starting daemon discovery"));
    configTzTime(TIMEZONE, "pool.ntp.org", "time.nist.gov");
    Discovery::begin();
  }
  wifiWasConnected = wifiConnected;

  if (wifiConnected) {
    if (!WsClient::isConnected()) {
      IPAddress daemonIp;
      uint16_t daemonPort;
      if (Discovery::poll(daemonIp, daemonPort)) {
        Serial.print(F("[Main] Daemon beacon found at "));
        Serial.print(daemonIp);
        Serial.print(F(":"));
        Serial.println(daemonPort);
        WsClient::connectTo(daemonIp, daemonPort);
      }
    }
    WsClient::loop();
  }

  StatusDisplay::update();
}
