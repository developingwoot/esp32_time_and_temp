#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

#include <Arduino.h>

extern String ssid;
extern String password;
extern String eapMethod;
extern String phase2Method;
extern String identity;
extern String identityPassword;
extern float latitude;
extern float longitude;
extern int utcOffset;

void initConfig();
void loadConfig();
void saveConfig();
bool isWiFiConfigured();

#endif
