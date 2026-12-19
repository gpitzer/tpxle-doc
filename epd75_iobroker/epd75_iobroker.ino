/*
  ioBroker-Energie-Dashboard auf Waveshare 7.5" e-Paper (800x480, S/W, V2)
  Optik: angelehnt an die ioBroker-VIS (Energiefluss oben, Aussen/Innen/Auto/Regen unten)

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
  K_NETZ_W, K_EINSP_KWH, K_BEZUG_KWH, K_SPITZE_W,
  K_BATT_W, K_BATT_IN_KWH, K_BATT_OUT_KWH, K_BATT_SOC,
  K_HAUS_W, K_HAUS_KWH,
  K_PV_W, K_PV1_W, K_PV2_W, K_PV1_KWH, K_PV2_KWH, K_PV_KWH,
  K_AUSSEN, K_AUSSEN_MIN, K_AUSSEN_MAX, K_INNEN, K_VORLAUF, K_WETTER,
  K_AUTO_RANGE, K_AUTO_ZIEL, K_AUTO_GELADEN, K_AUTO_SOC, K_AUTO_TEXT,
  K_REGEN_1H, K_REGEN_HEUTE, K_REGEN_GESTERN,
  K_COUNT
};

const char* IDS[K_COUNT] = {
  /* K_NETZ_W        */ "javascript.0.energie.netz.leistung",        // + Bezug / - Einspeisung (W)
  /* K_EINSP_KWH     */ "javascript.0.energie.netz.eingespeist_heute",
  /* K_BEZUG_KWH     */ "javascript.0.energie.netz.bezogen_heute",
  /* K_SPITZE_W      */ "javascript.0.energie.netz.spitze_monat",
  /* K_BATT_W        */ "javascript.0.energie.batterie.leistung",    // W
  /* K_BATT_IN_KWH   */ "javascript.0.energie.batterie.geladen_heute",
  /* K_BATT_OUT_KWH  */ "javascript.0.energie.batterie.entladen_heute",
  /* K_BATT_SOC      */ "javascript.0.energie.batterie.soc",         // %
  /* K_HAUS_W        */ "javascript.0.energie.haus.verbrauch",
  /* K_HAUS_KWH      */ "javascript.0.energie.haus.verbrauch_heute",
  /* K_PV_W          */ "javascript.0.energie.pv.leistung",
  /* K_PV1_W         */ "javascript.0.energie.pv.pv1_leistung",
  /* K_PV2_W         */ "javascript.0.energie.pv.pv2_leistung",
  /* K_PV1_KWH       */ "javascript.0.energie.pv.pv1_heute",
  /* K_PV2_KWH       */ "javascript.0.energie.pv.pv2_heute",
  /* K_PV_KWH        */ "javascript.0.energie.pv.gesamt_heute",
  /* K_AUSSEN        */ "javascript.0.wetter.aussen_temp",
  /* K_AUSSEN_MIN    */ "javascript.0.wetter.temp_min",
  /* K_AUSSEN_MAX    */ "javascript.0.wetter.temp_max",
  /* K_INNEN         */ "javascript.0.haus.innen_temp",
  /* K_VORLAUF       */ "javascript.0.heizung.vorlauf",
  /* K_WETTER        */ "javascript.0.wetter.text",                  // Text, z.B. "teils bewölkt"
  /* K_AUTO_RANGE    */ "javascript.0.auto.reichweite",              // km
  /* K_AUTO_ZIEL     */ "javascript.0.auto.ladeziel",                // %
  /* K_AUTO_GELADEN  */ "javascript.0.auto.geladen_kwh",
  /* K_AUTO_SOC      */ "javascript.0.auto.soc",                     // %
  /* K_AUTO_TEXT     */ "javascript.0.auto.status_text",             // Text
  /* K_REGEN_1H      */ "javascript.0.wetter.regen_1h",              // mm
  /* K_REGEN_HEUTE   */ "javascript.0.wetter.regen_heute",
  /* K_REGEN_GESTERN */ "javascript.0.wetter.regen_gestern",
};
inline bool isText(int k) { return k == K_WETTER || k == K_AUTO_TEXT; }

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
      if (isText(i)) str[i] = v.as<String>();
      else if (v.is<bool>()) num[i] = v.as<bool>() ? 1.0f : 0.0f;
      else num[i] = v.as<float>();
      break;
    }
  }
  return true;
}

Dash buildDash() {
  Dash d;
  d.netzW = num[K_NETZ_W]; d.einspKwh = num[K_EINSP_KWH]; d.bezugKwh = num[K_BEZUG_KWH]; d.spitzeW = num[K_SPITZE_W];
  d.battW = num[K_BATT_W]; d.battInKwh = num[K_BATT_IN_KWH]; d.battOutKwh = num[K_BATT_OUT_KWH]; d.battSoc = num[K_BATT_SOC];
  d.hausW = num[K_HAUS_W]; d.hausKwh = num[K_HAUS_KWH];
  d.pvW = num[K_PV_W]; d.pv1W = num[K_PV1_W]; d.pv2W = num[K_PV2_W];
  d.pv1Kwh = num[K_PV1_KWH]; d.pv2Kwh = num[K_PV2_KWH]; d.pvKwh = num[K_PV_KWH];
  d.aussen = num[K_AUSSEN]; d.aussenMin = num[K_AUSSEN_MIN]; d.aussenMax = num[K_AUSSEN_MAX];
  d.innen = num[K_INNEN]; d.vorlauf = num[K_VORLAUF]; d.wetter = str[K_WETTER];
  d.autoRange = num[K_AUTO_RANGE]; d.autoZiel = num[K_AUTO_ZIEL]; d.autoGeladen = num[K_AUTO_GELADEN];
  d.autoSoc = num[K_AUTO_SOC]; d.autoText = str[K_AUTO_TEXT];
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
  if (WiFi.status() == WL_CONNECTED) fetchData();   // bei Fehler bleiben die Werte "--"

  Dash d = buildDash();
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
