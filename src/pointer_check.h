#pragma once
#include "pointer_gestures.h"

namespace pet {
// Replay samples with the virtual clock used by --check, never system input.
inline bool checkPointerGestures(){
    PointerGestures g;
    auto sample=[&](std::uint64_t t,int x,int y=500){
        return g.update(t,x,y,52,0,0,1920,1080);
    };
    if(sample(0,400)||g.delay())return false;
    if(sample(16,401)!=5||g.gaze()!=0||!g.delay())return false;
    if(sample(32,401,502)!=5||g.gaze()!=2)return false;
    if(sample(212,401,502)||g.delay())return false;
    if(sample(228,420,502)||sample(244,449,502))return false;
    // Landing jitter right after a fast move-away must not re-lock the body.
    g.clear();sample(0,400);
    if(sample(16,401)!=5||sample(32,460)||sample(48,461)||sample(64,460))return false;
    // A cursor jump resets tracking without starting a chase or brake scene.
    g.clear();sample(0,400);
    if(sample(16,1040)||sample(120,1040))return false;
    g.clear();sample(0,400);
    if(sample(10,600)||g.delay()!=105||sample(114,600)||sample(115,600)!=1)return false;
    if(sample(200,600)||g.delay())return false;
    for(int x:{0,800,1919})for(int y:{0,500,1079}){
        const bool side=x!=800,cap=y!=500;
        if(!side&&!cap)continue;
        g.clear();sample(0,x,y);
        const auto duration=g.delay();
        if(!duration||sample(duration-1,x,y)||g.delay()!=1)return false;
        if(sample(duration,x,y)!=(side&&cap?13:8)||g.delay()||sample(duration+1000,x,y))return false;
    }
    g.clear();sample(0,1919);
    if(sample(480,1919,340)||sample(560,1919,340)||sample(1040,1919,340)!=8)return false;
    g.clear();
    if(g.update(0,-1920,-100,52,-1920,-100,0,980)||
       g.update(700,-1920,-100,52,-1920,-100,0,980)!=13)return false;

    constexpr double tau=6.283185307179586;
    for(int dt:{7,16,33}){
        auto wave=[&](int t,int period,double phase=0.){
            return 600+int(std::lround(96*std::cos(tau*t/period+phase)));
        };
        g.clear();
        for(int t=0;t<=2100;t+=dt){
            int a=sample(t,wave(t,800));
            if((t>=600&&a!=9)||a==1||a==6)return false;
        }
        if(g.delay()!=220)return false;
        // A fast shake is reserved for the separate shake detector.
        g.clear();
        for(int t=0;t<=800;t+=dt){
            int a=sample(t,wave(t,160));
            if(a==9||a==6||a==1)return false;
        }
        if(sample(1000,wave(800/dt*dt,160)))return false;
        for(int sign:{-1,1})for(double phase:{0.,.72,2.44}){
            g.clear();
            int hits=0,directions=0;
            for(int t=0;t<=1680;t+=dt){
                const double a=sign*tau*t/840.+phase;
                const auto action=sample(t,600+int(std::lround(81*std::cos(a))),
                                           500+int(std::lround(38*std::sin(a))));
                if(action==6){
                    if(t<1400)return false;
                    ++hits;
                }
                if(action==5&&t>=400)directions|=1<<g.gaze();
                if(action==1||action==9)return false;
            }
            if(hits!=1||(directions&0x55)!=0x55)return false;
        }
        // A figure eight alternates winding and is not two continuous laps.
        g.clear();
        for(int t=0;t<=2800;t+=dt){
            const double a=tau*t/1300.;
            if(sample(t,600+int(120*std::sin(a)),500+int(58*std::sin(2*a)))==6)return false;
        }
    }
    return true;
}
}
