# PaperClock

PaperClock is an E-ink clock. It shows the time, the date, and the weather for one place.

## Features

- **5.79" E-ink screen**
- **One rotary encoder** - Turn to move. A short press and a long press do the action on the current screen.
- **Frontlight** - The first six LEDs of the strip light the panel. Auto fades out after 10 seconds. Manual stays on until the next press.
- **Weather** - One place, Celsius or Fahrenheit.
- **On the device** - Language, 12/24-hour time, daylight saving, Wi-Fi, and firmware updates. A phone on the same network can open the update page.

## Hardware

- **Display + MCU:** Elecrow CrowPanel ESP32-S3 5.79" e-paper
- **Input:** EC11 rotary encoder
- **Light:** WS2812 strip, data on GPIO 14

The enclosure files are on [Printables](https://www.printables.com/model/1829351-paperwake-an-esp32-powered-e-ink-alarm-clock). That page still uses the old name.

## Building

Requires [PlatformIO](https://platformio.org/).

```bash
cp include/secrets.h.example include/secrets.h
# fill in WIFI_SSID and WIFI_PASSWORD in include/secrets.h

pio run -e esp32-s3-devkitc-1 -t upload
```

See [WIRING.md](WIRING.md) for the pins this firmware uses.

## Status

Personal project. The clock needs Wi-Fi for the time and the weather. If power drops, the e-ink image stays as it was.

## A note on AI

I used Grok quite extensively while developing the firmware for PaperClock, in the Grok Build app (formerly Cursor). I designed the architecture, UI and overall functionality myself, but relied on AI for a lot of the actual code generation, debugging and iteration.

I’m sharing this because I think it’s useful context when looking at the code. I’m not a professional software developer, and AI made it possible for me to build a GUI and firmware that’s way beyond what I could have written from scratch.
