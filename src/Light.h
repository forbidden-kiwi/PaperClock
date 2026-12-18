#pragma once

// Frontlight on all 9 pixels of the LED strip.
// A short press of the encoder button on the clock face toggles it
// (manual) or arms the timed fade (auto).

void initLight();

// Call once per loop(). Pushes the strip only when the light changed.
// frontlightKeepAlive holds an already-lit frontlight on while a
// screen other than the clock face is open. It never turns a dark
// strip on. When it goes false, the light fades after a short grace
// period (kFrontlightGraceMs in Light.cpp).
void updateLight(bool frontlightKeepAlive);

// Short press of the encoder button on the clock face. Turning on and
// off both fade over 400 ms.
// - Auto: turns on for 10 s, then fades out. A second press during
//   those 10 s fades out immediately.
// - Manual: toggles and stays until the next press.
void triggerFrontlight();

// Fades out a manual-mode hold. No-op in Auto or when the light is off.
void endFrontlightManualHold();

// While the color screen is open the nine LEDs stay at the saved
// brightness, including a channel that is being dialed. The on/off
// timer is left untouched and applies again once this is false.
void setFrontlightColorHold(bool hold);
