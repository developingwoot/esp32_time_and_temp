// time_manager.cpp - NTP time with automatic local-time + DST via POSIX TZ strings.
//
// The configured POSIX TZ string (see config_manager / tz_table.h) encodes both the
// UTC offset and the DST transition rules. configTzTime() hands it to newlib, after
// which getLocalTime() returns correct local wall-clock time year-round with no
// further network calls. SNTP keeps the absolute time accurate.

#include "time_manager.h"
#include "config_manager.h"
#include <WiFi.h>
#include <time.h>
#include "esp_sntp.h"
#include "display_manager.h"

const char* ntpServer = "pool.ntp.org";

int currentHour = 0;

void displayCurrentTime() {
    struct tm timeInfo;
    if (!getLocalTime(&timeInfo)) {
        Serial.println("Failed to obtain time");
        return;
    }

    // getLocalTime already applied the timezone + DST from the POSIX TZ string.
    currentHour = timeInfo.tm_hour; // 24-hour local hour, used for the temperature cache

    int displayHour = currentHour;
    bool isPM = false; // unused in 24h mode

    if (!use24HourFormat) {
        if (displayHour >= 12) {
            isPM = true;
            if (displayHour > 12) displayHour -= 12;
        } else if (displayHour == 0) {
            displayHour = 12;
        }
    }

    displayTime(displayHour, timeInfo.tm_min, isPM);
}

void initializeTime() {
    Serial.println("Initializing time with TZ: " + posixTz);
    // Re-sync NTP roughly hourly so long-running devices don't drift.
    sntp_set_sync_interval(60 * 60 * 1000);
    configTzTime(posixTz.c_str(), ntpServer);

    struct tm timeInfo;
    if (!getLocalTime(&timeInfo)) {
        Serial.println("Failed to obtain NTP time");
    }
}
