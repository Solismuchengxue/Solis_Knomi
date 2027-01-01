# Solis_Knomi 发行版

当前版本：[v1.2.1](https://github.com/Solismuchengxue/Solis_Knomi/releases/tag/v1.2.1)。已装机 KNOMI V1 仅通过已认证 WebUI 上传 `firmware.bin`。校验和、源码构建输入与注意事项见 [发布说明](../docs/releases/v1.2.1.md) 和 [项目说明](../README.md)。

当前源码从仓库根目录编译。`release/local/` 仅供本机归档，不随 Git 分发：

- `v*/`：正式版原包和校验清单。
- `rollback/<版本>/firmware.bin`：已装机验证过的候选应用。回退前仍须确认适用于目标设备并核验哈希。
- `pre-layout/build/`：原工程构建产物，保留用于追溯，不作为升级入口。

以下旧版路径仅对应历史压缩包。

## 历史归档：v1.0.1

以下是旧版工具包的使用记录，仅适用于当时的新板流程，不适用于已装机设备或当前版本。

两个压缩包：

| 文件 | 说明 |
|---|---|
| `flash_tool_v1_0_1.zip` | 开箱即用烧录包（含 Flash Download Tool + 固件） |
| `source_code.zip` | 源码包（PlatformIO 编译用） |

---

## 📦 flash_tool_v1_0_1.zip — 一键烧录

解压后目录结构：

```
esp_flash_download_tool/
├── flash_download_tool_3.9.10.exe
├── bin/
│   ├── bootloader.bin          ← @ 0x1000
│   ├── partitions.bin          ← @ 0x8000
│   ├── firmware.bin            ← @ 0x10000  ✅ 支持中英文切换
│   └── littlefs.bin            ← @ 0x300000
└── configure/esp32/
    └── solis_knomi.conf        ← 已配置好偏移地址
```

### 使用步骤

1. 解压 `flash_tool_v1_0_1.zip`
2. 设备进入下载模式：**按住 BOOT → 按 EN → 松 BOOT**
3. 双击 `flash_download_tool_3.9.10.exe`
4. ChipType: **ESP32**, Flash Size: **32Mbit**, SPI SPEED: **40MHz**, SPI MODE: **DIO**
5. 加载配置：菜单栏 → 加载 `configure/esp32/solis_knomi.conf`
6. 选 COM 端口，波特率 **460800**
7. 点击 **START**

---

## 📦 source_code.zip — 源码编译

解压后用 PlatformIO 编译：

```powershell
cd DiverOfDark_KNOMI
pio pkg install --platform "espressif32 @ 6.13.0"
pip install intelhex
pio run -e knomiv1-4mb
pio run --target buildfs -e knomiv1-4mb
```

编译产物在 `.pio/build/knomiv1-4mb/`。

---

## ✨ v1.0.1 新特性

- **🌐 中英文双语切换** — Web 配置界面右上角可一键切换 English / 中文
- **⚡ OTA 在线更新** — 编译后的 `firmware.bin` 可通过 Web UI「更新」页面直接上传

---

## 首次配置

1. 烧录后连接 `KNOMI` WiFi 热点
2. 浏览器打开 `http://knomi/`
3. 配置 WiFi 和 Moonraker 地址
4. Klipper `printer.cfg` 添加 `[include knomi.cfg]`
