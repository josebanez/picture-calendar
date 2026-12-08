#pragma once

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#endif

// Panel, portrait.
constexpr int WIDTH = 1200;
constexpr int HEIGHT = 1600;

// Picture on top, the date below it, then the footer (two lines in
// portrait, one in landscape).
// The settings page converts uploads to exactly the picture area's size.
struct Layout {
  int width, height; // the screen as viewed
  int imageWidth, imageHeight;
  size_t imageBytes() const { return (size_t)imageWidth * imageHeight / 2; }
};
// WIDTH x HEIGHT is the panel itself (portrait).
constexpr Layout PORTRAIT = {WIDTH, HEIGHT, 1200, 1390};
constexpr Layout LANDSCAPE = {HEIGHT, WIDTH, 1600, 1068};
// Portrait pictures uploaded when the area was shorter (1100, 1300, 1340 or
// 1360 rows) are still shown, centered.
constexpr size_t OLD_PORTRAIT_BYTES[] = {1200 * 1100 / 2, 1200 * 1300 / 2,
                                         1200 * 1340 / 2, 1200 * 1360 / 2};
// Likewise landscape pictures from when that area was 1040 rows.
constexpr size_t OLD_LANDSCAPE_BYTES = 1600 * 1040 / 2;

// microSD slot (shares SCK/MISO/MOSI with the display).
constexpr int SD_SCK_PIN = 7;
constexpr int SD_MISO_PIN = 8;
constexpr int SD_MOSI_PIN = 9;
constexpr int SD_CS_PIN = 14;
constexpr int SD_DETECT_PIN = 15; // low = card present
constexpr int SD_ENABLE_PIN = 16;

constexpr const char *NTP_SERVER = "pool.ntp.org";
// Default time zone (POSIX TZ rule); changeable on the settings page.
constexpr const char *TIMEZONE_POSIX = "EST5EDT,M3.2.0,M11.1.0";

// First-boot defaults; all changeable on the settings page.
// Longest sleep between checks (NTP resync). The screen is redrawn only
// when the date or picture changes.
constexpr int REFRESH_MINUTES = 6 * 60;
// Quiet hours: the screen is blank from START:00 to END:00 local time.
constexpr bool SCREEN_OFF_ENABLED = true;
constexpr int SCREEN_OFF_START_HOUR = 22; // 10 PM
constexpr int SCREEN_OFF_END_HOUR = 4;    // 4 AM
// How often the picture changes, counted from local midnight.
constexpr int PICTURE_HOURS = 24;

// Temperature and humidity from the built-in sensor, next to "Last
// updated".
constexpr bool SHOW_CLIMATE = true;
constexpr bool FAHRENHEIT = true;

// How long the settings page stays up after KEY0, power-on, or the last
// request to it.
constexpr unsigned long SETTINGS_WINDOW_MINUTES = 5;

// How long the Wi-Fi setup network waits before giving up.
constexpr unsigned long SETUP_PORTAL_TIMEOUT_MINUTES = 15;

// At or below this charge (the 25% step, under 3.77 V), the screen asks to
// be charged, and the battery icon and percentage turn red. An e-paper
// screen keeps its picture with a dead battery, so it would show an old date.
constexpr int LOW_BATTERY_PERCENT = 25;
