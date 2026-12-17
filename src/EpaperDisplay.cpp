#include "EpaperDisplay.h"

#include <string.h>

#include <GxEPD2_BW.h>
#include <qrcode.h>
#include <Fonts/GoogleSansCodeSemiBoldClock.h>
#include <Fonts/GoogleSansFlexRegularSmall.h>
#include <Fonts/GoogleSansFlexBoldSmall.h>
#include <Fonts/GoogleSansFlexRegularAlarmTime.h>
#include <Fonts/GoogleSansCodeMediumDayNumber.h>
#include <Fonts/GoogleSansFlexSemiBoldSettingsTitle.h>
#include <Fonts/GoogleSansFlexSemiBoldSettingsTab.h>
#include <Fonts/GoogleSansFlexRegularSettingsTab.h>
#include <Fonts/GoogleSansFlexRegularSettingsRow.h>

#include "PinConfig.h"
#include "ClockLayout.h"
#include "WideFont.h"
#include "Icons.h"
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

char hourBuf[3];
char minuteBuf[3];
char dayBuf[3];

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
  if (getHour12()) {
    strftime(ampmBuf, sizeof(ampmBuf), "%p", &now);
    for (char *p = ampmBuf; *p; p++) {
      if (*p >= 'a' && *p <= 'z') *p = *p - 'a' + 'A';
    }
  }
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
    // Above the minutes, on their right edge. The month line beside
    // the middle of the digits is the wrong place for this label.
    const WideFont &font = GoogleSansFlex_SemiBold18pt7b;
    int16_t width = measureWideText(ampmBuf, font);
    constexpr int16_t digitTop = 57;
    constexpr int16_t gap = 10;
    drawWideText(display, minuteEndX - width, digitTop - gap - 1, ampmBuf, font, ink());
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

// Only the current category's rows are visible. This box covers up to 4 rows and the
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
                                    SettingCategory::WiFi, SettingCategory::System, SettingCategory::Update};
  const TextId names[] = {TextId::Light, TextId::Time, TextId::Weather, TextId::WiFi, TextId::System,
                           TextId::Update};
  int16_t x = kSettingsTabAlarmX;
  for (int i = 0; i < 6; i++) {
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
    else if (item.unit[0]) snprintf(valueBuf, sizeof(valueBuf), "%d %s", value, item.unit);
    else snprintf(valueBuf, sizeof(valueBuf), "%d", value);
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

// Version-3 code, grown to the largest module that still fits the
// panel height. The quiet zone then runs to the top and bottom edges,
// so inverted paper does not show as a band above or below it.
struct QrPlacement {
  int16_t originX;
  int16_t originY;
  int16_t scale;
  int16_t rendered;
  int16_t margin;
};

QrPlacement qrPlacement() {
  constexpr int16_t modules = 4 * 3 + 17;
  QrPlacement box;
  box.margin = 15;
  box.scale = kScreenH / modules;
  box.rendered = modules * box.scale;
  box.originX = kScreenW - box.margin - box.rendered;
  box.originY = (kScreenH - box.rendered) / 2;
  return box;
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
  const QrPlacement box = qrPlacement();
  const int16_t originX = box.originX;
  const int16_t originY = box.originY;
  const int16_t scale = box.scale;
  if (getInvertColors()) {
    int16_t x0 = originX - box.margin;
    if (x0 < 0) x0 = 0;
    display.fillRect(x0, 0, kScreenW - x0, kScreenH, GxEPD_WHITE);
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

void drawHoldHint() {
  drawWideText(display, kWifiSetupTextX, kWifiSetupExitHintBaselineY, text(TextId::ExitHint),
               GoogleSansFlex_Regular13pt7b, ink());
}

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

// QR sits on the right, same box paintQr() uses. Titles stop short of it.
int16_t updateQrLeft() { return qrPlacement().originX; }

// Draws a long title as two lines when one line would run into the QR.
// Returns the baseline where the next text line can start.
int16_t drawUpdateTitle(const char *title, int16_t maxX) {
  if (!title) title = "";
  const WideFont &big = GoogleSansFlex_SemiBold25pt7b;
  int16_t x = kWifiSetupTextX;
  if (x + measureWideText(title, big) <= maxX) {
    drawWideText(display, x, kWifiSetupTitleBaselineY, title, big, ink());
    return kWifiSetupSsidBaselineY;
  }
  int best = -1;
  for (int i = 0; title[i]; i++) {
    if (title[i] != ' ') continue;
    char left[64];
    int n = i < (int)sizeof(left) - 1 ? i : (int)sizeof(left) - 1;
    memcpy(left, title, n);
    left[n] = '\0';
    if (x + measureWideText(left, big) <= maxX) best = n;
  }
  if (best <= 0) {
    drawWideText(display, x, kWifiSetupTitleBaselineY, title, GoogleSansFlex_Regular13pt7b, ink());
    return kWifiSetupSsidBaselineY;
  }
  char left[64];
  memcpy(left, title, best);
  left[best] = '\0';
  // Same face on both lines, so the wrap still reads as one heading.
  constexpr int16_t kHeadingPitch = 52;
  int16_t second = kWifiSetupTitleBaselineY + kHeadingPitch;
  drawWideText(display, x, kWifiSetupTitleBaselineY, left, big, ink());
  drawWideText(display, x, second, title + best + 1, big, ink());
  return second + 46;
}

// Baseline of the release line under the address, left of the QR.
int16_t accessStatusBaseline(const char *title, bool hasLine2, int16_t maxX) {
  int16_t y = kWifiSetupSsidBaselineY;
  if (title && title[0]) {
    const WideFont &big = GoogleSansFlex_SemiBold25pt7b;
    if (kWifiSetupTextX + measureWideText(title, big) > maxX) y = kWifiSetupTitleBaselineY + 52 + 46;
  }
  return y + (hasLine2 ? 64 : 32);
}

void drawAccessStatus(const char *status, int16_t baseline) {
  drawWideText(display, kWifiSetupTextX, baseline, status ? status : "",
               GoogleSansFlex_Regular13pt7b, ink());
}

void drawUpdateAccess(const char *title, const char *line1, const char *line2, const char *qrPayload,
                      const char *status) {
  int16_t maxX = updateQrLeft() - 20;
  bool hasLine2 = line2 && line2[0];
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(paper());
    int16_t y = drawUpdateTitle(title, maxX);
    drawWideText(display, kWifiSetupTextX, y, line1 ? line1 : "",
                 GoogleSansFlex_Regular13pt7b, ink());
    if (hasLine2) {
      drawWideText(display, kWifiSetupTextX, y + 32, line2, GoogleSansFlex_Regular13pt7b, ink());
    }
    drawAccessStatus(status, accessStatusBaseline(title, hasLine2, maxX));
    drawWideText(display, kWifiSetupTextX, kWifiSetupExitHintBaselineY, text(TextId::ExitHint),
                 GoogleSansFlex_Regular13pt7b, ink());
    paintQr(qrPayload);
  } while (display.nextPage());
}

void updateUpdateAccessStatus(const char *title, bool hasLine2, const char *status) {
  int16_t maxX = updateQrLeft() - 20;
  int16_t baseline = accessStatusBaseline(title, hasLine2, maxX);
  display.setPartialWindow(kWifiSetupTextX, baseline - 22, maxX - kWifiSetupTextX, 30);
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawAccessStatus(status, baseline);
  } while (display.nextPage());
}

constexpr int16_t kReleaseRight = kSettingsRowValueRightX;
// Clear of the capsule, so Warten / Aktuell / the newer release sit lower.
constexpr int16_t kReleaseNoteBaseline = 176;

void drawReleaseNote(const char *status) {
  if (!status || !status[0]) return;
  int16_t width = measureWideText(status, GoogleSansFlex_Regular13pt7b);
  drawWideText(display, kReleaseRight - width, kReleaseNoteBaseline, status,
               GoogleSansFlex_Regular13pt7b, ink());
}

// Installed version and its build date, in one capsule, with the
// caption above it. The line under the capsule is the newer release.
void drawInstalledCapsule(const char *version, const char *built) {
  char ver[24];
  snprintf(ver, sizeof(ver), "v%s", version ? version : "");
  const char *date = built ? built : "";
  const WideFont &font = GoogleSansFlex_Regular13pt7b;
  int16_t verW = measureWideText(ver, font);
  int16_t dateW = measureWideText(date, font);
  int16_t inner = verW > dateW ? verW : dateW;
  constexpr int16_t padX = 16;
  constexpr int16_t stroke = 3;
  constexpr int16_t top = 72;
  constexpr int16_t height = 62;
  int16_t width = inner + padX * 2;
  int16_t x = kReleaseRight - width;
  int16_t radius = height / 2;
  if (radius > width / 2) radius = width / 2;
  int16_t innerRadius = radius - stroke;
  if (innerRadius < 0) innerRadius = 0;
  display.fillRoundRect(x, top, width, height, radius, ink());
  display.fillRoundRect(x + stroke, top + stroke, width - 2 * stroke, height - 2 * stroke,
                         innerRadius, paper());
  drawWideText(display, kReleaseRight - padX - verW, 98, ver, font, ink());
  drawWideText(display, kReleaseRight - padX - dateW, 120, date, font, ink());
  char caption[64];
  snprintf(caption, sizeof(caption), "%s:", text(TextId::Installed));
  int16_t captionW = measureWideText(caption, font);
  drawWideText(display, kReleaseRight - captionW, 58, caption, font, ink());
}

void drawUpdateRows(const char *rowA, const char *rowB, int selected) {
  const char *rows[] = {rowA, rowB};
  for (int i = 0; i < 2; i++) {
    int16_t baseline = 122 + i * kSettingsRowPitch;
    if (i == selected) {
      int16_t cy = baseline + kSettingsTextCenterYOffsetFromBaseline;
      display.fillCircle(kSettingsIconX + kSettingsIconRadius, cy, kSettingsIconRadius, ink());
    }
    drawWideText(display, kSettingsRowLabelX, baseline, rows[i] ? rows[i] : "",
                 GoogleSansFlex_Regular13pt7b, ink());
  }
}

void drawUpdateClock(const char *version, const char *built, const char *status, int selected, bool partial) {
  // Left side only, so the version block on the right is left alone.
  // The hold hint sits well below this window.
  if (partial) display.setPartialWindow(0, 100, 420, 82);
  else display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(paper());
    if (!partial) {
      drawWideText(display, kSettingsTitleX, kSettingsTitleBaselineY, text(TextId::UpdateOta),
                   GoogleSansFlex_SemiBold25pt7b, ink());
      drawInstalledCapsule(version, built);
      drawReleaseNote(status);
      drawWideText(display, kWifiSetupTextX, kWifiSetupExitHintBaselineY, text(TextId::ExitHint),
                   GoogleSansFlex_Regular13pt7b, ink());
    }
    drawUpdateRows(text(TextId::Install), text(TextId::Reinstall), selected);
  } while (display.nextPage());
}

void updateUpdateClockStatus(const char *status) {
  // The line under the capsule only. The installed version stays put.
  constexpr int16_t x = 430;
  constexpr int16_t y = kReleaseNoteBaseline - 20;
  display.setPartialWindow(x, y, kScreenW - x, 32);
  display.firstPage();
  do {
    display.fillScreen(paper());
    drawReleaseNote(status);
  } while (display.nextPage());
}

bool insideRoundRect(int px, int py, int w, int h, int rad) {
  if (px < 0 || py < 0 || px >= w || py >= h) return false;
  int dx = 0;
  int dy = 0;
  if (px < rad) dx = rad - px;
  else if (px >= w - rad) dx = px - (w - rad - 1);
  if (py < rad) dy = rad - py;
  else if (py >= h - rad) dy = py - (h - rad - 1);
  return dx * dx + dy * dy <= rad * rad;
}

void drawUpdateProgress(int percent, bool full) {
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  constexpr int16_t barX = 48;
  constexpr int16_t barY = 144;
  constexpr int16_t barW = 520;
  constexpr int16_t barH = 34;
  constexpr int16_t stroke = 3;
  constexpr int period = 12;
  constexpr int stripe = 6;
  if (full) display.setFullWindow();
  else display.setPartialWindow(0, barY - 8, kScreenW, barH + 24);
  display.firstPage();
  do {
    display.fillScreen(paper());
    if (full) {
      drawWideText(display, kSettingsTitleX, kSettingsTitleBaselineY, text(TextId::Update),
                   GoogleSansFlex_SemiBold25pt7b, ink());
    }
    const int rad = barH / 2;
    const int innerW = barW - 2 * stroke;
    const int innerH = barH - 2 * stroke;
    const int innerRad = innerH / 2;
    const int fillW = innerW * percent / 100;
    int fillRad = innerRad;
    if (fillRad > fillW / 2) fillRad = fillW / 2;
    for (int py = 0; py < barH; py++) {
      int run = -1;
      for (int px = 0; px < barW; px++) {
        bool on = false;
        if (insideRoundRect(px, py, barW, barH, rad)) {
          bool inner = insideRoundRect(px - stroke, py - stroke, innerW, innerH, innerRad);
          if (!inner) {
            on = true;
          } else if (fillW > 0 &&
                     insideRoundRect(px - stroke, py - stroke, fillW, innerH, fillRad)) {
            int phase = (px - stroke) - (py - stroke);
            phase %= period;
            if (phase < 0) phase += period;
            on = phase < stripe;
          }
        }
        if (on) {
          if (run < 0) run = px;
        } else if (run >= 0) {
          display.drawFastHLine(barX + run, barY + py, px - run, ink());
          run = -1;
        }
      }
      if (run >= 0) display.drawFastHLine(barX + run, barY + py, barW - run, ink());
    }
    char buf[8];
    snprintf(buf, sizeof(buf), "%d%%", percent);
    drawWideText(display, barX + barW + 16, barY + barH - 6, buf, GoogleSansFlex_Regular13pt7b, ink());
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
      // The connecting splash has no rows and no way back. A real choice
      // leaves on a long press, same hint as the other setup screens.
      if ((rowA && rowA[0]) || (rowB && rowB[0])) drawHoldHint();
    }
    drawChoiceRows(rowA, rowB, selected);
  } while (display.nextPage());
}

void drawColorScreen(int selected, bool editing, int red, int green, int blue, bool partial) {
  // Name over the number, one pill per channel, all on the same line.
  // The pill is sized for the longest name so dialing 9 to 255 does not
  // resize it. The outline sits outside the text. The selected pill
  // has one more pixel. Filling it means the knob is changing that channel.
  const TextId names[] = {TextId::Red, TextId::Green, TextId::Blue};
  const int values[] = {red, green, blue};
  const WideFont &font = GoogleSansFlex_Regular13pt7b;
  char name[3][24];
  int16_t pillW = measureWideText("255", font);
  for (int i = 0; i < 3; i++) {
    strncpy(name[i], text(names[i]), sizeof(name[i]) - 1);
    name[i][sizeof(name[i]) - 1] = '\0';
    int16_t width = measureWideText(name[i], font);
    if (width > pillW) pillW = width;
  }
  pillW += 36;
  constexpr int16_t gap = 20;
  constexpr int16_t pillH = 58;
  constexpr int16_t radius = 14;
  constexpr int16_t pillY = 126;
  constexpr int16_t nameBaseline = 148;
  constexpr int16_t numberBaseline = 172;
  int16_t total = 3 * pillW + 2 * gap;
  int16_t x0 = (kScreenW - total) / 2;
  if (x0 < 8) x0 = 8;

  if (partial) display.setPartialWindow(0, pillY - 8, kScreenW, pillH + 16);
  else display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(paper());
    if (!partial) {
      drawWideText(display, kSettingsTitleX, kSettingsTitleBaselineY, text(TextId::Color),
                   GoogleSansFlex_SemiBold25pt7b, ink());
      drawHoldHint();
    }
    for (int i = 0; i < 3; i++) {
      int16_t x = x0 + i * (pillW + gap);
      bool active = i == selected;
      bool filled = active && editing;
      uint16_t fg = filled ? paper() : ink();
      if (filled) {
        display.fillRoundRect(x, pillY, pillW, pillH, radius, ink());
      } else {
        // Two pixels for every pill, a third on the selected one, all
        // outside the text box.
        int layers = active ? 3 : 2;
        for (int layer = 0; layer < layers; layer++) {
          display.drawRoundRect(x - layer, pillY - layer, pillW + 2 * layer, pillH + 2 * layer,
                                radius + layer, ink());
        }
      }
      int16_t nameW = measureWideText(name[i], font);
      drawWideText(display, x + (pillW - nameW) / 2, nameBaseline, name[i], font, fg);
      char number[8];
      snprintf(number, sizeof(number), "%d", values[i]);
      int16_t numberW = measureWideText(number, font);
      drawWideText(display, x + (pillW - numberW) / 2, numberBaseline, number, font, fg);
    }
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
