#pragma once
#include <stdint.h>

// Shared between the firmware (src/EpaperDisplay.cpp) and the
// offline layout preview tool (tools/sim), so both always draw the
// clock face at the exact same coordinates.
//
// Coordinates below were measured directly off the Figma design
// (file 4etbWYxM7MBUU1JTfIyK6K, node 1:2/1:48, v2 — monospace
// "Google Sans Code" for the time) — ink bounding boxes pixel-measured
// from a 1:1 (792x272) screenshot via a row-by-row scan (not a coarse
// bounding-box scan: an earlier pass used overlapping scan windows and
// mismeasured the day-number's height as 87px when it's actually
// ~66px — that mistake is why the day number used to collide with the
// MON/MAR row above it). Each custom WideFont's fontconvert "size" was
// then tuned until its own glyph metrics reproduced these measured ink
// dimensions to within ~1-2px.
namespace ClockLayout {

constexpr int16_t kScreenW = 792;
constexpr int16_t kScreenH = 272;

// Hour/minute digits (GoogleSansCode_SemiBold105pt7b — a true
// monospace font, MONO=1 variable axis instance: every digit has the
// identical xAdvance=123, so the separator/minute position no longer
// shifts around depending on which digits are shown, unlike the
// previous proportional Reddit Sans Condensed attempt). Baseline
// derived so digit ink is vertically centered on screen (measured ink
// y: 57-206 for "11", 57-210 for "15"; center ~136).
constexpr int16_t kHourTextX = 18;
constexpr int16_t kClockTimeBaselineY = 209;

// Gap from the hour text's end (a fixed 246px for this monospace
// font's 2 digits) to the minute text's start — matches Figma's
// measured separator center (x=277) and its minute-block left edge
// (x=308) exactly: 0+246+62/2=277, 246+62=308.
constexpr int16_t kSeparatorGapWidth = 62;

// Partial-refresh region covering both digit groups + the separator,
// used when only the minute changes.
constexpr int16_t kClockTimeBoxX = 0;
constexpr int16_t kClockTimeBoxY = 16;
constexpr int16_t kClockTimeBoxW = 610;
constexpr int16_t kClockTimeBoxH = 214;

// Round separator dots between HH and MM (Figma "Group 1": two
// r~18 circles in a 37x91 box). X is computed at draw time (see
// drawBigTimeText()); only Y/size are fixed.
constexpr int16_t kSeparatorCenterY = 136;
constexpr int16_t kSeparatorDotRadius = 18;
constexpr int16_t kSeparatorDotSpacing = 28; // from center to each dot's center

// Weather corner, top right. The partial window is kAlarmIconBox*.
constexpr int16_t kBellIconX = 618;
constexpr int16_t kBellIconY = 54;
constexpr int16_t kAlarmTextX = 658;
constexpr int16_t kAlarmTextBaselineY = 77;
constexpr int16_t kAlarmCountdownX = kBellIconX;
constexpr int16_t kAlarmCountdownBaselineY = 103;
constexpr int16_t kAlarmUnderlineOffsetY = 4;
constexpr int16_t kAlarmUnderlineThickness = 2;
constexpr int16_t kAlarmIconBoxX = kBellIconX;
constexpr int16_t kAlarmIconBoxY = kBellIconY;
constexpr int16_t kAlarmIconBoxW = 174; // reaches the screen's right edge (618+174=792)
constexpr int16_t kAlarmIconBoxH = 58;

// Month name and day number.
constexpr int16_t kDateMonthX = 618;
constexpr int16_t kDateLabelBaselineY = 132;
constexpr int16_t kDateDayX = 613;
constexpr int16_t kDateDayBaselineY = 206;

// Shown while Wi-Fi is down.
constexpr int16_t kNoWifiIconX = 742;
constexpr int16_t kNoWifiIconY = 222;

// Read by tools/sim/render_preview.cpp only.
constexpr int16_t kWakeTextX = 39;
constexpr int16_t kWakeTitleBaselineY = 72;
constexpr int16_t kWakeSubtitleBaselineY = 122;
constexpr int16_t kWakeTimeBaselineY = 221;
constexpr int16_t kWakeTimeBoxX = 0;
constexpr int16_t kWakeTimeBoxY = 170;
constexpr int16_t kWakeTimeBoxW = 230;
constexpr int16_t kWakeTimeBoxH = 60;

constexpr int16_t kWakeSleepIconSize = 50;
constexpr int16_t kWakeSleepIconY = 177;
constexpr int16_t kWakeSleepIconX = 227;
constexpr int16_t kWakeSleepIconPitch = 50;
constexpr int16_t kWakeSleepIconMaxCount = 10;
constexpr int16_t kWakeSleepIconBoxX = kWakeSleepIconX;
constexpr int16_t kWakeSleepIconBoxY = kWakeSleepIconY;
constexpr int16_t kWakeSleepIconBoxW = kWakeSleepIconPitch * kWakeSleepIconMaxCount;
constexpr int16_t kWakeSleepIconBoxH = kWakeSleepIconSize;

// Extra X shift for the settings-shifted build. The clock build stays at 0.
#ifndef SETTINGS_X_SHIFT
#define SETTINGS_X_SHIFT 0
#endif
constexpr int16_t kSettingsXShift = SETTINGS_X_SHIFT;

constexpr int16_t kSettingsTitleX = 48 + kSettingsXShift;
constexpr int16_t kSettingsTitleBaselineY = 51;

// The firmware starts the first tab at kSettingsTabAlarmX and steps by
// the measured label width. The other three X values are for tools/sim.
constexpr int16_t kSettingsTabBaselineY = 101;
constexpr int16_t kSettingsTabAlarmX = 47 + kSettingsXShift;
constexpr int16_t kSettingsTabSoundX = 164 + kSettingsXShift;
constexpr int16_t kSettingsTabLightX = 287 + kSettingsXShift;
constexpr int16_t kSettingsTabSystemX = 388 + kSettingsXShift;
constexpr int16_t kSettingsRowLabelX = 47 + kSettingsXShift;
constexpr int16_t kSettingsRowValueRightX = 740 + kSettingsXShift;
constexpr int16_t kSettingsFirstRowBoxTopY = 125;
constexpr int16_t kSettingsRowPitch = 35;
constexpr int16_t kSettingsRowBaselineY = 148; // first row; add i*kSettingsRowPitch per row

// Selector icon: a plain circle (drawn with fillCircle/drawCircle, no
// bitmap), 18px diameter (bumped 2px per user feedback — the Figma
// spec's 16px read as slightly small once flashed), X=18 fixed (left
// edge). Its vertical center — and the editing pill's below — is tied
// directly to the row text's own visual center (see
// kSettingsTextCenterYOffsetFromBaseline) rather than a fixed offset
// from the row box, so both stay exactly centered on the text
// regardless of icon/pill size tweaks.
constexpr int16_t kSettingsIconX = 18 + kSettingsXShift;
constexpr int16_t kSettingsIconDiameter = 18;
constexpr int16_t kSettingsIconRadius = kSettingsIconDiameter / 2;

// Vertical offset from a row's text baseline to that text's own ink
// center — derived from this font's digit/cap glyph metrics (height
// ~19-20, yOffset ~-18, so center = yOffset + height/2 =~ -8).
constexpr int16_t kSettingsTextCenterYOffsetFromBaseline = -8;

// Value "pill" shown while editing: black rounded-rect (corner radius
// 10) that hugs the actual rendered value text, not a fixed box —
// sized/padded so it still fits values of other widths (e.g. "-12",
// "UTC+14"), and vertically centered on the text (see above) rather
// than Figma's single measured sample, which was ~1-2px off-center.
constexpr int16_t kSettingsPillHeight = 30;
constexpr int16_t kSettingsPillCornerRadius = 10;

// "Connect to wifi" (AP-provisioning) screen — same plain functional
// layout style as the "Upload sound" screen (title + a few text lines
// + a QR code on the right; no Figma node for this), see
// EpaperDisplay.cpp's kUpload* constants for the sibling screen this
// mirrors. One extra line vs. the upload screen (SSID + password
// instead of just a URL), so the pitch between lines is a bit tighter.
constexpr int16_t kWifiSetupTextX = 48; // matches kUploadTextX/kSettingsTitleX
constexpr int16_t kWifiSetupTitleBaselineY = 51; // matches kUploadTitleBaselineY
constexpr int16_t kWifiSetupSsidBaselineY = 95;
constexpr int16_t kWifiSetupPasswordBaselineY = 130;
constexpr int16_t kWifiSetupStatusBaselineY = 180; // matches kUploadStatusBaselineY

} // namespace ClockLayout
