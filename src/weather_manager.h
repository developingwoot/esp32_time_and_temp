// weather_manager.h - Global temperature via MET Norway, fetched once/day and cached.

#ifndef WEATHER_MANAGER_H
#define WEATHER_MANAGER_H

#include <Arduino.h>

// Sentinel value: no temperature available for the requested hour / never fetched.
const float TEMP_UNAVAILABLE = -999.0f;

// Performs a single HTTP request to MET Norway and fills the 24-hour local-time
// temperature cache. Returns true on success (cache populated), false otherwise.
// On failure the previously cached values are left intact.
bool refreshDailyForecast();

// Returns the cached temperature for the given local hour (0-23), converted to the
// configured unit (Fahrenheit unless useCelsius). Returns TEMP_UNAVAILABLE if that
// hour slot has not been populated.
float getCachedTemperature(int localHour);

// True once at least one successful refresh has populated the cache.
bool hasForecastData();

#endif
