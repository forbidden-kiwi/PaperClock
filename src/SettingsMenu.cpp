#include "SettingsMenu.h"

#include <Arduino.h>
#include <Preferences.h>

#include "NvsStore.h"

namespace {

Preferences prefs;

int frontlightIntensityPercent = 10;
// Color at 100% brightness. Missing NVS keys keep the previous warm white.
int frontR = 255;
int frontG = 170;
int frontB = 60;
// While a color pill is being dialed, that channel shows the draft.
int frontPreviewChannel = -1;
int frontPreviewValue = 0;
int utcOffsetHours = 1;
int dstRule = 1; // Europe. 0 is a fixed offset all year.
int hour12 = 0;
int frontlightManualMode = 0;
int weatherOn = 1;
int language = 0;
int useFahrenheit = 0;
int invertColors = 0;

const SettingItem kItems[] = {
    {TextId::Frontlight, SettingCategory::Light, SettingType::FunctionalInt, ValueStyle::Number, 10, 100, 10, "%"},
    {TextId::FrontMode, SettingCategory::Light, SettingType::FunctionalInt, ValueStyle::AutoManual, 0, 1, 1, ""},
    {TextId::Color, SettingCategory::Light, SettingType::Action, ValueStyle::None, 0, 0, 0, ""},
    {TextId::Timezone, SettingCategory::Time, SettingType::FunctionalInt, ValueStyle::Utc, -12, 14, 1, ""},
    {TextId::Dst, SettingCategory::Time, SettingType::FunctionalInt, ValueStyle::Dst, 0, 5, 1, ""},
    {TextId::Clock, SettingCategory::Time, SettingType::FunctionalInt, ValueStyle::Hour, 0, 1, 1, ""},
    {TextId::Weather, SettingCategory::Weather, SettingType::FunctionalInt, ValueStyle::OnOff, 0, 1, 1, ""},
    {TextId::City, SettingCategory::Weather, SettingType::Action, ValueStyle::None, 0, 0, 0, ""},
    {TextId::Setup, SettingCategory::WiFi, SettingType::Action, ValueStyle::None, 0, 0, 0, ""},
    {TextId::Reset, SettingCategory::WiFi, SettingType::Action, ValueStyle::None, 0, 0, 0, ""},
    {TextId::Language, SettingCategory::System, SettingType::FunctionalInt, ValueStyle::Language, 0, 11, 1, ""},
    {TextId::Units, SettingCategory::System, SettingType::FunctionalInt, ValueStyle::Units, 0, 1, 1, ""},
    {TextId::Invert, SettingCategory::System, SettingType::FunctionalInt, ValueStyle::OnOff, 0, 1, 1, ""},
    {TextId::Factory, SettingCategory::System, SettingType::Action, ValueStyle::None, 0, 0, 0, ""},
    {TextId::UpdatePhone, SettingCategory::Update, SettingType::Action, ValueStyle::None, 0, 0, 0, ""},
    {TextId::UpdateOta, SettingCategory::Update, SettingType::Action, ValueStyle::None, 0, 0, 0, ""},
};
constexpr int kItemCount = sizeof(kItems) / sizeof(kItems[0]);

int selectedIndex = 0;
bool editing = false;
int draftValue = 0;

int *valueForIndex(int index) {
  switch (index) {
    case 0: return &frontlightIntensityPercent;
    case 1: return &frontlightManualMode;
    case 3: return &utcOffsetHours;
    case 4: return &dstRule;
    case 5: return &hour12;
    case 6: return &weatherOn;
    case 10: return &language;
    case 11: return &useFahrenheit;
    case 12: return &invertColors;
    default: return nullptr;
  }
}

void persist() {
  prefs.putUChar("frontPct", frontlightIntensityPercent);
  prefs.putUChar("frontR", frontR);
  prefs.putUChar("frontG", frontG);
  prefs.putUChar("frontB", frontB);
  prefs.putChar("utcOffset", (int8_t)utcOffsetHours);
  prefs.putUChar("dstRule", dstRule);
  prefs.putUChar("hour12", hour12);
  prefs.putUChar("frontMode", frontlightManualMode);
  prefs.putUChar("weatherOn", weatherOn);
  prefs.putUChar("language", language);
  prefs.putUChar("unitsF", useFahrenheit);
  prefs.putUChar("invert", invertColors);
}

} // namespace

void initSettingsMenu() {
  prefs.begin(kNvsNamespace, false);
  frontlightIntensityPercent = prefs.getUChar("frontPct", 10);
  frontR = prefs.getUChar("frontR", 255);
  frontG = prefs.getUChar("frontG", 170);
  frontB = prefs.getUChar("frontB", 60);
  utcOffsetHours = prefs.getChar("utcOffset", 1);
  dstRule = prefs.getUChar("dstRule", 1);
  hour12 = prefs.getUChar("hour12", 0);
  frontlightManualMode = prefs.getUChar("frontMode", 0);
  weatherOn = prefs.getUChar("weatherOn", 1);
  language = prefs.getUChar("language", 0);
  useFahrenheit = prefs.getUChar("unitsF", 0);
  invertColors = prefs.getUChar("invert", 0);
  if (dstRule < 0 || dstRule > 5) dstRule = 1;
  if (language < 0 || language >= kLanguageCount) language = 0;
}

int getSettingsItemCount() { return kItemCount; }
const SettingItem &getSettingsItem(int index) { return kItems[index]; }
int getSettingsSelectedIndex() { return selectedIndex; }

void settingsSelectNext() { selectedIndex = (selectedIndex + 1) % kItemCount; }
void settingsSelectPrev() { selectedIndex = (selectedIndex - 1 + kItemCount) % kItemCount; }

int getSettingsCurrentValue(int index) {
  int *value = valueForIndex(index);
  return value ? *value : 0;
}

bool isSettingsEditing() { return editing; }
int getSettingsDraftValue() { return draftValue; }

void settingsBeginEdit() {
  int *value = valueForIndex(selectedIndex);
  if (!value) return;
  draftValue = *value;
  editing = true;
}

void settingsAdjustDraft(int deltaSteps) {
  if (!editing) return;
  const SettingItem &item = kItems[selectedIndex];
  // A percentage and the time zone stop at their ends. Other values wrap.
  if (item.style == ValueStyle::Number || item.style == ValueStyle::Utc) {
    int next = draftValue + deltaSteps * item.step;
    if (next < item.minValue) next = item.minValue;
    if (next > item.maxValue) next = item.maxValue;
    draftValue = next;
    return;
  }
  int range = item.maxValue - item.minValue;
  int steps = range / item.step;
  int current = (draftValue - item.minValue) / item.step;
  current = (current + deltaSteps) % (steps + 1);
  if (current < 0) current += steps + 1;
  draftValue = item.minValue + current * item.step;
}

void settingsCommitEdit() {
  if (!editing) return;
  int *value = valueForIndex(selectedIndex);
  if (value) *value = draftValue;
  editing = false;
  persist();
  rebuildKeyboard();
}

void setLanguage(int index) {
  if (index < 0 || index >= kLanguageCount) index = 0;
  language = index;
  persist();
  rebuildKeyboard();
}

void settingsCancelEdit() { editing = false; }

int getUtcOffsetHours() { return utcOffsetHours; }
int getDstRule() { return dstRule; }
bool getHour12() { return hour12 != 0; }
bool getFrontlightManualMode() { return frontlightManualMode != 0; }
int getFrontlightIntensityPercent() { return frontlightIntensityPercent; }
bool getWeatherEnabled() { return weatherOn != 0; }
int getLanguage() { return language; }
bool getUseFahrenheit() { return useFahrenheit != 0; }
bool getInvertColors() { return invertColors != 0; }

bool isEditingFrontlightIntensity() {
  return editing && valueForIndex(selectedIndex) == &frontlightIntensityPercent;
}
int getFrontlightIntensityPreviewPercent() { return draftValue; }

int clampChannel(int value) {
  if (value < 0) return 0;
  if (value > 255) return 255;
  return value;
}

int getFrontlightChannel(int channel) {
  if (channel == 0) return frontR;
  if (channel == 1) return frontG;
  if (channel == 2) return frontB;
  return 0;
}

void setFrontlightChannel(int channel, int value) {
  value = clampChannel(value);
  if (channel == 0) frontR = value;
  else if (channel == 1) frontG = value;
  else if (channel == 2) frontB = value;
  else return;
  frontPreviewChannel = -1;
  persist();
}

void previewFrontlightChannel(int channel, int value) {
  if (channel < 0 || channel > 2) {
    frontPreviewChannel = -1;
    return;
  }
  frontPreviewChannel = channel;
  frontPreviewValue = clampChannel(value);
}

void clearFrontlightChannelPreview() { frontPreviewChannel = -1; }

void factoryReset() {
  // `migrated` stays, so the next boot does not copy the old namespace back.
  prefs.clear();
  prefs.putUChar("migrated", 1);
  Preferences old;
  if (old.begin("paperwake", false)) {
    old.clear();
    old.end();
  }
  ESP.restart();
}

void getFrontlightRgb(int *red, int *green, int *blue) {
  *red = frontR;
  *green = frontG;
  *blue = frontB;
  if (frontPreviewChannel == 0) *red = frontPreviewValue;
  else if (frontPreviewChannel == 1) *green = frontPreviewValue;
  else if (frontPreviewChannel == 2) *blue = frontPreviewValue;
}

bool isEditingFrontlightColor() { return frontPreviewChannel >= 0; }

void readClockPrefs(ClockPrefs &out) {
  out.frontlight = frontlightIntensityPercent;
  out.frontMode = frontlightManualMode;
  out.frontR = frontR;
  out.frontG = frontG;
  out.frontB = frontB;
  out.timezone = utcOffsetHours;
  out.dst = dstRule;
  out.hour12 = hour12;
  out.weather = weatherOn;
  out.language = language;
  out.fahrenheit = useFahrenheit;
  out.invert = invertColors;
}

bool writeClockPrefs(const ClockPrefs &in, bool *redraw) {
  int front = in.frontlight;
  if (front < 10) front = 10;
  if (front > 100) front = 100;
  front = ((front + 5) / 10) * 10;
  if (front < 10) front = 10;
  if (front > 100) front = 100;
  int mode = in.frontMode ? 1 : 0;
  int red = in.frontR;
  int green = in.frontG;
  int blue = in.frontB;
  if (red < 0) red = 0;
  if (red > 255) red = 255;
  if (green < 0) green = 0;
  if (green > 255) green = 255;
  if (blue < 0) blue = 0;
  if (blue > 255) blue = 255;
  int tz = in.timezone;
  if (tz < -12) tz = -12;
  if (tz > 14) tz = 14;
  int dst = in.dst;
  if (dst < 0 || dst > 5) dst = 1;
  int h12 = in.hour12 ? 1 : 0;
  int weather = in.weather ? 1 : 0;
  int lang = in.language;
  if (lang < 0 || lang >= kLanguageCount) lang = 0;
  int units = in.fahrenheit ? 1 : 0;
  int invert = in.invert ? 1 : 0;
  bool timeChanged = tz != utcOffsetHours || dst != dstRule;
  bool langChanged = lang != language;
  bool invertChanged = invert != invertColors;
  editing = false;
  frontlightIntensityPercent = front;
  frontlightManualMode = mode;
  frontR = red;
  frontG = green;
  frontB = blue;
  utcOffsetHours = tz;
  dstRule = dst;
  hour12 = h12;
  weatherOn = weather;
  language = lang;
  useFahrenheit = units;
  invertColors = invert;
  persist();
  if (langChanged) rebuildKeyboard();
  if (redraw) *redraw = langChanged || invertChanged;
  return timeChanged;
}
