#pragma once
/*
  Zeichenroutinen fuer das Energie-Dashboard (angelehnt an die ioBroker-VIS).
  Erwartet vor dem Include zwei globale Objekte:
    - display : Adafruit_GFX-kompatibel (GxEPD2_BW)
    - u8g2    : U8G2_FOR_ADAFRUIT_GFX
  und die Farben GxEPD_BLACK / GxEPD_WHITE.
*/
#include <math.h>

struct Dash {
  // Zeit (hour < 0 = unbekannt)
  int hour = -1, minute = 0, mday = 1, mon = 0, wday = 0, year = 2000;
  // Batterie
  float battSoc = NAN;
  // PV
  float pvW = NAN, pvKwh = NAN;
  // Temperaturen
  float aussen = NAN, aussenMin = NAN, aussenMax = NAN, innen = NAN, vorlauf = NAN;
  // Auto
  float autoRange = NAN, autoZiel = NAN, autoGeladen = NAN, autoSoc = NAN;
  String autoText;
  // Regen
  float regen1h = NAN, regenHeute = NAN, regenGestern = NAN;
};

static const int DW = 800, DH = 480, HEAD_H = 58;
static const char* WOCHENTAG[] = {"Sonntag","Montag","Dienstag","Mittwoch","Donnerstag","Freitag","Samstag"};
static const char* MONAT[] = {"Januar","Februar","M\xC3\xA4rz","April","Mai","Juni","Juli","August","September","Oktober","November","Dezember"};
static const uint16_t BLK = GxEPD_BLACK, WHT = GxEPD_WHITE;

// ---------- Formatierung ----------
static String fmt(float v, int dec) {
  if (isnan(v)) return "--";
  String s = String(v, (unsigned int)dec);
  s.replace('.', ',');
  return s;
}
static String fmtThousands(float v) {           // 8568 -> "8.568"
  if (isnan(v)) return "--";
  long n = lroundf(v);
  String s = String(labs(n)), o;
  int len = s.length();
  for (int i = 0; i < len; i++) { o += s[i]; int rem = len - 1 - i; if (rem > 0 && rem % 3 == 0) o += '.'; }
  return (n < 0 ? String("-") : String("")) + o;
}
// Leistung: <1000 W -> "427" "W", sonst "1,04" "kW"
static void fmtPower(float w, String& val, String& unit) {
  if (isnan(w)) { val = "--"; unit = "W"; return; }
  if (fabsf(w) >= 1000) { val = fmt(w / 1000.0f, 2); unit = "kW"; }
  else { val = String((long)lroundf(w)); unit = "W"; }
}

// ---------- Text ----------
static int tw(const String& s) { return u8g2.getUTF8Width(s.c_str()); }
static void txt(int x, int y, const String& s) { u8g2.setCursor(x, y); u8g2.print(s); }
static void txtC(int cx, int y, const String& s) { txt(cx - tw(s) / 2, y, s); }
static void txtR(int rx, int y, const String& s) { txt(rx - tw(s), y, s); }

// Wert + kleinere Einheit zusammen zentriert
static void valUnitC(int cx, int y, const String& v, const uint8_t* fv, const String& u, const uint8_t* fu) {
  u8g2.setFont(fv); int w1 = tw(v);
  u8g2.setFont(fu); int w2 = tw(u);
  int x = cx - (w1 + 6 + w2) / 2;
  u8g2.setFont(fv); txt(x, y, v);
  u8g2.setFont(fu); txt(x + w1 + 6, y, u);
}

// ---------- Primitive ----------
static void thickLine(int x0, int y0, int x1, int y1, int t, uint16_t c) {
  for (int i = -(t / 2); i <= t / 2; i++) { display.drawLine(x0 + i, y0, x1 + i, y1, c); display.drawLine(x0, y0 + i, x1, y1 + i, c); }
}
static void arrowUpDown(int x, int y, bool up, uint16_t c) {   // 9x11 Pfeil
  display.drawFastVLine(x + 4, y + 1, 10, c); display.drawFastVLine(x + 5, y + 1, 10, c);
  if (up) display.fillTriangle(x, y + 5, x + 9, y + 5, x + 4, y, c);
  else    display.fillTriangle(x, y + 6, x + 9, y + 6, x + 4, y + 11, c);
}
static void card(int x, int y, int w, int h) {
  display.drawRoundRect(x, y, w, h, 14, BLK);
  display.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 13, BLK);
}

// ---------- Icons (x,y = links oben) ----------
static void iconBolt(int x, int y, float f) {                 // ca. 34f x 64f, massiv
  #define P(a) ((int)((a) * f))
  display.fillTriangle(x + P(26), y, x + P(2), y + P(38), x + P(22), y + P(38), BLK);
  display.fillTriangle(x + P(32), y + P(24), x + P(10), y + P(64), x + P(18), y + P(24), BLK);
  display.fillRect(x + P(12), y + P(24), P(12), P(14), BLK);
  display.fillTriangle(x + P(18), y + P(24), x + P(32), y + P(24), x + P(24), y + P(38), BLK);
  #undef P
}
static void iconSunCloud(int x, int y, float f) {              // 64f x 64f
  #define P(a) ((int)((a) * f))
  int sx = x + P(44), sy = y + P(20);
  display.fillCircle(sx, sy, P(12), BLK); display.fillCircle(sx, sy, P(9), WHT); display.fillCircle(sx, sy, P(6), BLK);
  for (int a = 0; a < 8; a++) { float r = a * PI / 4;
    thickLine(sx + P(16) * cos(r), sy + P(16) * sin(r), sx + P(23) * cos(r), sy + P(23) * sin(r), f > 0.7 ? 2 : 1, BLK); }
  // Wolke: weisser Rand, schwarze Kontur, weisse Fuellung
  int cxs[3] = {20, 34, 47}, cys[3] = {46, 40, 48}, rs[3] = {11, 14, 10};
  for (int i = 0; i < 3; i++) display.fillCircle(x + P(cxs[i]), y + P(cys[i]), P(rs[i] + 3), WHT);
  display.fillRect(x + P(20), y + P(46), P(28), P(13), WHT);
  for (int i = 0; i < 3; i++) display.fillCircle(x + P(cxs[i]), y + P(cys[i]), P(rs[i]), BLK);
  display.fillRect(x + P(20), y + P(46), P(28), P(12), BLK);
  for (int i = 0; i < 3; i++) display.fillCircle(x + P(cxs[i]), y + P(cys[i]), max(1, P(rs[i]) - 3), WHT);
  display.fillRect(x + P(20), y + P(46), P(28), max(1, P(12) - 3), WHT);
  display.drawFastHLine(x + P(20), y + P(58), P(28), BLK);
  #undef P
}
static void iconHomeSmall(int x, int y) {                      // 28x28
  thickLine(x + 1, y + 13, x + 14, y + 2, 3, BLK); thickLine(x + 14, y + 2, x + 27, y + 13, 3, BLK);
  display.drawRect(x + 5, y + 13, 18, 14, BLK); display.drawRect(x + 6, y + 14, 16, 12, BLK);
  display.fillRect(x + 11, y + 18, 6, 9, BLK);
}
static void iconDrop(int x, int y) {                           // 22x28
  display.fillCircle(x + 11, y + 18, 8, BLK); display.fillTriangle(x + 11, y, x + 3, y + 15, x + 19, y + 15, BLK);
  display.fillCircle(x + 8, y + 19, 2, WHT);
}
static void iconRadiator(int x, int y) {                       // 14x12
  for (int i = 0; i < 4; i++) display.fillRect(x + i * 4, y, 2, 12, BLK);
  display.fillRect(x, y + 4, 14, 2, BLK);
}
static void iconPlug(int x, int y) {                           // 14x16
  display.fillRect(x + 3, y, 2, 4, BLK); display.fillRect(x + 9, y, 2, 4, BLK);
  display.drawRoundRect(x + 1, y + 4, 12, 7, 3, BLK); display.drawFastVLine(x + 7, y + 11, 5, BLK);
}

// Liegende Batterie mit Fuellstand; text (optional) wird mittig eingeblendet
static void batteryH(int x, int y, int w, int h, float soc, const String& text) {
  float pct = isnan(soc) ? 0 : constrain(soc, 0, 100);
  display.drawRoundRect(x, y, w, h, 8, BLK); display.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 7, BLK);
  display.fillRect(x + w, y + h / 2 - 9, 5, 18, BLK);
  int fw = (int)((w - 10) * pct / 100.0f);
  if (fw > 0) display.fillRoundRect(x + 5, y + 5, fw, h - 10, 3, BLK);
  if (text.length()) {
    bool onFill = pct >= 55;                     // Text weiss auf schwarzer Fuellung
    u8g2.setForegroundColor(onFill ? WHT : BLK); u8g2.setBackgroundColor(onFill ? BLK : WHT);
    txtC(x + w / 2, y + h / 2 + 6, text);
    u8g2.setForegroundColor(BLK); u8g2.setBackgroundColor(WHT);
  }
}

// ---------- grosse Temperatur: "10" gross, ",1" klein, Grad-Ring ----------
static void bigTemp(float t, int x, int base, int maxW) {
  if (isnan(t)) { u8g2.setFont(u8g2_font_logisoso62_tn); txt(x, base, "--"); return; }
  bool neg = t < 0; float a = fabsf(t);
  int ip = (int)a, dp = (int)lroundf((a - ip) * 10); if (dp == 10) { ip++; dp = 0; }
  String is = (neg ? String("-") : String("")) + String(ip), ds = String(dp);
  const uint8_t* big[3]   = {u8g2_font_logisoso92_tn, u8g2_font_logisoso78_tn, u8g2_font_logisoso62_tn};
  const uint8_t* small[3] = {u8g2_font_logisoso46_tn, u8g2_font_logisoso38_tn, u8g2_font_logisoso30_tn};
  int k = 0, wi = 0, wd = 0;
  for (; k < 3; k++) {
    u8g2.setFont(big[k]); wi = tw(is); u8g2.setFont(small[k]); wd = tw(ds);
    if (wi + 10 + wd + 14 <= maxW) break;
  }
  if (k == 3) k = 2;
  u8g2.setFont(big[k]); int top = base - u8g2.getFontAscent();
  txt(x, base, is);
  int cx = x + wi + 5;
  display.fillRect(cx, base - 6, 5, 6, BLK); display.drawLine(cx + 4, base, cx + 1, base + 7, BLK); display.drawLine(cx + 5, base, cx + 2, base + 7, BLK);  // Komma
  u8g2.setFont(small[k]); txt(cx + 10, base, ds);
  int rx = cx + 10 + wd + 9;
  display.fillCircle(rx, top + 10, 7, BLK); display.fillCircle(rx, top + 10, 4, WHT);                                                         // Grad
}

// ---------- Teilbereiche ----------
static void drawHeader(const Dash& d) {
  display.fillRect(0, 0, DW, HEAD_H, BLK);
  u8g2.setForegroundColor(WHT); u8g2.setBackgroundColor(BLK);
  if (d.hour >= 0) {
    char buf[8]; snprintf(buf, sizeof(buf), "%02d:%02d", d.hour, d.minute);
    u8g2.setFont(u8g2_font_logisoso38_tn); txt(18, 47, buf);
    u8g2.setFont(u8g2_font_helvB18_tf);
    String date = String(WOCHENTAG[d.wday % 7]) + ", " + d.mday + ". " + MONAT[d.mon % 12] + " " + d.year;
    txtR(DW - 18, 40, date);
  } else {
    u8g2.setFont(u8g2_font_helvB18_tf); txt(18, 40, "--:--");
  }
  u8g2.setForegroundColor(BLK); u8g2.setBackgroundColor(WHT);
}

static void drawEnergyCard(const Dash& d) {
  const int y0 = HEAD_H + 8, h = 190;                 // Karte 66..256
  card(4, y0, DW - 8, h);
  display.drawFastVLine(271, y0 + 16, h - 32, BLK);   // Spaltentrenner
  display.drawFastVLine(529, y0 + 16, h - 32, BLK);
  String v, u;
  const int cx1 = 137, cx2 = 400, cx3 = 663;
  const int iconY = y0 + 14, labelY = y0 + 100, valY = y0 + 170;

  // ---- Akku ----
  batteryH(cx1 - 55, iconY + 4, 110, 52, d.battSoc, "");
  u8g2.setFont(u8g2_font_helvB14_tf); txtC(cx1, labelY, "AKKU");
  valUnitC(cx1, valY, fmt(d.battSoc, 0), u8g2_font_logisoso62_tn, "%", u8g2_font_helvB24_tf);

  // ---- PV aktuell ----
  iconSunCloud(cx2 - 32, iconY - 2, 1.0f);
  u8g2.setFont(u8g2_font_helvB14_tf); txtC(cx2, labelY, "PV-LEISTUNG");
  fmtPower(d.pvW, v, u);
  valUnitC(cx2, valY, v, u8g2_font_logisoso62_tn, u, u8g2_font_helvB24_tf);

  // ---- PV Tagesertrag ----
  iconBolt(cx3 - 15, iconY, 0.85f);
  u8g2.setFont(u8g2_font_helvB14_tf); txtC(cx3, labelY, "ERTRAG HEUTE");
  valUnitC(cx3, valY, fmt(d.pvKwh, 1), u8g2_font_logisoso62_tn, "kWh", u8g2_font_helvB24_tf);
}

static void drawTempCard(int x, int y, int w, int h, bool aussen, const Dash& d) {
  card(x, y, w, h);
  if (aussen) iconSunCloud(x + 10, y + 8, 0.5f); else iconHomeSmall(x + 12, y + 10);
  u8g2.setFont(u8g2_font_helvB18_tf); txt(x + 50, y + 32, aussen ? "AUSSEN" : "INNEN");
  bigTemp(aussen ? d.aussen : d.innen, x + 12, y + 154, w - 22);
  display.drawFastHLine(x + 12, y + h - 42, w - 24, BLK);
  if (aussen) {
    u8g2.setFont(u8g2_font_helvB12_tf);
    String mx = fmt(d.aussenMax, 0) + "\xC2\xB0", mn = fmt(d.aussenMin, 0) + "\xC2\xB0";
    int rx = x + w - 12;
    txtR(rx, y + h - 14, mx); arrowUpDown(rx - tw(mx) - 14, y + h - 25, true, BLK);
    int rx2 = rx - tw(mx) - 22;
    txtR(rx2, y + h - 14, mn); arrowUpDown(rx2 - tw(mn) - 14, y + h - 25, false, BLK);
  } else {
    iconRadiator(x + 12, y + h - 26);
    u8g2.setFont(u8g2_font_helvB12_tf); txt(x + 32, y + h - 14, "Vorlauf " + fmt(d.vorlauf, 1) + " \xC2\xB0" "C");
  }
}

static void drawCarCard(int x, int y, int w, int h, const Dash& d) {
  card(x, y, w, h);
  u8g2.setFont(u8g2_font_helvB14_tf); txt(x + 14, y + 28, "Audi Q4 e-tron");
  // Batteriesymbol mit Prozent
  u8g2.setFont(u8g2_font_helvB14_tf);
  batteryH(x + 12, y + 64, 76, 46, d.autoSoc, fmt(d.autoSoc, 0) + "%");
  // Kennzahlen
  int lx = x + 104, rx = x + w - 10;
  u8g2.setFont(u8g2_font_helvR08_tf); txt(lx, y + 62, "REICHWEITE"); txt(lx, y + 88, "ZIEL"); txt(lx, y + 114, "GELADEN");
  u8g2.setFont(u8g2_font_helvB12_tf);
  txtR(rx, y + 78, fmt(d.autoRange, 0) + " km"); txtR(rx, y + 104, fmt(d.autoZiel, 0) + " %"); txtR(rx, y + 130, fmt(d.autoGeladen, 1) + " kWh");
  // Statuszeile (umbrechen)
  int cy2 = y + h - 62;
  display.drawRoundRect(x + 10, cy2, w - 20, 52, 8, BLK);
  iconPlug(x + 18, cy2 + 18);
  u8g2.setFont(u8g2_font_helvR10_tf);
  String s = d.autoText, line1, line2; int maxw = w - 62;
  int i = 0; bool full = false;
  while (i < (int)s.length()) {
    int sp = s.indexOf(' ', i); String word = s.substring(i, sp < 0 ? s.length() : sp); i = sp < 0 ? s.length() : sp + 1;
    String& cur = full ? line2 : line1; String t = cur.length() ? cur + " " + word : word;
    if (tw(t) > maxw && !full) { full = true; line2 = word; } else cur = t;
  }
  txt(x + 38, cy2 + (line2.length() ? 21 : 30), line1); if (line2.length()) txt(x + 38, cy2 + 38, line2);
}

static void drawRainCard(int x, int y, int w, int h, const Dash& d) {
  card(x, y, w, h);
  iconDrop(x + 12, y + 10);
  u8g2.setFont(u8g2_font_helvB18_tf); txt(x + 42, y + 32, "Regen");
  const char* lab[3] = {"1 STD.", "HEUTE", "GESTERN"};
  float val[3] = {d.regen1h, d.regenHeute, d.regenGestern};
  for (int i = 0; i < 3; i++) {
    int by = y + 50 + i * 55;
    display.drawRoundRect(x + 10, by, w - 20, 48, 8, BLK);
    u8g2.setFont(u8g2_font_helvR10_tf); txt(x + 18, by + 16, lab[i]);
    u8g2.setFont(u8g2_font_helvB18_tf); String v = fmt(val[i], 1); txt(x + 18, by + 40, v);
    int vw = tw(v); u8g2.setFont(u8g2_font_helvR12_tf); txt(x + 18 + vw + 5, by + 40, "mm");
  }
}

static void drawDashboard(const Dash& d) {
  display.fillScreen(WHT);
  u8g2.begin(display); u8g2.setFontMode(1); u8g2.setFontDirection(0);
  u8g2.setForegroundColor(BLK); u8g2.setBackgroundColor(WHT);
  drawHeader(d);
  drawEnergyCard(d);
  const int y = 264, h = 212;
  drawTempCard(4,   y, 193, h, true,  d);
  drawTempCard(203, y, 193, h, false, d);
  drawCarCard (402, y, 236, h, d);
  drawRainCard(644, y, 152, h, d);
}
