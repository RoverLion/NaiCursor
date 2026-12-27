# 尾巴鼠标伴侣

适用于 Windows 10 1703 及以上的 x64 桌面。双击 `dist/TailCursor.exe`，托盘左键暂停，右键设置。角色扩展格式见 [使用说明](dist/使用说明.txt)。

## 编译与测试

安装 Visual Studio 2019 或更新版的 C++ 桌面开发工具和 Windows 10 SDK，使用 x64 开发人员命令提示符在项目目录运行 `build.cmd`。程序静态链接 C++ 运行库。PNG 和 WAV 随发布目录提供，编译和运行不依赖 Node 或 Python。

- `dist\TailCursor.exe --check` 检查透明窗口、动作时序、真实图像加载、坏包回退、切换角色与 GDI 对象计数。结果写入程序旁的 check.txt。不会移动系统鼠标或调节音量。
- `dist\TailCursor.exe --live-check` 在没有运行其他实例时显示约 18 秒，默认角色、静音、不保存偏好，写入 live-check.txt 后自动退出。停止操作可观察睡眠状态。内存统计来自 GetProcessMemoryInfo。CPU 时间粒度有限，短时为零表示未测得可计量的 CPU 时间。
- `python tools\release.py` 生成免安装包和源码包，并校验包内容。

## 设计

Win32 的无激活、鼠标穿透分层窗口承载角色，保留系统指针和原始点击位置。Raw Input 只注册鼠标，Core Audio 只订阅默认输出设备主音量变化。输入触发有限时长的动画。坐下和睡觉按截止时间调度，睡眠后没有周期性动画定时器。托盘菜单使用系统原生控件。

`src/motion.h` 负责状态、坐标和时间，`src/sprites.h` 使用系统 WIC 解码 PNG，预乘透明度后按目标尺寸缓存。切换时先验证新包，再交换并释放旧帧。只有位移变化时复用上一幅图。自定义角色只包含数据文件，不加载扩展代码。角色列表在打开菜单时扫描，最多显示 200 个。

## 可选美术工具

角色动作表由内置 ImageGen 生成，描述见 [art/prompts.md](art/prompts.md)。原图和预览不放入免安装包。可选工具使用 Node 22 和 sharp 0.35.6。运行 `node tools/pack.cjs` 从两张透明动作表重新切分角色图和图标。若需重新生成演示，在 x64 开发人员命令提示符运行以下命令，确保已建好 build 目录。

```bat
cl /nologo /O1 /std:c++17 /EHsc tools\demo.cpp /Fobuild\demo.obj /Febuild\demo.exe
build\demo.exe >build\trace.txt
node tools\demo.cjs
```

预览调用相同的动作逻辑，用脚本输入演示各状态，压缩了待机时间，放大显示角色并添加点击标记和字幕。实际桌面只显示人物，保留系统原始鼠标。
