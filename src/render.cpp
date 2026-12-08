#include "render.h"

#include <Fonts/AtkinsonHyperlegibleNext_Bold23pt7b.h>
#include <Fonts/AtkinsonHyperlegibleNext_Bold35pt7b.h>
#include <Fonts/AtkinsonHyperlegibleNext_Bold46pt7b.h>
#include <Fonts/AtkinsonHyperlegibleNext_Bold34pt7b.h>
#include <Fonts/AtkinsonHyperlegibleNext_Bold40pt7b.h>
#include <Fonts/AtkinsonHyperlegibleNext_Bold43pt7b.h>
#include <Fonts/AtkinsonHyperlegibleNext_Regular10pt7b.h>
#include <Fonts/AtkinsonHyperlegibleNext_Regular23pt7b.h>
#include <Fonts/AtkinsonHyperlegibleNext_Regular30pt7b.h>

#include "config.h"
#include "qrcodegen.h"

namespace render {
namespace {

// The two date lines in each language: English, Danish, Spanish, Tagalog, Czech.
// Text is UTF-8; the date fonts hold U+0020-U+017F (Latin-1 and Latin
// Extended-A, for Czech).
enum DateOrder { MONTH_DAY_YEAR, DAY_DOT_MONTH_YEAR, DAY_DE_MONTH_DE_YEAR };
struct Language {
  const char *today; // before the weekday, with its space
  const char *after; // after the weekday
  const char *weekdays[7];
  const char *months[12];
  DateOrder order;
};
const Language LANGUAGES[] = {
    {"Today is ", ",",
     {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday",
      "Saturday"},
     {"January", "February", "March", "April", "May", "June", "July",
      "August", "September", "October", "November", "December"},
     MONTH_DAY_YEAR},
    {"I dag er ", ",",
     {"s\u00f8ndag", "mandag", "tirsdag", "onsdag", "torsdag", "fredag",
      "l\u00f8rdag"},
     {"januar", "februar", "marts", "april", "maj", "juni", "juli", "august",
      "september", "oktober", "november", "december"},
     DAY_DOT_MONTH_YEAR},
    {"Hoy es ", ",",
     {"domingo", "lunes", "martes", "mi\u00e9rcoles", "jueves", "viernes",
      "s\u00e1bado"},
     {"enero", "febrero", "marzo", "abril", "mayo", "junio", "julio",
      "agosto", "septiembre", "octubre", "noviembre", "diciembre"},
     DAY_DE_MONTH_DE_YEAR},
    {"", " ngayon,", // "Miyerkules ngayon,", shorter than "Ngayon ay Miyerkules,"
     {"Linggo", "Lunes", "Martes", "Miyerkules", "Huwebes", "Biyernes",
      "Sabado"},
     {"Enero", "Pebrero", "Marso", "Abril", "Mayo", "Hunyo", "Hulyo",
      "Agosto", "Setyembre", "Oktubre", "Nobyembre", "Disyembre"},
     MONTH_DAY_YEAR},
    {"Dnes je ", ",",
     {"ned\u011ble", "pond\u011bl\u00ed", "\u00fater\u00fd", "st\u0159eda",
      "\u010dtvrtek", "p\u00e1tek", "sobota"},
     {"ledna", "\u00fanora", "b\u0159ezna", "dubna", "kv\u011btna",
      "\u010dervna", "\u010dervence", "srpna", "z\u00e1\u0159\u00ed",
      "\u0159\u00edjna", "listopadu", "prosince"},
     DAY_DOT_MONTH_YEAR},
};

const Language &languageFor(int index) {
  return LANGUAGES[index >= 0 && index < 5 ? index : 0];
}

void formatDate(const Language &lang, const struct tm &t, char *out,
                size_t outSize) {
  const char *month = lang.months[t.tm_mon];
  int day = t.tm_mday, year = t.tm_year + 1900;
  switch (lang.order) {
  case DAY_DOT_MONTH_YEAR:
    snprintf(out, outSize, "%d. %s %d", day, month, year);
    break;
  case DAY_DE_MONTH_DE_YEAR:
    snprintf(out, outSize, "%d de %s de %d", day, month, year);
    break;
  default:
    snprintf(out, outSize, "%s %d, %d", month, day, year);
  }
}

void escapeForWifiQr(const char *in, char *out, size_t outSize) {
  size_t o = 0;
  for (const char *p = in; *p && o + 2 < outSize; p++) {
    if (*p == ';' || *p == ',' || *p == ':' || *p == '\\' || *p == '"')
      out[o++] = '\\';
    out[o++] = *p;
  }
  out[o] = '\0';
}

// Draws a QR code for `text`, its top edge at `topY` and horizontally
// centered on `centerX`. Fixed at QR version 6 (41x41 modules, ECC
// level LOW) -- comfortably covers the longest WIFI: string this
// project generates (fixed SSID + up to a 32-char custom password; both
// verified against the real encoder, not just assumed to fit -- see the
// commit/PR that added this), and a fixed version keeps both buffers a
// compile-time constant size.
// With minVersion below 6 the smallest version that fits is used, and the
// size in pixels is returned (0 if the text doesn't fit).
int drawQRCode(TFT_eSPI &gfx, const char *text, int centerX, int topY,
               int moduleSize, int minVersion = 6,
               qrcodegen_Ecc ecc = qrcodegen_Ecc_LOW) {
  constexpr int QR_VERSION = 6;
  constexpr size_t QR_BUF_LEN = qrcodegen_BUFFER_LEN_FOR_VERSION(QR_VERSION);
  uint8_t tempBuffer[QR_BUF_LEN];
  uint8_t qrcode[QR_BUF_LEN];
  bool ok = qrcodegen_encodeText(text, tempBuffer, qrcode,
                                  ecc, minVersion, QR_VERSION,
                                  qrcodegen_Mask_AUTO, false);
  if (!ok) {
    gfx.setFreeFont(&AtkinsonHyperlegibleNext_Regular23pt7b);
    gfx.setTextDatum(TC_DATUM);
    gfx.drawString("(QR code too long to generate)", centerX, topY);
    return 0;
  }
  int size = qrcodegen_getSize(qrcode);
  int originX = centerX - (size * moduleSize) / 2;
  for (int qy = 0; qy < size; qy++) {
    for (int qx = 0; qx < size; qx++) {
      if (qrcodegen_getModule(qrcode, qx, qy)) {
        gfx.fillRect(originX + qx * moduleSize, topY + qy * moduleSize,
                     moduleSize, moduleSize, TFT_BLACK);
      }
    }
  }
  return size * moduleSize;
}

void centered(TFT_eSPI &gfx, const GFXfont *font, const char *text, int y,
              int x = WIDTH / 2) {
  gfx.setFreeFont(font);
  gfx.drawString(text, x, y);
}

// Draws `text` from x on the baseline y and returns where the next text
// goes. A trailing space is measured too (textWidth() alone drops it).
int run(TFT_eSPI &gfx, const GFXfont *font, const String &text, int x, int y,
        uint16_t color = TFT_BLACK) {
  gfx.setFreeFont(font);
  gfx.setTextColor(color, TFT_WHITE);
  gfx.setTextDatum(L_BASELINE);
  gfx.drawString(text, x, y);
  return x + gfx.textWidth(text + "|") - gfx.textWidth("|");
}

int advance(TFT_eSPI &gfx, const GFXfont *font, const String &text) {
  gfx.setFreeFont(font);
  return gfx.textWidth(text + "|") - gfx.textWidth("|");
}

// "Today is Saturday," centered on (centerX) with its baseline at y; Sunday
// is in red.
void drawTodayLine(TFT_eSPI &gfx, const GFXfont *font, const Language &lang,
                   int weekday, int centerX, int y) {
  String lead = lang.today, day = lang.weekdays[weekday], after = lang.after;
  // On the baseline, so descenders and accents don't move the line.
  gfx.setFreeFont(font);
  gfx.setTextDatum(C_BASELINE);
  if (weekday != 0) {
    gfx.drawString(lead + day + after, centerX, y);
    gfx.setTextDatum(MC_DATUM);
    return;
  }
  int x = centerX - gfx.textWidth(lead + day + after) / 2;
  int dayX = x + advance(gfx, font, lead);
  int afterX = dayX + advance(gfx, font, day);
  gfx.setTextDatum(L_BASELINE);
  if (lead.length())
    gfx.drawString(lead, x, y);
  gfx.setTextColor(TFT_RED, TFT_WHITE);
  gfx.drawString(day, dayX, y);
  gfx.setTextColor(TFT_BLACK, TFT_WHITE);
  gfx.drawString(after, afterX, y);
  gfx.setTextDatum(MC_DATUM);
}

// Landscape: "Today is Saturday, December 5, 2026" on one baseline, all one
// size (the largest at which every date fits the width).
void drawOneLine(TFT_eSPI &gfx, const Language &lang, int weekday,
                 const char *date, int centerX, int baseline) {
  const GFXfont *font = &AtkinsonHyperlegibleNext_Bold40pt7b;
  String day = lang.weekdays[weekday];
  int total = advance(gfx, font, String(lang.today) + day + lang.after + " " + date);
  int x = run(gfx, font, lang.today, centerX - total / 2, baseline);
  x = run(gfx, font, day, x, baseline, weekday == 0 ? TFT_RED : TFT_BLACK);
  run(gfx, font, String(lang.after) + " " + date, x, baseline);
  gfx.setTextDatum(MC_DATUM);
}

void startScreen(TFT_eSPI &gfx) {
  gfx.fillScreen(TFT_WHITE);
  gfx.setTextColor(TFT_BLACK, TFT_WHITE);
  gfx.setTextDatum(MC_DATUM);
}

// "Last updated 12/05 2:45 PM".
void formatLastUpdated(const struct tm &now, char *out, size_t outSize) {
  char buf[40];
  strftime(buf, sizeof(buf), "Last updated %m/%d %I:%M %p", &now);
  char *sp = strstr(buf, " 0"); // no leading zero on the hour
  if (sp)
    memmove(sp + 1, sp + 2, strlen(sp + 2) + 1);
  snprintf(out, outSize, "%s", buf);
}

// The climate reading (small) and then `lead`, centered together on
// (centerX, midY). Either may be empty. Returns the width; with
// draw = false, only measures.
int drawLead(TFT_eSPI &gfx, const char *climate, const char *lead,
             const GFXfont *leadFont, uint16_t leadColor, int centerX,
             int midY, bool draw = true) {
  const GFXfont *small = &AtkinsonHyperlegibleNext_Regular10pt7b;
  gfx.setFreeFont(small);
  int climateW = climate[0] ? gfx.textWidth(climate) : 0;
  gfx.setFreeFont(leadFont);
  int leadW = lead[0] ? gfx.textWidth(lead) : 0;
  int gap = climateW && leadW ? 24 : 0;
  int total = climateW + gap + leadW;
  if (!draw)
    return total;

  int x = centerX - total / 2;
  gfx.setTextDatum(ML_DATUM);
  if (climateW) {
    gfx.setFreeFont(small);
    gfx.drawString(climate, x, midY);
  }
  if (leadW) {
    gfx.setFreeFont(leadFont);
    gfx.setTextColor(leadColor, TFT_WHITE);
    gfx.drawString(lead, x + climateW + gap, midY);
    gfx.setTextColor(TFT_BLACK, TFT_WHITE);
  }
  gfx.setTextDatum(MC_DATUM);
  return total;
}

// An optional lead-in, the footer text, then (if readable) a battery icon
// with one bar per 25% and its percentage, centered together.
void drawFooter(TFT_eSPI &gfx, const char *climate, const char *lead,
                const GFXfont *leadFont, uint16_t leadColor, const char *text,
                int percent, int width, int midY) {
  constexpr int W = 40, H = 20, NUB = 4, GAP = 24, SPACE = 8;
  const GFXfont *font = &AtkinsonHyperlegibleNext_Regular10pt7b;
  char label[16] = "";
  if (percent > 0)
    snprintf(label, sizeof(label), "%d%%", percent);
  else if (percent == 0)
    snprintf(label, sizeof(label), "Low - plug in");

  int leadW =
      drawLead(gfx, climate, lead, leadFont, leadColor, 0, midY, false);
  const int leadTextW = leadW;
  if (leadW)
    leadW += GAP;
  gfx.setFreeFont(font);
  int textW = gfx.textWidth(text);
  int batteryW =
      percent < 0 ? 0 : GAP + W + NUB + SPACE + gfx.textWidth(label);
  int x = (width - leadW - textW - batteryW) / 2;

  if (leadW) {
    drawLead(gfx, climate, lead, leadFont, leadColor, x + leadTextW / 2, midY);
    x += leadW;
  }
  gfx.setFreeFont(font);
  gfx.setTextDatum(ML_DATUM);
  gfx.drawString(text, x, midY);
  x += textW + GAP;
  if (percent >= 0) {
    // Red from 25% down, to be noticed.
    uint16_t color = percent <= 25 ? TFT_RED : TFT_BLACK;
    gfx.drawRect(x, midY - H / 2, W, H, color);
    gfx.drawRect(x + 1, midY - H / 2 + 1, W - 2, H - 2, color);
    gfx.fillRect(x + W, midY - 4, NUB, 8, color);
    for (int i = 0; i < percent / 25; i++)
      gfx.fillRect(x + 4 + i * 8 + i, midY - H / 2 + 4, 7, H - 8, color);
    gfx.setTextColor(color, TFT_WHITE);
    gfx.drawString(label, x + W + NUB + SPACE, midY);
    gfx.setTextColor(TFT_BLACK, TFT_WHITE);
  }
  gfx.setTextDatum(MC_DATUM);
}

} // namespace

void drawCalendar(TFT_eSprite &gfx, const Screen &screen) {
  const Layout &layout = *screen.layout;
  const bool landscape = layout.width > layout.height;
  const int width = layout.width, height = layout.height, cx = width / 2;
  const Language &lang = languageFor(screen.language);
  startScreen(gfx);
  if (screen.image)
    gfx.pushImage(0, 0, layout.imageWidth, layout.imageHeight,
                  (uint16_t *)screen.image);

  // The date sits just above the bottom lines; with no picture, in the
  // middle of the screen. `middle` is halfway between portrait's two lines.
  constexpr int LINE = 83;
  int middle = screen.image ? height - 108 - LINE / 2 : height / 2;
  const GFXfont *big = &AtkinsonHyperlegibleNext_Bold43pt7b;
  // Portrait: an optional QR code for the settings page at the right of the
  // two date lines. With it the lines are smaller (they stay centered on the
  // page, and clear of the code). It is drawn at six pixels a module, large
  // enough for a phone to read.
  constexpr int QR_MODULE = 6, QR_MARGIN = 24;
  // The two date lines of portrait sit close together, to leave the
  // picture the room.
  constexpr int DATE_GAP = 64; // between the two baselines
  const GFXfont *todayFont = &AtkinsonHyperlegibleNext_Bold35pt7b;
  const GFXfont *dateFont = &AtkinsonHyperlegibleNext_Bold23pt7b;
  const int dateBase = screen.image ? height - 85 : middle + LINE / 2 + 11;
  if (!landscape && screen.qrUrl[0]) {
    int px = drawQRCode(gfx, screen.qrUrl, 0, -1000, QR_MODULE, 1,
                        qrcodegen_Ecc_MEDIUM); // measure only (off screen)
    if (px) {
      // Halfway between the Today line and the footer's line, but clear of
      // the panel's edge.
      int centerY = (dateBase - DATE_GAP - 17 + (height - 16 - 8)) / 2;
      centerY = min(centerY, height - 32 - px / 2);
      drawQRCode(gfx, screen.qrUrl, width - QR_MARGIN - px / 2,
                 centerY - px / 2, QR_MODULE, 1, qrcodegen_Ecc_MEDIUM);
    }
  }
  if (screen.now) {
    char date[48];
    formatDate(lang, *screen.now, date, sizeof(date));
    if (landscape) {
      drawOneLine(gfx, lang, screen.now->tm_wday, date, cx,
                  screen.image ? height - 60 : height / 2 + 25);
    } else {
      drawTodayLine(gfx, todayFont, lang, screen.now->tm_wday, cx,
                    dateBase - DATE_GAP);
      gfx.setFreeFont(dateFont);
      gfx.setTextDatum(C_BASELINE);
      gfx.drawString(date, cx, dateBase);
      gfx.setTextDatum(MC_DATUM);
    }
  } else if (landscape) {
    // Better no date than a wrong one.
    centered(gfx, big, "Waiting for the correct date",
             screen.image ? height - 80 : height / 2, cx);
  } else {
    centered(gfx, big, "Waiting for the", middle - LINE / 2, cx);
    centered(gfx, big, "correct date", middle + LINE / 2, cx);
  }

  // "Last updated" (or the low battery warning, which matters more) and the
  // settings line: two lines in portrait, one in landscape. Raised so the
  // frame doesn't cover them.
  constexpr int PAD = 8;
  const GFXfont *small = &AtkinsonHyperlegibleNext_Regular10pt7b;
  const GFXfont *leadFont = small;
  uint16_t leadColor = TFT_BLACK;
  char lead[40] = "";
  if (screen.lowBattery) {
    snprintf(lead, sizeof(lead), "Please charge me");
    leadFont = &AtkinsonHyperlegibleNext_Bold23pt7b;
    leadColor = TFT_RED;
  } else if (screen.now) {
    formatLastUpdated(*screen.now, lead, sizeof(lead));
  }
  const int bottom = height - 16 - PAD;
  if (!landscape)
    drawLead(gfx, screen.climate, lead, leadFont, leadColor, cx,
             height - 44 - PAD);
  drawFooter(gfx, landscape ? screen.climate : "", landscape ? lead : "",
             leadFont, leadColor, screen.footer, screen.batteryPercent, width,
             bottom);
}

void drawProvisioning(TFT_eSPI &gfx, const char *apSsid,
                      const char *apPassword, const char *ip) {
  startScreen(gfx);
  const GFXfont *title = &AtkinsonHyperlegibleNext_Bold46pt7b;
  const GFXfont *body = &AtkinsonHyperlegibleNext_Regular30pt7b;
  centered(gfx, title, "Wi-Fi Setup Needed", 130);
  centered(gfx, body, "Join this Wi-Fi network:", 300);
  centered(gfx, title, apSsid, 400);
  centered(gfx, body, "Password:", 530);
  centered(gfx, title, apPassword, 630);
  centered(gfx, body, "Or scan to join:", 780);

  char ssidEsc[40], passEsc[70], payload[130];
  escapeForWifiQr(apSsid, ssidEsc, sizeof(ssidEsc));
  escapeForWifiQr(apPassword, passEsc, sizeof(passEsc));
  snprintf(payload, sizeof(payload), "WIFI:T:WPA;S:%s;P:%s;;", ssidEsc,
           passEsc);
  drawQRCode(gfx, payload, WIDTH / 2, 850, 10);

  gfx.setTextDatum(MC_DATUM);
  centered(gfx, body, "If no setup page opens, go to:", 1360);
  char url[48];
  snprintf(url, sizeof(url), "http://%s", ip);
  centered(gfx, title, url, 1470);
}

void drawProvisioningSaving(TFT_eSPI &gfx) {
  startScreen(gfx);
  centered(gfx, &AtkinsonHyperlegibleNext_Bold46pt7b,
           "Saving Wi-Fi Settings...", HEIGHT / 2);
}

} // namespace render
