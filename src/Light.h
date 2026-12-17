#pragma once

// Frontlight on pixels 0-5 of the LED strip.
// A short press of the encoder button on the clock face toggles it
// (manual) or arms the timed fade (auto).

void initLight();

// Call once per loop() iteration (like updateAlarmSound()) — resolves
// both segments' state and pushes it to the strip only when something
// actually changed. `frontlightKeepAlive` should be true whenever the
// user is actively in a UI state where the frontlight should stay lit
// regardless of its own on-timer — Settings open, the alarm time being
// edited, or the "x min from now" countdown showing (main.cpp) — so it
// doesn't dim out from under them mid-interaction; only holds an
// *already* active frontlight on (see triggerFrontlight()), never
// turns one on from fully off. Once it goes false again, the
// frontlight starts fading after a short (few-second) grace period —
// see kFrontlightGraceMs in Light.cpp.
void updateLight(bool frontlightKeepAlive);

// Short press of the encoder button on the clock face. Turning on and
// off both fade over 400 ms.
// - Auto: turns on for 10 s, then fades out. A second press during
//   those 10 s fades out immediately.
// - Manual: toggles and stays until the next press.
void triggerFrontlight();

// Fades out a manual-mode hold. No-op in Auto or when the light is off.
void endFrontlightManualHold();
