// tz_table.h - Maps IANA timezone names (e.g. "America/New_York") to POSIX TZ
// strings (e.g. "EST5EDT,M3.2.0,M11.1.0"). The POSIX string encodes the UTC offset
// AND the DST transition rules, so once it is handed to configTzTime()/setenv("TZ"),
// the ESP32 newlib runtime applies daylight-saving changes automatically and forever.
//
// This is a curated subset of the IANA tz database covering the common populated
// zones on every continent. It is intentionally not exhaustive; add rows as needed.
// Entries are plain `const` data, stored in flash on the ESP32 (memory-mapped, so no
// PROGMEM accessors are required). Lookup is a simple linear scan -- it runs once at
// configuration time, so performance is irrelevant.
//
// Source of POSIX strings: IANA tzdata. If a name is not found, callers should fall
// back to "UTC0".

#ifndef TZ_TABLE_H
#define TZ_TABLE_H

#include <Arduino.h>

struct TzEntry {
    const char* iana;   // IANA timezone name
    const char* posix;  // POSIX TZ string (with DST rules where applicable)
};

static const TzEntry TZ_TABLE[] = {
    // --- North & Central America ---
    {"America/Adak",            "HST10HDT,M3.2.0,M11.1.0"},
    {"America/Anchorage",       "AKST9AKDT,M3.2.0,M11.1.0"},
    {"America/Bogota",          "-05"},
    {"America/Chicago",         "CST6CDT,M3.2.0,M11.1.0"},
    {"America/Costa_Rica",      "CST6"},
    {"America/Denver",          "MST7MDT,M3.2.0,M11.1.0"},
    {"America/Edmonton",        "MST7MDT,M3.2.0,M11.1.0"},
    {"America/Halifax",         "AST4ADT,M3.2.0,M11.1.0"},
    {"America/Havana",          "CST5CDT,M3.2.0/0,M11.1.0/1"},
    {"America/Lima",            "-05"},
    {"America/Los_Angeles",     "PST8PDT,M3.2.0,M11.1.0"},
    {"America/Mexico_City",     "CST6"},
    {"America/Monterrey",       "CST6"},
    {"America/New_York",        "EST5EDT,M3.2.0,M11.1.0"},
    {"America/Panama",          "EST5"},
    {"America/Phoenix",         "MST7"},
    {"America/Regina",          "CST6"},
    {"America/St_Johns",        "NST3:30NDT,M3.2.0,M11.1.0"},
    {"America/Tijuana",         "PST8PDT,M3.2.0,M11.1.0"},
    {"America/Toronto",         "EST5EDT,M3.2.0,M11.1.0"},
    {"America/Vancouver",       "PST8PDT,M3.2.0,M11.1.0"},
    {"America/Winnipeg",        "CST6CDT,M3.2.0,M11.1.0"},
    // --- South America ---
    {"America/Argentina/Buenos_Aires", "-03"},
    {"America/Caracas",         "-04"},
    {"America/Santiago",        "<-04>4<-03>,M9.1.6/24,M4.1.6/24"},
    {"America/Sao_Paulo",       "-03"},
    {"America/Montevideo",      "-03"},
    {"America/La_Paz",          "-04"},
    {"America/Asuncion",        "<-04>4<-03>,M10.1.0/0,M3.4.0/0"},
    // --- Europe ---
    {"Europe/Amsterdam",        "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Athens",           "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Europe/Belgrade",         "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Berlin",           "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Brussels",         "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Bucharest",        "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Europe/Budapest",         "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Copenhagen",       "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Dublin",           "IST-1GMT0,M10.5.0,M3.5.0/1"},
    {"Europe/Helsinki",         "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Europe/Istanbul",         "<+03>-3"},
    {"Europe/Kyiv",             "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Europe/Lisbon",           "WET0WEST,M3.5.0/1,M10.5.0"},
    {"Europe/London",           "GMT0BST,M3.5.0/1,M10.5.0"},
    {"Europe/Madrid",           "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Moscow",           "MSK-3"},
    {"Europe/Oslo",             "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Paris",            "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Prague",           "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Rome",             "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Stockholm",        "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Vienna",           "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Warsaw",           "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Zurich",           "CET-1CEST,M3.5.0,M10.5.0/3"},
    // --- Africa ---
    {"Africa/Cairo",            "EET-2EEST,M4.5.5/0,M10.5.4/24"},
    {"Africa/Casablanca",       "<+01>-1"},
    {"Africa/Johannesburg",     "SAST-2"},
    {"Africa/Lagos",            "WAT-1"},
    {"Africa/Nairobi",          "EAT-3"},
    {"Africa/Tunis",            "CET-1"},
    // --- Middle East & Asia ---
    {"Asia/Dubai",              "<+04>-4"},
    {"Asia/Riyadh",             "<+03>-3"},
    {"Asia/Jerusalem",          "IST-2IDT,M3.4.4/26,M10.5.0"},
    {"Asia/Tehran",             "<+0330>-3:30"},
    {"Asia/Karachi",            "PKT-5"},
    {"Asia/Kolkata",            "IST-5:30"},
    {"Asia/Kathmandu",          "<+0545>-5:45"},
    {"Asia/Dhaka",              "<+06>-6"},
    {"Asia/Bangkok",            "<+07>-7"},
    {"Asia/Jakarta",            "WIB-7"},
    {"Asia/Hong_Kong",          "HKT-8"},
    {"Asia/Shanghai",           "CST-8"},
    {"Asia/Singapore",          "<+08>-8"},
    {"Asia/Taipei",             "CST-8"},
    {"Asia/Manila",             "PST-8"},
    {"Asia/Seoul",              "KST-9"},
    {"Asia/Tokyo",              "JST-9"},
    // --- Oceania ---
    {"Australia/Perth",         "AWST-8"},
    {"Australia/Adelaide",      "ACST-9:30ACDT,M10.1.0,M4.1.0/3"},
    {"Australia/Brisbane",      "AEST-10"},
    {"Australia/Sydney",        "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {"Australia/Melbourne",     "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {"Pacific/Auckland",        "NZST-12NZDT,M9.5.0,M4.1.0/3"},
    {"Pacific/Honolulu",        "HST10"},
    {"Pacific/Fiji",            "<+12>-12"},
    // --- UTC ---
    {"UTC",                     "UTC0"},
    {"Etc/UTC",                 "UTC0"},
};

static const size_t TZ_TABLE_SIZE = sizeof(TZ_TABLE) / sizeof(TZ_TABLE[0]);

// Returns the POSIX TZ string for an IANA name, or "UTC0" if not found.
inline String lookupPosixTz(const String& ianaName) {
    for (size_t i = 0; i < TZ_TABLE_SIZE; i++) {
        if (ianaName.equals(TZ_TABLE[i].iana)) {
            return String(TZ_TABLE[i].posix);
        }
    }
    return String("UTC0");
}

#endif // TZ_TABLE_H
