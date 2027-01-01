# WebUI 单管理员认证维护

## 产品流程

首次没有认证命名空间时，WebUI 开放。管理密码表单位于「维护」页（RC3 及之前在「设置」页）；用户名固定为 `admin`，密码要求 8–128 UTF-8 字节。保存后页面重新加载，使用浏览器自己的 Basic 登录框输入新密码。之后该表单只对已认证管理员开放，可修改密码。

没有管理员凭据配置文件、初始化脚本、编译密码或公开固定密码。设备仅在 NVS 的 `knomi_auth` 命名空间保存一个版本化的盐/校验值 blob，不写入 LittleFS/config.json，不在认证状态、保存响应或日志回显密码。

统一入口保护现有页面、API、`/fs/*`、OTA、404/405 回调和 WebSocket 升级。改密成功后旧密码失效；原有 WebSocket 的认证代次立即失效并被关闭，异步日志发送前再次核验，避免 fd 复用造成未认证接收。

## 边界

- HTTP Basic 不是 TLS。只用于可信局域网，不向公网开放；未设密时的开放窗口是明确的首次使用行为。
- 只有认证命名空间确实不存在才视为首次使用。已有命名空间但记录缺失、损坏、类型错误或应用可见 NVS 读取失败时关闭访问，不自动退回开放模式。
- 整个 NVS 被擦除后与新设备不可区分。v1.2.0 的 `knomiv1-4mb` 构建拦截 Arduino 启动时的 NVS 初始化错误，不再沿用框架在部分错误下先清空 NVS 的恢复方式。
- 不提供匿名重置、退出至开放模式或多用户功能。忘记密码需要另行授权本地维护；仅刷同一固件不会自动清除 NVS。
- Wi-Fi 密码在页面默认隐藏，仍会发给有访问权限的浏览器；v1.2.0 移除了配置与重连路径中的密码日志。原始 coredump 可能包含崩溃时的瞬时请求内存，应按敏感材料处理，不能声称任意转储都不含秘密。

## 本地验证和构建

按[根 README](../README.md)将 v1.2.1 的四个生成输入解压到仓库根目录，再按当前源码重建 WebUI 和固件。前端重建只会更新 `knomiWebpageV12.h`，不要混用 v1.1.0 的 `knomiWebpage.h`。历史脚本 `Build-AuthCandidate.ps1` 仅适用于 v1.1.0 标签。

在仓库根目录执行（`python` 指已核验的 PlatformIO 专用解释器；原生测试需 Windows MSVC、Windows SDK 和已解析的项目依赖）：

```powershell
python -B -m unittest discover -s tests -v
npm --prefix ui-ng run check
node --test ui-ng/tests/release.test.mjs
node ui-ng/tests/upload-roundtrip.mjs .pio/build/knomiv1-4mb/firmware.bin
```

另可使用已安装的 Playwright 和 Chromium 运行 `node ui-ng/tests/browser.cjs <Playwright模块路径> <Chromium可执行文件>`（需先构建 WebUI）。相同参数运行 `ui-ng/tests/icons.cjs` 可比对 8 个图标与屏幕绘制数据。浏览器测试使用模拟接口，不访问设备。

认证依赖固定 ESP-IDF 4.4.7 的握手调用顺序，SDK 变更会停止编译。链接后再次反汇编核对 `httpd_uri` 确实调用握手前认证包装器，避免只在 HTTP 101 之后检查凭据。

## 部署、验收和恢复

1. 必须获得部署授权并确认打印空闲、供电稳定、无临近断电或定时关机；本地构建命令不连接或操作设备。
2. 通过现有 WebUI 的固件更新功能选择候选 `firmware.bin`，不是文件系统镜像；不改分区，不刷 bootloader，不清空 NVS。设备重启属于该授权窗口的实际部署动作。
3. 首次打开维护页设密；验证页面、只读状态/文件入口及 WS 的未认证请求返回 `401` 和 Basic challenge，不提前返回 WS `101`。验证正确/错误凭据、改密后旧密码/旧 WS 失效、重启后密码仍有效。
4. 已登录后人工检查设置、主题浏览、日志 WS 和固件更新界面仍可使用；本地构建/测试不替代真实浏览器和硬件验收。
5. 已装机设备只允许应用 OTA。升级前排除自动断电及定时关机，确认登录和在线回退路径。回退时通过仍可用的已认证 WebUI 上传核验过的兼容应用（优先使用该设备上一次正常运行的带认证版本）。WebUI 不可用时停止，不走 USB、串口或拆机恢复，不清除设置。

v1.2.1 的页脚、`/api/status` 的 `firmwareVersion` 和 `/api/auth/status` 的 `X-KNOMI-Firmware` 来自 `src/FirmwareVersion.h`。旧的 `hash`、`branch` 和时间戳字段仍来自上游生成输入，并不标识本次构建。以 Release 标签、`build-info.json` 和 `SHA256SUMS.txt` 为准。
