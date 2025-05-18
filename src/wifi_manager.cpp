#include "wifi_manager.h"
#include "config_manager.h"
#include "display_manager.h"
#include <WiFi.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <esp_wifi.h>
#include <HTTPClient.h>

DNSServer dnsServer;
WebServer server(80);
String ipAddress;

// Store scanned networks
int networkCount = 0;
String networks[20]; // Store up to 20 networks

// Flag to track captive portal status
bool captivePortalActive = false;

void initializeWiFi() {
    esp_wifi_set_max_tx_power(78); // Set transmitt power to max
}

void scanNetworks() {
    Serial.println("Scanning for WiFi networks...");
    networkCount = WiFi.scanNetworks();
    Serial.print("Found ");
    Serial.print(networkCount);
    Serial.println(" networks");
    
    for (int i = 0; i < networkCount && i < 20; i++) {
        networks[i] = WiFi.SSID(i);
        Serial.print(i + 1);
        Serial.print(": ");
        Serial.println(networks[i]);
    }
}

// Handle connectivity check requests from various operating systems
void handleConnectivityChecks() {
    Serial.println("Connectivity check request received");
    // Return a 200 OK response to make the device think it has internet
    server.send(200, "text/html", "Success");
}

// Handle keepalive requests
void handleKeepalive() {
    server.send(200, "text/plain", "OK");
}

void handleRoot() {
    String html = R"rawliteral(
    <!DOCTYPE html><html>
    <head>
      <meta name="viewport" content="width=device-width, initial-scale=1.0">
      <style>
        body { font-family: Arial; padding: 20px; }
        select, input { margin-bottom: 10px; width: 100%; padding: 8px; }
        input[type=submit] { background-color: #4CAF50; color: white; cursor: pointer; }
      </style>
    </head>
    <body>
      <h2>Configure WiFi</h2>
      <form action="/save" method="post">
        <label>Select Network:</label>
        <select name="ssid" id="ssid">
    )rawliteral";

    // Add the network options
    for (int i = 0; i < networkCount; i++) {
        html += "<option value=\"" + networks[i] + "\">" + networks[i] + "</option>";
    }

    html += R"rawliteral(
        </select>
        <br>
        <label>Or enter manually:</label>
        <input type="text" name="ssid_manual" placeholder="SSID">
        <br>
        <label>Password:</label>
        <input type="password" name="password">
        <br>
        <label>Latitude:</label>
        <input type="text" name="latitude">
        <br>
        <label>Longitude:</label>
        <input type="text" name="longitude">
        <br>
        <input type="submit" value="Save">
      </form>
      <script>
        // Send periodic requests to keep the connection alive
        setInterval(function() {
          fetch('/keepalive')
            .then(response => console.log('Keepalive sent'))
            .catch(error => console.log('Keepalive error'));
        }, 5000);
      </script>
    </body></html>
    )rawliteral";
    
    server.send(200, "text/html", html);
}

void handleSave() {
    String selectedSsid = server.arg("ssid");
    String manualSsid = server.arg("ssid_manual");
    
    // Use manual SSID if provided, otherwise use selected SSID
    if (manualSsid.length() > 0) {
        ssid = manualSsid;
    } else {
        ssid = selectedSsid;
    }
    
    password = server.arg("password");
    latitude = server.arg("latitude").toFloat();
    longitude = server.arg("longitude").toFloat();
    utcOffset = 0;

    saveConfig();
    server.send(200, "text/html", "Saved! Rebooting...");
    delay(1000);
    ESP.restart();
}

void stopCaptivePortal() {
    if (captivePortalActive) {
        Serial.println("Stopping captive portal");
        dnsServer.stop();
        WiFi.softAPdisconnect(true);
        captivePortalActive = false;
        Serial.println("Captive portal disabled");
    }
}

bool checkInternetConnection() {
    if (!isConnected()) {
        return false;
    }
    
    Serial.println("Checking internet connection...");
    HTTPClient http;
    http.begin("http://www.google.com");
    int httpCode = http.GET();
    http.end();
    
    bool connected = (httpCode == HTTP_CODE_OK);
    Serial.println(connected ? "Internet connection available" : "No internet connection");
    return connected;
}

void handleClient(){
    if (captivePortalActive) {
        dnsServer.processNextRequest();
    }
    server.handleClient();
}

void startHomePage() {
    server.on("/", handleRoot);
}

void startCaptivePortal() {
    Serial.println("Starting Captive Portal");
    WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
    WiFi.softAP("EndUrE", NULL, 6);
    
    // Scan for networks
    scanNetworks();
    
    // Start DNS server for captive portal
    dnsServer.start(53, "*", WiFi.softAPIP());
    
    // Set captive portal as active
    captivePortalActive = true;
    
    // Set up normal routes
    server.on("/", handleRoot);
    server.on("/save", HTTP_POST, handleSave);
    server.on("/keepalive", handleKeepalive);
    
    // Add handlers for common connectivity check URLs
    server.on("/generate_204", handleConnectivityChecks);           // Android
    server.on("/gen_204", handleConnectivityChecks);                // Android
    server.on("/ncsi.txt", handleConnectivityChecks);               // Windows
    server.on("/hotspot-detect.html", handleConnectivityChecks);    // iOS/macOS
    server.on("/library/test/success.html", handleConnectivityChecks); // iOS/macOS
    server.on("/connecttest.txt", handleConnectivityChecks);        // Windows
    server.on("/redirect", handleConnectivityChecks);               // Windows
    server.on("/success.txt", handleConnectivityChecks);            // Generic
    
    // Redirect all other requests to the portal
    server.onNotFound(handleRoot);
    
    server.begin();

    ipAddress = "192.168.4.1";
    
    Serial.println("Enhanced captive portal started at " + ipAddress);
    Serial.println("Connect to WiFi network 'EndUrE' to configure");
    Serial.println("Connectivity check handlers installed");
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
