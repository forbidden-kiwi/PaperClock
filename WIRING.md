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
| ENC A (CLK) | 15 |
| ENC B (DT) | 9 |
| ENC button | 17 |
| WS2812 DIN | 21 |

The frontlight is all 9 pixels.
