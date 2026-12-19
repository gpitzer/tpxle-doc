#pragma once
// ---------- WLAN ----------
#define WIFI_SSID   "DEIN_WLAN"
#define WIFI_PASS   "DEIN_PASSWORT"

// ---------- ioBroker (Adapter "simple-api", Standardport 8087) ----------
#define IOB_HOST    "192.168.1.10"
#define IOB_PORT    8087

// ---------- Zeit ----------
#define TZ_INFO     "CET-1CEST,M3.5.0,M10.5.0/3"   // Mitteleuropa inkl. Sommerzeit
#define NTP_SERVER  "de.pool.ntp.org"

// ---------- Aktualisierung ----------
#define SLEEP_MIN   5             // Minuten Deep-Sleep zwischen zwei Updates

// ---------- Pins: Waveshare e-Paper ESP32 Driver Board ----------
#define EPD_SCK   13
#define EPD_MISO  12
#define EPD_MOSI  14
#define EPD_CS    15
#define EPD_DC    27
#define EPD_RST   26
#define EPD_BUSY  25
