# TailCursor · 尾巴鼠标伴侣 v1.2.0

奶龙会跟着鼠标跑，拖动时蹬地帮你推，停下来还会偷偷瞥一眼。它跟在系统指针旁边，点击可以穿过角色窗口。适用于 Windows 10 1703 及以上和 Windows 11 的 x64 设备。

[下载免安装包](https://github.com/RoverLion/TailCursor/releases/latest) · [查看使用说明和角色素材清单](dist/使用说明.txt)

完整解压后双击 `TailCursor.exe`。更新前先在托盘退出旧版。单击任务栏右下角的奶龙头像可暂停或继续，右键可切换角色、调整大小、设置声音或退出。

## 鼠标互动

![奶龙出拳、拖动、上跃、坐滑、右键起手、回应音量和跟随鼠标](Preview.gif)

| 操作 | 奶龙的反应 |
| --- | --- |
| 移动鼠标 | 跟着走，快速左右摇晃会晕 |
| 左键单击或拖动 | 出拳，拖动时交替蹬地往前推，松开后收手 |
| 右键单击 | 摆出起手式，使用用户提供的原图 |
| 上滚或下滚 | 上滚跃起，下滚坐滑。连续滚动延长动作，反向滚动可直接切换 |
| 调节主音量 | 举手欢呼，连按音量键会延长举手时间，停下后再放下 |

托盘菜单中的「调音量时回应」和「开启叫声」可分别关闭。「打个招呼」可以试音。

## 停下来看看

鼠标停下 **3 秒**后，奶龙会随机选一次动作。静止满 **12 秒**后开始趴下睡觉，移动鼠标就会起身跟上。

| 概率 | 待机动作 |
| --- | --- |
| 10% | **捧腹大笑** · 约 5 秒的精简版，从笑弯腰到翻倒，最后坐起来 |
| 30% | **惊鸿一瞥** · 双手抱肚站定，只转动眼珠瞥一眼，再看回来 |
| 20% | **听到了，听到了** · 双手举到肩旁，左右交替回应约 2.4 秒 |
| 40% | **坐下休息** · 慢慢屈膝坐稳 |

![奶龙坐下、趴睡、起身、抱肚瞥眼、捧腹大笑与抬手回应](Idle.gif)

在托盘右键菜单里点「惊鸿一瞥」「捧腹大笑」或「听到了，听到了」，就能直接看对应动作。预览放大了角色，缩短了等待时间，并加上操作标记和字幕。

![惊鸿一瞥的眼神变化特写](Glance.gif)

三组动作参考了 NaiwaHub 上的[捧腹大笑](https://naiwahub.com/zh/memes/ghn-naiwa-wallpaper-1c05a2a8af20)、[抱肚侧瞥](https://naiwahub.com/zh/memes/dot-naiwa-0005)和[听到了，听到了](https://naiwahub.com/zh/memes/naiwa-14)。程序使用本地素材，运行时无需访问这些页面。

## 角色与性能

本版仅内置奶龙，使用 61 张 PNG。旧版自定义角色包仍可用。新建 `Characters/角色名/idle.png`，重新打开托盘菜单，在「切换角色」里选择即可。更新图片后点「重新载入」。

程序用原生 Win32 离线运行，只缓存当前角色的动作图。动画按屏幕刷新率调度，正常模式目标上限为 144 Hz，省电模式为 45 Hz。睡着后停止动画计时，暂停时也停止接收鼠标和音量事件。独占全屏、隐藏指针或受保护桌面上可能无法显示。

## 编译与验证

安装 Visual Studio 2019 或更新版本的 C++ 桌面工具及 Windows 10 SDK，在 x64 开发人员命令提示符中运行 `build.cmd`。输出目录为 `dist`，运行程序无需 Node 或 Python。

- `dist\TailCursor.exe --check` 用隐藏窗口自检，在程序旁生成 `check.txt`。
- 退出常规实例后运行 `dist\TailCursor.exe --live-check`，可在桌面静音测试约 18 秒，结束后自动退出并生成 `live-check.txt`。
- `python tools\release.py` 打包并核验文件。

动作素材说明见 [art/prompts.md](art/prompts.md)。重新生成预览需要 Node 22 和 sharp 0.35.6。在项目根目录运行以下命令。

```bat
if not exist build mkdir build
cl /nologo /O1 /std:c++17 /EHsc tools\demo.cpp /Fobuild\demo.obj /Febuild\demo.exe
build\demo.exe >build\trace.txt
node tools\demo.cjs
node tools\eyes.cjs
```
