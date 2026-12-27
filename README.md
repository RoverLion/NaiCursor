# TailCursor · 尾巴鼠标伴侣

适用于 Windows 10 1703 及以上的 x64 桌面鼠标伴侣。原生 Win32 实现，保留系统指针，角色跟在旁边。内置奶龙和小蓝企鹅，离线运行。

[下载免安装包](https://github.com/RoverLion/TailCursor/releases/latest) · [使用与角色扩展说明](dist/使用说明.txt) · [眼神动作放大预览](Glance.gif)

![鼠标跟随、推行、滚轮、待机和角色切换](Preview.gif)

## 使用

完整解压后双击 `TailCursor.exe`。更新时先退出旧版。托盘左键暂停或恢复，右键可调大小、音效、省电模式，也可以直接试「惊鸿一瞥」和「捧腹大笑」。

- 移动时角色跟随，左键出拳，长按拖拽会交替蹬地向前推，松开时收手。右键蓄力起跳。
- 向上滚动会跃起，向下滚动会坐滑。连续滚动会延长动作，反向时从当前高度过渡。
- 奶龙静止满 3 秒时只抽一次。50% 站着发呆再瞥一眼，40% 坐下，10% 站着捧腹大笑。满 12 秒后睡着。
- 调节默认主音量会触发欢呼。可以静音。两种待机彩蛋默认无声。
- 自定义角色只需在 `Characters` 下新建一个目录并放入 `idle.png`。旧素材包仍然可用。

## 编译与测试

使用 Visual Studio 2019 或更新版本的 C++ 桌面工具及 Windows 10 SDK。在 x64 开发人员命令提示符中运行 `build.cmd`，输出到 `dist`。运行库静态链接，程序运行不需要 Node 或 Python。

- `dist\TailCursor.exe --check` 使用隐藏分层窗口，检查动画衔接、滚轮反向、推行、静止抽取、睡眠、角色回退与 GDI 对象计数。程序旁的 check.txt 会列出 60 Hz 与 120 Hz 的帧间隔统计。结果取决于主机负载，不能当作实际显示帧率。
- `dist\TailCursor.exe --live-check` 在没有正常实例运行时显示约 18 秒，静音、不保存偏好，写入 live-check.txt 后自动退出。
- `python tools\release.py` 生成免安装包和源码包，校验文件字节。

## 运行机制

无激活、鼠标穿透的分层窗口承载角色。Raw Input 只注册鼠标，Core Audio 订阅默认输出设备的主音量变化。没有键盘监听、鼠标轨迹记录或开机启动项。

`src/frame_clock.h` 使用高精度单次等待计时器和性能计数器，旧系统可降级。根据当前屏幕刷新率选取目标频率，默认最高 144 Hz，省电模式最高 45 Hz。动作结束后仅等待下一次状态变化，睡着后停止动画计时。独占全屏、隐藏指针和受保护桌面上可能无法显示。

`src/motion.h` 负责状态、步态、视线和轨迹。动作打断时从当前姿态过渡。`src/sprites.h` 按显示尺寸缓存当前角色。图层按预乘透明度混合，单纯位移时复用上一帧。托盘菜单使用系统原生控件。

## 可选美术工具

动作图由内置 ImageGen 生成，描述见 [art/prompts.md](art/prompts.md)。站姿和坐姿保留初版帧，瞥眼仅驱动原有两只眼睛内的瞳孔。运行时不联网生成图像。源码中的原始动作表不放入免安装包。

安装 Node 22 和 sharp 0.35.6 后可运行 `node tools/pack.cjs` 打包素材。`node tools/eyes.cjs` 会核对眼睛以外的像素并生成放大演示。若需重新生成完整演示，在项目目录下运行以下命令。

```bat
if not exist build mkdir build
cl /nologo /O1 /std:c++17 /EHsc tools\demo.cpp /Fobuild\demo.obj /Febuild\demo.exe
build\demo.exe >build\trace.txt
node tools\demo.cjs
```

演示使用相同的动作逻辑。为便于观看，预览放大了角色，压缩了等待时间，并加入指针标记和字幕。
