#include <cstdio>
#include "../src/motion.h"
using namespace pet;

// Use the app's Motion logic for both input gestures and idle previews.
enum Scene { Follow, Clicks, Drag, Up, RepeatUp, Down, RepeatDown, Right,
             Volume, Rest, Nap, Wake, Look, BellyLaugh, Hear };
int main(){
    Motion m;
    m.setArms(true);
    m.setExtras(true,true,false);
    Ms t=1000;
    int startX=375;
    auto show=[&](Scene scene,int count,int endX,int arc=0){
        if(scene==Look){
            m.setExtras(true,true,true);
            m.setIdlePacks(true,true);
            m.preview(false);
        }
        if(scene==BellyLaugh)m.preview(true);
        if(scene==Hear)m.listen();
        const bool repeated=scene==RepeatUp||scene==RepeatDown;
        const int wheel=(scene==Up||scene==RepeatUp)?120:
                         (scene==Down||scene==RepeatDown)?-120:0;
        int pulse=-1;
        for(int i=0;i<count;++i,t+=20){
            // Keep the cursor still for a few frames at the end of a gesture.
            double u=std::min(1.0,i/double(count-10));
            double s=(3-2*u)*u*u;
            int x=startX+int(std::lround((endX-startX)*s));
            int y=88-int(std::lround(4*arc*s*(1-s)));
            if(pulse>=0)++pulse;
            if(scene==Clicks && i<33 && i%11==0){
                m.click(t,true,true,x,y);
                pulse=0;
            }
            if(scene==Clicks && i<33 && i%11==3)m.click(t,true,false,x,y);
            if(scene==Drag && i==0){m.click(t,true,true,x,y);pulse=0;}
            if(scene==Drag && i==count-9)m.click(t,true,false,x,y);
            if(scene==Right && i==0){m.click(t,false,true,x,y);pulse=0;}
            if(scene==Right && i==count-10)m.click(t,false,false,x,y);
            if(scene==Volume && (i==0||i==7||i==14))m.action(t,Call,525);
            if(wheel && (i==0||(repeated && i<=30 && i%5==0))){
                m.wheel(t,wheel);
                pulse=0;
            }
            auto a=m.frame(t,x,y,88,{0,0,560,190},false);
            printf("%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n",
                   x,y,a.x,a.y,a.pose,int(a.mirror),a.angle,int(a.alpha),
                   int(scene),int(scene>=Rest),pulse,wheel,int(repeated),a.prev,int(a.mix),int(a.turn));
        }
        startX=endX;
    };
    show(Clicks,36,375);
    show(Drag,49,236,-11);
    show(Up,33,236);
    show(RepeatUp,56,236);
    show(Down,33,236);
    show(RepeatDown,56,162);
    show(Right,40,162);
    show(Volume,70,162);
    show(Follow,44,375,18);

    // Skip only the long inactive gaps. Both transitions start exactly at
    // their deadline, independent of the number of frames spent sitting.
    m.reset();
    m.setExtras(true,true,false);
    startX=325;
    const Ms stopped=t;
    m.frame(stopped,startX,88,88,{0,0,560,190},false);
    t=stopped+3000;
    show(Rest,54,325);
    t=stopped+12000;
    show(Nap,72,325);
    show(Wake,34,325,20);
    show(Look,94,325);
    show(BellyLaugh,255,325);
    show(Hear,135,325);
}
