#pragma once
// TailCursor motion engine · Copyright (c) RoverLion
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include "pose_names.h"

namespace pet {
using Ms = std::uint64_t;
enum Pose { Idle, Step1, Step2, Step3, Step4, Tap, Grab, Call, Sit, Sleep, Dizzy, Jump,
            Crouch, Launch, Slide, Land, Push1, Push2, Push3, Push4, Grin, Chuckle,
            LaughUp, LaughPeak, LaughBack, LaughOpen, LaughForward, LaughFold,
            Stare, Peek, SideEye, Glance, Guard, Sit1,Sit2,Sit3,Sit4,Lie1,Lie2,Lie3,Lie4,
            Hear1,Hear2,Hear3,Hear4,Slap,Temples,Crown,Fold,Stagger,Topple,Back,Side,
            Cheer1,Cheer2,Cheer3,Cheer4,Hold1,Hold2,Hold3,Hold4,
            Guard1,Guard2,Guard3,
            Finger1,Finger2,Finger3,Finger4,Finger5,Finger6,Finger7,Finger8,
            Sway1,Sway2,Sway3,Sway4,Sway5,Sway6,
            Roar1,Roar2,Roar3,Roar4,
            Roll1,Roll2,Roll3,Roll4,
            Stride1,Stride2,Stride3,Stride4,
            Drive1,Drive2,Drive3,Drive4,
            Strike1,Strike2,
            Arc1,Arc2,Return1,Return2,Return3,Return4,
            SitUp1,SitUp2,SitUp3,SitUp4,Bob1,Bob2,Bob3,Bob4,Bob5,Bob6,
            Lower1,Lower2,Lower3,Lower4,Reach1,Reach2,Reach3,Reach4,Doze1,Doze2,Doze3,Doze4,
            Stretch1,Stretch2,Stretch3,Stretch4,Stretch5,Stretch6,Stretch7,
            Stretch8,Stretch9,Stretch10,Stretch11,Stretch12,Stretch13 };
static_assert(Stretch13+1==poseCount);
struct Rect { int l,t,r,b; };
struct View {
    static constexpr unsigned Animate=1;
    int x,y,pose,angle;
    bool mirror;
    unsigned char alpha;
    unsigned delay; // Animate, milliseconds to next idle event, or 0 to sleep.
    int prev;
    unsigned char mix;
    unsigned char turn=255;
};

class Motion {
    static constexpr double pi=3.141592653589793;
    static constexpr int gestureLength=2120;
    Ms laughDuration() const {return transitions?5750:5000;}
    static constexpr Ms noLaugh=~Ms(0);
    static constexpr Ms workHour=60*60*1000;
    Ms lastInput=noLaugh,workMs=0,stretchAt=noLaugh;
    bool stretchPack=false;
    std::minstd_rand rng{1};
    bool laughPack=false,lookPack=false,checked=false;
    bool guardPack=false,restPack=false,hearPack=false,arms=false;
    bool expanded=false,transitions=false,detailedRest=false,manual=false;
    double pace=0,strokeX=0,strokeY=0,priorX=0,priorY=0,sideVelocity=0,load=0;
    int anchorX=0,anchorY=0;
    Ms coolDown=0,gripAt=0;
    Ms heardAt=noLaugh,chargeUntil=0,riseAt=0,riseEnd=0,turned=0,holdAt=0;
    bool turning=false;
    int wakeStage=0, wakeStride=1;
    double raised=0;
    int queued=0;
    Ms laughAt=noLaugh,glanceAt=noLaugh;
    double x=0,y=0,step=0,side=-1,leg=0,effort=0,lift=0,shift=0,lean=0,alpha=255;
    int lastX=0,lastY=0,targetSide=-1,dir=0,turns=0,downX=0,downY=0;
    bool fresh=true,held=false,dragging=false,mirror=false;
    Ms before=0,active=0,lastTurn=0,began=0,until=0,stepUntil=0,recover=0;
    int effect=Idle,scroll=0,pendingWheel=0;
    Ms wheelDue=0;
    Ms scrollStart=0,release=0;
    double intensity=0;
    int pose=Idle,prev=Idle;
    Ms changed=0;
    unsigned blend=0;

    static int clampAxis(int a,int b,int radius,int z){
        if(b-a<radius*2)return a+(b-a)/2;
        return std::clamp(z,a+radius,b-radius);
    }
    static double smooth(double u){
        u=std::clamp(u,0.,1.);
        return u*u*(3-2*u);
    }
    static bool gait(int p){return (p>=Step1&&p<=Step4)||(p>=Push1&&p<=Push4)||
                                  (p>=Stride1&&p<=Drive4);}
    int stepPose(bool push) const {
        if(!expanded)return (push?Push1:Step1)+int(step);
        // Alternate contacts and passing poses, with a separate cycle for load.
        constexpr int run[]={Step1,Stride1,Step2,Stride2,Step3,Stride3,Step4,Stride4};
        constexpr int pushCycle[]={Push1,Drive3,Push2,Drive4,Push3,Drive1,Push4,Drive2};
        return (push?pushCycle:run)[int(2*step)%8];
    }
    static void ease(double& v,double target,double dt,double tau,double epsilon=.002){
        v+=(target-v)*(1-std::exp(-dt/tau));
        if(std::abs(target-v)<epsilon)v=target;
    }
    void turnToPointer(double dt){
        // Critically damped turn. A second reversal inherits the current
        // velocity, and a long idle gap cannot advance a new turn by 50 ms.
        if(side==targetSide&&sideVelocity==0)return;
        if(sideVelocity==0)dt=std::min(dt,16.);
        const double w=dragging?1./24.:1./32.;
        const double d=side-targetSide, impulse=sideVelocity+w*d, decay=std::exp(-w*dt);
        side=targetSide+(d+impulse*dt)*decay;
        sideVelocity=(sideVelocity-impulse*w*dt)*decay;
        if(std::abs(side-targetSide)<.002&&std::abs(sideVelocity)<.0001){
            side=targetSide;sideVelocity=0;
        }
    }
    void activity(Ms now){
        active=now;checked=false;laughAt=glanceAt=heardAt=stretchAt=noLaugh;manual=false;
    }
    // Use the input events already delivered by the two clients. Pauses,
    // suspended sessions and long gaps must not count as time at the mouse.
    void mouseWork(Ms now){
        if(!stretchPack)return;
        if(now>=lastInput && now-lastInput<60000)
            workMs=std::min(workHour,workMs+(now-lastInput));
        lastInput=now;
    }
    void startStretch(Ms ready){
        stretchAt=ready;
        workMs=0;lastInput=noLaugh;
    }
    // A stroke must reverse through at least 120 degrees. Sub-threshold
    // vibrations, circular motion, drags and slow changes of direction do not count.
    void shake(Ms now,int dx,int dy,int size){
        if(!expanded)return;
        if(held||now<coolDown||now-active>260){
            strokeX=strokeY=0;turns=0;
            if(held||now<coolDown)return;
        }
        if(strokeX*dx+strokeY*dy<0)strokeX=strokeY=0;
        strokeX+=dx;strokeY+=dy;
        const double distance=std::hypot(strokeX,strokeY);
        if(distance<std::clamp(size*.64,48.,85.))return;
        const double dot=(priorX*strokeX+priorY*strokeY)/distance;
        if(!turns||now-lastTurn>235)turns=1;
        else if(dot<-.5)++turns;
        else if(dot<.5)turns=1;
        else {strokeX=strokeY=0;return;}
        lastTurn=now;priorX=strokeX/distance;priorY=strokeY/distance;
        strokeX=strokeY=0;
        if(turns>=5){turns=0;action(now,Finger1,gestureLength);}
    }
    int gesture(Ms t)const{
        // Turn first, then extend once. Finger4 is higher than Finger5 and
        // Finger8 changes the scale of the whole body, so neither is a tween.
        if(transitions&&t<160)return t<75?Return3:Return2;
        if(t<230)return Finger1;
        if(t<300)return Finger2;
        if(t<375)return Finger3;
        if(t<450)return Finger5;
        if(t<540)return Finger6;
        if(t<1200)return Finger7;
        if(t<1300)return Finger6;
        if(t<1390)return Finger5;
        if(t<1480)return Finger3;
        if(t<1580)return Finger2;
        if(t<1690)return Finger1;
        if(!transitions)return t<1890?Finger1:Idle;
        return t<1780?Return1:t<1880?Return2:t<1990?Return3:Return4;
    }
    int swing(Ms t,double& angle,double& slide,double& rise) const {
        if(!expanded){
            constexpr int cycle[]={Hear2,Hear3,Hear2,Hear4};
            return t<150||t>=2250?Hear1:cycle[((t-150)/150)%4];
        }
        const int low=transitions?Bob1:Sway1;
        if(t<150)return t<75?Hear1:low;
        if(t>=2550)return t<2625?low:Hear1;
        const double phase=(double(t-150)-30.)*2*pi/600.;
        const double wave=std::sin(phase);
        // Let the raised arms lead. Keep the feet planted under the hips.
        angle=2.1*wave;slide=-.016*wave;rise=-.004*wave*wave;
        constexpr int cycle[]={Bob2,Bob3,Bob4,Bob4,Bob3,Bob2,Bob5,Bob6,Bob6,Bob5};
        constexpr int legacy[]={Sway2,Sway3,Sway3,Sway3,Sway2,Sway2,Sway5,Sway5,Sway5,Sway2};
        return (transitions?cycle:legacy)[((t-150)/60)%10];
    }
    int laughPose(Ms elapsed,double& angle)const{
        // The second laugh loses balance. The roll ends seated instead of
        // snapping directly from the ground to a standing silhouette.
        struct Key { unsigned end;int frame; };
        if(expanded){
            // Breath, two uneven belly-laughs, clutch head, double over,
            // topple and rock back to a seated pose. Keys are real renders.
            static constexpr Key acting[]={
                {80,Hold2},{160,Hold4},{270,Grin},{345,Chuckle},{425,Roar1},
                {505,LaughUp},{590,LaughPeak},{675,Roar2},{740,LaughPeak},
                {815,LaughOpen},{890,Roar3},{970,LaughFold},{1060,Roar4},
                {1140,LaughFold},{1220,LaughForward},{1290,LaughOpen},{1390,Slap},
                {1470,LaughOpen},{1550,Temples},{1690,Crown},{1790,Temples},
                {1940,Crown},{2030,Temples},{2120,LaughOpen},{2200,LaughForward},
                {2280,Roar3},{2370,LaughFold},{2500,Roar4},{2580,Fold},
                {2670,Roar4},{2760,LaughFold},{2850,Roar3},{2920,LaughForward},
                {3000,LaughOpen},{3080,Roar1},{3170,LaughUp},{3250,LaughPeak},
                {3370,Roar2},{3470,Roll1},{3570,Stagger},{3680,Roll2},
                {3770,Topple},{3870,Roll3},{4000,Roll4},{4160,Back},{4260,Roll4},
                {4380,Side},{4490,Roll4}
            };
            const double breathing=std::sin(pi*double(elapsed)/laughDuration())*
                (1.-smooth((double(elapsed)-4300.)/550.));
            angle=breathing*((elapsed<3600?2.6:4.8)*std::sin(elapsed*.033)+1.5*std::sin(elapsed*.012));
            for(auto k:acting)if(elapsed<k.end)return k.frame;
            if(!transitions)return elapsed<4610?Roll3:elapsed<4740?Roll2:elapsed<4870?Sit4:Sit;
            // Rock up on the hips, plant a palm, lower the feet and relax.
            // Stay seated instead of borrowing the lean into the sleeping pose.
            constexpr Key settle[]={{4680,Roll3},{4850,SitUp1},{5060,SitUp2},
                                    {5280,SitUp3},{5520,SitUp4}};
            for(auto k:settle)if(elapsed<k.end)return k.frame;
            return Sit;
        }
        static constexpr Key sequence[]={
            {170,Grin},{275,Chuckle},{380,LaughUp},{690,LaughPeak},{825,LaughBack},
            {960,LaughOpen},{1070,LaughForward},{1210,LaughFold},{1360,Slap},
            {1510,LaughOpen},{1660,Temples},{2080,Crown},{2210,Temples},
            {2360,LaughOpen},{2510,LaughForward},{2770,Fold},{2900,LaughFold},
            {3030,LaughOpen},{3150,LaughUp},{3460,LaughPeak},{3590,LaughBack},
            {3720,Stagger},{3880,Topple},{4060,Back},{4380,Side},
            {4570,Back},{4810,Topple},{5000,Sit}
        };
        angle=(elapsed<3550?2.3:3.8)*std::sin(elapsed*.037);
        for(auto k:sequence)if(elapsed<k.end)return k.frame;
        return Sit;
    }
    // Deadlines relative to the start of each action. Keep the initial bend
    // slow, transfer weight faster, then ease into the seated / prone holds.
    struct RestKey { int frame; unsigned end; };
    // The wrists reach both eyelids at Stretch10 and stay in contact
    // through two passes. Frame deadlines keep the cadence independent of Hz.
    struct StretchKey { int frame; unsigned end, fade; };
    static constexpr Ms stretchLength=4400;
    static constexpr StretchKey stretchKeys[]={
        {Stretch1,120,100},{Stretch2,260,110},{Stretch3,380,100},
        {Stretch4,520,120},{Stretch5,640,110},{Stretch6,800,110},
        {Stretch7,1740,140},{Stretch6,1920,150},{Stretch5,2060,120},
        {Stretch8,2200,120},{Stretch9,2320,110},{Stretch10,2460,105},
        {Stretch11,2580,120},{Stretch12,2730,135},{Stretch13,2870,130},
        {Stretch10,3000,120},{Stretch11,3120,120},{Stretch12,3270,135},
        {Stretch13,3410,130},{Stretch10,3560,120},{Stretch9,3680,110},
        {Stretch8,3800,105},{Stretch3,3930,110},{Stretch2,4050,100},
        {Stretch1,4160,95},{Idle,stretchLength,120}
    };
    static constexpr int seated=7, asleep=16;
    static constexpr RestKey restKeys[]={
        {Idle,0},{Sit1,135},{Sit2,247},{Lower1,345},{Lower2,434},
        {Lower3,528},{Lower4,646},{Sit,796},
        {Reach1,145},{Reach2,265},{Reach3,367},{Reach4,464},
        {Doze1,565},{Doze2,677},{Doze3,805},{Doze4,949},{Sleep,1120}
    };
    static_assert(restKeys[seated].frame==Sit&&restKeys[asleep].frame==Sleep);
    int restIndex(int p)const{
        if(detailedRest){
            if((p>=SitUp1&&p<=SitUp4)||p==Roll2||p==Topple)return seated;
            if(p==Roll3||p==Roll4||p==Back||p==Side)return asleep-3;
            for(int i=1;i<=asleep;++i)if(restKeys[i].frame==p)return i;
            return 0;
        }
        if(p>=SitUp1&&p<=SitUp4)return 5;
        if(p==Roll4||p==Roll3)return 8;
        if(p==Roll2)return 5;
        if(p==Sleep)return 10;
        if(p==Back||p==Side)return 8;
        if(p==Topple)return 5;
        if(p>=Lie1&&p<=Lie4)return 6+p-Lie1;
        if(p==Sit)return 5;
        if(p>=Sit1&&p<=Sit4)return 1+p-Sit1;
        return 0;
    }
    int restPose(int index)const{
        if(detailedRest)return restKeys[std::clamp(index,0,int(asleep))].frame;
        constexpr int poses[]={Idle,Sit1,Sit2,Sit3,Sit4,Sit,Lie1,Lie2,Lie3,Lie4,Sleep};
        return poses[std::clamp(index,0,10)];
    }
    unsigned wakeInterval()const{
        if(detailedRest)return wakeStride==1?27:19;
        return wakeStride==1?43:30;
    }
    // Walk back along the same pose track from the current depth. A click or
    // wheel gesture can accelerate an existing wake-up without replaying it.
    Ms standUp(Ms now,bool quick){
        if(!restPack)return now;
        if(!wakeStage||(quick&&wakeStride==1)){
            wakeStage=restIndex(pose);
            riseAt=now;
            wakeStride=quick?2:1;
            const int steps=(wakeStage+wakeStride-1)/wakeStride;
            riseEnd=riseAt+Ms(steps)*wakeInterval();
        }
        return std::max(now,riseEnd);
    }
    int scrollPose(Ms now,double& rise,double& slide,double& angle)const{
        const double t=double(now-scrollStart);
        const double tail=double(now>release?now-release:0);
        const double swell=std::min(1.,intensity/4.);
        if(scroll>0){
            // Feet stay planted during anticipation, then launch into a held apex.
            if(t<72)return Crouch;
            const double up=std::min(1.,(t-72)/165.);
            const double down=std::min(1.,tail/170.);
            rise=(.32+.16*swell)*(1-(1-up)*(1-up))*(1-down*down);
            rise+=.027*swell*std::sin((t-72)*.032)*(1-down);
            angle=-6*std::sin(pi*up)+5*std::sin(pi*down);
            if(expanded&&t<126)return Arc1;
            if(tail>166)return expanded&&tail>226?Arc1:Land;
            return tail>92?Jump:Launch;
        }
        const double coast=smooth(t/153.)*(1-smooth(tail/216.));
        slide=(.18+.19*swell)*coast;
        rise=-.092*coast+.058*std::sin(pi*std::min(1.,tail/240.));
        angle=(-10-3*swell)*coast+std::sin(t*.035)*swell*2*coast;
        if(t<68)return Crouch;
        if(expanded&&(t<125||(tail>=110&&tail<180)))return Arc2;
        return tail<110?Slide:Land;
    }
public:
    static constexpr int stretchAction=4;
    void reset(){
        const bool stretch=stretchPack;
        const auto worked=workMs;
        auto saved=rng;bool laughs=laughPack,looks=lookPack;
        bool guard=guardPack,rest=restPack,hear=hearPack,useArms=arms,full=expanded,extra=transitions,fine=detailedRest;
        *this=Motion{};rng=saved;setIdlePacks(laughs,looks);setExtras(guard,rest,hear);setArms(useArms);
        setExpanded(full,extra,fine);
        stretchPack=stretch;workMs=worked;
    }
    void enableStretch(bool enabled){
        stretchPack=enabled;
        if(!enabled){
            lastInput=stretchAt=noLaugh;workMs=0;
            if(queued==Stretch1)queued=0;
        }
    }
    void seed(unsigned value){rng.seed(value);}
    void setExtras(bool guard,bool rest,bool hear){guardPack=guard;restPack=rest;hearPack=hear;}
    void setArms(bool enabled){arms=enabled;}
    void setExpanded(bool enabled,bool extra=true,bool fine=true){
        expanded=enabled;transitions=enabled&&extra;detailedRest=transitions&&fine;
    }
    void perform(int index){
        if(index==0||index==1)preview(index==1);
        else if(index==2)listen();
        else if(index==3&&expanded&&!(effect==Finger1&&before<until))queued=Finger1;
        else if(index==stretchAction&&stretchPack)queued=Stretch1;
    }
    void listen(){if(hearPack)queued=Hear1;}
    void setIdlePacks(bool laughs,bool looks){
        laughPack=laughs;lookPack=looks;
        if(!laughPack)laughAt=noLaugh;
        if(!lookPack)glanceAt=noLaugh;
    }
    void preview(bool laugh){
        if(laugh?laughPack:lookPack)queued=laugh?Grin:Stare;
    }
    void cancelHold(){held=false;dragging=false;}
    void action(Ms now,int which,int duration){
        const Ms ready=standUp(now,true);
        activity(now);scroll=0;recover=0;pendingWheel=0;
        if(which==Finger1)coolDown=now+2500;
        if(which==Call&&arms){
            if(effect!=Call||now>=until){began=ready;chargeUntil=ready+360;raised=0;}
            else chargeUntil=std::max(chargeUntil,now+270);
            effect=Call;until=chargeUntil+255;
            return;
        }
        raised=0;effect=which;began=ready;until=ready+duration;
    }
    void click(Ms now,bool left,bool down,int mx,int my){
        mouseWork(now);
        if(left){
            if(!down&&dragging){
                if(effect!=Call||now>=until){until=0;recover=now+(expanded?168:95);}
                stepUntil=0;
            }
            held=down;dragging=false;
            if(down){downX=mx;downY=my;}
        }
        if(down)action(now,left?Tap:(guardPack?Guard:Jump),left?(expanded?255:220):(guardPack?690:465));
        else activity(now);
    }
    void wheel(Ms now,int delta){
        if(!delta||dragging)return;
        mouseWork(now);
        // A wheel over a system mixer triggers both raw input and Core Audio.
        // Allow the matching volume event to arrive before lowering the arms.
        if(arms&&effect==Call&&now<until){
            if(!pendingWheel)wheelDue=now+45;
            pendingWheel=delta;
            return;
        }
        activity(now);
        const int sign=delta>0?1:-1;
        const double amount=std::min(4.,std::abs(double(delta))/120.);
        if(scroll!=sign||now>=release+156){
            scrollStart=standUp(now,true);scroll=sign;intensity=amount;
            release=scrollStart+265;
        }else{
            intensity=std::min(4.,intensity+amount);
            release=std::max(release,now+110);
        }
        until=0;recover=0;raised=0;
    }
    View frame(Ms now,int mx,int my,int size,Rect bounds,bool /*eco*/){
        if(pendingWheel&&now>=wheelDue){
            const int delta=pendingWheel;
            pendingWheel=0;until=0;
            wheel(now,delta);
        }
        const double dt=double(std::clamp<Ms>(now-before,1,50));
        int dx=mx-lastX,dy=my-lastY;
        const double travel=std::hypot(double(dx),double(dy));
        if(fresh)activity(now);
        else if(dx||dy){
            mouseWork(now);
            const bool previewJitter=manual&&std::hypot(double(mx-anchorX),double(my-anchorY))<=std::max(7.,size*.22)
                &&now<(stretchAt!=noLaugh?stretchAt+stretchLength:
                        laughAt!=noLaugh?laughAt+laughDuration():heardAt!=noLaugh?heardAt+2700:glanceAt+1240);
            if(!previewJitter&&restPack&&!wakeStage&&now>=until&&!scroll&&restIndex(pose)>0){
                standUp(now,false);
            }else if(!restPack&&now-active>=12000&&now>=until&&!scroll)action(now,Jump,420);
            if(now-active>300){leg=0;turns=0;dir=0;}
            if(held&&(std::abs(mx-downX)>4||std::abs(my-downY)>4)){
                if(!dragging){gripAt=now;pace=0;step=0;}
                dragging=true;scroll=0;
            }
            shake(now,dx,dy,size);
            if(dx){
                if(dx*leg<0)leg=0;
                leg+=dx;
                if(std::abs(leg)>size*(dragging?.23:.42)&&
                   (!expanded||dragging||(turns<2&&!(effect==Finger1&&now<until))))
                    targetSide=leg>0?-1:1;
                if(!expanded&&std::abs(leg)>=std::max(56,size) && dir!=(dx>0?1:-1)){
                    dir=dx>0?1:-1;
                    turns=(now-lastTurn<260)?turns+1:1;
                    lastTurn=now;
                    if(turns>=5&&!held&&!(effect==Dizzy&&now<until)){
                        action(now,Dizzy,1180);turns=0;
                    }
                }
            }
            // Rate limit *phase*, never the position. Even a full-screen flick
            // cannot skip a leg pose. During a push only the feet keep stepping.
            if(!previewJitter&&(travel>=2||now<stepUntil||dragging||now-active<95)){
                if(!expanded){
                    if(now>=stepUntil)step=0;
                    const double stride=std::min(travel/size*3.1,dt*(dragging?.013:.015));
                    step=std::fmod(step+stride,4.);
                }else if(now>=stepUntil){
                    pace=0;
                    if(!dragging)step=0;
                }
                stepUntil=now+(expanded&&dragging?126:88);
            }
            if(!previewJitter)activity(now);
        }
        if(queued){
            activity(now);scroll=pendingWheel=0;until=0;recover=stepUntil=0;raised=0;cancelHold();
            const auto ready=standUp(now,true);
            if(queued==Finger1)action(now,Finger1,gestureLength);
            else if(queued==Grin)laughAt=ready;
            else if(queued==Hear1)heardAt=ready;
            else if(queued==Stretch1)startStretch(ready);
            else {holdAt=ready;glanceAt=ready+400;}
            manual=queued!=Finger1;checked=manual;queued=0;
            anchorX=mx;anchorY=my;
        }
        lastX=mx;lastY=my;before=now;
        const auto age=now-active;
        if(!checked&&!held&&age>=3000){
            checked=true;
            const int roll=std::uniform_int_distribution<int>(0,9)(rng);
            if(age<3300){
                if(stretchPack&&workMs>=workHour)startStretch(now);
                else if(laughPack&&roll==0)laughAt=now;
                else if(hearPack&&roll>=4&&roll<=5)heardAt=now;
                else if(lookPack&&roll<=5){
                    holdAt=now;
                    glanceAt=now+std::uniform_int_distribution<int>(1000,4400)(rng);
                }
            }
        }
        const bool laughing=now>=laughAt && now-laughAt<laughDuration();
        const bool stretching=now>=stretchAt && now-stretchAt<stretchLength;
        unsigned stretchWait=0;
        const Ms hearLength=expanded?2700:2400;
        const bool hearing=now>=heardAt && now-heardAt<hearLength;
        const bool standing=glanceAt!=noLaugh&&age<11000;
        const bool looking=standing&&now>=glanceAt&&now-glanceAt<1200;
        if(wakeStage&&now>=riseEnd)wakeStage=0;
        if(scroll&&now>=release+270)scroll=0;
        const bool showingHand=effect==Finger1&&now<until;
        // A rapid sweep over a screen edge should not swap the extended hand.
        // The position is still clamped to the current screen on every frame.
        if(!showingHand||until-now<430){
            if(mx-bounds.l<size+8)targetSide=1;
            else if(bounds.r-mx<size+8)targetSide=-1;
        }
        const bool oldMirror=mirror;
        if(fresh)side=targetSide;
        else if(expanded)turnToPointer(dt);
        else ease(side,targetSide,dt,dragging?20.:37.);
        if(side>.14)mirror=true;
        else if(side<-.14)mirror=false;
        if(!fresh&&oldMirror!=mirror){turned=now;turning=true;}
        const auto turn=static_cast<unsigned char>(turning?std::lround(255*smooth(double(now-turned)/70.)):255);
        if(turn==255)turning=false;
        const bool special=now<until, walking=now<stepUntil;
        const bool pushing=dragging&&!(special&&effect==Call);
        if(expanded){
            // Smooth stride velocity, never mouse position. Ease to rest on the
            // current foot and resume that phase even after a prolonged hold.
            const double speed=std::min(travel/(size*dt)*(pushing?2.8:3.3),pushing?.0105:.013);
            if(walking){
                ease(pace,speed,dt,travel>0?27.:42.,.00002);
                step=std::fmod(step+std::min(.47,dt*pace),4.);
            }else pace=0;
        }
        const bool reach=!wakeStage&&(pushing||(special&&effect==Tap));
        const int radius=size/2+1;
        ease(effort,reach?1.:0.,dt,28);
        double offset=(radius+7)*(1-effort)+size*.485*effort;
        const double curve=.23*(1-side*side);
        // Anchor the tips of the outstretched hands to the pointer while pushing.
        ease(load,expanded&&pushing?1.:0.,dt,30.);
        const double palm=expanded?.078*load:pushing?.062*effort:0.;
        const double ax=mx+offset*side,ay=my+size*(.30-palm+curve);
        if(fresh){x=ax;y=ay;}
        else{
            // A shorter lag at high speed avoids a catch-up snap after a flick.
            double tau=dragging?4.:(expanded?16.-9.*smooth(travel/dt/1.5):23.-12.*smooth(travel/dt/1.35));
            ease(x,ax,dt,tau,.35);ease(y,ay,dt,tau,.35);
        }
        fresh=false;
        int desired=Idle;
        double rise=0,slide=0,angle=0;
        bool resting=false;
        double restMix=-1,opacity=255;
        auto descend=[&](Ms elapsed,bool lie){
            const int first=lie?seated+1:1,last=lie?asleep:seated;
            unsigned start=0;
            for(int i=first;i<=last;++i){
                const auto key=restKeys[i];
                if(elapsed<key.end){
                    const double phase=double(elapsed-start)/(key.end-start);
                    // Continuous motion across the interior keys. Only the
                    // ends of the entire action come to a full stop.
                    restMix=i==first?phase*phase*(2-phase):
                            i==last?phase*(1+phase-phase*phase):phase;
                    resting=true;
                    return key.frame;
                }
                start=key.end;
            }
            return restKeys[last].frame;
        };
        const bool returning=arms&&glanceAt!=noLaugh&&age>=10750&&age<11000;
        if(wakeStage){
            const int elapsed=int((now-riseAt)/wakeInterval());
            desired=restPose(wakeStage-wakeStride*(1+elapsed));
            // A wake step can be shorter than a display tick. Never restart
            // at zero on every frame, even when running in power-saving mode.
            if(detailedRest&&now!=riseAt)
                restMix=std::min(1.,(double((now-riseAt)%wakeInterval())+10.)/wakeInterval());
        }
        else if(pushing){
            desired=expanded?(now-gripAt<52?Grab:stepPose(true)):walking?Push1+int(step):Push1;
            if(expanded){
                const double weight=std::min(1.,pace/.008);
                angle=weight*(1.7+1.5*std::sin(pi*step-.5));
                // Measured palm centers in the 144 px push and passing keys.
                // Compensate for shoulder travel and rotation around the grip.
                constexpr int contact[]={38,40,39,38,43,42,43,44};
                const int i=desired==Grab?-1:desired>=Drive1?4+desired-Drive1:desired-Push1;
                if(i>=0)rise=(contact[i]-40.)/144.+.46*std::sin(angle*pi/180.);
            }else if(walking)rise=.014*std::sin(pi*step);
        }else if(scroll)desired=scrollPose(now,rise,slide,angle);
        else if(special){
            desired=effect;
            double u=double(now-began)/double(until-began);
            if(effect==Jump){
                if(u<.15)desired=Crouch;
                else if(u>.82)desired=Land;
                else{const double f=(u-.15)/.67;rise=f*(1-f)*1.12;}
            }
            if(effect==Tap){
                slide=-.065*std::sin(u*pi);
                if(expanded){
                    const Ms t=std::min(now-began,until-now);
                    desired=t<36?Strike1:t<75?Strike2:Tap;
                }
            }
            if(expanded&&effect==Guard){
                const Ms t=std::min(now-began,until-now);
                desired=t<165?Guard1+int(t/55):Guard;
            }
            if(expanded&&effect==Finger1){
                const Ms t=now-began;
                desired=gesture(t);
                slide=-.026*smooth(t/540.)*(1-smooth((double(t)-1200.)/490.));
            }
            if(effect==Call&&arms){
                // Follow an arm height instead of restarting on every audio event.
                // An input during release simply reverses the current motion.
                const double move=std::min(dt,double(now-began))/49.;
                raised=std::clamp(raised+(now<chargeUntil?move:-move),0.,5.);
                desired=raised>=4.?Call:Cheer1+std::clamp(int(raised),0,3);
            }else if(effect==Call)rise=std::sin(u*pi)*.105;
            if(effect==Dizzy)angle=14*std::sin(u*6*pi)*(1-u);
        }else if(now<recover)desired=!expanded||recover-now>100?Grab:recover-now>50?Strike2:Strike1;
        else if(stretching){
            const auto elapsed=unsigned(now-stretchAt);
            unsigned start=0;
            for(const auto& key:stretchKeys){
                if(elapsed<key.end){
                    desired=key.frame;
                    restMix=smooth(double(elapsed-start)/key.fade);
                    // A held stretch can sleep on the existing one-shot timer.
                    stretchWait=elapsed-start<key.fade?View::Animate:key.end-elapsed;
                    break;
                }
                start=key.end;
            }
        }
        else if(laughing){
            desired=laughPose(now-laughAt,angle);
            if(expanded){
                const auto t=now-laughAt;
                const double breath=std::sin(pi*t/laughDuration())*(1.-smooth((double(t)-4300.)/550.));
                slide=breath*(.032*std::sin(.011*t)-.008*angle);
                rise=.013*breath*std::sin(.036*t);
            }
        }
        else if(hearing)desired=swing(now-heardAt,angle,slide,rise);
        else if(standing){
            desired=Stare;
            if(returning)desired=Hold4-int((age-10750)/63);
            else if(arms&&now-holdAt<260){
                desired=Hold1+int((now-holdAt)/65);
            }else if(looking){
                auto t=now-glanceAt;
                desired=t<40?Peek:t<85?SideEye:t<680?Glance:t<755?SideEye:t<835?Peek:Stare;
            }
        }
        else if(walking){
            desired=stepPose(false);
            if(!expanded&&age>50)desired=step<2?Step2:Step4;
            rise=.034*std::abs(std::sin(pi*step/2.))*(1-smooth(age/88.));
        }else if(!held&&age>=12000){
            if(restPack&&detailedRest){
                const Ms t=age-12000;
                desired=descend(t,true);
                opacity-=65*smooth((double(t)-restKeys[asleep].end+350.)/350.);
            }else{
                resting=restPack&&age<12800;
                desired=resting?Lie1+int((age-12000)/200):Sleep;
                if(desired==Sleep)opacity=190;
            }
        }else if(!held&&(age>=3000||heardAt!=noLaugh)){
            const Ms start=stretchAt!=noLaugh?stretchAt-active+stretchLength:
                glanceAt!=noLaugh?11000:(heardAt!=noLaugh?heardAt-active+hearLength:3000);
            const bool sittingDown=restPack&&laughAt==noLaugh&&age>=start;
            if(sittingDown&&detailedRest)desired=descend(age-start,false);
            else{
                resting=sittingDown&&age-start<600;
                desired=resting?Sit1+int((age-start)/150):Sit;
            }
        }

        // Keep trajectory and angular momentum independent from pose changes,
        // including a reversal or a click midway through a wheel gesture.
        ease(lift,rise,dt,26);
        ease(shift,slide,dt,32);
        ease(lean,angle,dt,32,.09);
        if(desired!=pose){
            prev=pose;pose=desired;changed=now;
            if(restMix>=0)blend=0;
            else if(wakeStage)blend=wakeStride==1?38:28;
            else if(transitions&&pose>=SitUp1&&pose<=SitUp4)blend=pose==SitUp1?122:158;
            else if(transitions&&prev==SitUp4&&pose==Sit)blend=185;
            else if(transitions&&pose==Roll3&&prev==Roll4)blend=136;
            else if(transitions&&pose>=Return1&&pose<=Return4)blend=pose==Return4?116:87;
            else if(transitions&&prev==Return4&&pose==Idle)blend=128;
            else if(showingHand&&pose>=Finger1&&pose<=Finger7)blend=now-began<540?70:94;
            else if(transitions&&pose>=Bob1&&pose<=Bob6)blend=62;
            else if(expanded&&gait(prev)&&gait(pose))
                blend=unsigned(std::clamp(.44/std::max(.001,pace),34.,78.));
            else if(expanded&&(pose==Tap||pose==Strike1||pose==Strike2))blend=36;
            else if(expanded&&pose>=Guard1&&pose<=Sway6)blend=57;
            else if(expanded&&laughing)blend=68;
            else if(expanded&&(pose>=Sit1&&pose<=Lie4))blend=92;
            else if(gait(prev)&&gait(pose))blend=38;
            // Large silhouette changes should spend little time double-exposed.
            // Keep the full keyframe timing and ease more slowly into the holds.
            else if(pose==Sit||pose==Sleep)blend=88;
            else if(pose>=Sit1&&pose<=Lie4)blend=pose==Sit1||pose==Lie1?82:54;
            else if(pose>=Stagger&&pose<=Side)blend=54;
            else if((pose>=Grin&&pose<=LaughFold)||(pose>=Hear1&&pose<=Fold))blend=70;
            else if(pose>=Stare&&pose<=Glance)blend=40;
            else if(pose>=Cheer1||pose==Call)blend=47;
            else blend=62;
        }
        const double u=restMix>=0?restMix:blend?smooth(double(now-changed)/blend):1.;
        const auto mix=static_cast<unsigned char>(std::max(1L,std::lround(255*u)));
        int px=clampAxis(bounds.l,bounds.r,radius,std::lround(x+side*shift*size));
        int py=clampAxis(bounds.t,bounds.b,radius,std::lround(y-lift*size));
        const double d=std::hypot(double(px-mx),double(py-my))/size;
        const double goal=showingHand?255.:opacity*(.59+.41*smooth((d-.21)/.25));
        ease(alpha,goal,dt,29,.6);
        bool settling=x!=ax||y!=ay||side!=targetSide||effort!=(reach?1.:0.)||
                      lift!=rise||shift!=slide||lean!=angle||alpha!=goal;
        unsigned delay=0;
        if(settling||load!=(expanded&&pushing?1.:0.)||turning||scroll||pendingWheel||special||walking||laughing||looking||hearing||resting||
           (expanded&&pushing&&now-gripAt<52)||
           returning||wakeStage||now<recover||mix!=255||(standing&&pose>=Hold1))delay=View::Animate;
        else if(stretchWait)delay=stretchWait;
        else if(standing&&now<glanceAt)delay=static_cast<unsigned>(glanceAt-now);
        else if(standing)delay=static_cast<unsigned>((arms?10750:11000)-age);
        else if(!held&&age<3000)delay=static_cast<unsigned>(3000-age);
        else if(!held&&age<12000)delay=static_cast<unsigned>(12000-age);
        return {px,py,pose,int(std::lround(lean))*(mirror?-1:1),mirror,
                static_cast<unsigned char>(std::lround(alpha)),delay,prev,mix,turn};
    }
};
}
