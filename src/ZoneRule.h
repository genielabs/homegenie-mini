#ifndef HOMEGENIE_MINI_ZONE_RULE_H
#define HOMEGENIE_MINI_ZONE_RULE_H

#include <time.h>
#include <string.h>

// The subset emitted by Panel: alphabetic abbreviations, hour/minute offsets,
// and two explicit Mmonth.week.weekday transitions for seasonal zones.
namespace ZoneRule {
    inline bool number(const char*& p, int min, int max) {
        if (*p < '0' || *p > '9') return false;
        int n = *p++ - '0';
        if (*p >= '0' && *p <= '9') n = n * 10 + *p++ - '0';
        return n >= min && n <= max;
    }

    inline bool name(const char*& p) {
        const char* start = p;
        while ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z')) ++p;
        return p - start >= 3 && p - start <= 10;
    }

    inline bool clock(const char*& p, bool offset) {
        if (offset && (*p == '-' || *p == '+')) ++p;
        if (!number(p, 0, offset ? 14 : 23)) return false;
        if (*p != ':') return true;
        ++p;
        const char* start = p;
        return number(p, 0, 59) && p - start == 2;
    }

    inline bool transition(const char*& p) {
        if (*p++ != ',' || *p++ != 'M' || !number(p, 1, 12) ||
            *p++ != '.' || !number(p, 1, 5) || *p++ != '.' || !number(p, 0, 6)) return false;
        if (*p != '/') return true;
        ++p;
        return clock(p, false);
    }

    inline bool valid(const char* rule) {
        if (!rule || strlen(rule) > 63) return false;
        const char* p = rule;
        if (!name(p) || !clock(p, true)) return false;
        if (!*p) return true;
        if (!name(p) || (*p != ',' && !clock(p, true))) return false;
        return transition(p) && transition(p) && !*p;
    }

    // Compare the same instant in both calendars. mktime(gmtime(...)) is
    // ambiguous during a transition and tm_gmtoff isn't portable to all boards.
    inline int difference(const tm& local, const tm& utc) {
        int day = local.tm_yday - utc.tm_yday;
        if (local.tm_year != utc.tm_year) day = local.tm_year > utc.tm_year ? 1 : -1;
        return (day * 24 + local.tm_hour - utc.tm_hour) * 60 + local.tm_min - utc.tm_min;
    }
}

#endif
