#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "../src/lighting.h"
using namespace pet;

// Feed the preview renderer the same premultiplied textures as the client.
static int lightFrames(int side){
    if(side<=0||side>1024)return 2;
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    std::vector<unsigned char> frame(4*side*side);
    for(int pose=0;pose<poseCount;++pose){
        if(std::fread(frame.data(),1,frame.size(),stdin)!=frame.size())return 3;
        lightPose(pose,frame.data(),frame.size()/4);
        if(std::fwrite(frame.data(),1,frame.size(),stdout)!=frame.size())return 4;
    }
    return 0;
}

// Use the app's Motion logic for both input gestures and idle previews.
enum Scene { Follow, Clicks, Drag, Up, RepeatUp, Down, RepeatDown, Right,
             Volume, Shake, Rest, Nap, Wake, Look, BellyLaugh, Hear,
             TakeHold, Steady, Reverse, Resume, LetGo };
int main(int argc,char** argv){
    if(argc==3&&!std::strcmp(argv[1],"--light"))return lightFrames(std::atoi(argv[2]));
    Motion m;
    m.setArms(true);
    m.setExpanded(true);
    m.setExtras(true,true,false);
    constexpr int frameMs=20,settleMs=350;
    Ms t=1000;
    int startX=360;
    auto show=[&](Scene scene,int count,int endX,int arc=0){
        if(scene==Look){
            m.setExtras(true,true,true);
            m.setIdlePacks(true,true);
            m.perform(0);
        }
        if(scene==BellyLaugh)m.perform(1);
        if(scene==Hear)m.perform(2);
        const bool repeated=scene==RepeatUp||scene==RepeatDown;
        const int wheel=(scene==Up||scene==RepeatUp)?120:
                         (scene==Down||scene==RepeatDown)?-120:0;
        // Let Motion finish the entire recovery. The shake starts several
        // strokes in, and the shoulder dance includes standing up and sitting
        // down again. Fixed cuts based on the gesture length miss these tails.
        const int endPose=scene==Shake?Idle:(scene==BellyLaugh||scene==Hear)?Sit:-1;
        int pulse=-1,steadyMs=0;
        for(int i=0;i<count&&steadyMs<settleMs;++i,t+=frameMs){
            // Keep the cursor still for a few frames at the end of a gesture.
            double u=std::min(1.0,i/double(count-10));
            double s=(3-2*u)*u*u;
            int x=startX+int(std::lround((endX-startX)*s));
            int y=88-int(std::lround(4*arc*s*(1-s)));
            // Three 160 ms round trips. Drive the same reversal detector as
            // the desktop pet, then leave the pointer still for the reaction.
            if(scene==Shake && i<24)
                x+=int(std::lround(90*std::sin(i*3.141592653589793/4.)));
            if(pulse>=0)++pulse;
            if(scene==Clicks && i<33 && i%11==0){
                m.click(t,true,true,x,y);
                pulse=0;
            }
            if(scene==Clicks && i<33 && i%11==3)m.click(t,true,false,x,y);
            if(scene==Drag && i==0){m.click(t,true,true,x,y);pulse=0;}
            if(scene==Drag && i==count-9)m.click(t,true,false,x,y);
            if(scene==TakeHold&&i==5){m.click(t,true,true,x,y);pulse=0;}
            if(scene==LetGo&&i==0)m.click(t,true,false,x,y);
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
                   int(scene),scene>=TakeHold?2:int(scene>=Rest),pulse,wheel,int(repeated),a.prev,int(a.mix),int(a.turn));
            if(endPose>=0){
                const bool atRest=a.pose==endPose&&a.mix==255&&a.turn==255&&a.delay!=View::Animate;
                steadyMs=atRest?steadyMs+frameMs:0;
            }
        }
        startX=endX;
    };
    show(Clicks,36,360);
    show(Drag,49,236,-11);
    show(Up,33,236);
    show(RepeatUp,56,236);
    show(Down,33,236);
    show(RepeatDown,56,162);
    show(Right,40,162);
    show(Volume,70,162);
    show(Follow,44,360,18);
    show(Shake,170,360);

    // Skip only the long inactive gaps. Both transitions start exactly at
    // their deadline, independent of the number of frames spent sitting.
    m.reset();
    m.setExpanded(true);
    m.setExtras(true,true,false);
    startX=325;
    const Ms stopped=t;
    m.frame(stopped,startX,88,88,{0,0,560,190},false);
    t=stopped+3000;
    show(Rest,62,325);
    t=stopped+12000;
    show(Nap,82,325);
    show(Wake,34,325,20);
    show(Look,94,325);
    show(BellyLaugh,330,325);
    show(Hear,210,325);
    m.reset();startX=280;
    show(TakeHold,50,430);
    show(Steady,17,430);
    show(Reverse,80,130);
    show(Resume,50,280);
    show(LetGo,30,280);
}
