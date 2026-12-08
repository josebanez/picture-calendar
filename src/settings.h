// Settings kept in NVS flash.
#pragma once

#include <Arduino.h>

#include "config.h"

namespace settings {

void begin();
String timezone();                    // POSIX TZ rule
void setTimezone(const String &tz);
// Screen rotation: 0 portrait, 1 or 3 landscape (either way up).
int rotation();
void setRotation(int rotation);
const Layout &layout();               // for the current rotation
String keptImage();                   // "" = pictures take turns
void setKeptImage(const String &name);
int pictureOffset();                  // shifts which picture's turn it is
void setPictureOffset(int offset);
int pictureHours();                   // 1-168
void setPictureHours(int hours);
int refreshMinutes();                 // 1-1440
void setRefreshMinutes(int minutes);
bool screenOffEnabled();
void setScreenOffEnabled(bool value);
int screenOffStartHour();             // 0-23
void setScreenOffStartHour(int hour);
int screenOffEndHour();               // 0-23
void setScreenOffEndHour(int hour);
bool showClimate();                   // temperature and humidity
void setShowClimate(bool value);
int language();                       // 0 English, 1 Danish, 2 Spanish, 3 Tagalog, 4 Czech
void setLanguage(int value);
int awakeMinutes();                   // 5 or 30: how long the page stays up
void setAwakeMinutes(int minutes);
bool showQr();                        // QR code for this page on the screen
void setShowQr(bool value);
bool fahrenheit();                    // false = Celsius
void setFahrenheit(bool value);

// What the clock showed about its coin cell at the last check.
enum ClockBattery { NOT_CHECKED, CLOCK_KEPT, CLOCK_LOST, CLOCK_NO_ANSWER };
ClockBattery clockBattery();
int64_t clockBatteryCheckedAt();      // 0 = the time wasn't known yet
void setClockBattery(ClockBattery value); // also clears the check time
void setClockBatteryCheckedAt(int64_t t);

} // namespace settings
