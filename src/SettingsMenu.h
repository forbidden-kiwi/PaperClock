#pragma once

#include "UiText.h"

// Five tabs, at most four rows each. Rotating past the last row of a
// tab moves to the next tab, and the last tab wraps back to the first.

enum class SettingCategory { Light, Time, Weather, WiFi, System };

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
