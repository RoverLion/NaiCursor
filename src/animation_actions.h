#pragma once
#include "extra_menu.h"

namespace pet {
// Stable shortcut IDs. Empty extra slots remain reserved for compatibility.
inline constexpr int primaryActions=5;
inline constexpr int baseActions=primaryActions+lastExtra;
inline constexpr const char* baseNames[]={
    "跟随跑步","持续推行","左键出拳","右键防守","滚轮上跳","滚轮下滑",
    "音量回应","坐下","躺下休息","站立待机"
};
inline constexpr int actionCount=baseActions+sizeof(baseNames)/sizeof(*baseNames);
inline constexpr const char* primaryNames[]={
    "惊鸿一瞥","捧腹大笑","听到了，听到了","竖中指","伸懒腰揉眼睛"
};
inline constexpr bool hasAction(int i){
    return i>=0&&i<actionCount&&(i<primaryActions||i>=baseActions||extraMenu[i-primaryActions+1]);
}
inline constexpr const char* actionName(int i){
    return !hasAction(i)?"":i<primaryActions?primaryNames[i]:
        i>=baseActions?baseNames[i-baseActions]:extraMenu[i-primaryActions+1];
}
template<class Motion> inline void playAction(Motion& motion,int i){
    if(!hasAction(i))return;
    if(i>=baseActions)motion.previewBase(i-baseActions);
    else if(i<primaryActions)motion.perform(i);
    else motion.playExtra(i-primaryActions+1);
}
}
