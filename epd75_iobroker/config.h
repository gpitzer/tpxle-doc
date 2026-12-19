#pragma once
// ---------- WLAN ----------
#define WIFI_SSID      "PitzerFB"
#define WIFI_PASS      "DEIN_WLAN_PASSWORT"

// ---------- MQTT (ioBroker MQTT-Broker, ohne Anmeldung) ----------
#define MQTT_SERVER    "192.168.2.9"
#define MQTT_PORT      1883

// ---------- OTA (Arduino IDE -> Werkzeuge -> Port -> "epaper-dashboard-75 at ...") ----------
#define OTA_HOSTNAME   "epaper-dashboard-75"
#define OTA_PASSWORD   "DEIN_OTA_PASSWORT"     // unbedingt aendern

// ---------- Zeit ----------
#define TZ_INFO        "CET-1CEST,M3.5.0,M10.5.0/3"   // MEZ/MESZ mit Sommerzeit

// ---------- Refresh (wie beim 4,26"-Display) ----------
#define NACHT_START_STUNDE        22   // ab 22:00 Nachtbetrieb
#define NACHT_END_STUNDE          7    // bis 07:00
#define REFRESH_AENDERUNG_MIN     2    // tagsueber bei geaenderten Werten fruehestens alle 2 min
#define REFRESH_NORMAL_MIN        5    // sonst / nachts alle 5 min
#define VOLLREFRESH_ALLE_STUNDEN  2    // Vollrefresh alle 2 h ...
#define VOLLREFRESH_START_STUNDE  7    // ... beginnend um 07:00 (7, 9, 11 ... 5 Uhr)

// ---------- Pins: Waveshare Universal e-Paper Raw Panel Driver Board (ESP32) ----------
#define EPD_SCK   13
#define EPD_MISO  12   // nicht belegt
#define EPD_MOSI  14
#define EPD_CS    15
#define EPD_DC    27
#define EPD_RST   26
#define EPD_BUSY  25
