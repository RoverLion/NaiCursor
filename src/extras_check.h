#pragma once
#include "motion.h"
#include "extra_menu.h"
#include "pointer_check.h"

namespace pet {
// Synthetic coordinates and timestamps only. Exercise the public input path
// without injecting OS events, occupying real shortcuts or moving a cursor.
inline bool checkExtras(){
    if(!checkPointerGestures())return false;
    using namespace scenes;
    Motion m;
    auto at=[&](Ms t,int x=600,int y=500){
        return m.frame(t,x,y,52,{0,0,1920,1080},false);
    };
    auto played=[&](int frame,Ms from,Ms to,int x=600,int y=500){
        bool seen=false;
        for(Ms t=from;t<to;t+=16)seen|=at(t,x,y).pose==frame;
        return seen;
    };
    m.setExpanded(true);m.setArms(true);m.setExtras(true,true,true);
    m.setIdlePacks(true,true);m.enableStretch(true);
    // A legacy character is never asked to render an unavailable extra.
    at(0);m.playExtra(CrossArms);m.middle(10);
    if(at(20).pose!=Idle)return false;
    m.enableExtras(true);
    for(unsigned step:{7u,16u,33u})for(int id=QuickStop;id<=LongGlance;++id){
        if(!clips[id].count)continue;
        m.reset();const auto base=at(0);m.playExtra(id);
        const auto& track=clips[id];
        int next=0;
        for(unsigned t=0;t<track.length;){
            const auto v=at(10+t);
            if(v.pose<0||v.pose>=poseCount||!v.delay)return false;
            if(next<track.count&&v.pose==track.keys[next].frame)++next;
            if((id==Reversals||id==EyeFollow||id==CrossArms||id==ShakeAgain)&&
               (v.x!=base.x||v.y!=base.y||v.angle||v.mirror!=base.mirror))return false;
            t+=v.delay==View::Animate?step:v.delay;
        }
        if(next!=track.count)return false;
    }
    // Nose-pick discovery holds the body level; no upward/tilt key offsets.
    for(int i=0;i<clips[Caught].count;++i){
        const auto& key=clips[Caught].keys[i];
        if(key.dx||key.dy||key.angle)return false;
    }
    // Two taps, long hold and release, and a burst are separate paths.
    auto tap=[&](Ms t){m.click(t,true,true,600,500);at(t);m.click(t+40,true,false,600,500);at(t+40);};
    m.reset();at(0);tap(40);tap(190);
    if(!played(ExtraLunge,240,650))return false;
    m.reset();at(0);m.click(100,true,true,600,500);at(100);
    if(at(1000).pose!=ExtraCharge)return false;
    m.click(1050,true,false,600,500);
    if(!played(ExtraLunge,1050,1650))return false;
    m.reset();at(0);
    for(int i=0;i<7;++i)tap(20+i*145);
    if(!played(ExtraWave,960,2500))return false;
    m.reset();at(0);m.middle(20);
    if(!played(ExtraPinbrace4,20,1450))return false;
    m.wheel(1460,-120);
    if(at(1460).pose!=Crouch)return false;
    // A dragged click must never fire the charged punch.
    m.reset();at(0);m.click(20,true,true,600,500);at(20);at(40,625);
    auto power=at(3200,650).pose,teeth=at(6300,670).pose;
    if(power<ExtraPower1||power>ExtraPower4||teeth<ExtraTeeth1||teeth>ExtraTeeth4)return false;
    m.click(6340,true,false,670,500);
    if(!played(ExtraSweat2,6340,7800,670))return false;
    // Rapid wheel input only extends the normal jump/slide; retired cues 07
    // and 14 cannot be queued from their old menu slots either.
    if(extraMenu[7]||extraMenu[14])return false;
    for(int d:{-120,120}){
        m.reset();at(0);
        for(Ms t:{20u,100u,180u}){m.wheel(t,d);at(t);}
        bool pant=false,run=false;
        for(Ms t=190;t<2200;t+=16){
            const int p=at(t).pose;
            pant|=p==ExtraPant||p==ExtraPuff;
            run|=(p>=Step1&&p<=Step4)||(p>=Push1&&p<=Push4)||(p>=Stride1&&p<=Stride4);
        }
        if(pant||run||at(2200).pose!=Idle)return false;
    }
    for(int removed:{7,14}){
        m.reset();at(0);m.playExtra(removed);
        for(Ms t=16;t<2000;t+=16)if(at(t).pose!=Idle)return false;
    }
    m.reset();at(0);at(12,775);
    if(at(117,775).pose!=ExtraBrake)return false;
    m.reset();at(0);bool startled=false;
    for(Ms t=15;t<2000;t+=16)startled|=at(t,1340).pose==ExtraStartle;
    if(startled)return false;
    m.reset();at(0,1919);if(!played(ExtraWall,20,1400,1919))return false;
    m.reset();at(0,0,0);if(!played(ExtraPeek7,20,4100,0,0))return false;
    m.reset();at(0,0,0);m.playExtra(Stretch);
    if(!played(Stretch12,20,3400,0,0))return false;
    m.reset();at(0,1918,3);m.playExtra(WakeSlowly);
    if(played(ExtraPeek7,16,20000,1918,3)||at(21500,1918,3).delay)return false;
    m.reset();const auto origin=at(0);
    for(int i=1;i<=12;++i){
        auto v=at(i*16,600+i);
        if(v.pose!=ExtraGaze0||v.x!=origin.x||v.y!=origin.y)return false;
    }
    m.reset();
    int frozen=0;
    constexpr double tau=6.283185307179586;
    for(int t=0;t<1500;t+=16){
        auto v=at(t,600+int(std::lround(80*std::cos(tau*t/800))));
        if(t>540){
            if(!frozen)frozen=v.x;
            if(v.x!=frozen||v.angle||v.pose<ExtraGaze0||v.pose>ExtraGaze7)return false;
        }
    }
    // Drawing circles (even small or imperfect ones) moves the body with the
    // cursor instead of parking it in a gaze hold before the two-lap dizzy cue.
    for(int radius:{10,25,45}){
        m.reset();
        int lx=0,ly=0,hold=0,maxHold=0;
        for(int t=0;t<=3000;t+=16){
            const double a=tau*double(t)/800.;
            const int px=600+int(std::lround(radius*std::cos(a)));
            const int py=500+int(std::lround(radius*std::sin(a)));
            const auto v=at(t,px,py);
            if(t>=1200){
                if(v.x==lx&&v.y==ly)hold+=16;else hold=0;
                maxHold=std::max(maxHold,hold);
            }
            lx=v.x;ly=v.y;
        }
        if(maxHold>64)return false;
    }
    // Move slowly onto the body, flick away fast, then add landing jitter:
    // the body must follow promptly instead of re-locking near its old spot.
    m.reset();const auto parked=at(0,600,500);
    int mx=600;
    for(Ms t=16;t<=288;t+=16){--mx;at(t,mx);}
    if(at(288,mx).x!=parked.x)return false;
    for(int i=1;i<=5;++i){
        mx+=(1050-582)/5;
        const auto v=at(288+i*16,mx);
        if(v.pose>=ExtraGaze0&&v.pose<=ExtraGaze7)return false;
    }
    for(Ms t=384;t<=700;t+=16){
        mx=1050+((t/32)%2?2:-1);
        const auto v=at(t,mx);
        if(t<604&&(v.pose>=ExtraGaze0&&v.pose<=ExtraGaze7))return false;
        if(t>=604&&std::hypot(double(v.x-mx),double(v.y-500))>60.)return false;
    }
    m.reset();int px=0,py=0;
    for(int t=0;t<=1680;t+=16){
        const double a=tau*t/840;
        px=600+int(std::lround(81*std::cos(a)));py=500+int(std::lround(38*std::sin(a)));
        at(t,px,py);
    }
    if(!played(ExtraSeat3,1696,4100,px,py))return false;
    m.reset();at(0);
    for(int t:{0,4000}){
        for(int i=1;i<=6;++i)at(t+80*i,600+(i%2)*100);
        if(!played(t?int(ExtraPinbrace8):int(Finger7),t+500,t+2100))return false;
    }
    m.reset();at(0);at(14000);at(65000,601);
    if(!played(ExtraDrowsy,65016,69000,601))return false;
    // Repeated stops must reach every ambient action at the appropriate hour.
    m.seed(2317);
    for(bool dark:{false,true}){
        m.night(dark);int seen=0;
        for(int i=0;i<400;++i){
            m.reset();at(0);
            bool longLook=false;
            for(Ms t=3000;t<7850;t+=80){
                int p=at(t).pose;
                if(p==ExtraExhale)seen|=1;
                if(p==ExtraScratch)seen|=2;
                if(p==ExtraPatA)seen|=4;
                if(p==ExtraPick)seen|=8;
                if(p==ExtraOneleg)seen|=16;
                if(p==ExtraTrip)seen|=32;
                if(t==4600)longLook=p==Glance;
                if(p==Glance&&t==6040&&longLook)seen|=64;
            }
        }
        if(seen!=(dark?127:126))return false;
    }
    return true;
}
}
