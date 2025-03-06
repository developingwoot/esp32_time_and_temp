#include <Arduino.h>
#include <TM1637Display.h>
#include <WiFi.h>
#include <WebServer.h>
#include <EEPROM.h>
#include <Wire.h>
#include <NTPClient.h>
#include <WiFiUdp.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <esp_wifi.h>

// Define TM1637 pins
#define CLK  21  // Clock pin
#define DIO  20  // Data pin

const uint8_t SEG_F_CHAR = 0b01110001;
const uint8_t SEG_MINUS  = 0b01000000;  // '-'

TM1637Display display(CLK, DIO);
void displayTemp(float temperature);
void displayTime();
void scrollIPAddress(String ip, int durationMs);


#define EEPROM_SIZE 100

const char* apSSID = "WT_SignAP";
const char* apPassword = "admin123"; 

WebServer server(80);
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 0, 60000); // Update every 60 seconds

// time zone methods
String getTimeZone();
int getUTCOffset();
long getTime();

// weather methods
String getWeatherObservationStationsUrl();
void getForecastUrl(String observationStationsUrl);
void getTemperature();

const char* loginUser = "admin";
const char* loginPassword = "esp32";

String storedSSID, storedPass, lat, lon, timeZone, temperatureUrl;
int lastTempHour, currentHour;
float temp = 0.0f;
bool isConnectedWifi = false;

void saveConfig(String ssid, String pass, String lat, String lon) {
    EEPROM.writeString(0, ssid);
    EEPROM.writeString(32, pass);
    EEPROM.writeString(64, lat);
    EEPROM.writeString(80, lon);
    EEPROM.commit();
}


void loadConfig(String &ssid, String &pass, String &lat, String &lon) {
    ssid = EEPROM.readString(0);
    pass = EEPROM.readString(32);
    lat = EEPROM.readString(64);
    lon = EEPROM.readString(80);
}

String getConfigPage() {
    return "<html><body>"
           "<h1>WiFi & Location Configuration</h1>"
           "<form action='/save' method='POST'>"
           "SSID: <input type='text' name='ssid'><br>"
           "Password: <input type='password' name='pass'><br>"
           "Latitude: <input type='text' name='lat'><br>"
           "Longitude: <input type='text' name='lon'><br>"
           "<input type='submit' value='Save & Connect'>"
           "</form></body></html>";
}

void handleConfigPage() {
    if (!server.authenticate(loginUser, loginPassword)) {
        server.requestAuthentication();
        return;
    }
    server.send(200, "text/html", getConfigPage());
}

void handleSaveConfig() {
    if (server.hasArg("ssid") && server.hasArg("pass") && server.hasArg("lat") && server.hasArg("lon")) {
        String newSSID = server.arg("ssid");
        String newPass = server.arg("pass");
        String newLat = server.arg("lat");
        String newLon = server.arg("lon");

        saveConfig(newSSID, newPass, newLat, newLon);
        server.send(200, "text/html", "<html><body><h1>Saved! Restarting...</h1></body></html>");
        delay(2000);
        ESP.restart();
    } else {
        server.send(400, "text/html", "Missing Parameters");
    }
}

void handleLogin() {
    if (!server.authenticate(loginUser, loginPassword)) {
        server.requestAuthentication();
        return;
    }
    server.send(200, "text/html", "<html><body><h1>Login Successful</h1><a href='/config'>Go to Config Page</a></body></html>");
}

void handleRoot() {
    server.send(200, "text/html", "<html><body><h1>ESP32 Web Server</h1><a href='/login'>Login</a></body></html>");
}

String connectToWiFi() {

    loadConfig(storedSSID, storedPass, lat, lon);

    Serial.println(storedSSID);

    if (storedSSID.length() > 0) {
        WiFi.begin(storedSSID.c_str(), storedPass.c_str());
        Serial.print("Connecting to WiFi");
        int attempts = 0;
        while (WiFi.status() != WL_CONNECTED && attempts < 20) {
            delay(1000);
            Serial.print(".");
            attempts++;
        }

        if (WiFi.status() == WL_CONNECTED) {
            Serial.println("\nConnected to WiFi!");
            Serial.print("IP Address: ");
            Serial.println(WiFi.localIP());
            isConnectedWifi = true;
        } else {
            Serial.println("\nFailed to connect. Running as Access Point.");
            WiFi.softAP(apSSID, apPassword);
        }
    } else {
        Serial.println("No WiFi credentials found. Running as Access Point.");
        WiFi.softAP(apSSID, apPassword);
    }

    return WiFi.localIP().toString();
}

long getTime() {
  timeClient.update();
    
  // Get raw UTC time
  unsigned long epochTime = timeClient.getEpochTime();

  return epochTime;  
}

void displayTemperature() {
  getTemperature();

}

String getWeatherObservationStationsUrl() {
  HTTPClient http;
  String url = "https://api.weather.gov/points/" + lat + "," + lon;

  String observationsUrl;

  http.begin(url);
  int httpResponseCode = http.GET();

  if (httpResponseCode == 200) {
    String payload = http.getString();

      JsonDocument doc;
      deserializeJson(doc, payload);
      observationsUrl = doc["properties"]["observationStations"].as<String>();

      Serial.println(observationsUrl);
  }

  http.end();

  return observationsUrl;
}

void getForecastUrl(String observationStationsUrl) {
  HTTPClient http;

  String observationsUrl;

  http.begin(observationStationsUrl);

  int httpResponseCode = http.GET();

  if (httpResponseCode == 200) {
    String payload = http.getString();

    JsonDocument doc;
    deserializeJson(doc, payload);

    observationsUrl = doc["features"][0]["properties"]["forecast"].as<String>();

    temperatureUrl = observationsUrl + "/observations";
  }
  
  http.end();
}

void getTemperature() {

  if(lastTempHour == currentHour){
    return;
  }

  HTTPClient http;

  http.begin(temperatureUrl);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setUserAgent("ESP32");  // Required by weather.gov
  int httpResponseCode = http.GET();

  float temperature = 0.0;  // Default temperature if request fails

  if (httpResponseCode == 200) {
      String payload = http.getString();
      JsonDocument doc;
      deserializeJson(doc, payload);
      float docTemp = doc["features"][0]["properties"]["temperature"]["value"].as<float>();

      temperature = (docTemp * 9/5) + 32;

      temp = temperature;
      lastTempHour = currentHour;
      Serial.println("Temp " + String(temp) + " " + currentHour + " " + lastTempHour);

  }

  http.end();
}

void setup() {
    Serial.begin(115200);
    EEPROM.begin(EEPROM_SIZE);
    Serial.println("Initializing...");

    display.setBrightness(7); // Set brightness (0-7)
    esp_wifi_set_max_tx_power(78);
    String ipAddress = connectToWiFi();

    server.on("/", handleRoot);
    server.on("/login", handleLogin);
    server.on("/config", handleConfigPage);
    server.on("/save", HTTP_POST, handleSaveConfig);

    server.begin();
    Serial.println("Server started");

    // Start scrolling the IP
    scrollIPAddress(ipAddress, 30000);
}

String getTimeZone() {
  HTTPClient http;
  String apiUrl = "https://api.weather.gov/points/" + lat + "," + lon;

  http.begin(apiUrl);
  int httpResponseCode = http.GET();

  String timeZone = "UTC";  // Default fallback
  if (httpResponseCode == 200) {
      String payload = http.getString();

      JsonDocument doc;
      deserializeJson(doc, payload);
      timeZone = doc["properties"]["timeZone"].as<String>();
      
      Serial.println(timeZone);
  } else {
    Serial.println(httpResponseCode);
    Serial.println("Lat: " + lat + ", Long: " + lon);
  }

  http.end();
  return timeZone;
}

int getUTCOffset() {
  HTTPClient http;
  String url = "http://worldtimeapi.org/api/timezone/" + timeZone;
  http.begin(url);
  int httpResponseCode = http.GET();

  int utcOffset = 0;  // Default UTC
  if (httpResponseCode == 200) {
      String payload = http.getString();
      int offsetIndex = payload.indexOf("\"utc_offset\":\"");
      if (offsetIndex != -1) {
          int start = offsetIndex + 14;
          int end = payload.indexOf("\":", start);
          String offsetString = payload.substring(start, end);
          int hours = offsetString.substring(0, 3).toInt();
          utcOffset = hours * 3600;
      }
  }

  http.end();
  return utcOffset;
}

void loop() {
    server.handleClient();

    if(isConnectedWifi && lat.length() > 0 && lon.length() > 0){

        if(timeZone.length() <= 0) {
            timeZone = getTimeZone();
            timeClient.setTimeOffset(getUTCOffset());
            timeClient.begin();


        }

        if(temperatureUrl.length() <= 0){
            String stationUrl = getWeatherObservationStationsUrl();
            getForecastUrl(stationUrl);
        }

        displayTime();
        delay(5000);
        getTemperature();
        displayTemp(temp);
        delay(5000);
    }
}
void displayTime() {

  unsigned long epochTime = getTime();

  // Convert epoch time to local time
  int localHour = (epochTime % 86400L) / 3600;
  int localMinute = (epochTime % 3600) / 60;

    if (localHour >= 12) {
        if (localHour > 12) {
            localHour -= 12;
        }
    }
    if (localHour == 0) {
        localHour = 12;  // Convert 0 to 12 AM
    }
  
  int displayTime = (localHour * 100) + localMinute;  // Format HHMM
  currentHour = localHour;
  display.showNumberDecEx(displayTime, 0b01000000, false);  // Display time with colon
}

void displayTemp(float temp) {

  int temperature = (int)temp;

  uint8_t segments[4] = {0}; // Array to store digit segments

    if (temperature < 0) {
        // Negative temperature: Convert to positive for digit extraction
        int absTemp = abs(temperature);

        if (absTemp < 10){
            // Two-digit negative temperature (e.g., -8F)
            segments[0] = 0x00;  // Blank space
            segments[1] = SEG_MINUS;  // '-' sign
            segments[2] = display.encodeDigit(absTemp % 10); // Ones place
            segments[3] = SEG_F_CHAR; // 'F'
        }
        else if (absTemp < 100) {
            // Two-digit negative temperature (e.g., -25F)
            segments[0] = SEG_MINUS;  // '-' sign
            segments[1] = display.encodeDigit(absTemp / 10); // Tens place
            segments[2] = display.encodeDigit(absTemp % 10); // Ones place
            segments[3] = SEG_F_CHAR; // 'F'
        } else {
            // Three-digit negative temperature (e.g., -105F)
            segments[0] = SEG_MINUS;  // '-' sign
            segments[1] = display.encodeDigit(absTemp / 100); // Hundreds place
            segments[2] = display.encodeDigit((absTemp / 10) % 10); // Tens place
            segments[3] = display.encodeDigit(absTemp % 10); // Ones place (No 'F' due to space limit)
        }
    } else {
        // Positive temperature (same logic as before)
        if (temperature < 100) {
            // Two-digit positive temperature (e.g., 45 F)
            segments[0] = display.encodeDigit(temperature / 10);  // Tens place
            segments[1] = display.encodeDigit(temperature % 10);  // Ones place
            segments[2] = 0x00;  // Blank space
            segments[3] = SEG_F_CHAR; // 'F'
        } else {
            // Three-digit positive temperature (e.g., 102F)
            segments[0] = display.encodeDigit(temperature / 100);   // Hundreds place
            segments[1] = display.encodeDigit((temperature / 10) % 10); // Tens place
            segments[2] = display.encodeDigit(temperature % 10);    // Ones place
            segments[3] = SEG_F_CHAR; // 'F'
        }
    }

    display.setSegments(segments, 4); // Show the temperature
}

void scrollIPAddress(String ip, int durationMs) {
    String displayText = ip;

    // Convert to "scroll-friendly" format (no dots, just digits, space to indicate sections)
    displayText.replace(".", " ");  // Replace dots with spaces for scrolling
    displayText = "   " + displayText + "   ";  // Padding for clean entry/exit

    int length = displayText.length();
    unsigned long endTime = millis() + durationMs;

    while (millis() < endTime) {
        for (int i = 0; i < length - 3; i++) {
            uint8_t segments[4];
            
            for (int j = 0; j < 4; j++) {
                char c = displayText[i + j];
                if (c >= '0' && c <= '9') {
                    segments[j] = display.encodeDigit(c - '0');
                } else if (c == ' ') {
                    segments[j] = 0x00;  // Blank
                }
            }
            
            display.setSegments(segments);
            delay(1000);  // Scroll speed - adjust to taste
            
            if (millis() >= endTime) {
                return;
            }
        }
    }
}
