#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace pet {
// Classify the samples already used for display. No global hooks, history
// buffer or polling timer. All measurements are in screen pixels and ms.
class PointerGestures {
    using Time=std::uint64_t;
    struct Point { int x=0,y=0; };
    struct Axis {
        Point peak{};
        int direction=0;
        // Wait for a real reversal, not a small wobble at a turning point.
        int turn(Point p,bool vertical,int slack){
            const int d=vertical?p.y-peak.y:p.x-peak.x;
            if(!direction){
                // A circle can begin just before an extreme, leaving only
                // a few pixels of approach. Still require the full slack
                // in the opposite direction before confirming that turn.
                if(std::abs(d)>=2){direction=d>0?1:-1;peak=p;}
            }else if(d*direction>0)peak=p;
            else if(d*direction<=-slack){
                direction=-direction;
                return (vertical?1:0)+(direction>0?2:0);
            }
            return -1;
        }
    };
    Point last{},edgeAnchor{},sweep{},runOrigin{},slowOrigin{};
    Axis horizontal{},vertical{};
    Point extrema[4]{};
    int count=0,corner=0,sense=0,edge=0,eyes=0,look=0,minY=0,maxY=0;
    bool ready=false,edgePlayed=false,orbit=false;
    Time movement=0,previous=0,edgeSince=0,sweepStart=0,peakAt=0,turnAt=0;
    Time brakeAt=0,lookUntil=0,avoidBrake=0,fastUntil=0;
    double runLength=0,lookPath=0;
    unsigned wake=0;

    static int direction(double dx,double dy){
        const double a=std::abs(dx),b=std::abs(dy);
        if(b<=.414214*a)return dx>=0?0:4;
        if(a<=.414214*b)return dy>=0?2:6;
        return dx>=0?(dy>=0?1:7):(dy>=0?3:5);
    }
    void wait(Time remaining){
        if(remaining&&(!wake||remaining<wake))wake=unsigned(remaining);
    }
    void begin(Time now,Point p){
        sweepStart=peakAt=movement=now;
        horizontal={p,0};vertical={p,0};
        runOrigin=slowOrigin=sweep=p;
        minY=maxY=p.y;
        count=look=0;runLength=0;lookPath=0;brakeAt=0;
    }
    // A loop visits right, bottom, left, top (or the reverse). Keep only
    // those four extrema. A straight reversal or a change of winding resets
    // the sequence, as does a long pause or a large drift between loops.
    void record(Time now,int k,Point p){
        int step=(k-corner+4)%4;
        if(!count||now-turnAt>700||step%2==0)count=1;
        else if(count>1&&step!=sense)count=2;
        else{
            if(count>=4){
                const auto old=extrema[k];
                if(std::abs(old.x-p.x)>(extrema[0].x-extrema[2].x)*.55||
                   std::abs(old.y-p.y)>(extrema[1].y-extrema[3].y)*.55)count=3;
            }
            ++count;
        }
        extrema[k]=p;
        turnAt=now;corner=k;sense=step;
    }
    int arc(Point p,int size){
        if(count<2)return 0;
        // The first pair of perpendicular turns gives a rough centre. Once
        // the whole ellipse is known, use both ends of each diameter.
        const int prior=(corner+4-sense)%4;
        const Point h=extrema[corner%2?prior:corner],v=extrema[corner%2?corner:prior];
        const double rx=count<4?std::abs(h.x-v.x):.5*(extrema[0].x-extrema[2].x);
        const double ry=count<4?std::abs(v.y-h.y):.5*(extrema[1].y-extrema[3].y);
        const double cx=count<4?v.x:extrema[2].x+rx,cy=count<4?h.y:extrema[3].y+ry;
        if(std::min(rx,ry)<std::clamp(.28*size,13.,24.)||
           std::max(rx,ry)>3.5*std::min(rx,ry))return 0;
        // Reject sawtooth paths whose turns all lie in the same corners.
        if(count>=4&&(std::abs(extrema[0].y-cy)+std::abs(extrema[2].y-cy)>1.55*ry||
           std::abs(extrema[1].x-cx)+std::abs(extrema[3].x-cx)>1.55*rx))return 0;
        const double x=(p.x-cx)/rx,y=(p.y-cy)/ry;
        if(x*x+y*y<.22||x*x+y*y>2.9)return 0;
        eyes=direction(x,y);
        // Seven reversals and arrival at the eighth extreme complete the
        // second orbit. Don't require a third lap just to confirm the turn.
        if(count>=7&&(count>=8||(eyes==2*((corner+sense)%4)&&x*x+y*y>.55)))return 6;
        return 5;
    }
    int boundary(Time now,Point p,int size,int l,int t,int r,int b){
        const int band=std::clamp(size/4,12,26),rim=std::clamp(size/14,3,7);
        const int hx=std::min(p.x-l,r-1-p.x),hy=std::min(p.y-t,b-1-p.y);
        const bool both=hx<band&&hy<band;
        const int e=((both||hx<rim)?(p.x-l<rim+band?1:2):0)|
                    ((both||hy<rim)?(p.y-t<rim+band?4:8):0);
        if(e!=edge){edge=e;edgePlayed=false;edgeAnchor=p;edgeSince=now;}
        if(!e||edgePlayed)return 0;
        const int slop=std::clamp(size/10,4,10);
        if(std::max(std::abs(p.x-edgeAnchor.x),std::abs(p.y-edgeAnchor.y))>slop){
            edgeAnchor=p;edgeSince=now;
        }
        const Time due=edgeSince+(both?700:560);
        if(now<due){wait(due-now);return 0;}
        edgePlayed=true;
        return both?13:8;
    }
public:
    void clear(){*this=PointerGestures{};}
    int gaze() const{return eyes;} // Screen clockwise: 0 right, 2 down, 4 left, 6 up.
    bool orbitGaze() const{return orbit;} // Circle tracking: report direction, never park body.
    unsigned delay() const{return wake;}
    int update(Time now,int x,int y,int size,int l,int top,int r,int b){
        Point p{x,y};
        wake=0;orbit=false;
        if(!ready||now<previous){
            clear();begin(now,p);ready=true;last=p;previous=now;
        }
        const int dx=x-last.x,dy=y-last.y;
        const auto gap=now-movement,dt=now-previous;
        previous=now;
        const int atEdge=boundary(now,p,size,l,top,r,b);
        if(edge)brakeAt=0;
        if(atEdge){begin(now,p);last=p;return atEdge;}
        if(now>=lookUntil)look=0;
        if(dx||dy){
            const Point old=last;
            last=p;
            const double distance=std::hypot(double(dx),double(dy));
            // A cursor warp (display switch, remote desktop) is not a gesture:
            // re-anchor the tracker without playing a chase or follow-up brake.
            const double leap=std::max(3.5*size,std::clamp(.4*std::min(r-l,b-top),300.,650.));
            if(distance>=leap&&(dt<=60||gap>700)){
                begin(now,p);
                return 0;
            }
            if(gap>700)begin(now,old);
            movement=now;
            minY=std::min(minY,y);maxY=std::max(maxY,y);
            const int slack=std::clamp(size/8,5,11);
            for(Axis* axis:{&horizontal,&vertical}){
                const int k=axis->turn(p,axis==&vertical,slack);
                if(k<0){
                    if(axis==&horizontal&&dx&&x==horizontal.peak.x)peakAt=now;
                    continue;
                }
                Point tip=axis->peak;
                axis->peak=p;
                record(now,k,tip);
                // Repeated axis reversals belong to circling/sweeps, not a
                // stationary micro-movement gaze. Keep re-entry suppressed.
                if(look==5){look=0;lookPath=0;lookUntil=0;}
                fastUntil=std::max<Time>(fastUntil,now+380);
                if(axis==&horizontal){
                    // Measure peak to peak. Waiting for the slack pixels on
                    // return must not turn a quick shake into a slow sweep.
                    const auto duration=peakAt-sweepStart;
                    const int span=std::abs(tip.x-sweep.x);
                    if(span>=std::clamp(size/2,22,56)&&maxY-minY<=std::max(7.,.18*span)
                       &&duration>235&&duration<=1300){
                        look=9;lookUntil=now+220;
                    }else if(look==9)look=0;
                    sweep=tip;sweepStart=peakAt;peakAt=now;
                    minY=std::min(tip.y,y);maxY=std::max(tip.y,y);
                }
                // A run followed by rapid reversals belongs to the shake
                // detector. Never play a second brake on its last stroke.
                avoidBrake=now+330;brakeAt=0;runLength=0;
            }
            if(count&&now-turnAt>700)count=0;
            const int circling=arc(p,size);
            if(circling==6){begin(now,p);return 6;}
            if(look==9&&(now-sweepStart>900||std::abs(y-sweep.y)>std::max(12,size/3)))look=0;
            if(circling){
                // Orbit progress is a transient direction hint. Do not store
                // it in look=5, or partial circles lock the body like eye-follow.
                orbit=true;look=0;lookUntil=0;brakeAt=0;
            }else if(look==9){
                const double speed=distance/std::clamp(double(gap),4.,50.);
                // A decisive flick leaves the reversal pattern; do not keep
                // the body parked by refreshing lookUntil on the way out.
                if(speed>1.05&&distance>std::max(12.,size*.25)){
                    look=0;fastUntil=now+420;slowOrigin=p;
                }else{
                    eyes=horizontal.direction>0?0:4;lookUntil=now+220;
                }
            }else{
                const double speed=distance/std::clamp(double(gap),4.,50.);
                const double radius=std::max(24.,.62*size);
                if(speed>.29&&distance>2){
                    // Cooldown covers landing jitter so the body can catch up
                    // to the cursor before slow eye-follow is allowed again.
                    look=0;slowOrigin=p;fastUntil=now+420;
                }else if(look==5){
                    lookPath+=distance;
                    const double drift=std::hypot(double(x-slowOrigin.x),double(y-slowOrigin.y));
                    const bool curvingBack=lookPath>radius*1.1&&drift<lookPath*.55;
                    if(drift>=radius||speed>.24||curvingBack){
                        look=0;lookPath=0;slowOrigin=p;fastUntil=now+350;
                    }else{
                        if(gap>=180)slowOrigin=old;
                        eyes=direction(dx,dy);lookUntil=now+180;
                    }
                }else if(now>=fastUntil&&speed<.19){
                    if(gap>=180)slowOrigin=old;
                    if(std::hypot(double(x-slowOrigin.x),double(y-slowOrigin.y))<radius){
                        if(look!=5)lookPath=0;
                        eyes=direction(dx,dy);look=5;lookUntil=now+180;
                    }else look=0;
                }
                if(speed>1.05&&now>=avoidBrake&&!edge){
                    if(!runLength||gap>65){runOrigin=old;runLength=0;}
                    runLength+=distance;
                    const double travel=std::hypot(double(x-runOrigin.x),double(y-runOrigin.y));
                    if(travel>std::clamp(2.7*size,135.,250.)&&travel>.9*runLength)brakeAt=now+105;
                }else{
                    runLength=0;
                    if(distance>7||look)brakeAt=0;
                }
            }
        }
        if(brakeAt){
            if(now<brakeAt)wait(brakeAt-now);
            else{
                const bool brake=!look&&!dx&&!dy&&now-brakeAt<300;
                brakeAt=0;
                if(brake){begin(now,p);return 1;}
            }
        }
        if(orbit)return 5;
        if(look)wait(lookUntil-now);
        return look;
    }
};
}
