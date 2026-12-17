#pragma once

#include <WString.h>

// UI copy for the twelve Latin-script languages. Source strings are
// UTF-8. The e-paper fonts index a single byte, so text() remaps that
// UTF-8 onto the font: Latin-1 stays as itself, and the Polish letters
// that do not fit there use 0x80-0x8F (see tools/extend_fonts.py).

enum class TextId : uint8_t {
  Settings, Light, Time, Weather, WiFi, System,
  Nightlight, Frontlight, FrontMode,
  Timezone, Dst, Clock,
  On, Off, Auto, Manual,
  City, Setup, Reset,
  Language, Units, Invert,
  Portal, Here,
  Yes, No,
  Delete, Done,
  Network, Password, Place,
  Waiting, Connected, Failed, Connecting,
  NoNetworks, ExitHint,
  Shift,
  Update, UpdateOta, Install, Reinstall, UpToDate, UpdatePhone,
  NoRelease, NoAsset, NetError, HttpsOnly, Busy, TooBig, WriteFail, WrongFile,
  Installed, Newer,
  ScanCode,
  Red, Green, Blue,
  Color,
  Factory,
  Count
};

constexpr int kLanguageCount = 12;

int getLanguageIndex();

// Display encoding, safe to call several times in one draw.
const char *text(TextId id);
const char *textUtf8(TextId id);

const char *monthName(int monthIndex);
const char *languageName(int index);
const char *languageNameUtf8(int index);
const char *dstRuleName(int rule);

void rebuildKeyboard();
// `upper` selects the latched shift case. Digits and symbols stay put.
const char *keyboardChars(bool upper);
int keyboardCharCount();
// Leading keys that flip with shift. The tail after this does not.
int keyboardLetterCount();

const char *toDisplay(const char *utf8);
String fromDisplay(const char *displayBytes);
