#include <cstdio>
#include "../src/motion.h"
using namespace pet;
int main(){
    Motion m;
    int last=-1;
    Ms t=1000;
    auto segment=[&](int n,int x0,int x1,int y,int action,int tag,int skip=0,int who=0){
        t+=skip;
        for(int i=0;i<n;++i,t+=40){
            double u=i/double(n-1);
            int x=x0+int(std::round((x1-x0)*(3-2*u)*u*u));
            if(!i){
                if(action==Tap || action==Grab)m.click(t,true,true,x,y);
                if(action==Jump)m.click(t,false,true,x,y);
                if(action==Call)m.action(t,Call,605);
                if(action==Dizzy)m.action(t,Dizzy,900);
                if(action==-1)m.wheel(t,1);
            }
            if((i==2&&action==Tap)||(i==n-3&&action==Grab))m.click(t,true,false,x,y);
            auto a=m.frame(t,x,y,88,{0,0,560,192},false);
            printf("%d %d %d %d %d %d %d %d %d %d %d\n",x,y,a.x,a.y,a.pose,int(a.mirror),a.angle,int(a.alpha),tag,who,tag==1?i:-1);
            last=a.pose;
        }
    };
    segment(35,146,385,62,Idle,0);
    segment(10,385,385,62,Tap,1);
    segment(10,385,385,62,Tap,1);
    segment(29,385,176,62,Grab,2);
    segment(16,176,176,62,-1,3);
    segment(17,176,176,62,Call,4);
    segment(21,176,351,62,Idle,0);
    for(int i=0;i<6;++i)segment(3,(i%2)?236:351,(i%2)?351:236,62,Idle,5);
    segment(23,351,351,62,Idle,5);
    segment(12,351,351,62,Idle,6,3100);
    segment(22,351,351,62,Idle,7,9200);
    segment(19,351,288,62,Idle,8);
    m.reset();
    segment(17,288,288,62,Jump,9,0,1);
    segment(27,288,146,62,Idle,9,0,1);
    return last<0;
}
