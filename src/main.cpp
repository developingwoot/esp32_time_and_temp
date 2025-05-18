#include <Arduino.h>
#include "wifi_manager.h"
#include "time_manager.h"
#include "weather_manager.h"
#include "display_manager.h"
#include "config_manager.h"


int lastHour = 0;
float temp;

void setup() {
    Serial.begin(115200);

    delay(5000);

    Serial.println("Initializing....");

    initializeWiFi();

    startDisplay();  

    initConfig();

    loadConfig(); // Loads Wi-Fi and location from NVS

    connectToWiFi();

    if (!isWiFiConfigured() || !isConnected()) {
        startCaptivePortal(); // Start web portal to collect Wi-Fi, Lat, Long
        saveConfig();         // Save after user submits the form
        showMarquee("AP SSID: ENDURE");
        showMarquee(GetWiFiIPAddress());
    } else {
        showMarquee(GetWiFiIPAddress());
        startHomePage();
        fetchTimezoneOffset();  // Get timezone from Lat/Long and store
        initializeTime();
    }
}

void loop() {
    static unsigned long lastSwitch = 0;
    static unsigned long lastConnCheck = 0;
    static bool showTime = true;
    handleClient();

    // Check internet connection every 30 seconds if captive portal is active
    if (captivePortalActive && isConnected() && millis() - lastConnCheck > 30000) {
        lastConnCheck = millis();
        if (checkInternetConnection()) {
            // If internet is available, disable the captive portal
            stopCaptivePortal();
            Serial.println("Internet connection confirmed, captive portal disabled");
        }
    }

    if (isConnected()) {
        displayCurrentTime();
        delay(5000);

        if(currentHour != lastHour || temp == -999){
            temp = getTemperature();
            lastHour = currentHour;
            Serial.println(String(temp) + " " + currentHour + " " + lastHour);
        }

        if(temp != -999){
            displayTemperature(temp);
            delay(5000);
        } else {
            Serial.println("Unable to update temp " + String(currentHour) + " " + String(lastHour));
        }
    } else {
        displayYear(1969);
    }
}
