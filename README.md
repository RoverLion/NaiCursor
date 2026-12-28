# 奶蛙小精灵（鼠标伴侣）

一只跟着鼠标跑的奶蛙。你拖东西，它就伸手帮忙推。你停下来，它会抱着肚子偷偷瞥你一眼。

## 下载

| 系统 | 下载安装包 v1.3.3 | 安装位置 |
| --- | --- | --- |
| Windows 10（1703 及以上）或 Windows 11 | [Windows x64 安装包](https://github.com/RoverLion/TailCursor/releases/download/v1.3.3/TailCursor-Windows-Setup.exe) | 双击后点「一键安装」，默认装到 `%LOCALAPPDATA%\Programs\TailCursor`。点「浏览」可另选文件夹。 |
| macOS 11 及以上 | [Mac 安装镜像，支持 Apple 芯片和 Intel](https://github.com/RoverLion/TailCursor/releases/download/v1.3.3/TailCursor-macOS-Setup.dmg) | 打开镜像，双击「安装奶蛙小精灵」，点「安装」。默认装到 `~/Applications`，点「更改位置…」可另选文件夹。 |

更新前请先退出旧版，安装到原位置。Windows 会记住上次选择的目录，更换位置前请先卸载。Windows 安装包未签名，Mac 版尚未通过 Apple 公证，首次打开时系统可能会拦截。

也可下载免安装版。[Windows ZIP](https://github.com/RoverLion/TailCursor/releases/download/v1.3.3/TailCursor-Windows-x64.zip) 完整解压后打开 `TailCursor.exe`。[Mac ZIP](https://github.com/RoverLion/TailCursor/releases/download/v1.3.3/TailCursor-macOS-universal.zip) 解压后打开 `TailCursor.app`。

## 怎么用

Windows 上右键单击任务栏右下角的奶蛙头像，Mac 上点按菜单栏里的头像。你可以在菜单里调整大小、切换角色、开关叫声、暂停跟随或退出。

点击菜单中的动作名称，或在其他应用里按快捷键，就能让奶蛙表演。

| 默认快捷键 | 动作 |
| --- | --- |
| `Ctrl + Shift + 1` | 惊鸿一瞥 |
| `Ctrl + Shift + 2` | 捧腹大笑 |
| `Ctrl + Shift + 3` | 听到了，听到了 |
| `Ctrl + Shift + 4` | 竖中指 |

在菜单里打开「动画快捷键…」即可改键。Windows 上点输入框按下新组合，点「清除」可停用单项。Mac 上从下拉框选择组合，选「关闭」可停用单项。改好后点「保存」。Mac 上的 Ctrl 指 ⌃ Control。

## 鼠标互动

左键出拳，右键摆出起手式。上滚跃起，下滚坐滑，连续滚动就能延长动作。调节主音量时，奶蛙会举手欢呼。Mac 上的音量回应取决于当前输出设备。

松开鼠标按键，快速左右或上下来回摇三次，奶蛙就会竖中指。每次触发后要等 2.5 秒才能再次摇出这个动作。

![奶蛙跟随、出拳、滚动、右键起手、调音量和快摇手势](Preview.gif)

按住左键拖动，奶蛙会蹬地往前推。停住时它也停脚，反向拖动会跟着转身，松开后慢慢收手。

![拖动、停下、反向推行和收手](Push.gif)

## 停下来看看

开发版中，累计使用鼠标满一小时后，下一次停下 3 秒，奶蛙会伸懒腰，再用双手揉两次眼睛。两次操作间隔满一分钟时，这段时间不计入。也可以从 Windows 托盘或 Mac 菜单栏点「伸懒腰揉眼睛」立即播放，播放后重新计时。

停下 3 秒，奶蛙会随机坐下、偷瞄、扭身回应，偶尔还会笑到翻倒。静止满 12 秒，它就开始趴下睡觉。动一动鼠标就能叫醒它。

![奶蛙坐下、趴睡、醒来、捧腹大笑和扭身回应](Idle.gif)

惊鸿一瞥：
![惊鸿一瞥的眼神特写](Glance.gif)

---

发现问题或有新动作想看？欢迎[提个 Issue](https://github.com/RoverLion/TailCursor/issues/new)！

<details>
<summary>☕ 如果用得开心，欢迎请作者喝杯Copy 😀</summary>

赞赏完全自愿，不影响任何功能的使用，提 Issue 也不需要付费。

<img src="docs/coffee.jpg" width="224" alt="支付宝赞赏码，请作者喝杯咖啡">

</details>
