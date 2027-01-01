# BrightLite

BrightLite 通过 DDC/CI 控制外接显示器。两台电脑共用一台显示器时，可以从当前电脑切换到另一台电脑的输入接口。

| 平台 | 功能 | 获取方式 |
| --- | --- | --- |
| Windows 11 | 托盘控制亮度、画面参数、刷新率和输入源 | [下载 Windows 版](https://github.com/ronghui0411/BrightLite/releases/latest) · [使用说明](docs/说明.txt) · [测试记录](docs/实测记录.txt) |
| macOS 13 及以上 · Apple Silicon | 从菜单栏切换单台外接显示器的输入源，切换前弹窗确认 | [Mac 版源码与构建说明](macOS/README.md) |

## 两台电脑共用显示器

先在显示器菜单中开启 **DDC/CI**。例如，Mac 接 HDMI 1，Windows 电脑接 HDMI 2，在 Mac 上将目标设为 **HDMI 2**，在 Windows 上将目标设为 **HDMI 1**。两端按各自接线设置，才能从当前显示的电脑发起切换。

切换后，原电脑可能暂时无法控制显示器。若无法从另一台电脑切回，请使用显示器实体按键。切换输入源不会切换键盘和鼠标。

## macOS 快速开始

安装 Xcode 命令行工具后，在仓库根目录执行以下命令。

```sh
./macOS/build.sh
open macOS/build/BrightLite.app
```

1. 右键单击菜单栏的显示器图标，选择另一台电脑所接的接口。选择接口只会保存设置。
2. 左键单击图标，核对显示器名称、当前接口和目标接口，选择 **确认切换**。
3. 若要取消，按回车或 Esc 即可。程序默认选中 **取消**，不注册全局快捷键。

Mac 版支持 HDMI 1、HDMI 2、DP 1 和 DP 2。实际可用接口取决于显示器和连接方式。详见 [兼容性与故障排查](macOS/README.md)。

## Windows 快速开始

1. 仅控制显示器时，下载并运行 **BrightLite.exe**。需要任务栏透明时，下载 **BrightLite.zip**，完整解压后运行其中的 EXE。
2. 在显示器菜单中开启 DDC/CI。左键单击托盘图标，选择显示器并调整亮度。
3. 两台电脑共用显示器时，右键托盘图标，选择“设置另一台电脑的接口”。将目标设为另一台电脑所接的接口。

### 界面

| 基础控制 | 画面调节 |
| --- | --- |
| ![亮度、HDR、刷新率](docs/BrightLite.png) | ![对比度、锐度、RGB](docs/Picture.png) |
| 显示设置 | 个性化 |
| ![分辨率、方向和信号源](docs/Display.png) | ![配置、定时亮度和任务栏透明](docs/Preferences.png) |

### 兼容性

显示器开放的控制项因型号、接口和显示模式而异。切回本机后，程序会尝试恢复此前记录的亮度，并短时检查延迟跳到 100% 的情况。此功能依赖显示器正确报告当前输入源。已模拟切换事件并实测硬件亮度恢复，尚未完成双机物理往返验证。

### 编译

使用带有较新 Windows 头文件的 MinGW-w64 x64 工具链。将 g++ 加入 PATH，在仓库根目录运行以下命令。

~~~powershell
.\build.cmd
~~~

生成的 BrightLite.exe 可独立运行。设置保存在当前用户注册表 HKCU\Software\BrightLite。

### 可选组件

任务栏透明使用 [TranslucentTB 2026.4](https://github.com/TranslucentTB/TranslucentTB/releases/tag/2026.4) 官方 x64 便携版。源代码仓库仅保存其配置和[许可文件](Taskbar/LICENSE.md)。自行编译时，将官方便携版解压到 EXE 同级的 Taskbar 目录，保留仓库提供的 settings.json。完整发布包已包含该组件。

[TranslucentTB 对应源码](https://github.com/TranslucentTB/TranslucentTB/tree/2026.4)
