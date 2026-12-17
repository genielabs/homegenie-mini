#pragma once
#include <string>
#include <ctime>
#include <cmath>
#include <cstdlib>
#ifdef _WIN32
inline tm* gmtime_r(const time_t* t, tm* out) {return gmtime_s(out,t) ? nullptr : out;}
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
inline int solarCalls=0, solarDate=0;
inline double riseUtc=6, setUtc=18;
inline void calcSunriseSunset(int year,int month,int day,double,double,double& noon,double& rise,double& set){
    ++solarCalls;
    solarDate=year*10000+month*100+day;
    rise=riseUtc; noon=12; set=setUtc;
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
