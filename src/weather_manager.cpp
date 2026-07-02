// weather_manager.cpp - Fetches global temperature from MET Norway (api.met.no).
//
// MET Norway Locationforecast 2.0 is free, requires no API key, covers the whole
// globe, and permits commercial use under CC-BY 4.0 (attribution + an identifying
// User-Agent). A single "compact" request returns a full hourly timeseries, so we
// fetch once per day and serve every hour from a local cache -- friendly to the API
// and to a large fleet of devices.
//
// Attribution: Weather data from MET Norway (https://api.met.no/), CC-BY 4.0.

#include "weather_manager.h"
#include "config_manager.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>

// MET Norway requires a descriptive User-Agent identifying the application and a
// contact. Update the contact if you redistribute this firmware.
#define WEATHER_USER_AGENT "ESP32TimeTemp/1.0 developingwoot@gmail.com"

// Cache of temperatures in Celsius, indexed by local hour (0-23). Stored unit-agnostic
// (Celsius) and converted at read time so a units change needs no re-fetch.
static float hourlyTempsC[24];
static bool g_hasData = false;

// Convert a UTC calendar time to a Unix epoch (TZ-independent; Howard Hinnant's
// days-from-civil algorithm). Needed because MET timestamps are UTC but we want to
// bucket them by *local* hour using the DST-aware runtime.
static time_t tmToEpochUTC(int year, int month, int day, int hour, int minute, int second) {
    year -= (month <= 2);
    int era = (year >= 0 ? year : year - 399) / 400;
    unsigned yoe = (unsigned)(year - era * 400);
    unsigned doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    long days = (long)era * 146097 + (long)doe - 719468;
    return (time_t)days * 86400 + (time_t)hour * 3600 + (time_t)minute * 60 + second;
}

bool refreshDailyForecast() {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("WiFi not connected, cannot fetch temperature.");
        return false;
    }

    String url = "https://api.met.no/weatherapi/locationforecast/2.0/compact?lat=" +
                 formatCoord(latitude) + "&lon=" + formatCoord(longitude);
    Serial.println("Fetching forecast: " + url);

    HTTPClient http;
    http.setTimeout(30000);
    http.begin(url);
    http.addHeader("Accept", "application/json");
    http.setUserAgent(WEATHER_USER_AGENT);

    int httpCode = http.GET();
    if (httpCode != 200) {
        Serial.printf("Forecast fetch failed, HTTP code: %d (%s)\n",
                      httpCode, http.errorToString(httpCode).c_str());
        http.end();
        return false;
    }

    // Stream-parse with a filter so only the fields we need are materialized in RAM,
    // not the whole (large) payload. The filter on timeseries[0] is applied to every
    // element of the array.
    JsonDocument filter;
    JsonObject tsFilter = filter["properties"]["timeseries"].add<JsonObject>();
    tsFilter["time"] = true;
    tsFilter["data"]["instant"]["details"]["air_temperature"] = true;

    JsonDocument doc;
    DeserializationError err =
        deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();

    if (err) {
        Serial.printf("Forecast JSON parse failed: %s\n", err.c_str());
        return false;
    }

    JsonArray series = doc["properties"]["timeseries"].as<JsonArray>();
    if (series.isNull()) {
        Serial.println("Forecast contained no timeseries.");
        return false;
    }

    // Work on a temporary buffer so a partial parse never corrupts the live cache.
    float fresh[24];
    bool filled[24] = {false};
    int filledCount = 0;

    for (JsonObject entry : series) {
        const char* timeStr = entry["time"];
        if (!timeStr) continue;
        if (!entry["data"]["instant"]["details"]["air_temperature"].is<float>()) continue;

        int Y, Mo, D, H, Mi = 0, S = 0;
        // ISO-8601 UTC, e.g. "2026-06-16T14:00:00Z"
        if (sscanf(timeStr, "%d-%d-%dT%d:%d:%d", &Y, &Mo, &D, &H, &Mi, &S) < 4) continue;

        time_t epoch = tmToEpochUTC(Y, Mo, D, H, Mi, S);
        struct tm local;
        localtime_r(&epoch, &local); // honors the TZ set by configTzTime() -> DST aware
        int localHour = local.tm_hour;
        if (localHour < 0 || localHour > 23) continue;

        if (!filled[localHour]) {
            fresh[localHour] = entry["data"]["instant"]["details"]["air_temperature"].as<float>();
            filled[localHour] = true;
            filledCount++;
            if (filledCount == 24) break; // all hours covered
        }
    }

    if (filledCount == 0) {
        Serial.println("Forecast had no usable hourly temperatures.");
        return false;
    }

    for (int h = 0; h < 24; h++) {
        if (filled[h]) hourlyTempsC[h] = fresh[h];
        else if (!g_hasData) hourlyTempsC[h] = TEMP_UNAVAILABLE; // leave stale-but-good on refresh
    }
    g_hasData = true;
    Serial.printf("Forecast cache updated (%d/24 hours).\n", filledCount);
    return true;
}

float getCachedTemperature(int localHour) {
    if (!g_hasData) return TEMP_UNAVAILABLE; // never populated (zero-initialized array)
    if (localHour < 0 || localHour > 23) return TEMP_UNAVAILABLE;
    float c = hourlyTempsC[localHour];
    if (c == TEMP_UNAVAILABLE) return TEMP_UNAVAILABLE;
    return useCelsius ? c : (c * 9.0f / 5.0f + 32.0f);
}

bool hasForecastData() {
    return g_hasData;
}
