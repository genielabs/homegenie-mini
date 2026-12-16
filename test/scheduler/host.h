#pragma once
#include <string>
#include <ctime>
#include <cstdlib>
#ifdef _WIN32
inline tm* localtime_r(const time_t* t, tm* out) {return localtime_s(out,t) ? nullptr : out;}
#endif
struct String : std::string {
    using std::string::string;
    String(char c):std::string(1,c){}
    String(std::string s):std::string(s){}
    char charAt(int i)const{return at(i);}
    int indexOf(char c)const{return (int)find(c);}
    int lastIndexOf(char c)const{return (int)rfind(c);}
    String substring(int i,int end=-1)const{return substr(i,end-i);}
    bool startsWith(const char* s)const{return find(s)==0;}
    bool isEmpty()const{return empty();}
    int toInt()const{return atoi(c_str());}
    void trim(){erase(0,find_first_not_of(" "));erase(find_last_not_of(" ")+1);}
    void replace(const char* a,const char* b){
        size_t pos;
        while((pos=find(a))!=npos) std::string::replace(pos,1,b);
    }
};
namespace Config { struct Zone { double latitude,longitude; }; static Zone zone{}; }
namespace Utility { inline time_t relativeUtcHoursToLocalTime(double h,time_t day){return day+(time_t)(3600*h);} }
inline void calcSunriseSunset(int,int,int,double,double,double& rise,double& noon,double& set){
    rise=6; noon=12; set=18;
}
namespace Automation {
    struct Schedule { String cronExpression; bool isEnabled=true; };
    struct Scheduler {
        static Schedule* find(const char* name){
            static Schedule named{"0 19 * * *"}, disabled{"0 19 * * *",false}, loop{"@Cycle"};
            const std::string key(name);
            if(key=="Evening") return &named;
            if(key=="Disabled") return &disabled;
            if(key=="Cycle") return &loop;
            return nullptr;
        }
    };
}
