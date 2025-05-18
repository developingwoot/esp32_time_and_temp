// weather_manager.cpp - Fetches weather data from weather.gov API

#include "weather_manager.h"
#include "config_manager.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

float getTemperature() {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("WiFi not connected, cannot fetch temperature.");
        return -999; // Error value
    }

    HTTPClient http;
    String url = "https://api.weather.gov/points/" + String(latitude) + "," + String(longitude);
    http.begin(url);
    http.addHeader("Accept", "application/json");
    http.setUserAgent("ESP32WeatherClient/1.0");

    float temperature = -999; // Default error value

    int httpCode = http.GET();
    if (httpCode > 0) {
        String payload = http.getString();


        JsonDocument doc;
        deserializeJson(doc, payload);

        if (doc["properties"]["forecastHourly"].is<String>()) {
            String forecastUrl = doc["properties"]["forecastHourly"].as<String>();

            http.end(); // End previous connection
            http.begin(forecastUrl);
            http.addHeader("Accept", "application/json");
            http.setUserAgent("ESP32WeatherClient/1.0");

            int forecastCode = http.GET();
            if (forecastCode > 0) {
                String forecastPayload = http.getString();

                JsonDocument forecastDoc;
                deserializeJson(forecastDoc, forecastPayload);

                if (forecastDoc["properties"]["periods"][0]["temperature"].is<float>()) {
                    temperature = forecastDoc["properties"]["periods"][0]["temperature"].as<float>();
                }
            } else {
                Serial.printf("Failed to fetch forecast data, error: %s\n", http.errorToString(forecastCode).c_str());
            }
        }
    } else {
        Serial.printf("Failed to fetch gridpoint data, error: %s\n", http.errorToString(httpCode).c_str());
    }

    http.end();
    return temperature;
}
