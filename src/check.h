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
    Ms start=GetTickCount64(), prev=start, cpu=cpuTime();
    bool shown=false;
    for(int limit:{1800,13000,17800}){
        for(;;){
            MSG msg{};
            while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
                if(msg.message==WM_QUIT){fclose(f);return 15;}
                DispatchMessageW(&msg);
            }
            Ms now=GetTickCount64();
            if(now>=start+limit)break;
            MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(start+limit-now),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        }
        PROCESS_MEMORY_COUNTERS_EX m{};
        GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m),sizeof(m));
        shown|=IsWindowVisible(overlay)!=0 && !dirty;
        auto t=GetTickCount64(),c=cpuTime();
        fprintf(f,"window shown=%d, pose=%d, timer=%d, private=%.2f MiB working set=%.2f MiB interval=%llu ms cpu=%.2f ms\n",
          int(shown),last.pose,next?1:0,m.PrivateUsage/1048576.,m.WorkingSetSize/1048576.,t-prev,(c-cpu)*.0001);
        fflush(f);
        prev=t;cpu=c;
    }
    run(false);
    bool stopped=!raw&&!next&&!IsWindowVisible(overlay);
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
            for(int i=0;i<12;++i){
                ok&=sprites.paint(overlay,5,10,i,true,30*i);
                ok&=sprites.paint(overlay,6,10,i,false);
                ok&=sprites.paint(overlay,7,11,i,false);
            }
        }
    }
    pass&=require(ok,"all packs/sizes/poses + mirror, rotate, move");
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
    pass&=require(frame(2064,420).pose==Tap&&frame(2100,450).pose==Grab,"tap and drag");
    m.click(2110,true,false,450,410);
    m.wheel(2200,-1);
    pass&=require(frame(2410,450).angle==-180,"wheel rotation");
    m.click(2640,false,true,450,410);
    pass&=require(frame(2690,450).pose==Jump,"right click jumps");
    m.action(3200,Call,500);
    pass&=require(frame(3300,450).pose==Call,"audio reaction");
    for(Ms t=3400;t<4400;t+=32)frame(t,450);
    pass&=require(frame(6250,450).pose==Sit,"sit after 3 seconds");
    a=frame(15200,450);
    pass&=require(a.pose==pet::Sleep&&!a.delay&&frame(15300,458).pose==Jump,"sleep stops timer, movement wakes");
    m.reset();frame(20000);
    for(int i=0;i<6;++i)a=frame(20100+80*i,(i%2)?400:510);
    pass&=require(a.pose==Dizzy,"shake");
    for(int x:{0,1919})for(int y:{0,1079}){
        m.reset();a=frame(0,x,y);
        pass&=require(a.x>=26&&a.x<=1894&&a.y>=26&&a.y<=1054&&std::abs(a.x-x)>26,"edge placement");
    }
    a=m.frame(900,-1020,-510,52,{-1600,-900,0,0},true);
    pass&=require(a.x<0&&a.y<0,"negative monitor coordinates");
    memory();
    // Exercise the real window update path at nominal eco timing for 3 s.
    auto pump=[](Ms end){
        MSG msg{};
        for(;;){
            while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);
            Ms now=GetTickCount64();
            if(now>=end)break;
            MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(end-now),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        }
    };
    auto measure=[&](const char* label,Ms start,Ms cpu){
        fprintf(f,"%s wall=%llu ms process_cpu=%.2f ms\n",label,GetTickCount64()-start,(cpuTime()-cpu)*.0001);
        memory();fflush(f);
    };
    Ms start=GetTickCount64(),cpu=cpuTime();
    for(int i=0;i<96;++i){
        POINT p{400+std::lround(215*std::sin(i*.14)),260+std::lround(107*std::cos(i*.17))};
        if(!render(start+i*32,p))pass=false;
        pump(start+(i+1)*32);
    }
    measure("96 simulated moves",start,cpu);
    start=GetTickCount64();cpu=cpuTime();
    pump(start+4000);
    measure("idle",start,cpu);
    volume.stop();
    fprintf(f,"%s\n",pass?"PASS":"FAIL");
    fclose(f);
    return pass?0:13;
}
