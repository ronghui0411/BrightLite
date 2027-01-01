# BrightLite for Mac

在 Mac 菜单栏切换一台外接显示器的输入源。Mac 版只提供输入源切换，亮度和画面调节功能见 [Windows 版](../README.md)。

## 构建与启动

需要 Apple Silicon Mac、macOS 13 或更高版本，以及 Xcode 命令行工具。首次安装命令行工具可运行 `xcode-select --install`。在仓库根目录执行以下命令。

```sh
./macOS/build.sh
open macOS/build/BrightLite.app
```

脚本会运行 DDC 协议测试、编译应用并验证本地签名。生成的应用未公证。需要长期使用时，可将 `macOS/build/BrightLite.app` 拖到“应用程序”目录。启动后在菜单栏找到显示器图标。

## 切换输入源

1. 在显示器菜单中开启 DDC/CI。右键单击 Mac 菜单栏图标，查看当前接口，勾选另一台电脑接入的 HDMI 1、HDMI 2、DP 1 或 DP 2。选择只保存设置，不会立即切换。
2. 左键单击图标，核对显示器、当前接口和目标接口。未设置目标时会先打开菜单。H25T7 当前为 HDMI 1 且没有保存设置时，默认目标为 HDMI 2。
3. 选择 **确认切换** 后，程序重新读取输入源。无法读取、输入已变化或已经处于目标接口时，程序会停止切换。默认按钮为 **取消**，回车和 Esc 都会取消。程序不注册全局快捷键。

切走后 Mac 可能无法继续控制显示器。可在另一台电脑上用 BrightLite 选回 Mac 所接的接口，也可用显示器实体按键切回。键盘和鼠标需要单独切换。

## 兼容性与故障排查

- 出现警告图标时，右键选择“重新检测”。若仍无法读取，检查 DDC/CI 是否开启，并尝试绕过扩展坞或转接器直连显示器。
- 程序只在识别到一台外接显示器和一个外部控制通道时发送切换命令。显示器需要支持 DDC/CI 输入源控制（VCP 0x60）。
- Mac 版使用系统私有 IOAVService 接口，系统升级后兼容性可能变化。已在 H25T7 上读回 HDMI 1 和 HDMI 2，其他型号的接口编号可能不同。

以下命令只读取输入源，方便检查连接。返回值 17、18、15、16 分别对应 HDMI 1、HDMI 2、DP 1、DP 2。

```sh
macOS/build/BrightLite.app/Contents/MacOS/BrightLite --check
```

## 测试确认框

先运行构建脚本，再在已登录的图形桌面执行以下命令。测试会短暂显示确认框，用模拟对象记录切换请求，不向显示器发送切换命令。

```sh
clang -fobjc-arc macOS/ConfirmationTests.m -framework Cocoa -framework IOKit -o macOS/build/testAlert
macOS/build/testAlert
```
