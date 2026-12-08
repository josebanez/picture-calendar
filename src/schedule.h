// Time arithmetic for picture turns, quiet hours and wake times.
#pragma once

#include <time.h>

namespace schedule {

// Which picture-change period `now` is in; increases by one per period.
long pictureSlot(const struct tm &now, int hours);
// Seconds until the next picture change.
long secondsToPictureChange(const struct tm &now, int hours);
// True from startHour:00 to endHour:00; the window may cross midnight.
bool inQuietHours(int hour, int startHour, int endHour);
// Seconds until the clock next reads hour:00 (5 s past, to be safely in).
long secondsToHour(const struct tm &now, int hour);

} // namespace schedule
