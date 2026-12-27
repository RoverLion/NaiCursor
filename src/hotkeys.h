#pragma once

#include <windows.h>
#include <commctrl.h>
#include <array>
#include <string>
#include "hotkey_ids.h"
#pragma comment(lib,"comctl32.lib")

// Global shortcuts use RegisterHotKey only. The keyboard recorder is a standard
// Windows hotkey control that receives input exclusively while it has focus.
class AnimationHotkeys {
public:
    static constexpr int count=4;
    using Actions=std::array<bool,count>;
    static constexpr const wchar_t* names[count]={L"惊鸿一瞥",L"捧腹大笑",L"听到了，听到了",L"竖中指"};
private:
    using Keys=std::array<WORD,count>;
    static constexpr const wchar_t* fields[count]={L"Glance",L"Laugh",L"Hear",L"Gesture"};
    static constexpr int first=0x22a0;
    static Keys defaults(){
        Keys keys{};
        for(int i=0;i<count;++i)keys[i]=MAKEWORD('1'+i,HOTKEYF_CONTROL|HOTKEYF_SHIFT);
        return keys;
    }
    Keys keys=defaults();
    Actions bound{},available{};
    HWND target=nullptr;
    HFONT titleFont=nullptr;
    bool warning=false;
    int conflict=-1;

    static unsigned modifiers(WORD key){
        const auto flags=HIBYTE(key);
        return ((flags&HOTKEYF_CONTROL)?MOD_CONTROL:0)|((flags&HOTKEYF_ALT)?MOD_ALT:0)|
               ((flags&HOTKEYF_SHIFT)?MOD_SHIFT:0);
    }
    static bool valid(WORD key){
        const BYTE vk=LOBYTE(key);
        if(!key)return true;
        if(!(modifiers(key)&(MOD_CONTROL|MOD_ALT)))return false;
        return vk>VK_XBUTTON2&&vk!=VK_F12&&vk!=VK_CONTROL&&vk!=VK_MENU&&vk!=VK_SHIFT&&
               vk!=VK_LWIN&&vk!=VK_RWIN&&vk!=VK_PROCESSKEY&&vk!=VK_PACKET;
    }
    static std::wstring format(WORD key){
        std::wstring result;
        if(modifiers(key)&MOD_CONTROL)result+=L"Ctrl+";
        if(modifiers(key)&MOD_ALT)result+=L"Alt+";
        if(modifiers(key)&MOD_SHIFT)result+=L"Shift+";
        const BYTE vk=LOBYTE(key);
        if((vk>='A'&&vk<='Z')||(vk>='0'&&vk<='9'))return result+wchar_t(vk);
        wchar_t buf[48]{};
        const UINT scan=MapVirtualKeyW(vk,MAPVK_VK_TO_VSC);
        if(scan&&GetKeyNameTextW(LONG(scan<<16)|((HIBYTE(key)&HOTKEYF_EXT)?(1<<24):0),buf,48))
            return result+buf;
        return result+L"VK "+std::to_wstring(vk);
    }
    // At startup individual conflicts must not disable unrelated shortcuts.
    // On save all bindings are staged together, so a conflict rolls back the
    // entire draft. Cancel restores the previous values and registrations.
    int stage(const Keys& draft,bool atomic){
        int bad=-1;
        for(int i=0;i<count;++i){
            if(!available[i]||!draft[i])continue;
            if(RegisterHotKey(target,first+i,MOD_NOREPEAT|modifiers(draft[i]),LOBYTE(draft[i])))
                bound[i]=true;
            else{
                if(atomic){stop();return i;}
                if(bad<0)bad=i;
            }
        }
        return bad;
    }
    static bool controls(){
        INITCOMMONCONTROLSEX icc{sizeof(icc),ICC_HOTKEY_CLASS};
        return InitCommonControlsEx(&icc)!=FALSE;
    }
    static void fill(HWND h,const Keys& values){
        for(int i=0;i<count;++i)SendDlgItemMessageW(h,IDC_HOTKEY_FIRST+i,HKM_SETHOTKEY,values[i],0);
    }
    void status(HWND h,const std::wstring& text,bool alert){
        warning=alert;
        SetDlgItemTextW(h,IDC_STATUS,text.c_str());
    }
    void hint(HWND h){
        status(h,L"在其他软件中也可触发。清除后可单独停用快捷键。",false);
    }
    void occupied(HWND h,int i){
        status(h,std::wstring(L"「")+names[i]+L"」的组合键已被占用，请更换或清除。",true);
    }
    bool accept(HWND h){
        Keys draft{};
        for(int i=0;i<count;++i){
            draft[i]=WORD(SendDlgItemMessageW(h,IDC_HOTKEY_FIRST+i,HKM_GETHOTKEY,0,0));
            if(!draft[i])continue;
            if(!valid(draft[i])){
                status(h,std::wstring(L"「")+names[i]+L"」请使用 Ctrl 或 Alt 加其他键，F12 除外。",true);
                SetFocus(GetDlgItem(h,IDC_HOTKEY_FIRST+i));
                return false;
            }
            for(int j=0;j<i;++j){
                if(LOBYTE(draft[i])==LOBYTE(draft[j])&&modifiers(draft[i])==modifiers(draft[j])){
                    status(h,std::wstring(L"「")+names[i]+L"」与「"+names[j]+L"」的快捷键重复。",true);
                    SetFocus(GetDlgItem(h,IDC_HOTKEY_FIRST+i));
                    return false;
                }
            }
        }
        const int bad=stage(draft,true);
        if(bad>=0){
            occupied(h,bad);
            SetFocus(GetDlgItem(h,IDC_HOTKEY_FIRST+bad));
            return false;
        }
        keys=draft;
        return true;
    }
    void initialize(HWND h){
        LOGFONTW font{};
        HFONT base=reinterpret_cast<HFONT>(SendMessageW(h,WM_GETFONT,0,0));
        if(base&&GetObjectW(base,sizeof(font),&font)){
            font.lfWeight=FW_BOLD;
            font.lfHeight=MulDiv(font.lfHeight,11,9);
            titleFont=CreateFontIndirectW(&font);
            if(titleFont)SendDlgItemMessageW(h,IDC_ACTION_TITLE,WM_SETFONT,reinterpret_cast<WPARAM>(titleFont),TRUE);
        }
        fill(h,keys);
        if(conflict>=0)occupied(h,conflict);
        else hint(h);
        POINT p{};GetCursorPos(&p);
        MONITORINFO mi{};mi.cbSize=sizeof(mi);
        RECT rect{};
        if(GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi)&&GetWindowRect(h,&rect)){
            const RECT& work=mi.rcWork;
            SetWindowPos(h,nullptr,(work.right+work.left-rect.right+rect.left)/2,
                (work.bottom+work.top-rect.bottom+rect.top)/2,0,0,SWP_NOZORDER|SWP_NOSIZE|SWP_NOACTIVATE);
        }
    }
    static INT_PTR CALLBACK dialog(HWND h,UINT msg,WPARAM w,LPARAM l){
        auto self=reinterpret_cast<AnimationHotkeys*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG){
            self=reinterpret_cast<AnimationHotkeys*>(l);
            SetWindowLongPtrW(h,DWLP_USER,l);
            self->initialize(h);
            return TRUE;
        }
        if(!self)return FALSE;
        switch(msg){
        case WM_COMMAND:{
            const int id=LOWORD(w);
            if(id==IDOK){if(self->accept(h))EndDialog(h,IDOK);return TRUE;}
            if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
            if(id==IDC_RESTORE){fill(h,defaults());self->hint(h);return TRUE;}
            if(id>=IDC_CLEAR_FIRST&&id<IDC_CLEAR_FIRST+count){
                const int field=IDC_HOTKEY_FIRST+id-IDC_CLEAR_FIRST;
                SendDlgItemMessageW(h,field,HKM_SETHOTKEY,0,0);
                SetFocus(GetDlgItem(h,field));
                self->hint(h);return TRUE;
            }
            if(HIWORD(w)==EN_CHANGE&&id>=IDC_HOTKEY_FIRST&&id<IDC_HOTKEY_FIRST+count)
                self->hint(h);
            break;
        }
        case WM_CTLCOLORSTATIC:
            if(GetDlgCtrlID(reinterpret_cast<HWND>(l))==IDC_STATUS&&self->warning){
                const HDC dc=reinterpret_cast<HDC>(w);
                SetTextColor(dc,GetSysColor(COLOR_HOTLIGHT));
                SetBkMode(dc,TRANSPARENT);
                return reinterpret_cast<INT_PTR>(GetSysColorBrush(COLOR_3DFACE));
            }
            break;
        case WM_NCDESTROY:
            if(self->titleFont){DeleteObject(self->titleFont);self->titleFont=nullptr;}
            break;
        }
        return FALSE;
    }
public:
    void load(const std::wstring& path){
        for(int i=0;i<count;++i){
            UINT value=GetPrivateProfileIntW(L"Hotkeys",fields[i],keys[i],path.c_str());
            if(value<=0xffff&&valid(WORD(value)))keys[i]=WORD(value);
        }
    }
    std::wstring settings()const{
        std::wstring s=L"\r\n[Hotkeys]\r\n";
        for(int i=0;i<count;++i)s+=std::wstring(fields[i])+L"="+std::to_wstring(keys[i])+L"\r\n";
        return s;
    }
    void stop(){
        for(int i=0;i<count;++i)if(bound[i]){
            UnregisterHotKey(target,first+i);
            bound[i]=false;
        }
    }
    void start(HWND owner,Actions actions){
        stop();target=owner;available=actions;
        stage(keys,false);
    }
    int action(WPARAM id,LPARAM detail)const{
        if(id<first||id>=first+count)return -1;
        const int i=int(id-first);
        return bound[i]&&HIWORD(detail)==LOBYTE(keys[i])&&
            (unsigned(LOWORD(detail))&~unsigned(MOD_NOREPEAT))==modifiers(keys[i])?i:-1;
    }
    std::wstring menuLabel(int i,bool paused)const{
        std::wstring label=names[i];
        if(keys[i])label+=L"\t"+(bound[i]||paused?format(keys[i]):std::wstring(L"已占用"));
        return label;
    }
    INT_PTR edit(HINSTANCE instance,HWND owner,Actions actions,bool paused){
        if(!controls())return -1;
        target=owner;available=actions;conflict=-1;
        for(int i=0;i<count;++i)if(!paused&&available[i]&&keys[i]&&!bound[i]){conflict=i;break;}
        stop();
        const auto result=DialogBoxParamW(instance,MAKEINTRESOURCEW(IDD_SHORTCUTS),owner,dialog,
                                          reinterpret_cast<LPARAM>(this));
        if(paused)stop();
        else if(result!=IDOK)stage(keys,false);
        return result;
    }
    // Exercise the actual hidden controls and a deliberate conflict on a spare
    // key. Leave the running instance's shortcuts and user preferences alone.
    static bool check(HINSTANCE instance,HWND owner){
        if(!controls())return false;
        AnimationHotkeys probe;
        probe.target=owner;
        probe.available.fill(true);
        auto h=CreateDialogParamW(instance,MAKEINTRESOURCEW(IDD_SHORTCUTS),owner,dialog,
                                  reinterpret_cast<LPARAM>(&probe));
        if(!h)return false;
        const auto before=probe.settings();
        bool ok=!IsWindowVisible(h);
        const auto start=defaults();
        for(int i=0;i<count;++i)ok&=SendDlgItemMessageW(h,IDC_HOTKEY_FIRST+i,HKM_GETHOTKEY,0,0)==start[i];
        fill(h,{start[0],start[0],0,0});
        ok&=!probe.accept(h)&&probe.settings()==before;
        constexpr unsigned flags=MOD_CONTROL|MOD_SHIFT|MOD_ALT;
        constexpr BYTE controlsMask=HOTKEYF_CONTROL|HOTKEYF_SHIFT|HOTKEYF_ALT;
        int held=0,spare=0;
        for(int vk=VK_F24;vk>=VK_F13;--vk){
            if(!RegisterHotKey(owner,first+count,flags,vk))continue;
            held=vk;
            for(int other=vk-1;other>=VK_F13;--other)if(RegisterHotKey(owner,first+count+1,flags,other)){
                spare=other;UnregisterHotKey(owner,first+count+1);break;
            }
            break;
        }
        if(held&&spare){
            fill(h,{MAKEWORD(spare,controlsMask),MAKEWORD(held,controlsMask),0,0});
            ok&=!probe.accept(h)&&!probe.bound[0]&&probe.settings()==before;
            SendMessageW(h,WM_COMMAND,IDC_CLEAR_FIRST+1,0);
            ok&=probe.accept(h)&&probe.action(first,MAKELPARAM(flags,spare))==0;
            probe.stop();
            ok&=probe.action(first,MAKELPARAM(flags,spare))<0;
        }else ok=false;
        if(held)UnregisterHotKey(owner,first+count);
        DestroyWindow(h);
        return ok;
    }
};
