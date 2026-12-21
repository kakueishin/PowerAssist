# Power Assist（电源辅助）

一款轻量的 **Windows 桌面电源管理小工具**：定时关机、取消设定、立即关机、睡眠、锁定，全部集中在一张玻璃拟态（Glassmorphism）界面里。单文件 exe，零依赖，双击即用。

![界面预览](assets/screenshot.png)

## 功能特性

- **定时关机**：点击时间胶囊设定关机时刻（24 小时制），已过时间自动顺延到明天
- **取消设定**：随时取消已设定的关机任务
- **立即关机**：5 秒倒计时，带二次确认，可取消
- **睡眠**：调用 `SetSuspendState`，自动申请所需特权
- **锁定**：调用 `LockWorkStation`，立即锁屏
- **界面**：GDI+ 自绘玻璃拟态——磨砂透明胶囊、选中态高亮、悬停变色、柔和投影，无系统控件、无第三方 UI 框架

## 使用说明

1. 双击 `Power Assist.exe`（无需安装、无需管理员权限），默认显示**当前电脑时间**
2. 单击时间胶囊的**上半 / 下半**调节时、分（悬停滚轮也可调）；**双击数字**进入输入态，直接键入数字（Tab 切换时/分，Enter 确认，Esc 取消）
3. 点击 **▶ 设定时间**，状态栏显示「X 小时 X 分后关机」
4. 到点前可点 **取消设定** 撤销；**立即关机** 有二次确认
5. 拖动顶部空白处移动窗口，右上角 ✕ 关闭

> 提示：定时基于系统 `shutdown.exe`，重启电脑后需重新设定。

## 从源码编译

**环境**：Windows + MinGW-w64（如 w64devkit）的 `g++` 与 `windres`

```bash
windres src/res.rc -O coff -o src/res.o
g++ -O2 -Wall -mwindows -x c++ src/PowerAssist.c -x none src/res.o -lgdiplus -lpowrprof -o "Power Assist.exe"
```

生成的 `Power Assist.exe` 可独立运行，无需任何运行时库。

## 技术要点

| 项目 | 说明 |
|------|------|
| 语言 | C / C++（GDI+ C++ 头，以 g++ 编译） |
| 界面 | Win32 + GDI+ 全自绘（圆角渐变、半透明、磨砂颗粒、抗锯齿） |
| 系统要求 | Windows 10 1903+ / Windows 11（清单声明 UTF-8 代码页） |
| 关机 / 睡眠 / 锁定 | `shutdown.exe`（CREATE_NO_WINDOW 静默调用）、`SetSuspendState`、`LockWorkStation` |
| 依赖 | 无第三方库，仅系统 `gdiplus`、`powrprof` |

## 文件结构

```
PowerAssist/
├─ src/
│  ├─ PowerAssist.c     # 主程序（界面绘制 + 业务逻辑）
│  ├─ manifest.xml      # UTF-8 代码页 + comctl32 v6
│  └─ res.rc            # 资源：清单 + 图标
├─ assets/
│  ├─ power_red.ico     # 程序图标（多尺寸）
│  ├─ power_red.png
│  └─ screenshot.png    # 界面预览
└─ README.md
```

## 许可

[MIT License](LICENSE)
