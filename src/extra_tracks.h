#pragma once
// TailCursor · RoverLion. Reviewed cues are shared by the live triggers and
// menu previews. All timing is in ms, placement is in a 144 px sprite.
#include "poses.h"
#include <algorithm>
#include <cstdint>

namespace pet::scenes {
enum Id {
    Stopped=0,
    QuickStop, DoublePunch, HeavyPunch, HardPush, EyeFollow, Circles, WheelSprint, AtEdge,
    Reversals, CrossArms, RapidClicks, ShakeAgain, Corner, LeapAfter, Stretch,
    Yawn, WakeSlowly, Scratch, BellyPats, Caught, Balance, Trip, LongGlance
};
struct Key {
    int frame;
    unsigned duration,fade;
    int dx=0,dy=0,angle=0;
};
struct Clip {
    const Key* keys=nullptr;
    int count=0;
    unsigned length=0;
    template<int N> constexpr Clip(const Key (&a)[N]):keys(a),count(N){
        for(auto k:a)length+=k.duration;
    }
    constexpr Clip()=default;
    constexpr unsigned at(int index) const {
        unsigned t=0;
        for(int i=0;i<index&&i<count;++i)t+=keys[i].duration;
        return t;
    }
    constexpr int find(int frame) const {
        for(int i=0;i<count;++i)if(keys[i].frame==frame)return i;
        return 0;
    }
};

inline constexpr Key kQuickStop[]={
    {Step1,60,60},{Stride1,60,60,0,-3},{Step2,60,60},{Stride2,60,60},{Step3,60,60},
    {Stride3,60,60,0,-3},{Step4,60,60},{Stride4,60,60},{ExtraBrake,140,100,15,0,-3},
    {ExtraBrake,160,140,26,0,1},{ExtraBalance,140,120,14},{ExtraCatch,120,100,2},
    {ExtraSteady,160,100,1},{Sit1,140,100},{Idle,260,120},
};
inline constexpr Key kDoublePunch[]={
    {Strike1,40,40},{Strike2,60,40,2},{Tap,80,40,4},{Strike2,40,40,1},{ExtraCoil,60,40},
    {ExtraSecond,60,40,5},{ExtraLunge,120,60,9},{ExtraSecond,60,60,4},{ExtraCoil,80,60},
    {ExtraFists,100,80},{Strike1,80,60},{Hold1,100,80},{Idle,260,120},
};
inline constexpr Key kHeavyPunch[]={
    {Strike1,40,40},{Strike2,60,40,2},{Tap,80,40,4},{Strike2,40,40,1},{Strike1,80,60},
    {ExtraFists,120,100,-1},{ExtraCharge,180,120,-7},{ExtraCharge,780,100,-7},{ExtraCoil,60,60,-4},
    {ExtraSecond,60,60,8},{ExtraLunge,160,60,14},{ExtraSecond,120,80,8},{ExtraCoil,100,80,3},
    {ExtraFists,100,80},{Strike1,80,60},{Hold1,100,80},{Idle,260,120},
};
inline constexpr Key kHardPush[]={
    {Grab,100,100},{Push1,100,60},{Drive3,100,60},{Push2,100,60},{Drive4,100,60},{Push3,100,60},
    {Drive1,100,60},{Push4,100,60},{Drive2,100,60},{ExtraPower1,180,70,6},{ExtraPower2,180,70,13},
    {ExtraPower3,180,70,6},{ExtraPower4,180,70,14},{ExtraPower1,180,70,6},{ExtraPower2,180,70,13},
    {ExtraPower3,180,70,6},{ExtraPower4,180,70,14},{ExtraTeeth1,180,70,2},{ExtraTeeth2,180,70,10},
    {ExtraTeeth3,180,70},{ExtraTeeth4,180,70,10},{ExtraTeeth1,180,70,2},{ExtraTeeth2,180,70,10},
    {ExtraTeeth3,180,70},{ExtraTeeth4,180,70,10},{ExtraTrip,160,120,-1},{ExtraCatch,180,120,5},
    {ExtraSteady,180,140,4},{Sit1,160,120,3},{ExtraSweat1,200,120},{ExtraSweat2,340,140},
    {ExtraSweat1,200,120},{Hold1,140,120},{Idle,260,120},
};
inline constexpr Key kEyeFollow[]={
    {ExtraGaze0,460,60},{ExtraGaze1,400,60},{ExtraGaze2,260,60},{ExtraGaze3,180,60},
    {ExtraGaze4,180,60},{ExtraGaze5,180,60},{ExtraGaze6,260,60},{ExtraGaze7,400,60},
    {ExtraGaze0,460,60},{Idle,260,120},
};
inline constexpr Key kCircles[]={
    {ExtraGaze0,100,75},{ExtraGaze1,100,75},{ExtraGaze2,100,75},{ExtraGaze3,100,75},
    {ExtraGaze4,100,75},{ExtraGaze5,100,75},{ExtraGaze6,100,75},{ExtraGaze7,100,75},
    {ExtraGaze0,100,75},{ExtraGaze1,100,75},{ExtraGaze2,100,75},{ExtraGaze3,100,75},
    {ExtraGaze4,100,75},{ExtraGaze5,100,75},{ExtraGaze6,100,75},{ExtraGaze7,100,75},{Stretch1,100,80},
    {ExtraPinspin2,80,80},{ExtraPinspin3,80,80},{ExtraPinspin4,80,80},{ExtraPinspin5,100,100},
    {ExtraPinspin6,140,100},{ExtraPinspin7,160,120},{ExtraPinspin6,100,100},{ExtraPinspin8,140,100},
    {ExtraSpin9,120,100},{ExtraSpin10,100,100},{ExtraShift2,80,80},{ExtraSpin11,80,80},
    {ExtraShift3,80,80},{ExtraSpin12,80,80},{ExtraSeat1,120,80},{ExtraSeat2,140,100},
    {ExtraSeat3,200,60},{ExtraSeat4,160,100},{ExtraSeat6,180,120},{ExtraSeat7,160,60},
    {ExtraSeat8,240,60},{ExtraSeat9,100,80},{ExtraSeat10,100,100},{ExtraSeat11,100,100},
    {ExtraSeat12,240,100},{ExtraShift6,140,100},{ExtraShift7,120,100},{ExtraShift8,100,100},
    {ExtraShift9,80,80},{ExtraShift10,100,100},{Lower1,100,100},{Sit2,100,100},{ExtraShift11,100,100},
    {ExtraShift12,120,120},{Idle,260,120},
};
inline constexpr Key kWheelSprint[]={
    {Crouch,100,80},{Arc1,80,60,0,-8},{Launch,100,80,0,-16},{Step1,40,40,0,-17},{Stride1,40,40,0,-19},
    {Step2,40,40,0,-20},{Stride2,40,40,0,-19},{Step3,40,40,0,-17},{Stride3,40,40,0,-15},
    {Step4,40,40,0,-14},{Stride4,40,40,0,-15},{Step1,40,40,0,-17},{Stride1,40,40,0,-19},
    {Step2,40,40,0,-20},{Stride2,40,40,0,-19},{Step3,40,40,0,-17},{Stride3,40,40,0,-15},
    {Step4,40,40,0,-14},{Stride4,40,40,0,-15},{Step1,40,40,0,-17},{Stride1,40,40,0,-19},
    {Step2,40,40,0,-20},{Stride2,40,40,0,-19},{Step3,40,40,0,-17},{Stride3,40,40,0,-15},
    {Step4,40,40,0,-14},{Stride4,40,40,0,-15},{Arc2,100,80,0,-4},{Land,100,80},{ExtraCatch,120,100},
    {ExtraPant,300,100},{ExtraPuff,260,160,2,0,2},{ExtraPant,260,160},{ExtraPuff,280,160,1,0,1},
    {ExtraPant,360,160},{Sit1,160,120},{Idle,260,120},
};
inline constexpr Key kAtEdge[]={
    {Step1,60,60},{Stride1,60,60},{Step2,60,60},{Stride2,60,60},{Step3,60,60},{Stride3,60,60},
    {Step4,60,60},{Stride4,60,60},{Grab,100,100},{ExtraShove,160,120},{ExtraWall,240,180},
    {ExtraWall,460,120,0,0,-1},{ExtraWall,320,160},{ExtraShove,160,140},{Grab,120,120},
    {Guard2,140,120},{Guard1,140,100},{Hold1,140,120},{Idle,260,120},
};
inline constexpr Key kReversals[]={
    {ExtraGaze0,340,100},{ExtraGaze4,340,100},{ExtraGaze0,340,100},{ExtraGaze4,340,100},
    {ExtraGaze0,340,100},{ExtraGaze4,340,100},{ExtraGaze0,340,100},{Idle,260,100},
};
inline constexpr Key kCrossArms[]={
    {Stretch1,100,80},{ExtraPinspin2,100,80},{ExtraPinbrace1,100,80},{ExtraPinbrace2,100,80},
    {ExtraPinbrace3,120,100},{ExtraPinbrace4,1060,120},{ExtraPinbrace3,140,120},
    {ExtraPinbrace2,120,100},{ExtraPinbrace1,120,100},{ExtraPinspin2,120,100},{Stretch1,120,100},
    {Idle,260,120},
};
inline constexpr Key kRapidClicks[]={
    {Strike2,60,40},{Tap,100,40,4},{ExtraCoil,60,60},{ExtraSecond,100,40,5},{Strike2,60,40},
    {Tap,100,40,4},{ExtraCoil,60,60},{ExtraSecond,100,40,5},{Strike2,60,40},{Tap,100,40,4},
    {ExtraCoil,60,60},{ExtraSecond,100,40,5},{Strike2,60,40},{Tap,100,40,4},{ExtraCoil,60,60},
    {ExtraSecond,100,40,5},{ExtraCoil,100,80},{ExtraFists,120,100},{Strike1,120,80},
    {ExtraSore0,240,140,4},{ExtraWave,120,80,3},{ExtraLoose,140,100,5},{ExtraWave,120,80,3},
    {ExtraLoose,140,100,5},{ExtraWave,120,80,3},{ExtraLoose,140,100,5},{ExtraSore0,300,120,4},
    {ExtraDroop,380,160},{Idle,260,120},
};
inline constexpr Key kShakeAgain[]={
    {ExtraPinreturn3,120,100},{ExtraPinreturn2,120,100},{ExtraPinbrace5,120,120},
    {ExtraPinbrace6,120,100},{ExtraPinbrace7,160,100},{ExtraPinbrace8,1080,80},
    {ExtraPinbrace7,160,100},{ExtraPinbrace6,120,100},{ExtraPinbrace5,140,120},
    {ExtraPinreturn2,120,120},{ExtraPinreturn3,120,100},{Idle,260,120},
};
inline constexpr Key kCorner[]={
    {ExtraGaze0,200,60},{Step1,80,80},{Stride1,80,80},{Step2,80,80},{Stride2,80,80},{Step3,80,80},
    {Stride3,80,80},{Step4,80,80},{Stride4,80,80},{ExtraPeek1,200,0},{ExtraPeek2,200,140},
    {ExtraPeek3,140,100},{ExtraPeek4,180,100},{ExtraPeek5,160,100},{ExtraPeek6,240,120},
    {ExtraPeek7,420,140},{ExtraPeek6,140,100},{ExtraPeek5,340,100},{ExtraPeek6,120,100},
    {ExtraPeek7,440,120},{ExtraPeek6,140,120},{ExtraPeek5,140,100},{ExtraPeek4,140,100},
    {ExtraPeek3,140,100},{ExtraPeek2,140,100},{ExtraPeek1,180,100},{Stride3,80,80},{Step4,80,80},
    {Stride4,80,80},{Step1,80,80},{Stride1,80,80},{Step2,80,80},{Stride2,80,80},{Step3,80,80},
    {Idle,220,130},
};
inline constexpr Key kLeapAfter[]={
    {ExtraGaze0,100,60},{ExtraStartle,320,100},{Crouch,120,100},{Step1,60,60,0,-4},{Stride1,60,60},
    {Step2,60,60},{Stride2,60,60},{Step3,60,60,0,-4},{Stride3,60,60},{Step4,60,60},{Stride4,60,60},
    {ExtraCatch,180,120},{Sit1,180,120},{Idle,260,120},
};
inline constexpr Key kYawn[]={
    {ExtraGaze2,280,80},{ExtraDroop,520,140},{ExtraInhale,180,120},{ExtraExhale,400,140},
    {ExtraExhale,560,360,-3,-1,-3},{ExtraExhale,260,260,-1,0,-1},{ExtraExhale,200,200},
    {ExtraInhale,180,120},{ExtraDroop,660,140},{Idle,260,180},
};
inline constexpr Key kWakeSlowly[]={
    {Sit1,135,130},{Sit2,112,110},{Lower1,98,98},{Lower2,89,89},{Lower3,94,94},{Lower4,118,118},
    {Sit,350,150},{Reach1,145,145},{Reach2,120,120},{Reach3,102,102},{Reach4,97,97},
    {Doze1,101,101},{Doze2,112,112},{Doze3,128,128},{Doze4,144,144},{Sleep,480,171},
    {Doze4,200,180},{Doze3,160,160},{Doze2,160,160},{Doze1,140,140},{Reach4,120,120},{Reach3,140,140},
    {Reach2,140,140},{Reach1,160,160},{Sit,620,180},{Lower4,120,120},{Lower3,100,100},{Lower2,100,100},
    {Lower1,100,100},{Sit2,120,120},{Sit1,140,140},{ExtraDrowsy,500,160},{Hold1,160,120},
    {ExtraInhale,160,120},{ExtraEye1,240,100},{ExtraEye2,160,120},{Stretch10,140,120},
    {Stretch11,120,110},{Stretch12,140,120},{Stretch13,140,120},{Stretch10,120,100},
    {ExtraEye2,140,120},{ExtraEye1,180,120},{ExtraInhale,160,120},{ExtraDrowsy,260,120},{Idle,260,140},
};
inline constexpr Key kScratch[]={
    {ExtraGaze4,320,80},{Idle,260,100},{ExtraScratch,300,120},{ExtraScratch2,120,100},
    {ExtraScratch,140,100},{ExtraScratch2,120,100},{ExtraScratch,300,120},{ExtraScratch2,140,100},
    {ExtraScratch,200,120},{Idle,240,120},{ExtraGaze4,440,80},{ExtraGaze0,340,100},{Idle,260,100},
};
inline constexpr Key kBellyPats[]={
    {ExtraGaze2,300,80},{Hold1,100,100},{ExtraPatA,360,120},{ExtraPatB,160,80},{ExtraPatA,180,100},
    {ExtraPatB,160,80},{ExtraPatA,380,120},{ExtraPatB,220,100},{ExtraPatC,340,140},{Hold3,80,80},
    {Hold2,80,80},{Hold1,80,80},{Idle,260,100},
};
inline constexpr Key kCaught[]={
    {ExtraGaze4,360,80},{ExtraGaze0,320,80},{Idle,180,80},{Hold1,140,100},{ExtraPick,760,120},
    {ExtraPick,240,240,-2,-1,-2},{ExtraPick,360,200},{Hold1,80,60},{ExtraGaze4,560,80},{Idle,260,100},
};
inline constexpr Key kBalance[]={
    {Cheer1,100,100},{Cheer2,120,100},{ExtraOneleg,520,100},{ExtraOneleg,260,240,-5,-1,-4},
    {ExtraOneleg,300,300,7,2,6},{ExtraOneleg,240,240,-5,-1,-4},{ExtraOneleg,240,240,2,0,2},
    {ExtraOneleg,360,220},{Cheer2,120,100},{Cheer1,120,100},{Idle,260,140},
};
inline constexpr Key kTrip[]={
    {Sit1,140,140},{Sit2,120,120},{Lower1,100,100},{Lower2,80,80},{Lower3,100,100},{Lower4,120,120},
    {Sit,780,160},{Lower4,120,120},{Lower3,100,100},{Lower2,100,100},{Lower1,100,100},{Sit2,120,120},
    {Sit1,140,140},{ExtraTrip,140,80},{ExtraTrip,120,120,6,-3,5},{ExtraCatch,220,100},{Sit2,120,100},
    {Sit1,140,120},{Idle,260,140},{ExtraGaze4,360,80},{Idle,260,100},
};
inline constexpr Key kLongGlance[]={
    {Hold1,80,80},{Hold2,80,80},{Hold3,80,80},{Hold4,480,80},{Stare,460,0},{Peek,40,40},
    {SideEye,40,40},{Glance,2040,40},{SideEye,60,60},{Peek,80,80},{Stare,540,80},{Hold3,80,80},
    {Hold2,80,80},{Hold1,80,80},{Idle,260,100},
};
inline constexpr Clip clips[]={
    {},
    kQuickStop,
    kDoublePunch,
    kHeavyPunch,
    kHardPush,
    kEyeFollow,
    kCircles,
    kWheelSprint,
    kAtEdge,
    kReversals,
    kCrossArms,
    kRapidClicks,
    kShakeAgain,
    kCorner,
    kLeapAfter,
    {}, // The hourly stretch has its own clock.
    kYawn,
    kWakeSlowly,
    kScratch,
    kBellyPats,
    kCaught,
    kBalance,
    kTrip,
    kLongGlance,
};

constexpr bool validClips(){
    for(int id=QuickStop;id<=LongGlance;++id){
        if(id==Stretch)continue;
        const Clip c=clips[id];
        if(!c.count||c.keys[c.count-1].frame!=Idle)return false;
        for(int i=0;i<c.count;++i){
            const Key& k=c.keys[i];
            if(k.frame<0||k.frame>=poseCount||!k.duration||k.fade>k.duration)return false;
        }
    }
    return true;
}
static_assert(validClips());

struct Playback {
    using Time=std::uint64_t;
    int id=Stopped;
    Time start=0;
    int first=0;
    bool preview=false;
    Time elapsed(Time now) const {
        return now<start?0:now-start;
    }
    Time end() const {
        return start+clips[id].length-clips[id].at(first);
    }
    // Return the next wake-up interval. Static holds do not repaint at
    // display rate. Offsets are applied by the same dampers as normal input.
    unsigned sample(Time now,int& pose,double& fraction,double& x,double& y,double& angle) const {
        const auto& seq=clips[id];
        auto t=elapsed(now);
        for(int i=first;i<seq.count;++i){
            const auto& k=seq.keys[i];
            if(t>=k.duration){t-=k.duration;continue;}
            pose=k.frame;
            const bool repeated=i>first&&k.frame==seq.keys[i-1].frame;
            const double a=k.fade&&t<k.fade?double(t)/k.fade:1.;
            fraction=repeated?1.:a*a*(3-2*a);
            x=-k.dx/144.;y=-k.dy/144.;angle=k.angle;
            return t<k.fade?1:unsigned(k.duration-t);
        }
        return 0;
    }
};
}
