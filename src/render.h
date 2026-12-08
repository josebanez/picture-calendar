#pragma once

#include <TFT_eSPI.h>
#include <time.h>

#include "config.h"

namespace render {

struct Screen {
  const struct tm *now;    // nullptr = the time isn't known
  const Layout *layout;
  const uint8_t *image;    // layout->imageBytes(), or nullptr for none
  const char *footer;      // small line at the bottom
  int batteryPercent;      // 0, 25, ... 100; -1 = unknown
  bool lowBattery;
  const char *climate;     // temperature and humidity; "" = none
  const char *qrUrl;       // settings address for a QR code (portrait); "" = none
  int language;            // 0 English, 1 Danish, 2 Spanish, 3 Tagalog, 4 Czech (the date lines)
};

// The picture, "Today is Saturday, / December 5, 2026" (one line, one
// size, in landscape), then the climate reading with "Last updated", and the footer with the battery level (one line in landscape).
// The sprite must already be rotated to match the layout.
// A TFT_eSprite, not TFT_eSPI: pushImage() isn't virtual, and the base
// class version bypasses the frame buffer.
void drawCalendar(TFT_eSprite &gfx, const Screen &screen);
void drawProvisioning(TFT_eSPI &gfx, const char *apSsid,
                      const char *apPassword, const char *ip);
void drawProvisioningSaving(TFT_eSPI &gfx);

} // namespace render
