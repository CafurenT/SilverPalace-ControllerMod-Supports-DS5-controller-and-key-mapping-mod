# 白银之城手柄 Mod（Xbox / DualSense）

为《白银之城》（Silver Palace）提供 **Xbox 手柄与 PS5 DualSense（DS5）支持、自定义键位和震动**。

- 不依赖 Steam Input、DS4Windows、DSX 或任何虚拟手柄驱动
- 不修改游戏主程序，只在游戏目录放置一个 XInput 代理 DLL，可一键卸载还原
- 附带图形化改键工具（浅色 / 深色主题）

> ⚠️ 本 Mod 为非官方第三方修改。游戏带有反作弊（AntiCheatExpert），使用风险由用户自行承担。

## 功能

| | Xbox 手柄 | DualSense（DS5） |
|---|---|---|
| 连接方式 | USB / 无线 / 蓝牙（系统 XInput） | USB / 蓝牙（Windows GameInput） |
| 改键 | ✅ 两套方案，各自可自定义 | ✅ 两套方案，各自可自定义 |
| 震动 | ✅ 游戏原生震动 | ✅ 游戏左右马达震动转发 |
| 摇杆 / 扳机选项 | 交换摇杆、交换扳机、四轴反向 | 同左，另带漂移死区过滤 |
| 改键生效 | 保存即生效，无需重启游戏 | 保存即生效，无需重启游戏 |

DS5 的触摸板、陀螺仪、灯条、自适应扳机不映射。游戏内仍显示 Xbox 按键图标（游戏只识别 XInput）。

## 系统要求

- Windows 10 / 11 x64
- 已安装 Microsoft Visual C++ 运行库（游戏本身也需要）
- DS5 需要系统自带的 GameInput 支持（Windows 10/11 正常更新即可）

## 安装

1. 下载 Release 并将 `SilverPalaceControllerMod` 文件夹**解压到固定位置**（不要在压缩包预览里直接运行）。
2. 退出游戏，双击 **`Install.bat`**。
   - 自动检测常见安装目录；找不到时会弹出文件选择框，请选择游戏目录中的 `SilverPalaceClient-Win64-Shipping.exe`（位于 `...\SilverPalace\Binaries\Win64\`，**不是** `Launcher.exe`）。
   - 游戏目录受保护时会请求管理员权限（UAC）。
   - 完成后显示 `Status=OK`，并在 Mod 文件夹生成 `InstallPath.ini`（记录游戏配置位置）。
3. 启动游戏即可使用。建议先连接手柄再启动游戏。

手动指定游戏根目录（包含 `Binaries\Win64` 的目录）：

```powershell
.\Install.bat -GameRoot 'E:\Games\Silver Palace\SilverPalace'
```

**升级 / 修复**：双击 `Repair.bat`（强制重新部署并校验，保留已有键位配置）。从旧版本升级请使用它。

## 改键

以**管理员身份**运行以下任一 `SilverPalaceControllerConfig.exe`，两者修改的是同一份游戏配置：

- Mod 文件夹中的（需先运行过安装，依赖 `InstallPath.ini` 定位游戏）
- 游戏 `Binaries\Win64\` 目录中的

使用步骤：

1. 选择 `Xbox 手柄` 或 `DualSense / DS5` 页。
2. 选择 `方案一` 或 `方案二`（对应游戏设置里的两种默认按键布局）。两种设备的方案和键位分别保存。
3. 每一行为 **游戏动作 → 实际手柄按键**，在右侧下拉框修改。
4. 按需设置启用改键、交换摇杆 / 扳机、摇杆轴反向。
5. 点击 `保存配置`。游戏运行中也会自动读取，无需重启。

`重新加载` 从文件重新读取；`恢复默认` 只恢复当前设备的当前方案（仍需保存）。

### 默认键位（三个易混淆动作）

| 游戏动作 | 方案一 Xbox / DS5 | 方案二 Xbox / DS5 |
|---|---|---|
| 跳跃 / 展翅 | A / × | Y / △ |
| 冲刺 / 闪避 | RB / R1 | A / × |
| 召唤马匹 / 下马 / 绝技 | Y / △ | RB / R1 |

其余动作：地图、技能、菜单轮盘、菜单、吸收、处决、交互、视角 / 锁定、四个搭档快捷键、左摇杆移动。

## 配置文件

位于游戏 `Binaries\Win64\SilverPalaceController.ini`，一般用图形界面修改即可。结构示例：

```ini
[Selection]
XboxPreset=2
DS5Preset=2

[DS5Preset2]
Jump=Triangle
Sprint=Cross
Mount=R1
Absorb=R2
; ...

[DS5Axes]
EnableRemap=1
SwapSticks=0
SwapTriggers=0
InvertLeftX=0
InvertLeftY=0
InvertRightX=0
InvertRightY=0
```

- 段名：`XboxPreset1/2`、`DS5Preset1/2`、`XboxAxes`、`DS5Axes`
- 键名 = 游戏动作，值 = 实际按键
  - Xbox：`A B X Y LB RB LT RT Back Start LS RS`
  - DS5：`Cross Circle Square Triangle L1 R1 L2 R2 Share Options L3 R3`
  - 通用：`DpadUp DpadDown DpadLeft DpadRight`，不分配填 `None`
- 轴选项：`1` 开启，`0` 关闭

## 常见问题

**DS5 没反应**
- 在 Windows「蓝牙和其他设备」确认手柄已连接，完全退出游戏后重开。
- 关闭 DS4Windows、DSX、Steam Input 等会把 DS5 转成虚拟 Xbox 手柄的程序。
- 运行 `verify.ps1` 检查 DLL 是否在正确的 `Win64` 目录。不要把 DLL 放进 `System32`。

**改键不生效**
- 确认改的是游戏目录的配置：从 Mod 文件夹运行设置工具前必须先安装过（存在 `InstallPath.ini`）。
- 设置工具需以管理员身份运行，否则可能无法写入游戏目录。

**同时连接 Xbox 和 DS5**
- 暂不支持，两者可能抢占同一个手柄槽位。请只连接一个。

**`Install.bat` 提示 `Existing unrelated files detected`**
- 游戏目录中有无法识别的同名文件，改用 `Repair.bat`（会先备份再替换）。

## 卸载

退出游戏，双击 `Uninstall.bat`。安装时备份过的原文件（`*.silverpalace.orig`）会自动恢复；卸载前请勿删除这些备份。

## 包内文件

| 文件 | 说明 |
|---|---|
| `xinput1_4.dll` | XInput 代理：Xbox 透传并改键，DS5 经 GameInput 转为 XInput |
| `SilverPalaceController.ini` | 默认配置（首次安装写入；升级时保留用户配置） |
| `SilverPalaceControllerConfig.exe` | 图形化改键工具 |
| `Install.bat` / `install.ps1` | 安装：检测游戏目录、提权、备份、SHA-256 校验 |
| `Repair.bat` | 升级 / 修复（`-Force`） |
| `Uninstall.bat` / `uninstall.ps1` | 卸载并恢复备份 |
| `select_game_root.ps1` | 游戏目录检测与选择 |
| `verify.ps1` | 检查包内文件与已安装文件 |
| `InstallPath.ini` | 安装后自动生成，勿手工编辑 |

## 校验

文件哈希算法为 **SHA-256**：

```text
xinput1_4.dll                     8BE21AD0D316E5FD56FFBBA133604AAF7694BEC04913EA2E403E4D65167DB569
SilverPalaceControllerConfig.exe  93C9BD621B8726D46ECFB9102F36996D014FF430FFF191F6927B287B51C2AFD6
```

```powershell
Get-FileHash .\xinput1_4.dll, .\SilverPalaceControllerConfig.exe -Algorithm SHA256
powershell -NoProfile -ExecutionPolicy Bypass -File .\verify.ps1
```

## 工作原理

游戏通过 `XINPUT1_4.dll` 读取手柄。本 Mod 在游戏 `Binaries\Win64` 放置同名代理 DLL，游戏会优先加载它：

- **Xbox**：调用系统 XInput 取得状态，按配置重映射后返回给游戏；震动直接转发。
- **DS5**：通过 Windows GameInput 读取 DualSense（识别 Sony VID/PID 及 `DualSense` / `Wireless Controller` 名称），转换为 XInput 状态后重映射；游戏的左右马达震动转发到 GameInput rumble。
- 配置文件按修改时间热重载。

## 更新记录

### 2026-12-23
- 修复 DS5 无法使用：空闲时不再向游戏报告“未连接”（此前会导致游戏启动时判定手柄不存在）；死区过滤保留。
- Mod 文件夹中的设置工具通过 `InstallPath.ini` 直接修改游戏配置。
- 修复方案二 DS5 按键错位（× / R1 / △ 输出到错误的 Xbox 键）。
- DS5 优先走 GameInput，改键热重载。
- 修复旧版导出序号错误导致的启动崩溃（`Unhandled Exception: 0xc06d007f`）。
- 改键界面改为“游戏动作 → 手柄按键”，DS5 显示 × ○ □ △；深色主题自绘页签。

已在游戏内实测：DS5 可用、改键生效、震动生效。Xbox 手柄本版本未重新实测。

## 从源码构建

仓库结构：

```text
src/proxy/xinput_proxy.cpp      XInput 代理 DLL 源码
src/proxy/xinput1_4.def         导出表（序号必须与系统 xinput1_4.dll 一致）
src/config/SilverPalaceControllerConfig.cpp  图形化改键工具源码
package/                        安装脚本、默认配置与发布用 README
build.cmd                       一键构建
```

要求：Visual Studio 2022+ Build Tools（MSVC x64）与包含 `GameInput.h` 的 Windows SDK。

```bat
build.cmd
```

产物输出到 `package\xinput1_4.dll` 与 `package\SilverPalaceControllerConfig.exe`；将整个 `package` 文件夹改名为 `SilverPalaceControllerMod` 打包即为 Release。MSVC 构建不可复现，自行编译的 SHA-256 与上文发布值不同，属正常现象。
