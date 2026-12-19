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
  // Netz
  float netzW = NAN, einspKwh = NAN, bezugKwh = NAN, spitzeW = NAN;
  // Batterie
  float battW = NAN, battInKwh = NAN, battOutKwh = NAN, battSoc = NAN;
  // Haus
  float hausW = NAN, hausKwh = NAN;
  // PV
  float pvW = NAN, pv1W = NAN, pv2W = NAN, pv1Kwh = NAN, pv2Kwh = NAN, pvKwh = NAN;
  // Temperaturen
  float aussen = NAN, aussenMin = NAN, aussenMax = NAN, innen = NAN, vorlauf = NAN;
  String wetter;
  // Auto
  float autoRange = NAN, autoZiel = NAN, autoGeladen = NAN, autoSoc = NAN;
  String autoText;
  // Regen
  float regen1h = NAN, regenHeute = NAN, regenGestern = NAN;
};

static const int DW = 800, DH = 480;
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
// Pfeilkette >>>> bzw. <<<<  (aktiv = dick, sonst duenn)
static void chevrons(int x0, int x1, int y, bool right, int n, bool active) {
  int step = (x1 - x0) / n;
  for (int i = 0; i < n; i++) {
    int cx = x0 + step / 2 + i * step;
    int a = right ? cx - 5 : cx + 5, b = right ? cx + 5 : cx - 5;
    if (active) { thickLine(a, y - 11, b, y, 3, BLK); thickLine(b, y, a, y + 11, 3, BLK); }
    else        { display.drawLine(a, y - 11, b, y, BLK); display.drawLine(b, y, a, y + 11, BLK); }
  }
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
static void iconHouse(int x, int y) {                          // 64x64
  display.fillRect(x + 46, y + 4, 8, 16, BLK);                 // Schornstein
  display.fillRect(x + 10, y + 30, 44, 32, WHT);
  display.drawRect(x + 10, y + 30, 44, 32, BLK); display.drawRect(x + 11, y + 31, 42, 30, BLK);
  display.fillRect(x + 18, y + 40, 11, 22, BLK);                // Tuer
  display.drawRect(x + 35, y + 38, 14, 14, BLK); display.drawRect(x + 36, y + 39, 12, 12, BLK);
  display.drawFastVLine(x + 42, y + 39, 12, BLK); display.drawFastHLine(x + 36, y + 45, 12, BLK);
  thickLine(x + 2, y + 32, x + 32, y + 6, 5, BLK); thickLine(x + 32, y + 6, x + 62, y + 32, 5, BLK);   // Dach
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
static void iconBattery(int x, int y, float soc) {            // 28x54
  display.fillRect(x + 8, y, 12, 5, BLK);
  display.drawRoundRect(x, y + 4, 28, 50, 5, BLK); display.drawRoundRect(x + 1, y + 5, 26, 48, 4, BLK);
  if (!isnan(soc)) {
    int h = (int)(42 * constrain(soc, 0, 100) / 100.0f); if (h < 3) h = 3;
    display.fillRoundRect(x + 5, y + 8 + (42 - h) + 1, 18, h, 2, BLK);
  }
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
static void drawEnergyCard(const Dash& d) {
  card(3, 3, DW - 6, 232);
  String v, u;

  // ---- Netz ----
  iconBolt(66, 12, 0.85f);
  u8g2.setFont(u8g2_font_helvB14_tf); txtC(85, 92, "NETZ");
  u8g2.setFont(u8g2_font_helvR12_tf);
  arrowUpDown(14, 106, true, BLK);  txt(28, 116, fmt(d.einspKwh, 1) + " kWh eingespeist");
  arrowUpDown(14, 128, false, BLK); txt(28, 138, fmt(d.bezugKwh, 1) + " kWh gekauft");
  txt(14, 166, "Spitze " + fmtThousands(d.spitzeW) + " W");

  // ---- Netz <-> Haus (mit Batterie darunter) ----
  bool netzFluss = !isnan(d.netzW) && fabsf(d.netzW) >= 30;
  chevrons(172, 330, 36, d.netzW >= 0, 7, netzFluss);
  fmtPower(fabsf(isnan(d.netzW) ? 0 : d.netzW), v, u);
  valUnitC(250, 86, v, u8g2_font_logisoso30_tn, u, u8g2_font_helvR14_tf);
  u8g2.setFont(u8g2_font_helvB12_tf);
  txtC(250, 106, !netzFluss ? "KEIN FLUSS" : (d.netzW > 0 ? "BEZUG" : "EINSPEISUNG"));

  // Batterie
  fmtPower(fabsf(isnan(d.battW) ? 0 : d.battW), v, u);
  u8g2.setFont(u8g2_font_logisoso24_tn); txt(172, 144, v);
  int bw = tw(v); u8g2.setFont(u8g2_font_helvR14_tf); txt(172 + bw + 4, 144, u);
  u8g2.setFont(u8g2_font_helvR12_tf);
  arrowUpDown(172, 156, true, BLK);  txt(186, 166, fmt(d.battInKwh, 2) + " kWh");
  arrowUpDown(172, 176, false, BLK); txt(186, 186, fmt(d.battOutKwh, 2) + " kWh");
  iconBattery(268, 120, d.battSoc);
  u8g2.setFont(u8g2_font_helvB14_tf); txtC(282, 196, fmt(d.battSoc, 0) + " %");
  // Batterie -> Haus (diagonal)
  for (int i = 0; i < 3; i++) { int px = 306 + i * 10, py = 150 - i * 10; thickLine(px, py + 6, px + 6, py, 2, BLK); thickLine(px, py + 6, px + 6, py + 10, 2, BLK); }

  // ---- Haus ----
  iconHouse(373, 8);
  fmtPower(d.hausW, v, u);
  valUnitC(405, 126, v, u8g2_font_logisoso42_tn, u, u8g2_font_helvR18_tf);
  u8g2.setFont(u8g2_font_helvR14_tf); txtC(405, 152, fmt(d.hausKwh, 1) + " kWh heute");

  // ---- PV -> Haus ----
  chevrons(478, 628, 36, false, 6, !isnan(d.pvW) && d.pvW >= 30);
  fmtPower(d.pvW, v, u);
  valUnitC(553, 86, v, u8g2_font_logisoso30_tn, u, u8g2_font_helvR14_tf);
  u8g2.setFont(u8g2_font_helvB10_tf);
  txtC(553, 106, "PV1 " + fmt(d.pv1W, 0) + " W \xC2\xB7 PV2 " + fmt(d.pv2W, 0) + " W");

  // ---- Photovoltaik ----
  iconSunCloud(683, 6, 1.0f);
  u8g2.setFont(u8g2_font_helvB12_tf); txtC(713, 92, "PHOTOVOLTAIK");
  u8g2.setFont(u8g2_font_helvR14_tf);
  txt(642, 120, "PV 1"); txtR(786, 120, fmt(d.pv1Kwh, 1) + " kWh");
  txt(642, 144, "PV 2"); txtR(786, 144, fmt(d.pv2Kwh, 1) + " kWh");
  u8g2.setFont(u8g2_font_helvB14_tf);
  txt(642, 172, "Gesamt"); txtR(786, 172, fmt(d.pvKwh, 1) + " kWh");
}

static void drawTempCard(int x, int y, int w, int h, bool aussen, const Dash& d) {
  card(x, y, w, h);
  if (aussen) iconSunCloud(x + 10, y + 8, 0.5f); else iconHomeSmall(x + 12, y + 10);
  u8g2.setFont(u8g2_font_helvB18_tf); txt(x + 50, y + 32, aussen ? "AUSSEN" : "INNEN");
  bigTemp(aussen ? d.aussen : d.innen, x + 12, y + 160, w - 22);
  display.drawFastHLine(x + 12, y + h - 42, w - 24, BLK);
  if (aussen) {
    u8g2.setFont(u8g2_font_helvR12_tf); txt(x + 12, y + h - 14, d.wetter);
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
  // Ring
  int cx = x + 46, cy = y + 88;
  display.drawCircle(cx, cy, 32, BLK); display.drawCircle(cx, cy, 25, BLK);
  float pct = isnan(d.autoSoc) ? 0 : constrain(d.autoSoc, 0, 100);
  for (float a = -90; a < -90 + 360.0f * pct / 100.0f; a += 1.5f) {
    float r = a * PI / 180.0f; display.fillCircle(cx + 28.5f * cos(r), cy + 28.5f * sin(r), 3, BLK);
  }
  u8g2.setFont(u8g2_font_helvB12_tf); txtC(cx, cy + 5, fmt(d.autoSoc, 0) + "%");
  // Kennzahlen
  int lx = x + 90, rx = x + w - 10;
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
  drawEnergyCard(d);
  const int y = 241, h = 236;
  drawTempCard(3,   y, 194, h, true,  d);
  drawTempCard(203, y, 194, h, false, d);
  drawCarCard (403, y, 235, h, d);
  drawRainCard(644, y, 153, h, d);
}
