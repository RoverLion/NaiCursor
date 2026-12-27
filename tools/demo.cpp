#include <cstdio>
#include "../src/motion.h"
using namespace pet;

// All effects come from Motion. Supply pointer positions and button events only.
enum Scene { Follow, Clicks, Drag, Up, RepeatUp, Down, RepeatDown, Right,
             Volume, Rest, Nap, Wake, Switch, Look, BellyLaugh };
int main(){
    Motion m;
    Ms t=1000;
    int startX=296;
    auto show=[&](Scene scene,int count,int endX,int arc=0){
        if(scene==Switch){m.reset();m.setIdlePacks(false,false);}
        if(scene==Look||scene==BellyLaugh){m.setIdlePacks(true,true);m.preview(scene==BellyLaugh);}
        if(scene==Rest)t+=3000;
        if(scene==Nap)t+=9000;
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
            if(scene==Right && i==3)m.click(t,false,false,x,y);
            if(scene==Volume && i==0)m.action(t,Call,525);
            if(wheel && (i==0||(repeated && i<=30 && i%5==0))){
                m.wheel(t,wheel);
                pulse=0;
            }
            auto a=m.frame(t,x,y,88,{0,0,560,190},false);
            printf("%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n",
                   x,y,a.x,a.y,a.pose,int(a.mirror),a.angle,int(a.alpha),
                   int(scene),int(scene==Switch),pulse,wheel,int(repeated),a.prev,int(a.mix));
        }
        startX=endX;
    };
    show(Follow,42,420,18);
    show(Clicks,40,420);
    show(Drag,65,170,-11);
    show(Follow,24,227);
    show(Up,38,227);
    show(RepeatUp,62,227);
    show(Down,38,227);
    show(RepeatDown,62,146);
    show(Right,31,146);
    show(Volume,34,146);
    show(Rest,24,146);
    show(Nap,31,146);
    show(Wake,31,202);
    show(Look,98,202);
    show(BellyLaugh,131,202);
    show(Switch,54,296,11);
    m.reset();
    show(Follow,12,296);
}
