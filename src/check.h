#include "stretch_check.h"
#include "extras_check.h"
// Explicit --check only. The layered window stays hidden. No device events are sent,
// system settings are untouched, and no pointer positions or audio are recorded.
static unsigned long long cpuTime(){
    FILETIME a,b,k,u;
    GetProcessTimes(GetCurrentProcess(),&a,&b,&k,&u);
    return (static_cast<Ms>(u.dwHighDateTime)+k.dwHighDateTime)*4294967296ULL
         +u.dwLowDateTime+static_cast<Ms>(k.dwLowDateTime);
}
int Companion::liveCheck(){
    FILE* f=nullptr;
    if(_wfopen_s(&f,(root+L"\\live-check.txt").c_str(),L"w")||!f)return 14;
    Ms start=timing.now(), prev=start, cpu=cpuTime();
    bool shown=false;
    for(int limit:{1800,13000,17800}){
        for(;;){
            Ms now=timing.now();
            if(now>=start+limit)break;
            if(!pump(DWORD(start+limit-now))){fclose(f);return 15;}
        }
        PROCESS_MEMORY_COUNTERS_EX m{};
        GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m),sizeof(m));
        shown|=IsWindowVisible(overlay)!=0 && !dirty;
        auto t=timing.now(),c=cpuTime();
        fprintf(f,"window shown=%d, pose=%d, timer=%d, private=%.2f MiB working set=%.2f MiB interval=%llu ms cpu=%.2f ms\n",
          int(shown),last.pose,timing.pending()?1:0,m.PrivateUsage/1048576.,m.WorkingSetSize/1048576.,t-prev,(c-cpu)*.0001);
        fflush(f);
        prev=t;cpu=c;
    }
    run(false);
    bool stopped=!raw&&!timing.pending()&&!IsWindowVisible(overlay);
    fprintf(f,"pause stops input & timer, hides window: %d\n",int(stopped));
    fclose(f);
    return shown&&stopped?0:16;
}
int Companion::check(){
    if(!initial())return 11;
    FILE* f=nullptr;
    if(_wfopen_s(&f,(root+L"\\check.txt").c_str(),L"w")||!f)return 12;
    auto require=[&](bool ok,const char* test){
        fprintf(f,"%s  %s\n",ok?"OK":"FAIL",test);
        fflush(f);
        return ok;
    };
    const auto style=GetWindowLongPtrW(overlay,GWL_EXSTYLE);
    const auto wanted=WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_LAYERED|WS_EX_TOPMOST;
    bool pass=require((style&wanted)==wanted&&!IsWindowVisible(overlay),"click-through layered surface, hidden");
    pass&=require(pet::checkStretch(),"grounded eye rub, hourly trigger, rest, input interrupts and old packs");
    pass&=require(pet::checkExtras(),"remaining motion cue tracks, real gesture paths, interruptions, timing and rest");
    pass&=require(hotkeys.check(instance,owner),"hotkey controls, duplicate and registration conflicts, rollback");
    pass&=require(listen(true)&&listen(false),"register and release raw mouse");
    bool watching=volume.start(owner,VOLUME);
    fprintf(f,"Core Audio registered: %d\n",watching);
    if(watching)volume.refresh();
    const auto count=[](){return GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);};
    auto memory=[&](){
        PROCESS_MEMORY_COUNTERS_EX mem{};
        GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),sizeof(mem));
        fprintf(f,"private commit %.2f MiB, working set %.2f MiB, GDI %lu\n",
          mem.PrivateUsage/1048576.,mem.WorkingSetSize/1048576.,count());
    };
    bool ok=true;
    for(auto& name:packs){
        for(unsigned j=0;j<4;++j){
            ok&=select(name,j);
            for(int i=0;i<poseCount;++i){
                ok&=sprites.paint(overlay,5,10,i,true,30*i);
                ok&=sprites.paint(overlay,6,10,i,false,0,255,(i+poseCount-1)%poseCount,120,30);
                ok&=sprites.paint(overlay,6,10,i,true,0,255,(i+poseCount-1)%poseCount,213,66);
                ok&=sprites.paint(overlay,6,10,i,false);
                ok&=sprites.paint(overlay,7,11,i,false);
            }
        }
    }
    pass&=require(ok,"all packs/sizes/poses + mirror, rotate, move");
    if(select(L"Nailoong",1)&&sprites.has(Idle,poseCount-1)){
        bool painted=true;
        for(int from=Idle;from<poseCount;++from){
            for(int to=Idle;to<poseCount;++to){
                if(from==to)continue;
                painted&=sprites.paint(overlay,10,10,from,false);
                painted&=sprites.paint(overlay,10,10,to,false,0,255,from,128);
                painted&=sprites.paint(overlay,10,10,(to+1)%poseCount,true,2,255,to,1,0);
            }
        }
        fprintf(f,"%d directed transitions\n",poseCount*(poseCount-1));
        pass&=require(painted,"all pose blends, each interrupted halfway");
    }
    const auto baseline=count();
    for(size_t j=0;j<40;++j)ok&=select(packs[j%packs.size()],1);
    pass&=require(ok&&count()<=baseline+1,"40 character changes without GDI growth");
    pass&=require(!select(L"__nonexistent__",1)&&sprites.paint(overlay,0,0,0,false),"bad pack preserves previous frames");
    select(packs.front(),1);
    Motion m;
    Rect r{0,0,1920,1080};
    auto frame=[&](Ms t,int x=400,int y=410){return m.frame(t,x,y,52,r,true);};
    auto a=frame(2000);
    auto b=frame(2032,420);
    pass&=require(a.pose==Idle&&a.delay==3000&&b.pose>=1&&b.pose<=4,"idle and walk");
    m.click(2064,true,true,420,410);
    pass&=require(frame(2064,420).pose==Tap&&frame(2100,450).pose>=Push1,"tap and push");
    m.click(2110,true,false,450,410);
    m.wheel(2200,-120);
    pass&=require(frame(2410,450).pose==Slide,"downward slide");
    m.click(2640,false,true,450,410);
    pass&=require(frame(2690,450).pose==Crouch&&frame(2820,450).pose==Jump,"legacy pack fallback jump");
    m.action(3200,Call,500);
    pass&=require(frame(3300,450).pose==Call,"audio reaction");
    for(Ms t=3400;t<4400;t+=32)frame(t,450);
    pass&=require(frame(6250,450).pose==Sit,"sit after 3 seconds");
    for(Ms t=15200;t<15700;t+=16)a=frame(t,450);
    pass&=require(a.pose==pet::Sleep&&!a.delay&&frame(15700,458).pose==Crouch,"sleep stops timer, movement wakes");
    m.reset();frame(20000);
    for(int i=0;i<6;++i)a=frame(20100+80*i,(i%2)?400:510);
    pass&=require(a.pose==Dizzy,"shake");
    for(int x:{0,1919})for(int y:{0,1079}){
        m.reset();a=frame(0,x,y);
        pass&=require(a.x>=26&&a.x<=1894&&a.y>=26&&a.y<=1054&&std::abs(a.x-x)>26,"edge placement");
    }
    a=m.frame(900,-1020,-510,52,{-1600,-900,0,0},true);
    pass&=require(a.x<0&&a.y<0,"negative monitor coordinates");
    m.reset();frame(0);m.wheel(20,120);
    for(Ms t=20;t<400;t+=10){
        if(t%80==0)m.wheel(t,120);
        a=frame(t);
    }
    m.wheel(400,-120);b=frame(400);
    pass&=require(a.pose==Launch&&b.pose==Crouch&&b.prev==Launch&&b.mix<50&&std::abs(a.y-b.y)<10,
                  "continuous scroll and reversal from current height");
    for(Ms t=410;t<=1100;t+=10)a=frame(t);
    pass&=require(a.pose==Idle&&a.mix==255,"wheel lands and settles");
    m.reset();frame(0);m.click(10,true,true,400,410);
    int seen=0;
    for(int i=1;i<=50;++i){
        a=frame(i*16,400+9*i);
        if(a.pose>=Push1&&a.pose<=Push4)seen|=1<<(a.pose-Push1);
    }
    for(Ms t=816;t<1350;t+=16)a=frame(t,850);
    pass&=require(seen==15&&a.pose==Push1&&a.delay==0,"four push phases, no redraw when held still");
    m.click(1360,true,false,850,410);
    pass&=require(frame(1360,850).pose==Grab&&frame(1600,850).pose==Idle,"push relaxes after release");
    m.setIdlePacks(true,true);m.setExtras(true,true,true);m.setArms(true);m.seed(257);
    int laughCount=0,standCount=0,sitCount=0,hearCount=0;
    for(int i=0;i<1000;++i){
        m.reset();frame(0);a=frame(3000);
        if(a.pose==Grin)++laughCount;
        if(a.pose==Hold1)++standCount;
        if(a.pose==Sit1)++sitCount;
        if(a.pose==Hear1)++hearCount;
    }
    fprintf(f,"1000 stops: laugh=%d, stand=%d, sit=%d, hear=%d\n",laughCount,standCount,sitCount,hearCount);
    pass&=require(laughCount>60&&laughCount<140&&standCount+sitCount+laughCount+hearCount==1000&&
        standCount>240&&hearCount>145&&sitCount>325,"idle choices");
    m.reset();frame(0);m.preview(false);
    const auto still=frame(10);
    bool fixed=still.pose==Hold1;
    for(int i=20;i<=1650;i+=10){
        a=frame(i);
        fixed&=a.x==still.x&&a.y==still.y&&a.angle==0&&a.mirror==still.mirror;
        if(i==230)fixed&=a.pose==Hold4;
        if(i==550)fixed&=a.pose==Glance;
    }
    pass&=require(fixed&&a.pose==Stare,"eye-only glance, fixed head and body");
    m.preview(true);frame(1800);int laughs=0;
    for(Ms t=1810;t<4020;t+=16){
        a=frame(t);
        if(a.pose>=Grin&&a.pose<=LaughFold)laughs|=1<<(a.pose-Grin);
    }
    b=frame(4028,420);
    pass&=require(laughs==255&&b.pose<=Step4&&b.mix<255,"standing laugh, movement interrupts smoothly");
    m.reset();frame(0);m.preview(true);int comic=0;
    for(Ms t=10;t<=5210;t+=10){
        a=frame(t);
        if(a.pose>=Slap&&a.pose<=Side)comic|=1<<(a.pose-Slap);
    }
    pass&=require(comic==255&&a.pose==Sit&&a.mix==255,"laugh covers head, folds, rolls and sits");
    m.reset();frame(0);m.listen();int hears=0;
    for(Ms t=10;t<=3160;t+=10){
        a=frame(t);
        if(a.pose>=Hear1&&a.pose<=Hear4)hears|=1<<(a.pose-Hear1);
    }
    pass&=require(hears==15&&a.pose==Sit,"shoulder gestures settle into sitting");
    m.reset();const int floorY=frame(0).y;
    m.click(20,true,true,400,410);bool planted=true;
    for(Ms t=20;t<=360;t+=10){
        if(t==70)m.click(t,true,false,400,410);
        a=frame(t);planted&=a.y==floorY;
        if(t==150)planted&=a.pose==Tap&&a.mix==255;
    }
    m.click(370,false,true,400,410);frame(370);a=frame(490);
    pass&=require(planted&&a.y==floorY&&a.pose==Guard&&a.mix==255,"tap and right stance keep the same ground");
    m.reset();frame(0);int cheers=0;bool sustained=true;
    for(Ms t=10;t<=1030;t+=10){
        if(t==10||t==150||t==320||t==710)m.action(t,Call,525);
        a=frame(t);
        if(a.pose>=Cheer1&&a.pose<=Cheer4)cheers|=1<<(a.pose-Cheer1);
        if(t>=230&&t<590)sustained&=a.pose==Call;
        if(t==710)sustained&=a.pose>=Cheer3;
        if(t==940)sustained&=a.pose==Call;
    }
    m.click(1040,true,true,400,410);b=frame(1040);
    pass&=require(sustained&&cheers==15&&b.prev==a.pose&&b.mix==1&&b.pose==Tap,
        "volume hold, reverse release, click mid-gesture");
    m.reset();frame(0);m.click(10,true,true,400,410);frame(20,418);
    m.action(30,Call,525);
    bool mixer=true;
    for(Ms t=30;t<=680;t+=10){
        if(t==260)m.click(t,true,false,418,410);
        if(t==300||t==450)m.wheel(t,-120);
        if(t==320||t==470)m.action(t,Call,525);
        a=frame(t,418);
        if(t>=250)mixer&=a.pose==Call;
    }
    m.wheel(690,120);frame(690,418);a=frame(740,418);
    pass&=require(mixer&&a.pose==Crouch,"volume slider and mixer wheel do not restart arms, plain wheel still works");
    m.setIdlePacks(false,false);m.setExtras(true,true,false);
    m.reset();frame(0);bool track=true;
    const int rest[]={Idle,Sit1,Sit2,Sit3,Sit4,Sit,Lie1,Lie2,Lie3,Lie4,pet::Sleep};
    for(int i=1;i<=10;++i){
        a=frame(i<=5?3000+150*(i-1):12000+200*(i-6));
        track&=a.pose==rest[i]&&a.prev==rest[i-1]&&a.mix==1;
    }
    for(Ms t=12810;t<=13300;t+=10)a=frame(t);
    track&=a.delay==0&&a.mix==255;
    for(int i=9;i>=0;--i)track&=frame(13400+43*(9-i),410-i).pose==rest[i];
    for(Ms t=13830;t<14400;t+=10)a=frame(t,415);
    pass&=require(track&&a.pose==Idle&&a.delay>1,"sit, lie, sleep without polling, wake in reverse");
    m.reset();frame(0);frame(12200);a=frame(12230,420);
    m.wheel(12240,120);b=frame(12240,420);
    pass&=require(a.pose==Lie1&&b.prev==Lie1&&b.mix==1&&frame(12450,420).pose==Launch,
        "wake halfway through lying down, wheel during recovery");
    m.reset();a=frame(0);bool turnOk=false;
    for(int i=1;i<=28;++i){
        b=frame(i*10,400-std::min(i,12)*6);
        if(a.mirror!=b.mirror)turnOk=b.turn==0&&b.delay==View::Animate;
        a=b;
    }
    pass&=require(turnOk&&a.turn==255,"turn starts on displayed frame, settles");
    m.setExpanded(true);m.setIdlePacks(true,true);m.setExtras(true,true,true);
    for(int interval:{7,16,33}){
        m.reset();frame(0);m.click(10,true,true,400,410);
        int pushMask=0;
        for(int t=10;t<=1410;t+=interval){
            a=frame(t,400+t/3);
            if(a.pose>=Push1&&a.pose<=Push4)pushMask|=1<<(a.pose-Push1);
            if(a.pose>=Drive1&&a.pose<=Drive4)pushMask|=16<<(a.pose-Drive1);
        }
        for(int t=1420;t<=2050;t+=interval)a=frame(t,870);
        const bool parked=!a.delay&&a.mix==255;
        b=frame(2060,871);
        m.click(2070,true,false,871,410);
        bool releaseOK=frame(2070,871).pose==Grab;
        releaseOK&=frame(2150,871).pose==Strike2&&frame(2210,871).pose==Strike1;
        pass&=require(pushMask==255&&parked&&b.pose==a.pose&&releaseOK&&frame(2330,871).pose==Idle,
            "8 load-bearing steps, pause/resume and release");
        m.reset();frame(0);
        int walkMask=0;
        for(int t=10;t<=1410;t+=interval){
            a=frame(t,400+t/3);
            if(a.pose>=Step1&&a.pose<=Step4)walkMask|=1<<(a.pose-Step1);
            if(a.pose>=Stride1&&a.pose<=Stride4)walkMask|=16<<(a.pose-Stride1);
        }
        pass&=require(walkMask==255,"8 walking steps");
    }
    m.reset();frame(0);m.click(10,false,true,400,410);
    bool guard=frame(10).pose==Guard1&&frame(70).pose==Guard2&&frame(125).pose==Guard3;
    guard&=frame(220).pose==Guard&&frame(565).pose==Guard3&&frame(650).pose==Guard1;
    pass&=require(guard&&frame(730).pose==Idle,"four-key right click, reverse on release");
    m.reset();frame(0);m.click(10,true,true,400,410);
    bool floor=true;
    for(int t=10;t<=320;t+=10){
        a=frame(t);floor&=a.y==floorY;
        if(t==110)floor&=a.pose==Tap;
    }
    pass&=require(floor,"expanded punch stays grounded");
    m.reset();frame(0);m.perform(0);frame(20);a=frame(530,402);
    pass&=require(a.pose==Glance,"shortcut tolerates tiny pointer jitter");
    m.perform(1);int roars=0;bool crown=false;
    int seated=0;bool recovery=true;
    for(int t=550;t<=6550;t+=10){
        a=frame(t,402);
        if(a.pose>=Roar1&&a.pose<=Roll4)roars|=1<<(a.pose-Roar1);
        crown|=a.pose==Crown;
        if(a.pose>=SitUp1&&a.pose<=SitUp4){
            const int depth=a.pose-SitUp1+1;
            recovery&=depth==seated||depth==seated+1;
            seated=depth;
        }
        if(seated)recovery&=a.pose==Sit||a.pose==SitUp1+seated-1;
    }
    pass&=require(roars==255&&crown&&recovery&&seated==4&&a.pose==Sit&&a.mix==255&&a.angle==0,
        "laugh rolls into palm support, feet down and a settled seated hold");
    m.perform(2);int sways=0;bool moderate=true;
    for(int t=6560;t<=10100;t+=10){
        a=frame(t,402);
        if(a.pose>=Bob1&&a.pose<=Bob6)sways|=1<<(a.pose-Bob1);
        moderate&=a.pose!=Sway4&&a.pose!=Sway6&&std::abs(a.angle)<=2;
    }
    pass&=require(sways==63&&moderate,"small counter-sway with level feet and raised arms");
    bool allGestures=true;
    for(int interval:{7,16,33})for(int mode=0;mode<3;mode++){
        m.reset();frame(0);
        if(!mode)m.perform(3);
        int peaks=0,previous=Idle,returnMask=0,holdMs=0;
        bool peakEnded=false;
        for(int t=interval;t<=2990;t+=interval){
            const int delta=t<480?int(std::lround(85*std::sin(t*3.141592653589793/80.))):0;
            if(mode==0&&t>=810&&t<810+interval)m.perform(3);
            a=frame(t,400+(mode==1?delta:0),410+(mode==2?delta:0));
            allGestures&=a.pose!=Finger8&&a.pose!=Finger4;
            if(a.pose==Finger7){
                if(previous!=Finger7)++peaks;
                if(a.mix==255)holdMs+=interval;
                allGestures&=a.alpha==255&&a.turn==255;
            }else if(previous==Finger7)peakEnded=true;
            if(peakEnded&&a.pose>=Return1&&a.pose<=Return4)returnMask|=1<<(a.pose-Return1);
            if(peakEnded&&a.pose==Idle)allGestures&=returnMask==15;
            previous=a.pose;
        }
        allGestures&=peaks==1&&holdMs>=500&&returnMask==15&&a.pose==Idle&&a.mix==255;
    }
    pass&=require(allGestures,"one stable hand extension, lower then turn in 4 stages at 7/16/33 ms");
    m.reset();frame(0);m.perform(3);frame(10);bool edgeStable=true;
    for(int t=20;t<=1590;t+=10){
        a=frame(t,t%160<80?4:1915);
        edgeStable&=!a.mirror&&a.alpha==255&&a.turn==255;
    }
    pass&=require(edgeStable,"repeated edge crossings preserve hand and opacity");
    m.reset();frame(0);m.perform(1);frame(10);frame(5030);a=frame(5040,436);
    pass&=require(a.pose==Lower4&&a.prev==SitUp2&&a.mix==1,"movement during sit-up resumes from the hips");
    m.reset();frame(0);m.perform(1);frame(10);frame(5720,402);a=frame(5760,402);
    pass&=require(a.pose==Sit&&frame(5800,402).pose==Sit,"small jitter does not insert a walk after laughing");
    m.setIdlePacks(false,false);m.setExtras(true,true,false);
    const int descent[]={Idle,Sit1,Sit2,Lower1,Lower2,Lower3,Lower4,Sit,
                         Reach1,Reach2,Reach3,Reach4,Doze1,Doze2,Doze3,Doze4,pet::Sleep};
    bool smoothRest=true;
    for(int interval:{7,16,33}){
        m.reset();const auto ground=frame(0).y;
        int stage=0,opacity=255;
        for(int start:{3000,12000}){
            for(int t=start;t<=start+1400;t+=interval){
                a=frame(t);
                if(stage<16&&a.pose==descent[stage+1])++stage;
                smoothRest&=a.pose==descent[stage]&&a.y==ground;
                if(t<start+(start==3000?796:1120))
                    smoothRest&=a.delay==View::Animate;
                smoothRest&=a.alpha<=opacity&&opacity-a.alpha<=10;
                opacity=a.alpha;
            }
            smoothRest&=a.mix==255&&(start==3000?(stage==7&&a.delay>1):(stage==16&&!a.delay&&opacity==190));
        }
        int visibleSteps=0;
        for(int t=13500;t<14000;t+=interval){
            a=frame(t,440);
            if(a.pose!=Idle&&a.mix>30)++visibleSteps;
        }
        smoothRest&=visibleSteps>=10&&a.pose==Idle&&a.mix==255;
        for(int stop:{3420,3700,12200,12650,13000,13400}){
            m.reset();frame(0);
            for(int t=3000;t<=stop;t+=interval)a=frame(t);
            b=frame(stop+1,410);
            smoothRest&=b.prev==a.pose&&b.mix==1;
            m.wheel(stop+10,120);
            const auto next=frame(stop+175,410);
            smoothRest&=next.pose==Crouch||next.pose==Arc1||next.pose==Launch;
        }
    }
    pass&=require(smoothRest,"continuous sit and prone tracks, sleep timer off, move and wheel at 7/16/33 ms");
    m.setExpanded(true,true,false);m.reset();frame(0);
    pass&=require(frame(3300).pose==Sit3&&frame(12600).pose==Lie4,"earlier packs without new rest poses");
    m.setIdlePacks(true,true);m.setExtras(true,true,true);
    m.setExpanded(true,false);m.reset();frame(0);m.perform(3);bool compatible=true;
    for(int t=10;t<=2400;t+=10)compatible&=frame(t).pose<=Arc2;
    pass&=require(compatible,"1.3.0 packs only use available poses");
    m.setExpanded(true);
    m.reset();frame(0);bool noFalse=true;
    for(int i=1;i<=60;i++){
        if(i==31)m.click(i*65,true,true,400,410);
        a=frame(i*65,400+(i%2)*(i<=30?10:85));
        noFalse&=a.pose<Finger1||a.pose>Finger8;
    }
    pass&=require(noFalse,"jitter and dragging never trigger shake");
    memory();
    // Exercise the production wait + paint path. Never synthesize system input.
    screen({400,260});
    for(unsigned rate:{60u,120u}){
        timing.display(rate);motion.reset();
        std::vector<double> elapsed;
        const double start=timing.milliseconds();
        double prior=start;
        const auto cpu=cpuTime();
        for(int i=0;i<120;++i){
            timing.frame(false);
            while(!timing.wait(500)){
                MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);
                if(timing.milliseconds()-prior>1000){fclose(f);return 17;}
            }
            POINT p{400+std::lround(215*std::sin(i*.084)),260+std::lround(107*std::cos(i*.109))};
            if(!render(timing.now(),p))pass=false;
            const double end=timing.milliseconds();elapsed.push_back(end-prior);prior=end;
        }
        timing.stop();
        std::sort(elapsed.begin(),elapsed.end());
        fprintf(f,"target=%u mean=%.3f p95=%.3f max=%.3f ms, process CPU time=%.3f ms\n",
            rate,(prior-start)/120,elapsed[113],elapsed.back(),(cpuTime()-cpu)*.0001);
        memory();fflush(f);
    }
    volume.stop();
    fprintf(f,"%s\n",pass?"PASS":"FAIL");
    fclose(f);
    return pass?0:13;
}
