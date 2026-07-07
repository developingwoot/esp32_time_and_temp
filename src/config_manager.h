#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

#include <Arduino.h>

// Global configuration variables
extern String ssid;
extern String password;
extern String eapMethod;
extern String phase2Method;
extern String identity;
extern String identityPassword;
extern float latitude;
extern float longitude;
extern String posixTz;        // POSIX TZ string (e.g. "EST5EDT,M3.2.0,M11.1.0"); handles DST
extern String timezoneName;   // IANA name (e.g. "America/New_York") for display/UI only
extern bool use24HourFormat;
extern bool useCelsius;

// Function prototypes
void initConfig();
void loadConfig();
void saveConfig();
bool isWiFiConfigured();

// Format a coordinate as a string trimmed to <= 4 decimals (MET Norway requirement),
// with trailing zeros removed. Shared by config storage and the weather URL builder.
String formatCoord(float value);

#endif // CONFIG_MANAGER_H