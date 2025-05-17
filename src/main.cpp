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
    static bool showTime = true;
    handleClient();

    if (isConnected()) {
        displayCurrentTime();
        delay(5000);

        if(currentHour != lastHour){
            temp = getTemperature();
            lastHour = currentHour;
            Serial.println(String(temp) + " " + currentHour + " " + lastHour);
        }

        if(temp != -999){

            displayTemperature(temp);
            delay(5000);
        }
    } else {
        displayYear(1969);
    }
}
