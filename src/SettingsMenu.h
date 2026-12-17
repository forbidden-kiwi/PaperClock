#pragma once

#include "UiText.h"

// Six tabs. Rotating past the last row of a tab moves to the next
// tab, and the last tab wraps back to the first.

enum class SettingCategory { Light, Time, Weather, WiFi, System, Update };

enum class SettingType { FunctionalInt, Action };

enum class ValueStyle {
  Number, Utc, OnOff, AutoManual, Dst, Hour, Language, Units, None
};

struct SettingItem {
  TextId label;
  SettingCategory category;
  SettingType type;
  ValueStyle style;
  int minValue, maxValue, step;
  const char *unit;
};

void initSettingsMenu();

int getSettingsItemCount();
const SettingItem &getSettingsItem(int index);
int getSettingsSelectedIndex();
void settingsSelectNext();
void settingsSelectPrev();

int getSettingsCurrentValue(int index);
bool isSettingsEditing();
int getSettingsDraftValue();
void settingsBeginEdit();
void settingsAdjustDraft(int deltaSteps);
void settingsCommitEdit();
void settingsCancelEdit();

int getUtcOffsetHours();
int getDstRule();
bool getHour12();
bool getFrontlightManualMode();
int getFrontlightIntensityPercent();
bool getWeatherEnabled();
int getLanguage();
void setLanguage(int index);
bool getUseFahrenheit();
bool getInvertColors();

bool isEditingFrontlightIntensity();
int getFrontlightIntensityPreviewPercent();
// Saved color at full brightness. While a channel is being dialed, that
// channel is the draft instead of the stored value.
int getFrontlightChannel(int channel);
void setFrontlightChannel(int channel, int value);
void previewFrontlightChannel(int channel, int value);
void clearFrontlightChannelPreview();
// Clears every stored setting, including Wi-Fi and the city, then restarts.
void factoryReset();
void getFrontlightRgb(int *red, int *green, int *blue);
bool isEditingFrontlightColor();

// Values the phone page can read and write. `writeClockPrefs` clamps
// and stores them. It sets `redraw` when language or invert changed,
// and returns true when the time zone itself changed.
struct ClockPrefs {
  int frontlight;
  int frontMode;
  int frontR;
  int frontG;
  int frontB;
  int timezone;
  int dst;
  int hour12;
  int weather;
  int language;
  int fahrenheit;
  int invert;
};

void readClockPrefs(ClockPrefs &out);
bool writeClockPrefs(const ClockPrefs &in, bool *redraw);
