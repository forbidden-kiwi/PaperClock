#include "EpaperDisplay.h"

#include <ctype.h>

#include <GxEPD2_BW.h>
#include <qrcode.h>
#include <Fonts/GoogleSansCodeSemiBoldClock.h>
#include <Fonts/GoogleSansFlexRegularSmall.h>
#include <Fonts/GoogleSansFlexBoldSmall.h>
#include <Fonts/GoogleSansFlexRegularAlarmTime.h>
#include <Fonts/GoogleSansFlexBoldAlarmTime.h>
#include <Fonts/GoogleSansFlexRegularAlarmCountdown.h>
#include <Fonts/GoogleSansCodeMediumDayNumber.h>
#include <Fonts/GoogleSansFlexSemiBoldWakeTitle.h>
#include <Fonts/GoogleSansFlexMediumWakeSubtitle.h>
#include <Fonts/GoogleSansCodeMediumWakeTime.h>
#include <Fonts/GoogleSansFlexSemiBoldSettingsTitle.h>
#include <Fonts/GoogleSansFlexSemiBoldSettingsTab.h>
#include <Fonts/GoogleSansFlexRegularSettingsTab.h>
#include <Fonts/GoogleSansFlexRegularSettingsRow.h>

#include "PinConfig.h"
#include "ClockLayout.h"
#include "WideFont.h"
#include "Icons.h"
#include "WakeSubtitles.h"
#include "UiText.h"
#include "SettingsMenu.h"
#include "TimeSync.h"
#include "Weather.h"
#include "WeatherIcons.h"
#include "WifiSetup.h"

using namespace ClockLayout;

namespace {

GxEPD2_BW<GxEPD2_579_GDEY0579T93, GxEPD2_579_GDEY0579T93::HEIGHT> display(
    GxEPD2_579_GDEY0579T93(EPD_CS, EPD_DC, EPD_RST, EPD_BUSY));

// Ink is the drawn mark, paper is the empty panel. Inverted swaps them
// so every screen follows the setting without a second draw path.
uint16_t ink() { return getInvertColors() ? GxEPD_WHITE : GxEPD_BLACK; }
uint16_t paper() { return getInvertColors() ? GxEPD_BLACK : GxEPD_WHITE; }

char timeBuf[6];    // "HH:MM", used by the alarm-ringing screen
char hourBuf[3];    // "HH"
char minuteBuf[3];  // "MM"
char monthBuf[10];  // "SEPTEMBER"
char dayBuf[3];     // "21"
char alarmBuf[6];   // "HH:MM"
char countdownBuf[24]; // "23h 59min from now"

// Minutes from `now` until the next occurrence of hour:minute (today
// if still upcoming, tomorrow if already passed or exactly now).
int minutesUntil(const struct tm &now, int hour, int minute) {
  int nowMinutes = now.tm_hour * 60 + now.tm_min;
  int targetMinutes = hour * 60 + minute;
  int delta = targetMinutes - nowMinutes;
  if (delta <= 0) delta += 24 * 60;
  return delta;
}

void formatCountdown(char *buf, size_t bufSize, const struct tm &now, int alarmHour, int alarmMinute) {
  int delta = minutesUntil(now, alarmHour, alarmMinute);
  int hours = delta / 60;
  int minutes = delta % 60;
  if (hours > 0 && minutes > 0) {
    snprintf(buf, bufSize, "%dh %dmin from now", hours, minutes);
  } else if (hours > 0) {
    snprintf(buf, bufSize, "%dh from now", hours);
  } else {
    snprintf(buf, bufSize, "%dmin from now", minutes);
  }
}

// Draws HH, then a hand-drawn round separator, then MM — rather than
// printing a font's own ':' glyph, so the dots are reliably round and
// centered regardless of any particular font's colon metrics. The
// separator/minute position is computed from where the hour text ends
// rather than hardcoded — harmless now that the time font is
// monospace (every digit has the same xAdvance), but keeps this
// correct if a proportional font is ever used again.
char ampmBuf[4];

void formatClock(const struct tm &now) {
  strftime(hourBuf, sizeof(hourBuf), getHour12() ? "%I" : "%H", &now);
  strftime(minuteBuf, sizeof(minuteBuf), "%M", &now);
  ampmBuf[0] = '\0';
  if (getHour12()) strftime(ampmBuf, sizeof(ampmBuf), "%p", &now);
}

void drawBigTimeText() {
  int16_t hourEndX = drawWideText(display, kHourTextX, kClockTimeBaselineY, hourBuf,
                                   GoogleSansCode_SemiBold105pt7b, ink());

  int16_t sepCenterX = hourEndX + kSeparatorGapWidth / 2;
  display.fillCircle(sepCenterX, kSeparatorCenterY - kSeparatorDotSpacing, kSeparatorDotRadius, ink());
  display.fillCircle(sepCenterX, kSeparatorCenterY + kSeparatorDotSpacing, kSeparatorDotRadius, ink());

  int16_t minuteEndX = drawWideText(display, hourEndX + kSeparatorGapWidth, kClockTimeBaselineY, minuteBuf,
                                     GoogleSansCode_SemiBold105pt7b, ink());
  if (ampmBuf[0]) {
    drawWideText(display, minuteEndX + 12, 144, ampmBuf, GoogleSansFlex_Regular13pt7b, ink());
  }
}

void drawWeatherCorner() {
  if (!weatherHasReading()) return;
  display.drawBitmap(kBellIconX, kBellIconY, weatherIconBitmap(weatherIconId()), kWeatherIconSize,
                      kWeatherIconSize, ink());
  int tenths = weatherDisplayTenths();
  bool negative = tenths < 0;
  int absTenths = negative ? -tenths : tenths;
  char whole[8];
  char frac[4];
  snprintf(whole, sizeof(whole), "%d", absTenths / 10);
  snprintf(frac, sizeof(frac), "%d\xB0", absTenths % 10);
  // The 14pt face starts at '0', so the sign and the decimal mark
  // come from the 13pt face, which already has them. Digit ink sits
  // about 9px above the baseline (yOffset -19, height 20); that center
  // is placed on the icon's center so symbol and value share one height.
  constexpr int16_t baseline = kBellIconY + kWeatherIconSize / 2 + 9;
  const char sep[2] = {getLanguage() == 0 ? '.' : ',', '\0'};
  int16_t x = kBellIconX + kWeatherIconSize + 6;
  if (negative) {
    x = drawWideText(display, x, baseline, "-", GoogleSansFlex_Regular13pt7b, ink());
  }
  x = drawWideText(display, x, baseline, whole, GoogleSansFlex_Regular14pt7b, ink());
  x = drawWideText(display, x, baseline, sep, GoogleSansFlex_Regular13pt7b, ink());
  x = drawWideText(display, x, baseline, frac, GoogleSansFlex_Regular14pt7b, ink());
  // C and F are missing from the 14pt face. The 13pt face has them at
  // nearly the same height.
  drawWideText(display, x, baseline, getUseFahrenheit() ? "F" : "C",
               GoogleSansFlex_Regular13pt7b, ink());
}

void toUpper(char *s) {
  for (; *s; ++s) *s = toupper(static_cast<unsigned char>(*s));
}

} // namespace

void initDisplay() {
  pinMode(EPD_PWR, OUTPUT);
  digitalWrite(EPD_PWR, HIGH);
  delay(100);

  SPI.begin(EPD_SCK, -1, EPD_MOSI, EPD_CS);
  display.init(115200);
  display.setRotation(2); // 180°
}

void drawBootLogo() {
  int16_t x = (kScreenW - kBootLogoWidth) / 2;
  int16_t y = (kScreenH - kBootLogoHeight) / 2;

  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(paper());
    display.drawBitmap(x, y, kBootLogoBitmap, kBootLogoWidth, kBootLogoHeight, ink());
  } while (display.nextPage());
}

void drawFullClockFace(const struct tm &now) {
  formatClock(now);
  strftime(dayBuf, sizeof(dayBuf), "%d", &now);

  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawBigTimeText();
    drawWeatherCorner();
    drawWideText(display, kDateMonthX, kDateLabelBaselineY, monthName(now.tm_mon),
                 GoogleSansFlex_Regular12pt7b, ink());
    drawWideText(display, kDateDayX, kDateDayBaselineY, dayBuf,
                 GoogleSansCode_Medium44pt7b, ink());
    if (!isWifiConnected()) {
      display.drawBitmap(kNoWifiIconX, kNoWifiIconY, kNoWifiIconBitmap,
                          kNoWifiIconSize, kNoWifiIconSize, ink());
    }
  } while (display.nextPage());
}

void updateWeatherPartial() {
  display.setPartialWindow(kAlarmIconBoxX, kAlarmIconBoxY, kAlarmIconBoxW, kAlarmIconBoxH);
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawWeatherCorner();
  } while (display.nextPage());
}

void updateTimePartial(const struct tm &now) {
  formatClock(now);

  display.setPartialWindow(kClockTimeBoxX, kClockTimeBoxY, kClockTimeBoxW, kClockTimeBoxH);
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawBigTimeText();
  } while (display.nextPage());
}

void updateAlarmIconPartial(const struct tm &now, int alarmHour, int alarmMinute, bool alarmEnabled, bool bold,
                             bool showCountdown, bool underlineHour) {
  snprintf(alarmBuf, sizeof(alarmBuf), "%02d:%02d", alarmHour, alarmMinute);
  // A disabled alarm has no meaningful "time until" it — gated here,
  // centrally, rather than trusting every call site to only pass
  // showCountdown=true when alarmEnabled is also true.
  bool drawCountdown = showCountdown && alarmEnabled;
  if (drawCountdown) formatCountdown(countdownBuf, sizeof(countdownBuf), now, alarmHour, alarmMinute);

  // Bold glyphs in this font are a bit wider than regular at the same
  // nominal size, which would otherwise make the text visibly hop
  // sideways the moment it turns bold. Center it on the same slot the
  // regular text would occupy. Vertically the two weights' glyph
  // metrics are already symmetric around kAlarmTextBaselineY (see
  // ClockLayout.h), so no separate baseline nudge is needed.
  const WideFont &font = bold ? GoogleSansFlex_Bold14pt7b : GoogleSansFlex_Regular14pt7b;
  int16_t regularWidth = measureWideText(alarmBuf, GoogleSansFlex_Regular14pt7b);
  int16_t actualWidth = measureWideText(alarmBuf, font);
  int16_t startX = kAlarmTextX + (regularWidth - actualWidth) / 2;

  display.setPartialWindow(kAlarmIconBoxX, kAlarmIconBoxY, kAlarmIconBoxW, kAlarmIconBoxH);
  display.firstPage();
  do {
    display.fillScreen(paper());
    display.drawBitmap(kBellIconX, kBellIconY,
                        alarmEnabled ? kBellIconBitmap : kBellDisabledIconBitmap,
                        kBellIconSize, kBellIconSize, ink());
    drawWideText(display, startX, kAlarmTextBaselineY, alarmBuf, font, ink());
    if (bold) {
      // Editing: underline whichever field (hour or minute) rotating
      // the encoder currently adjusts, so it's clear at a glance which
      // mode a prior encoder-button press left it in. "HH:" measured
      // as one string (rather than "HH" + a separately-measured ":")
      // to get the minute field's start position exactly right
      // regardless of any inter-glyph spacing this font applies.
      char hourPart[3];
      snprintf(hourPart, sizeof(hourPart), "%02d", alarmHour);
      char hourAndColon[4];
      snprintf(hourAndColon, sizeof(hourAndColon), "%02d:", alarmHour);
      int16_t hourWidth = measureWideText(hourPart, font);
      int16_t hourAndColonWidth = measureWideText(hourAndColon, font);
      int16_t underlineX = underlineHour ? startX : startX + hourAndColonWidth;
      int16_t underlineW = underlineHour ? hourWidth : (actualWidth - hourAndColonWidth);
      display.fillRect(underlineX, kAlarmTextBaselineY + kAlarmUnderlineOffsetY, underlineW,
                        kAlarmUnderlineThickness, ink());
    }
    if (drawCountdown) {
      drawWideText(display, kAlarmCountdownX, kAlarmCountdownBaselineY, countdownBuf,
                   GoogleSansFlex_Regular9pt7b, ink());
    }
  } while (display.nextPage());
}

namespace {
void drawWakeSleepIcons(int snoozeCount) {
  int count = snoozeCount < kWakeSleepIconMaxCount ? snoozeCount : kWakeSleepIconMaxCount;
  for (int i = 0; i < count; i++) {
    display.drawBitmap(kWakeSleepIconX + i * kWakeSleepIconPitch, kWakeSleepIconY,
                        kSleepIconBitmap, kWakeSleepIconSize, kWakeSleepIconSize, ink());
  }
}

// Fixed for the whole ringing session (evaluated once, when the alarm
// first triggers) — it does not re-evaluate as the ticking clock
// crosses a boundary mid-session.
const char *wakeGreeting(int hour) {
  if (hour >= 5 && hour < 12) return "Good morning!";
  if (hour >= 12 && hour < 18) return "Good afternoon!";
  if (hour >= 18) return "Good evening!";
  return "Goodnight!";
}
} // namespace

void drawAlarmScreen(const struct tm &now, int snoozeCount) {
  strftime(timeBuf, sizeof(timeBuf), "%H:%M", &now);

  // The LED stand-in for sound is driven by main.cpp, not here.

  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(paper());

    drawWideText(display, kWakeTextX, kWakeTitleBaselineY, wakeGreeting(now.tm_hour),
                 GoogleSansFlex_SemiBold33pt7b, ink());
    drawWideText(display, kWakeTextX, kWakeSubtitleBaselineY, kWakeSubtitles[random(kWakeSubtitlesCount)],
                 GoogleSansFlex_Medium21pt7b, ink());
    drawWideText(display, kWakeTextX, kWakeTimeBaselineY, timeBuf,
                 GoogleSansCode_Medium31pt7b, ink());
    drawWakeSleepIcons(snoozeCount);
  } while (display.nextPage());
}

void updateWakeTimePartial(const struct tm &now) {
  strftime(timeBuf, sizeof(timeBuf), "%H:%M", &now);

  display.setPartialWindow(kWakeTimeBoxX, kWakeTimeBoxY, kWakeTimeBoxW, kWakeTimeBoxH);
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawWideText(display, kWakeTextX, kWakeTimeBaselineY, timeBuf,
                 GoogleSansCode_Medium31pt7b, ink());
  } while (display.nextPage());
}

void updateWakeSnoozeIconsPartial(int snoozeCount) {
  display.setPartialWindow(kWakeSleepIconBoxX, kWakeSleepIconBoxY, kWakeSleepIconBoxW, kWakeSleepIconBoxH);
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawWakeSleepIcons(snoozeCount);
  } while (display.nextPage());
}

void updateWifiIconPartial(bool connected) {
  display.setPartialWindow(kNoWifiIconX, kNoWifiIconY, kNoWifiIconSize, kNoWifiIconSize);
  display.firstPage();
  do {
    display.fillScreen(paper());
    if (!connected) {
      display.drawBitmap(kNoWifiIconX, kNoWifiIconY, kNoWifiIconBitmap,
                          kNoWifiIconSize, kNoWifiIconSize, ink());
    }
  } while (display.nextPage());
}

namespace {
// Derived from Figma's measured pill sample (77x30 around "9 min" at
// this font) — see ClockLayout.h.
constexpr int16_t kSettingsPillPaddingX = 10;

// Only the current category's rows are ever visible (max 4, for
// Alarm) — 10 items at the full row pitch would overflow the 272px
// screen entirely. This box comfortably covers up to 4 rows + the
// editing pill's slight overhang, without needing to know exactly how
// many rows the current category has.
constexpr int16_t kSettingsRowsAreaY = 122;
constexpr int16_t kSettingsRowsAreaH = 145;

int16_t settingsRowBoxTopY(int row) { return kSettingsFirstRowBoxTopY + row * kSettingsRowPitch; }
int16_t settingsRowBaseline(int row) { return kSettingsRowBaselineY + row * kSettingsRowPitch; }

// Position of an item within its own category (0-based) — this is
// what actually determines its row's Y position on screen, since only
// one category's items are shown at a time.
int settingsCategoryRow(int index) {
  SettingCategory cat = getSettingsItem(index).category;
  int row = 0;
  for (int i = 0; i < index; i++) {
    if (getSettingsItem(i).category == cat) row++;
  }
  return row;
}

const WideFont &settingsTabFont(bool selected) {
  return selected ? GoogleSansFlex_SemiBold18pt7b : GoogleSansFlex_Regular17pt7b;
}

void drawSettingsTabs() {
  SettingCategory current = getSettingsItem(getSettingsSelectedIndex()).category;
  const SettingCategory order[] = {SettingCategory::Light, SettingCategory::Time, SettingCategory::Weather,
                                    SettingCategory::WiFi, SettingCategory::System};
  const TextId names[] = {TextId::Light, TextId::Time, TextId::Weather, TextId::WiFi, TextId::System};
  int16_t x = kSettingsTabAlarmX;
  for (int i = 0; i < 5; i++) {
    bool selected = current == order[i];
    const char *label = text(names[i]);
    const WideFont &font = settingsTabFont(selected);
    int16_t width = measureWideText(label, font);
    drawWideText(display, x, kSettingsTabBaselineY, label, font, ink());
    if (selected) display.fillRect(x, kSettingsTabBaselineY + 6, width, 2, ink());
    x += width + 16;
  }
}

void drawSettingsRow(int index) {
  const SettingItem &item = getSettingsItem(index);
  int row = settingsCategoryRow(index);
  int16_t baseline = settingsRowBaseline(row);
  bool isSelected = (index == getSettingsSelectedIndex());
  bool editingThis = isSelected && isSettingsEditing();

  // The selector icon only appears on the currently selected row — a
  // plain circle, filled while browsing, outline while editing (the
  // emphasis shifts to the value's black pill once editing starts);
  // other rows show no icon at all, matching the Figma mock. Centered
  // on the row text's own vertical center, not a fixed row-relative
  // offset, so it stays centered regardless of the icon's size.
  if (isSelected) {
    int16_t iconCx = kSettingsIconX + kSettingsIconRadius;
    int16_t iconCy = baseline + kSettingsTextCenterYOffsetFromBaseline;
    if (editingThis) {
      // display.drawCircle() is a 1px ring; draw two concentric ones
      // for a visibly thicker (~2px) outline.
      display.drawCircle(iconCx, iconCy, kSettingsIconRadius, ink());
      display.drawCircle(iconCx, iconCy, kSettingsIconRadius - 1, ink());
    } else {
      display.fillCircle(iconCx, iconCy, kSettingsIconRadius, ink());
    }
  }

  drawWideText(display, kSettingsRowLabelX, baseline, text(item.label), GoogleSansFlex_Regular13pt7b, ink());

  char valueBuf[48];
  valueBuf[0] = '\0';
  const char *valueText = valueBuf;
  if (item.label == TextId::City) {
    String city = weatherCityUtf8();
    if (city.length() > 40) {
      city = city.substring(0, 38);
      while (city.length() && ((unsigned char)city[city.length() - 1] & 0xC0) == 0x80) {
        city.remove(city.length() - 1);
      }
      city += "..";
    }
    valueText = toDisplay(city.c_str());
  } else if (item.type == SettingType::FunctionalInt) {
    int value = editingThis ? getSettingsDraftValue() : getSettingsCurrentValue(index);
    if (item.style == ValueStyle::OnOff) valueText = text(value ? TextId::On : TextId::Off);
    else if (item.style == ValueStyle::AutoManual) valueText = text(value ? TextId::Manual : TextId::Auto);
    else if (item.style == ValueStyle::Utc) snprintf(valueBuf, sizeof(valueBuf), "UTC%+d", value);
    else if (item.style == ValueStyle::Dst) valueText = dstRuleName(value);
    else if (item.style == ValueStyle::Hour) snprintf(valueBuf, sizeof(valueBuf), value ? "12h" : "24h");
    else if (item.style == ValueStyle::Language) valueText = languageName(value);
    else if (item.style == ValueStyle::Units) snprintf(valueBuf, sizeof(valueBuf), value ? "\xB0" "F" : "\xB0" "C");
    else snprintf(valueBuf, sizeof(valueBuf), "%d %s", value, item.unit);
  }

  int16_t valueWidth = measureWideText(valueText, GoogleSansFlex_Regular13pt7b);
  int16_t valueX = kSettingsRowValueRightX - valueWidth;

  if (editingThis && valueText[0]) {
    int16_t pillW = valueWidth + 2 * kSettingsPillPaddingX;
    int16_t pillX = valueX - kSettingsPillPaddingX; // centered on the text, not anchored to its right edge
    int16_t pillCenterY = baseline + kSettingsTextCenterYOffsetFromBaseline;
    int16_t pillY = pillCenterY - kSettingsPillHeight / 2; // centered on the text, not Figma's single sample
    display.fillRoundRect(pillX, pillY, pillW, kSettingsPillHeight, kSettingsPillCornerRadius, ink());
    drawWideText(display, valueX, baseline, valueText, GoogleSansFlex_Regular13pt7b, paper());
  } else if (valueText[0]) {
    drawWideText(display, valueX, baseline, valueText, GoogleSansFlex_Regular13pt7b, ink());
  }
}

void drawSettingsRows() {
  SettingCategory current = getSettingsItem(getSettingsSelectedIndex()).category;
  int count = getSettingsItemCount();
  for (int i = 0; i < count; i++) {
    if (getSettingsItem(i).category == current) drawSettingsRow(i);
  }
}
} // namespace

void drawSettingsScreen() {
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawWideText(display, kSettingsTitleX, kSettingsTitleBaselineY, text(TextId::Settings),
                 GoogleSansFlex_SemiBold25pt7b, ink());
    drawSettingsTabs();
    drawSettingsRows();
  } while (display.nextPage());
}

void updateSettingsTabsPartial() {
  // Generously sized (covers ascenders/descenders like "System"'s 'y')
  // since this is already a small, cheap partial refresh.
  display.setPartialWindow(0, 65, kScreenW, 50);
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawSettingsTabs();
  } while (display.nextPage());
}

void updateSettingsRowsAreaPartial() {
  // Used when navigation crosses into a different category: which
  // rows are visible at all changes (not just which one is selected),
  // so the whole row area is cleared and redrawn rather than just the
  // 1-2 rows a same-category move would touch.
  display.setPartialWindow(0, kSettingsRowsAreaY, kScreenW, kSettingsRowsAreaH);
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawSettingsRows();
  } while (display.nextPage());
}

void updateSettingsTwoRowsPartial(int indexA, int indexB) {
  // Used for normal up/down navigation within a category: the old
  // row's icon needs erasing and the new row's icon needs drawing.
  // Doing that as one combined refresh (instead of two separate
  // updateSettingsRowPartial() calls) halves the visible flash count
  // per step — e-paper can't animate a smooth slide, but one flash
  // instead of two reads as noticeably more fluid.
  int16_t topA = settingsRowBoxTopY(settingsCategoryRow(indexA));
  int16_t topB = settingsRowBoxTopY(settingsCategoryRow(indexB));
  int16_t boxTop = (topA < topB ? topA : topB) - 3;
  int16_t boxBottom = (topA > topB ? topA : topB) + kSettingsRowPitch + 1;
  display.setPartialWindow(0, boxTop, kScreenW, boxBottom - boxTop);
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawSettingsRow(indexA);
    drawSettingsRow(indexB);
  } while (display.nextPage());
}

void updateSettingsRowPartial(int index) {
  // A partial-refresh window's update time scales with its area, not
  // just its refresh mode — refreshing all rows at once was barely
  // faster than a full refresh and still blocked loop() long enough to
  // misfire the button auto-repeat logic. Refreshing exactly one row
  // at a time keeps every update small and fast regardless of how many
  // rows the list has. The box starts a few px above the row (to cover
  // the editing pill, which sits slightly above the row's own top) and
  // spans the full row pitch downward.
  int16_t boxY = settingsRowBoxTopY(settingsCategoryRow(index)) - 3;
  display.setPartialWindow(0, boxY, kScreenW, kSettingsRowPitch + 1);
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawSettingsRow(index);
  } while (display.nextPage());
}

void updateSettingsRowLoadingPartial(int index) {
  int16_t boxY = settingsRowBoxTopY(settingsCategoryRow(index)) - 3;
  display.setPartialWindow(0, boxY, kScreenW, kSettingsRowPitch + 1);
  display.firstPage();
  do {
    display.fillScreen(paper());
    // Draws the row in its normal (not-yet-editing) state — editing
    // hasn't actually started yet, since this is called while still
    // waiting for the SD lock settingsBeginEdit() needs — then appends
    // "Loading..." in the same slot the "i/N" counter occupies once
    // editing does start, so it reads as "this row is about to become
    // editable" rather than a value in its own right.
    drawSettingsRow(index);
  } while (display.nextPage());
}


static void paintQr(const char *payload) {
  if (!payload || !payload[0]) return;
  uint8_t qrcodeData[128];
  QRCode qrcode;
  int8_t result = qrcode_initText(&qrcode, qrcodeData, 3, ECC_LOW, payload);
  if (result != 0) {
    Serial.printf("[EpaperDisplay] QR code generation failed (%d)\n", result);
    return;
  }
  // Modules stay black on a white quiet zone, so the code still scans
  // when the rest of the panel is inverted.
  constexpr int16_t margin = kWifiSetupTitleBaselineY - 36;
  constexpr int16_t modules = 4 * 3 + 17;
  constexpr int16_t area = kScreenH - 2 * margin;
  constexpr int16_t scale = area / modules;
  constexpr int16_t rendered = modules * scale;
  constexpr int16_t originX = kScreenW - margin - rendered;
  constexpr int16_t originY = margin + (area - rendered) / 2;
  if (getInvertColors()) {
    int16_t x0 = originX - margin;
    int16_t y0 = originY - margin;
    int16_t x1 = originX + rendered + margin;
    int16_t y1 = originY + rendered + margin;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > kScreenW) x1 = kScreenW;
    if (y1 > kScreenH) y1 = kScreenH;
    display.fillRect(x0, y0, x1 - x0, y1 - y0, GxEPD_WHITE);
  }
  for (uint8_t y = 0; y < qrcode.size; y++) {
    for (uint8_t x = 0; x < qrcode.size; x++) {
      if (qrcode_getModule(&qrcode, x, y)) {
        display.fillRect(originX + x * scale, originY + y * scale, scale, scale, GxEPD_BLACK);
      }
    }
  }
}

namespace {
constexpr const char *kWifiSetupTitleText = "Connect to wifi";

// Same margin-derivation technique as kQrMargin above (title's own
// visual top, not a fixed constant), re-solved for this string's own
// tallest glyph rather than reusing the upload screen's already-solved
// -34: 'i' has yOffset -36 in this font (taller than 'C'/'f' at -35),
// the most negative or any letter in "Connect to wifi" — see
// GoogleSansFlexSemiBoldSettingsTitle.h.
constexpr int16_t kWifiSetupQrMargin = kWifiSetupTitleBaselineY - 36;
constexpr uint8_t kWifiSetupQrVersion = 3; // 29x29 — the join-network payload (~41 bytes) fits version 3's ECC_LOW capacity
constexpr uint8_t kWifiSetupQrModules = 4 * kWifiSetupQrVersion + 17;
constexpr int16_t kWifiSetupQrAreaSize = kScreenH - 2 * kWifiSetupQrMargin;
constexpr int16_t kWifiSetupQrModuleScale = kWifiSetupQrAreaSize / kWifiSetupQrModules;
constexpr int16_t kWifiSetupQrRenderedSize = kWifiSetupQrModules * kWifiSetupQrModuleScale;
constexpr int16_t kWifiSetupQrX = kScreenW - kWifiSetupQrMargin - kWifiSetupQrRenderedSize;
constexpr int16_t kWifiSetupQrY = kWifiSetupQrMargin + (kWifiSetupQrAreaSize - kWifiSetupQrRenderedSize) / 2;
// Bottom-aligned with the QR code, same reasoning as kUploadExitHintBaselineY above.
constexpr int16_t kWifiSetupExitHintBaselineY = kWifiSetupQrY + kWifiSetupQrRenderedSize - 5; // nudged up 5px per live feedback

void drawWifiSetupStatusArea() {
    drawWideText(display, kWifiSetupTextX, kWifiSetupStatusBaselineY, toDisplay(getWifiSetupStatusLine().c_str()),
               GoogleSansFlex_Regular13pt7b, ink());
}

// Doesn't change while the screen is up (AP credentials are fixed) —
// only ever called once, from drawWifiSetupScreen()'s full refresh.
void drawWifiSetupQrCode() { paintQr(getWifiSetupApQrPayload().c_str()); }
} // namespace

void drawWifiSetupScreen() {
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawWideText(display, kWifiSetupTextX, kWifiSetupTitleBaselineY, kWifiSetupTitleText,
                 GoogleSansFlex_SemiBold25pt7b, ink());
    String ssidLine = String("SSID: ") + kWifiSetupApSsid;
    String passwordLine = String("Password: ") + kWifiSetupApPassword;
    drawWideText(display, kWifiSetupTextX, kWifiSetupSsidBaselineY, ssidLine.c_str(),
                 GoogleSansFlex_Regular13pt7b, ink());
    drawWideText(display, kWifiSetupTextX, kWifiSetupPasswordBaselineY, passwordLine.c_str(),
                 GoogleSansFlex_Regular13pt7b, ink());
    drawWifiSetupStatusArea();
    drawWideText(display, kWifiSetupTextX, kWifiSetupExitHintBaselineY, text(TextId::ExitHint),
                 GoogleSansFlex_Regular13pt7b, ink());
    drawWifiSetupQrCode();
  } while (display.nextPage());
}

void drawUpdateAccess(const char *title, const char *line1, const char *line2, const char *qrPayload) {
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawWideText(display, kWifiSetupTextX, kWifiSetupTitleBaselineY, title ? title : "",
                 GoogleSansFlex_SemiBold25pt7b, ink());
    drawWideText(display, kWifiSetupTextX, kWifiSetupSsidBaselineY, line1 ? line1 : "",
                 GoogleSansFlex_Regular13pt7b, ink());
    if (line2 && line2[0]) {
      drawWideText(display, kWifiSetupTextX, kWifiSetupPasswordBaselineY, line2,
                   GoogleSansFlex_Regular13pt7b, ink());
    }
    drawWideText(display, kWifiSetupTextX, kWifiSetupExitHintBaselineY, text(TextId::ExitHint),
                 GoogleSansFlex_Regular13pt7b, ink());
    paintQr(qrPayload);
  } while (display.nextPage());
}

void drawUpdateRows(const char *rowA, const char *rowB, int selected) {
  const char *rows[] = {rowA, rowB};
  for (int i = 0; i < 2; i++) {
    int16_t baseline = 176 + i * kSettingsRowPitch;
    if (i == selected) {
      int16_t cy = baseline + kSettingsTextCenterYOffsetFromBaseline;
      display.fillCircle(kSettingsIconX + kSettingsIconRadius, cy, kSettingsIconRadius, ink());
    }
    drawWideText(display, kSettingsRowLabelX, baseline, rows[i] ? rows[i] : "",
                 GoogleSansFlex_Regular13pt7b, ink());
  }
}

void drawUpdateMenu(const char *version, const char *built, int selected, bool partial) {
  if (partial) display.setPartialWindow(0, 160, kScreenW, 100);
  else display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(paper());
    if (!partial) {
      drawWideText(display, kSettingsTitleX, kSettingsTitleBaselineY, text(TextId::Update),
                   GoogleSansFlex_SemiBold25pt7b, ink());
      drawWideText(display, kSettingsRowLabelX, 96, version ? version : "",
                   GoogleSansFlex_Regular13pt7b, ink());
      drawWideText(display, kSettingsRowLabelX, 128, built ? built : "",
                   GoogleSansFlex_Regular13pt7b, ink());
    }
    drawUpdateRows(text(TextId::Portal), text(TextId::OnClock), selected);
  } while (display.nextPage());
}

void drawUpdateClock(const char *version, const char *built, const char *status, int selected, bool partial) {
  if (partial) display.setPartialWindow(0, 160, kScreenW, 100);
  else display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(paper());
    if (!partial) {
      drawWideText(display, kSettingsTitleX, kSettingsTitleBaselineY, text(TextId::Update),
                   GoogleSansFlex_SemiBold25pt7b, ink());
      drawWideText(display, kSettingsRowLabelX, 96, version ? version : "",
                   GoogleSansFlex_Regular13pt7b, ink());
      drawWideText(display, kSettingsRowLabelX, 128, built ? built : "",
                   GoogleSansFlex_Regular13pt7b, ink());
      drawWideText(display, kSettingsRowLabelX, 156, status ? status : "",
                   GoogleSansFlex_Regular13pt7b, ink());
    }
    drawUpdateRows(text(TextId::Install), text(TextId::Reinstall), selected);
  } while (display.nextPage());
}

void drawUpdateProgress(int percent, bool full) {
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  constexpr int16_t barX = 48;
  constexpr int16_t barY = 150;
  constexpr int16_t barW = 520;
  constexpr int16_t barH = 22;
  if (full) display.setFullWindow();
  else display.setPartialWindow(0, barY - 8, kScreenW, 56);
  display.firstPage();
  do {
    display.fillScreen(paper());
    if (full) {
      drawWideText(display, kSettingsTitleX, kSettingsTitleBaselineY, text(TextId::Update),
                   GoogleSansFlex_SemiBold25pt7b, ink());
    }
    display.drawRect(barX, barY, barW, barH, ink());
    int fill = (barW - 4) * percent / 100;
    if (fill > 0) display.fillRect(barX + 2, barY + 2, fill, barH - 4, ink());
    char buf[8];
    snprintf(buf, sizeof(buf), "%d%%", percent);
    drawWideText(display, barX + barW + 16, barY + 16, buf, GoogleSansFlex_Regular13pt7b, ink());
  } while (display.nextPage());
}

void drawChoiceRows(const char *rowA, const char *rowB, int selected) {
  const char *rows[] = {rowA, rowB};
  for (int i = 0; i < 2; i++) {
    int16_t baseline = kSettingsRowBaselineY + i * kSettingsRowPitch;
    if (i == selected) {
      int16_t cy = baseline + kSettingsTextCenterYOffsetFromBaseline;
      display.fillCircle(kSettingsIconX + kSettingsIconRadius, cy, kSettingsIconRadius, ink());
    }
    drawWideText(display, kSettingsRowLabelX, baseline, rows[i], GoogleSansFlex_Regular13pt7b, ink());
  }
}

void drawPlaceList(const char *title, const char *const *rows, int count, int selected, bool partial) {
  if (count < 0) count = 0;
  if (count > 4) count = 4;
  int16_t top = kSettingsFirstRowBoxTopY - 3;
  int16_t height = 4 * kSettingsRowPitch + 8;
  if (partial) display.setPartialWindow(0, top, kScreenW, height);
  else display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(paper());
    if (!partial) {
      drawWideText(display, kSettingsTitleX, kSettingsTitleBaselineY, title ? title : "",
                   GoogleSansFlex_SemiBold25pt7b, ink());
    }
    for (int i = 0; i < count; i++) {
      int16_t baseline = kSettingsRowBaselineY + i * kSettingsRowPitch;
      if (i == selected) {
        int16_t cy = baseline + kSettingsTextCenterYOffsetFromBaseline;
        display.fillCircle(kSettingsIconX + kSettingsIconRadius, cy, kSettingsIconRadius, ink());
      }
      drawWideText(display, kSettingsRowLabelX, baseline, (rows && rows[i]) ? rows[i] : "",
                   GoogleSansFlex_Regular13pt7b, ink());
    }
  } while (display.nextPage());
}

void drawChoiceScreen(const char *title, const char *rowA, const char *rowB, int selected, bool partial) {
  // Two row boxes, plus the few pixels the selection dot hangs above
  // the first row. The title stays outside this window.
  if (partial) display.setPartialWindow(0, kSettingsFirstRowBoxTopY - 3, kScreenW, 2 * kSettingsRowPitch + 4);
  else display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(paper());
    if (!partial) {
      drawWideText(display, kSettingsTitleX, kSettingsTitleBaselineY, title, GoogleSansFlex_SemiBold25pt7b, ink());
    }
    drawChoiceRows(rowA, rowB, selected);
  } while (display.nextPage());
}

void drawSsidScreen(const char *ssid, const char *counter, bool partial) {
  if (partial) display.setPartialWindow(0, kSettingsFirstRowBoxTopY - 3, kScreenW, 2 * kSettingsRowPitch + 4);
  else display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(paper());
    if (!partial) {
      drawWideText(display, kSettingsTitleX, kSettingsTitleBaselineY, text(TextId::Network),
                   GoogleSansFlex_SemiBold25pt7b, ink());
    }
    drawWideText(display, kSettingsRowLabelX, kSettingsRowBaselineY, ssid ? ssid : "",
                 GoogleSansFlex_Regular13pt7b, ink());
    drawWideText(display, kSettingsRowLabelX, kSettingsRowBaselineY + kSettingsRowPitch, counter,
                 GoogleSansFlex_Regular13pt7b, ink());
  } while (display.nextPage());
}

namespace {

constexpr int16_t kEntryTitleBaseline = 46;
constexpr int16_t kEntryValueBaseline = 86;
constexpr int16_t kEntryKeyY = 112;
constexpr int16_t kEntryKeyPitch = 36;
constexpr int16_t kEntryKeyH = 30;
constexpr int16_t kEntryKeyGap = 5;
constexpr int16_t kEntryKeyPad = 4;
constexpr int16_t kEntryOriginX = 12;
constexpr int16_t kEntryActionY = 220;
constexpr int16_t kEntryActionH = 36;
constexpr int kEntryMaxKeys = 80;

const WideFont &kEntryFont = GoogleSansFlex_Regular13pt7b;

struct KeyBox {
  int16_t x, y, w, h;
};

struct EntryLayout {
  KeyBox chars[kEntryMaxKeys];
  int charCount;
  int letterCount;
  KeyBox actions[3];
};

void copyLabel(const char *src, char *dest, int cap) {
  int n = 0;
  if (src) {
    while (src[n] && n < cap - 1) {
      dest[n] = src[n];
      n++;
    }
  }
  dest[n] = '\0';
}

int16_t charKeyWidth(char ch) {
  char token[2] = {ch == ' ' ? '_' : ch, '\0'};
  int16_t w = measureWideText(token, kEntryFont) + 2 * kEntryKeyPad;
  if (ch == ' ' && w < 40) w = 40;
  if (w < 20) w = 20;
  return w;
}

void buildEntryLayout(bool upper, EntryLayout &lay) {
  const char *keys = keyboardChars(upper);
  lay.charCount = keyboardCharCount();
  lay.letterCount = keyboardLetterCount();
  if (lay.charCount > kEntryMaxKeys) lay.charCount = kEntryMaxKeys;
  if (lay.letterCount > lay.charCount) lay.letterCount = lay.charCount;
  int16_t x = kEntryOriginX;
  int16_t y = kEntryKeyY;
  int16_t limit = kScreenW - kEntryOriginX;
  for (int i = 0; i < lay.charCount; i++) {
    int16_t w = charKeyWidth(keys[i]);
    if (x > kEntryOriginX && x + w > limit) {
      x = kEntryOriginX;
      y += kEntryKeyPitch;
    }
    lay.chars[i] = {x, y, w, kEntryKeyH};
    x = (int16_t)(x + w + kEntryKeyGap);
  }
  int16_t gap = 12;
  int16_t aw = (kScreenW - 2 * kEntryOriginX - 2 * gap) / 3;
  for (int i = 0; i < 3; i++) {
    lay.actions[i] = {(int16_t)(kEntryOriginX + i * (aw + gap)), kEntryActionY, aw, kEntryActionH};
  }
}

void paintCharKey(const KeyBox &box, char ch, bool filled) {
  char token[2] = {ch == ' ' ? '_' : ch, '\0'};
  int16_t tw = measureWideText(token, kEntryFont);
  int16_t tx = box.x + (box.w - tw) / 2;
  int16_t baseline = box.y + 22;
  if (filled) {
    display.fillRoundRect(box.x, box.y, box.w, box.h, 6, ink());
    drawWideText(display, tx, baseline, token, kEntryFont, paper());
  } else {
    drawWideText(display, tx, baseline, token, kEntryFont, ink());
  }
}

void actionLabel(int which, char *dest, int cap) {
  TextId id = TextId::Shift;
  if (which == 1) id = TextId::Delete;
  else if (which == 2) id = TextId::Done;
  copyLabel(text(id), dest, cap);
}

// `cursor` is Shift while it is both latched and highlighted: a white
// inset keeps the cursor visible on the filled key.
void paintAction(const KeyBox &box, const char *label, bool filled, bool cursor) {
  int16_t tw = measureWideText(label, kEntryFont);
  int16_t tx = box.x + (box.w - tw) / 2;
  int16_t baseline = box.y + 25;
  if (cursor) {
    display.fillRoundRect(box.x, box.y, box.w, box.h, 8, ink());
    display.fillRoundRect(box.x + 3, box.y + 3, box.w - 6, box.h - 6, 6, paper());
    drawWideText(display, tx, baseline, label, kEntryFont, ink());
  } else if (filled) {
    display.fillRoundRect(box.x, box.y, box.w, box.h, 8, ink());
    drawWideText(display, tx, baseline, label, kEntryFont, paper());
  } else {
    display.drawRoundRect(box.x, box.y, box.w, box.h, 8, ink());
    display.drawRoundRect(box.x + 1, box.y + 1, box.w - 2, box.h - 2, 7, ink());
    drawWideText(display, tx, baseline, label, kEntryFont, ink());
  }
}

void paintActionIndex(const EntryLayout &lay, int which, int selected, bool upper) {
  char label[24];
  actionLabel(which, label, (int)sizeof(label));
  bool isSelected = selected == lay.charCount + which;
  bool latched = which == 0 && upper;
  paintAction(lay.actions[which], label, isSelected || latched, isSelected && latched);
}

void paintClearCross(bool selected) {
  int16_t cx = kScreenW - 36;
  int16_t cy = kEntryValueBaseline - 8;
  uint16_t mark = selected ? paper() : ink();
  if (selected) display.fillCircle(cx, cy, 14, ink());
  else {
    display.drawCircle(cx, cy, 14, ink());
    display.drawCircle(cx, cy, 13, ink());
  }
  display.drawLine(cx - 5, cy - 5, cx + 5, cy + 5, mark);
  display.drawLine(cx - 4, cy - 5, cx + 6, cy + 5, mark);
  display.drawLine(cx - 5, cy + 5, cx + 5, cy - 5, mark);
  display.drawLine(cx - 4, cy + 5, cx + 6, cy - 5, mark);
}

void paintValueLine(const char *value, bool clearable, bool clearSelected) {
  drawWideText(display, kSettingsTitleX, kEntryValueBaseline, value ? value : "", kEntryFont, ink());
  if (clearable) paintClearCross(clearSelected);
}

template <typename Draw>
void partialArea(int16_t x, int16_t y, int16_t w, int16_t h, Draw draw) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (w < 1 || h < 1) return;
  if (x + w > kScreenW) w = kScreenW - x;
  if (y + h > kScreenH) h = kScreenH - y;
  display.setPartialWindow(x, y, w, h);
  display.firstPage();
  do {
    display.fillScreen(paper());
    draw();
  } while (display.nextPage());
}

void refreshKeyBox(const KeyBox &box, const EntryLayout &lay, int index, int selected, bool upper) {
  partialArea(box.x - 3, box.y - 3, box.w + 6, box.h + 6, [&]() {
    if (index < lay.charCount) {
      paintCharKey(box, keyboardChars(upper)[index], index == selected);
    } else {
      paintActionIndex(lay, index - lay.charCount, selected, upper);
    }
  });
}

constexpr int16_t kLangOriginX = 16;
constexpr int16_t kLangOriginY = 100;
constexpr int16_t kLangCellW = (792 - 32) / 3;
constexpr int16_t kLangCellH = 42;

void languageBox(int index, KeyBox &box) {
  box.x = kLangOriginX + (index % 3) * kLangCellW;
  box.y = kLangOriginY + (index / 3) * kLangCellH;
  box.w = kLangCellW - 6;
  box.h = kLangCellH - 4;
}

void paintLanguageName(int index, bool selected) {
  KeyBox box;
  languageBox(index, box);
  char label[32];
  copyLabel(languageName(index), label, (int)sizeof(label));
  int16_t tw = measureWideText(label, kEntryFont);
  int16_t tx = box.x + 8;
  int16_t baseline = box.y + 26;
  if (selected) {
    display.fillRoundRect(tx - 8, box.y + 2, tw + 16, 30, 8, ink());
    drawWideText(display, tx, baseline, label, kEntryFont, paper());
  } else {
    drawWideText(display, tx, baseline, label, kEntryFont, ink());
  }
}

} // namespace

void drawTextEntryScreen(const char *title, const char *value, int selected, bool upper, bool clearable) {
  EntryLayout lay;
  buildEntryLayout(upper, lay);
  int keys = lay.charCount + 3;
  int total = clearable ? keys + 1 : keys;
  if (selected < 0) selected = 0;
  if (selected >= total) selected = total - 1;
  const char *glyphs = keyboardChars(upper);

  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawWideText(display, kSettingsTitleX, kEntryTitleBaseline, title ? title : "",
                 GoogleSansFlex_SemiBold25pt7b, ink());
    paintValueLine(value, clearable, clearable && selected == keys);
    for (int i = 0; i < lay.charCount; i++) paintCharKey(lay.chars[i], glyphs[i], i == selected);
    for (int i = 0; i < 3; i++) paintActionIndex(lay, i, selected, upper);
  } while (display.nextPage());
}

void updateTextEntrySelection(const char *value, int previous, int selected, bool upper, bool valueChanged, bool clearable) {
  EntryLayout lay;
  buildEntryLayout(upper, lay);
  int keys = lay.charCount + 3;
  int total = clearable ? keys + 1 : keys;
  if (selected < 0) selected = 0;
  if (selected >= total) selected = total - 1;
  bool clearTouched = clearable && (valueChanged || previous == keys || selected == keys);
  if (clearTouched || valueChanged) {
    partialArea(0, kEntryValueBaseline - 32, kScreenW, 44, [&]() {
      paintValueLine(value, clearable, clearable && selected == keys);
    });
  }
  if (previous == selected) return;
  if (previous >= 0 && previous < keys) {
    const KeyBox &box = previous < lay.charCount ? lay.chars[previous] : lay.actions[previous - lay.charCount];
    refreshKeyBox(box, lay, previous, selected, upper);
  }
  if (selected >= 0 && selected < keys) {
    const KeyBox &box = selected < lay.charCount ? lay.chars[selected] : lay.actions[selected - lay.charCount];
    refreshKeyBox(box, lay, selected, selected, upper);
  }
}

void updateCitySuggestion(const char *utf8) {
  int16_t titleW = measureWideText(text(TextId::Place), GoogleSansFlex_SemiBold25pt7b);
  int16_t x = kSettingsTitleX + titleW + 16;
  if (x < 180) x = 180;
  const char *shown = toDisplay(utf8 ? utf8 : "");
  partialArea(x - 4, 18, kScreenW - (x - 4), 32, [&]() {
    if (shown[0]) drawWideText(display, x, 44, shown, GoogleSansFlex_Regular13pt7b, ink());
  });
}

void updateTextEntryCase(int selected, bool upper) {
  EntryLayout lay;
  buildEntryLayout(upper, lay);
  // Capitals are wider, so the rows wrap differently. Refresh every
  // character, not only the letters, or digits and symbols vanish.
  if (lay.charCount > 0) {
    int16_t top = kEntryKeyY - 3;
    int16_t bottom = kEntryActionY - 2;
    const char *keys = keyboardChars(upper);
    partialArea(0, top, kScreenW, bottom - top, [&]() {
      for (int i = 0; i < lay.charCount; i++) paintCharKey(lay.chars[i], keys[i], i == selected);
    });
  }
  refreshKeyBox(lay.actions[0], lay, lay.charCount, selected, upper);
}

void drawLanguageScreen(int selected, bool partial, int previous) {
  if (selected < 0) selected = 0;
  if (selected >= kLanguageCount) selected = kLanguageCount - 1;
  if (!partial) {
    char title[32];
    copyLabel(text(TextId::Language), title, (int)sizeof(title));
    display.setFullWindow();
    display.firstPage();
    do {
      display.fillScreen(paper());
      drawWideText(display, kSettingsTitleX, kEntryTitleBaseline, title, GoogleSansFlex_SemiBold25pt7b, ink());
      for (int i = 0; i < kLanguageCount; i++) paintLanguageName(i, i == selected);
    } while (display.nextPage());
    return;
  }
  if (previous == selected) return;
  if (previous >= 0 && previous < kLanguageCount) {
    KeyBox box;
    languageBox(previous, box);
    partialArea(box.x - 2, box.y - 2, box.w + 4, box.h + 4, [&]() { paintLanguageName(previous, false); });
  }
  KeyBox box;
  languageBox(selected, box);
  partialArea(box.x - 2, box.y - 2, box.w + 4, box.h + 4, [&]() { paintLanguageName(selected, true); });
}

void updateWifiSetupStatusPartial() {
  // Width stops short of the QR code, same reasoning as
  // updateUploadStatusPartial() above (a full-width partial window
  // would wipe out a slice of the QR code on every status change).
  int16_t areaW = kWifiSetupQrX - 10;
  display.setPartialWindow(0, kWifiSetupStatusBaselineY - 30, areaW, 60);
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawWifiSetupStatusArea();
  } while (display.nextPage());
}
