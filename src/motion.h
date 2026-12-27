#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace pet {
using Ms = std::uint64_t;
enum Pose { Idle, Step1, Step2, Step3, Step4, Tap, Grab, Call, Sit, Sleep, Dizzy, Jump };
struct Rect { int l,t,r,b; };
struct View {
    int x,y,pose,angle;
    bool mirror;
    unsigned char alpha;
    unsigned delay; // ms until a new frame is needed. 0 = wait for an event
};

// All distances are physical pixels. Advance movement by elapsed time, not by
// the number of raw input packets (which can vary by orders of magnitude).
class Motion {
    double x=0,y=0,step=0;
    int lastX=0,lastY=0,side=-1,dir=0,turns=0,spin=1,downX=0,downY=0;
    double leg=0;
    bool fresh=true,held=false,dragging=false;
    Ms before=0,active=0,lastTurn=0,began=0,until=0,rollUntil=0;
    int effect=Idle;
    static int clampAxis(int a,int b,int radius,int z){
        if(b-a<radius*2)return a+(b-a)/2;
        return std::clamp(z,a+radius,b-radius);
    }
public:
    void reset(){*this=Motion{};}
    void cancelHold(){held=false;dragging=false;}
    void action(Ms now,int pose,int duration){
        effect=pose; began=active=now; until=now+duration; rollUntil=0;
    }
    void click(Ms now,bool left,bool down,int mx,int my){
        if(left){
            held=down; dragging=false;
            if(down){downX=mx;downY=my;}
        }
        if(down)action(now,left?Tap:Jump,left?200:420);
        else active=now;
    }
    void wheel(Ms now,int sign){
        active=now;
        if(rollUntil<=now){
            spin=sign; began=now; rollUntil=now+420; until=0;
        } else if(rollUntil-now<220 && rollUntil-began<=840) rollUntil+=420;
    }
    View frame(Ms now,int mx,int my,int size,Rect bounds,bool eco){
        const double dt=double(std::clamp<Ms>(now-before,1,65));
        const int dx=mx-lastX,dy=my-lastY;
        if(fresh){
            active=now;
        } else if(dx||dy){
            if(now-active>=12000 && now>=until && now>=rollUntil)action(now,Jump,385);
            if(now-active>300){leg=0;turns=0;dir=0;}
            if(held && (std::abs(mx-downX)>4||std::abs(my-downY)>4))dragging=true;
            // Only count long, alternating horizontal sweeps in a short interval.
            if(dx){
                if((dx<0&&leg>0)||(dx>0&&leg<0))leg=0;
                leg+=dx;
                if(std::abs(leg)>size*.45)side=leg>0?-1:1;
                if(std::abs(leg)>=std::max(56,size) && dir!=(dx>0?1:-1)){
                    dir=dx>0?1:-1;
                    turns=(now-lastTurn<260)?turns+1:1;
                    lastTurn=now;
                    if(turns>=5 && !held && !(effect==Dizzy&&now<until)){
                        action(now,Dizzy,1180);turns=0;
                    }
                }
            }
            active=now;
        }
        lastX=mx;lastY=my;before=now;
        if(mx-bounds.l<size+6)side=1;
        else if(bounds.r-mx<size+6)side=-1;
        const auto age=now-active;
        const bool special=now<until, rolling=now<rollUntil;
        const bool reach=dragging||(special&&effect==Tap);
        int radius=size/2+1;
        int tx=clampAxis(bounds.l,bounds.r,radius,mx+side*(radius+(reach?2:7)));
        int ty=clampAxis(bounds.t,bounds.b,radius,my+(reach?size/6:size/3));
        double vx=tx-x,vy=ty-y;
        double gap=std::sqrt(vx*vx+vy*vy);
        if(fresh||gap>size*6.0){x=tx;y=ty;gap=0;}
        else if(gap>.65){
            double ease=1-std::exp(-dt/(reach?29.0:48.0));
            x+=vx*ease;y+=vy*ease;
            step+=gap*ease/size*2.8;
        }else{x=tx;y=ty;gap=0;}
        fresh=false;
        int pose=Idle,angle=0;
        double shift=0,lift=0;
        unsigned delay=0;
        constexpr double pi=3.141592653589793;
        if(rolling){
            pose=Sit;
            double phase=double((now-began)%420)/420.0;
            angle=std::lround(360*phase)*spin;
            lift=.16*std::sin(pi*phase);
        }else if(dragging){
            pose=Grab;
        }else if(special){
            pose=effect;
            double u=double(now-began)/double(until-began);
            if(pose==Jump)lift=u*(1-u)*1.16;
            if(pose==Tap)shift=-side*.075*std::sin(u*pi);
            if(pose==Call)lift=std::sin(u*pi)*.105;
            if(pose==Dizzy)angle=std::lround(14*std::sin(u*6*pi)*(1-u));
        }else if(gap>2){
            pose=1+(int(step)%4);
            lift=.042*std::abs(std::sin(pi*step/2));
        }else if(!held && age>=12000)pose=Sleep;
        else if(!held && age>=3000)pose=Sit;

        if(gap>0||rolling||special)delay=eco?32:16;
        else if(!held && age<3000)delay=static_cast<unsigned>(3000-age);
        else if(!held && age<12000)delay=static_cast<unsigned>(12000-age);
        int px=clampAxis(bounds.l,bounds.r,radius,std::lround(x+shift*size));
        int py=clampAxis(bounds.t,bounds.b,radius,std::lround(y-lift*size));
        unsigned char opacity=(pose==Sleep)?190:255;
        if(std::abs(px-mx)<size*.41 && std::abs(py-my)<size*.46)opacity=130;
        return {px,py,pose,angle,px>mx,opacity,delay};
    }
};
}
