# Claude Status — Setup

A desk display for a DFRobot Gravity I2C LCD1602 RGB that shows live Claude Code activity: an idle
screen with session/weekly usage bars, a "Claude Monitor" screen with a short status while Claude is
working, and RGB backlight cues (orange = working, solid blue = waiting on a permission prompt,
off after 30s idle).

Two boards are supported via separate PlatformIO environments in `platformio.ini`:

- **`d1_mini`** (ESP8266 D1 Mini) — **the default** (`pio run` builds this one). No Bluetooth, so
  Wi-Fi setup uses a WiFiManager captive portal (a temporary web page) instead of an app.
- **`az-delivery-devkit-v4`** (ESP32 DevKitC V4) — kept around in case that board comes back into
  service; setup uses BLE via the "ESP BLE Provisioning" app. Build/upload it explicitly with
  `pio run -e az-delivery-devkit-v4 -t upload`.

Both share the same LCD driver, WebSocket client, display logic, and daemon — only the Wi-Fi
provisioning mechanism and I2C pins differ.

## 1. Wiring

The LCD uses a 4-wire Gravity I2C connector.

| LCD pin | D1 Mini pin | ESP32 DevKitC V4 pin |
|---|---|---|
| VCC | **3V3** | **3V3** (not 5V/VIN — see note below) |
| GND | G | GND |
| SDA | D2 (GPIO4) | GPIO21 |
| SCL | D1 (GPIO5) | GPIO22 |

**Power at 3.3V, not 5V.** This board is rated 3.3–5.0V, and its I2C lines are pulled up to whatever
voltage you feed VCC. Neither the D1 Mini's nor the ESP32's GPIOs are 5V-tolerant, so powering the
LCD from 5V/VIN would put 5V logic levels on the I2C pins. Powering from the board's 3V3 pin
sidesteps that entirely and the LCD works fine at 3.3V.

### RGB backlight address

Already confirmed for your board: `0x2D` (set in `include/Config.h` as `LCD_RGB_ADDR`). The LCD text
controller itself is always at `0x3E`. If you ever swap to a different LCD unit, flash
`tools/i2c_scanner/i2c_scanner.ino` first to check — DFRobot has shipped this LCD with `0x60` on some
hardware revisions and `0x2D` on others.

## 2. Flash the firmware

```
cd "Claude Status"
pio run -t upload
pio device monitor -b 115200
```

(`pio run` with no `-e` builds the D1 Mini env by default. Use the full path to `pio.exe` if it's not
on your PATH, e.g. `C:\Users\Josh\.platformio\penv\Scripts\pio.exe`.)

On first boot with no stored Wi-Fi credentials, it enters provisioning mode automatically.

## 3. Provision Wi-Fi

### D1 Mini (WiFiManager captive portal)

1. Power on the device. It broadcasts its own temporary Wi-Fi network named `PROV_CLAUDESTATUS`.
2. On your phone or laptop, connect to that network. Password: `claudestatus` (set in
   `include/Config.h` as `PROV_POP` — change it there and reflash if you want something different).
3. A captive-portal page should pop up automatically (like hotel/airport Wi-Fi login pages). If it
   doesn't, open a browser and go to `http://192.168.4.1`.
4. Choose **Configure WiFi**, pick your home network, enter its password, and save. The device
   reboots, joins your network, and remembers the credentials in flash across power cycles.

The portal gives up and retries on the next boot if nobody finishes it within 3 minutes, so it won't
hang the device indefinitely if you walk away.

### ESP32 (ESP BLE Provisioning app)

1. Install the official **"ESP BLE Provisioning"** app (Android/iOS, published by Espressif).
2. Power on the device. Scan the QR code printed to serial, or search manually for a BLE device
   named `PROV_CLAUDESTATUS`.
3. When prompted for a PIN, enter `claudestatus`.
4. Enter your Wi-Fi SSID and password in the app.

### Either board

**To re-provision later** (new Wi-Fi network, etc.): hold the **BOOT/FLASH button** (GPIO0, also
labeled D3 on the D1 Mini) while powering the board on. This erases the stored credentials and
re-enters provisioning mode.

The device does **not** need your Claude credentials or any daemon address during provisioning — it
finds the daemon automatically via a UDP broadcast beacon (step 5).

## 4. Set your timezone

`include/Config.h` has a `TIMEZONE` POSIX TZ string (defaults to US Eastern) used only for the
"resets at HH:MM" display. Look yours up at
[github.com/nayarsystems/posix_tz_db](https://github.com/nayarsystems/posix_tz_db) and reflash if
it's wrong for you.

## 5. Run the companion daemon

The daemon runs on your PC. It bridges Claude Code hooks (what is Claude doing right now) and polls
Anthropic's rate-limit headers (session/weekly usage %) to the device over WebSocket, and broadcasts
a UDP beacon so the device can find it without a hardcoded IP.

**One-time setup:**

```
cd daemon
python -m venv .venv
.venv\Scripts\activate
pip install -r requirements.txt
```

**Auto-start (already configured):** a Windows Scheduled Task named `ClaudeStatusDaemon` runs the
daemon silently at logon via `pythonw.exe` (no console window) — it survives reboots on its own, so
there's nothing to start by hand. Useful commands if you ever need to manage it:

```
Get-ScheduledTask -TaskName ClaudeStatusDaemon          # check it's registered
Start-ScheduledTask -TaskName ClaudeStatusDaemon         # run it right now
Stop-ScheduledTask -TaskName ClaudeStatusDaemon          # stop it
Unregister-ScheduledTask -TaskName ClaudeStatusDaemon    # remove it entirely
```

If you'd rather run it manually in a visible terminal instead (e.g. to watch the logs live):

```
cd daemon
.venv\Scripts\activate
python daemon.py
```

You should see log lines for the usage poll (every 60s) and, once the device is on Wi-Fi, a "Device
connected" line.

It reads your existing Claude Code OAuth token from `~/.claude/.credentials.json` (same place Claude
Code itself stores it) — no separate login needed. If you see "No Claude Code OAuth credentials
found," run `claude login` first.

## 6. Enable the Claude Code hooks

Hooks that tell the daemon what Claude is doing (`UserPromptSubmit`, `PreToolUse`,
`PermissionRequest`, `PostToolUse`, `Stop`, `SessionEnd`) have already been registered in your
**user-level** settings at `C:\Users\Josh\.claude\settings.json`, pointing at
`hooks/status_handler.py` in this repo. They're registered globally, so the display reflects any
Claude Code session on this machine, not just this project.

Since these were added to a settings file that already existed when some of your current Claude Code
sessions started, they may not be picked up until you either:
- run `/hooks` once in an active session (reloads hook config), or
- start a new Claude Code session.

## 7. Verify end-to-end

1. With the daemon running and the device on Wi-Fi, the LCD should show `Claude Status` / usage bars,
   backlight orange.
2. Start a fresh Claude Code session (so the hooks are loaded) and ask it to do something involving a
   tool call (e.g. read a file). The display should flip to `Claude Monitor` with a short status like
   `Reading file: ...` within about a second.
3. Trigger a permission prompt (e.g. ask it to run a shell command that isn't pre-approved). The
   screen should show `Claude Monitor` / `Needs Approval` with a solid blue backlight.
4. Let it go idle and wait 30+ seconds — the backlight should turn off. Any new activity should
   restore it immediately.

## Notes / things you may want to tune

- `include/Config.h` — timings (`SCREEN_FLIP_MS`, `BACKLIGHT_IDLE_TIMEOUT_MS`), the RGB address, the
  provisioning PIN/portal password. Colors are in `src/StatusDisplay.cpp` (`applyBacklight`).
- `daemon/hook_server.py` — `TOOL_LABELS` maps tool names to the short status text shown on the
  "Claude Monitor" screen; add entries for any tools you use often that aren't listed.
- The usage-polling approach (a lightweight ping to `api.anthropic.com` to read rate-limit response
  headers) mirrors [HermannBjorgvin/Clawdmeter](https://github.com/HermannBjorgvin/Clawdmeter), a
  similar OLED-based status display project.
- If you ever revive the ESP32 board: build/upload with
  `pio run -e az-delivery-devkit-v4 -t upload`. Both environments share all the same source files —
  the platform differences are handled with `#if defined(ESP8266)` in `Provisioning.cpp`,
  `main.cpp`, and `Config.h`.
