#include "SettingsMenu.h"

#include <Preferences.h>

#include "NvsStore.h"

namespace {

Preferences prefs;

int frontlightIntensityPercent = 10;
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
    {TextId::Timezone, SettingCategory::Time, SettingType::FunctionalInt, ValueStyle::Utc, -12, 12, 1, ""},
    {TextId::Dst, SettingCategory::Time, SettingType::FunctionalInt, ValueStyle::Dst, 0, 5, 1, ""},
    {TextId::Clock, SettingCategory::Time, SettingType::FunctionalInt, ValueStyle::Hour, 0, 1, 1, ""},
    {TextId::Weather, SettingCategory::Weather, SettingType::FunctionalInt, ValueStyle::OnOff, 0, 1, 1, ""},
    {TextId::City, SettingCategory::Weather, SettingType::Action, ValueStyle::None, 0, 0, 0, ""},
    {TextId::Setup, SettingCategory::WiFi, SettingType::Action, ValueStyle::None, 0, 0, 0, ""},
    {TextId::Reset, SettingCategory::WiFi, SettingType::Action, ValueStyle::None, 0, 0, 0, ""},
    {TextId::Language, SettingCategory::System, SettingType::FunctionalInt, ValueStyle::Language, 0, 11, 1, ""},
    {TextId::Units, SettingCategory::System, SettingType::FunctionalInt, ValueStyle::Units, 0, 1, 1, ""},
    {TextId::Invert, SettingCategory::System, SettingType::FunctionalInt, ValueStyle::OnOff, 0, 1, 1, ""},
    {TextId::Update, SettingCategory::System, SettingType::Action, ValueStyle::None, 0, 0, 0, ""},
};
constexpr int kItemCount = sizeof(kItems) / sizeof(kItems[0]);

int selectedIndex = 0;
bool editing = false;
int draftValue = 0;

int *valueForIndex(int index) {
  switch (index) {
    case 0: return &frontlightIntensityPercent;
    case 1: return &frontlightManualMode;
    case 2: return &utcOffsetHours;
    case 3: return &dstRule;
    case 4: return &hour12;
    case 5: return &weatherOn;
    case 9: return &language;
    case 10: return &useFahrenheit;
    case 11: return &invertColors;
    default: return nullptr;
  }
}

void persist() {
  prefs.putUChar("frontPct", frontlightIntensityPercent);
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
