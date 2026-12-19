#pragma once
/*
  Zeichenroutinen fuer das Dashboard (7,5", 800x480, S/W).
  Stil wie das 4,26"-Display, Rahmen wie die Entwuerfe (abgerundete Karten), Labels in Courier,
  Werte in FreeUniversal Bold. Inhalte wie Entwurf 4:
    - Kopfzeile : Uhrzeit links, Datum rechts
    - Zeile 2   : Innen | Aussen (gross)
    - Zeile 3   : Akku Haus | PV-Leistung | PV heute
    - Zeile 4   : Audi (Batteriesymbol, Reichweite, Ziel, Geladen, Ladeleistung, Status) | Regen
  Erwartet vor dem Include: display (GxEPD2_BW), u8g2 (U8G2_FOR_ADAFRUIT_GFX),
  GxEPD_BLACK / GxEPD_WHITE.
*/
#include <math.h>
#include "car_icon.h"

struct Dash {
  int hour = -1, minute = 0, mday = 1, mon = 0, wday = 0, year = 2000;   // hour < 0 = unbekannt
  float battSoc = NAN, pvW = NAN, pvKwh = NAN;
  float aussen = NAN, aussenMin = NAN, aussenMax = NAN, innen = NAN, vorlauf = NAN;
  float autoSoc = NAN, autoRange = NAN, autoZiel = NAN, autoGeladen = NAN, autoLadeW = NAN;
  String autoText;
  float regen1h = NAN, regenHeute = NAN, regenGestern = NAN;
};

static const int DW = 800, DH = 480;
static const char* WT_KURZ[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};
static const char* MON3[] = {"Jan", "Feb", "M\xC3\xA4r", "Apr", "Mai", "Jun", "Jul", "Aug", "Sep", "Okt", "Nov", "Dez"};
static const uint16_t BLK = GxEPD_BLACK, WHT = GxEPD_WHITE;

// ---------- Formatierung ----------
static String fmt(float v, int dec) {
  if (isnan(v)) return "--";
  String s = String(v, (unsigned int)dec);
  s.replace('.', ',');
  return s;
}
static String fmtThousands(float v) {           // 1095 -> "1.095"
  if (isnan(v)) return "--";
  long n = lroundf(v);
  String s = String(labs(n)), o;
  int len = s.length();
  for (int i = 0; i < len; i++) { o += s[i]; int rem = len - 1 - i; if (rem > 0 && rem % 3 == 0) o += '.'; }
  return (n < 0 ? String("-") : String("")) + o;
}
// Temperatur: ganze Zahl, wenn ,0 (13 statt 13,0), sonst eine Nachkommastelle
static String fmtTemp(float t) {
  if (isnan(t)) return "--";
  float r = roundf(t * 10.0f) / 10.0f;
  return fabsf(r - roundf(r)) < 0.05f ? String((long)lroundf(r)) : fmt(r, 1);
}

// ---------- Text ----------
static int tw(const String& s) { return u8g2.getUTF8Width(s.c_str()); }
static void txt(int x, int y, const String& s) { u8g2.setCursor(x, y); u8g2.print(s); }
static void txtC(int cx, int y, const String& s) { txt(cx - tw(s) / 2, y, s); }
static void txtR(int rx, int y, const String& s) { txt(rx - tw(s), y, s); }
// Gesperrte Ueberschrift (z.B. "R E G E N")
static int spacedW(const String& s, int sp) { int w = 0; for (unsigned i = 0; i < s.length(); i++) w += tw(String(s[i])) + (i + 1 < s.length() ? sp : 0); return w; }
static void spaced(int x, int y, const String& s, int sp) {
  for (unsigned i = 0; i < s.length(); i++) { String c(s[i]); txt(x, y, c); x += tw(c) + sp; }
}
static void spacedC(int cx, int y, const String& s, int sp) { spaced(cx - spacedW(s, sp) / 2, y, s, sp); }

// Wert + Einheit (gleiche Grundlinie) zusammen zentriert
static void valUnitC(int cx, int y, const String& v, const uint8_t* fv, const String& u, const uint8_t* fu, int gap) {
  u8g2.setFont(fv); int w1 = tw(v);
  u8g2.setFont(fu); int w2 = tw(u);
  int x = cx - (w1 + gap + w2) / 2;
  u8g2.setFont(fv); txt(x, y, v);
  u8g2.setFont(fu); txt(x + w1 + gap, y, u);
}

// ---------- Primitive ----------
static void thickLine(int x0, int y0, int x1, int y1, int t, uint16_t c) {
  for (int i = -(t / 2); i <= t / 2; i++) { display.drawLine(x0 + i, y0, x1 + i, y1, c); display.drawLine(x0, y0 + i, x1, y1 + i, c); }
}
static void dottedH(int x0, int x1, int y, int step) { for (int x = x0; x <= x1; x += step) display.fillRect(x, y, 2, 2, BLK); }
static void dottedV(int x, int y0, int y1, int step) { for (int y = y0; y <= y1; y += step) display.fillRect(x, y, 2, 2, BLK); }
static void degree(int cx, int cy, int r, int t) { display.fillCircle(cx, cy, r, BLK); display.fillCircle(cx, cy, r - t, WHT); }

// Liegende Batterie (Umriss + Fuellung); text optional mittig
static void batteryH(int x, int y, int w, int h, float soc, const String& text, int r) {
  float pct = isnan(soc) ? 0 : constrain(soc, 0, 100);
  for (int i = 0; i < 3; i++) display.drawRoundRect(x + i, y + i, w - 2 * i, h - 2 * i, r - i, BLK);
  display.fillRoundRect(x + w, y + h / 2 - h / 6, max(5, h / 8), h / 3, 2, BLK);
  int fw = (int)((w - 12) * pct / 100.0f);
  if (fw > 0) display.fillRect(x + 6, y + 6, fw, h - 12, BLK);
  if (text.length()) {                                       // Text auf weissem Schild, immer lesbar
    int asc = u8g2.getFontAscent(), lw = tw(text) + 14, lh = asc + 12;
    int lx = x + (w - lw) / 2, ly = y + (h - lh) / 2;
    display.fillRoundRect(lx, ly, lw, lh, 5, WHT); display.drawRoundRect(lx, ly, lw, lh, 5, BLK);
    txtC(x + w / 2, ly + 6 + asc, text);
  }
}

// Auto-Silhouette als Akku: Kontur + Fuellung von links bis Ladestand, Prozent mittig
static inline bool bmpPx(const uint8_t* b, int x, int y) { return pgm_read_byte(b + y * ((CAR_W + 7) / 8) + x / 8) & (0x80 >> (x & 7)); }
static void carBattery(int x, int y, float soc, const String& text) {
  float pct = isnan(soc) ? 0 : constrain(soc, 0, 100);
  int fx = CAR_X0 + (int)((CAR_X1 - CAR_X0 + 1) * pct / 100.0f);
  for (int yy = 0; yy < CAR_H; yy++)
    for (int xx = 0; xx < CAR_W; xx++)
      if (bmpPx(CAR_OUTLINE, xx, yy) || (xx < fx && bmpPx(CAR_MASK, xx, yy))) display.drawPixel(x + xx, y + yy, BLK);
  if (text.length()) {                                     // weisses Schild in der Wagenmitte
    int asc = u8g2.getFontAscent(), lw = tw(text) + 12, lh = asc + 10;
    int lx = x + CAR_W / 2 - lw / 2, ly = y + CAR_H * 45 / 100 - lh / 2;
    display.fillRoundRect(lx, ly, lw, lh, 5, WHT); display.drawRoundRect(lx, ly, lw, lh, 5, BLK);
    txtC(x + CAR_W / 2, ly + 5 + asc, text);
  }
}

// Haus als Akku: Kontur (Dach, Kamin, Wand) + Fuellung von unten bis Ladestand
// w x h frei waehlbar (z.B. 72x66); Form wird zur Laufzeit berechnet, kein Bitmap noetig
static bool houseIn(int x, int y, int w, int h, int inset) {
  if (x < 0 || x >= w) return false;
  int roofH = h * 45 / 100, ov = w / 12;                 // Dachhoehe, Dachueberstand
  int wallL = ov + inset, wallR = w - 1 - ov - inset;
  int top = inset, bot = h - 1 - inset;
  if (y < top || y > bot) return false;
  int cx = w / 2;
  if (y < roofH) {                                        // Dachdreieck
    int half = (cx - inset) * (y - top) / max(1, roofH - top);
    bool inRoof = x >= cx - half && x <= cx + half;
    int chL = w * 66 / 100 + inset, chR = w * 80 / 100 - inset, chT = h * 6 / 100 + inset;  // Kamin
    bool inChim = x >= chL && x <= chR && y >= chT;
    return inRoof || inChim;
  }
  return x >= wallL && x <= wallR;                        // Wand
}
static void houseBattery(int x, int y, int w, int h, float soc, int t) {
  float pct = isnan(soc) ? 0 : constrain(soc, 0, 100);
  int top = 0, bot = h - 1;
  int fy = bot - (int)((bot - top + 1) * pct / 100.0f);   // Fuellgrenze von unten
  for (int yy = 0; yy < h; yy++)
    for (int xx = 0; xx < w; xx++) {
      if (!houseIn(xx, yy, w, h, 0)) continue;
      bool edge = false;                                  // Rand: Nachbar innerhalb t ausserhalb der Form
      for (int dy = -t; dy <= t && !edge; dy++)
        for (int dx = -t; dx <= t && !edge; dx++)
          if (dx * dx + dy * dy <= t * t && !houseIn(xx + dx, yy + dy, w, h, 0)) edge = true;
      if (edge || yy > fy) display.drawPixel(x + xx, y + yy, BLK);
    }
}

// ---------- Raster ----------
// Abgerundete Karte mit doppelter Linie (wie in den Entwuerfen)
static void card(int x, int y, int w, int h) {
  display.drawRoundRect(x, y, w, h, 14, BLK);
  display.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 13, BLK);
}
static void label(int cx, int y, const char* l) { u8g2.setFont(u8g2_font_courR14_tf); txtC(cx, y, l); }
static void note(int cx, int y, const String& s) { u8g2.setFont(u8g2_font_courR12_tf); txtC(cx, y, s); }

static const int Y1 = 84, Y2 = 230, Y3 = 348;    // Oberkanten Temperaturen / Energie / Audi+Regen (Luecke 6 px)

static void drawHeader(const Dash& d) {
  char buf[24];
  if (d.hour >= 0) snprintf(buf, sizeof(buf), "%02d:%02d", d.hour, d.minute); else strcpy(buf, "--:--");
  card(4, 2, DW - 8, Y1 - 8);                          // Rahmen um Uhrzeit + Datum
  u8g2.setFont(u8g2_font_fub42_tf); txt(20, 62, buf);   // Uhrzeit und Datum gleich gross
  if (d.hour >= 0) snprintf(buf, sizeof(buf), "%s %d. %s", WT_KURZ[d.wday % 7], d.mday, MON3[d.mon % 12]); else strcpy(buf, "--");
  u8g2.setFont(u8g2_font_fub42_tf); txtR(DW - 20, 62, buf);
}

static void drawTemps(const Dash& d) {
  card(4, Y1, 393, Y2 - Y1 - 6); card(403, Y1, 393, Y2 - Y1 - 6);
  label(200, Y1 + 26, "Innentemperatur"); label(600, Y1 + 26, "Aussentemperatur");
  valUnitC(200, Y1 + 98, fmtTemp(d.innen),  u8g2_font_fub49_tn, "\xC2\xB0" "C", u8g2_font_fub30_tf, 4);
  valUnitC(600, Y1 + 98, fmtTemp(d.aussen), u8g2_font_fub49_tn, "\xC2\xB0" "C", u8g2_font_fub30_tf, 4);
  note(200, Y1 + 124, "Vorlauf " + fmt(d.vorlauf, 1) + " \xC2\xB0" "C");
  note(600, Y1 + 124, "min " + fmtTemp(d.aussenMin) + "\xC2\xB0 \xC2\xB7 max " + fmtTemp(d.aussenMax) + "\xC2\xB0");
}

static void drawEnergy(const Dash& d) {
  card(4, Y2, 258, Y3 - Y2 - 6); card(271, Y2, 258, Y3 - Y2 - 6); card(538, Y2, 258, Y3 - Y2 - 6);
  label(133, Y2 + 26, "Akku Haus"); label(400, Y2 + 26, "PV-Leistung"); label(666, Y2 + 26, "PV heute");
  // Akku: Batteriesymbol + Prozent
  houseBattery(30, Y2 + 36, 70, 66, d.battSoc, 3);
  u8g2.setFont(u8g2_font_fub35_tf); txt(112, Y2 + 88, fmt(d.battSoc, 0) + "%");
  valUnitC(400, Y2 + 90, fmtThousands(d.pvW), u8g2_font_fub42_tn, "W", u8g2_font_fub30_tf, 8);
  valUnitC(666, Y2 + 90, fmt(d.pvKwh, 1), u8g2_font_fub42_tn, "kWh", u8g2_font_fub30_tf, 8);
}

static void drawCar(const Dash& d) {
  const int xr = 533;
  card(4, Y3, 525, DH - Y3 - 4);
  // Auto-Silhouette als Akkusymbol mit Prozent
  u8g2.setFont(u8g2_font_fub20_tf);
  carBattery(12, Y3 + 10, d.autoSoc, fmt(d.autoSoc, 0) + "%");
  // Kennzahlen in zwei Spalten
  const int c1 = 214, c2 = 380;
  u8g2.setFont(u8g2_font_courR14_tf); txt(c1, Y3 + 26, "Reichweite"); txt(c2, Y3 + 26, "Ziel");
  u8g2.setFont(u8g2_font_fub25_tf);   txt(c1, Y3 + 56, fmt(d.autoRange, 0) + " km"); txt(c2, Y3 + 56, fmt(d.autoZiel, 0) + " %");
  u8g2.setFont(u8g2_font_courR14_tf); txt(c1, Y3 + 84, "Geladen"); txt(c2, Y3 + 84, "Ladeleistung");
  u8g2.setFont(u8g2_font_fub25_tf);   txt(c1, Y3 + 114, fmt(d.autoGeladen, 1) + " kWh");
  txt(c2, Y3 + 114, fmt(isnan(d.autoLadeW) ? NAN : d.autoLadeW / 1000.0f, 1) + " kW");
  // Status unter dem Auto, bis zu drei Zeilen
  u8g2.setFont(u8g2_font_courR10_tf);
  const int maxw = c1 - 20;
  String ln[3]; int n = 0; String s = d.autoText; int i = 0;
  while (i < (int)s.length() && n < 3) {
    int sp = s.indexOf(' ', i); String w = s.substring(i, sp < 0 ? s.length() : sp); i = sp < 0 ? s.length() : sp + 1;
    String t = ln[n].length() ? ln[n] + " " + w : w;
    if (tw(t) > maxw && ln[n].length()) { if (++n < 3) ln[n] = w; } else ln[n] = t;
  }
  for (int k = 0; k < 3; k++) { while (tw(ln[k]) > maxw && ln[k].length() > 3) ln[k] = ln[k].substring(0, ln[k].length() - 1); txt(14, Y3 + 90 + k * 14, ln[k]); }
}

static void drawRain(const Dash& d) {
  const int cx = 667;
  card(538, Y3, 258, DH - Y3 - 4);
  label(cx, Y3 + 24, "Regen heute");
  valUnitC(cx, Y3 + 78, fmt(d.regenHeute, 1), u8g2_font_fub42_tn, "mm", u8g2_font_fub25_tf, 8);
  note(cx, Y3 + 100, "1 Std   " + fmt(d.regen1h, 1) + " mm");
  note(cx, Y3 + 118, "gestern " + fmt(d.regenGestern, 1) + " mm");
}

static void drawDashboard(const Dash& d) {
  display.fillScreen(WHT);
  u8g2.begin(display); u8g2.setFontMode(1); u8g2.setFontDirection(0);
  u8g2.setForegroundColor(BLK); u8g2.setBackgroundColor(WHT);
  drawHeader(d);
  drawTemps(d);
  drawEnergy(d);
  drawCar(d);
  drawRain(d);
}
