export const groups = [
    [
        {"name":"BeforePrinting.gif","zh":["打印准备","开始打印时首先播放"],"en":["Preparing","Before the print starts"],"macro":false},
        {"name":"Printing.gif","zh":["打印中","播放后切换到实时进度"],"en":["Printing","Then show live progress"],"macro":false},
        {"name":"Paused.gif","zh":["暂停打印","打印任务暂停时"],"en":["Paused","While paused"],"macro":false},
        {"name":"Resume.gif","zh":["恢复打印","继续打印时显示 1.5 秒"],"en":["Resuming","Shown for 1.5 seconds"],"macro":false},
        {"name":"Cancel.gif","zh":["取消打印","取消任务后显示 3 秒"],"en":["Cancelled","Shown for 3 seconds"],"macro":false},
        {"name":"Error.gif","zh":["异常报警","打印出错或 Klipper 停机"],"en":["Alarm","Print error or Klipper shutdown"],"macro":false},
        {"name":"Print_ok.gif","zh":["打印完成","任务正常完成时播放"],"en":["Print complete","On successful completion"],"macro":false},
        {"name":"AfterPrinting.gif","zh":["完成后","完成动画结束后播放"],"en":["After print","After completion animation"],"macro":false}
    ],
    [
        {"name":"ext_temp.gif","zh":["喷嘴加热","喷嘴升温时"],"en":["Nozzle heat","Nozzle warming up"],"macro":false},
        {"name":"bed_temp.gif","zh":["热床加热","热床升温时"],"en":["Bed heat","Bed warming up"],"macro":false},
        {"name":"Home.gif","zh":["归零","坐标轴归零时"],"en":["Homing","Axes returning home"],"macro":true},
        {"name":"probing.gif","zh":["热床探测","探针测量床面时"],"en":["Bed mesh","Probing the bed"],"macro":true},
        {"name":"qgling.gif","zh":["龙门调平","执行 QGL 时"],"en":["Gantry leveling","During QGL"],"macro":true},
        {"name":"Runout.gif","zh":["断料","打印或暂停时检测到缺料"],"en":["Runout","No filament during print or pause"],"macro":false},
        {"name":"Wipe.gif","zh":["擦嘴","清洁喷嘴时"],"en":["Wipe","Cleaning nozzle"],"macro":true},
        {"name":"Purge.gif","zh":["排废","挤出废料时"],"en":["Purge","Extruding waste"],"macro":true}
    ],
    [
        {"name":"BTT_LOGO.gif","zh":["开机标志","KNOMI 启动时"],"en":["Startup","At power on"],"macro":false},
        {"name":"Standby.gif","zh":["待机","打印机空闲时"],"en":["Standby","When idle"],"macro":false},
        {"name":"Voron.gif","zh":["待机轮播","开启轮播后与待机动画交替显示"],"en":["Alternating","Alternates with standby"],"macro":false},
        {"name":"AP_Config.gif","zh":["配网动画","进入热点配网模式时"],"en":["WiFi setup","In access point mode"],"macro":false},
        {"name":"AP_Config_Back.gif","zh":["配网背景","配网动画的背景图"],"en":["WiFi background","Behind setup animation"],"macro":false},
        {"name":"Disconnect_Back.gif","zh":["连接中断","未连接到 Moonraker"],"en":["Disconnected","Moonraker unavailable"],"macro":false},
        {"name":"Offline.gif","zh":["Klipper 离线","已连上 Moonraker，但 Klipper 离线"],"en":["Klipper offline","Moonraker online, Klipper offline"],"macro":false}
    ]
];
