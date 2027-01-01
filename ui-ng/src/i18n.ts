// i18n dictionary — English & Chinese for KNOMI Web UI

export type Locale = "en" | "zh";

type Dict = Record<string, string | ((...args: any[]) => string)>;

const en: Record<string, string> = {
  /* Navigation */
  nav_setup: "Setup",
  nav_update: "Manage",
  nav_macro: "Macros",
  nav_theme: "Theme",

  /* Setup form */
  wifi_ssid: "WiFi SSID",
  wifi_pass: "WiFi password",
  klipper_ip: "Klipper IP",
  knomi_hostname: "KNOMI Hostname",
  progress_method: "Print progress",
  progress_file_relative: "File Relative (default)",
  progress_file_absolute: "File Absolute",
  progress_slicer: "Slicer",
  progress_filament: "Filament",
  skip_standby: "Skip Voron image rotation in standby",
  save: "Save",

  /* Setup done */
  submit_success: "Submission successful!",
  close_page: "You may now close this page.",

  /* OTA */
  ota_success: "Upload received. Restarting; check the running version after startup.",
  ota_back: "Back",
  ota_retry: "Retry",
  ota_unknown: "Upload outcome unknown. Reconnect and check the running version before uploading again.",
  ota_progress: "Update is in progress. Please do not close this page.",
  ota_firmware: "Firmware",
  ota_choose: "Choose Firmware",
  ota_upload: "Upload",

  /* Footer */
  footer_version: "Firmware version:",
  footer_update_to: "Update available:",

  /* Theme page */
  loading: "Loading...",
  ui_bg_color: "UI Background",
  ui_accent_color: "UI Accent",
  filename: "Filename",
  size: "Size",
  missing: "MISSING",
  used_space: "Used space",

  /* Theme file */
  back: "Back",
  current: "Current",
  updating: "updating",
  not_found: "NOT FOUND",
  original: "Original",
  upload_new: "Upload new image",

  /* Error messages */
  err_no_space: "Not enough free space for this file. Available is ",
  err_file_is: ", file is ",
  err_bad_format: "Not supported file format! Expected '",
  err_but_got: "', but got '",
  err_quote_end: "'",
};

const zh: Record<string, string> = {
  /* Navigation */
  nav_setup: "设置",
  nav_update: "维护",
  nav_macro: "宏示例",
  nav_theme: "主题",

  /* Setup form */
  wifi_ssid: "WiFi SSID",
  wifi_pass: "WiFi 密码",
  klipper_ip: "Klipper IP 地址",
  knomi_hostname: "KNOMI 主机名",
  progress_method: "打印进度计算方式",
  progress_file_relative: "文件相对（默认）",
  progress_file_absolute: "文件绝对",
  progress_slicer: "切片器",
  progress_filament: "耗材",
  skip_standby: "待机时不轮播 Voron 图像",
  save: "保存",

  /* Setup done */
  submit_success: "提交成功！",
  close_page: "您现在可以关闭此页面。",

  /* OTA */
  ota_success: "上传已接收，正在重启。启动后请刷新查看实际运行版本。",
  ota_back: "返回",
  ota_retry: "重试",
  ota_unknown: "上传结果未知。请在设备重连后刷新并核对运行版本，不要直接重复上传。",
  ota_progress: "更新正在进行中，请勿关闭此页面。",
  ota_firmware: "固件",
  ota_choose: "选择固件",
  ota_upload: "上传",

  /* Footer */
  footer_version: "固件版本：",
  footer_update_to: "可用更新：",

  /* Theme page */
  loading: "加载中...",
  ui_bg_color: "UI 背景颜色",
  ui_accent_color: "UI 强调颜色",
  filename: "文件名",
  size: "大小",
  missing: "缺失",
  used_space: "已用空间",

  /* Theme file */
  back: "返回",
  current: "当前",
  updating: "更新中",
  not_found: "未找到",
  original: "原始",
  upload_new: "上传新图片",

  /* Error messages */
  err_no_space: "此文件空间不足。可用空间为 ",
  err_file_is: "，文件大小为 ",
  err_bad_format: "不支持的文件格式！期望 '",
  err_but_got: "'，但收到 '",
  err_quote_end: "'",
};

const locales: Record<Locale, Record<string, string>> = { en, zh };

export function t(key: string, locale: Locale, vars?: Record<string, string | number>): string {
  const dict = locales[locale];
  let val = dict[key] ?? key;
  if (vars) {
    for (const [k, v] of Object.entries(vars)) {
      val = val.replace(`{${k}}`, String(v));
    }
  }
  return val;
}
