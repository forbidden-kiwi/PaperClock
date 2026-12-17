#pragma once

void initControls();

// Encoder button. A short release and a long hold never both fire
// for the same press. rotateConfPressed() is the press edge.
bool rotateConfPressed();
bool rotateConfLongPressed();
bool rotateConfShortReleased();

// Encoder detents since the last call. Quadrature runs in an interrupt,
// so steps that happen during a display refresh are kept and returned
// together on the next call.
int rotateUpSteps();
int rotateDownSteps();

// True when the detent just returned by rotateUpSteps()/rotateDownSteps()
// followed the previous one quickly. Nothing in the UI reads this.
bool rotateStepWasFast();
