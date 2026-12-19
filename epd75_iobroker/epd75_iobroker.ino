/*
  ioBroker-Dashboard auf Waveshare 7.5" e-Paper (800x480, S/W, V2)
  Optik: kombiniert aus ioBroker-VIS und 4,26"-Display
         (Kopfzeile Zeit/Regen/Aussen/Innen, PV + Akku, PV-Ertrag 7 Tage, Auto)

  Hardware : ESP32 + Waveshare e-Paper ESP32 Driver Board
  Libraries: GxEPD2, U8g2_for_Adafruit_GFX, ArduinoJson (v7)
  Daten    : ioBroker Adapter "simple-api"  ->  GET /getBulk/<id1>,<id2>,...
  Dateien  : config.h (WLAN/Server/Pins), dashboard.h (Zeichnen)

  Fuer das 4.26"-Display (ebenfalls 800x480) nur die Display-Klasse tauschen:
    GxEPD2_426_GDEQ0426T82
*/
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <SPI.h>
#include <time.h>
#include <GxEPD2_BW.h>
#include <U8g2_for_Adafruit_GFX.h>
#include "config.h"

GxEPD2_BW<GxEPD2_750_T7, GxEPD2_750_T7::HEIGHT / 4> display(GxEPD2_750_T7(EPD_CS, EPD_DC, EPD_RST, EPD_BUSY));
U8G2_FOR_ADAFRUIT_GFX u8g2;

#include "dashboard.h"

// ---------- Datenpunkte (hier an deine ioBroker-Objekt-IDs anpassen) ----------
enum Key {
  K_BATT_SOC,
  K_PV_W, K_PV_KWH,   // PV1+PV2 bereits summiert (W aktuell / kWh heute)
  K_PV_HIST,          // Text: JSON-Array der letzten 6 Tage in kWh, aeltester zuerst, z.B. [3.2,4.8,2.1,5.6,6.0,4.4]
  K_AUSSEN, K_INNEN,
  K_AUTO_SOC, K_AUTO_RANGE, K_AUTO_LADE_W, K_AUTO_GELADEN, K_AUTO_TEXT,
  K_REGEN_1H, K_REGEN_HEUTE, K_REGEN_GESTERN,
  K_COUNT
};

const char* IDS[K_COUNT] = {
  /* K_BATT_SOC      */ "javascript.0.energie.batterie.soc",         // %
  /* K_PV_W          */ "javascript.0.energie.pv.leistung",          // W, Summe PV1+PV2
  /* K_PV_KWH        */ "javascript.0.energie.pv.gesamt_heute",      // kWh heute
  /* K_PV_HIST       */ "javascript.0.energie.pv.verlauf_6tage",     // Text (JSON-Array)
  /* K_AUSSEN        */ "javascript.0.wetter.aussen_temp",
  /* K_INNEN         */ "javascript.0.haus.innen_temp",
  /* K_AUTO_SOC      */ "javascript.0.auto.soc",                     // %
  /* K_AUTO_RANGE    */ "javascript.0.auto.reichweite",              // km
  /* K_AUTO_LADE_W   */ "javascript.0.auto.ladeleistung",            // W
  /* K_AUTO_GELADEN  */ "javascript.0.auto.geladen_kwh",
  /* K_AUTO_TEXT     */ "javascript.0.auto.status_text",             // Text, z.B. "Ladung beendet · verbunden"
  /* K_REGEN_1H      */ "javascript.0.wetter.regen_1h",              // mm
  /* K_REGEN_HEUTE   */ "javascript.0.wetter.regen_heute",
  /* K_REGEN_GESTERN */ "javascript.0.wetter.regen_gestern",
};
inline bool isText(int k) { return k == K_AUTO_TEXT || k == K_PV_HIST; }

float  num[K_COUNT];
String str[K_COUNT];

// ---------- Daten holen ----------
bool fetchData() {
  String url = String("http://") + IOB_HOST + ":" + IOB_PORT + "/getBulk/";
  for (int i = 0; i < K_COUNT; i++) { if (i) url += ","; url += IDS[i]; }

  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(url)) return false;
  int code = http.GET();
  if (code != 200) { Serial.printf("HTTP %d\n", code); http.end(); return false; }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, http.getStream());
  http.end();
  if (err) { Serial.println(err.c_str()); return false; }

  for (int i = 0; i < K_COUNT; i++) { num[i] = NAN; str[i] = ""; }
  for (JsonObjectConst o : doc.as<JsonArrayConst>()) {
    const char* id = o["id"] | "";
    for (int i = 0; i < K_COUNT; i++) {
      if (strcmp(id, IDS[i]) != 0) continue;
      JsonVariantConst v = o["val"];
      if (v.isNull()) break;
      if (isText(i)) { if (v.is<const char*>()) str[i] = v.as<String>(); else serializeJson(v, str[i]); }
      else if (v.is<bool>()) num[i] = v.as<bool>() ? 1.0f : 0.0f;
      else num[i] = v.as<float>();
      break;
    }
  }
  return true;
}

Dash buildDash() {
  Dash d;
  d.battSoc = num[K_BATT_SOC];
  d.pvW = num[K_PV_W]; d.pvKwh = num[K_PV_KWH];
  // Verlauf: Array (als Text oder echtes JSON) -> die letzten 6 Werte
  JsonDocument h;
  if (str[K_PV_HIST].length() && !deserializeJson(h, str[K_PV_HIST])) {
    JsonArrayConst arr = h.as<JsonArrayConst>();
    int n = arr.size(), off = n > 6 ? n - 6 : 0, slot = 6 - (n - off);
    for (int i = off; i < n; i++, slot++) if (!arr[i].isNull()) d.pvHist[slot] = arr[i].as<float>();
  }
  d.aussen = num[K_AUSSEN]; d.innen = num[K_INNEN];
  d.autoSoc = num[K_AUTO_SOC]; d.autoRange = num[K_AUTO_RANGE]; d.autoLadeW = num[K_AUTO_LADE_W];
  d.autoGeladen = num[K_AUTO_GELADEN]; d.autoText = str[K_AUTO_TEXT];
  d.regen1h = num[K_REGEN_1H]; d.regenHeute = num[K_REGEN_HEUTE]; d.regenGestern = num[K_REGEN_GESTERN];
  return d;
}

// ---------- Setup ----------
void setup() {
  Serial.begin(115200);
  for (int i = 0; i < K_COUNT; i++) num[i] = NAN;

  SPI.begin(EPD_SCK, EPD_MISO, EPD_MOSI, EPD_CS);
  display.init(115200, true, 2, false);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(250);
  bool haveTime = false; struct tm ti;
  if (WiFi.status() == WL_CONNECTED) {
    configTzTime(TZ_INFO, NTP_SERVER);
    haveTime = getLocalTime(&ti, 5000);
    fetchData();                                      // bei Fehler bleiben die Werte "--"
  }

  Dash d = buildDash();
  if (haveTime) { d.hour = ti.tm_hour; d.minute = ti.tm_min; d.mday = ti.tm_mday; d.mon = ti.tm_mon; d.wday = ti.tm_wday; d.year = ti.tm_year + 1900; }
  display.setRotation(0);
  display.setFullWindow();
  display.firstPage();
  do { drawDashboard(d); } while (display.nextPage());

  display.hibernate();
  WiFi.disconnect(true);
  esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_MIN * 60ULL * 1000000ULL);
  esp_deep_sleep_start();
}

void loop() {}
