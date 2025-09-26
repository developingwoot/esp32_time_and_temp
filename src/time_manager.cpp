// time_manager.cpp - Time handling, including NTP and timezone conversion

#include "time_manager.h"
#include "config_manager.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include "display_manager.h"

const char* ntpServer = "pool.ntp.org";

int currentHour = 0;

void fetchTimezoneOffset() {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("WiFi not connected, cannot fetch timezone.");
        return;
    }

    if(utcOffset != 0) {
        Serial.println("UTC offset already set");
    }

    HTTPClient http;
    String url = "https://api.open-meteo.com/v1/forecast?latitude=" + String(latitude) + "&longitude=" + String(longitude) + "&current_weather=true&timezone=auto";

    Serial.println(url);

    http.setTimeout(30000); 

    http.begin(url);

    int httpCode = http.GET();
    if (httpCode > 0) {
        String payload = http.getString();
        JsonDocument doc;
        deserializeJson(doc, payload);

        if (doc["utc_offset_seconds"].is<int>()) {
            utcOffset = doc["utc_offset_seconds"].as<int>() / 3600; // Convert to hours
            saveConfig();
        }
    } else {
        Serial.printf("Timezone fetch failed, error: %s\n", http.errorToString(httpCode).c_str());
    }

    http.end();
}

void displayCurrentTime() {
    struct tm timeInfo;
    if (!getLocalTime(&timeInfo)) {
        Serial.println("Failed to obtain time");
        return;
    }

    int hour = timeInfo.tm_hour + utcOffset;
    if (hour < 0) hour += 24;
    if (hour >= 24) hour -= 24;

    currentHour = hour; // Store the 24-hour format for logic

    int displayHour = hour;
    bool isPM = false; // Not used in 24h mode

    if (!use24HourFormat) {
        if (displayHour >= 12) {
            isPM = true;
            if (displayHour > 12) displayHour -= 12;
        } else if (displayHour == 0) {
            displayHour = 12;
        }
    }

    int minute = timeInfo.tm_min;

    displayTime(displayHour, minute, isPM);
}

void initializeTime() {
    Serial.println("Initialize Time " + String(utcOffset));
    configTime(utcOffset, 0, ntpServer);
    struct tm timeInfo;
    if (!getLocalTime(&timeInfo)) {
        Serial.println("Failed to obtain NTP time");
    }
}
