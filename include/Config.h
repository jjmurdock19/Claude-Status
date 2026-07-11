#pragma once

#include <Arduino.h>

// ---- I2C / LCD ----
#if defined(ESP8266)
constexpr int PIN_SDA = 4;   // D2 on the D1 Mini
constexpr int PIN_SCL = 5;   // D1 on the D1 Mini
#else
constexpr int PIN_SDA = 21;
constexpr int PIN_SCL = 22;
#endif

// DFRobot Gravity RGB LCD1602 ships with different backlight-controller
// addresses depending on hardware revision (V1.0/V1.1 -> 0x60, V2.0 -> 0x2D).
// Confirmed via prior use of this exact board: 0x2D.
constexpr uint8_t LCD_RGB_ADDR = 0x2D;

// ---- Wi-Fi provisioning ----
// ESP32: PIN entered in the ESP BLE Provisioning app.
// ESP8266: password of the temporary setup Wi-Fi network (WiFiManager), min 8 chars.
constexpr char PROV_POP[] = "claudestatus";
// ESP32: BLE service name. ESP8266: setup Wi-Fi network SSID + WiFiManager hostname.
constexpr char PROV_SERVICE_NAME[] = "PROV_CLAUDESTATUS";

// Hold the BOOT/FLASH button (GPIO0 - also labeled D3 on the D1 Mini) low
// while powering on to erase stored Wi-Fi credentials and re-enter
// provisioning mode.
constexpr int PIN_BOOT_BUTTON = 0;

// ---- Daemon discovery (UDP beacon broadcast by the PC daemon) ----
constexpr uint16_t DISCOVERY_UDP_PORT = 42424;
constexpr char DISCOVERY_BEACON_PREFIX[] = "CLAUDESTATUS:";

// ---- Local time (for "resets at HH:MM" display) ----
// POSIX TZ string for your local timezone - default below is US Eastern.
// Look yours up at https://github.com/nayarsystems/posix_tz_db
constexpr char TIMEZONE[] = "EST5EDT,M3.2.0,M11.1.0";

// ---- Timing ----
constexpr unsigned long SCREEN_FLIP_MS = 3000;
constexpr unsigned long BACKLIGHT_IDLE_TIMEOUT_MS = 30000;
constexpr unsigned long WS_RECONNECT_MS = 5000;
constexpr unsigned long SCROLL_STEP_MS = 400;
constexpr unsigned long SPINNER_FRAME_MS = 150;   // custom-char spinner glyph animation speed
constexpr unsigned long VERB_ROTATE_MS = 2500;    // how often the working-verb text changes

// Idle-screen usage bar width in characters. Chosen so "Sess XXX% " + bar
// fits exactly in the 16-char line: 4 (label) + 1 + 4 (pct) + 1 + 6 = 16.
constexpr int USAGE_BAR_WIDTH = 6;
