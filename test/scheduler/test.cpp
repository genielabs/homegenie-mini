#include "ExtendedCron.h"
#include "Scheduler.h"
#include <cassert>
#include <cstdio>
using namespace Automation;
static void zone(const char* name) {
#ifdef _WIN32
    _putenv_s("TZ",name);
    _tzset();
#else
    setenv("TZ",name,1);
    tzset();
#endif
}

int main() {
    zone("UTC0");
    tm sunday{};
    sunday.tm_year=126; sunday.tm_mon=11; sunday.tm_mday=20; sunday.tm_isdst=-1;
    const auto base=mktime(&sunday);
    auto check=[&](String expression,int hour,int span,int count){
        const auto first=base+hour*3600, last=first+span*3600-1;
        auto hits=ExtendedCron::getScheduling(first,last,expression);
        printf("%s %d h: %d / %d\n",expression.c_str(),span,(int)hits.size(),count);
        fflush(stdout);
        assert(hits.size()==count);
        int index=0;
        time_t prev=0;
        for(auto hit:hits){
            assert(hits.get(index)==hit);
            ++index;
            assert(hit>prev && hit>=first && hit<=last);
            if(expression=="(20 23 * * *) > (15 3 * * *)"){
                const int minute=((hit-base)/60)%1440;
                assert(minute<=195 || minute>=1400);
            }
            prev=hit;
        }
        return count ? hits.get(0)-base : -1;
    };
    String night="(20 23 * * *) > (15 3 * * *)";
    check(night,0,24,236);
    check(night,0,48,472);
    check(night,1,1,60);
    check(night,12,1,0);
    check(night,23,2,100);
    check("(59 23 * * *) > (1 0 * * *)",0,48,6);
    check("(0 8 * * *) > (15 8 * * *)",0,48,32);
    check("((20 23 * * *) > (15 3 * * *)) ; (0 1,12 * * *)",0,48,2);
    check("((20 23 * * *) > (15 3 * * *)) % (* * * * 0)",0,48,236);
    check("0 19 * * 0",0,48,1);
    check("3/20 * * * *",0,24,72);
    check("@Disabled",0,24,0);
    check("@Missing",0,24,0);
    check("@Cycle",0,24,0);
    assert(Scheduler::find("Cycle")->isEnabled);
    assert(check("@Evening + 30",0,48,2)==19*3600+1800);
    assert(check("@Evening - 30",0,48,2)==18*3600+1800);
    assert(check("@Evening + 360",0,48,2)==3600);
    check("@SolarTimes.Sunset + 30",0,48,2);
    // Start after all three events. Subsequent days must include earlier times.
    assert(check("@SolarTimes.Sunset + 30",19,120,5)==(24+18)*3600+1800);
    assert(check("@SolarTimes.Sunrise - 30",19,120,5)==(24+5)*3600+1800);
    assert(check("@SolarTimes.SolarNoon",19,120,5)==(24+12)*3600);
    check("0 0 * * *",0,24,1);
    check("0 0 1 1 *",0,24,0);
    solarCalls=0;
    assert(check("@SolarTimes.Sunset + 480",0,120,5)==2*3600);
    assert(solarCalls==6);
    assert(check("@SolarTimes.Sunrise - 600",0,120,5)==20*3600);
    assert(check("@SolarTimes.SolarNoon + 2160",0,48,2)==0);
    assert(check("@SolarTimes.Sunset + 360",0,1,1)==0);
    check("@SolarTimes.Sunset + 480",3,22,0);
    check("(@SolarTimes.Sunset + 480) ; (0 2 * * 0)",0,48,1);
    String sunset="@SolarTimes.Sunset + 480";
    assert(ExtendedCron::IsScheduling(base+2*3600,sunset));
    assert(!ExtendedCron::IsScheduling(base+2*3600+60,sunset));

    // UTC values may fall outside [0,24). Check the calendar date supplied
    // to the library as well as the timestamp returned to the scheduler.
    zone("UTC-05:30");
    riseUtc=-0.5;
    assert(check("@SolarTimes.Sunrise",-5,6,1)==-1800);
    assert(solarDate==20261220);
    zone("UTC8");
    setUtc=26.25;
    assert(check("@SolarTimes.Sunset",26,1,1)==26*3600+900);
    assert(solarDate==20261220);
    riseUtc=NAN;
    check("@SolarTimes.Sunrise",0,48,0);
    check("@SolarTimes.SolarNoon",0,48,2);

    // US spring/fall transitions (the Windows CRT uses US DST rules).
#ifdef _WIN32
    zone("EST5EDT");
#else
    zone("EST5EDT,M3.2.0,M11.1.0");
#endif
    riseUtc=11;
    for (int month : {3,11}) {
        tm local{};
        local.tm_year=126; local.tm_mon=month-1; local.tm_mday=month==3 ? 8 : 1;
        local.tm_isdst=-1;
        const time_t start=mktime(&local);
        ++local.tm_mday; local.tm_isdst=-1;
        const time_t end=mktime(&local);
        assert(end-start==(month==3 ? 23 : 25)*3600);
        String expr="@SolarTimes.Sunrise - 300";
        auto hits=ExtendedCron::getScheduling(start,end-1,expr);
        assert(hits.size()==1);
        assert(hits.get(0)==start+(month==3 ? 1 : 2)*3600);
        assert(ExtendedCron::IsScheduling(hits.get(0),expr));
    }
    // All instants are UTC. Preview and actual minute checks must agree.
    auto checkDay=[](time_t start, int hours, String expr, std::initializer_list<time_t> expected) {
        auto hits=ExtendedCron::getScheduling(start,start+hours*3600-1,expr);
        assert(hits.size()==expected.size());
        int index=0;
        for(auto hit:expected) {
            assert(hits.get(index++)==hit);
            assert(ExtendedCron::IsScheduling(hit,expr));
        }
    };
    auto previewStart=[](int month,int day,int hour,int minute) {
        tm t{};
        t.tm_year=127; t.tm_mon=month-1; t.tm_mday=day;
        t.tm_hour=hour; t.tm_min=minute;
        return ExtendedCron::resolveCivil(ExtendedCron::civilTimestamp(t));
    };
    zone("UTC0");
    // A saved one-time event keeps its civil date while the time zone changes.
    tm when{};
    when.tm_year=127; when.tm_mon=6; when.tm_mday=15; when.tm_hour=12;
    const time_t saved=ExtendedCron::civilTimestamp(when);
    assert(ExtendedCron::resolveCivil(saved)==1815652800);
    zone("UTC-05:30");
    assert(ExtendedCron::resolveCivil(saved)==1815633000);
    zone("UTC0");
    checkDay(1799971200,24,"0 12 * * *",{1800014400});
    checkDay(1815609600,24,"0 12 * * *",{1815652800});
    checkDay(1799971200,24,"15 0 12 * * *",{});
    checkDay(1799971200,24,"0 0 12 * * *",{1800014400});
    checkDay(1799971200,24,"0 12 15 1 5",{1800014400});
    checkDay(1799971200,24,"0 12 15 2 5",{});
#ifdef _WIN32
    // The Windows CRT only implements US transition dates.
    zone("EST5EDT");
    checkDay(1799989200,24,"0 12 * * *",{1800032400});
    checkDay(1805007600-7200,23,"0 12 * * *",{1805007600+9*3600});
    checkDay(1805007600-7200,23,"30 2 * * *",{1805007600+1800});
    checkDay(1825567200-7200,25,"30 1 * * *",{1825567200+1800});
    assert(previewStart(11,7,1,15)==1825567200+900);
#else
    auto transitions=[&](time_t spring,time_t fall) {
        // Both transition dates switch at 02:00 standard time.
        checkDay(spring-7200,23,"0 12 * * *",{spring+9*3600});
        checkDay(fall-10800,25,"0 12 * * *",{fall+10*3600});
        checkDay(spring-7200,23,"30 2 * * *",{spring+1800});
        checkDay(fall-10800,25,"30 2 * * *",{fall+1800});
        String half="30 2 * * *";
        assert(!ExtendedCron::IsScheduling(fall-1800,half));
        checkDay(spring-7200,23,"30 1,2,3 * * *",{spring-1800,spring+1800});
        checkDay(fall-10800,25,"30 1,2,3 * * *",{fall-5400,fall+1800,fall+5400});
        checkDay(spring+1200,1,"30 2 * * *",{spring+1800});
        checkDay(fall-3600,1,"30 2 * * *",{});
        checkDay(spring-7200,47,"0 12 * * *",{spring+9*3600,spring+33*3600});
        checkDay(fall-10800,49,"0 12 * * *",{fall+10*3600,fall+34*3600});
        checkDay(fall-10800,25,"(30 2 * * *) > (32 2 * * *)",{fall+1800,fall+1860,fall+1920});
        checkDay(spring-7200,23,"@Evening - 30",{spring+55800});
        riseUtc=5;
        checkDay(spring-7200,23,"@SolarTimes.Sunrise - 30",{spring+12600});
        checkDay(fall-10800,25,"@SolarTimes.Sunrise - 30",{fall+12600});
    };
    zone("CET-1CEST,M3.5.0,M10.5.0/3");
    assert(ExtendedCron::resolveCivil(saved)==1815645600);
    checkDay(1799967600,24,"0 12 * * *",{1800010800});
    checkDay(1815602400,24,"0 12 * * *",{1815645600});
    transitions(1806195600,1824944400);
    assert(previewStart(3,28,2,15)==1806195600+900);
    assert(previewStart(10,31,2,15)==1824944400+900);
    // Lord Howe Island advances by 30 minutes and changes season in October.
    zone("STD-10:30DST-11,M10.1.0,M4.1.0");
    checkDay(1806757200,24,"45 1 * * *",{1806765300});
    checkDay(1822483800,23,"15 2 * * *",{1822491900});
    checkDay(1822483800,23,"15,45 2 * * *",{1822491900});
    zone("STD-5:45");
    checkDay(1799950500,24,"0 12 * * *",{1799993700});
#endif
    puts("PASS");
}
