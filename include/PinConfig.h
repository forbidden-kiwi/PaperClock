#pragma once

// CrowPanel ESP32 5.79" (GDEY0579T93). Pins this firmware drives.

constexpr int EPD_SCK = 12;
constexpr int EPD_MOSI = 11;
constexpr int EPD_RST = 47;
constexpr int EPD_DC = 46;
constexpr int EPD_CS = 45;
constexpr int EPD_BUSY = 48;

// Screen power. Must be high before the panel is used, or BUSY never releases.
constexpr int EPD_PWR = 7;

// Onboard LED. Held off. Not a status indicator.
constexpr int POWER_LED = 41;

// EC11 on the expansion header. A and B are swapped in the decoder
// so clockwise counts as up.
constexpr int ENCODER_A = 15;
constexpr int ENCODER_B = 9;
constexpr int ENCODER_SW = 17;

// WS2812 data. All 9 pixels are the frontlight.
constexpr int LED_STRIP_DATA = 21;
