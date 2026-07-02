#include "wifi_manager.h"
#include "config_manager.h"
#include "display_manager.h"
#include "time_manager.h"
#include "weather_manager.h"
#include "tz_table.h"
#include <WiFi.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <esp_wifi.h>
#include <HTTPClient.h>

// Escape characters that would otherwise be interpreted as HTML markup, to prevent
// injection via untrusted values (scanned SSID names, echoed form fields).
static String htmlEscape(const String& in) {
    String out;
    out.reserve(in.length() + 8);
    for (size_t i = 0; i < in.length(); i++) {
        char c = in[i];
        switch (c) {
            case '&': out += "&amp;";  break;
            case '<': out += "&lt;";   break;
            case '>': out += "&gt;";   break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&#39;"; break;
            default: out += c;
        }
    }
    return out;
}

// Validate geographic coordinates. Rejects out-of-range values (which previously could
// produce bad request URLs).
static bool validCoords(float lat, float lon) {
    return lat >= -90.0f && lat <= 90.0f && lon >= -180.0f && lon <= 180.0f;
}

// Build <option> tags for the timezone dropdown from the bundled tz table, marking the
// currently-selected IANA name. Keeps the dropdown in sync with what the device can map.
static String buildTimezoneOptions(const String& selectedName) {
    String opts;
    opts.reserve(TZ_TABLE_SIZE * 48);
    bool matched = false;
    for (size_t i = 0; i < TZ_TABLE_SIZE; i++) {
        String name = TZ_TABLE[i].iana;
        bool sel = name.equals(selectedName);
        if (sel) matched = true;
        opts += "<option value=\"" + name + "\"" + (sel ? " selected" : "") + ">" + name + "</option>";
    }
    // If the stored zone isn't in the table (e.g. auto-detected), still show it selected.
    if (!matched && selectedName.length() > 0) {
        opts += "<option value=\"" + htmlEscape(selectedName) + "\" selected>" +
                htmlEscape(selectedName) + "</option>";
    }
    return opts;
}

// Human-readable name for a wl_status_t value, for connection diagnostics.
// WL_NO_SSID_AVAIL = AP not found; WL_CONNECT_FAILED = bad password / auth rejected.
static const char* wifiStatusName(wl_status_t status) {
    switch (status) {
        case WL_IDLE_STATUS:    return "IDLE";
        case WL_NO_SSID_AVAIL:  return "NO_SSID_AVAIL";
        case WL_SCAN_COMPLETED: return "SCAN_COMPLETED";
        case WL_CONNECTED:      return "CONNECTED";
        case WL_CONNECT_FAILED: return "CONNECT_FAILED";
        case WL_CONNECTION_LOST:return "CONNECTION_LOST";
        case WL_DISCONNECTED:   return "DISCONNECTED";
        case WL_NO_SHIELD:      return "NO_SHIELD";
        default:                return "UNKNOWN";
    }
}

// Log association and disconnect events. The disconnect reason code is the key
// diagnostic: e.g. 15 = 4-way handshake/auth failure (bad password), 200 = beacon
// timeout (range/interference), 201 = AP not found.
static void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
    switch (event) {
        case ARDUINO_EVENT_WIFI_STA_CONNECTED:
            Serial.println("WiFi: associated to AP");
            break;
        case ARDUINO_EVENT_WIFI_STA_GOT_IP:
            Serial.printf("WiFi: got IP %s\n", WiFi.localIP().toString().c_str());
            break;
        case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
            Serial.printf("WiFi: disconnected, reason=%d\n",
                          info.wifi_sta_disconnected.reason);
            break;
        default:
            break;
    }
}

DNSServer dnsServer;
WebServer server(80);
String ipAddress;

// Store scanned networks
int networkCount = 0;
String networks[20]; // Store up to 20 networks

// Flag to track captive portal status
bool captivePortalActive = false;

void initializeWiFi() {
    WiFi.persistent(false);                        // avoid NVS wear from repeated begin()
    WiFi.mode(WIFI_STA);                           // starts driver (needed for calls below)
    WiFi.setSleep(false);                          // no modem sleep -> steadier link
    WiFi.setAutoReconnect(true);                   // core re-associates on drop
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);     // find the best AP, not just the first
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL); // then pick the strongest
    WiFi.setMinSecurity(WIFI_AUTH_WPA2_PSK);       // accept WPA2, WPA2/WPA3-mixed, WPA3
    // Moderate TX power: max (19.5 dBm) during association can brown out USB-powered C3
    // boards at boot. Bump toward WIFI_POWER_19_5dBm if range regresses.
    WiFi.setTxPower(WIFI_POWER_11dBm);
    WiFi.onEvent(onWiFiEvent);                     // log association/disconnect reasons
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
        input[type=radio] { width: auto; margin: 0 6px 0 0; padding: 0; vertical-align: middle; }
        .radio-group { margin-bottom: 12px; }
        .radio-group > span { display: block; margin-bottom: 6px; }
        .radio-group label { display: inline-block; margin-right: 20px; }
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

    // Add the network options (limit to array bounds). Escape SSIDs to prevent
    // HTML injection via a crafted network name.
    int avail = min(networkCount, 20);
    for (int i = 0; i < avail; i++) {
        String safe = htmlEscape(networks[i]);
        html += "<option value=\"" + safe + "\">" + safe + "</option>";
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
        <button type="button" id="locBtn" onclick="useMyLocation()">Use my location</button>
        <label>Latitude:</label>
        <input type="text" name="latitude" id="latitude">
        <br>
        <label>Longitude:</label>
        <input type="text" name="longitude" id="longitude">
        <br>
        <label>Timezone:</label>
        <select name="timezone" id="timezone">
    )rawliteral";

    html += buildTimezoneOptions(timezoneName);

    html += R"rawliteral(
        </select>
        <br>
        <div class="radio-group">
          <span>Time Format:</span>
          <label><input type="radio" name="timeFormat" value="12" checked> 12-Hour</label>
          <label><input type="radio" name="timeFormat" value="24"> 24-Hour</label>
        </div>
        <div class="radio-group">
          <span>Temperature Unit:</span>
          <label><input type="radio" name="tempUnit" value="F" checked> Fahrenheit</label>
          <label><input type="radio" name="tempUnit" value="C"> Celsius</label>
        </div>
        <input type="submit" value="Save">
      </form>
      <script>
        // Auto-select the timezone reported by THIS browser (no server/API call).
        (function() {
          try {
            var tz = Intl.DateTimeFormat().resolvedOptions().timeZone;
            if (!tz) return;
            var sel = document.getElementById('timezone');
            for (var i = 0; i < sel.options.length; i++) {
              if (sel.options[i].value === tz) { sel.selectedIndex = i; return; }
            }
            var o = document.createElement('option');
            o.value = tz; o.text = tz; o.selected = true; sel.add(o);
          } catch (e) {}
        })();
        // Fill lat/lon from the browser's geolocation (4 decimals for MET Norway).
        function useMyLocation() {
          if (!navigator.geolocation) { alert('Geolocation not supported'); return; }
          document.getElementById('locBtn').innerText = 'Locating...';
          navigator.geolocation.getCurrentPosition(function(p) {
            document.getElementById('latitude').value = p.coords.latitude.toFixed(4);
            document.getElementById('longitude').value = p.coords.longitude.toFixed(4);
            document.getElementById('locBtn').innerText = 'Use my location';
          }, function() {
            alert('Could not get location; enter it manually.');
            document.getElementById('locBtn').innerText = 'Use my location';
          });
        }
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
        input[type=radio] { width: auto; margin: 0 6px 0 0; padding: 0; vertical-align: middle; }
        .radio-group { margin-bottom: 12px; }
        .radio-group > span { display: block; margin-bottom: 6px; }
        .radio-group label { display: inline-block; margin-right: 20px; }
      </style>
    </head>
    <body>
      <h2>Update Location Settings</h2>
      <form action="/update_settings" method="post">
        <label>Latitude:</label>
        <input type="text" name="latitude" id="latitude" value=")rawliteral" + htmlEscape(formatCoord(latitude)) + R"rawliteral(">
        <br>
        <label>Longitude:</label>
        <input type="text" name="longitude" id="longitude" value=")rawliteral" + htmlEscape(formatCoord(longitude)) + R"rawliteral(">
        <br>
        <label>Timezone:</label>
        <select name="timezone" id="timezone">)rawliteral" + buildTimezoneOptions(timezoneName) + R"rawliteral(</select>
        <br>
        <div class="radio-group">
          <span>Time Format:</span>
          <label><input type="radio" name="timeFormat" value="12" )rawliteral" + (!use24HourFormat ? "checked" : "") + R"rawliteral(> 12-Hour</label>
          <label><input type="radio" name="timeFormat" value="24" )rawliteral" + (use24HourFormat ? "checked" : "") + R"rawliteral(> 24-Hour</label>
        </div>
        <div class="radio-group">
          <span>Temperature Unit:</span>
          <label><input type="radio" name="tempUnit" value="F" )rawliteral" + (!useCelsius ? "checked" : "") + R"rawliteral(> Fahrenheit</label>
          <label><input type="radio" name="tempUnit" value="C" )rawliteral" + (useCelsius ? "checked" : "") + R"rawliteral(> Celsius</label>
        </div>
        <input type="submit" value="Update">
      </form>
    </body></html>
    )rawliteral";

    server.send(200, "text/html", html);
}

void handleUpdateSettings() {
    float newLat = server.arg("latitude").toFloat();
    float newLon = server.arg("longitude").toFloat();

    if (!validCoords(newLat, newLon)) {
        server.send(400, "text/html",
            "<html><body><h3>Invalid coordinates.</h3>"
            "<p>Latitude must be -90..90 and longitude -180..180.</p>"
            "<button onclick=\"history.back()\">Back</button></body></html>");
        return;
    }

    latitude = newLat;
    longitude = newLon;
    timezoneName = server.arg("timezone");
    posixTz = lookupPosixTz(timezoneName);
    use24HourFormat = (server.arg("timeFormat") == "24");
    useCelsius = (server.arg("tempUnit") == "C");
    saveConfig();

    // Apply the new timezone and re-fetch the forecast for the new location now.
    Serial.println("Refreshing timezone and temperature with new settings");
    initializeTime();
    refreshDailyForecast();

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
      <p>New latitude: )rawliteral" + htmlEscape(formatCoord(latitude)) + R"rawliteral(</p>
      <p>New longitude: )rawliteral" + htmlEscape(formatCoord(longitude)) + R"rawliteral(</p>
      <p>Timezone: )rawliteral" + htmlEscape(timezoneName) + R"rawliteral(</p>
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

    float newLat = server.arg("latitude").toFloat();
    float newLon = server.arg("longitude").toFloat();
    if (!validCoords(newLat, newLon)) {
        server.send(400, "text/html",
            "<html><body><h3>Invalid coordinates.</h3>"
            "<p>Latitude must be -90..90 and longitude -180..180.</p>"
            "<button onclick=\"history.back()\">Back</button></body></html>");
        return;
    }
    latitude = newLat;
    longitude = newLon;
    timezoneName = server.arg("timezone");
    posixTz = lookupPosixTz(timezoneName);
    use24HourFormat = (server.arg("timeFormat") == "24");
    useCelsius = (server.arg("tempUnit") == "C");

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

    // Retry a few times before giving up to the captive portal. A single attempt is
    // prone to missing on boot (RF/driver race), which is the main cause of the
    // intermittent connects seen in the field.
    const int maxAttempts = 3;
    for (int attempt = 1; attempt <= maxAttempts && WiFi.status() != WL_CONNECTED; attempt++) {
        WiFi.disconnect(true);   // clear any half-open state from a prior attempt
        delay(100);
        WiFi.mode(WIFI_STA);     // ensure station mode (captive portal may have left AP mode)
        WiFi.begin(ssid.c_str(), password.c_str());
        Serial.printf("WiFi attempt %d/%d, SSID: %s", attempt, maxAttempts, ssid.c_str());

        unsigned long start = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
            delay(500);
            Serial.print(".");
        }

        if (WiFi.status() == WL_CONNECTED) {
            Serial.print("\nConnected to WiFi! IP Address: ");
            Serial.println(WiFi.localIP());
        } else {
            // Log the final status so a wrong password / auth rejection can be told
            // apart from a missing AP or weak-signal timeout.
            Serial.printf("\nAttempt %d failed for SSID: %s (status=%d %s)\n",
                          attempt, ssid.c_str(), WiFi.status(), wifiStatusName(WiFi.status()));
        }
    }
    ipAddress = WiFi.localIP().toString();
}

void reconnectWiFi() {
    WiFi.reconnect();
}

bool isConnected() {
    return WiFi.status() == WL_CONNECTED;
}

String GetWiFiIPAddress() {
    return ipAddress;
}
