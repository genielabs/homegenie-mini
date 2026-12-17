#pragma once

#include <stdint.h>
#include <cmath>
#include <time.h>

namespace SolarTime {
    // SolarCalculator returns signed hours from UTC midnight of the
    // requested civil date. Project the local date onto the UTC calendar
    // using the POSIX day count, independent of the DST flag at midnight.
    inline time_t utcMidnight(time_t instant) {
        struct tm local;
        localtime_r(&instant, &local);
        const int y = local.tm_year;
        const int days = (y - 70) * 365 + (y - 69) / 4 - (y - 1) / 100
                         + (y + 299) / 400 + local.tm_yday;
        return time_t(days) * 86400;
    }

    inline int16_t minutes(double hours) {
        return std::isfinite(hours) ? int16_t(round(hours * 60)) : INT16_MIN;
    }
}
