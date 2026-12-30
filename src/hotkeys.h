#pragma once
#include <windows.h>
#include <commctrl.h>
#include <array>
#include <string>
#include "hotkey_ids.h"
#include "animation_actions.h"
#pragma comment(lib,"comctl32.lib")

class AnimationHotkeys {
public:
    static constexpr int count=pet::actionCount;
    using Actions=std::array<bool,count>;
private:
    using Keys=std::array<WORD,count>;
    static constexpr int first=0x22a0;
    static Keys defaults(){
        Keys k{};
        for(int i=0;i<4;++i)k[i]=MAKEWORD('1'+i,HOTKEYF_CONTROL|HOTKEYF_SHIFT);
        return k;
    }
    Keys keys=defaults(),draft=defaults();
    Actions bound{},available{};
    HWND target=nullptr;
    int selected=-1,conflict=-1;
    bool filling=false,warning=false;
    static std::wstring name(int i){
        const char* s=pet::actionName(i);
        int n=MultiByteToWideChar(CP_UTF8,0,s,-1,nullptr,0);
        if(!n)return {};
        std::wstring out(n,L'\0');
        MultiByteToWideChar(CP_UTF8,0,s,-1,out.data(),n);
        out.pop_back();return out;
    }
    static std::wstring field(int i){
        constexpr const wchar_t* old[]={L"Glance",L"Laugh",L"Hear",L"Gesture"};
        if(i<4)return old[i];
        return L"Action"+std::to_wstring(i);
    }
    static unsigned modifiers(WORD k){
        BYTE f=HIBYTE(k);
        return ((f&HOTKEYF_CONTROL)?MOD_CONTROL:0)|((f&HOTKEYF_ALT)?MOD_ALT:0)|
               ((f&HOTKEYF_SHIFT)?MOD_SHIFT:0);
    }
    static bool valid(WORD k){
        if(!k)return true;
        BYTE v=LOBYTE(k);
        return (modifiers(k)&(MOD_CONTROL|MOD_ALT))&&v>VK_XBUTTON2&&v!=VK_F12&&
            v!=VK_CONTROL&&v!=VK_MENU&&v!=VK_SHIFT&&v!=VK_LWIN&&v!=VK_RWIN&&
            v!=VK_PROCESSKEY&&v!=VK_PACKET;
    }
    static std::wstring format(WORD k){
        if(!k)return L"未设置";
        std::wstring s;
        if(modifiers(k)&MOD_CONTROL)s+=L"Ctrl+";
        if(modifiers(k)&MOD_ALT)s+=L"Alt+";
        if(modifiers(k)&MOD_SHIFT)s+=L"Shift+";
        BYTE v=LOBYTE(k);
        if((v>='A'&&v<='Z')||(v>='0'&&v<='9'))return s+wchar_t(v);
        wchar_t buf[48]{};
        UINT scan=MapVirtualKeyW(v,MAPVK_VK_TO_VSC);
        if(scan&&GetKeyNameTextW(LONG(scan<<16)|((HIBYTE(k)&HOTKEYF_EXT)?1<<24:0),buf,48))
            return s+buf;
        return s+L"VK "+std::to_wstring(v);
    }
    int stage(const Keys& k,bool atomic){
        int bad=-1;
        for(int i=0;i<count;++i){
            if(!available[i]||!k[i])continue;
            if(RegisterHotKey(target,first+i,MOD_NOREPEAT|modifiers(k[i]),LOBYTE(k[i])))bound[i]=true;
            else{
                if(atomic){stop();return i;}
                if(bad<0)bad=i;
            }
        }
        return bad;
    }
    static bool controls(){
        INITCOMMONCONTROLSEX c{sizeof(c),ICC_HOTKEY_CLASS};
        return InitCommonControlsEx(&c)!=FALSE;
    }
    void status(HWND h,const std::wstring& s,bool alert=false){
        warning=alert;SetDlgItemTextW(h,IDC_STATUS,s.c_str());
    }
    void hint(HWND h){status(h,L"使用 Ctrl 或 Alt 加其他键。清除可停用此动作的快捷键。");}
    void list(HWND h){
        HWND box=GetDlgItem(h,IDC_ACTION_LIST);
        SendMessageW(box,LB_RESETCONTENT,0,0);
        for(int i=0;i<count;++i)if(pet::hasAction(i)){
            auto label=name(i)+L"   ·   "+format(draft[i]);
            auto row=SendMessageW(box,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
            if(row!=LB_ERR&&row!=LB_ERRSPACE)SendMessageW(box,LB_SETITEMDATA,row,i);
            if(i==selected)SendMessageW(box,LB_SETCURSEL,row,0);
        }
    }
    void select(HWND h,int i){
        selected=i;filling=true;
        SetDlgItemTextW(h,IDC_ACTION_TITLE,name(i).c_str());
        SendDlgItemMessageW(h,IDC_KEY_EDITOR,HKM_SETHOTKEY,draft[i],0);
        filling=false;
    }
    int selectedRow(HWND h){
        auto box=GetDlgItem(h,IDC_ACTION_LIST);
        auto row=SendMessageW(box,LB_GETCURSEL,0,0);
        if(row==LB_ERR)return -1;
        auto i=SendMessageW(box,LB_GETITEMDATA,row,0);
        return i>=0&&i<count?int(i):-1;
    }
    void initialize(HWND h){
        draft=keys;selected=0;list(h);select(h,0);
        SendDlgItemMessageW(h,IDC_KEY_EDITOR,HKM_SETRULES,0,MAKELPARAM(HOTKEYF_CONTROL,HOTKEYF_CONTROL|HOTKEYF_ALT));
        if(conflict>=0)status(h,L"「"+name(conflict)+L"」快捷键已被占用，请更换。",true);
        else hint(h);
        POINT p{};GetCursorPos(&p);
        MONITORINFO mi{};mi.cbSize=sizeof(mi);RECT r{};
        if(GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi)&&GetWindowRect(h,&r)){
            const auto& b=mi.rcWork;
            SetWindowPos(h,nullptr,(b.right+b.left-r.right+r.left)/2,(b.bottom+b.top-r.bottom+r.top)/2,
                0,0,SWP_NOZORDER|SWP_NOSIZE|SWP_NOACTIVATE);
        }
    }
    bool accept(HWND h){
        for(int i=0;i<count;++i)if(draft[i]){
            std::wstring error;
            if(!valid(draft[i]))error=L"请使用 Ctrl 或 Alt 加其他键，F12 除外。";
            for(int j=0;error.empty()&&j<i;++j)
                if(draft[j]&&LOBYTE(draft[j])==LOBYTE(draft[i])&&modifiers(draft[j])==modifiers(draft[i]))
                    error=L"与「"+name(j)+L"」的快捷键重复。";
            if(!error.empty()){selected=i;list(h);select(h,i);status(h,L"「"+name(i)+L"」"+error,true);return false;}
        }
        int bad=stage(draft,true);
        if(bad>=0){
            selected=bad;list(h);select(h,bad);
            status(h,L"「"+name(bad)+L"」快捷键已被占用，请更换。",true);return false;
        }
        keys=draft;return true;
    }
    static INT_PTR CALLBACK dialog(HWND h,UINT msg,WPARAM w,LPARAM l){
        auto self=reinterpret_cast<AnimationHotkeys*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG){
            self=reinterpret_cast<AnimationHotkeys*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
            self->initialize(h);return TRUE;
        }
        if(!self)return FALSE;
        if(msg==WM_COMMAND){
            int id=LOWORD(w),notify=HIWORD(w);
            if(id==IDOK){if(self->accept(h))EndDialog(h,IDOK);return TRUE;}
            if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
            if(id==IDC_RESTORE){self->draft=defaults();self->list(h);self->select(h,self->selected);self->hint(h);return TRUE;}
            if(id==IDC_CLEAR_KEY){SendDlgItemMessageW(h,IDC_KEY_EDITOR,HKM_SETHOTKEY,0,0);
                if(self->selected>=0)self->draft[self->selected]=0;
                self->list(h);self->hint(h);return TRUE;}
            if(id==IDC_ACTION_LIST&&notify==LBN_SELCHANGE){
                int i=self->selectedRow(h);if(i>=0){self->select(h,i);self->list(h);}return TRUE;
            }
            if(id==IDC_KEY_EDITOR&&notify==EN_CHANGE&&!self->filling&&self->selected>=0){
                self->draft[self->selected]=WORD(SendDlgItemMessageW(h,IDC_KEY_EDITOR,HKM_GETHOTKEY,0,0));
                self->hint(h);return TRUE;
            }
        }
        if(msg==WM_CTLCOLORSTATIC&&self->warning&&GetDlgCtrlID(reinterpret_cast<HWND>(l))==IDC_STATUS){
            SetTextColor(reinterpret_cast<HDC>(w),GetSysColor(COLOR_HOTLIGHT));
            SetBkMode(reinterpret_cast<HDC>(w),TRANSPARENT);
            return reinterpret_cast<INT_PTR>(GetSysColorBrush(COLOR_3DFACE));
        }
        return FALSE;
    }
public:
    void load(const std::wstring& path){
        for(int i=0;i<count;++i)if(pet::hasAction(i)){
            UINT v=GetPrivateProfileIntW(L"Hotkeys",field(i).c_str(),keys[i],path.c_str());
            if(v<=0xffff&&valid(WORD(v)))keys[i]=WORD(v);
        }
    }
    std::wstring settings()const{
        std::wstring s=L"\r\n[Hotkeys]\r\n";
        for(int i=0;i<count;++i)if(pet::hasAction(i))s+=field(i)+L"="+std::to_wstring(keys[i])+L"\r\n";
        return s;
    }
    void stop(){for(int i=0;i<count;++i)if(bound[i]){UnregisterHotKey(target,first+i);bound[i]=false;}}
    void start(HWND owner,Actions actions){stop();target=owner;available=actions;stage(keys,false);}
    int action(WPARAM id,LPARAM detail)const{
        if(id<first||id>=first+count)return -1;
        int i=int(id-first);
        return bound[i]&&HIWORD(detail)==LOBYTE(keys[i])&&
            (unsigned(LOWORD(detail))&~unsigned(MOD_NOREPEAT))==modifiers(keys[i])?i:-1;
    }
    std::wstring menuLabel(int i,bool paused)const{
        auto s=name(i);
        if(keys[i])s+=L"\t"+(bound[i]||paused?format(keys[i]):std::wstring(L"已占用"));
        return s;
    }
    INT_PTR edit(HINSTANCE instance,HWND owner,Actions actions,bool paused){
        if(!controls())return -1;
        target=owner;available=actions;conflict=-1;
        for(int i=0;i<count;++i)if(!paused&&available[i]&&keys[i]&&!bound[i]){conflict=i;break;}
        stop();
        auto r=DialogBoxParamW(instance,MAKEINTRESOURCEW(IDD_SHORTCUTS),owner,dialog,reinterpret_cast<LPARAM>(this));
        if(paused)stop();else if(r!=IDOK)stage(keys,false);
        return r;
    }
    static bool check(HINSTANCE instance,HWND owner){
        if(!controls())return false;
        AnimationHotkeys probe;probe.target=owner;
        HWND h=CreateDialogParamW(instance,MAKEINTRESOURCEW(IDD_SHORTCUTS),owner,dialog,reinterpret_cast<LPARAM>(&probe));
        if(!h)return false;
        bool ok=!IsWindowVisible(h)&&SendDlgItemMessageW(h,IDC_ACTION_LIST,LB_GETCOUNT,0,0)>4;
        probe.draft[0]=probe.draft[1];ok&=!probe.accept(h);
        DestroyWindow(h);return ok;
    }
};
