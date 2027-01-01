# Solis_Knomi — KNOMI V1 DiverOfDark 固件移植

基于 [DiverOfDark/KNOMI](https://github.com/DiverOfDark/KNOMI) 分支，适配 **4MB Flash / 无 PSRAM** 的 ESP32-D0WDQ6-V3 硬件。

[下载 v1.2.1 正式版](https://github.com/Solismuchengxue/Solis_Knomi/releases/tag/v1.2.1) · [发布说明与校验值](docs/releases/v1.2.1.md)

v1.2.1 修复了打印进度遮挡归零、探测、调平和加热动画的问题。动作结束后，屏幕恢复显示最新进度。原有宏和主题可继续使用。**已装机设备只上传应用 `firmware.bin`**，不覆盖文件系统、主题或 NVS。

实机使用 v1.2.1-rc1 验证了准备动作和进度恢复。正式版更新版本号后重新构建，未在实机重刷。打印中的喷嘴等待、已有非零进度时切换动作均已通过模拟测试，尚未实机验证。

---

## 手机 WebUI 预览

以下截图来自 v1.2.0 正式固件内嵌的 WebUI，v1.2.1 沿用相同网页。截图使用示例网络配置和存储数据。点击图片可查看原图，操作说明见[手机 WebUI](#手机-webui)。

| 设置 | 维护 | 宏示例 |
|:---:|:---:|:---:|
| [![Wi-Fi、Klipper 地址和打印进度设置](docs/webui/setup.png)](docs/webui/setup.png) | [![固件更新与管理员密码](docs/webui/update.png)](docs/webui/update.png) | [![Klipper 宏配置与整段复制](docs/webui/macro.png)](docs/webui/macro.png) |

| 主题 · 打印状态 | 主题 · 设备动作 | 主题 · 系统状态 |
|:---:|:---:|:---:|
| [![打印、暂停、恢复、取消与完成](docs/webui/printing.png)](docs/webui/printing.png) | [![加热、校准、断料、擦嘴与排废](docs/webui/actions.png)](docs/webui/actions.png) | [![开机、待机、配网与离线](docs/webui/system.png)](docs/webui/system.png) |

---

## 硬件信息

| 项目 | 详情 |
|---|---|
| 芯片 | ESP32-D0WDQ6-V3（双核，revision 3.1） |
| Flash | **4MB**（⚠️ 无 PSRAM） |
| 屏幕 | GC9A01 240×240 圆形 SPI |
| 模块 | 乐鑫 ESP32-S 1.28" 圆屏 |

### PCB

![PCB](hardware/pcb_image.jpg)

> 数据手册：[ESP32-D0WDQ6-V3数据手册.pdf](hardware/ESP32-D0WDQ6-V3数据手册.pdf)

---

## 引脚（KNOMI V1）

```
GC9A01_MOSI : GPIO23       GC9A01_DC  : GPIO19
GC9A01_SCLK : GPIO18       GC9A01_RST : GPIO4
GC9A01_CS   : GPIO5        LCD_BL     : GPIO2        BOOT : GPIO0
```

---

## 目录结构

```
Solis_Knomi/
├── platformio.ini                # 默认 knomiv1-4mb
├── partition.csv                 # V1 双 OTA 槽和文件系统
├── boards/                       # 板型定义
├── src/                          # 固件、显示及 Moonraker 通信
│   └── generated/                # 生成输入（见下方编译说明）
├── data/                         # 默认 GIF 原图
├── fonts/                        # 字体
├── themes/                       # 主题
├── ui-ng/                        # WebUI 和宏示例
├── scripts/                      # 构建脚本
├── tests/                        # 固件主机测试
├── hardware/                     # PCB 图片和芯片手册
├── docs/                         # 发行说明、界面截图及上游资料
├── tools/rs-flasher/             # 上游工具，不用于已装机设备
├── release/                      # 发行入口和历史工具说明
└── firmware/DiverOfDark_KNOMI/data/  # 仅供旧版 WebUI 查看原图
```

---

## 编译与升级

### 依赖

准备好 PlatformIO 和 Node.js（含 npm）。以下命令中的 `pip` 应使用 PlatformIO 所在的 Python 环境。

```powershell
# PlatformIO + espressif32 @ 6.13.0
pio pkg install --platform "espressif32 @ 6.13.0"
pip install intelhex
```

当前开发版直接用仓库根目录打开 PlatformIO。首次编译时，把 [v1.2.1 的 generated-assets.zip](https://github.com/Solismuchengxue/Solis_Knomi/releases/download/v1.2.1/generated-assets.zip) 解压到**仓库根目录**，确认 `src/generated/` 下有 `images.cpp`、`images.h`、`Version.cpp` 和 `knomiWebpageV12.h`。它们不随 Git 分发。下方 WebUI 构建会重新生成最后一个文件。已有本地生成资源时，不要覆盖自己的改动。

如果检出 v1.2.1 或更早的历史标签，请按该标签的说明使用当时的目录和配套资源包。当前源码构建的镜像与已发布的 v1.2.1 二进制不同，下载正式固件时请以 Release 的校验值为准。

### 编译

```powershell
# 在仓库根目录执行。当前开发版需要重建 WebUI，以更新“查看原图”链接。
npm --prefix ui-ng ci
npm --prefix ui-ng run build

# 编译应用固件，输出 .pio/build/knomiv1-4mb/firmware.bin
pio run -e knomiv1-4mb
```

### 新板与升级范围

本版面向已经具有兼容双 OTA 分区、可用启动记录和 LittleFS 主题的设备。没有提供全盘或首次初始化镜像。空白新板不能只写应用；缺少可识别的 OTA 元数据可能使后续在线更新返回 409。历史新板流程见 [v1.1.0 的说明](https://github.com/Solismuchengxue/Solis_Knomi/blob/v1.1.0/README.md)，不适用于已装机设备。

### OTA 更新（设备已联网）

**已装机设备只允许应用 OTA，禁止 USB、串口刷写，不以拆机恢复为前提。** 先核实设备、打印空闲、稳定供电（包括自动断电及定时关机）、登录权限和在线回退条件，再通过已认证的 KNOMI WebUI → **维护**（v1.1.0 为 **更新**），只上传校验过的 `knomiv1-4mb` 应用 `firmware.bin`。不刷引导程序、分区或文件系统，不清除 NVS、Wi-Fi、主题。失联时不能依靠双槽保证恢复；条件不明时不要上传。

已设密码的设备升级时仍须登录，升级后无需点击确认。只上传应用，单个主题文件仍由主题页管理。

- 上传由正在运行的版本处理。从 v1.2.0 起，设备会检查表单、长度、MD5 和应用镜像；未通过不切槽。首次从 v1.1.0 上传仍由旧版处理，不能追溯获得新版本的上传保护。
- 新版首次试运行要求本地存储和配置可读、认证存储正常、WebUI 关键路由注册成功、主循环和显示刷新持续工作至少 5 秒。确认不依赖路由器、Moonraker、GitHub 或浏览器登录。上传已接收不等于确认成功，重启后刷新页面查看运行版本。
- 在支持回滚的引导程序和有效旧槽上，待确认时复位会回退。试运行 30 秒自检未通过时，固件会请求回退。已经确认的版本不会因后续断网而回滚。此保护不涵盖引导程序损坏、旧槽失效、无法复位等情况，也不证明画面或局域网连接正常。
- 若无法确认启动状态，固件会拒绝上传（HTTP 409）。暂时读不到状态时会自动重试，请勿强制断电。若自检失败且没有可回退版本，仅当 WebUI 仍在线、已设密码并通过认证、分区布局匹配且备用槽镜像经校验确实无效时，才允许上传已核验的修复包。这不是自动回退成功。

### 手机 WebUI

- **设置**：Wi-Fi 密码默认隐藏，点眼睛切换。离开设置页或保存时重新隐藏。仅改变显示方式，登录后的浏览器仍可读取该值。
- **维护**：上传应用固件、设置或修改管理员密码。升级时请等待设备重启，再刷新核对版本；若提示结果未知，不要直接重传。
- **主题**：按打印状态、设备动作、系统状态分组。点缩略图预览，选对应行上传或替换 GIF（最大 240 × 240，建议方形）。替换时需容纳新文件并预留 8 KiB，传输完整且文件结构检查通过后才替换旧图。
- 暂停、恢复、取消、异常、断料、擦嘴、排废、Klipper 离线分别可用 `Paused.gif`、`Resume.gif`、`Cancel.gif`、`Error.gif`、`Runout.gif`、`Wipe.gif`、`Purge.gif`、`Offline.gif`。未上传或播放失败时使用内置彩色静态图标。点预览中的「恢复默认」会删除该项自定义 GIF。应用 OTA 不覆盖原主题。
- **宏示例**：[新机配置示例](ui-ng/src/knomi.cfg) 可整段复制。默认包含热床网格探测，需已配置 `[bed_mesh]`。不要重复定义已有宏；擦嘴、排废包装宏需相应的实际动作宏。网页不会修改打印机配置。

### WebUI 管理密码

- 首次未设置管理密码时 WebUI 开放。在「维护」页（v1.1.0 为「设置」页下方）设置密码后，所有页面、API、文件访问、OTA 和 WebSocket 握手统一要求浏览器原生 Basic 登录。
- 用户名固定为 `admin`，密码由用户自行设置，没有公开默认密码；登录后可在同一位置修改密码。保存后页面重新加载，请使用新密码登录。
- 校验数据保存在设备内部 NVS，普通重启、固件 OTA 和 Wi-Fi 设置不清除密码，不需要管理凭据文件。
- HTTP Basic 不提供传输加密，仅在可信局域网使用，不要暴露到公网。首次启动或 NVS 被清除后，应尽快重新设密。
- 忘记密码不提供远程绕过或清空入口，需另行安排本地维护。开发、构建与验收说明见 [认证维护说明](docs/http-basic-auth.md)。

---

## 打包发布

### v1.2.1 资产

| 文件 | 用途 |
|---|---|
| `firmware.bin` | KNOMI V1 应用 OTA，1,206,144 字节；请在上传前校验 SHA-256 |
| `SHA256SUMS.txt` | 资产校验值 |
| `build-info.json` | 发布源码提交、环境、构建输入及验证边界；不含设备配置或密码 |
| `generated-assets.zip` | 仅 `src/generated/` 的 4 个源码构建输入，不是可烧录的文件系统镜像 |

完整变更与已知限制见 [v1.2.1 发布说明](docs/releases/v1.2.1.md)。此版本不提供新的全盘/文件系统镜像，不打包本机缓存或设备配置。

历史 [v1.0.1 烧录工具包](https://github.com/Solismuchengxue/Solis_Knomi/releases/tag/v1.0.1)继续保留，不重新打包或覆盖；其中固件不含 v1.1.0 管理密码功能，不作为装机设备的回退固件。

本地验证和恢复方法见 [认证维护说明](docs/http-basic-auth.md)。发布前应核对固件 SHA-256、标签提交和所有资产，不将 raw dump、配置或私密材料混入发布包。

---

## Klipper 通信机制

通过 **Moonraker WebSocket**（JSON-RPC 2.0）订阅以下对象：

| 对象 | 字段 | 用途 |
|---|---|---|
| `toolhead` | position, status | 喷头位置/状态 |
| `extruder` | (全部) | 挤出机温度 |
| `heater_bed` | (全部) | 热床温度 |
| `print_stats` | state, filament_used, filename | 打印状态 |
| `virtual_sdcard` | progress, file_position, is_active | 打印进度及任务活动状态 |
| `display_status` | progress | M73 进度 |
| `idle_timeout` | state | 空闲超时 |
| `gcode_move` | (全部) | Gcode 移动参数 |
| `gcode_macro _KNOMI_STATUS` | homing, probing, qgling, heating_nozzle, heating_bed；可选 cleaning, purging | 动作提示 |
| `filament_switch_sensor extruder_sensor`、`filament_switch_sensor toolhead_sensor` | enabled, filament_detected | 断料提示（可选） |

### 打印与设备状态

已有五个标志的配置可以继续使用。完成、暂停、恢复、取消、错误和断料直接读取 Moonraker 状态，不需要为这些提示另加宏。只有擦嘴和排废提示需要在动作宏中设置额外标志。

- 已进入进度页时，屏幕按 `_KNOMI_STATUS` 标志切换动作。同时有多个标志时依次优先显示擦嘴、排废、归零、探测、调平、热床加热、喷嘴加热。暂停、断料和异常等提示优先于这些动作。
- 待机时，热床或喷嘴的目标温度与实测温度之差（目标减实测）**大于 3°C** 就能显示加热动画。已进入进度页后，仅设置目标温度不会打断进度，需要宏在实际等待期间设置 `heating_bed` 或 `heating_nozzle`。若提前升温已到位，等待可能太短而看不到动画。
- 归零、探测、调平和两项加热标志连续为真达到 10 分钟后，固件会忽略该标志，直到收到清除信号或重置状态。重复发送真值不会重新计时。该保护只影响显示，不会停止加热或运动。

- 观察到同一连接中打印中或暂停转为 `complete` 后，播放原主题的 `Print_ok` 和 `AfterPrinting`。单独达到 100%、重连时读到历史完成或重复收到完成不会触发。离线期间结束的任务不补播。
- `print_stats.state` 驱动暂停、恢复（约 1.5 秒）、取消（约 3 秒）和打印错误。Klipper shutdown/error 显示异常报警，Klipper 离线使用独立的离线图标，WebSocket 断开仍使用断连图。提示只显示状态，不发送控制命令。
- 打印中或暂停时，任一已启用传感器明确报告无料则显示断料提示，优先于暂停。传感器缺失、禁用或仅处于待机时不据此报警。检查两路的安装位置与启用策略，避免把有意空置的通道当作断料。
- 新提示默认使用内置彩色图标，不需要新 GIF。WebUI 页脚显示运行版本，仓库和更新提示指向 [Solismuchengxue/Solis_Knomi](https://github.com/Solismuchengxue/Solis_Knomi)。认证后也可查看 `GET /api/auth/status` 的响应头 `X-KNOMI-Firmware: 1.2.1`。

#### 可选：擦嘴和排废提示

在现有 `_KNOMI_STATUS` 中增加布尔变量 `variable_cleaning: False` 和 `variable_purging: False`。固件只读标志，不根据宏名称推测动作。

- `PURGE`：仅在实际排废时设置 `purging=True`，动作完成后清零。单独调用和嵌套调用都由它管理此标志，跳过排废时不显示 PURGE。
- `CLEAN_NOZZLE`：只在实际擦嘴阶段设置 `cleaning=True`，动作完成后清零。若先调用 `PURGE`，等排废结束再设置擦嘴标志；两者同时为真时 WIPE 会覆盖 PURGE。
- 若使用手动 `KNOMI_RESET`，让它一并清除两个新标志。动作中断后如有残留，可手动复位。显示取消或错误不要求自动调用复位宏。

#### 初次配置

可将「宏示例」整段放入 `printer.cfg`，或另存为同目录的 `knomi.cfg` 并在 `printer.cfg` 中加入下行，二选一。已有同名宏时不要重复定义：

```ini
[include knomi.cfg]
```

WebUI 管理密码只保护 KNOMI 自身的 HTTP 服务，不是 Moonraker 登录凭据。当前 Moonraker 客户端仍不发送 API Key/JWT；启用 Moonraker 鉴权时，应按部署环境仅信任 KNOMI 已确认保留的固定 IP，不放行整个局域网。

---

## 编译参数（v1.2.1 正式版）

| 指标 | 值 |
|---|---|
| RAM | 15.6%（51,244 / 327,680 字节） |
| Flash | 79.6%（1,199,573 / 1,507,328 字节） |
| 平台 | espressif32 @ 6.13.0 |
| 框架 | Arduino-ESP32 2.0.17（PlatformIO 包 3.20017） |
| 依赖 | ArduinoJson 7.4.3, AnimatedGIF 2.2.0, TFT_eSPI 2.5.43 |

---

## 关键问题：PSRAM

本硬件 **无 PSRAM**，原版 BTT 固件依赖 `ps_malloc` 在无 PSRAM 时返回 NULL，导致 LVGL 崩溃。

DiverOfDark 使用 **TFT_eSPI + AnimatedGIF** 替代 LVGL，无需 PSRAM。本项目的维护与验证范围仅为上述指定的 4 MB 硬件。
