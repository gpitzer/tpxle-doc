/*
  ioBroker-Dashboard auf Waveshare 7.5" e-Paper (800x480, S/W, V2) - MQTT
  Hardware : Waveshare Universal e-Paper Raw Panel Driver Board (ESP32)
             + 7.5inch E-Ink Raw Panel 800x480 (V2)
  Libraries: GxEPD2, U8g2_for_Adafruit_GFX, PubSubClient
             (ArduinoOTA, ESPmDNS, WiFi sind im ESP32-Core enthalten)
  Dateien  : config.h (WLAN/MQTT/OTA/Refresh/Pins), dashboard.h (Zeichnen), car_icon.h

  Gleiche Bedingungen wie beim 4,26"-Display:
   - Daten per MQTT (Broker 192.168.2.9:1883, ohne Anmeldung), Geraet bleibt wach
   - nach dem MQTT-Verbinden 3 s warten, damit retained Werte ankommen
   - Vollrefresh (Panel wird zuerst geloescht, kein Ghosting) alle 2 h ab 07:00
   - Schnell-Refresh (ganzer Bildschirm, schnelle Wellenform):
       tagsueber (07-22 Uhr) fruehestens alle 2 min, wenn sich Akku (Haus/Auto/Ziel),
       Temperatur oder Ladeleistung geaendert hat, sonst alle 5 min;
       nachts alle 5 min
   - PV-Leistung und die uebrigen Werte loesen KEINEN frueheren Refresh aus
   - OTA-Update per WLAN (ArduinoOTA)
*/
#include <WiFi.h>
#include <PubSubClient.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <SPI.h>
#include <time.h>
#include <GxEPD2_BW.h>
#include <U8g2_for_Adafruit_GFX.h>
#include "config.h"

// 7.5" V2 (GDEW075T7 / UC8179), voller Puffer im RAM -> ein Durchlauf pro Refresh
GxEPD2_BW<GxEPD2_750_T7, GxEPD2_750_T7::HEIGHT> display(GxEPD2_750_T7(EPD_CS, EPD_DC, EPD_RST, EPD_BUSY));
U8G2_FOR_ADAFRUIT_GFX u8g2;

#include "dashboard.h"

// ---------- MQTT-Topics ----------
// trig = true: Aenderung loest tagsueber einen Refresh nach fruehestens 2 min aus
// Leeres Topic "" = wird nicht abonniert, Feld zeigt "--"
enum Key {
  K_TEMP_INNEN, K_TEMP_AUSSEN, K_AUSSEN_MIN, K_AUSSEN_MAX, K_VORLAUF,
  K_HAUS_AKKU, K_PV_W, K_PV_KWH,
  K_AUTO_SOC, K_AUTO_ZIEL, K_LADELEISTUNG, K_AUTO_RANGE, K_AUTO_GELADEN, K_AUTO_TEXT,
  K_REGEN_1H, K_REGEN_HEUTE, K_REGEN_GESTERN,
  K_COUNT
};
struct Topic { const char* topic; bool trig; float faktor; int dez; };   // dez = Rundung fuer den Aenderungsvergleich
const Topic TOPICS[K_COUNT] = {
  /* K_TEMP_INNEN    */ {"temperatur/Innen",                        true,  1,    1},
  /* K_TEMP_AUSSEN   */ {"temperatur/Aussen",                       true,  1,    1},
  /* K_AUSSEN_MIN    */ {"temperatur/Aussen_min",                   false, 1,    0},   // Tagesminimum
  /* K_AUSSEN_MAX    */ {"temperatur/Aussen_max",                   false, 1,    0},   // Tagesmaximum
  /* K_VORLAUF       */ {"heizung/Vorlauf",                         false, 1,    1},   // °C
  /* K_HAUS_AKKU     */ {"Strom/Speicher",                          true,  1,    0},   // %
  /* K_PV_W          */ {"Strom/PV_Leistung_gesamt",                false, 1,    0},   // W
  /* K_PV_KWH        */ {"Strom/PV_Erzeugung_heute",                false, 1,    1},   // kWh
  /* K_AUTO_SOC      */ {"Audi/SOC",                                true,  1,    0},   // %
  /* K_AUTO_ZIEL     */ {"Audi/targetSoc",                          true,  1,    0},   // %
  /* K_LADELEISTUNG  */ {"solaranzeige/go-e/go-e.0.energy.power",   true,  1000, -2},  // kW -> W, Vergleich auf 0,1 kW
  /* K_AUTO_RANGE    */ {"Audi/Reichweite",                         false, 1,    0},   // km
  /* K_AUTO_GELADEN  */ {"Audi/Geladen",                            false, 1,    1},   // kWh dieser Ladung
  /* K_AUTO_TEXT     */ {"Audi/Status",                             false, 1,    0},   // Text, z.B. "Ladung beendet, Fahrzeug verbunden"
  /* K_REGEN_1H      */ {"wetter/Regen_1h",                         false, 1,    1},   // mm
  /* K_REGEN_HEUTE   */ {"wetter/Regen_heute",                      false, 1,    1},   // mm
  /* K_REGEN_GESTERN */ {"wetter/Regen_gestern",                    false, 1,    1},   // mm
};
inline bool isText(int k) { return k == K_AUTO_TEXT; }

float  num[K_COUNT];
String txtVal;
bool   geaendert = false;          // seit dem letzten Refresh hat sich ein Trigger-Wert geaendert

// ---------- Globale Objekte ----------
WiFiClient   wifiClient;
PubSubClient mqttClient(wifiClient);
unsigned long lastRefreshMs = 0;
int lastFullRefreshSlot = -1;

// Laufende Nummer des Vollrefresh-Zeitfensters (aendert sich alle 2 h ab 07:00)
int vollrefreshSlot(const struct tm& ti) {
  return (ti.tm_yday * 24 + ti.tm_hour + (VOLLREFRESH_ALLE_STUNDEN - (VOLLREFRESH_START_STUNDE % VOLLREFRESH_ALLE_STUNDEN)) % VOLLREFRESH_ALLE_STUNDEN) / VOLLREFRESH_ALLE_STUNDEN;
}
bool istNachtzeit(const struct tm& ti) { return ti.tm_hour >= NACHT_START_STUNDE || ti.tm_hour < NACHT_END_STUNDE; }

static float runden(float v, int dez) { float p = powf(10.0f, (float)dez); return roundf(v * p) / p; }

// ---------- MQTT ----------
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  char buf[96];
  unsigned int n = length < sizeof(buf) - 1 ? length : sizeof(buf) - 1;
  memcpy(buf, payload, n); buf[n] = '\0';
  for (int k = 0; k < K_COUNT; k++) {
    if (!TOPICS[k].topic[0] || strcmp(topic, TOPICS[k].topic) != 0) continue;
    if (isText(k)) {
      if (!(txtVal == buf)) { txtVal = buf; if (TOPICS[k].trig) geaendert = true; }
    } else {
      float f = atof(buf) * TOPICS[k].faktor;
      if (TOPICS[k].trig && (isnan(num[k]) || runden(f, TOPICS[k].dez) != runden(num[k], TOPICS[k].dez))) geaendert = true;
      num[k] = f;
    }
    break;
  }
}

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(OTA_HOSTNAME);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Verbinde mit WLAN");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.print("\nIP-Adresse: "); Serial.println(WiFi.localIP());
}

void connectMQTT() {
  while (!mqttClient.connected()) {
    if (WiFi.status() != WL_CONNECTED) connectWiFi();
    Serial.print("Verbinde mit MQTT...");
    String clientId = String(OTA_HOSTNAME) + "-" + String((uint32_t)ESP.getEfuseMac(), HEX);
    if (mqttClient.connect(clientId.c_str())) {
      Serial.println("verbunden");
      for (int k = 0; k < K_COUNT; k++) if (TOPICS[k].topic[0]) mqttClient.subscribe(TOPICS[k].topic);
    } else {
      Serial.printf("fehlgeschlagen, rc=%d - neuer Versuch in 5s\n", mqttClient.state());
      unsigned long t0 = millis();
      while (millis() - t0 < 5000) { ArduinoOTA.handle(); delay(50); }   // OTA bleibt erreichbar
    }
  }
}

void setupOTA() {
  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() { Serial.println("OTA-Update gestartet"); });
  ArduinoOTA.onEnd([]() { Serial.println("OTA-Update abgeschlossen"); });
  ArduinoOTA.onProgress([](unsigned int p, unsigned int t) { Serial.printf("OTA Fortschritt: %u%%\r", (p * 100) / t); });
  ArduinoOTA.onError([](ota_error_t e) { Serial.printf("OTA-Fehler [%u]\n", e); });
  ArduinoOTA.begin();
  Serial.printf("OTA bereit unter: %s\n", OTA_HOSTNAME);
}

// ---------- Anzeige ----------
Dash buildDash() {
  Dash d;
  struct tm ti;
  if (getLocalTime(&ti, 100)) { d.hour = ti.tm_hour; d.minute = ti.tm_min; d.mday = ti.tm_mday; d.mon = ti.tm_mon; d.wday = ti.tm_wday; d.year = ti.tm_year + 1900; }
  d.innen = num[K_TEMP_INNEN]; d.aussen = num[K_TEMP_AUSSEN];
  d.aussenMin = num[K_AUSSEN_MIN]; d.aussenMax = num[K_AUSSEN_MAX]; d.vorlauf = num[K_VORLAUF];
  d.battSoc = num[K_HAUS_AKKU]; d.pvW = num[K_PV_W]; d.pvKwh = num[K_PV_KWH];
  d.autoSoc = num[K_AUTO_SOC]; d.autoZiel = num[K_AUTO_ZIEL]; d.autoLadeW = num[K_LADELEISTUNG];
  d.autoRange = num[K_AUTO_RANGE]; d.autoGeladen = num[K_AUTO_GELADEN]; d.autoText = txtVal;
  d.regen1h = num[K_REGEN_1H]; d.regenHeute = num[K_REGEN_HEUTE]; d.regenGestern = num[K_REGEN_GESTERN];
  return d;
}

void zeichnen() {
  Dash d = buildDash();
  display.firstPage();
  do { drawDashboard(d); } while (display.nextPage());
}

// Vollrefresh: Panel erst loeschen (gegen Ghosting), dann volles Bild
void fullRefresh() {
  display.clearScreen();
  display.setFullWindow();
  zeichnen();
  geaendert = false;
}

// Schnell-Refresh: ganzer Bildschirm mit schneller Wellenform (Partial-Modus ueber die volle Flaeche)
void fastRefresh() {
  display.setPartialWindow(0, 0, display.width(), display.height());
  zeichnen();
  geaendert = false;
}

// ---------- Setup / Loop ----------
void setup() {
  Serial.begin(115200);
  delay(200);
  for (int k = 0; k < K_COUNT; k++) num[k] = NAN;

  display.init(115200, true, 2, false);
  SPI.end();                                       // Driver Board nutzt eigene SPI-Pins (wie im GxEPD2-Beispiel)
  SPI.begin(EPD_SCK, EPD_MISO, EPD_MOSI, EPD_CS);
  display.setRotation(0);

  connectWiFi();
  configTzTime(TZ_INFO, "0.pool.ntp.org", "1.pool.ntp.org", "pool.ntp.org");
  setupOTA();

  mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
  mqttClient.setCallback(mqttCallback);
  mqttClient.setBufferSize(512);
  connectMQTT();

  // 3 s auf retained Werte warten, sonst stuende beim Start kurz "--" da
  unsigned long t0 = millis();
  while (millis() - t0 < 3000) { mqttClient.loop(); ArduinoOTA.handle(); delay(50); }

  struct tm ti;
  getLocalTime(&ti, 5000);                         // auf NTP-Zeit warten
  fullRefresh();
  lastRefreshMs = millis();
  if (getLocalTime(&ti, 100)) lastFullRefreshSlot = vollrefreshSlot(ti);
}

void loop() {
  ArduinoOTA.handle();
  if (!mqttClient.connected()) connectMQTT();
  mqttClient.loop();

  // Vollrefresh alle 2 h ab 07:00
  struct tm ti;
  bool haveTime = getLocalTime(&ti, 10);
  if (haveTime) {
    int slot = vollrefreshSlot(ti);
    if (slot != lastFullRefreshSlot) {
      fullRefresh();
      lastFullRefreshSlot = slot;
      lastRefreshMs = millis();
      return;
    }
  }

  // Schnell-Refresh: Tag + Aenderung -> 2 min, sonst / nachts 5 min (Uhrzeit wird dabei mit aktualisiert)
  unsigned long now = millis();
  bool tagUndAenderung = haveTime && !istNachtzeit(ti) && geaendert;
  unsigned long gapMs = (unsigned long)(tagUndAenderung ? REFRESH_AENDERUNG_MIN : REFRESH_NORMAL_MIN) * 60UL * 1000UL;
  if (now - lastRefreshMs >= gapMs) {
    fastRefresh();
    lastRefreshMs = now;
  }
}
