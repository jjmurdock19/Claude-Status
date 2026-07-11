#pragma once

#include <Arduino.h>

enum class ClaudeState : uint8_t { IDLE, WORKING, PERMISSION };

struct UsageInfo {
  bool valid = false;
  float sessionPct = 0;
  float weeklyPct = 0;
  uint32_t sessionResetEpoch = 0;
  uint32_t weeklyResetEpoch = 0;
};

// Shared, single-writer-per-field state updated by WsClient and read by
// StatusDisplay every loop() iteration.
struct AppState {
  ClaudeState claudeState = ClaudeState::IDLE;
  String statusText;
  UsageInfo usage;
  bool wsConnected = false;
};

extern AppState g_state;
