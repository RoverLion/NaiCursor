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
            Stare, Peek, SideEye, Glance, Guard, Sit1,Sit2,Sit3,Sit4,Lie1,Lie2,Lie3,Lie4,
            Hear1,Hear2,Hear3,Hear4,Slap,Temples,Crown,Fold,Stagger,Topple,Back,Side,
            Cheer1,Cheer2,Cheer3,Cheer4,Hold1,Hold2,Hold3,Hold4 };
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
    static constexpr Ms laughLength=5000;
    static constexpr Ms noLaugh=~Ms(0);
    std::minstd_rand rng{1};
    bool laughPack=false,lookPack=false,checked=false;
    bool guardPack=false,restPack=false,hearPack=false,arms=false;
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
    static bool gait(int p){return (p>=Step1&&p<=Step4)||(p>=Push1&&p<=Push4);}
    static void ease(double& v,double target,double dt,double tau,double epsilon=.002){
        v+=(target-v)*(1-std::exp(-dt/tau));
        if(std::abs(target-v)<epsilon)v=target;
    }
    void activity(Ms now){
        active=now;checked=false;laughAt=glanceAt=heardAt=noLaugh;
    }
    int laughPose(Ms elapsed,double& angle)const{
        // The second laugh loses balance. The roll ends seated instead of
        // snapping directly from the ground to a standing silhouette.
        struct Key { unsigned end;int frame; };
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
    static int restIndex(int p){
        if(p==Sleep)return 10;
        if(p==Back||p==Side)return 8;
        if(p==Topple)return 5;
        if(p>=Lie1&&p<=Lie4)return 6+p-Lie1;
        if(p==Sit)return 5;
        if(p>=Sit1&&p<=Sit4)return 1+p-Sit1;
        return 0;
    }
    static int restPose(int index){
        constexpr int poses[]={Idle,Sit1,Sit2,Sit3,Sit4,Sit,Lie1,Lie2,Lie3,Lie4,Sleep};
        return poses[std::clamp(index,0,10)];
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
            riseEnd=riseAt+Ms(steps)*(quick?30:43);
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
        bool guard=guardPack,rest=restPack,hear=hearPack,useArms=arms;
        *this=Motion{};rng=saved;setIdlePacks(laughs,looks);setExtras(guard,rest,hear);setArms(useArms);
    }
    void seed(unsigned value){rng.seed(value);}
    void setExtras(bool guard,bool rest,bool hear){guardPack=guard;restPack=rest;hearPack=hear;}
    void setArms(bool enabled){arms=enabled;}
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
        if(which==Call&&arms){
            if(effect!=Call||now>=until){began=ready;chargeUntil=ready+360;raised=0;}
            else chargeUntil=std::max(chargeUntil,now+270);
            effect=Call;until=chargeUntil+255;
            return;
        }
        raised=0;effect=which;began=ready;until=ready+duration;
    }
    void click(Ms now,bool left,bool down,int mx,int my){
        if(left){
            if(!down&&dragging){
                if(effect!=Call||now>=until){until=0;recover=now+95;}
                stepUntil=0;
            }
            held=down;dragging=false;
            if(down){downX=mx;downY=my;}
        }
        if(down)action(now,left?Tap:(guardPack?Guard:Jump),left?220:(guardPack?690:465));
        else activity(now);
    }
    void wheel(Ms now,int delta){
        if(!delta||dragging)return;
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
            if(restPack&&!wakeStage&&now>=until&&!scroll&&restIndex(pose)>0){
                standUp(now,false);
            }else if(!restPack&&now-active>=12000&&now>=until&&!scroll)action(now,Jump,420);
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
            activity(now);scroll=pendingWheel=0;until=0;recover=stepUntil=0;raised=0;cancelHold();
            const auto ready=standUp(now,true);
            if(queued==Grin)laughAt=ready;
            else if(queued==Hear1)heardAt=ready;
            else {holdAt=ready;glanceAt=ready+400;}
            checked=true;queued=0;
        }
        lastX=mx;lastY=my;before=now;
        const auto age=now-active;
        if(!checked&&!held&&age>=3000){
            checked=true;
            const int roll=std::uniform_int_distribution<int>(0,9)(rng);
            if(age<3300){
                if(laughPack&&roll==0)laughAt=now;
                else if(hearPack&&roll>=4&&roll<=5)heardAt=now;
                else if(lookPack&&roll<=5){
                    holdAt=now;
                    glanceAt=now+std::uniform_int_distribution<int>(1000,4400)(rng);
                }
            }
        }
        const bool laughing=now>=laughAt && now-laughAt<laughLength;
        const bool hearing=now>=heardAt && now-heardAt<2400;
        const bool standing=glanceAt!=noLaugh&&age<11000;
        const bool looking=standing&&now>=glanceAt&&now-glanceAt<1200;
        if(wakeStage&&now>=riseEnd)wakeStage=0;
        if(scroll&&now>=release+270)scroll=0;
        if(mx-bounds.l<size+8)targetSide=1;
        else if(bounds.r-mx<size+8)targetSide=-1;
        const bool oldMirror=mirror;
        if(fresh)side=targetSide;
        else ease(side,targetSide,dt,dragging?20.:37.);
        if(side>.14)mirror=true;
        else if(side<-.14)mirror=false;
        if(!fresh&&oldMirror!=mirror){turned=now;turning=true;}
        const auto turn=static_cast<unsigned char>(turning?std::lround(255*smooth(double(now-turned)/70.)):255);
        if(turn==255)turning=false;
        const bool special=now<until, walking=now<stepUntil;
        const bool pushing=dragging&&!(special&&effect==Call);
        const bool reach=!wakeStage&&(pushing||(special&&effect==Tap));
        const int radius=size/2+1;
        ease(effort,reach?1.:0.,dt,28);
        double offset=(radius+7)*(1-effort)+size*.485*effort;
        const double curve=.23*(1-side*side);
        // Anchor the tips of the outstretched hands to the pointer while pushing.
        const double ax=mx+offset*side,ay=my+size*(.30-(dragging?.062:0.)*effort+curve);
        if(fresh){x=ax;y=ay;}
        else{
            // A shorter lag at high speed avoids a catch-up snap after a flick.
            double tau=dragging?4.:23.-12.*smooth(travel/dt/1.35);
            ease(x,ax,dt,tau,.35);ease(y,ay,dt,tau,.35);
        }
        fresh=false;
        int desired=Idle;
        double rise=0,slide=0,angle=0;
        bool resting=false;
        const bool returning=arms&&glanceAt!=noLaugh&&age>=10750&&age<11000;
        if(wakeStage){
            const int elapsed=int((now-riseAt)/(wakeStride==1?43:30));
            desired=restPose(wakeStage-wakeStride*(1+elapsed));
        }
        else if(pushing){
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
            if(effect==Call&&arms){
                // Follow an arm height instead of restarting on every audio event.
                // An input during release simply reverses the current motion.
                const double move=std::min(dt,double(now-began))/49.;
                raised=std::clamp(raised+(now<chargeUntil?move:-move),0.,5.);
                desired=raised>=4.?Call:Cheer1+std::clamp(int(raised),0,3);
            }else if(effect==Call)rise=std::sin(u*pi)*.105;
            if(effect==Dizzy)angle=14*std::sin(u*6*pi)*(1-u);
        }else if(now<recover)desired=Grab;
        else if(laughing)desired=laughPose(now-laughAt,angle);
        else if(hearing){
            const Ms t=now-heardAt;
            constexpr int cycle[]={Hear2,Hear3,Hear2,Hear4};
            desired=t<150||t>=2250?Hear1:cycle[((t-150)/150)%4];
        }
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
            desired=Step1+int(step);
            if(age>50)desired=step<2?Step2:Step4;
            rise=.034*std::abs(std::sin(pi*step/2.))*(1-smooth(age/88.));
        }else if(!held&&age>=12000){
            resting=restPack&&age<12800;
            desired=resting?Lie1+int((age-12000)/200):Sleep;
        }else if(!held&&(age>=3000||heardAt!=noLaugh)){
            const Ms start=glanceAt!=noLaugh?11000:(heardAt!=noLaugh?heardAt-active+2400:3000);
            resting=restPack&&laughAt==noLaugh&&age>=start&&age-start<600;
            desired=resting?Sit1+int((age-start)/150):Sit;
        }

        // Keep trajectory and angular momentum independent from pose changes,
        // including a reversal or a click midway through a wheel gesture.
        ease(lift,rise,dt,26);
        ease(shift,slide,dt,32);
        ease(lean,angle,dt,32,.09);
        if(desired!=pose){
            prev=pose;pose=desired;changed=now;
            if(wakeStage)blend=wakeStride==1?38:28;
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
        if(settling||turning||scroll||pendingWheel||special||walking||laughing||looking||hearing||resting||
           returning||wakeStage||now<recover||mix!=255||(standing&&pose>=Hold1))delay=View::Animate;
        else if(standing&&now<glanceAt)delay=static_cast<unsigned>(glanceAt-now);
        else if(standing)delay=static_cast<unsigned>((arms?10750:11000)-age);
        else if(!held&&age<3000)delay=static_cast<unsigned>(3000-age);
        else if(!held&&age<12000)delay=static_cast<unsigned>(12000-age);
        return {px,py,pose,int(std::lround(lean))*(mirror?-1:1),mirror,
                static_cast<unsigned char>(std::lround(alpha)),delay,prev,mix,turn};
    }
};
}
