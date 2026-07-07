#include <Arduino.h>
#include "wifi_manager.h"
#include "time_manager.h"
#include "weather_manager.h"
#include "display_manager.h"
#include "config_manager.h"
#include "ota_manager.h"

// Forecast refresh cadence. One MET Norway request per day serves all 24 hours from
// cache (fleet-friendly). On failure we retry sooner, backing off up to a cap.
static const unsigned long REFRESH_INTERVAL_MS = 24UL * 60UL * 60UL * 1000UL; // 24 h
static const unsigned long RETRY_COOLDOWN_MS   = 15UL * 60UL * 1000UL;        // 15 min
static const unsigned long MAX_COOLDOWN_MS     = 60UL * 60UL * 1000UL;        // 60 min

static unsigned long nextForecastMs = 0;                 // 0 => fetch on first loop
static unsigned long currentCooldownMs = RETRY_COOLDOWN_MS;

// Refresh the daily forecast when due. On success schedule the next refresh ~24h out
// and run the daily OTA check; on failure retry after a (backing-off) cooldown while
// keeping the last good cached values on the display.
static void serviceForecast() {
    unsigned long now = millis();
    if ((long)(now - nextForecastMs) < 0) {
        return; // not due yet
    }

    if (refreshDailyForecast()) {
        nextForecastMs = now + REFRESH_INTERVAL_MS;
        currentCooldownMs = RETRY_COOLDOWN_MS; // reset backoff
        checkForUpdate();                      // piggyback the once-per-day OTA check
    } else {
        nextForecastMs = now + currentCooldownMs;
        currentCooldownMs = min(currentCooldownMs * 2UL, MAX_COOLDOWN_MS);
        Serial.printf("Forecast retry scheduled in %lu min\n", currentCooldownMs / 60000UL);
    }
}

void setup() {
    Serial.begin(115200);

    delay(5000);

    Serial.println("Initializing....");

    initOTA(); // mark the running image valid (rollback safety)

    initializeWiFi();

    startDisplay();

    initConfig();

    loadConfig(); // Loads Wi-Fi, location and timezone from NVS

    connectToWiFi();

    if (!isWiFiConfigured() || !isConnected()) {
        Serial.println("WiFi not configured or not connected, starting captive portal");
        startCaptivePortal(); // Start web portal to collect Wi-Fi, Lat, Long, Timezone
        saveConfig();         // Save after user submits the form

        Serial.println("Displaying captive portal information on TM1637");
        showMarquee("AP SSID EndUrE");
        delay(1000);

        String ipAddr = GetWiFiIPAddress();
        Serial.print("IP Address to display: ");
        Serial.println(ipAddr);
        showMarquee(ipAddr);

    } else {
        Serial.println("WiFi connected, displaying IP address");
        showMarquee(GetWiFiIPAddress());
        startHomePage();
        initializeTime(); // applies timezone (POSIX TZ + DST) and starts NTP
    }
}

void loop() {
    static unsigned long lastConnCheck = 0;
    handleClient();

    // Check internet connection every 30 seconds if captive portal is active
    if (captivePortalActive && isConnected() && millis() - lastConnCheck > 30000) {
        lastConnCheck = millis();
        if (checkInternetConnection()) {
            stopCaptivePortal();
            Serial.println("Internet connection confirmed, captive portal disabled");
        }
    }

    if (isConnected()) {
        serviceForecast(); // refresh once/day (with retry) + daily OTA check

        displayCurrentTime();
        delay(5000);

        float t = getCachedTemperature(currentHour);
        if (t != TEMP_UNAVAILABLE) {
            displayTemperature(t);
            delay(5000);
        } else {
            Serial.println("Temperature unavailable for hour " + String(currentHour));
        }
    } else {
        displayYear(1968);
        // Backstop to WiFi.setAutoReconnect: nudge a reconnect periodically so a card
        // that drops offline recovers on its own instead of waiting for a reboot.
        static unsigned long lastReconnect = 0;
        if (millis() - lastReconnect > 30000) {
            lastReconnect = millis();
            Serial.println("WiFi down, attempting reconnect...");
            reconnectWiFi();
        }
    }
}
