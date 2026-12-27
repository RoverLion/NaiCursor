#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

// One-shot deadlines. No periodic callback, spinning, or system-wide clock changes.
// Keep the phase of each animation relative to its first tick, not the end of the
// last paint. Drop a missed deadline instead of sending a burst of catch-up frames.
class FrameClock {
    static long long frequency(){
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return f.QuadPart;
    }
    const long long hz=frequency();
    HANDLE timer=nullptr;
    long long due=0,phase=0;
    bool ticking=false,armed=false;
    double refresh=60;
    static long long ticks(){
        LARGE_INTEGER t{};
        QueryPerformanceCounter(&t);
        return t.QuadPart;
    }
    long long duration(unsigned ms) const {return hz*ms/1000;}
    void arm(long long when){
        due=when;
        if(!timer)return;
        LARGE_INTEGER relative{};
        relative.QuadPart=-std::max(1LL,(when-ticks())*10000000LL/hz);
        armed=SetWaitableTimer(timer,&relative,0,nullptr,nullptr,FALSE)!=FALSE;
    }
public:
    FrameClock(){
        // CREATE_WAITABLE_TIMER_HIGH_RESOLUTION. Windows 10 before 1803 rejects this flag.
        timer=CreateWaitableTimerExW(nullptr,nullptr,0x2,TIMER_MODIFY_STATE|SYNCHRONIZE);
        if(!timer)timer=CreateWaitableTimerExW(nullptr,nullptr,0,TIMER_MODIFY_STATE|SYNCHRONIZE);
    }
    ~FrameClock(){if(timer)CloseHandle(timer);}
    FrameClock(const FrameClock&)=delete;
    FrameClock& operator=(const FrameClock&)=delete;
    std::uint64_t now() const {return static_cast<std::uint64_t>(ticks()*1000/hz);}
    double milliseconds() const {return ticks()*(1000.0/hz);}
    bool pending()const{return due!=0;}
    void stop(){
        if(armed)CancelWaitableTimer(timer);
        due=phase=0;armed=ticking=false;
    }
    void display(unsigned rate){
        refresh=rate>=30&&rate<=1000?double(rate):60.0;
        phase=0;
    }
    double target(bool eco) const {
        return eco?refresh/std::ceil(refresh/45.):std::min(refresh,165.);
    }
    void frame(bool eco){
        const auto period=static_cast<long long>(hz/target(eco)+.5);
        auto t=ticks();
        // Missed frames should not add a second full interval of input lag.
        // Resume within the next phase, leaving at least half an interval.
        phase=phase?phase+period:t+period;
        if(phase<t+period/2)phase=t+period/2;
        ticking=true;
        arm(phase);
    }
    void later(unsigned ms){
        if(!ms){stop();return;}
        const auto desired=ticks()+duration(ms);
        if(due&&due<=desired)return;
        phase=0;ticking=false;arm(desired);
    }
    void input(){
        // Wake promptly from sit/sleep, coalesce high-rate mouse packets while moving.
        if(!ticking)later(1);
    }
    bool wait(DWORD limit=INFINITE){
        const bool useHandle=armed;
        if(due&&!useHandle){
            const auto n=std::max(0LL,due-ticks());
            limit=std::min(limit,static_cast<DWORD>((n*1000+hz-1)/hz));
        }
        const auto result=MsgWaitForMultipleObjectsEx(useHandle?1:0,useHandle?&timer:nullptr,
                            limit,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if((useHandle&&result==WAIT_OBJECT_0)||(!useHandle&&due&&ticks()>=due)){
            due=0;armed=ticking=false;
            return true;
        }
        return false;
    }
};
