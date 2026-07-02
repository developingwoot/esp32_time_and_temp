# esp32_time_and_temp

A simple ESP32 project that connects to your Wi-Fi, gets the local time and current
temperature from the internet, and shows them on a TM1637 4-digit display.

## Features

- **Global temperature** via [MET Norway](https://api.met.no/) — works anywhere in the
  world, no API key required.
- **Automatic local time with DST** — the configured timezone is applied as a POSIX TZ
  string, so daylight-saving transitions are handled automatically and indefinitely.
  Time stays accurate via NTP (`pool.ntp.org`).
- **Captive-portal setup** — connect to the `EndUrE` access point to configure Wi-Fi,
  location, timezone, time format (12/24h) and temperature unit (°F/°C). A "Use my
  location" button fills coordinates from the setup device's browser, and the timezone
  is auto-detected from the browser.
- **One request per day** — the full day's hourly forecast is fetched in a single call
  and served from an on-device cache; failed fetches retry after a cooldown.
- **Over-the-air (OTA) updates** — devices check a `version.json` on a static host and
  self-update when a newer firmware is published.

## Configuration

Edit these constants before flashing if you redistribute the firmware:

- `WEATHER_USER_AGENT` in [src/weather_manager.cpp](src/weather_manager.cpp) — MET
  Norway's terms require an identifying User-Agent with a contact (email or URL).
- `FIRMWARE_BASE_URL` / `FIRMWARE_VERSION` in [src/ota_manager.h](src/ota_manager.h) —
  where devices pull OTA updates from, and the build version.

## OTA release process

1. Bump `FIRMWARE_VERSION` in [src/ota_manager.h](src/ota_manager.h) and build
   (`pio run`). The image is at `.pio/build/esp32-c3-devkitm-1/firmware.bin`.
2. Publish a GitHub release whose assets include that `firmware.bin` and a
   `version.json`:
   ```json
   { "version": "1.0.1", "url": "https://github.com/<user>/<repo>/releases/latest/download/firmware.bin" }
   ```
3. Devices detect the newer version on their next daily check, download, and reboot.
   A bad image rolls back if bootloader rollback is enabled.

## Attribution

Weather data from **MET Norway** (https://api.met.no/), licensed under
[CC-BY 4.0](https://creativecommons.org/licenses/by/4.0/). MET Norway's free, no-key API
permits commercial use with attribution.

## Build

PlatformIO project for the `esp32-c3-devkitm-1` board:

```
pio run                 # build
pio run -t upload       # flash over USB
pio run -t monitor      # serial monitor (115200)
```
