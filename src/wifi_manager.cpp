#include "wifi_manager.h"
#include "config_manager.h"
#include "display_manager.h"
#include <WiFi.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <esp_wifi.h>

DNSServer dnsServer;
WebServer server(80);
String ipAddress;

String htmlForm = R"rawliteral(
<!DOCTYPE html><html><body>
<h2>Configure WiFi & Location</h2>
<form action="/save" method="post">
SSID: <input type="text" name="ssid"><br>
Password: <input type="password" name="password"><br><br>
Latitude: <input type="text" name="latitude"><br>
Longitude: <input type="text" name="longitude"><br><br>
<input type="submit" value="Save">
</form></body></html>
)rawliteral";

void initializeWiFi() {
    esp_wifi_set_max_tx_power(78); // Set transmitt power to max
}

void handleRoot() {
    server.send(200, "text/html", htmlForm);
}

void handleSave() {
    ssid = server.arg("ssid");
    password = server.arg("password");
    latitude = server.arg("latitude").toFloat();
    longitude = server.arg("longitude").toFloat();
    utcOffset = 0;

    saveConfig();
    server.send(200, "text/html", "Saved! Rebooting...");
    delay(1000);
    ESP.restart();
}

void handleClient(){
    // dnsServer.processNextRequest();
    server.handleClient();
}

void startHomePage() {
    server.on("/", handleRoot);
}

void startCaptivePortal() {
    Serial.println("Starting Captive Portal");
    WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
    WiFi.softAP("EndUrE", NULL, 6);
    
    // dnsServer.start(53, "*", WiFi.softAPIP());
    server.on("/", handleRoot);
    server.on("/save", HTTP_POST, handleSave);
    server.begin();

    ipAddress = "192.168.4.1";
}

void connectToWiFi() {

    if (ssid.isEmpty()) return;

    if (ssid.length() > 0) {
        WiFi.begin(ssid.c_str(), password.c_str());
        Serial.print("Connecting to WiFi");
        int attempts = 0;
        unsigned long start = millis();

        while (WiFi.status() != WL_CONNECTED && attempts < 20 && millis() - start < 30000) {
            delay(1000);
            Serial.print(".");
            attempts++;
            start = millis();
        }

        if (WiFi.status() == WL_CONNECTED) {
            Serial.println("\nConnected to WiFi!");
            Serial.print("IP Address: ");
            Serial.println(WiFi.localIP());
        } else{
            Serial.println("Failed to connect");
        }
    } 
    ipAddress = WiFi.localIP().toString();
}

bool isConnected() {
    return WiFi.status() == WL_CONNECTED;
}

String GetWiFiIPAddress() {
    return ipAddress;
}
