#include "WsClient.h"

#include <ArduinoJson.h>
#include <WebSocketsClient.h>

#include "AppState.h"
#include "Config.h"

namespace {

WebSocketsClient ws;
bool connected = false;
bool began = false;
IPAddress currentIp;
uint16_t currentPort = 0;

void handleMessage(const uint8_t *payload, size_t length) {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, payload, length);
  if (err) {
    Serial.print(F("[WS] JSON parse error: "));
    Serial.println(err.c_str());
    return;
  }

  const char *type = doc["type"] | "";

  if (strcmp(type, "state") == 0) {
    const char *value = doc["value"] | "idle";
    if (strcmp(value, "working") == 0) {
      g_state.claudeState = ClaudeState::WORKING;
    } else if (strcmp(value, "permission") == 0) {
      g_state.claudeState = ClaudeState::PERMISSION;
    } else {
      g_state.claudeState = ClaudeState::IDLE;
    }
  } else if (strcmp(type, "status_text") == 0) {
    g_state.statusText = doc["value"] | "";
  } else if (strcmp(type, "usage") == 0) {
    g_state.usage.valid = true;
    g_state.usage.sessionPct = doc["session_pct"] | 0.0f;
    g_state.usage.weeklyPct = doc["weekly_pct"] | 0.0f;
    g_state.usage.sessionResetEpoch = doc["session_reset_epoch"] | 0UL;
    g_state.usage.weeklyResetEpoch = doc["weekly_reset_epoch"] | 0UL;
  }
}

void onWsEvent(WStype_t type, uint8_t *payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED:
      Serial.println(F("[WS] Connected to daemon"));
      connected = true;
      g_state.wsConnected = true;
      break;
    case WStype_DISCONNECTED:
      Serial.println(F("[WS] Disconnected from daemon"));
      connected = false;
      g_state.wsConnected = false;
      break;
    case WStype_TEXT:
      handleMessage(payload, length);
      break;
    default:
      break;
  }
}

}  // namespace

void WsClient::begin() { ws.onEvent(onWsEvent); }

void WsClient::connectTo(IPAddress ip, uint16_t port) {
  if (began && ip == currentIp && port == currentPort) {
    // Already targeting this daemon - let the library's own reconnect logic handle drops.
    return;
  }
  currentIp = ip;
  currentPort = port;
  ws.begin(ip.toString(), port, "/");
  ws.setReconnectInterval(WS_RECONNECT_MS);
  began = true;
}

void WsClient::loop() { ws.loop(); }

bool WsClient::isConnected() { return connected; }
