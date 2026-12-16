#include "ExtendedCron.h"
#include "Scheduler.h"
#include <cassert>
#include <cstdio>
using namespace Automation;
int main() {
    tm sunday{};
    sunday.tm_year=126; sunday.tm_mon=11; sunday.tm_mday=20; sunday.tm_isdst=-1;
    const auto base=mktime(&sunday);
    auto check=[&](String expression,int hour,int span,int count){
        const auto first=base+hour*3600, last=first+span*3600-1;
        auto hits=ExtendedCron::getScheduling(first,last,expression);
        printf("%s %d h: %d / %d\n",expression.c_str(),span,(int)hits.size(),count);
        fflush(stdout);
        assert(hits.size()==count);
        time_t prev=0;
        for(auto hit:hits){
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
    check("0 0 * * *",0,24,1);
    check("0 0 1 1 *",0,24,0);
    puts("PASS");
}
