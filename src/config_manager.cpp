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
int utcOffset = 0;
bool use24HourFormat = false; // false for 12-hour, true for 24-hour
bool useCelsius = false;      // false for Fahrenheit, true for Celsius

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
        nvs_set_i32(nvs_handle, "utcOffset", 0);
        nvs_set_i8(nvs_handle, "use24Hour", 0);
        nvs_set_i8(nvs_handle, "useCelsius", 0);

        // Save the config version
        nvs_set_str(nvs_handle, "configVersion", "1.0");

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
    utcOffset = preferences.getInt("utcOffset", 0);
    use24HourFormat = preferences.getBool("use24Hour", false);
    useCelsius = preferences.getBool("useCelsius", false);
    preferences.end();
}

void saveConfig() {
    preferences.begin("config", false);
    preferences.putString("ssid", ssid);
    preferences.putString("password", password);
    preferences.putString("eapMethod", eapMethod);
    preferences.putString("phase2Method", phase2Method);
    preferences.putString("identity", identity);
    preferences.putString("idPassword", identityPassword);

    String lat = String(latitude);

    while (lat.endsWith("0")) {
        lat.remove(lat.length() - 1);
    }


    preferences.putString("latitude", lat);

    String lon = String(longitude);

    while (lon.endsWith("0")) {
        lon.remove(lon.length() - 1);
    }

    preferences.putString("longitude", lon);
    preferences.putInt("utcOffset", utcOffset);
    preferences.putBool("use24Hour", use24HourFormat);
    preferences.putBool("useCelsius", useCelsius);
    preferences.end();
}

bool isWiFiConfigured() {
    return !ssid.isEmpty();
}
