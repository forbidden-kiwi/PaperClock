# Wiring

The firmware drives the e-paper panel, one encoder, and the frontlight strip.

## On the CrowPanel

| Signal | GPIO |
|---|---|
| E-paper SCK | 12 |
| E-paper MOSI | 11 |
| E-paper RST | 47 |
| E-paper DC | 46 |
| E-paper CS | 45 |
| E-paper BUSY | 48 |
| E-paper power | 7 |
| Onboard LED | 41 |

The onboard LED is driven low at boot and stays off.

## On the expansion header

| Signal | GPIO |
|---|---|
| EC11 A | 9 |
| EC11 B | 16 |
| EC11 button | 15 |
| WS2812 DIN | 14 |

The frontlight is pixels 0–5. Later pixels stay off.
