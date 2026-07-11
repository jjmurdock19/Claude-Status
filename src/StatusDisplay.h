#pragma once

namespace StatusDisplay {

void begin();

// Non-blocking - call every loop() iteration. Redraws the screen and updates
// the RGB backlight only when their content actually changes.
void update();

// One-off message (e.g. "connect to the setup Wi-Fi network"), overwritten by
// the next update() once the normal idle/working/permission loop takes over.
void showMessage(const char *line1, const char *line2);

}  // namespace StatusDisplay
