/*
  ioBroker-Dashboard auf Waveshare 7.5" e-Paper (800x480, S/W, V2)
  Hardware : ESP32 + Waveshare e-Paper ESP32 Driver Board
  Libraries: GxEPD2, U8g2_for_Adafruit_GFX, ArduinoJson (v7)
  Daten    : ioBroker simple-api  ->  GET /getBulk/<id1>,<id2>,...

  Layout   : Kopfzeile (invertiert) + 4x2 Kacheln wie in der VIS + Fusszeile.
  Die Kacheln werden unten im Array TILES definiert.
*/
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <SPI.h>
#include <time.h>
#include <GxEPD2_BW.h>
#include <U8g2_for_Adafruit_GFX.h>
#include "config.h"

// 7.5" V2 (800x480). Fuer 4.26" einfach durch GxEPD2_426_GDEQ0426T82 ersetzen.
GxEPD2_BW<GxEPD2_750_T7, GxEPD2_750_T7::HEIGHT / 4> display(GxEPD2_750_T7(EPD_CS, EPD_DC, EPD_RST, EPD_BUSY));
U8G2_FOR_ADAFRUIT_GFX u8g2;

// ---------- Kachel-Definition ----------
enum TileType { T_VALUE, T_BOOL, T_PERCENT };
struct Tile {
  const char* id;      // ioBroker-Objekt-ID
  const char* label;   // Beschriftung
  const char* unit;    // Einheit (UTF-8)
  uint8_t     decimals;
  TileType    type;
};

// >>> Hier deine Datenpunkte eintragen (max. 8 Kacheln) <<<
const Tile TILES[] = {
  {"hm-rpc.0.ABC1234567.1.TEMPERATURE", "Wohnzimmer",   "°C",  1, T_VALUE},
  {"hm-rpc.0.ABC1234568.1.TEMPERATURE", "Aussen",       "°C",  1, T_VALUE},
  {"hm-rpc.0.ABC1234567.1.HUMIDITY",    "Luftfeuchte",  "%",   0, T_VALUE},
  {"javascript.0.pv.leistung",          "PV Leistung",  "W",   0, T_VALUE},
  {"javascript.0.pv.batterie_soc",      "Batterie",     "%",   0, T_PERCENT},
  {"javascript.0.haus.verbrauch",       "Verbrauch",    "W",   0, T_VALUE},
  {"hm-rpc.0.XYZ9876543.1.STATE",       "Haustuer",     "",    0, T_BOOL},
  {"javascript.0.heizung.vorlauf",      "Vorlauf",      "°C",  1, T_VALUE},
};
const int N_TILES = sizeof(TILES) / sizeof(TILES[0]);
String values[8];
bool   valid[8];

// ---------- Layout ----------
const int W = 800, H = 480;
const int HEAD_H = 52, FOOT_H = 30, GAP = 8;
const int COLS = 4, ROWS = 2;
const int TILE_W = (W - GAP * (COLS + 1)) / COLS;
const int TILE_H = (H - HEAD_H - FOOT_H - GAP * (ROWS + 1)) / ROWS;

const char* WOCHENTAG[] = {"Sonntag","Montag","Dienstag","Mittwoch","Donnerstag","Freitag","Samstag"};
const char* MONAT[] = {"Jan","Feb","Mär","Apr","Mai","Jun","Jul","Aug","Sep","Okt","Nov","Dez"};

// ---------- Daten holen ----------
String formatValue(const Tile& t, JsonVariantConst v) {
  if (v.isNull()) return "--";
  if (t.type == T_BOOL) {
    bool b = v.is<bool>() ? v.as<bool>() : (v.as<float>() != 0);
    return b ? "AN" : "AUS";
  }
  if (v.is<float>() || v.is<int>()) {
    String s = String(v.as<float>(), (unsigned int)t.decimals);
    s.replace('.', ',');
    return s;
  }
  return v.as<String>();
}

bool fetchData() {
  String url = String("http://") + IOB_HOST + ":" + IOB_PORT + "/getBulk/";
  for (int i = 0; i < N_TILES; i++) { if (i) url += ","; url += TILES[i].id; }

  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(url)) return false;
  int code = http.GET();
  if (code != 200) { Serial.printf("HTTP %d\n", code); http.end(); return false; }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, http.getStream());
  http.end();
  if (err) { Serial.println(err.c_str()); return false; }

  for (int i = 0; i < N_TILES; i++) {
    valid[i] = false; values[i] = "--";
    for (JsonObjectConst o : doc.as<JsonArrayConst>()) {
      if (strcmp(o["id"] | "", TILES[i].id) == 0) {
        values[i] = formatValue(TILES[i], o["val"]);
        valid[i] = !o["val"].isNull();
        break;
      }
    }
  }
  return true;
}

// ---------- Zeichnen ----------
void centerText(const String& s, int cx, int y) {
  int w = u8g2.getUTF8Width(s.c_str());
  u8g2.setCursor(cx - w / 2, y);
  u8g2.print(s);
}

void drawTile(int idx) {
  int col = idx % COLS, row = idx / COLS;
  int x = GAP + col * (TILE_W + GAP);
  int y = HEAD_H + GAP + row * (TILE_H + GAP);
  const Tile& t = TILES[idx];
  int cx = x + TILE_W / 2;

  display.drawRoundRect(x, y, TILE_W, TILE_H, 8, GxEPD_BLACK);
  display.drawRoundRect(x + 1, y + 1, TILE_W - 2, TILE_H - 2, 7, GxEPD_BLACK);

  // Titel
  u8g2.setFont(u8g2_font_helvB14_tf);
  centerText(t.label, cx, y + 28);
  display.drawFastHLine(x + 12, y + 38, TILE_W - 24, GxEPD_BLACK);

  // Wert
  u8g2.setFont(u8g2_font_logisoso38_tr);
  centerText(values[idx], cx, y + TILE_H / 2 + 22);

  // Einheit / Balken
  if (t.type == T_PERCENT) {
    int pct = constrain(values[idx].toInt(), 0, 100);
    int bx = x + 16, bw = TILE_W - 32, by = y + TILE_H - 34, bh = 16;
    display.drawRect(bx, by, bw, bh, GxEPD_BLACK);
    display.fillRect(bx + 2, by + 2, (bw - 4) * pct / 100, bh - 4, GxEPD_BLACK);
    u8g2.setFont(u8g2_font_helvB14_tf);
    centerText("%", cx + u8g2.getUTF8Width(values[idx].c_str()) / 2 + 22, y + TILE_H / 2 + 22);
  } else if (t.unit[0]) {
    u8g2.setFont(u8g2_font_helvB18_tf);
    centerText(t.unit, cx, y + TILE_H - 14);
  }
}

void drawScreen(bool ok) {
  struct tm ti; bool haveTime = getLocalTime(&ti, 2000);
  char buf[64];

  display.setRotation(0);
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    u8g2.begin(display);
    u8g2.setFontMode(1);
    u8g2.setFontDirection(0);

    // Kopfzeile invertiert
    display.fillRect(0, 0, W, HEAD_H, GxEPD_BLACK);
    u8g2.setForegroundColor(GxEPD_WHITE);
    u8g2.setBackgroundColor(GxEPD_BLACK);
    u8g2.setFont(u8g2_font_helvB24_tf);
    u8g2.setCursor(16, 36); u8g2.print("Zuhause");
    if (haveTime) {
      snprintf(buf, sizeof(buf), "%s, %d. %s  %02d:%02d", WOCHENTAG[ti.tm_wday], ti.tm_mday, MONAT[ti.tm_mon], ti.tm_hour, ti.tm_min);
      int w = u8g2.getUTF8Width(buf);
      u8g2.setCursor(W - w - 16, 36); u8g2.print(buf);
    }

    // Kacheln
    u8g2.setForegroundColor(GxEPD_BLACK);
    u8g2.setBackgroundColor(GxEPD_WHITE);
    for (int i = 0; i < N_TILES && i < COLS * ROWS; i++) drawTile(i);

    // Fusszeile
    u8g2.setFont(u8g2_font_helvR12_tf);
    snprintf(buf, sizeof(buf), "%s  |  WLAN %d dBm  |  Update alle %d min",
             ok ? "ioBroker OK" : "ioBroker NICHT erreichbar", WiFi.RSSI(), SLEEP_MIN);
    u8g2.setCursor(12, H - 9); u8g2.print(buf);
  } while (display.nextPage());
}

// ---------- Setup ----------
void setup() {
  Serial.begin(115200);
  SPI.begin(EPD_SCK, EPD_MISO, EPD_MOSI, EPD_CS);
  display.init(115200, true, 2, false);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(250);

  bool ok = false;
  if (WiFi.status() == WL_CONNECTED) {
    configTzTime(TZ_INFO, NTP_SERVER);
    ok = fetchData();
  }
  if (!ok) for (int i = 0; i < N_TILES; i++) values[i] = "--";

  drawScreen(ok);
  display.hibernate();
  WiFi.disconnect(true);
  esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_MIN * 60ULL * 1000000ULL);
  esp_deep_sleep_start();
}

void loop() {}
