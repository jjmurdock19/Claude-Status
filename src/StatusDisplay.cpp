#include "StatusDisplay.h"

#include <DFRobot_RGBLCD1602.h>
#include <Wire.h>
#include <time.h>

#include "AppState.h"
#include "Config.h"

namespace {

DFRobot_RGBLCD1602 lcd(/*RGBAddr=*/LCD_RGB_ADDR, 16, 2);

// ---- line content (redraw only on change to avoid needless I2C traffic) ----
String lastLine1;
String lastLine2;

// ---- idle screen: flip between session/weekly usage ----
bool showingSession = true;
unsigned long lastFlipMs = 0;

// ---- working/permission screen: marquee-scroll long status text ----
unsigned long lastScrollMs = 0;
int scrollOffset = 0;
String lastScrollSource;

// ---- working screen: pixel-art homage to Claude Code's morphing asterisk
// spinner (the real thing cycles · -> \xE2\x9C\xBB -> \xE2\x9C\xBD -> \xE2\x9C\xB6 -> \xE2\x9C\xB3 -> \xE2\x9C\xA2, none of which a
// 16x2 character LCD's fixed ROM font can render) - hand-drawn custom
// characters in CGRAM slots 1-4 (slot 0 avoided: embedding a literal 0x00
// byte inside an Arduino String risks early truncation).
uint8_t kSpinnerFrame1[8] = {0x00, 0x00, 0x00, 0x04, 0x04, 0x00, 0x00, 0x00};  // dot
uint8_t kSpinnerFrame2[8] = {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00, 0x00};  // plus
uint8_t kSpinnerFrame3[8] = {0x15, 0x0E, 0x04, 0x1F, 0x04, 0x0E, 0x15, 0x00};  // asterisk
uint8_t kSpinnerFrame4[8] = {0x11, 0x0A, 0x04, 0x04, 0x04, 0x0A, 0x11, 0x00};  // star
constexpr int kNumSpinnerFrames = 4;

int spinnerFrameIndex = 0;
unsigned long lastSpinnerFrameMs = 0;

// Best-effort recreation of Claude Code's own spinner verbs. Anthropic
// doesn't officially publish this list - these are sourced from community
// reverse-engineering of the CLI, so treat as "authentic in spirit," not
// guaranteed to match the exact current build. Accented characters are
// stripped to plain ASCII since the LCD's ROM font can't render them either.
const char *const kSpinnerVerbs[] = {
    "Accomplishing", "Actioning", "Actualizing", "Architecting", "Baking", "Beaming", "Beboppin'",
    "Befuddling", "Billowing", "Blanching", "Bloviating", "Boogieing", "Boondoggling", "Booping",
    "Bootstrapping", "Brewing", "Bunning", "Burrowing", "Calculating", "Canoodling", "Caramelizing",
    "Cascading", "Catapulting", "Cerebrating", "Channeling", "Channelling", "Choreographing",
    "Churning", "Clauding", "Coalescing", "Cogitating", "Combobulating", "Composing", "Computing",
    "Concocting", "Considering", "Contemplating", "Cooking", "Crafting", "Creating", "Crunching",
    "Crystallizing", "Cultivating", "Deciphering", "Deliberating", "Determining", "Dilly-dallying",
    "Discombobulating", "Doing", "Doodling", "Drizzling", "Ebbing", "Effecting", "Elucidating",
    "Embellishing", "Enchanting", "Envisioning", "Evaporating", "Fermenting", "Fiddle-faddling",
    "Finagling", "Flambeing", "Flibbertigibbeting", "Flowing", "Flummoxing", "Fluttering", "Forging",
    "Forming", "Frolicking", "Frosting", "Gallivanting", "Galloping", "Garnishing", "Generating",
    "Gesticulating", "Germinating", "Gitifying", "Grooving", "Gusting", "Harmonizing", "Hashing",
    "Hatching", "Herding", "Honking", "Hullaballooing", "Hyperspacing", "Ideating", "Imagining",
    "Improvising", "Incubating", "Inferring", "Infusing", "Ionizing", "Jitterbugging", "Julienning",
    "Kneading", "Leavening", "Levitating", "Lollygagging", "Manifesting", "Marinating", "Meandering",
    "Metamorphosing", "Misting", "Moonwalking", "Moseying", "Mulling", "Mustering", "Musing",
    "Nebulizing", "Nesting", "Newspapering", "Noodling", "Nucleating", "Orbiting", "Orchestrating",
    "Osmosing", "Perambulating", "Percolating", "Perusing", "Philosophising", "Photosynthesizing",
    "Pollinating", "Pondering", "Pontificating", "Pouncing", "Precipitating", "Prestidigitating",
    "Processing", "Proofing", "Propagating", "Puttering", "Puzzling", "Quantumizing",
    "Razzle-dazzling", "Razzmatazzing", "Recombobulating", "Reticulating", "Roosting", "Sauteing",
    "Scampering", "Schlepping", "Scurrying", "Seasoning", "Shenaniganing", "Shimmying", "Simmering",
    "Skedaddling", "Sketching", "Slithering", "Smooshing", "Sock-hopping", "Spelunking", "Spinning",
    "Sprouting", "Stewing", "Sublimating", "Swirling", "Swooping", "Symbioting", "Synthesizing",
    "Tempering", "Thinking", "Thundering", "Tinkering", "Tomfoolering", "Topsy-turvying",
    "Transfiguring", "Transmuting", "Twisting", "Undulating", "Unfurling", "Unravelling", "Vibing",
    "Waddling", "Wandering", "Warping", "Whatchamacalliting", "Whirlpooling", "Whirring", "Whisking",
    "Wibbling", "Working", "Wrangling", "Zesting", "Zigzagging",
};
constexpr int kNumSpinnerVerbs = sizeof(kSpinnerVerbs) / sizeof(kSpinnerVerbs[0]);

String currentVerb = "Working";
unsigned long lastVerbChangeMs = 0;
ClaudeState lastVerbState = ClaudeState::IDLE;

// ---- backlight ----
enum class Backlight { UNSET, OFF, ORANGE, BLUE_ON };
Backlight currentBacklight = Backlight::UNSET;
ClaudeState lastState = ClaudeState::IDLE;
unsigned long idleSinceMs = 0;

void writeLine(uint8_t row, const String &text) {
  String padded = text;
  if (padded.length() > 16) padded = padded.substring(0, 16);
  while (padded.length() < 16) padded += ' ';
  lcd.setCursor(0, row);
  lcd.print(padded);
}

void renderLines(const String &line1, const String &line2) {
  if (line1 != lastLine1) {
    writeLine(0, line1);
    lastLine1 = line1;
  }
  if (line2 != lastLine2) {
    writeLine(1, line2);
    lastLine2 = line2;
  }
}

// No enclosing brackets - they don't fit the 16-char budget alongside the
// label and percentage (that's what was clipping the closing bracket
// before). 0xFF renders as a solid block on the LCD's HD44780-style ROM
// font, giving a clean filled/empty bar using just the bar's own width.
String formatBar(float pct) {
  int filled = constrain(static_cast<int>(roundf(pct / 100.0f * USAGE_BAR_WIDTH)), 0, USAGE_BAR_WIDTH);
  String bar;
  for (int i = 0; i < USAGE_BAR_WIDTH; i++) bar += (i < filled) ? static_cast<char>(0xFF) : '-';
  return bar;
}

String formatDuration(long seconds) {
  if (seconds < 0) seconds = 0;
  long totalMinutes = seconds / 60;
  long h = totalMinutes / 60;
  long m = totalMinutes % 60;
  char buf[16];
  if (h >= 10) {
    // Drop minutes once hours reach 2 digits so this never exceeds 4 chars
    // (worst case "168h" for a full weekly window) and blows the line budget.
    snprintf(buf, sizeof(buf), "%ldh", h);
  } else {
    snprintf(buf, sizeof(buf), "%ldh%02ldm", h, m);
  }
  return String(buf);
}

String formatClock(uint32_t epoch) {
  time_t t = static_cast<time_t>(epoch);
  struct tm timeinfo;
  localtime_r(&t, &timeinfo);
  char buf[8];
  snprintf(buf, sizeof(buf), "%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min);
  return String(buf);
}

String idleLine2() {
  if (!g_state.usage.valid) return "Usage: --";

  bool session = showingSession;
  float pct = session ? g_state.usage.sessionPct : g_state.usage.weeklyPct;
  uint32_t resetEpoch = session ? g_state.usage.sessionResetEpoch : g_state.usage.weeklyResetEpoch;
  const char *label = session ? "Sess" : "Week";

  if (pct >= 99.0f) {
    long remaining = static_cast<long>(resetEpoch) - static_cast<long>(time(nullptr));
    return String(label) + " " + formatDuration(remaining) + "/" + formatClock(resetEpoch);
  }

  char pctBuf[5];
  snprintf(pctBuf, sizeof(pctBuf), "%3d%%", static_cast<int>(roundf(pct)));
  return String(label) + " " + String(pctBuf) + " " + formatBar(pct);
}

// Scrolls text wider than `width` chars; returns it unchanged otherwise.
String scrollLine(const String &text, int width) {
  if (text.length() <= static_cast<size_t>(width)) {
    scrollOffset = 0;
    return text;
  }

  if (text != lastScrollSource) {
    lastScrollSource = text;
    scrollOffset = 0;
    lastScrollMs = millis();
  }

  String padded = text + "   ";
  if (millis() - lastScrollMs > SCROLL_STEP_MS) {
    scrollOffset = (scrollOffset + 1) % padded.length();
    lastScrollMs = millis();
  }

  String window = padded.substring(scrollOffset) + padded.substring(0, scrollOffset);
  return window.substring(0, width);
}

// Advances the spinner glyph animation frame. Call continuously while working.
void updateSpinner() {
  unsigned long now = millis();
  if (now - lastSpinnerFrameMs > SPINNER_FRAME_MS) {
    spinnerFrameIndex = (spinnerFrameIndex + 1) % kNumSpinnerFrames;
    lastSpinnerFrameMs = now;
  }
}

// CGRAM locations 1-4 hold the four spinner frames (see kSpinnerFrame1..4).
char spinnerGlyphChar() { return static_cast<char>(1 + spinnerFrameIndex); }

// Line budget for the verb text is 14 chars (16 total minus the spinner
// glyph and its trailing space); "..." eats 3 of those, so only verbs of 11
// chars or less are picked, keeping the full whimsical list intact in code
// (some entries just never get selected) instead of deleting the long ones.
constexpr size_t kMaxVerbLen = 11;

// Rotates the displayed verb periodically, and immediately on first entering
// the working state, independent of how often the daemon actually sends
// hook events - this is what makes it feel alive during one long tool call.
void updateVerb() {
  unsigned long now = millis();
  bool justStartedWorking =
      (g_state.claudeState == ClaudeState::WORKING && lastVerbState != ClaudeState::WORKING);

  if (justStartedWorking || now - lastVerbChangeMs > VERB_ROTATE_MS) {
    String next;
    do {
      next = kSpinnerVerbs[random(kNumSpinnerVerbs)];
    } while ((next == currentVerb || next.length() > kMaxVerbLen) && kNumSpinnerVerbs > 1);
    currentVerb = next;
    lastVerbChangeMs = now;
  }
  lastVerbState = g_state.claudeState;
}

void updateScreenContent() {
  String line1, line2;

  switch (g_state.claudeState) {
    case ClaudeState::IDLE:
      if (millis() - lastFlipMs > SCREEN_FLIP_MS) {
        showingSession = !showingSession;
        lastFlipMs = millis();
      }
      line1 = "Claude Status";
      line2 = idleLine2();
      break;
    case ClaudeState::WORKING: {
      updateSpinner();
      updateVerb();
      line1 = "Claude Monitor";
      line2 = String(spinnerGlyphChar()) + ' ' + scrollLine(currentVerb + "...", 14);
      break;
    }
    case ClaudeState::PERMISSION:
      line1 = "Claude Monitor";
      line2 = "Needs Approval";
      break;
  }

  renderLines(line1, line2);
}

void applyBacklight(Backlight target) {
  if (target == currentBacklight) return;
  currentBacklight = target;
  switch (target) {
    case Backlight::OFF:
      lcd.closeBacklight();
      break;
    case Backlight::ORANGE:
      lcd.setRGB(255, 80, 0);
      break;
    case Backlight::BLUE_ON:
      lcd.setRGB(0, 60, 255);
      break;
    case Backlight::UNSET:
      break;
  }
}

void updateBacklight() {
  unsigned long now = millis();

  if (g_state.claudeState != lastState) {
    if (g_state.claudeState == ClaudeState::IDLE) idleSinceMs = now;
    lastState = g_state.claudeState;
  }

  switch (g_state.claudeState) {
    case ClaudeState::PERMISSION:
      applyBacklight(Backlight::BLUE_ON);
      break;
    case ClaudeState::WORKING:
      applyBacklight(Backlight::ORANGE);
      break;
    case ClaudeState::IDLE:
      if (now - idleSinceMs > BACKLIGHT_IDLE_TIMEOUT_MS) {
        applyBacklight(Backlight::OFF);
      } else {
        applyBacklight(Backlight::ORANGE);
      }
      break;
  }
}

}  // namespace

void StatusDisplay::begin() {
  Wire.begin(PIN_SDA, PIN_SCL);
  lcd.init();
  lcd.setRGB(255, 80, 0);
  lcd.clear();

  lcd.customSymbol(1, kSpinnerFrame1);
  lcd.customSymbol(2, kSpinnerFrame2);
  lcd.customSymbol(3, kSpinnerFrame3);
  lcd.customSymbol(4, kSpinnerFrame4);

  randomSeed(micros());

  unsigned long now = millis();
  lastFlipMs = now;
  idleSinceMs = now;
  lastSpinnerFrameMs = now;
  lastVerbChangeMs = now;
  currentBacklight = Backlight::ORANGE;
}

void StatusDisplay::showMessage(const char *line1, const char *line2) {
  renderLines(String(line1), String(line2));
  applyBacklight(Backlight::ORANGE);
}

void StatusDisplay::update() {
  updateScreenContent();
  updateBacklight();
}
