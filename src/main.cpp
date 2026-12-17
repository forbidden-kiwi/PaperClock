#include <Arduino.h>

#include "Controls.h"
#include "EpaperDisplay.h"
#include "Light.h"
#include "NvsStore.h"
#include "Ota.h"
#include "UiText.h"
#include "PinConfig.h"
#include "SettingsMenu.h"
#include "TimeSync.h"
#include "UpdatePortal.h"
#include "Version.h"
#include "Weather.h"
#include "WifiSetup.h"

namespace {

constexpr unsigned long kFullRefreshIntervalMs = 60UL * 60UL * 1000UL;
constexpr unsigned long kTimeTickIntervalMs = 1000;
constexpr unsigned long kWifiSetupConnectedDisplayMs = 2000;
constexpr unsigned long kSettingsIdleMs = 10000;
constexpr int kMaxSsids = 20;
constexpr int kMaxPassword = 64;
constexpr int kMaxCity = 32;

enum class Mode { CLOCK, SETTINGS, COLOR, WIFI_SETUP, ENTRY, UPDATE };
enum class UpdateView { Portal, Clock };
enum class InputKind { Language, SetupChoice, SsidList, Password, City, PlaceList, ResetConfirm, FactoryConfirm };

Mode mode = Mode::CLOCK;
UpdateView updateView = UpdateView::Clock;
int updateIndex = 0;
bool updatePartial = false;
bool updateResultDrawn = false;
int updateShownProgress = -1;
InputKind inputKind = InputKind::SetupChoice;
bool inputCancelable = true;
bool cityFromWifi = false;
bool textEntryPartial = false;
bool choicePartial = false;
bool ssidPartial = false;

bool wifiSetupCancelable = false;
bool wifiSetupShowingConnected = false;
unsigned long wifiSetupConnectedAtMillis = 0;
unsigned long settingsIdleMs = 0;

int lastDrawnMinute = -1;
bool lastDrawnWifiConnected = true;
int lastDrawnWeatherIcon = -2;
int lastDrawnWeatherTemp = -999;
unsigned long lastFullRefreshMillis = 0;
unsigned long lastTimeTickMillis = 0;

String ssids[kMaxSsids];
int ssidCount = 0;
int ssidIndex = 0;
int choiceIndex = 0;

char entry[kMaxPassword + 1];
int entryLen = 0;
int keyIndex = 0;
bool keyUpper = false;
bool cityDirty = false;
unsigned long cityEditMs = 0;
bool cityHintShown = false;
char cityHint[64] = {0};
PlaceHit placeHits[4];
int placeHitCount = 0;
bool placeListWaiting = false;
int lastChoiceIndex = 0;
String savedPassword;

void rememberFace(const struct tm &now) {
  lastDrawnMinute = now.tm_min;
  lastDrawnWifiConnected = isWifiConnected();
  lastDrawnWeatherIcon = weatherHasReading() ? weatherIconId() : -1;
  lastDrawnWeatherTemp = weatherHasReading() ? weatherDisplayTenths() : -10000;
  lastFullRefreshMillis = millis();
}

void showClock(const struct tm &now) {
  mode = Mode::CLOCK;
  drawFullClockFace(now);
  rememberFace(now);
}

int colorIndex = 0;
bool colorEditing = false;
int colorDraft = 0;

void showColorScreen(bool partial) {
  int red = getFrontlightChannel(0);
  int green = getFrontlightChannel(1);
  int blue = getFrontlightChannel(2);
  if (colorEditing) {
    if (colorIndex == 0) red = colorDraft;
    else if (colorIndex == 1) green = colorDraft;
    else blue = colorDraft;
  }
  drawColorScreen(colorIndex, colorEditing, red, green, blue, partial);
}

void openColorScreen() {
  mode = Mode::COLOR;
  colorIndex = 0;
  colorEditing = false;
  clearFrontlightChannelPreview();
  setFrontlightColorHold(true);
  showColorScreen(false);
}

void showSettings() {
  mode = Mode::SETTINGS;
  settingsIdleMs = millis();
  drawSettingsScreen();
}

void showTextEntry(int previous, bool valueChanged, bool caseChanged) {
  const char *title = text(inputKind == InputKind::City ? TextId::Place : TextId::Password);
  bool clearable = inputKind == InputKind::City;
  if (!textEntryPartial) {
    drawTextEntryScreen(title, entry, keyIndex, keyUpper, clearable);
    textEntryPartial = true;
    return;
  }
  if (caseChanged) updateTextEntryCase(keyIndex, keyUpper);
  else updateTextEntrySelection(entry, previous, keyIndex, keyUpper, valueChanged, clearable);
}

void startEntry(bool city, const char *initialDisplay) {
  entryLen = 0;
  entry[0] = '\0';
  keyIndex = 0;
  keyUpper = false;
  textEntryPartial = false;
  int limit = city ? kMaxCity : kMaxPassword;
  if (initialDisplay) {
    while (initialDisplay[entryLen] && entryLen < limit) {
      entry[entryLen] = initialDisplay[entryLen];
      entryLen++;
    }
    entry[entryLen] = '\0';
  }
}

void redrawInput() {
  if (inputKind == InputKind::Language) {
    drawLanguageScreen(choiceIndex, choicePartial, lastChoiceIndex);
    choicePartial = true;
    lastChoiceIndex = choiceIndex;
  } else if (inputKind == InputKind::SetupChoice) {
    drawChoiceScreen(text(TextId::Setup), text(TextId::Portal), text(TextId::Here), choiceIndex, choicePartial);
    choicePartial = true;
  } else if (inputKind == InputKind::ResetConfirm) {
    drawChoiceScreen(text(TextId::Reset), text(TextId::Yes), text(TextId::No), choiceIndex, choicePartial);
    choicePartial = true;
  } else if (inputKind == InputKind::FactoryConfirm) {
    drawChoiceScreen(text(TextId::Factory), text(TextId::Yes), text(TextId::No), choiceIndex, choicePartial);
    choicePartial = true;
  } else if (inputKind == InputKind::SsidList) {
    if (ssidCount == 0) {
      drawSsidScreen(text(TextId::NoNetworks), "", ssidPartial);
    } else {
      char counter[16];
      snprintf(counter, sizeof(counter), "%d/%d", ssidIndex + 1, ssidCount);
      drawSsidScreen(toDisplay(ssids[ssidIndex].c_str()), counter, ssidPartial);
    }
    ssidPartial = true;
  } else if (inputKind == InputKind::PlaceList) {
    const char *rows[4];
    char storage[4][64];
    int shown = 0;
    if (placeListWaiting) {
      rows[0] = text(TextId::Waiting);
      shown = 1;
    } else {
      shown = placeHitCount;
      if (shown > 4) shown = 4;
      for (int i = 0; i < shown; i++) {
        strncpy(storage[i], toDisplay(placeHits[i].label), sizeof(storage[i]) - 1);
        storage[i][sizeof(storage[i]) - 1] = '\0';
        rows[i] = storage[i];
      }
    }
    drawPlaceList(text(TextId::Place), rows, shown, placeListWaiting ? -1 : choiceIndex, choicePartial);
    choicePartial = true;
  } else {
    showTextEntry(keyIndex, false, false);
  }
}

void armCitySearch() {
  cityHint[0] = '\0';
  cityHintShown = false;
  cityDirty = true;
  cityEditMs = millis() - 500;
}

void noteCityEdit() {
  cityDirty = true;
  cityEditMs = millis();
  if (cityHintShown && textEntryPartial) {
    cityHint[0] = '\0';
    cityHintShown = false;
    updateCitySuggestion("");
  }
}

void openLanguage(bool cancelable) {
  mode = Mode::ENTRY;
  inputKind = InputKind::Language;
  inputCancelable = cancelable;
  choiceIndex = getLanguage();
  if (choiceIndex < 0 || choiceIndex >= kLanguageCount) choiceIndex = 0;
  choicePartial = false;
  redrawInput();
}

void openInput(InputKind kind, bool cancelable, int initialChoice = 0) {
  mode = Mode::ENTRY;
  inputKind = kind;
  inputCancelable = cancelable;
  choiceIndex = initialChoice;
  choicePartial = false;
  ssidPartial = false;
  redrawInput();
}

const char *otaErrorText(const char *code) {
  if (!code || !code[0]) return "";
  if (strcmp(code, "no release") == 0) return text(TextId::NoRelease);
  if (strcmp(code, "no asset") == 0) return text(TextId::NoAsset);
  if (strcmp(code, "http") == 0) return text(TextId::NetError);
  if (strcmp(code, "https") == 0) return text(TextId::HttpsOnly);
  if (strcmp(code, "busy") == 0) return text(TextId::Busy);
  if (strcmp(code, "size") == 0) return text(TextId::TooBig);
  if (strcmp(code, "write") == 0) return text(TextId::WriteFail);
  if (strcmp(code, "mismatch") == 0) return text(TextId::WrongFile);
  return code;
}

void formatUpdateStatus(const OtaSnapshot &shot, char *out, int cap) {
  if (shot.phase == OtaPhase::Checking || shot.phase == OtaPhase::Idle) {
    snprintf(out, cap, "%s", text(TextId::Waiting));
  } else if (shot.error[0]) {
    snprintf(out, cap, "%s", otaErrorText(shot.error));
  } else if (shot.available) {
    snprintf(out, cap, "%s  %s", shot.latest, shot.published);
  } else {
    snprintf(out, cap, "%s", text(TextId::UpToDate));
  }
}

// The line under the installed-version capsule. A newer release is
// named there; every other result stays a short status.
void formatClockReleaseLine(const OtaSnapshot &shot, char *out, int cap) {
  if (shot.phase != OtaPhase::Checking && shot.phase != OtaPhase::Idle && !shot.error[0] &&
      shot.available) {
    snprintf(out, cap, "%s: %s", text(TextId::Newer), shot.latest);
    return;
  }
  formatUpdateStatus(shot, out, cap);
}

void showUpdateClock() {
  updateView = UpdateView::Clock;
  updateIndex = 0;
  updatePartial = false;
  updateResultDrawn = false;
  updateShownProgress = -1;
  otaRequestCheck();
  drawUpdateClock(kFirmwareVersion, __DATE__, text(TextId::Waiting), 0, false);
  updatePartial = true;
}

void showUpdatePortal() {
  updateView = UpdateView::Portal;
  updateShownProgress = -1;
  updateResultDrawn = false;
  beginUpdatePortal();
  otaRequestCheck();
  drawUpdateAccess(text(TextId::UpdatePhone), updatePortalLine1().c_str(), updatePortalLine2().c_str(),
                   updatePortalQrPayload().c_str(), text(TextId::Waiting));
}

bool serviceUpdateProgress() {
  OtaSnapshot shot;
  otaCopy(&shot);
  if (shot.phase != OtaPhase::Downloading && shot.phase != OtaPhase::Done) return false;
  int shown = shot.phase == OtaPhase::Done ? 100 : (shot.progress / 5) * 5;
  if (shown != updateShownProgress) {
    drawUpdateProgress(shown, updateShownProgress < 0);
    updateShownProgress = shown;
  }
  if (shot.phase == OtaPhase::Done) {
    delay(600);
    ESP.restart();
  }
  return true;
}

void refreshUpdatePortalResult() {
  if (updateView != UpdateView::Portal || updateResultDrawn) return;
  OtaSnapshot shot;
  otaCopy(&shot);
  if (shot.phase == OtaPhase::Idle || shot.phase == OtaPhase::Checking || shot.phase == OtaPhase::Downloading) return;
  char status[64];
  formatUpdateStatus(shot, status, sizeof(status));
  updateUpdateAccessStatus(text(TextId::UpdatePhone), updatePortalLine2().length() > 0, status);
  updateResultDrawn = true;
}

void refreshUpdateClockResult() {
  if (updateView != UpdateView::Clock || updateResultDrawn) return;
  OtaSnapshot shot;
  otaCopy(&shot);
  if (shot.phase == OtaPhase::Idle || shot.phase == OtaPhase::Checking || shot.phase == OtaPhase::Downloading) return;
  char status[64];
  formatClockReleaseLine(shot, status, sizeof(status));
  updateUpdateClockStatus(status);
  updateResultDrawn = true;
}

void moveUpdateSelection(int steps) {
  if (steps == 0 || updateView != UpdateView::Clock) return;
  int previous = updateIndex;
  int dir = steps > 0 ? 1 : -1;
  int count = steps > 0 ? steps : -steps;
  for (int i = 0; i < count; i++) updateIndex = (updateIndex + dir + 2) % 2;
  if (updateIndex == previous) return;
  OtaSnapshot shot;
  otaCopy(&shot);
  char status[64];
  formatClockReleaseLine(shot, status, sizeof(status));
  drawUpdateClock(kFirmwareVersion, __DATE__, status, updateIndex, true);
}

void beginPortal(bool cancelable) {
  mode = Mode::WIFI_SETUP;
  wifiSetupCancelable = cancelable;
  wifiSetupShowingConnected = false;
  beginWifiSetup();
  drawWifiSetupScreen();
}

void beginOnDeviceScan() {
  drawSsidScreen(text(TextId::Waiting), "");
  inputKind = InputKind::SsidList;
  ssidCount = scanWifiSsids(ssids, kMaxSsids);
  ssidIndex = 0;
  mode = Mode::ENTRY;
  ssidPartial = true;
  redrawInput();
}

void leaveAfterCity() {
  if (cityFromWifi) {
    struct tm now;
    if (getCurrentTime(now)) showClock(now);
    else openInput(InputKind::SetupChoice, inputCancelable);
    return;
  }
  showSettings();
}

void acceptTypedCity() {
  weatherSetCity(fromDisplay(entry));
  leaveAfterCity();
}

void acceptPlace(const PlaceHit &hit) {
  weatherSetPlace(hit.label, hit.lat, hit.lon);
  leaveAfterCity();
}

void openPlaceList() {
  inputKind = InputKind::PlaceList;
  choiceIndex = 0;
  choicePartial = false;
  mode = Mode::ENTRY;
  redrawInput();
}

void finishConnect(const String &ssid, const String &password, const String &cityUtf8) {
  drawChoiceScreen(text(TextId::Connecting), "", "", -1);
  bool ok = ssid.length() && connectToNetwork(ssid, password, 15000);
  PlaceHit hits[4];
  int found = 0;
  if (ok && cityUtf8.length() >= 2) found = placeSearchAwait(cityUtf8, hits, 4);
  if (ok) syncTime();
  if (found > 1) {
    placeHitCount = found;
    for (int i = 0; i < found; i++) placeHits[i] = hits[i];
    placeListWaiting = false;
    openPlaceList();
    return;
  }
  if (found == 1) weatherSetPlace(hits[0].label, hits[0].lat, hits[0].lon);
  else if (cityUtf8.length()) weatherSetCity(cityUtf8);
  struct tm now;
  if (ok && getCurrentTime(now)) {
    showClock(now);
    return;
  }
  openInput(InputKind::SetupChoice, inputCancelable);
}

void confirmText();

void selectCurrent() {
  if (inputKind == InputKind::Language) {
    setLanguage(choiceIndex);
    openInput(InputKind::SetupChoice, inputCancelable);
  } else if (inputKind == InputKind::SetupChoice) {
    if (choiceIndex == 0) beginPortal(inputCancelable);
    else beginOnDeviceScan();
  } else if (inputKind == InputKind::ResetConfirm) {
    if (choiceIndex == 0) clearWifiCredentials();
    showSettings();
  } else if (inputKind == InputKind::FactoryConfirm) {
    if (choiceIndex == 0) factoryReset();
    showSettings();
  } else if (inputKind == InputKind::SsidList) {
    if (ssidCount == 0) return;
    cityFromWifi = true;
    inputKind = InputKind::Password;
    startEntry(false, "");
    redrawInput();
  } else {
    confirmText();
  }
}

void confirmText() {
  if (inputKind == InputKind::Password) {
    savedPassword = fromDisplay(entry);
    inputKind = InputKind::City;
    startEntry(true, toDisplay(weatherCityUtf8().c_str()));
    armCitySearch();
    redrawInput();
    return;
  }
  String city = fromDisplay(entry);
  city.trim();
  if (cityFromWifi && !isWifiConnected()) {
    String ssid = (ssidIndex >= 0 && ssidIndex < ssidCount) ? ssids[ssidIndex] : String();
    finishConnect(ssid, savedPassword, city);
    return;
  }
  if (city.length() < 2 || !isWifiConnected()) {
    acceptTypedCity();
    return;
  }
  if (!placeSearchReady(city)) {
    placeSearchRequest(city);
    placeListWaiting = true;
    placeHitCount = 0;
    openPlaceList();
    return;
  }
  placeHitCount = placeSearchCopy(placeHits, 4);
  placeListWaiting = false;
  if (placeHitCount > 1) openPlaceList();
  else if (placeHitCount == 1) acceptPlace(placeHits[0]);
  else acceptTypedCity();
}

void showCityHint(const char *utf8) {
  const char *next = utf8 ? utf8 : "";
  if (strcmp(cityHint, next) == 0) return;
  strncpy(cityHint, next, sizeof(cityHint) - 1);
  cityHint[sizeof(cityHint) - 1] = '\0';
  cityHintShown = cityHint[0] != '\0';
  if (textEntryPartial) updateCitySuggestion(cityHint);
}

void serviceCitySearch() {
  if (inputKind != InputKind::City && inputKind != InputKind::PlaceList) return;
  String query = fromDisplay(entry);
  query.trim();
  if (inputKind == InputKind::City) {
    if (!isWifiConnected()) return;
    if (cityDirty && millis() - cityEditMs >= 500) {
      cityDirty = false;
      if (query.length() >= 2) placeSearchRequest(query);
      else showCityHint("");
    }
    if (query.length() >= 2 && placeSearchReady(query)) {
      PlaceHit hits[4];
      int found = placeSearchCopy(hits, 4);
      char hint[64];
      hint[0] = '\0';
      if (found == 1) snprintf(hint, sizeof(hint), "%s", hits[0].label);
      else if (found > 1) snprintf(hint, sizeof(hint), "%s +%d", hits[0].label, found - 1);
      showCityHint(hint);
    }
    return;
  }
  if (!placeListWaiting || !isWifiConnected() || !placeSearchReady(query)) return;
  placeListWaiting = false;
  placeHitCount = placeSearchCopy(placeHits, 4);
  choiceIndex = 0;
  choicePartial = false;
  if (placeHitCount > 1) redrawInput();
  else if (placeHitCount == 1) acceptPlace(placeHits[0]);
  else acceptTypedCity();
}

void stepBack() {
  if (inputKind == InputKind::Language) return;
  if (inputKind == InputKind::SetupChoice || inputKind == InputKind::ResetConfirm ||
      inputKind == InputKind::FactoryConfirm) {
    if (inputCancelable) showSettings();
    else if (inputKind == InputKind::SetupChoice) openLanguage(false);
    return;
  }
  if (inputKind == InputKind::SsidList) {
    openInput(InputKind::SetupChoice, inputCancelable);
    return;
  }
  if (inputKind == InputKind::Password) {
    inputKind = InputKind::SsidList;
    ssidPartial = false;
    redrawInput();
    return;
  }
  if (inputKind == InputKind::PlaceList) {
    inputKind = InputKind::City;
    textEntryPartial = false;
    placeListWaiting = false;
    armCitySearch();
    redrawInput();
    return;
  }
  if (cityFromWifi) {
    inputKind = InputKind::Password;
    startEntry(false, toDisplay(savedPassword.c_str()));
    redrawInput();
  } else if (inputCancelable) {
    showSettings();
  }
}

void moveInput(int delta) {
  if (delta == 0) return;
  if (inputKind == InputKind::Language) {
    choiceIndex = (choiceIndex + delta) % kLanguageCount;
    if (choiceIndex < 0) choiceIndex += kLanguageCount;
  } else if (inputKind == InputKind::SetupChoice || inputKind == InputKind::ResetConfirm ||
             inputKind == InputKind::FactoryConfirm) {
    choiceIndex = (choiceIndex + delta) % 2;
    if (choiceIndex < 0) choiceIndex += 2;
  } else if (inputKind == InputKind::SsidList) {
    if (ssidCount == 0) return;
    ssidIndex = (ssidIndex + delta) % ssidCount;
    if (ssidIndex < 0) ssidIndex += ssidCount;
  } else if (inputKind == InputKind::PlaceList) {
    if (placeListWaiting || placeHitCount <= 0) return;
    choiceIndex = (choiceIndex + delta) % placeHitCount;
    if (choiceIndex < 0) choiceIndex += placeHitCount;
  } else {
    int previous = keyIndex;
    int total = keyboardCharCount() + (inputKind == InputKind::City ? 4 : 3);
    keyIndex = (keyIndex + delta) % total;
    if (keyIndex < 0) keyIndex += total;
    showTextEntry(previous, false, false);
    return;
  }
  redrawInput();
}

void insertKey() {
  int count = keyboardCharCount();
  int limit = inputKind == InputKind::City ? kMaxCity : kMaxPassword;
  int previous = keyIndex;
  bool valueChanged = false;
  bool caseChanged = false;
  if (keyIndex < count) {
    if (entryLen < limit) {
      entry[entryLen++] = keyboardChars(keyUpper)[keyIndex];
      entry[entryLen] = '\0';
      valueChanged = true;
      if (inputKind == InputKind::City) noteCityEdit();
    }
  } else if (keyIndex == count) {
    keyUpper = !keyUpper;
    caseChanged = true;
  } else if (keyIndex == count + 1) {
    if (entryLen > 0) {
      entry[--entryLen] = '\0';
      valueChanged = true;
      if (inputKind == InputKind::City) noteCityEdit();
    }
  } else if (inputKind == InputKind::City && keyIndex == count + 3) {
    if (entryLen > 0) {
      entryLen = 0;
      entry[0] = '\0';
      valueChanged = true;
      noteCityEdit();
    }
  } else {
    confirmText();
    return;
  }
  if (valueChanged || caseChanged) showTextEntry(previous, valueChanged, caseChanged);
}

void commitEditAndRefresh() {
  int index = getSettingsSelectedIndex();
  TextId label = getSettingsItem(index).label;
  settingsCommitEdit();
  if (label == TextId::Timezone || label == TextId::Dst) syncTime();
  // Inverting flips every pixel, so the open screen has to be drawn again.
  if (label == TextId::Language || label == TextId::Invert) drawSettingsScreen();
  else updateSettingsRowPartial(index);
}

void leaveToClockIfPossible() {
  struct tm now;
  if (getCurrentTime(now)) showClock(now);
}

void refreshClockFace(const struct tm &now, bool forceFull) {
  bool due = forceFull || lastDrawnMinute == -1 ||
             millis() - lastFullRefreshMillis >= kFullRefreshIntervalMs;
  if (due) {
    drawFullClockFace(now);
    rememberFace(now);
    return;
  }
  if (now.tm_min != lastDrawnMinute) {
    updateTimePartial(now);
    lastDrawnMinute = now.tm_min;
  }
  bool wifiConnected = isWifiConnected();
  if (wifiConnected != lastDrawnWifiConnected) {
    updateWifiIconPartial(wifiConnected);
    lastDrawnWifiConnected = wifiConnected;
  }
  int icon = weatherHasReading() ? weatherIconId() : -1;
  int temp = weatherHasReading() ? weatherDisplayTenths() : -10000;
  if (icon != lastDrawnWeatherIcon || temp != lastDrawnWeatherTemp) {
    updateWeatherPartial();
    lastDrawnWeatherIcon = icon;
    lastDrawnWeatherTemp = temp;
  }
}

} // namespace

void setup() {
  Serial.begin(115200);
  pinMode(POWER_LED, OUTPUT);
  digitalWrite(POWER_LED, LOW);

  initDisplay();
  otaMarkValid();
  migrateNvsNamespace();
  initSettingsMenu();
  drawBootLogo();
  initControls();
  initWeather();
  beginWifiAndTime();
  initOta();
  initLight();

  struct tm now;
  if (getCurrentTime(now)) {
    showClock(now);
  } else {
    openLanguage(false);
  }
}

void loop() {
  int upSteps = rotateUpSteps();
  int downSteps = rotateDownSteps();
  // Press edge is consumed and ignored. A tap is the short release,
  // a hold is the long press, and the two never both fire.
  (void)rotateConfPressed();
  bool confLong = rotateConfLongPressed();
  bool confShort = rotateConfShortReleased();

  bool timeTick = millis() - lastTimeTickMillis >= kTimeTickIntervalMs;
  if (timeTick) {
    lastTimeTickMillis = millis();
    bool scanning = mode == Mode::ENTRY && inputKind == InputKind::SsidList;
    bool pickingCity = mode == Mode::ENTRY &&
                       (inputKind == InputKind::City || inputKind == InputKind::PlaceList);
    if (mode != Mode::WIFI_SETUP && mode != Mode::UPDATE && !scanning && !pickingCity) {
      maintainWifiAndTime();
      maintainWeather();
    }
  }

  if (mode == Mode::WIFI_SETUP) {
    handleWifiSetup();
    if (isWifiSetupConnected() && isWifiSetupPlaceSettled()) {
      if (!wifiSetupShowingConnected) {
        wifiSetupShowingConnected = true;
        wifiSetupConnectedAtMillis = millis();
      } else if (wifiSetupHasCity() || millis() - wifiSetupConnectedAtMillis >= kWifiSetupConnectedDisplayMs) {
        bool cancelable = wifiSetupCancelable;
        wifiSetupShowingConnected = false;
        endWifiSetup();
        syncTime();
        struct tm now;
        if (getCurrentTime(now)) showClock(now);
        else openInput(InputKind::SetupChoice, cancelable);
      }
    } else if (wifiSetupCancelable && confLong) {
      endWifiSetup();
      showSettings();
    }
    updateLight(true);
    return;
  }

  if (mode == Mode::ENTRY) {
    serviceCitySearch();
    if (mode != Mode::ENTRY) {
      updateLight(true);
      delay(10);
      return;
    }
    moveInput(upSteps - downSteps);
    if (inputKind == InputKind::Password || inputKind == InputKind::City) {
      if (confShort) insertKey();
      else if (confLong) stepBack();
    } else if (inputKind == InputKind::PlaceList) {
      if (!placeListWaiting && confShort && choiceIndex >= 0 && choiceIndex < placeHitCount) {
        acceptPlace(placeHits[choiceIndex]);
      } else if (confLong) {
        stepBack();
      }
    } else if (confShort) {
      selectCurrent();
    } else if (confLong) {
      stepBack();
    }
    updateLight(true);
    delay(10);
    return;
  }

  if (mode == Mode::UPDATE) {
    if (updateView == UpdateView::Portal) {
      handleUpdatePortal();
      if (updatePortalTakeRedraw()) {
        OtaSnapshot shot;
        otaCopy(&shot);
        char status[64];
        formatUpdateStatus(shot, status, sizeof(status));
        drawUpdateAccess(text(TextId::UpdatePhone), updatePortalLine1().c_str(),
                         updatePortalLine2().c_str(), updatePortalQrPayload().c_str(), status);
        if (shot.phase != OtaPhase::Idle && shot.phase != OtaPhase::Checking &&
            shot.phase != OtaPhase::Downloading) {
          updateResultDrawn = true;
        }
      }
    }
    if (serviceUpdateProgress()) {
      updateLight(true);
      delay(10);
      return;
    }
    refreshUpdatePortalResult();
    refreshUpdateClockResult();
    if (upSteps || downSteps) {
      moveUpdateSelection(upSteps - downSteps);
    } else if (confShort) {
      if (updateView == UpdateView::Clock) {
        bool started = updateIndex == 0 ? otaStartInstall() : otaStartReinstall();
        if (!started) {
          OtaSnapshot shot;
          otaCopy(&shot);
          char status[64];
          if (!shot.error[0]) snprintf(status, sizeof(status), "%s", text(TextId::NoAsset));
          else formatClockReleaseLine(shot, status, sizeof(status));
          updateUpdateClockStatus(status);
        } else {
          updateShownProgress = -1;
        }
      }
    } else if (confLong && !otaBusy()) {
      if (updateView == UpdateView::Portal) endUpdatePortal();
      showSettings();
    }
    updateLight(true);
    delay(10);
    return;
  }

  if (mode == Mode::COLOR) {
    if (colorEditing) {
      // Clockwise raises the channel. A slow click steps by 1, a fast
      // turn jumps by 15, and the value stops at 0 and 255.
      int delta = upSteps ? -upSteps : downSteps;
      if (delta != 0) delta = -delta;
      if (delta != 0 && rotateStepWasFast()) delta *= 15;
      if (delta != 0) {
        colorDraft += delta;
        if (colorDraft < 0) colorDraft = 0;
        if (colorDraft > 255) colorDraft = 255;
        previewFrontlightChannel(colorIndex, colorDraft);
        showColorScreen(true);
      } else if (confShort) {
        setFrontlightChannel(colorIndex, colorDraft);
        colorEditing = false;
        showColorScreen(true);
      } else if (confLong) {
        clearFrontlightChannelPreview();
        colorEditing = false;
        showColorScreen(true);
      }
    } else if (upSteps || downSteps) {
      int next = colorIndex + (upSteps ? upSteps : -downSteps);
      if (next < 0) next = 0;
      if (next > 2) next = 2;
      if (next != colorIndex) {
        colorIndex = next;
        showColorScreen(true);
      }
    } else if (confShort) {
      colorDraft = getFrontlightChannel(colorIndex);
      colorEditing = true;
      previewFrontlightChannel(colorIndex, colorDraft);
      showColorScreen(true);
    } else if (confLong) {
      clearFrontlightChannelPreview();
      setFrontlightColorHold(false);
      showSettings();
    }
    updateLight(true);
    delay(10);
    return;
  }

  if (mode == Mode::SETTINGS) {
    if (isSettingsEditing()) {
      int index = getSettingsSelectedIndex();
      // Clockwise is upSteps. Values step down in that direction, except
      // a percentage and the time zone, which grow as the knob turns clockwise.
      int delta = upSteps ? -upSteps : downSteps;
      ValueStyle style = getSettingsItem(index).style;
      if (delta != 0 && (style == ValueStyle::Number || style == ValueStyle::Utc)) delta = -delta;
      if (delta != 0) {
        settingsAdjustDraft(delta);
        updateSettingsRowPartial(index);
      } else if (confShort) {
        commitEditAndRefresh();
        settingsIdleMs = millis();
      } else if (confLong) {
        settingsCancelEdit();
        updateSettingsRowPartial(index);
        settingsIdleMs = millis();
      }
    } else if (upSteps || downSteps) {
      settingsIdleMs = millis();
      int previousIndex = getSettingsSelectedIndex();
      SettingCategory previousCategory = getSettingsItem(previousIndex).category;
      if (upSteps) {
        for (int i = 0; i < upSteps; i++) settingsSelectNext();
      } else {
        for (int i = 0; i < downSteps; i++) settingsSelectPrev();
      }
      if (getSettingsItem(getSettingsSelectedIndex()).category != previousCategory) {
        updateSettingsTabsPartial();
        updateSettingsRowsAreaPartial();
      } else {
        updateSettingsTwoRowsPartial(previousIndex, getSettingsSelectedIndex());
      }
    } else if (confShort) {
      settingsIdleMs = millis();
      const SettingItem &item = getSettingsItem(getSettingsSelectedIndex());
      if (item.type == SettingType::Action) {
        if (item.label == TextId::City) {
          cityFromWifi = false;
          startEntry(true, toDisplay(weatherCityUtf8().c_str()));
          armCitySearch();
          openInput(InputKind::City, true);
        } else if (item.label == TextId::Color) {
          openColorScreen();
        } else if (item.label == TextId::Setup) {
          openInput(InputKind::SetupChoice, true);
        } else if (item.label == TextId::Reset) {
          openInput(InputKind::ResetConfirm, true);
        } else if (item.label == TextId::Factory) {
          openInput(InputKind::FactoryConfirm, true, 1);
        } else if (item.label == TextId::UpdatePhone) {
          mode = Mode::UPDATE;
          showUpdatePortal();
        } else if (item.label == TextId::UpdateOta) {
          mode = Mode::UPDATE;
          showUpdateClock();
        }
      } else {
        settingsBeginEdit();
        if (isSettingsEditing()) updateSettingsRowPartial(getSettingsSelectedIndex());
      }
    } else if (confLong) {
      leaveToClockIfPossible();
    } else if (millis() - settingsIdleMs >= kSettingsIdleMs) {
      leaveToClockIfPossible();
    }
    updateLight(true);
    delay(10);
    return;
  }

  struct tm now;
  if (getCurrentTime(now)) {
    if (confLong) {
      showSettings();
    } else {
      if (confShort) triggerFrontlight();
      if (timeTick) refreshClockFace(now, false);
    }
  }

  updateLight(false);
  delay(10);
}
