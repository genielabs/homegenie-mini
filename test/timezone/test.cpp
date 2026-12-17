// Host check: c++ -std=c++11 -Isrc test/timezone/test.cpp -o check-zone
// Optionally pass Panel's time-zone-rules.tsv as the first argument.
#include "ZoneRule.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char** argv) {
    const char* rome = "CET-1CEST,M3.5.0,M10.5.0/3";
    assert(ZoneRule::valid(rome));
    assert(ZoneRule::valid("STD-5:45"));
    assert(ZoneRule::valid("STD-10:30DST-11,M10.1.0,M4.1.0"));
    const char* invalid[] = {nullptr, "", "Europe/Rome", "UTC-15", "STD-5:60",
        "CET-1CEST", "CET-1CEST,M3.5.0", "STD0DST,M13.5.0,M10.5.0",
        "STD0DST,M3.5.0,M10.5.7", "STD0DST,M3.5.0/-1,M10.5.0",
        "STD0DST,M3.5.0,M10.5.0/24", "UTC0\n", "UTC0,extra"};
    for (auto rule : invalid) assert(!ZoneRule::valid(rule));
    tm utc = {}, local = {};
    utc.tm_hour = 22;
    utc.tm_yday = 364;
    local.tm_year = 1;
    local.tm_hour = 3;
    local.tm_min = 45;
    assert(ZoneRule::difference(local, utc) == 345);
    assert(ZoneRule::difference(utc, local) == -345);
    local.tm_year = 0;
    local.tm_yday = 365;
    assert(ZoneRule::difference(local, utc) == 345);
#ifndef _WIN32
    assert(setenv("TZ", rome, 1) == 0);
    tzset();
    auto offset = [](time_t t) {
        tm a, b;
        localtime_r(&t, &a);
        gmtime_r(&t, &b);
        return ZoneRule::difference(a, b);
    };
    assert(offset(1806195599) == 60 && offset(1806195600) == 120);
    assert(offset(1824944399) == 120 && offset(1824944400) == 60);
#endif
    if (argc > 1) {
        FILE* file = fopen(argv[1], "r");
        assert(file);
        char line[160];
        int count = 0;
        while (fgets(line, sizeof(line), file)) {
            if (*line == '#') continue;
            line[strcspn(line, "\r\n")] = 0;
            const char* tab = strchr(line, '\t');
            assert(tab && ZoneRule::valid(tab + 1));
            ++count;
        }
        fclose(file);
        assert(count);
        printf("%d catalog entries accepted\n", count);
    }
}
