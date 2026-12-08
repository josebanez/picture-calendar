#include "schedule.h"

namespace schedule {
namespace {

// Hours on the local calendar since 1970, so periods start on local
// clock hours (daily = midnight) whatever the time zone.
long localHours(const struct tm &t) {
  long y = t.tm_year + 1900 - 1; // whole years before this one
  long days = y * 365 + y / 4 - y / 100 + y / 400 - 719162 + t.tm_yday;
  return days * 24 + t.tm_hour;
}

long secondsUntil(const struct tm &now, struct tm target) {
  struct tm from = now;
  target.tm_min = 0;
  target.tm_sec = 5;
  target.tm_isdst = -1;
  return (long)(mktime(&target) - mktime(&from));
}

} // namespace

long pictureSlot(const struct tm &now, int hours) {
  return localHours(now) / hours;
}

long secondsToPictureChange(const struct tm &now, int hours) {
  struct tm target = now;
  target.tm_hour += hours - (int)(localHours(now) % hours);
  return secondsUntil(now, target);
}

bool inQuietHours(int hour, int startHour, int endHour) {
  if (startHour == endHour)
    return false;
  if (startHour < endHour)
    return hour >= startHour && hour < endHour;
  return hour >= startHour || hour < endHour;
}

long secondsToHour(const struct tm &now, int hour) {
  struct tm target = now;
  target.tm_hour = hour;
  if (now.tm_hour >= hour)
    target.tm_mday += 1;
  return secondsUntil(now, target);
}

} // namespace schedule
