# PaperClock

PaperClock is a desk clock. A 5.79" e-paper panel shows the time, the date, and the weather for one place. The same settings can be changed on the clock or from a phone on the same network. New firmware can be installed from a GitHub release, from a file, or from a link.

<p align="center">
  <img src="docs/watchface.jpg" alt="PaperClock showing the time, the date, and the weather" width="720">
</p>

This code is an adaptation and further development of [PaperWake](https://github.com/bricoleering/paperwake) by Bricoleering. PaperWake is the base: an alarm clock with wake-up sounds and a wake-up light, written for the same CrowPanel. PaperClock keeps that panel, the encoder, and the frontlight, and carries the firmware on as a clock. The enclosure files are still on [Printables](https://www.printables.com/model/1829351-paperwake-an-esp32-powered-e-ink-alarm-clock), under the PaperWake name. PaperWake is MIT licensed, and this repository keeps that license.

PaperClock features:

- Weather for one place, in Celsius or Fahrenheit
- Twelve languages on the panel and on the phone page
- Time zones from UTC−12 to UTC+14, stopping at either end
- Daylight saving for Europe, the USA, Australia, New Zealand, or Chile
- 12- or 24-hour time, with AM/PM in 12-hour mode
- An optional inverted color scheme
- A frontlight: brightness from 10% to 100%, Auto or Manual, and a color of red, green, and blue
- Wi-Fi setup on the phone or on the clock
- A phone page for the light, the time, the weather, Wi-Fi, and the system settings, with a color picker for the frontlight
- Updates from the latest GitHub release, from a `.bin` file, or from an HTTPS link, with the progress drawn on the panel
- Factory reset settings, which clear everything stored on the clock and restart it

## What it does

The encoder is the only control. Turning it moves, a short press confirms, and holding it steps back. Several screens say so along the bottom: holding the knob returns.

The frontlight is a WS2812 strip of nine LEDs. In Auto it fades out after 10 seconds. In Manual it stays until the next press. Brightness is a percentage. Color is its own screen under Light: red, green, and blue sit side by side, each in its own pill, each from 0 to 255. While that screen is open the LEDs stay on at the saved brightness, and leaving it restores the light as it was. A clockwise turn raises a value, and the color stops at 0 and 255. The phone page sets the same color with a color picker.

<p align="center">
  <img src="docs/watchface-inverted.jpg" alt="Inverted color scheme, light digits on a dark panel" width="48%">
  <img src="docs/watchface-nightlight.jpg" alt="Frontlight on, with the nine LEDs lit under the panel" width="48%">
</p>

Wi-Fi can be set up two ways. Via smartphone opens a setup network and a code to scan; the phone is then sent to the settings page. On this clock picks the network and the password on the panel. Reset under Wi-Fi forgets only the saved network. Factory settings under System forgets the light, the time, the weather, the place, the language, and the network, then restarts. That choice starts on No.

Weather is one city, in Celsius or Fahrenheit. Language, 12- or 24-hour time, daylight saving, and Wi-Fi are stored on the clock. With nothing stored yet the clock uses English, UTC+1, Europe, 24-hour time, weather on, Celsius, Auto, 10% brightness, and the warm white at red 255, green 170, blue 60. The phone page repeats those settings and adds the update: check GitHub, install the newer release, or send a `.bin` file or an HTTPS link.

## Settings on the clock

The six settings pages, in the same order as the tabs.

<table>
  <tr>
    <td align="center"><img src="docs/settings-light.jpg" alt="Light settings: frontlight, front mode, and color"><br>Light</td>
    <td align="center"><img src="docs/settings-time.jpg" alt="Time settings: timezone, daylight saving, and 12- or 24-hour time"><br>Time</td>
  </tr>
  <tr>
    <td align="center"><img src="docs/settings-weather.jpg" alt="Weather settings: weather on or off, and the city"><br>Weather</td>
    <td align="center"><img src="docs/settings-wifi.jpg" alt="Wi-Fi settings: setup and reset"><br>Wi-Fi</td>
  </tr>
  <tr>
    <td align="center"><img src="docs/settings-system.jpg" alt="System settings: language, units, invert colors, and factory reset"><br>System</td>
    <td align="center"><img src="docs/settings-update.jpg" alt="Update settings: update via phone, and update over the air"><br>Update</td>
  </tr>
</table>

## Parts

An Elecrow CrowPanel ESP32-S3 with the 5.79" e-paper panel, one EC11 encoder, and a WS2812 strip of nine LEDs. Data for the strip is GPIO 21. The pins the firmware actually drives are listed in [WIRING.md](WIRING.md).

<p align="center">
  <img src="docs/backside.jpg" alt="Back of the clock, with the encoder on top and the USB-C port" width="720">
</p>

## Compiling

[PlatformIO](https://platformio.org/), environment `esp32-s3-devkitc-1`. Wi-Fi can be entered on the clock. A network compiled into the firmware is only the fallback: copy `include/secrets.h.example` to `include/secrets.h` and fill in `WIFI_SSID` and `WIFI_PASSWORD`.

```bash
pio run -e esp32-s3-devkitc-1 -t upload
```

The panel keeps its last picture if power drops. Time and weather need Wi-Fi.

## A note on AI

I used Grok quite extensively while developing the firmware for PaperClock, in the Grok Build app (formerly Cursor). I designed the architecture, UI and overall functionality myself, but relied on AI for a lot of the actual code generation, debugging and iteration.

I’m sharing this because I think it’s useful context when looking at the code. I’m not a professional software developer, and AI made it possible for me to build a GUI and firmware that’s way beyond what I could have written from scratch.
