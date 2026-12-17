// Standalone hardware bring-up test for the WS2812 (RGB) LED strip.
// Separate from the main PaperWake firmware — build/flash it with its
// own PlatformIO environment:
//
//   pio run -e led_strip_test -t upload -t monitor
//
// Then type a command + Enter in the serial monitor (115200 baud):
//
//   r<0-255>   red channel        e.g. r255
//   g<0-255>   green channel      e.g. g128
//   b<0-255>   blue channel       e.g. b0
//   i<0-255>   overall brightness — scales the current color, e.g. i128
//   red / green / blue / white / off   quick presets
//   sunrise                      20s simulated sunrise (RGB ramp)
//   wake / front / all           select which segment subsequent color
//                                commands (r/g/b, presets, sunrise)
//                                apply to. front = pixels 0-5, matching
//                                Light.cpp. wake = pixels 6-16, the rest
//                                of the strip, which the clock leaves
//                                dark. Pixels outside the selected
//                                target keep whatever color they last
//                                had, so the two ranges stay independent.
//   help                         reprint this list

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include "PinConfig.h"

namespace {

// Matches the real strip described in PinConfig.h (17 pixels total).
// Change if testing a different length before it's cut to size.
constexpr uint16_t kPixelCount = 17;

// front matches Light.cpp. wake is the unused tail of the 17-pixel strip.
constexpr uint16_t kWakeupSegmentStart = 6;
constexpr uint16_t kWakeupSegmentCount = 11;
constexpr uint16_t kFrontlightSegmentStart = 0;
constexpr uint16_t kFrontlightSegmentCount = 6;

// NEO_GRB is the WS2812 wire order. If "r255" lights green, switch to NEO_RGB.
Adafruit_NeoPixel strip(kPixelCount, LED_STRIP_DATA, NEO_GRB + NEO_KHZ800);

uint8_t red = 0, green = 0, blue = 0;
uint8_t brightness = 255;

enum class Target { All, Wakeup, Frontlight };
Target target = Target::All;

const char *targetName(Target t) {
  switch (t) {
    case Target::Wakeup:
      return "wake";
    case Target::Frontlight:
      return "front";
    default:
      return "all";
  }
}

void targetRange(Target t, uint16_t &start, uint16_t &count) {
  switch (t) {
    case Target::Wakeup:
      start = kWakeupSegmentStart;
      count = kWakeupSegmentCount;
      break;
    case Target::Frontlight:
      start = kFrontlightSegmentStart;
      count = kFrontlightSegmentCount;
      break;
    default:
      start = 0;
      count = kPixelCount;
      break;
  }
}

void printState() {
  Serial.printf("target=%s  R=%3u G=%3u B=%3u  brightness=%3u\n", targetName(target), red, green, blue, brightness);
}

void printHelp() {
  Serial.println(F("Commands: r<0-255> g<0-255> b<0-255> i<0-255>"));
  Serial.println(F("Presets: red green blue white off sunrise"));
  Serial.println(F("Target select: wake front all (applies to subsequent color commands)"));
  Serial.println(F("help - show this again"));
}

// Rough real-sunrise color progression (dark orange -> golden amber ->
// warm daylight white) on an RGB strip. Values chosen by eye.
struct SunriseStage {
  uint8_t r, g, b;
};
constexpr SunriseStage kSunriseStages[] = {
    {25, 12, 0},
    {70, 30, 0},
    {150, 60, 0},
    {220, 90, 5},
    {255, 120, 10},
    {255, 160, 40},
    {255, 190, 90},
    {255, 220, 160},
    {255, 240, 220},
};
constexpr int kSunriseStageCount = sizeof(kSunriseStages) / sizeof(kSunriseStages[0]);
constexpr unsigned long kSunriseDurationMs = 20000;
constexpr unsigned long kSunriseStepMs = 20; // ~1000 steps over 20s

void handleCommand(String cmd); // forward decl: runSunrise() can hand off to it on early-abort

// Non-blocking: returns true (with `outLine` filled) once a complete
// Enter-terminated line has been typed, false otherwise — buffers
// characters across calls in between. Replaces Serial.readStringUntil(
// '\n'), whose fixed ~1s per-call timeout would give up and return
// whatever had arrived *so far* if the user paused between keystrokes
// longer than that, sending a partial command (e.g. just "r2" of
// "r255") before Enter was actually pressed. This has no timeout at
// all — a command is only ever handled once its terminator arrives, no
// matter how slowly it was typed.
bool readLine(String &outLine) {
  static String buffer;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (buffer.length() > 0) {
        outLine = buffer;
        buffer = "";
        return true;
      }
      // else: the lone \r or \n of a \r\n pair, or an empty Enter press — ignore
    } else {
      buffer += c;
    }
  }
  return false;
}

uint8_t scaled(uint8_t channel) {
  return (uint8_t)(((uint16_t)channel * brightness) / 255);
}

// Blocking (like the rest of this simple tester — no need for a
// non-blocking state machine in a bring-up tool). Typing a full line +
// Enter during the ramp aborts it and runs that line as a normal
// command instead (so e.g. "off" both stops the ramp and turns the
// strip off) — partial input without Enter yet doesn't abort it, same
// readLine() buffering as the main loop() below. Only touches the
// currently selected target's pixel range, same as apply() below — so
// e.g. "wake" then "sunrise" ramps just the wake-up segment while the
// frontlight segment keeps whatever it last had.
void runSunrise() {
  Serial.printf("Sunrise gestart op target=%s (20s, stuur eender welk commando om af te breken)...\n",
                targetName(target));
  uint16_t start, count;
  targetRange(target, start, count);
  unsigned long startMs = millis();
  unsigned long lastPrintMs = 0;

  while (true) {
    unsigned long elapsed = millis() - startMs;
    if (elapsed > kSunriseDurationMs) elapsed = kSunriseDurationMs;
    float fraction = (float)elapsed / (float)kSunriseDurationMs;

    float stagePos = fraction * (kSunriseStageCount - 1);
    int stageIndex = (int)stagePos;
    if (stageIndex >= kSunriseStageCount - 1) stageIndex = kSunriseStageCount - 2;
    float stageFraction = stagePos - stageIndex;

    const SunriseStage &a = kSunriseStages[stageIndex];
    const SunriseStage &b = kSunriseStages[stageIndex + 1];
    red = (uint8_t)(a.r + (b.r - a.r) * stageFraction);
    green = (uint8_t)(a.g + (b.g - a.g) * stageFraction);
    blue = (uint8_t)(a.b + (b.b - a.b) * stageFraction);

    for (uint16_t i = 0; i < count; i++) {
      strip.setPixelColor(start + i, scaled(red), scaled(green), scaled(blue));
    }
    strip.show();

    if (millis() - lastPrintMs >= 1000) {
      lastPrintMs = millis();
      printState();
    }

    if (elapsed >= kSunriseDurationMs) break;

    String nextCmd;
    if (readLine(nextCmd)) {
      Serial.println(F("Sunrise afgebroken."));
      handleCommand(nextCmd);
      return;
    }
    delay(kSunriseStepMs);
  }
  Serial.println(F("Sunrise klaar (volledig daglicht-wit bereikt)."));
}

// Applies the current red/green/blue to the currently selected
// target's pixel range only — pixels outside it keep whatever color
// they were last set to, which is what makes "wake" and "front"
// independently addressable without needing separate per-segment
// color state. Brightness scales the written color; the stored
// channel values stay as typed.
void apply() {
  uint16_t start, count;
  targetRange(target, start, count);
  for (uint16_t i = 0; i < count; i++) {
    strip.setPixelColor(start + i, scaled(red), scaled(green), scaled(blue));
  }
  strip.show();
  printState();
}

void setColor(uint8_t r, uint8_t g, uint8_t b) {
  red = r;
  green = g;
  blue = b;
  apply();
}

void handleCommand(String cmd) {
  cmd.trim();
  if (cmd.length() == 0) return;

  String lower = cmd;
  lower.toLowerCase();

  if (lower == "help" || lower == "?") {
    printHelp();
    return;
  }
  if (lower == "off") return setColor(0, 0, 0);
  if (lower == "red") return setColor(255, 0, 0);
  if (lower == "green") return setColor(0, 255, 0);
  if (lower == "blue") return setColor(0, 0, 255);
  if (lower == "white") return setColor(255, 255, 255);
  if (lower == "sunrise") return runSunrise();
  if (lower == "wake") {
    target = Target::Wakeup;
    Serial.println(F("Target: unused tail (pixels 6-16)"));
    printState();
    return;
  }
  if (lower == "front") {
    target = Target::Frontlight;
    Serial.println(F("Target: frontlight (pixels 0-5)"));
    printState();
    return;
  }
  if (lower == "all") {
    target = Target::All;
    Serial.println(F("Target: whole strip (pixels 0-16)"));
    printState();
    return;
  }

  char channel = lower[0];
  int value = constrain(lower.substring(1).toInt(), 0, 255);

  switch (channel) {
    case 'r':
      red = value;
      break;
    case 'g':
      green = value;
      break;
    case 'b':
      blue = value;
      break;
    case 'i':
      brightness = value;
      break;
    case 'w':
      Serial.println(F("WS2812 has no white channel. Use r/g/b, or 'white' for R=G=B."));
      return;
    default:
      Serial.printf("Onbekend commando: %s\n", cmd.c_str());
      return;
  }
  apply();
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(500);

  // The MAX98357A amp's I2S pins (BCLK/LRC/DIN) are otherwise left
  // completely unconfigured by this LED-only test sketch — floating,
  // they pick up crosstalk from the strip's data line, audible as a
  // hum through the amp. Holding the pins low as plain GPIO output
  // stops them floating.
  pinMode(I2S_BCLK, OUTPUT);
  digitalWrite(I2S_BCLK, LOW);
  pinMode(I2S_LRC, OUTPUT);
  digitalWrite(I2S_LRC, LOW);
  pinMode(I2S_DIN, OUTPUT);
  digitalWrite(I2S_DIN, LOW);

  strip.begin();
  strip.clear();
  apply();
  printHelp();
}

void loop() {
  String line;
  if (readLine(line)) handleCommand(line);
}
