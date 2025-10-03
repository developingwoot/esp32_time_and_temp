#include "wifi_manager.h"
#include "config_manager.h"
#include "display_manager.h"
#include "time_manager.h"
#include <WiFi.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <esp_wifi.h>
#include <HTTPClient.h>

// External variable from main.cpp to force temperature refresh
extern float temp;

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
    size_t freeHeap = ESP.getFreeHeap();
    Serial.print("scanNetworks: freeHeap=");
    Serial.println(freeHeap);

    if (freeHeap < 20000) {
        Serial.println("Not enough heap to perform WiFi scan, skipping");
        networkCount = 0;
        return;
    }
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
    // If already connected to WiFi and not in captive portal mode, redirect to settings page
    if (isConnected() && !captivePortalActive) {
        server.sendHeader("Location", "/settings", true);
        server.send(302, "text/plain", "");
        return;
    }
    // Check free heap and avoid building a large HTML page on low memory
    size_t freeHeap = ESP.getFreeHeap();
    Serial.print("handleRoot: freeHeap=");
    Serial.println(freeHeap);

    if (freeHeap < 12000) {
        // Very low memory — send a tiny page to avoid fragmentation/OOM
        Serial.println("Low memory while serving portal, sending minimal page");
        String minimal = "<html><body><h3>Device low on memory. Please reconnect later.</h3></body></html>";
        server.send(200, "text/html", minimal);
        return;
    }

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

    // Pre-reserve capacity to reduce heap fragmentation when concatenating
    html.reserve(4096);

    // Add the network options (limit to array bounds)
    int avail = min(networkCount, 20);
    for (int i = 0; i < avail; i++) {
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
        <label>Time Format:</label>
        <input type="radio" name="timeFormat" value="12" checked> 12-Hour
        <input type="radio" name="timeFormat" value="24"> 24-Hour
        <br><br>
        <label>Temperature Unit:</label>
        <input type="radio" name="tempUnit" value="F" checked> Fahrenheit
        <input type="radio" name="tempUnit" value="C"> Celsius
        <br><br>
        <input type="submit" value="Save">
      </form>
      <script>
        // Send periodic requests to keep the connection alive
                setInterval(function() {
                    fetch('/keepalive')
                        .then(response => console.log('Keepalive sent'))
                        .catch(error => console.log('Keepalive error'));
                }, 15000);
      </script>
    </body></html>
    )rawliteral";
    
    server.send(200, "text/html", html);
}

void handleSettings() {
    String html = R"rawliteral(
    <!DOCTYPE html><html>
    <head>
      <meta name="viewport" content="width=device-width, initial-scale=1.0">
      <style>
        body { font-family: Arial; padding: 20px; }
        input { margin-bottom: 10px; width: 100%; padding: 8px; }
        input[type=submit] { background-color: #4CAF50; color: white; cursor: pointer; }
      </style>
    </head>
    <body>
      <h2>Update Location Settings</h2>
      <form action="/update_settings" method="post">
        <label>Latitude:</label>
        <input type="text" name="latitude" value=")rawliteral" + String(latitude) + R"rawliteral(">
        <br>
        <label>Longitude:</label>
        <input type="text" name="longitude" value=")rawliteral" + String(longitude) + R"rawliteral(">
        <br>
        <label>Time Format:</label>
        <input type="radio" name="timeFormat" value="12" )rawliteral" + (!use24HourFormat ? "checked" : "") + R"rawliteral(> 12-Hour
        <input type="radio" name="timeFormat" value="24" )rawliteral" + (use24HourFormat ? "checked" : "") + R"rawliteral(> 24-Hour
        <br><br>
        <label>Temperature Unit:</label>
        <input type="radio" name="tempUnit" value="F" )rawliteral" + (!useCelsius ? "checked" : "") + R"rawliteral(> Fahrenheit
        <input type="radio" name="tempUnit" value="C" )rawliteral" + (useCelsius ? "checked" : "") + R"rawliteral(> Celsius
        <br><br>
        <input type="submit" value="Update">
      </form>
    </body></html>
    )rawliteral";
    
    server.send(200, "text/html", html);
}

void handleUpdateSettings() {
    latitude = server.arg("latitude").toFloat();
    longitude = server.arg("longitude").toFloat();
    use24HourFormat = (server.arg("timeFormat") == "24");
    useCelsius = (server.arg("tempUnit") == "C");
    saveConfig();
    
    // Force immediate refresh of timezone and temperature
    Serial.println("Refreshing timezone and temperature with new coordinates");
    fetchTimezoneOffset();
    initializeTime();
    temp = -999; // This will force a temperature refresh in the next loop cycle
    
    String html = R"rawliteral(
    <!DOCTYPE html><html>
    <head>
      <meta name="viewport" content="width=device-width, initial-scale=1.0">
      <style>
        body { font-family: Arial; padding: 20px; text-align: center; }
        .success { color: green; }
        .info { color: #666; margin-top: 10px; }
        button { padding: 10px; margin-top: 20px; cursor: pointer; }
      </style>
    </head>
    <body>
      <h2 class="success">Settings Updated!</h2>
      <p>New latitude: )rawliteral" + String(latitude) + R"rawliteral(</p>
      <p>New longitude: )rawliteral" + String(longitude) + R"rawliteral(</p>
      <p>Time Format: )rawliteral" + (use24HourFormat ? "24-Hour" : "12-Hour") + R"rawliteral(</p>
      <p>Temperature Unit: )rawliteral" + (useCelsius ? "Celsius" : "Fahrenheit") + R"rawliteral(</p>
      <p class="info">Time and temperature data refreshed with new location</p>
      <button onclick="window.location.href='/settings'">Back to Settings</button>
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
    use24HourFormat = (server.arg("timeFormat") == "24");
    useCelsius = (server.arg("tempUnit") == "C");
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
        
        // Set up routes for the settings page that will remain accessible
        server.on("/settings", handleSettings);
        server.on("/update_settings", HTTP_POST, handleUpdateSettings);
        
        // Restart the server to apply the new routes
        server.begin();
        
        Serial.println("Captive portal disabled, settings page available at http://" + WiFi.localIP().toString() + "/settings");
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
    server.on("/settings", handleSettings);
    server.on("/update_settings", HTTP_POST, handleUpdateSettings);

    // Add a handler for any other request, which will redirect to the settings page.
    // This prevents crashes from unhandled requests like /favicon.ico
    server.onNotFound([]() {
        server.sendHeader("Location", "/settings", true);
        server.send(302, "text/plain", "");
    });
    
    // Make sure the server is started
    server.begin();
    Serial.println("Web server started at http://" + WiFi.localIP().toString());
}

void startCaptivePortal() {
    Serial.println("Starting Captive Portal");
    
    // Ensure WiFi is in the correct mode
    WiFi.mode(WIFI_AP);
    delay(100);
    
    // Configure the access point
    bool apConfigSuccess = WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
    Serial.print("AP Config success: ");
    Serial.println(apConfigSuccess ? "Yes" : "No");
    
    // Start the access point
    bool apStartSuccess = WiFi.softAP("EndUrE", NULL, 6);
    Serial.print("AP Start success: ");
    Serial.println(apStartSuccess ? "Yes" : "No");
    
    // Get and print the AP IP address
    IPAddress apIP = WiFi.softAPIP();
    Serial.print("AP IP address: ");
    Serial.println(apIP.toString());
    
    // Store the IP address
    ipAddress = apIP.toString();
    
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
    
    // Start the web server
    server.begin();
    Serial.println("Web server started");
    
    Serial.println("Enhanced captive portal started at " + ipAddress);
    Serial.println("Connect to WiFi network 'EndUrE' to configure");
    Serial.println("Connectivity check handlers installed");
}

void connectToWiFi() {

    if (ssid.isEmpty()) return;

    if (ssid.length() > 0) {
        WiFi.begin(ssid.c_str(), password.c_str());
        Serial.printf("Connecting to WiFi SSID: %s", ssid.c_str());
        unsigned long start = millis();

        // Wait for up to 30 seconds for a connection
        while (WiFi.status() != WL_CONNECTED && millis() - start < 30000) {
            delay(500);
            Serial.print(".");
        }

        if (WiFi.status() == WL_CONNECTED) {
            Serial.println("\nConnected to WiFi!");
            Serial.print("IP Address: ");
            Serial.println(WiFi.localIP());
        } else{
            Serial.printf("\nFailed to connect to SSID: %s\n", ssid.c_str());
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
