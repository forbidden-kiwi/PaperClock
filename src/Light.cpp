#include "Light.h"

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

#include "PinConfig.h"
#include "SettingsMenu.h"

namespace {

constexpr uint16_t kLedCount = 17;
// Frontlight sits at the data-in end of the strip. Pixels past this
// stay dark.
constexpr uint16_t kFrontlightSegmentStart = 0;
constexpr uint16_t kFrontlightSegmentCount = 6;

constexpr unsigned long kFrontlightOnMs = 10000;  // full brightness after a short press in Auto
constexpr unsigned long kFrontlightFadeMs = 400;  // fade in and fade out
// While a screen such as Settings is open, an already-lit frontlight
// keeps getting this much extra time so it does not fade under the user.
constexpr unsigned long kFrontlightGraceMs = 3000;

// WS2812 is RGB only. The stored channels are the color at 100%
// brightness; the intensity percent scales all three. NEO_GRB is the
// wire order; switch to NEO_RGB if a pure red value lights green.

// Adafruit NeoPixel on ESP32-S3 (Arduino 3 / IDF 5) uses the current
// RMT driver. NeoPixelBus's WS2812 method still uses the legacy RMT
// driver, and the two abort the chip at boot.
Adafruit_NeoPixel strip(kLedCount, LED_STRIP_DATA, NEO_GRB + NEO_KHZ800);

// Logical on/off. The pixels follow it through a 400 ms fade.
bool frontlightOn = false;
// Color screen forces the pixels on without touching frontlightOn.
bool colorScreenHold = false;
// Auto mode only: millis() when the on-period ends and the fade-out starts.
unsigned long frontlightOffAtMs = 0;
float fadeFrom = 0;
float fadeTo = 0;
unsigned long fadeStartMs = 0;

struct RgbColor {
  uint8_t r;
  uint8_t g;
  uint8_t b;
  bool operator==(const RgbColor& other) const {
    return r == other.r && g == other.g && b == other.b;
  }
};

// Strip is cleared in initLight(), so the first off-frame must not
// transmit again.
RgbColor lastFrontlightColor{0, 0, 0};

uint8_t scaleChannel(uint8_t maxValue, float fraction) {
  if (fraction <= 0.0f) return 0;
  float scaled = maxValue * fraction;
  if (scaled >= 255.0f) return 255;
  return (uint8_t)(scaled + 0.5f);
}

RgbColor frontlightColorFor(float fraction) {
  int red = 0;
  int green = 0;
  int blue = 0;
  getFrontlightRgb(&red, &green, &blue);
  return RgbColor{scaleChannel((uint8_t)red, fraction),
                  scaleChannel((uint8_t)green, fraction),
                  scaleChannel((uint8_t)blue, fraction)};
}

void setSegment(uint16_t start, uint16_t count, RgbColor color) {
  for (uint16_t i = 0; i < count; i++) {
    strip.setPixelColor(start + i, color.r, color.g, color.b);
  }
}

float currentLevel() {
  unsigned long elapsed = millis() - fadeStartMs;
  if (elapsed >= kFrontlightFadeMs) return fadeTo;
  float t = (float)elapsed / (float)kFrontlightFadeMs;
  return fadeFrom + (fadeTo - fadeFrom) * t;
}

void fadeToLevel(float target) {
  fadeFrom = currentLevel();
  fadeTo = target;
  fadeStartMs = millis();
}

} // namespace

void initLight() {
  strip.begin();
  strip.clear();
  strip.show();
}

void triggerFrontlight() {
  bool manual = getFrontlightManualMode();
  // Auto can be switched off while the on-period is still running.
  // Once that period has ended, the same press turns the light back on.
  bool withinOnPeriod = frontlightOn && (manual || (long)(frontlightOffAtMs - millis()) > 0);
  if (withinOnPeriod) {
    frontlightOn = false;
    fadeToLevel(0);
    return;
  }
  frontlightOn = true;
  frontlightOffAtMs = manual ? 0 : millis() + kFrontlightOnMs;
  fadeToLevel(1);
}

void endFrontlightManualHold() {
  if (!frontlightOn || !getFrontlightManualMode()) return;
  frontlightOn = false;
  fadeToLevel(0);
}

void setFrontlightColorHold(bool hold) { colorScreenHold = hold; }

void updateLight(bool frontlightKeepAlive) {
  bool changed = false;

  // The color screen borrows the pixels. The timer underneath is not
  // extended and not expired, so leaving restores the previous light.
  if (!colorScreenHold) {
    if (frontlightKeepAlive && frontlightOn && !getFrontlightManualMode()) {
      frontlightOffAtMs = millis() + kFrontlightGraceMs;
    }
    if (frontlightOn && !getFrontlightManualMode() && !frontlightKeepAlive &&
        (long)(frontlightOffAtMs - millis()) <= 0) {
      frontlightOn = false;
      fadeToLevel(0);
    }
  }
  RgbColor frontlightColor;
  if (isEditingFrontlightIntensity()) {
    // Live preview of the value being dialed, independent of the on-timer.
    frontlightColor = frontlightColorFor(getFrontlightIntensityPreviewPercent() / 100.0f);
  } else if (colorScreenHold) {
    frontlightColor = frontlightColorFor(getFrontlightIntensityPercent() / 100.0f);
  } else {
    frontlightColor = frontlightColorFor(currentLevel() * (getFrontlightIntensityPercent() / 100.0f));
  }
  if (!(frontlightColor == lastFrontlightColor)) {
    setSegment(kFrontlightSegmentStart, kFrontlightSegmentCount, frontlightColor);
    lastFrontlightColor = frontlightColor;
    changed = true;
  }

  if (changed) strip.show();
}
