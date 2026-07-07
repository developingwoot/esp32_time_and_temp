#include "config_manager.h"
#include <Preferences.h>
#include "nvs_flash.h"

Preferences preferences;

String nvsConfig = "config";

String ssid;
String password;
String eapMethod;
String phase2Method;
String identity;
String identityPassword;
float latitude = 0.0;
float longitude = 0.0;
String posixTz = "UTC0";      // POSIX TZ string; "UTC0" = no offset, no DST
String timezoneName = "UTC";  // IANA name, informational only
bool use24HourFormat = false; // false for 12-hour, true for 24-hour
bool useCelsius = false;      // false for Fahrenheit, true for Celsius

String formatCoord(float value) {
    // 4 decimals max: MET Norway returns 403 for 5+ decimal coordinates.
    String s = String(value, 4);
    while (s.endsWith("0")) {
        s.remove(s.length() - 1);
    }
    if (s.endsWith(".")) {
        s.remove(s.length() - 1);
    }
    return s;
}

void initConfig() {
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(nvsConfig.c_str(), NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        Serial.printf("NVS open failed: %s\n", esp_err_to_name(err));
        return;
    }

    size_t required_size;
    if (nvs_get_str(nvs_handle, "configVersion", nullptr, &required_size) == ESP_ERR_NVS_NOT_FOUND) {
        Serial.println("No config found, writing defaults.");

        nvs_set_str(nvs_handle, "ssid", "");
        nvs_set_str(nvs_handle, "password", "");
        nvs_set_str(nvs_handle, "eapMethod", "");
        nvs_set_str(nvs_handle, "phase2Method", "");
        nvs_set_str(nvs_handle, "identity", "");
        nvs_set_str(nvs_handle, "idPassword", "");
        nvs_set_str(nvs_handle, "latitude", "");
        nvs_set_str(nvs_handle, "longitude", "");
        nvs_set_str(nvs_handle, "posixTz", "UTC0");
        nvs_set_str(nvs_handle, "tzName", "UTC");
        nvs_set_i8(nvs_handle, "use24Hour", 0);
        nvs_set_i8(nvs_handle, "useCelsius", 0);

        // Save the config version
        nvs_set_str(nvs_handle, "configVersion", "2.0");

        nvs_commit(nvs_handle);
        Serial.println("Defaults written.");
    } else {
        Serial.println("Config already exists.");
    }

    nvs_close(nvs_handle);
}


void loadConfig() {
    preferences.begin("config", true);
    ssid = preferences.getString("ssid", "");
    password = preferences.getString("password", "");
    eapMethod = preferences.getString("eapMethod", "");
    phase2Method = preferences.getString("phase2Method", "");
    identity = preferences.getString("identity", "");
    identityPassword = preferences.getString("idPassword", "");
    latitude = preferences.getString("latitude").toFloat();
    longitude = preferences.getString("longitude").toFloat();
    posixTz = preferences.getString("posixTz", "UTC0");
    timezoneName = preferences.getString("tzName", "UTC");
    use24HourFormat = preferences.getBool("use24Hour", false);
    useCelsius = preferences.getBool("useCelsius", false);
    preferences.end();
}

void saveConfig() {
    Serial.println("--- Saving Configuration ---");
    preferences.begin("config", false);

    Serial.printf("  SSID: %s\n", ssid.c_str());
    preferences.putString("ssid", ssid);

    Serial.println("  Password: ********");
    preferences.putString("password", password);

    Serial.printf("  EAP Method: %s\n", eapMethod.c_str());
    preferences.putString("eapMethod", eapMethod);

    Serial.printf("  Phase 2 Method: %s\n", phase2Method.c_str());
    preferences.putString("phase2Method", phase2Method);

    Serial.printf("  Identity: %s\n", identity.c_str());
    preferences.putString("identity", identity);

    Serial.println("  Identity Password: ********");
    preferences.putString("idPassword", identityPassword);

    String lat = formatCoord(latitude);
    Serial.printf("  Latitude: %s\n", lat.c_str());
    preferences.putString("latitude", lat);

    String lon = formatCoord(longitude);
    Serial.printf("  Longitude: %s\n", lon.c_str());
    preferences.putString("longitude", lon);

    Serial.printf("  Timezone: %s (%s)\n", timezoneName.c_str(), posixTz.c_str());
    preferences.putString("posixTz", posixTz);
    preferences.putString("tzName", timezoneName);

    Serial.printf("  Use 24-Hour Format: %s\n", use24HourFormat ? "true" : "false");
    preferences.putBool("use24Hour", use24HourFormat);

    Serial.printf("  Use Celsius: %s\n", useCelsius ? "true" : "false");
    preferences.putBool("useCelsius", useCelsius);
    preferences.end();
    Serial.println("--- Configuration Saved ---");
}

bool isWiFiConfigured() {
    return !ssid.isEmpty();
}
