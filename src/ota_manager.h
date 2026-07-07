// ota_manager.h - Pull-based HTTPS over-the-air firmware updates.
//
// Each device periodically fetches a small version.json from a static host (GitHub
// Releases by default). If it advertises a newer semver than this build, the device
// downloads firmware.bin, flashes it, and reboots. This lets a fleet of deployed
// devices be updated remotely -- including changing how time/temperature are fetched
// in the future -- without physical access.

#ifndef OTA_MANAGER_H
#define OTA_MANAGER_H

#include <Arduino.h>

// Version of this build. Injected at compile time from the git tag by
// scripts/inject_version.py (see platformio.ini), so the tag is the single source of
// truth. This fallback only applies if that injection did not run.
#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "0.0.0-dev"
#endif

// Host serving version.json and firmware.bin. The GitHub "latest release" download
// path serves the assets attached to the most recent release. EDIT to your repo.
#define FIRMWARE_BASE_URL "https://github.com/developingwoot/esp32_time_and_temp/releases/latest/download"

// Confirms the running image after a healthy boot so the bootloader does not roll it
// back (no-op unless bootloader rollback is enabled). Call once early in setup().
void initOTA();

// Checks for and applies a newer firmware. Reboots on success; returns false when no
// update was applied (already current, network error, or update failure).
bool checkForUpdate();

#endif
