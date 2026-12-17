#pragma once

#include <time.h>

void initDisplay();

// One-shot full-screen boot splash: the kiwi logo (Icons.h),
// centered on both axes, sized to the screen height. Call once,
// right after initDisplay() and before the other
// (potentially slow — WiFi/time sync) setup() steps, so it's visible
// immediately at power-on rather than after those finish. Overwritten
// by the first drawFullClockFace()/drawWifiSetupScreen() call.
void drawBootLogo();

// Full-screen redraw: time, date, and weather. Slower, but
// resets any partial-refresh ghosting. Call on boot and periodically.
void drawFullClockFace(const struct tm &now);

// Fast partial refresh of just the HH:MM area. Call on every minute
// change between full refreshes.
void updateTimePartial(const struct tm &now);

// Weather icon and temperature, top right.
void updateWeatherPartial();

// Fast partial refresh of just the "no wifi" icon (bottom-right
// corner of the clock face). Call whenever isWifiConnected()
// (TimeSync.h) changes, while in Mode::CLOCK.
void updateWifiIconPartial(bool connected);

// Settings menu (see SettingsMenu.h): title, tab bar, and the current tab's rows.
// drawSettingsScreen() is a full-screen redraw; call it once when
// Settings mode is entered.
void drawSettingsScreen();

// Fast partial refresh of just the tab bar. Call whenever navigation
// crosses into a different category (so a different tab needs to go
// bold), in addition to updateSettingsRowsAreaPartial() below.
void updateSettingsTabsPartial();

// Fast partial refresh of the whole visible row area (only the
// current category's items are ever shown — 10 items at the full row
// pitch would overflow the screen). Call this instead of
// updateSettingsRowPartial() when navigation crosses into a different
// category, since which rows are visible at all changes, not just
// which one is selected.
void updateSettingsRowsAreaPartial();

// Fast partial refresh of exactly one row (not the header/tabs, not
// the other rows). Call once per row that actually changed on every
// subsequent navigation/edit state change while already in Settings —
// refreshing more than needed blocks loop() long enough to corrupt
// the button auto-repeat timing (see EpaperDisplay.cpp).
void updateSettingsRowPartial(int index);

// Fast partial refresh of exactly two rows in one combined e-paper
// update, rather than two separate updateSettingsRowPartial() calls.
// Use this for normal up/down navigation within a category, where the
// old row's icon needs erasing and the new row's icon needs drawing —
// one flash instead of two reads noticeably more fluid (e-paper can't
// truly animate a smooth slide between positions).
void updateSettingsTwoRowsPartial(int indexA, int indexB);

// Wi-Fi setup screen: title, the access point's SSID and password,
// a status line, and a join QR. Call drawWifiSetupScreen() once
// when entering Mode::WIFI_SETUP, updateWifiSetupStatusPartial()
// whenever the status line text changes.
void drawWifiSetupScreen();
void updateWifiSetupStatusPartial();

// Phone-update screen (address and QR) and the on-device check.
void drawUpdateAccess(const char *title, const char *line1, const char *line2, const char *qrPayload, const char *status);
void updateUpdateAccessStatus(const char *title, bool hasLine2, const char *status);
void drawUpdateClock(const char *version, const char *built, const char *status, int selected, bool partial = false);
void updateUpdateClockStatus(const char *status);
// `full` draws the title as well. Later calls refresh only the bar.
void drawUpdateProgress(int percent, bool full);

// Two-row picker: portal versus on-device setup, or yes versus no.
// `partial` redraws only the two rows, so moving the dot does not
// refresh the title.
void drawChoiceScreen(const char *title, const char *rowA, const char *rowB, int selected, bool partial = false);

// Color submenu. Three pills on one line: name above the 0..255 value.
// `selected` is the pill the knob is on. `editing` fills that pill.
// `partial` redraws only the pills, leaving the title and the hold hint.
void drawColorScreen(int selected, bool editing, int red, int green, int blue, bool partial = false);

// One network name, with a "3/12" counter. `partial` redraws only those
// two lines.
void drawSsidScreen(const char *ssid, const char *counter, bool partial = false);

// Keyboard. `selected` walks the visible keys, then Shift, Delete, Done.
// For a city (`clearable`) one more stop is the cross at the right of
// the value line, which clears the field. `upper` is the latched shift.
void drawTextEntryScreen(const char *title, const char *value, int selected, bool upper, bool clearable);
// The leading place match, drawn to the right of the city title.
// An empty string clears that strip. UTF-8.
void updateCitySuggestion(const char *utf8);
// Up to four place rows. `selected` < 0 draws no marker. `partial`
// refreshes only the rows, leaving the title.
void drawPlaceList(const char *title, const char *const *rows, int count, int selected, bool partial);
// Moves the highlight. Refreshes the value line when `valueChanged`,
// and also when the city clear-cross gains or loses the cursor.
void updateTextEntrySelection(const char *value, int previous, int selected, bool upper, bool valueChanged, bool clearable);
// Redraws the letter keys after Shift toggles, plus the Shift key itself.
void updateTextEntryCase(int selected, bool upper);

// Twelve language names, three columns. `partial` refreshes the previous
// name and the newly selected one.
void drawLanguageScreen(int selected, bool partial, int previous);
