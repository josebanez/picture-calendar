#include "settings.h"

#include <Preferences.h>

#include "config.h"

namespace settings {
namespace {
Preferences prefs;
}

void begin() { prefs.begin("calendar", /*readOnly=*/false); }

String timezone() { return prefs.getString("tz_posix", TIMEZONE_POSIX); }

void setTimezone(const String &tz) { prefs.putString("tz_posix", tz); }

int rotation() {
  int r = prefs.getInt("rotation", 0);
  return r == 1 || r == 3 ? r : 0;
}
void setRotation(int r) { prefs.putInt("rotation", r); }
const Layout &layout() { return rotation() ? LANDSCAPE : PORTRAIT; }

String keptImage() { return prefs.getString("keep", ""); }
void setKeptImage(const String &name) { prefs.putString("keep", name); }

int pictureOffset() { return prefs.getInt("pic_offset", 0); }
void setPictureOffset(int v) { prefs.putInt("pic_offset", v); }

// NVS key names must be 15 characters or fewer.
int pictureHours() { return prefs.getInt("pic_hours", PICTURE_HOURS); }
void setPictureHours(int v) { prefs.putInt("pic_hours", constrain(v, 1, 168)); }

int refreshMinutes() { return prefs.getInt("refresh_min", REFRESH_MINUTES); }
void setRefreshMinutes(int v) {
  prefs.putInt("refresh_min", constrain(v, 1, 24 * 60));
}

bool screenOffEnabled() {
  return prefs.getBool("screen_off_en", SCREEN_OFF_ENABLED);
}
void setScreenOffEnabled(bool v) { prefs.putBool("screen_off_en", v); }

int screenOffStartHour() {
  return prefs.getInt("screen_off_st", SCREEN_OFF_START_HOUR);
}
void setScreenOffStartHour(int v) {
  prefs.putInt("screen_off_st", constrain(v, 0, 23));
}

int screenOffEndHour() {
  return prefs.getInt("screen_off_end", SCREEN_OFF_END_HOUR);
}
void setScreenOffEndHour(int v) {
  prefs.putInt("screen_off_end", constrain(v, 0, 23));
}

int awakeMinutes() {
  int v = prefs.getInt("awake_min", SETTINGS_WINDOW_MINUTES);
  return v == 30 ? 30 : 5;
}
void setAwakeMinutes(int v) { prefs.putInt("awake_min", v == 30 ? 30 : 5); }

bool showClimate() { return prefs.getBool("climate", SHOW_CLIMATE); }
void setShowClimate(bool v) { prefs.putBool("climate", v); }

int language() {
  int v = prefs.getInt("lang", 0);
  return v >= 0 && v <= 4 ? v : 0;
}
void setLanguage(int v) { prefs.putInt("lang", constrain(v, 0, 4)); }

bool showQr() { return prefs.getBool("qr", true); }
void setShowQr(bool v) { prefs.putBool("qr", v); }

bool fahrenheit() { return prefs.getBool("fahrenheit", FAHRENHEIT); }
void setFahrenheit(bool v) { prefs.putBool("fahrenheit", v); }

ClockBattery clockBattery() {
  int v = prefs.getInt("rtc_batt", NOT_CHECKED);
  return v >= NOT_CHECKED && v <= CLOCK_NO_ANSWER ? (ClockBattery)v
                                                  : NOT_CHECKED;
}
int64_t clockBatteryCheckedAt() { return prefs.getLong64("rtc_batt_at", 0); }
void setClockBattery(ClockBattery v) {
  prefs.putInt("rtc_batt", v);
  prefs.putLong64("rtc_batt_at", 0);
}
void setClockBatteryCheckedAt(int64_t t) { prefs.putLong64("rtc_batt_at", t); }

} // namespace settings
