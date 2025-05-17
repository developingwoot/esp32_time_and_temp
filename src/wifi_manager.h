#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>

void initializeWiFi();
void handleClient();
void startCaptivePortal();
void startHomePage();
void connectToWiFi();
bool isConnected();
String GetWiFiIPAddress();

#endif
