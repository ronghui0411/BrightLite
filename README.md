# BrightLite

Windows 11 下的轻量级 C++ 托盘工具。通过 DDC/CI 调整外接显示器的硬件亮度和画面参数，支持两台电脑共用一台显示器。

[下载最新版](https://github.com/ronghui0411/BrightLite/releases/latest) · [使用说明](docs/说明.txt) · [测试记录](docs/实测记录.txt)

## 快速开始

1. 仅控制显示器时，下载并运行 **BrightLite.exe**。需要任务栏透明时，下载 **BrightLite.zip**，完整解压后运行其中的 EXE。
2. 在显示器菜单中开启 DDC/CI。左键单击托盘图标，选择显示器并调整亮度。
3. 两台电脑共用显示器时，右键托盘图标，选择“设置另一台电脑的接口”。两台电脑分别运行程序并设置对端接口，即可从当前电脑发起切换。

切换输入源可能暂时失去画面和软件控制。若无法切回，请使用显示器实体按键。此功能不切换键盘和鼠标。

## 界面

| 基础控制 | 画面调节 |
| --- | --- |
| ![亮度、HDR、刷新率](docs/BrightLite.png) | ![对比度、锐度、RGB](docs/Picture.png) |
| 显示设置 | 个性化 |
| ![分辨率、方向和信号源](docs/Display.png) | ![配置、定时亮度和任务栏透明](docs/Preferences.png) |

## 兼容性

显示器开放的控制项因型号、接口和显示模式而异。切回本机后，程序会尝试恢复此前记录的亮度，并短时检查延迟跳到 100% 的情况。此功能依赖显示器正确报告当前输入源。已模拟切换事件并实测硬件亮度恢复，尚未完成双机物理往返验证。

## 编译

使用带有较新 Windows 头文件的 MinGW-w64 x64 工具链。将 g++ 加入 PATH，在仓库根目录运行以下命令。

~~~powershell
.\build.cmd
~~~

生成的 BrightLite.exe 可独立运行。设置保存在当前用户注册表 HKCU\Software\BrightLite。

## 可选组件

任务栏透明使用 [TranslucentTB 2026.4](https://github.com/TranslucentTB/TranslucentTB/releases/tag/2026.4) 官方 x64 便携版。源代码仓库仅保存其配置和[许可文件](Taskbar/LICENSE.md)。自行编译时，将官方便携版解压到 EXE 同级的 Taskbar 目录，保留仓库提供的 settings.json。完整发布包已包含该组件。

[TranslucentTB 对应源码](https://github.com/TranslucentTB/TranslucentTB/tree/2026.4)
