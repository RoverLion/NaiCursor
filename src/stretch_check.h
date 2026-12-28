#pragma once
#include "motion.h"

namespace pet {
// Called only by --check on both platforms. Simulate a work session without
// generating device events or waiting an hour on the user's desktop.
inline bool checkStretch(){
    Motion m;
    const auto sample=[&](Ms t,int x=400){
        return m.frame(t,x,400,52,{0,0,1280,800},false);
    };
    m.setExpanded(true);
    m.setExtras(true,true,false);
    sample(0);
    m.perform(Motion::stretchAction);
    if(sample(20).pose!=Idle)return false;

    m.enableStretch(true);
    for(unsigned step:{7u,16u,33u}){
        m.reset();
        auto start=sample(0);
        m.perform(Motion::stretchAction);
        unsigned mask=0;
        bool rested=false;
        for(unsigned t=0;t<4400;){
            const auto v=sample(t+20);
            if(!v.delay||v.x!=start.x||v.y!=start.y||v.angle||v.mirror!=start.mirror)return false;
            if(v.pose>=Stretch1&&v.pose<=Stretch13)mask|=1u<<(v.pose-Stretch1);
            else if(v.pose!=Idle)return false;
            if(v.pose==Stretch7&&v.delay>500)rested=true;
            if(t>=2440&&t<3560&&(v.pose<Stretch10||v.pose>Stretch13))return false;
            t+=v.delay==View::Animate?step:v.delay;
        }
        if(!rested||mask!=(1u<<(Stretch13-Stretch1+1))-1)return false;
        if(sample(4420).pose!=Sit1||sample(5300).pose!=Sit)return false;
        for(unsigned t=12020;t<13500;t+=step)sample(t);
        if(sample(13500).pose!=Sleep||sample(14000).delay)return false;
        m.perform(Motion::stretchAction);
        if(sample(14100).pose!=Doze3||sample(14300).pose!=Stretch1)return false;
    }
    for(int event=0;event<4;++event){
        m.reset();sample(0);
        m.perform(Motion::stretchAction);
        sample(10);
        const auto rub=sample(2500);
        if(rub.pose!=Stretch11)return false;
        if(event==1)m.click(2510,true,true,400,400);
        if(event==2)m.wheel(2510,-120);
        if(event==3)m.action(2510,Call,525);
        const auto next=sample(2510,event==0?460:400);
        if(next.pose>=Stretch1||next.prev!=rub.pose||next.mix==255)return false;
        if(event==1&&sample(2530,450).pose!=Grab)return false;
    }
    m.reset();sample(0);
    constexpr Ms gap=7200000;
    sample(10,401);
    sample(gap,400);
    if(sample(gap+3000).pose!=Sit1)return false;
    for(unsigned i=1;i<=120;++i)sample(gap+30000*i,400+int(i%2));
    constexpr Ms due=gap+3600000;
    if(sample(due+2999).pose!=Idle||sample(due+3000).pose!=Stretch1)return false;
    if(sample(due+5500).pose!=Stretch11||sample(due+5510,410).pose>=Stretch1)return false;
    if(sample(due+8510,410).pose!=Sit1)return false;
    m.reset();m.enableStretch(false);sample(0);
    m.perform(Motion::stretchAction);
    return sample(10).pose==Idle;
}
}
