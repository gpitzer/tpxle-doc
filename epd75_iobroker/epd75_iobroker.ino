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
enum Icon { I_TEMP, I_DROP, I_SUN, I_BAT, I_BOLT, I_DOOR, I_HEAT };
struct Tile {
  const char* id;      // ioBroker-Objekt-ID
  const char* label;   // Beschriftung
  const char* unit;    // Einheit (UTF-8)
  uint8_t     decimals;
  TileType    type;
  Icon        icon;
};

// >>> Hier deine Datenpunkte eintragen (max. 8 Kacheln) <<<
const Tile TILES[] = {
  {"hm-rpc.0.ABC1234567.1.TEMPERATURE", "Wohnzimmer",   "°C",  1, T_VALUE, I_TEMP},
  {"hm-rpc.0.ABC1234568.1.TEMPERATURE", "Aussen",       "°C",  1, T_VALUE, I_TEMP},
  {"hm-rpc.0.ABC1234567.1.HUMIDITY",    "Luftfeuchte",  "%",   0, T_VALUE, I_DROP},
  {"javascript.0.pv.leistung",          "PV Leistung",  "W",   0, T_VALUE, I_SUN},
  {"javascript.0.pv.batterie_soc",      "Batterie",     "%",   0, T_PERCENT, I_BAT},
  {"javascript.0.haus.verbrauch",       "Verbrauch",    "W",   0, T_VALUE, I_BOLT},
  {"hm-rpc.0.XYZ9876543.1.STATE",       "Haustuer",     "",    0, T_BOOL, I_DOOR},
  {"javascript.0.heizung.vorlauf",      "Vorlauf",      "°C",  1, T_VALUE, I_HEAT},
};
const int N_TILES = sizeof(TILES) / sizeof(TILES[0]);
String values[8];
bool   valid[8];
long   ageMin[8];   // Alter des Wertes in Minuten (-1 = unbekannt)

// ---------- Layout ----------
const int W = 800, H = 480;
const int HEAD_H = 60, FOOT_H = 30, GAP = 8;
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
    valid[i] = false; values[i] = "--"; ageMin[i] = -1;
    for (JsonObjectConst o : doc.as<JsonArrayConst>()) {
      if (strcmp(o["id"] | "", TILES[i].id) == 0) {
        values[i] = formatValue(TILES[i], o["val"]);
        valid[i] = !o["val"].isNull();
        double ts = o["ts"] | 0.0;   // ms seit 1970 (letzte Aenderung/Aktualisierung)
        time_t now = time(nullptr);
        ageMin[i] = (ts > 0 && now > 100000) ? (long)((now - (time_t)(ts / 1000.0)) / 60) : -1;
        break;
      }
    }
  }
  return true;
}

// ---------- Zeichnen ----------
void drawIcon(Icon ic, int x, int y, uint16_t c) {
  switch (ic) {
    case I_TEMP:
      display.drawRoundRect(x + 11, y + 1, 10, 22, 5, c);
      display.drawRoundRect(x + 12, y + 2, 8, 20, 4, c);
      display.fillCircle(x + 16, y + 25, 6, c);
      display.fillRect(x + 14, y + 9, 4, 15, c); break;
    case I_DROP:
      display.fillCircle(x + 16, y + 20, 10, c);
      display.fillTriangle(x + 16, y + 1, x + 6, y + 17, x + 26, y + 17, c); break;
    case I_SUN:
      display.fillCircle(x + 16, y + 16, 7, c);
      for (int a = 0; a < 8; a++) {
        float r = a * PI / 4;
        display.drawLine(x + 16 + 10 * cos(r), y + 16 + 10 * sin(r), x + 16 + 15 * cos(r), y + 16 + 15 * sin(r), c);
        display.drawLine(x + 17 + 10 * cos(r), y + 16 + 10 * sin(r), x + 17 + 15 * cos(r), y + 16 + 15 * sin(r), c);
      } break;
    case I_BAT:
      display.drawRect(x + 1, y + 8, 27, 16, c); display.drawRect(x + 2, y + 9, 25, 14, c);
      display.fillRect(x + 28, y + 13, 3, 6, c); display.fillRect(x + 5, y + 12, 16, 8, c); break;
    case I_BOLT:
      display.fillTriangle(x + 19, y + 0, x + 6, y + 18, x + 16, y + 18, c);
      display.fillTriangle(x + 13, y + 31, x + 26, y + 13, x + 16, y + 13, c); break;
    case I_DOOR:
      display.drawRect(x + 7, y + 1, 18, 30, c); display.drawRect(x + 8, y + 2, 16, 28, c);
      display.fillCircle(x + 20, y + 17, 2, c); break;
    case I_HEAT:
      for (int i = 0; i < 4; i++) display.fillRoundRect(x + 3 + i * 7, y + 4, 5, 24, 2, c);
      display.fillRect(x + 1, y + 28, 30, 3, c); break;
  }
}

void drawTile(int idx) {
  int col = idx % COLS, row = idx / COLS;
  int x = GAP + col * (TILE_W + GAP);
  int y = HEAD_H + GAP + row * (TILE_H + GAP);
  const Tile& t = TILES[idx];

  // VIS-Logik: aktiver Schalter = invertierte Kachel
  bool active = (t.type == T_BOOL && values[idx] == "AN");
  uint16_t fg = active ? GxEPD_WHITE : GxEPD_BLACK;
  uint16_t bg = active ? GxEPD_BLACK : GxEPD_WHITE;

  if (active) display.fillRoundRect(x, y, TILE_W, TILE_H, 10, GxEPD_BLACK);
  else        display.drawRoundRect(x, y, TILE_W, TILE_H, 10, GxEPD_BLACK);
  display.drawRoundRect(x + 1, y + 1, TILE_W - 2, TILE_H - 2, 9, GxEPD_BLACK);

  u8g2.setForegroundColor(fg); u8g2.setBackgroundColor(bg);

  // Icon links oben, Beschriftung rechts daneben
  drawIcon(t.icon, x + 14, y + 12, fg);
  u8g2.setFont(u8g2_font_helvB14_tf);
  u8g2.setCursor(x + 54, y + 34); u8g2.print(t.label);
  display.drawFastHLine(x + 12, y + 52, TILE_W - 24, fg);

  // Wert gross, linksbuendig, Einheit dahinter
  u8g2.setFont(u8g2_font_logisoso38_tr);
  u8g2.setCursor(x + 14, y + 112); u8g2.print(values[idx]);
  int vw = u8g2.getUTF8Width(values[idx].c_str());
  if (t.unit[0]) {
    u8g2.setFont(u8g2_font_helvB18_tf);
    u8g2.setCursor(x + 14 + vw + 6, y + 112); u8g2.print(t.unit);
  }

  // Fortschrittsbalken (Batterie)
  if (t.type == T_PERCENT) {
    int pct = constrain(values[idx].toInt(), 0, 100);
    int bx = x + 14, bw = TILE_W - 28, by = y + 126, bh = 14;
    display.drawRoundRect(bx, by, bw, bh, 4, fg);
    display.fillRoundRect(bx + 2, by + 2, max(0, (bw - 4) * pct / 100), bh - 4, 2, fg);
  }

  // "vor x min" wie der Zeitstempel in der VIS
  u8g2.setFont(u8g2_font_helvR10_tf);
  char buf[24];
  if (ageMin[idx] < 0) strcpy(buf, "");
  else if (ageMin[idx] < 1) strcpy(buf, "gerade eben");
  else if (ageMin[idx] < 60) snprintf(buf, sizeof(buf), "vor %ld min", ageMin[idx]);
  else if (ageMin[idx] < 1440) snprintf(buf, sizeof(buf), "vor %ld h", ageMin[idx] / 60);
  else snprintf(buf, sizeof(buf), "vor %ld d", ageMin[idx] / 1440);
  u8g2.setCursor(x + 14, y + TILE_H - 12); u8g2.print(buf);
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

    // Kopfzeile invertiert: grosse Uhr links, Datum rechts
    display.fillRect(0, 0, W, HEAD_H, GxEPD_BLACK);
    u8g2.setForegroundColor(GxEPD_WHITE); u8g2.setBackgroundColor(GxEPD_BLACK);
    if (haveTime) {
      snprintf(buf, sizeof(buf), "%02d:%02d", ti.tm_hour, ti.tm_min);
      u8g2.setFont(u8g2_font_logisoso38_tr);
      u8g2.setCursor(16, 50); u8g2.print(buf);
      snprintf(buf, sizeof(buf), "%s, %d. %s %d", WOCHENTAG[ti.tm_wday], ti.tm_mday, MONAT[ti.tm_mon], ti.tm_year + 1900);
      u8g2.setFont(u8g2_font_helvB18_tf);
      int w = u8g2.getUTF8Width(buf);
      u8g2.setCursor(W - w - 16, 40); u8g2.print(buf);
    }

    for (int i = 0; i < N_TILES && i < COLS * ROWS; i++) drawTile(i);

    // Fusszeile
    u8g2.setForegroundColor(GxEPD_BLACK); u8g2.setBackgroundColor(GxEPD_WHITE);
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
    struct tm tmp; getLocalTime(&tmp, 5000);   // auf NTP warten (fuer "vor x min")
    ok = fetchData();
  }
  if (!ok) for (int i = 0; i < N_TILES; i++) { values[i] = "--"; ageMin[i] = -1; }

  drawScreen(ok);
  display.hibernate();
  WiFi.disconnect(true);
  esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_MIN * 60ULL * 1000000ULL);
  esp_deep_sleep_start();
}

void loop() {}
