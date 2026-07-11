// Standalone bring-up sketch - NOT part of the PlatformIO build.
//
// Flash this with the Arduino IDE (or copy its contents into src/main.cpp
// temporarily) before wiring in the real firmware, to confirm which I2C
// addresses your specific LCD board responds on. Open the Serial Monitor
// at 115200 baud after flashing.
//
// Wiring: LCD VCC -> ESP32 3V3, LCD GND -> ESP32 GND,
//         LCD SDA -> ESP32 GPIO21, LCD SCL -> ESP32 GPIO22

#include <Wire.h>

void setup() {
  Serial.begin(115200);
  delay(500);
  Wire.begin(21, 22);
  Serial.println("\nI2C scanner - scanning 0x01..0x7E");
}

void loop() {
  int found = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    uint8_t err = Wire.endTransmission();
    if (err == 0) {
      Serial.printf("Found device at 0x%02X\n", addr);
      found++;
    }
  }
  if (found == 0) {
    Serial.println("No I2C devices found - check wiring/power.");
  } else {
    Serial.printf("Done. %d device(s) found. Expect one at 0x3E (LCD text) "
                   "and one at 0x60 or 0x2D (RGB backlight).\n",
                   found);
  }
  delay(5000);
}
