#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>

namespace pet {
using Ms = std::uint64_t;
enum Pose { Idle, Step1, Step2, Step3, Step4, Tap, Grab, Call, Sit, Sleep, Dizzy, Jump,
            Crouch, Launch, Slide, Land, Push1, Push2, Push3, Push4, Grin, Chuckle,
            LaughUp, LaughPeak, LaughBack, LaughOpen, LaughForward, LaughFold,
            Stare, Peek, SideEye, Glance };
struct Rect { int l,t,r,b; };
struct View {
    static constexpr unsigned Animate=1;
    int x,y,pose,angle;
    bool mirror;
    unsigned char alpha;
    unsigned delay; // Animate, milliseconds to next idle event, or 0 to sleep.
    int prev;
    unsigned char mix;
};

class Motion {
    static constexpr double pi=3.141592653589793;
    static constexpr Ms laughLength=2340;
    static constexpr Ms noLaugh=~Ms(0);
    std::minstd_rand rng{1};
    bool laughPack=false,lookPack=false,checked=false;
    int queued=0;
    Ms laughAt=noLaugh,glanceAt=noLaugh;
    double x=0,y=0,step=0,side=-1,leg=0,effort=0,lift=0,shift=0,lean=0,alpha=255;
    int lastX=0,lastY=0,targetSide=-1,dir=0,turns=0,downX=0,downY=0;
    bool fresh=true,held=false,dragging=false,mirror=false;
    Ms before=0,active=0,lastTurn=0,began=0,until=0,stepUntil=0,recover=0;
    int effect=Idle,scroll=0;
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
    static bool gait(int p){return (p>=Step1&&p<=Step4)||(p>=Push1&&p<=Push4);}
    static void ease(double& v,double target,double dt,double tau,double epsilon=.002){
        v+=(target-v)*(1-std::exp(-dt/tau));
        if(std::abs(target-v)<epsilon)v=target;
    }
    void activity(Ms now){
        active=now;checked=false;laughAt=glanceAt=noLaugh;
    }
    int laughPose(Ms elapsed,double& angle)const{
        if(elapsed<160||elapsed>=2140)return Grin;
        // Inhale, rock back, double over. Each burst has its own tempo.
        Ms t=elapsed-160;
        for(unsigned span:{510u,440u,470u,560u}){
            if(t<span){
                constexpr int sequence[]={Chuckle,LaughUp,LaughPeak,LaughPeak,LaughBack,
                    LaughOpen,LaughForward,LaughFold,LaughForward,LaughOpen};
                double u=double(t)/span;
                angle=-4.5*std::sin(2*pi*u);
                return sequence[int(u*10)];
            }
            t-=span;
        }
        return Grin;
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
            if(tail>166)return Land;
            return tail>92?Jump:Launch;
        }
        const double coast=smooth(t/153.)*(1-smooth(tail/216.));
        slide=(.18+.19*swell)*coast;
        rise=-.092*coast+.058*std::sin(pi*std::min(1.,tail/240.));
        angle=(-10-3*swell)*coast+std::sin(t*.035)*swell*2*coast;
        if(t<68)return Crouch;
        return tail<110?Slide:Land;
    }
public:
    void reset(){
        auto saved=rng;bool laughs=laughPack,looks=lookPack;
        *this=Motion{};rng=saved;setIdlePacks(laughs,looks);
    }
    void seed(unsigned value){rng.seed(value);}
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
        activity(now);effect=which;began=now;until=now+duration;scroll=0;recover=0;
    }
    void click(Ms now,bool left,bool down,int mx,int my){
        if(left){
            if(!down&&dragging){until=0;recover=now+95;stepUntil=0;}
            held=down;dragging=false;
            if(down){downX=mx;downY=my;}
        }
        if(down)action(now,left?Tap:Jump,left?200:465);
        else activity(now);
    }
    void wheel(Ms now,int delta){
        if(!delta||dragging)return;
        activity(now);
        const int sign=delta>0?1:-1;
        const double amount=std::min(4.,std::abs(double(delta))/120.);
        if(scroll!=sign||now>=release+156){
            scrollStart=now;scroll=sign;intensity=amount;
            release=now+265;
        }else{
            intensity=std::min(4.,intensity+amount);
            release=std::max(release,now+110);
        }
        until=0;recover=0;
    }
    View frame(Ms now,int mx,int my,int size,Rect bounds,bool /*eco*/){
        const double dt=double(std::clamp<Ms>(now-before,1,50));
        int dx=mx-lastX,dy=my-lastY;
        const double travel=std::hypot(double(dx),double(dy));
        if(fresh)activity(now);
        else if(dx||dy){
            if(now-active>=12000 && now>=until && !scroll)action(now,Jump,420);
            if(now-active>300){leg=0;turns=0;dir=0;}
            if(held&&(std::abs(mx-downX)>4||std::abs(my-downY)>4)){
                dragging=true;scroll=0;
            }
            if(dx){
                if(dx*leg<0)leg=0;
                leg+=dx;
                if(std::abs(leg)>size*(dragging?.18:.42))targetSide=leg>0?-1:1;
                if(std::abs(leg)>=std::max(56,size) && dir!=(dx>0?1:-1)){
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
            if(travel>=2||now<stepUntil||dragging||now-active<95){
                if(now>=stepUntil)step=0;
                double stride=std::min(travel/size*3.1,dt*(dragging?.013:.015));
                step=std::fmod(step+stride,4.);
                stepUntil=now+88;
            }
            activity(now);
        }
        if(queued){
            activity(now);scroll=0;until=0;recover=stepUntil=0;cancelHold();
            if(queued==Grin)laughAt=now;
            else glanceAt=now+400;
            checked=true;queued=0;
        }
        lastX=mx;lastY=my;before=now;
        const auto age=now-active;
        if(!checked&&!held&&age>=3000){
            checked=true;
            const int roll=std::uniform_int_distribution<int>(0,9)(rng);
            if(age<3300){
                if(laughPack&&roll==0)laughAt=now;
                else if(lookPack&&roll<=5)
                    glanceAt=now+std::uniform_int_distribution<int>(1000,4400)(rng);
            }
        }
        const bool laughing=now>=laughAt && now-laughAt<laughLength;
        const bool standing=glanceAt!=noLaugh&&age<12000;
        const bool looking=standing&&now>=glanceAt&&now-glanceAt<1200;
        if(scroll&&now>=release+270)scroll=0;
        if(mx-bounds.l<size+8)targetSide=1;
        else if(bounds.r-mx<size+8)targetSide=-1;
        if(fresh)side=targetSide;
        else ease(side,targetSide,dt,dragging?20.:37.);
        if(side>.14)mirror=true;
        else if(side<-.14)mirror=false;
        const bool special=now<until, walking=now<stepUntil;
        const bool reach=dragging||(special&&effect==Tap);
        const int radius=size/2+1;
        ease(effort,reach?1.:0.,dt,28);
        double offset=(radius+7)*(1-effort)+size*.485*effort;
        const double curve=.23*(1-side*side);
        // Anchor the tips of the outstretched hands to the pointer while pushing.
        const double ax=mx+offset*side,ay=my+size*(.30-(dragging?.062:.19)*effort+curve);
        if(fresh){x=ax;y=ay;}
        else{
            // A shorter lag at high speed avoids a catch-up snap after a flick.
            double tau=dragging?4.:23.-12.*smooth(travel/dt/1.35);
            ease(x,ax,dt,tau,.35);ease(y,ay,dt,tau,.35);
        }
        fresh=false;
        int desired=Idle;
        double rise=0,slide=0,angle=0;
        if(dragging){
            desired=walking?Push1+int(step):Push1;
            if(walking)rise=.014*std::sin(pi*step);
        }else if(scroll)desired=scrollPose(now,rise,slide,angle);
        else if(special){
            desired=effect;
            double u=double(now-began)/double(until-began);
            if(effect==Jump){
                if(u<.15)desired=Crouch;
                else if(u>.82)desired=Land;
                else{const double f=(u-.15)/.67;rise=f*(1-f)*1.12;}
            }
            if(effect==Tap)slide=-.065*std::sin(u*pi);
            if(effect==Call)rise=std::sin(u*pi)*.105;
            if(effect==Dizzy)angle=14*std::sin(u*6*pi)*(1-u);
        }else if(now<recover)desired=Grab;
        else if(laughing)desired=laughPose(now-laughAt,angle);
        else if(standing){
            desired=Stare;
            if(looking){
                auto t=now-glanceAt;
                desired=t<40?Peek:t<85?SideEye:t<680?Glance:t<755?SideEye:t<835?Peek:Stare;
            }
        }
        else if(walking){
            desired=Step1+int(step);
            if(age>50)desired=step<2?Step2:Step4;
            rise=.034*std::abs(std::sin(pi*step/2.))*(1-smooth(age/88.));
        }else if(!held&&age>=12000)desired=Sleep;
        else if(!held&&age>=3000)desired=Sit;

        // Keep trajectory and angular momentum independent from pose changes,
        // including a reversal or a click midway through a wheel gesture.
        ease(lift,rise,dt,26);
        ease(shift,slide,dt,32);
        ease(lean,angle,dt,32,.09);
        if(desired!=pose){
            prev=pose;pose=desired;changed=now;
            blend=gait(prev)&&gait(pose)?38:(pose>=Grin?43:(pose==Sleep||pose==Sit?108:62));
        }
        const double u=blend?smooth(double(now-changed)/blend):1.;
        const auto mix=static_cast<unsigned char>(std::max(1L,std::lround(255*u)));
        int px=clampAxis(bounds.l,bounds.r,radius,std::lround(x+side*shift*size));
        int py=clampAxis(bounds.t,bounds.b,radius,std::lround(y-lift*size));
        const double d=std::hypot(double(px-mx),double(py-my))/size;
        const double goal=(pose==Sleep?190.:255.)*(.59+.41*smooth((d-.21)/.25));
        ease(alpha,goal,dt,29,.6);
        bool settling=x!=ax||y!=ay||side!=targetSide||effort!=(reach?1.:0.)||
                      lift!=rise||shift!=slide||lean!=angle||alpha!=goal;
        unsigned delay=0;
        if(settling||scroll||special||walking||laughing||looking||now<recover||mix!=255)delay=View::Animate;
        else if(standing&&now<glanceAt)delay=static_cast<unsigned>(glanceAt-now);
        else if(!held&&age<3000)delay=static_cast<unsigned>(3000-age);
        else if(!held&&age<12000)delay=static_cast<unsigned>(12000-age);
        return {px,py,pose,int(std::lround(lean))*(mirror?-1:1),mirror,
                static_cast<unsigned char>(std::lround(alpha)),delay,prev,mix};
    }
};
}
