// ota_manager.cpp - Pull-based HTTPS OTA from a static host (GitHub Releases).

#include "ota_manager.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <ArduinoJson.h>
#include "esp_ota_ops.h"

void initOTA() {
    // If the bootloader supports rollback, confirm the freshly-booted image as valid so
    // it is not reverted on the next reboot. Harmless when rollback is not enabled.
    const esp_partition_t* running = esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    if (running && esp_ota_get_state_partition(running, &state) == ESP_OK) {
        if (state == ESP_OTA_IMG_PENDING_VERIFY) {
            esp_ota_mark_app_valid_cancel_rollback();
            Serial.println("OTA: running image marked valid (rollback cancelled).");
        }
    }
}

// Returns >0 if a is newer than b, <0 if older, 0 if equal. Expects "MAJOR.MINOR.PATCH".
static int compareSemver(const String& a, const String& b) {
    int a1 = 0, a2 = 0, a3 = 0, b1 = 0, b2 = 0, b3 = 0;
    sscanf(a.c_str(), "%d.%d.%d", &a1, &a2, &a3);
    sscanf(b.c_str(), "%d.%d.%d", &b1, &b2, &b3);
    if (a1 != b1) return a1 - b1;
    if (a2 != b2) return a2 - b2;
    return a3 - b3;
}

bool checkForUpdate() {
    if (WiFi.status() != WL_CONNECTED) return false;

    String versionUrl = String(FIRMWARE_BASE_URL) + "/version.json";

    WiFiClientSecure client;
    client.setInsecure(); // TODO (fast-follow): pin the GitHub CA and/or sign images.

    HTTPClient http;
    http.setTimeout(15000);
    // GitHub serves release assets via a 302 redirect to its CDN; follow it (GET/HEAD only).
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    if (!http.begin(client, versionUrl)) {
        Serial.println("OTA: failed to begin version request.");
        return false;
    }
    http.setUserAgent("ESP32TimeTemp-OTA/" FIRMWARE_VERSION);

    int code = http.GET();
    if (code != 200) {
        // 404 is the normal "no release published yet" state, not an error.
        if (code == 404)
            Serial.println("OTA: no published version.json yet (skipping).");
        else
            Serial.printf("OTA: version check HTTP %d\n", code);
        http.end();
        return false;
    }
    String body = http.getString();
    http.end();

    JsonDocument doc;
    if (deserializeJson(doc, body)) {
        Serial.println("OTA: could not parse version.json");
        return false;
    }
    String latest = doc["version"] | "";
    String binUrl = doc["url"] | "";
    if (latest.isEmpty() || binUrl.isEmpty()) {
        Serial.println("OTA: version.json missing fields.");
        return false;
    }

    if (compareSemver(latest, FIRMWARE_VERSION) <= 0) {
        Serial.printf("OTA: up to date (running %s, latest %s)\n", FIRMWARE_VERSION, latest.c_str());
        return false;
    }

    Serial.printf("OTA: updating %s -> %s\n", FIRMWARE_VERSION, latest.c_str());

    WiFiClientSecure updateClient;
    updateClient.setInsecure();
    httpUpdate.rebootOnUpdate(true);
    httpUpdate.setLedPin(-1);
    // The firmware.bin asset is served via the same GitHub 302 redirect; follow it.
    httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

    t_httpUpdate_return ret = httpUpdate.update(updateClient, binUrl);
    if (ret == HTTP_UPDATE_FAILED) {
        Serial.printf("OTA failed (%d): %s\n",
                      httpUpdate.getLastError(), httpUpdate.getLastErrorString().c_str());
    }
    // On HTTP_UPDATE_OK the device reboots, so this return is effectively unreachable.
    return ret == HTTP_UPDATE_OK;
}
