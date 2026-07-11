#include "Provisioning.h"

#include "Config.h"

#if defined(ESP8266)

// ---- ESP8266: no Bluetooth, so provisioning is a WiFiManager captive portal ----
#include <ESP8266WiFi.h>
#include <WiFiManager.h>

namespace {
WiFiManager wm;
}  // namespace

void Provisioning::begin(bool forceReset) {
  if (forceReset) {
    Serial.println(F("[Prov] Erasing stored Wi-Fi credentials"));
    wm.resetSettings();
  }

  // Don't hang forever if nobody completes the portal - retry on next boot instead.
  wm.setConfigPortalTimeout(180);
  wm.setHostname(PROV_SERVICE_NAME);

  Serial.println(F("[Prov] If not already connected, join the Wi-Fi network:"));
  Serial.print(F("[Prov]   SSID: "));
  Serial.println(PROV_SERVICE_NAME);
  Serial.print(F("[Prov]   Password: "));
  Serial.println(PROV_POP);
  Serial.println(F("[Prov] then follow the captive portal to enter your home Wi-Fi."));

  bool connected = wm.autoConnect(PROV_SERVICE_NAME, PROV_POP);
  if (connected) {
    Serial.print(F("[WiFi] Connected, IP: "));
    Serial.println(WiFi.localIP());
  } else {
    Serial.println(F("[Prov] Portal timed out without a connection - will try again next boot"));
  }
}

bool Provisioning::isConnected() { return WiFi.status() == WL_CONNECTED; }

#else

// ---- ESP32: BLE provisioning via the "ESP BLE Provisioning" app ----
#include <WiFi.h>
#include <WiFiProv.h>

namespace {

// Fixed 128-bit UUID identifying this provisioning service to the app.
uint8_t kUuid[16] = {0xb4, 0xdf, 0x5a, 0x1c, 0x3f, 0x6b, 0xf4, 0xbf,
                      0xea, 0x4a, 0x82, 0x03, 0x04, 0x90, 0x1a, 0x02};

void onWiFiEvent(WiFiEvent_t event) {
  switch (event) {
    case ARDUINO_EVENT_PROV_START:
      Serial.println(F("[Prov] Waiting for the ESP BLE Provisioning app..."));
      break;
    case ARDUINO_EVENT_PROV_CRED_RECV:
      Serial.println(F("[Prov] Wi-Fi credentials received"));
      break;
    case ARDUINO_EVENT_PROV_CRED_FAIL:
      Serial.println(F("[Prov] Provisioning failed - check the Wi-Fi password/PIN and retry"));
      break;
    case ARDUINO_EVENT_PROV_CRED_SUCCESS:
      Serial.println(F("[Prov] Provisioning succeeded"));
      break;
    case ARDUINO_EVENT_PROV_END:
      Serial.println(F("[Prov] Provisioning session ended"));
      break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      Serial.print(F("[WiFi] Connected, IP: "));
      Serial.println(WiFi.localIP());
      break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      Serial.println(F("[WiFi] Disconnected"));
      break;
    default:
      break;
  }
}

}  // namespace

void Provisioning::begin(bool forceReset) {
  WiFi.onEvent(onWiFiEvent);

  WiFiProv.beginProvision(WIFI_PROV_SCHEME_BLE, WIFI_PROV_SCHEME_HANDLER_FREE_BLE,
                           WIFI_PROV_SECURITY_1, PROV_POP, PROV_SERVICE_NAME,
                           /*service_key=*/nullptr, kUuid, forceReset);

  WiFiProv.printQR(PROV_SERVICE_NAME, PROV_POP, "ble");
}

bool Provisioning::isConnected() { return WiFi.status() == WL_CONNECTED; }

#endif
