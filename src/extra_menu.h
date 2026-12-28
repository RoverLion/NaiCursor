#pragma once

namespace pet {
// Keep the same numbers as the review player. Stretch (15) already has its
// own command and can still be used with a character missing the other poses.
inline constexpr const char* extraMenu[]={
    nullptr,
    "01  甩动急停", "02  双击连拳", "03  长按蓄力", "04  持续推行",
    "05  眼神跟随", "06  画圈眩晕", "07  滚轮飞跑", "08  双手撑墙",
    "09  左右折返", "10  中键抱臂",
    "11  连点甩手", "12  快摇双手回应", "13  墙角探头", "14  跳远追赶",
    nullptr,
    "16  深夜哈欠", "17  睡醒起身", "18  偷偷挠痒", "19  拍拍肚子",
    "20  挖鼻被发现", "21  单脚平衡", "22  起身绊脚", "23  抱肚侧瞥"
};
inline constexpr int lastExtra=sizeof(extraMenu)/sizeof(*extraMenu)-1;
inline constexpr bool extraMenuDivider(int id){return id==11||id==16;}
}
