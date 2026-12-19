#pragma once
/*
  Zeichenroutinen fuer das Dashboard (7,5", 800x480, S/W).
  Layout kombiniert aus ioBroker-VIS und dem 4,26"-Display:
    - Kopfzeile : Datum + Uhrzeit | Regen | Aussen (gross) | Innen (gross)
    - Energie   : PV-Leistung | Ertrag heute | Akku
    - unten     : PV-Ertrag der letzten 7 Tage (Balken) | Auto mit Batteriesymbol
  Erwartet vor dem Include zwei globale Objekte:
    - display : Adafruit_GFX-kompatibel (GxEPD2_BW)
    - u8g2    : U8G2_FOR_ADAFRUIT_GFX
  und die Farben GxEPD_BLACK / GxEPD_WHITE.
*/
#include <math.h>

struct Dash {
  // Zeit (hour < 0 = unbekannt)
  int hour = -1, minute = 0, mday = 1, mon = 0, wday = 0, year = 2000;
  // Energie
  float battSoc = NAN, pvW = NAN, pvKwh = NAN;
  float pvHist[6] = {NAN, NAN, NAN, NAN, NAN, NAN};   // PV-Ertrag vor 6..1 Tagen (kWh), aeltester zuerst
  // Temperaturen
  float aussen = NAN, innen = NAN;
  // Auto
  float autoSoc = NAN, autoRange = NAN, autoLadeW = NAN, autoGeladen = NAN;
  String autoText;
  // Regen
  float regen1h = NAN, regenHeute = NAN, regenGestern = NAN;
};

static const int DW = 800, DH = 480;
static const int HEAD_H = 116;                 // Kopfzeile 0..115, darunter dicke Linie
static const char* WT_KURZ[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};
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

// ---------- Icons (Linienstil wie 4,26") ----------
static void iconPanel(int cx, int y) {                       // Solarmodul ~76x62
  int t = y, b = y + 30;                                     // Oberkante / Unterkante Modul
  int xl0 = cx - 28, xr0 = cx + 28, xl1 = cx - 38, xr1 = cx + 38;
  thickLine(xl0, t, xr0, t, 3, BLK); thickLine(xl1, b, xr1, b, 3, BLK);
  thickLine(xl0, t, xl1, b, 3, BLK); thickLine(xr0, t, xr1, b, 3, BLK);
  for (int i = 1; i < 4; i++) {                              // senkrechte Zellteilung
    int xt = xl0 + (xr0 - xl0) * i / 4, xb = xl1 + (xr1 - xl1) * i / 4;
    thickLine(xt, t, xb, b, 2, BLK);
  }
  int xm0 = cx - 33, xm1 = cx + 33; thickLine(xm0, t + 15, xm1, t + 15, 2, BLK);   // waagrechte Teilung
  display.fillRect(cx - 2, b, 5, 22, BLK);                    // Staender
  display.fillRect(cx - 18, b + 21, 37, 4, BLK);
}
static void iconSun(int cx, int cy) {                         // Sonne ~64x64
  display.fillCircle(cx, cy, 14, BLK); display.fillCircle(cx, cy, 11, WHT);
  for (int a = 0; a < 8; a++) { float r = a * PI / 4;
    thickLine(cx + 20 * cos(r), cy + 20 * sin(r), cx + 29 * cos(r), cy + 29 * sin(r), 3, BLK); }
}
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
static void iconCar(int x, int y) {                           // Auto ~96x46 + Stecker
  display.drawRoundRect(x, y + 16, 86, 22, 9, BLK); display.drawRoundRect(x + 1, y + 17, 84, 20, 8, BLK);
  thickLine(x + 16, y + 17, x + 26, y + 2, 2, BLK); thickLine(x + 26, y + 2, x + 58, y + 2, 2, BLK);
  thickLine(x + 58, y + 2, x + 70, y + 17, 2, BLK);
  for (int i = 0; i < 2; i++) { int wx = x + (i ? 66 : 20);
    display.fillCircle(wx, y + 38, 9, WHT); display.drawCircle(wx, y + 38, 9, BLK); display.drawCircle(wx, y + 38, 8, BLK); }
  // Ladekabel + Stecker
  display.drawLine(x + 86, y + 26, x + 96, y + 20, BLK);
  display.fillRoundRect(x + 93, y + 6, 8, 14, 2, BLK); display.fillRect(x + 96, y, 2, 6, BLK);
}

// ---------- Kopfzeile ----------
static void bigTempHead(int x, int base, float t) {          // "25,6°C" in Inconsolata Bold
  String s = fmtTemp(t);
  // "-12,5" passt nicht in 49 px -> automatisch kleiner
  const uint8_t* fn[3] = {u8g2_font_inb49_mn, u8g2_font_inb42_mn, u8g2_font_inb38_mn};
  const uint8_t* fc[3] = {u8g2_font_inb42_mf, u8g2_font_inb38_mf, u8g2_font_inb33_mf};
  int k = 0;
  for (; k < 2; k++) { u8g2.setFont(fn[k]); int w = tw(s); u8g2.setFont(fc[k]); if (w + 22 + tw("C") <= 196) break; }
  u8g2.setFont(fn[k]); txt(x, base, s); int w = tw(s); int asc = u8g2.getFontAscent();
  degree(x + w + 10, base - asc + 8, 7, 3);
  u8g2.setFont(fc[k]); txt(x + w + 20, base, "C");
}

static void drawHeader(const Dash& d) {
  // Spalten: Zeit 0..196 | Regen 196..376 | Aussen 376..588 | Innen 588..800
  const int x1 = 196, x2 = 376, x3 = 588;
  for (int x : {x1, x2, x3}) display.fillRect(x, 16, 2, HEAD_H - 30, BLK);
  display.fillRect(0, HEAD_H, DW, 4, BLK);

  // Datum + Uhrzeit
  u8g2.setFont(u8g2_font_profont17_mf);
  if (d.hour >= 0) {
    char date[24]; snprintf(date, sizeof(date), "%s \xC2\xB7 %02d.%02d.%04d", WT_KURZ[d.wday % 7], d.mday, d.mon + 1, d.year);
    txtC(x1 / 2, 30, date);
    char buf[8]; snprintf(buf, sizeof(buf), "%02d:%02d", d.hour, d.minute);
    u8g2.setFont(u8g2_font_inb42_mn); txtC(x1 / 2, 100, buf);
  } else {
    txtC(x1 / 2, 30, "--.--.----"); u8g2.setFont(u8g2_font_inb42_mn); txtC(x1 / 2, 100, "--:--");
  }

  // Regen
  u8g2.setFont(u8g2_font_helvB10_tf); spaced(x1 + 16, 30, "REGEN", 3);
  u8g2.setFont(u8g2_font_profont17_mf);
  const char* lab[3] = {"heute  ", "1 Std. ", "gestern"};
  float val[3] = {d.regenHeute, d.regen1h, d.regenGestern};
  for (int i = 0; i < 3; i++) txt(x1 + 16, 56 + i * 21, String(lab[i]) + " " + fmt(val[i], 1) + " mm");

  // Aussen / Innen
  u8g2.setFont(u8g2_font_helvB10_tf); spaced(x2 + 16, 30, "AUSSEN", 3); spaced(x3 + 16, 30, "INNEN", 3);
  bigTempHead(x2 + 14, 100, d.aussen);
  bigTempHead(x3 + 14, 100, d.innen);
}

// ---------- Energiezeile ----------
static void drawEnergy(const Dash& d) {
  const int cx[3] = {133, 400, 667};
  const int iconY = HEAD_H + 18, valY = HEAD_H + 140, labY = HEAD_H + 166;
  display.fillRect(266, HEAD_H + 24, 2, 140, BLK);
  display.fillRect(533, HEAD_H + 24, 2, 140, BLK);
  // PV-Leistung
  iconPanel(cx[0], iconY + 6);
  valUnitC(cx[0], valY, fmtThousands(d.pvW), u8g2_font_inb42_mn, "W", u8g2_font_inb38_mf, 14);
  u8g2.setFont(u8g2_font_helvR12_tf); spacedC(cx[0], labY, "PV-LEISTUNG", 2);
  // Ertrag heute
  iconSun(cx[1], iconY + 30);
  valUnitC(cx[1], valY, fmt(d.pvKwh, 1), u8g2_font_inb42_mn, "kWh", u8g2_font_inb38_mf, 14);
  u8g2.setFont(u8g2_font_helvR12_tf); spacedC(cx[1], labY, "PV-ERTRAG HEUTE", 2);
  // Akku
  batteryH(cx[2] - 40, iconY + 12, 74, 40, d.battSoc, "", 7);
  valUnitC(cx[2], valY, fmt(d.battSoc, 0), u8g2_font_inb42_mn, "%", u8g2_font_inb38_mf, 14);
  u8g2.setFont(u8g2_font_helvR12_tf); spacedC(cx[2], labY, "SPEICHER (AKKU)", 2);

  dottedH(14, DW - 14, HEAD_H + 184, 7);
}

// ---------- PV-Ertrag 7 Tage ----------
static void drawPvWeek(const Dash& d) {
  const int x0 = 14, x1 = 520, top = HEAD_H + 196;            // Bereich 312..480
  u8g2.setFont(u8g2_font_helvB10_tf); spaced(x0, top + 16, "PV-ERTRAG \xC2\xB7 LETZTE 7 TAGE", 2);
  float v[7]; for (int i = 0; i < 6; i++) v[i] = d.pvHist[i]; v[6] = d.pvKwh;
  float vmax = 0; for (int i = 0; i < 7; i++) if (!isnan(v[i]) && v[i] > vmax) vmax = v[i];
  if (vmax <= 0) vmax = 1;
  const int baseY = DH - 26, barTop = top + 50, n = 7, gap = 10;
  int bw = (x1 - x0 - gap * (n - 1)) / n;
  for (int i = 0; i < n; i++) {
    int bx = x0 + i * (bw + gap);
    int bh = isnan(v[i]) ? 0 : (int)((baseY - barTop) * v[i] / vmax);
    if (bh < 2 && !isnan(v[i]) && v[i] > 0) bh = 2;
    bool today = (i == n - 1);
    if (today) {                                              // heute: schraffiert mit Rahmen
      display.drawRect(bx, baseY - bh, bw, bh, BLK); display.drawRect(bx + 1, baseY - bh + 1, bw - 2, bh - 2, BLK);
      for (int k = -bh; k < bw; k += 6) display.drawLine(bx + max(0, k), baseY - bh + max(0, -k), bx + min(bw - 1, k + bh), baseY - bh + min(bh - 1, bw - 1 - k), BLK);
    } else if (bh > 0) display.fillRect(bx, baseY - bh, bw, bh, BLK);
    u8g2.setFont(u8g2_font_profont17_mf); txtC(bx + bw / 2, baseY - bh - 6, fmt(v[i], 1));
    int wd = ((d.wday - (n - 1 - i)) % 7 + 7) % 7;
    u8g2.setFont(today ? u8g2_font_helvB12_tf : u8g2_font_helvR12_tf); txtC(bx + bw / 2, DH - 6, WT_KURZ[wd]);
    if (today) display.fillRect(bx + bw / 2 - 10, DH - 3, 20, 2, BLK);
  }
  display.fillRect(x0, baseY, x1 - x0, 2, BLK);
}

// ---------- Auto ----------
static void drawCar(const Dash& d) {
  const int x0 = 548, x1 = DW, cx = (x0 + x1) / 2, top = HEAD_H + 196;
  dottedV(533, top, DH - 8, 7);
  u8g2.setFont(u8g2_font_helvR12_tf);
  String st = d.autoText.length() ? d.autoText : String("Audi Q4 e-tron");
  while (tw(st) > x1 - x0 - 10 && st.length() > 3) st = st.substring(0, st.length() - 1);
  txtC(cx, top + 16, st);
  // Auto + Batterie mit Prozent
  iconCar(x0 + 6, top + 34);
  u8g2.setFont(u8g2_font_helvB18_tf);
  batteryH(x0 + 118, top + 32, 118, 52, d.autoSoc, fmt(d.autoSoc, 0) + "%", 8);
  // Kennzahlen
  u8g2.setFont(u8g2_font_inr16_mf);
  String l[3] = {fmt(d.autoRange, 0) + " km Reichweite",
                 "Ladeleistung " + fmtThousands(d.autoLadeW) + " W",
                 fmt(d.autoGeladen, 1) + " kWh geladen"};
  for (int i = 0; i < 3; i++) txtC(cx, top + 112 + i * 24, l[i]);
}

static void drawDashboard(const Dash& d) {
  display.fillScreen(WHT);
  u8g2.begin(display); u8g2.setFontMode(1); u8g2.setFontDirection(0);
  u8g2.setForegroundColor(BLK); u8g2.setBackgroundColor(WHT);
  drawHeader(d);
  drawEnergy(d);
  drawPvWeek(d);
  drawCar(d);
}
