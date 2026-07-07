#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include "config_manager.h"

void initializeWiFi();
void handleClient();
void startCaptivePortal();
void stopCaptivePortal();
void startHomePage();
void connectToWiFi();
void reconnectWiFi();
bool isConnected();
bool checkInternetConnection();
String GetWiFiIPAddress();
void scanNetworks();
void handleSettings();
void handleUpdateSettings();

extern bool captivePortalActive;

#endif
