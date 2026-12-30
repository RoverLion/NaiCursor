#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shellscalingapi.h>
#include <mmsystem.h>
#include <psapi.h>
#include <algorithm>
#include <string>
#include <vector>
#include <cstdio>
#include "sprites.h"
#include "motion.h"
#include "extra_menu.h"
#include "frame_clock.h"
#include "origin.h"
#include "volume.h"
#include "hotkeys.h"

#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"shcore.lib")
#pragma comment(lib,"winmm.lib")
#pragma comment(lib,"psapi.lib")
using namespace pet;
using std::wstring;
constexpr UINT TRAY=WM_APP+1,VOLUME=WM_APP+2,WAKE=WM_APP+3;
constexpr UINT_PTR RETRY_TRAY=18;
constexpr wchar_t APP[]=L"奶蛙小精灵（鼠标伴侣）", CLASSNAME[]=L"TailCursor.Controller.1";
enum Cmd : UINT { PAUSE=1,SOUND,ENABLE_VOL,ECO,OPEN,REFRESH,QUIT,SHOW,SHORTCUTS,ANIMATION,
                  STRETCH=ANIMATION+Motion::stretchAction,
                  SMALL=20,MEDIUM,LARGE,XLARGE_PET,EXTRA=40,FIRST=100 };
static_assert(STRETCH>=ANIMATION+4 && STRETCH<SMALL);
static_assert(EXTRA>XLARGE_PET && EXTRA+lastExtra<FIRST);
constexpr int sizes[]={36,52,72,96};
static bool exists(const wstring& file) {
    DWORD a=GetFileAttributesW(file.c_str());
    return a!=INVALID_FILE_ATTRIBUTES && !(a&FILE_ATTRIBUTE_DIRECTORY);
}
static wstring executableDir(){
    wchar_t file[32768]{};
    GetModuleFileNameW(nullptr,file,32768);
    wstring path=file;
    return path.substr(0,path.rfind(L'\\'));
}
static wstring displayName(const wstring &id){
    if(id==L"Nailoong")return L"奶蛙";
    wstring label;
    for(auto c:id){ label+=c; if(c==L'&')label+=c; }
    return label;
}
static LRESULT CALLBACK OverlayProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_NCHITTEST)return HTTRANSPARENT;
    if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(msg==WM_CLOSE)return 0;
    return DefWindowProcW(h,msg,w,l);
}
class Companion {
    HINSTANCE instance=GetModuleHandleW(nullptr);
    HWND owner=nullptr,overlay=nullptr;
    UINT restart=RegisterWindowMessageW(L"TaskbarCreated");
    NOTIFYICONDATAW ni{};
    bool tray=false,paused=false,eco=false,sound=true,volumeOn=true;
    unsigned attempts=0;
    bool testing=false,inMenu=false,raw=false,hidden=false,dirty=true;
    bool liveTest=false,tickPending=false;
    UINT sizeIndex=1;
    int pixels=0;
    FrameClock timing;
    Ms lastSound=0,nextClockCheck=0;
    HMONITOR monitor=nullptr;
    Rect bounds{};
    UINT dpi=96;
    wstring root=executableDir(),library=root+L"\\Characters",config,current;
    std::vector<wstring> packs;
    Sprites sprites;
    Motion motion;
    VolumeMonitor volume;
    AnimationHotkeys hotkeys;
    AnimationHotkeys::Actions available{};
    View last{};
    void prefs(){
        wchar_t dir[MAX_PATH]{};
        if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,dir))){
            config=wstring(dir)+L"\\TailCursor\\settings.ini";
            hotkeys.load(config);
            sizeIndex=std::min(3u,GetPrivateProfileIntW(L"Pet",L"Size",1,config.c_str()));
            eco=GetPrivateProfileIntW(L"Pet",L"Eco",0,config.c_str())!=0;
            sound=GetPrivateProfileIntW(L"Pet",L"Sound",1,config.c_str())!=0;
            volumeOn=GetPrivateProfileIntW(L"Pet",L"Volume",1,config.c_str())!=0;
            wchar_t buf[256]{};
            GetPrivateProfileStringW(L"Pet",L"Character",L"Nailoong",buf,256,config.c_str());
            current=buf;
        }
    }
    bool save(){
        if(testing||config.empty())return false;
        CreateDirectoryW(config.substr(0,config.rfind(L'\\')).c_str(),nullptr);
        // The UTF-16 BOM keeps custom folder names lossless for GetPrivateProfileStringW.
        const wstring contents=L"\uFEFF[Pet]\r\nCharacter="+current+L"\r\nSize="+std::to_wstring(sizeIndex)
           +L"\r\nEco="+std::to_wstring(eco)+L"\r\nSound="+std::to_wstring(sound)
           +L"\r\nVolume="+std::to_wstring(volumeOn)+L"\r\n"+hotkeys.settings();
        const auto temp=config+L".tmp";
        HANDLE h=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(h==INVALID_HANDLE_VALUE)return false;
        const auto bytes=static_cast<DWORD>(sizeof(wchar_t)*contents.size());
        DWORD n=0;
        bool written=WriteFile(h,contents.data(),bytes,&n,nullptr)&&n==bytes;
        CloseHandle(h);
        if(written&&MoveFileExW(temp.c_str(),config.c_str(),MOVEFILE_REPLACE_EXISTING))return true;
        DeleteFileW(temp.c_str());
        return false;
    }
    void scan(){
        packs.clear();
        WIN32_FIND_DATAW item{};
        HANDLE it=FindFirstFileW((library+L"\\*").c_str(),&item);
        if(it==INVALID_HANDLE_VALUE)return;
        do{
            if(!(item.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) || item.cFileName[0]==L'.')continue;
            if(exists(library+L"\\"+item.cFileName+L"\\idle.png"))packs.emplace_back(item.cFileName);
        }while(packs.size()<200 && FindNextFileW(it,&item));
        FindClose(it);
        std::sort(packs.begin(),packs.end());
    }
    void stopSound(){
        if(lastSound)PlaySoundW(nullptr,nullptr,0);
        lastSound=0;
    }
    bool select(const wstring& name,UINT index,bool rescale=false){
        int px=std::clamp(MulDiv(sizes[index],int(dpi),96),24,256);
        if(!sprites.load(library+L"\\"+name,px,name==L"Nailoong"))return false;
        if(current!=name)stopSound();
        pixels=px; current=name; sizeIndex=index;
        if(!rescale)motion.reset();
        const auto previous=available;
        available={sprites.has(Stare,Glance),sprites.has(Grin,LaughFold)&&sprites.has(Slap,Side),
                   sprites.has(Hear1,Hear4),sprites.has(Idle,Arc2)};
        available[4]=sprites.has(Stretch1,Stretch13);
        for(int i=5;i<pet::baseActions;++i)
            available[i]=pet::hasAction(i)&&sprites.has(Idle,poseCount-1);
        const int base=pet::baseActions;
        available[base]=available[base+1]=available[base+2]=available[base+4]=available[base+5]=sprites.has(Idle,Arc2);
        available[base+3]=sprites.has(Guard,Guard);
        available[base+6]=sprites.has(Hear1,Hear4);
        available[base+7]=available[base+8]=sprites.has(Sit1,Lie4);
        available[base+9]=sprites.has(Idle,Idle);
        motion.setIdlePacks(available[1],available[0]);
        motion.setExtras(sprites.has(Guard,Guard),sprites.has(Sit1,Lie4),available[2]);
        motion.setArms(sprites.has(Cheer1,Hold4));
        motion.setExpanded(available[3],sprites.has(Return1,Bob6),sprites.has(Lower1,Doze4));
        motion.enableStretch(sprites.has(Stretch1,Stretch13));
        motion.enableExtras(sprites.has(Idle,poseCount-1));
        if(raw&&!testing&&!liveTest&&available!=previous)hotkeys.start(owner,available);
        dirty=true;
        return true;
    }
    bool initial(){
        scan();
        if(std::find(packs.begin(),packs.end(),current)!=packs.end() && select(current,sizeIndex))return true;
        for(auto& pack:packs)if(select(pack,sizeIndex))return true;
        return false;
    }
    void screen(POINT pt){
        HMONITOR m=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
        if(m==monitor)return;
        MONITORINFOEXW mi{};mi.cbSize=sizeof(mi);
        if(!GetMonitorInfoW(m,&mi))return;
        const RECT& b=mi.rcMonitor;
        bounds={b.left,b.top,b.right,b.bottom};
        monitor=m;
        DEVMODEW mode{};mode.dmSize=sizeof(mode);
        timing.display(EnumDisplaySettingsW(mi.szDevice,ENUM_CURRENT_SETTINGS,&mode)?mode.dmDisplayFrequency:60);
        UINT x=96,y=96;
        if(FAILED(GetDpiForMonitor(m,MDT_EFFECTIVE_DPI,&x,&y)))x=96;
        if(dpi!=x){
            dpi=x;
            if(pixels)select(current,sizeIndex,true);
        }
    }
    void tip(){
        const wstring title=wstring(APP)+L"  ·  "+displayName(current)+(paused?L"（已暂停）":L"")+L"\n单击暂停或继续，右键切换角色";
        wcsncpy_s(ni.szTip,title.c_str(),_TRUNCATE);
        if(tray)Shell_NotifyIconW(NIM_MODIFY,&ni);
    }
    bool addTray(){
        ni.cbSize=sizeof(ni);ni.hWnd=owner;ni.uID=1;
        ni.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;
        ni.uCallbackMessage=TRAY;
        ni.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));
        tip();
        tray=Shell_NotifyIconW(NIM_ADD,&ni)!=FALSE;
        return tray;
    }
    void recoverTray(){
        KillTimer(owner,RETRY_TRAY);
        if(addTray()){attempts=0;return;}
        // Explorer can broadcast TaskbarCreated before it accepts icon requests.
        // Never leave an invisible background app without a way to quit.
        if(++attempts>=12||!SetTimer(owner,RETRY_TRAY,1250,nullptr))PostQuitMessage(0);
    }
    bool listen(bool on){
        RAWINPUTDEVICE mouse{1,2,DWORD(on?RIDEV_INPUTSINK:RIDEV_REMOVE),on?owner:nullptr};
        if(!RegisterRawInputDevices(&mouse,1,sizeof(mouse)))return false;
        raw=on;return true;
    }
    void wake(){if(!testing&&!paused&&!inMenu&&!tickPending)timing.input();}
    bool pump(DWORD timeout=INFINITE){
        tickPending=timing.wait(timeout);
        // Bound message draining so a high polling rate cannot starve a pending paint.
        MSG msg{};
        for(int n=0;n<64&&PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);++n){
            if(msg.message==WM_QUIT)return false;
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        if(tickPending)update();
        tickPending=false;
        return true;
    }
    bool render(Ms now,POINT pt){
        screen(pt);
        // Sample local time on an existing frame. Never wake a sleeping pet.
        if(now>=nextClockCheck){
            SYSTEMTIME local{};
            GetLocalTime(&local);
            motion.night(local.wHour>=22||local.wHour<6);
            nextClockCheck=now+60000;
        }
        auto v=motion.frame(now,pt.x,pt.y,pixels,bounds,eco);
        if(dirty||v.x!=last.x||v.y!=last.y||v.pose!=last.pose||v.angle!=last.angle||
           v.mirror!=last.mirror||v.alpha!=last.alpha||v.mix!=last.mix||v.turn!=last.turn||
           (v.mix<255&&v.prev!=last.prev)){
            int pad=sprites.extent()/2;
            if(!sprites.paint(overlay,v.x-pad,v.y-pad,v.pose,v.mirror,v.angle,v.alpha,v.prev,v.mix,v.turn))return false;
            dirty=false;
        }
        last=v;
        return true;
    }
    void update(){
        if(paused||inMenu){timing.stop();return;}
        CURSORINFO c{};c.cbSize=sizeof(c);
        if(!GetCursorInfo(&c)||c.flags!=CURSOR_SHOWING){
            if(!hidden)ShowWindow(overlay,SW_HIDE);
            hidden=true;motion.reset();timing.stop();
            return;
        }
        if(!render(timing.now(),c.ptScreenPos)){dirty=true;timing.later(500);return;}
        if(last.delay==View::Animate)timing.frame(eco);
        else timing.later(last.delay);
        if(hidden){
            SetWindowPos(overlay,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
            hidden=false;
        }
    }
    void mouseEvent(LPARAM l){
        if(paused||inMenu)return;
        RAWINPUT data{};
        UINT n=sizeof(data);
        if(GetRawInputData(reinterpret_cast<HRAWINPUT>(l),RID_INPUT,&data,&n,sizeof(RAWINPUTHEADER))==UINT(-1)
                ||data.header.dwType!=RIM_TYPEMOUSE)return;
        auto& m=data.data.mouse;
        USHORT f=m.usButtonFlags;
        if(f){
            POINT pt{}; GetCursorPos(&pt); const Ms now=timing.now();
            if(f&RI_MOUSE_LEFT_BUTTON_DOWN)motion.click(now,true,true,pt.x,pt.y);
            if(f&RI_MOUSE_LEFT_BUTTON_UP)motion.click(now,true,false,pt.x,pt.y);
            if(f&RI_MOUSE_RIGHT_BUTTON_DOWN)motion.click(now,false,true,pt.x,pt.y);
            if(f&RI_MOUSE_MIDDLE_BUTTON_DOWN)motion.middle(now);
            if(f&(RI_MOUSE_WHEEL|RI_MOUSE_HWHEEL))motion.wheel(now,static_cast<SHORT>(m.usButtonData));
        }
        wake();
    }
    void react(bool audible){
        if(paused||inMenu)return;
        Ms now=timing.now();
        motion.action(now,Call,525);
        if(audible && sound && !testing && !liveTest && (!lastSound||now-lastSound>850)){
            lastSound=now;
            wstring path=library+L"\\"+current+L"\\chirp.wav";
            if(!exists(path))path=root+L"\\chirp.wav";
            if(exists(path))PlaySoundW(path.c_str(),nullptr,SND_ASYNC|SND_FILENAME|SND_NODEFAULT|SND_NOSTOP);
        }
        wake();
    }
    void error(const wchar_t* text){
        if(!testing)MessageBoxW(nullptr,text,APP,MB_ICONWARNING|MB_OK);
    }
    bool run(bool on){
        if(!on){
            paused=true;timing.stop();
            hotkeys.stop();
            stopSound();
            if(raw)listen(false);
            volume.stop();
            ShowWindow(overlay,SW_HIDE);hidden=true;
            motion.reset();
        }else{
            if(!listen(true))return false;
            paused=false;
            if(!liveTest&&!testing)hotkeys.start(owner,available);
            if(volumeOn)volume.start(owner,VOLUME);
            motion.reset();motion.action(timing.now(),Jump,465);
            hidden=true;dirty=true;
            update();
        }
        tip();
        return true;
    }
    bool command(UINT id){
        if(id==QUIT){PostQuitMessage(0);return true;}
        if(id==OPEN){ShellExecuteW(nullptr,L"open",library.c_str(),nullptr,nullptr,SW_SHOWNORMAL);return true;}
        if(id==PAUSE){if(!run(paused))error(L"暂时无法接收鼠标输入。");return true;}
        if(id==SHOW){react(true);return true;}
        if(id==SHORTCUTS){
            inMenu=true;timing.stop();
            ShowWindow(overlay,SW_HIDE);hidden=true;
            const auto result=hotkeys.edit(instance,owner,available,paused);
            if(result==-1)error(L"暂时无法打开快捷键设置。");
            if(result==IDOK&&!save())error(L"快捷键已应用，但设置文件写入失败。重启后将恢复上次保存的设置。");
            inMenu=false;wake();return true;
        }
        if(id>=ANIMATION&&id<ANIMATION+4){
            const int i=int(id-ANIMATION);
            if(!paused&&!inMenu&&available[i]){motion.perform(i);wake();}
            return true;
        }
        if(id==STRETCH){
            if(!paused&&!inMenu&&sprites.has(Stretch1,Stretch13)){motion.perform(Motion::stretchAction);wake();}
            return true;
        }
        if(id>EXTRA&&id<=EXTRA+lastExtra&&extraMenu[id-EXTRA]){
            if(!paused&&!inMenu&&sprites.has(Idle,poseCount-1)){motion.playExtra(int(id-EXTRA));wake();}
            return true;
        }
        bool ok=true;
        if(id==ECO)eco=!eco;
        else if(id==SOUND){sound=!sound;if(sound)react(true);else stopSound();}
        else if(id==ENABLE_VOL){
            volumeOn=!volumeOn;
            if(!volumeOn){volume.stop();stopSound();}
            else if(!paused)volume.start(owner,VOLUME);
        }
        else if(id>=SMALL&&id<=XLARGE_PET)ok=select(current,id-SMALL);
        else if(id>=FIRST&&size_t(id-FIRST)<packs.size())ok=select(packs[id-FIRST],sizeIndex);
        else if(id==REFRESH){scan();ok=select(current,sizeIndex);}
        else return false;
        if(!ok){
            error(L"角色载入失败，已保留原角色。请检查角色文件夹里的 idle.png 是否有效。");
            return false;
        }
        if(dirty&&!paused)motion.action(timing.now(),Jump,450);
        tip();save();wake();return true;
    }
    void menu(){
        if(inMenu)return;
        inMenu=true;
        timing.stop();
        motion.cancelHold();
        scan();
        HMENU m=CreatePopupMenu(), characters=CreatePopupMenu(), size=CreatePopupMenu();
        for(size_t i=0;i<packs.size();++i)
            AppendMenuW(characters,packs[i]==current?MF_CHECKED:MF_STRING,FIRST+i,displayName(packs[i]).c_str());
        if(!packs.empty())AppendMenuW(characters,MF_SEPARATOR,0,nullptr);
        AppendMenuW(characters,MF_STRING,OPEN,L"打开角色文件夹");
        AppendMenuW(characters,MF_STRING,REFRESH,L"重新载入");
        const wchar_t* names[]={L"小巧  ·  36",L"适中  ·  52",L"大号  ·  72",L"特大  ·  96"};
        for(UINT i=0;i<4;++i)AppendMenuW(size,i==sizeIndex?MF_CHECKED:MF_STRING,SMALL+i,names[i]);
        AppendMenuW(m,MF_STRING,PAUSE,paused?L"继续跟随":L"暂停并隐藏");
        SetMenuDefaultItem(m,PAUSE,FALSE);
        AppendMenuW(m,MF_POPUP,reinterpret_cast<UINT_PTR>(characters),(L"切换角色    "+displayName(current)).c_str());
        AppendMenuW(m,MF_POPUP,reinterpret_cast<UINT_PTR>(size),L"角色大小");
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        AppendMenuW(m,eco?MF_CHECKED:MF_STRING,ECO,L"省电模式");
        AppendMenuW(m,volumeOn?MF_CHECKED:MF_STRING,ENABLE_VOL,L"调音量时回应");
        AppendMenuW(m,sound?MF_CHECKED:MF_STRING,SOUND,L"开启叫声");
        AppendMenuW(m,paused?MF_GRAYED:MF_STRING,SHOW,L"打个招呼");
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        for(int i=0;i<4;++i)if(available[i])
            AppendMenuW(m,paused?MF_GRAYED:MF_STRING,ANIMATION+i,hotkeys.menuLabel(i,paused).c_str());
        if(sprites.has(Stretch1,Stretch13))
            AppendMenuW(m,paused?MF_GRAYED:MF_STRING,STRETCH,L"伸懒腰揉眼睛");
        if(sprites.has(Idle,poseCount-1)){
            HMENU actions=CreatePopupMenu();
            for(int id=1;id<=lastExtra;++id){
                if(!extraMenu[id])continue;
                if(extraMenuDivider(id))AppendMenuW(actions,MF_SEPARATOR,0,nullptr);
                wchar_t label[64]{};
                if(MultiByteToWideChar(CP_UTF8,0,extraMenu[id],-1,label,ARRAYSIZE(label)))
                    AppendMenuW(actions,MF_STRING,EXTRA+id,label);
            }
            AppendMenuW(m,MF_POPUP|(paused?MF_GRAYED:MF_STRING),reinterpret_cast<UINT_PTR>(actions),L"更多动作");
        }
        AppendMenuW(m,MF_STRING,SHORTCUTS,L"动画快捷键…");
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        AppendMenuW(m,MF_STRING,QUIT,L"退出");
        POINT pt{};GetCursorPos(&pt);SetForegroundWindow(owner);
        UINT id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,
                               pt.x,pt.y,0,owner,nullptr);
        PostMessageW(owner,WM_NULL,0,0);
        DestroyMenu(m);
        inMenu=false;
        if(id)command(id);
        wake();
    }
    static LRESULT CALLBACK dispatch(HWND h,UINT msg,WPARAM w,LPARAM l){
        auto self=reinterpret_cast<Companion*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(!self)return DefWindowProcW(h,msg,w,l);
        if(msg==self->restart && msg && !self->testing){
            self->tray=false;self->recoverTray();return 0;
        }
        switch(msg){
        case WM_HOTKEY:{
            const int i=self->hotkeys.action(w,l);
            if(i>=0&&self->available[i]&&!self->paused&&!self->inMenu){
                pet::playAction(self->motion,i);self->wake();
            }
            return 0;
        }
        case WM_INPUT:self->mouseEvent(l);break;
        case WM_TIMER:
            if(w==RETRY_TRAY&&!self->tray)self->recoverTray();
            return 0;
        case TRAY:
            if(self->inMenu)return 0;
            if(l==WM_RBUTTONUP)self->menu();
            else if(l==WM_LBUTTONUP)self->command(PAUSE);
            return 0;
        case VOLUME:
            if(self->volumeOn&&!self->paused){
                if(w)self->volume.refresh();
                else self->react(true);
            }return 0;
        case WAKE:
            if(self->inMenu)return 0;
            if(!self->tray&&!self->testing)self->recoverTray();
            if(self->paused)self->run(true);
            else self->react(false);
            return 0;
        case WM_DISPLAYCHANGE:case WM_SETTINGCHANGE:case WM_POWERBROADCAST:
            self->monitor=nullptr;self->dirty=true;self->wake();break;
        case WM_CLOSE:PostQuitMessage(0);return 0;
        }
        return DefWindowProcW(h,msg,w,l);
    }
    bool create(){
        WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.hInstance=instance;
        wc.lpfnWndProc=dispatch;wc.lpszClassName=CLASSNAME;
        if(!RegisterClassExW(&wc))return false;
        owner=CreateWindowExW(WS_EX_TOOLWINDOW,CLASSNAME,APP,WS_POPUP,
                              0,0,0,0,nullptr,nullptr,instance,nullptr);
        if(!owner)return false;
        SetWindowLongPtrW(owner,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(this));
        wc.lpfnWndProc=OverlayProc;wc.lpszClassName=L"TailCursor.Surface";
        if(!RegisterClassExW(&wc))return false;
        overlay=CreateWindowExW(WS_EX_LAYERED|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|
                   WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,L"",WS_POPUP,
                   0,0,1,1,nullptr,nullptr,instance,nullptr);
        return overlay!=nullptr;
    }
    int check();
public:
    int start(bool test, bool live){
        testing=test;liveTest=live;
        motion.seed(static_cast<unsigned>(timing.now())^GetCurrentProcessId());
        if(!create()){error(L"无法创建透明窗口。");return 2;}
        if(testing)return check();
        if(!liveTest)prefs();
        POINT pt{};GetCursorPos(&pt);screen(pt);
        if(!initial()){error(L"没有可用角色。请先完整解压，确认 Characters 文件夹与程序放在一起。");return 3;}
        if(!addTray()){error(L"无法创建托盘图标。请在 Windows 资源管理器启动后重试。");return 4;}
        if(!run(true)){error(L"无法接收鼠标输入。");return 5;}
        if(liveTest)return liveCheck();
        while(pump()){}
        return 0;
    }
    int liveCheck();
    ~Companion(){
        timing.stop();
        hotkeys.stop();
        stopSound();
        if(raw)listen(false);
        volume.stop();
        if(tray)Shell_NotifyIconW(NIM_DELETE,&ni);
        if(overlay)DestroyWindow(overlay);
        if(owner)DestroyWindow(owner);
    }
};

#include "check.h"

// Only opt-in updates hand off to the new process. Use the existing controller's
// normal shutdown path and never terminate a process or modify startup settings.
static bool requestHandoff(HWND prior){
    DWORD pid=0;
    if(!prior||!GetWindowThreadProcessId(prior,&pid))return false;
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid);
    if(!process)return false;
    wchar_t path[32768]{};DWORD count=32768;
    const auto here=executableDir();
    bool ok=QueryFullProcessImageNameW(process,0,path,&count)!=FALSE;
    if(ok){
        const wstring oldName=path;
        auto base=oldName.substr(oldName.find_last_of(L'\\')+1);
        const auto archive=here.substr(0,here.rfind(L'\\'))+L"\\build\\TailCursor-v";
        ok=_wcsicmp(base.c_str(),L"TailCursor.exe")==0||
           _wcsnicmp(oldName.c_str(),archive.c_str(),archive.size())==0;
    }
    if(ok)ok=exists(here+L"\\Characters\\Nailoong\\idle.png")&&
             PostMessageW(prior,WM_CLOSE,0,0)&&WaitForSingleObject(process,4000)==WAIT_OBJECT_0;
    CloseHandle(process);
    return ok;
}

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR args,int){
    const bool testing=wcscmp(args,L"--check")==0;
    const bool replace=wcscmp(args,L"--replace")==0;
    const bool live=wcscmp(args,L"--live-check")==0;
    HANDLE mutex=nullptr;
    if(!testing){
        mutex=CreateMutexW(nullptr,FALSE,L"Local\\TailCursor.Nailoong.1");
        if(mutex&&GetLastError()==ERROR_ALREADY_EXISTS){
            auto prior=FindWindowW(CLASSNAME,nullptr);
            if(!replace){
                if(prior&&!live)PostMessageW(prior,WAKE,0,0);
                CloseHandle(mutex);return live?18:0;
            }
            if(!requestHandoff(prior)){CloseHandle(mutex);return 19;}
        }
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 1;
    int code=0;
    {Companion app;code=app.start(testing,live);}
    CoUninitialize();
    if(mutex)CloseHandle(mutex);
    return code;
}
