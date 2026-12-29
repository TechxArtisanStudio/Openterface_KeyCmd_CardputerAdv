#!/usr/bin/env python3
import sys, os
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from figlib import *
from PIL import Image, ImageDraw

CLEAN = os.path.join(HERE, "shots") + "/"
OUT = os.path.join(HERE, "out") + "/"
os.makedirs(OUT, exist_ok=True)


def save(im, name):
    p = OUT + name
    im.save(p, optimize=True)
    print("saved", p, im.size)


# ---------------------------------------------------------------------------
def fig01():
    W, H = 1200, 690
    cv, d = canvas(W, H)
    section_head(cv, d, W, "整体连接：三件硬件 + 一根 USB-C 数据线", "KeyCmd 跑在 Cardputer-Adv 上，通过蓝牙控制 KeyMod，由 KeyMod 用 USB 控制被控主机", tag="①")

    # Cardputer card
    rrect(d, (44, 150, 430, 548), CARD, LINE)
    text(d, (66, 166), "M5Stack Cardputer-Adv", 27, INK, bold=True)
    text(d, (66, 202), "运行 KeyCmd 固件：键盘 / 屏幕 / 陀螺仪 / 麦克风", 17, MUTED)
    screenshot(cv, CLEAN + "shot_hid.png", 84, 240, width=300)
    text(d, (84, 462), "主界面（HID 透传）：按 Fn+Tab 进菜单", 18, MUTED)

    # KeyMod card
    rrect(d, (520, 150, 790, 548), CARD, LINE)
    text(d, (542, 166), "Openterface KeyMod", 26, INK, bold=True)
    text(d, (542, 202), "插在被控主机的 USB 口", 18, MUTED)
    # dongle icon
    body = (598, 252, 712, 388)
    d.rounded_rectangle(body, radius=18, fill=(30, 41, 59))
    d.rounded_rectangle((620, 274, 690, 330), radius=8, fill=(248, 81, 73))
    text(d, (633, 289), "KVM", 20, (255, 255, 255), bold=True)
    d.rounded_rectangle((640, 388, 670, 414), radius=4, fill=(148, 163, 184))
    text(d, (536, 432), "USB HID 键盘鼠标", 18, INK, bold=True)
    text(d, (536, 460), "BLE-Eth 隧道（SSH）", 18, INK, bold=True)
    text(d, (536, 500), "配对码默认 666666（老固件 000000）", 17, MUTED)

    # Target host card
    rrect(d, (870, 150, 1156, 548), CARD, LINE)
    text(d, (892, 166), "被控主机", 27, INK, bold=True)
    text(d, (892, 202), "Windows / Linux / macOS", 18, MUTED)
    # monitor icon
    d.rounded_rectangle((906, 250, 1120, 388), radius=12, fill=(30, 41, 59))
    d.rounded_rectangle((922, 266, 1104, 362), radius=6, fill=(224, 242, 254))
    text(d, (942, 288), "> _", 30, (30, 64, 175), mono=True, bold=True)
    d.rectangle((992, 388, 1034, 408), fill=(100, 116, 139))
    d.rounded_rectangle((956, 408, 1070, 420), radius=6, fill=(100, 116, 139))
    text(d, (892, 440), "像插了一副 USB 键鼠", 18, INK, bold=True)
    text(d, (892, 468), "也可以是一台能 SSH 的机器", 18, INK, bold=True)
    text(d, (892, 506), "无需在被控机装任何软件", 17, MUTED)

    # arrows
    arrow(d, (434, 280), (516, 280), BLUE, width=5, head=16)
    text(d, (448, 230), "BLE 蓝牙", 22, BLUE, bold=True)
    text(d, (442, 300), "配对一次自动回连", 16, MUTED)
    arrow(d, (794, 280), (866, 280), GREEN, width=5, head=16)
    text(d, (794, 232), "USB", 22, GREEN, bold=True)
    text(d, (786, 300), "键鼠 / 网络", 16, MUTED)

    # laptop card bottom-left
    rrect(d, (44, 600, 430, 682), CARD, LINE)
    text(d, (66, 609), "电脑（macOS / Linux / Windows）", 19, INK, bold=True)
    text(d, (66, 640), "USB-C 烧录固件 · USB 桥接 LLM/STT（可选）", 16, MUTED)
    arrow(d, (215, 552), (215, 596), MUTED, width=4, head=12, dash=8)
    text(d, (232, 562), "USB-C 数据线（烧录 / 桥接）", 17, MUTED, bold=True)

    # wifi chip top right
    pill(d, 800, 108, "可选：WiFi 直连 LLM / 语音转写", 17, AMBER, SOFT_AMBER, bold=True)
    arrow(d, (796, 128), (700, 150), AMBER, width=3, head=10, dash=6)
    save(cv, "fig-01-hardware.png")


# ---------------------------------------------------------------------------
def fig02():
    W, H = 1200, 640
    cv, d = canvas(W, H)
    section_head(cv, d, W, "按键位置速查（Cardputer-Adv）", "先记住这 8 个键，后面的步骤会反复用到；组合键都是“先按住前面，再按后面”", tag="①")

    def key_tile(x, y, w, label, desc, color=BLUE, bg=SOFT_BLUE, key_mono=True):
        rrect(d, (x, y, x + w, y + 82), CARD, LINE, width=2, r=16)
        d.rounded_rectangle((x + 14, y + 12, x + w - 14, y + 58), radius=10, fill=bg, outline=color, width=2)
        f = font(26, True, key_mono)
        twd = d.textlength(label, font=f)
        d.text((x + w / 2 - twd / 2, y + 20), label, font=f, fill=color)
        paragraph(d, x + 2, y + 92, desc, 18, MUTED, maxw=w - 6, line_h=26)

    row1 = 132
    key_tile(44, row1, 230, "Esc (`)", "键盘左上角反引号键。文中 Fn+Esc = 按住 Fn 再按它：取消 / 关闭 / 返回", INK, (241, 245, 249))
    key_tile(290, row1, 210, "Fn", "功能键。Fn+Tab 切换菜单与 HID 透传；Fn 层提供方向键和媒体键", BLUE, SOFT_BLUE)
    key_tile(516, row1, 210, "Opt", "Option 键。SSH 终端里当滚动修饰键；鼠标层里相当于鼠标右键", VIOLET, SOFT_V)
    key_tile(742, row1, 210, "Ctrl", "控制键。鼠标模式下 = 左键；按住 Fn+Ctrl 进入临时鼠标层", GREEN, SOFT_GREEN)
    key_tile(968, row1, 188, "Shift", "上档键，常规用法；Shift+字母 = 大写", AMBER, SOFT_AMBER)

    row2 = 300
    key_tile(44, row2, 220, "Tab", "菜单 <-> HID 透传（配合 Fn 使用）")
    key_tile(280, row2, 220, "Enter", "确认 / 完成编辑 / 运行选中的宏 / 批准计划")
    key_tile(516, row2, 220, "Del", "退格删除（Backspace）：删掉刚输入的字符")
    key_tile(752, row2, 404, "G0", "机身侧面按键：按一下切换鼠标模式；快速双击让指针回到屏幕正中央", RED, SOFT_RED, key_mono=False)

    # arrows tile
    rrect(d, (44, 470, 700, 612), CARD, LINE)
    text(d, (66, 482), "方向键在 Fn 层", 20, INK, bold=True)
    keys = [("Fn + ;", "← 左"), ("Fn + ,", "↓ 下"), ("Fn + .", "→ 右"), ("Fn + /", "↑ 上")]
    x = 66
    for k, lab in keys:
        f = font(19, True, True)
        w = int(d.textlength(k, font=f)) + 26
        d.rounded_rectangle((x, 522, x + w, 562), radius=10, fill=SOFT_BLUE, outline=BLUE, width=2)
        d.text((x + 13, 530), k, font=f, fill=BLUE)
        text(d, (x, 572), lab, 17, MUTED)
        x += w + 16

    rrect(d, (724, 470, 1156, 612), CARD, LINE)
    text(d, (746, 482), "文中组合键的写法", 20, INK, bold=True)
    paragraph(d, 746, 520, "例如 Fn+Tab：先按住 Fn 不放，再按一下 Tab。Ctrl+] 表示先按住 Ctrl 再按 ]。", 18, MUTED, maxw=380, line_h=27)
    save(cv, "fig-02-keys.png")


# ---------------------------------------------------------------------------
def fig03():
    W, H = 1200, 790
    cv, d = canvas(W, H)
    section_head(cv, d, W, "认识主界面与顶部状态栏", "下面是在真机上截取的 HID 透传画面；编号对应右侧说明", tag="①")
    sx, sy = 40, 150
    screenshot(cv, CLEAN + "shot_hid.png", sx, sy, width=720)
    marks = [
        (1, 76, 132, BLUE),
        (2, 270, 132, BLUE),
        (3, 650, 132, GREEN),
        (4, 700, 232, CYAN),
        (5, 184, 310, VIOLET),
        (6, 734, 534, AMBER),
    ]
    for n, x, y, c in marks:
        badge(d, x, y, n, fill=c, r=16, size=19)
    for xx in (76, 270, 650):
        d.line((xx, 148, xx, 154), fill=LINE, width=2)
    lx = 806
    items = [
        (1, BLUE, "KM -55dB", "左侧显示 KeyMod 连接状态（Scanning / Connecting / Pairing）或信号强度；旁边的绿点表示链路就绪。-70 dB 以内比较稳。"),
        (2, BLUE, "USB:ON  FW6", "KeyMod 上报的被控主机 USB 状态（ON / OFF）和 KeyMod 固件版本。"),
        (3, GREEN, "绿点 + 100%", "右上角：连接就绪指示；电量低于 20% 会变红。"),
        (4, CYAN, "HID PASSTHROUGH", "当前页面标题。说明此时按键会直接发给被控主机。"),
        (5, VIOLET, "TX idle", "键盘发送状态（空闲 / 正在发送）。"),
        (6, AMBER, "底部提示条", "当前页面的快捷操作提示，例如 Fn+Tab: menu。"),
    ]
    y = 128
    for n, c, head, body in items:
        badge(d, lx + 16, y + 16, n, fill=c, r=15, size=18)
        text(d, (lx + 42, y + 2), head, 21, INK, bold=True, mono=False)
        y = paragraph(d, lx + 4, y + 34, body, 17, MUTED, maxw=350, line_h=25) + 16
    save(cv, "fig-03-statusbar.png")


# ---------------------------------------------------------------------------
def fig04():
    W, H = 1200, 690
    cv, d = canvas(W, H)
    section_head(cv, d, W, "先选一条安装路线", "两种方式都是从 0x0 烧写完整镜像，二选一；官方 M5Launcher 3.1.0 已实测可直接装 KeyCmd", tag="2")

    # Card A
    rrect(d, (44, 122, 588, 566), CARD, BLUE, width=3)
    d.rounded_rectangle((44, 122, 588, 190), radius=18, fill=SOFT_BLUE)
    d.rectangle((44, 168, 588, 190), fill=SOFT_BLUE)
    text(d, (66, 136), "方式 A · 带 M5Launcher（推荐）", 27, BLUE, bold=True)
    steps_a = [
        ("烧官方 M5Launcher 3.1.0 到 0x0", "1,386,928 字节；不必再用自编 4 MB 镜像"),
        ("用 lc_upload.py 安装 keycmd-app.bin", "Launcher 自动新建 0x170000 的 OTA 槽并设为 BOOT"),
        ("以后上电 5 秒内按任意键进 Launcher 菜单", "不按就 5 秒后自动进入 KeyCmd"),
    ]
    y = 214
    for i, (h, sub) in enumerate(steps_a, 1):
        badge(d, 78, y + 16, i, fill=BLUE, r=16, size=19)
        text(d, (106, y), h, 20, INK, bold=True)
        text(d, (106, y + 30), sub, 17, MUTED)
        y += 84
    pill(d, 66, 486, "和其他 App 共存", 18, BLUE, SOFT_BLUE)
    pill(d, 262, 486, "剩余约 4.75 MB", 18, BLUE, SOFT_BLUE)
    pill(d, 452, 486, "可串口/WUI 升级", 18, BLUE, SOFT_BLUE)

    # Card B
    rrect(d, (612, 122, 1156, 566), CARD, GREEN, width=3)
    d.rounded_rectangle((612, 122, 1156, 190), radius=18, fill=SOFT_GREEN)
    d.rectangle((612, 168, 1156, 190), fill=SOFT_GREEN)
    text(d, (634, 136), "方式 B · 独立运行（不用 Launcher）", 27, GREEN, bold=True)
    steps_b = [
        ("烧 dist/keycmd.bin 到 0x0", "7 MB factory 合并镜像：bootloader + 分区表 + 应用"),
        ("重启直接进入 KeyCmd", "没有 Launcher 菜单，也不占用 OTA 槽"),
        ("以后升级：重新把新的合并镜像烧到 0x0", "或者用 PlatformIO：pio run -t upload"),
    ]
    y = 214
    for i, (h, sub) in enumerate(steps_b, 1):
        badge(d, 646, y + 16, i, fill=GREEN, r=16, size=19)
        text(d, (674, y), h, 20, INK, bold=True)
        text(d, (674, y + 30), sub, 17, MUTED)
        y += 84
    pill(d, 634, 486, "最简单：一步到位", 18, GREEN, SOFT_GREEN)
    pill(d, 848, 486, "独占 7 MB 分区", 18, GREEN, SOFT_GREEN)
    pill(d, 634, 526, "不能与其他 App 共存", 18, AMBER, SOFT_AMBER)

    # Warning
    rrect(d, (44, 582, 1156, 668), SOFT_RED, RED, width=2, r=14)
    text(d, (66, 594), "注意：已经在方式 A 下装好的机器，不要再执行方式 B——往 0x0 写完整镜像会覆盖分区表，", 19, RED, bold=True)
    text(d, (66, 628), "Launcher 本体和 KeyCmd 槽都会被清掉，需要从方式 A 的第一步重新来一遍。", 19, RED, bold=True)
    save(cv, "fig-04-install-choose.png")
def fig05():
    W, H = 1200, 660
    cv, d = canvas(W, H)
    section_head(cv, d, W, "装前准备：接线、装工具、找到串口", "安装只做一次；下面的命令可以直接复制，把 <串口> 换成你电脑上的串口号", tag="2.1")

    # laptop card
    rrect(d, (44, 124, 470, 472), CARD, LINE)
    text(d, (66, 140), "① 电脑（macOS / Linux / Windows）", 23, INK, bold=True)
    text(d, (66, 176), "装好 Python 3 后，安装两个烧录/串口工具：", 18, MUTED)
    terminal(cv, d, 64, 212, 390, [
        ("$ pip install esptool pyserial", TERM_TXT),
        ("$ ls /dev/cu.usbmodem*", TERM_TXT),
        ("/dev/cu.usbmodem21101", TERM_GRN),
    ], title="电脑终端", size=16, pad=16, bar_h=32)
    text(d, (66, 352), "Linux：/dev/ttyACM*", 16, MUTED)
    text(d, (66, 378), "Windows：设备管理器里的 COMx", 16, MUTED)
    text(d, (66, 418), "连不上？按住 G0 键再插 USB 进下载模式后重试", 16, AMBER, bold=True)

    # arrow
    arrow(d, (474, 290), (704, 290), BLUE, width=5, head=18)
    text(d, (494, 236), "USB-C 数据线", 23, BLUE, bold=True)
    text(d, (482, 306), "必须能传数据（不是纯充电线）", 16, MUTED)
    text(d, (506, 336), "插 Cardputer 的 USB-C 口", 16, MUTED)

    # Cardputer card
    rrect(d, (708, 124, 1156, 472), CARD, LINE)
    text(d, (730, 140), "② M5Stack Cardputer-Adv", 23, INK, bold=True)
    screenshot(cv, CLEAN + "shot_hid.png", 764, 188, width=336)
    text(d, (730, 398), "此时 KeyMod 不用连；烧完固件后再配对", 17, MUTED)
    text(d, (730, 428), "供电由 USB-C 提供，屏幕会亮起并开始扫描", 17, MUTED)

    # checklist
    rrect(d, (44, 496, 1156, 634), CARD, LINE)
    checks = [
        ("Python 3 + esptool + pyserial 已装好", 340),
        ("USB-C 数据线已插到 Cardputer", 300),
        ("记下串口名，例如 /dev/cu.usbmodem21101", 380),
    ]
    x = 70
    for s_, w_ in checks:
        check_mark(d, x + 12, 538, GREEN, r=14, width=4)
        paragraph(d, x + 34, 524, s_, 17, INK, maxw=w_ - 40, line_h=25)
        x += w_
    text(d, (70, 588), "不确定串口是哪一个？拔掉 Cardputer 再插上，重新执行 ls /dev/cu.usbmodem*，新出现的那个就是它。", 17, MUTED)
    save(cv, "fig-05-install-prepare.png")



def fig06():
    W = 1200
    cv, d = canvas(W, 1400)
    section_head(cv, d, W, "方式 A 手把手：用官方 M5Launcher 3.1.0 安装 KeyCmd", "一共 5 步 + 1 条升级命令；官方 3.1.0 实测：槽位 0x170000，装完剩余 4.75 MB", tag="2.2")
    y = 122
    x0, x1 = 44, 1156

    def card(h):
        nonlocal y
        rrect(d, (x0, y, x1, y + h), CARD, LINE)
        return y

    # Step 1
    y0 = card(190)
    badge(d, 78, y0 + 30, 1, fill=BLUE, r=17, size=20)
    text(d, (108, y0 + 14), "烧写官方 M5Launcher 3.1.0 到 0x0", 23, INK, bold=True)
    text(d, (108, y0 + 48), "官方 Cardputer 镜像 1,386,928 字节（release 3.1.0）。已有设置想保留？只写 0x0..0x9000 和 0x10000 起两段。", 17, MUTED)
    cmd_strip(d, 108, y0 + 80, 1020, [
        "python3 -m esptool --chip esp32s3 -p <PORT> -b 921600 \\",
        "  write_flash 0x0 Launcher-3.1.0-cardputer.bin",
    ], size=17)
    text(d, (108, y0 + 152), "把 <PORT> 换成你的串口名，例如 /dev/cu.usbmodem21101。", 15, MUTED)
    y += 190 + 22
    # Step 2
    y0 = card(120)
    badge(d, 78, y0 + 30, 2, fill=BLUE, r=17, size=20)
    text(d, (108, y0 + 14), "重新上电，确认看到 Launcher 启动画面", 23, INK, bold=True)
    paragraph(d, 108, y0 + 48, "拔插一次 USB-C（或关开电源开关），屏幕循环显示 Press the button to enter the Launcher! ——说明官方 Launcher 已就位。5 秒内按任意键进入菜单，不按 5 秒后自动启动已选 App。", 17, MUTED, maxw=1020, line_h=26)
    y += 120 + 22
    # Step 3
    y0 = card(222)
    badge(d, 78, y0 + 30, 3, fill=BLUE, r=17, size=20)
    text(d, (108, y0 + 14), "另开一个终端，用上传脚本把 keycmd-app.bin 装进新槽", 23, INK, bold=True)
    text(d, (108, y0 + 48), "脚本自动等启动画面、进菜单、收到 READY 后等 3 秒再按 2048 字节/块上传；官方 3.1.0 实测约 1 分钟：", 17, MUTED)
    cmd_strip(d, 108, y0 + 80, 1020, [
        "python3 launcher/tools/lc_upload.py dist/keycmd-app.bin \\",
        "  --name KeyCmd --mode firmware",
    ], size=17)
    text(d, (108, y0 + 184), "用 app-only 的 dist/keycmd-app.bin（1,860,368 字节）；别用 7 MB 合并镜像。也可从 Launcher 的 WUI / SD 卡安装。", 16, MUTED)
    y += 222 + 22
    # Step 4
    y0 = card(130)
    badge(d, 78, y0 + 30, 4, fill=BLUE, r=17, size=20)
    text(d, (108, y0 + 14), "等脚本结束，设备自动重启进入 KeyCmd", 23, INK, bold=True)
    paragraph(d, 108, y0 + 48, "最后看到 device: OK flashed, rebooting 和 result: OK 就表示写入成功。Launcher 已建好 keycmd 槽（0x170000，0x1D0000，<-- BOOT）。", 17, MUTED, maxw=1020, line_h=26)
    y += 130 + 22
    # Step 5
    y0 = card(200)
    badge(d, 78, y0 + 30, 5, fill=GREEN, r=17, size=20)
    text(d, (108, y0 + 14), "验证：屏幕出现 HID 主界面，顶栏显示 KM 和绿点", 23, INK, bold=True)
    paragraph(d, 108, y0 + 48, "看到 HID PASSTHROUGH 就成功了；如果 KeyMod 还没配对，会先显示 Select KeyMod / Pairing，配对后自动进入主界面（详见第 3 节）。", 17, MUTED, maxw=640, line_h=26)
    screenshot(cv, CLEAN + "shot_hid.png", 838, y0 + 14, width=300)
    y += 200 + 22
    # Step 6
    y0 = card(142)
    badge(d, 78, y0 + 30, 6, fill=AMBER, r=17, size=20)
    text(d, (108, y0 + 14), "以后升级 KeyCmd：先重新上电，再覆盖写同一个槽", 23, INK, bold=True)
    cmd_strip(d, 108, y0 + 52, 1020, [
        "python3 launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode overwrite",
    ], size=17)
    text(d, (108, y0 + 104), "--mode overwrite 只替换已有 keycmd 槽（0x170000 不变），不新增槽位，也不动 NVS 里的 WiFi / API Key / 配对信息。", 16, MUTED)
    y += 142 + 20
    cv = cv.crop((0, 0, W, min(y, 1400)))
    save(cv, "fig-06-install-steps-A.png")
def fig07():
    W, H = 1200, 580
    cv, d = canvas(W, H)
    section_head(cv, d, W, "Launcher 启动画面：5 秒窗口怎么用", "只有在“重新上电”时才会看到它；左边是按实机串口输出重绘的示意图", tag="2.2")
    # mock screen
    rrect(d, (54, 132, 514, 376), (10, 14, 24), (71, 85, 105), width=5, r=18)
    f = font(25, True, True)
    for i, ln in enumerate(["Press the button to", "enter the Launcher!"]):
        w = d.textlength(ln, font=f)
        d.text((284 - w / 2, 172 + i * 36), ln, font=f, fill=(226, 232, 240))
    # progress bar
    d.rounded_rectangle((96, 278, 472, 300), radius=10, fill=(30, 41, 59), outline=(71, 85, 105), width=2)
    d.rounded_rectangle((96, 278, 330, 300), radius=10, fill=(56, 189, 248))
    text(d, (96, 314), "5 秒倒计时；串口每 ~0.5 秒重复打印一次", 16, TERM_DIM)
    text(d, (96, 344), "（示意图，非实拍）", 15, (248, 113, 113))

    # cards
    rrect(d, (560, 130, 1156, 292), CARD, BLUE, width=2)
    badge(d, 594, 164, "A", fill=BLUE, r=16, size=18)
    text(d, (624, 148), "5 秒内按任意键（或发送 nav SelPress）", 22, BLUE, bold=True)
    paragraph(d, 586, 190, "进入 Launcher 菜单：列表里用 w/s 选择 App、Enter 启动；也可以用数字键直接选。用 lc_upload.py 上传时脚本会自动替你按这一步，把 5 秒倒计时暂停，避免传到一半自动启动。", 17, MUTED, maxw=550, line_h=26)

    rrect(d, (560, 314, 1156, 476), CARD, GREEN, width=2)
    badge(d, 594, 348, "B", fill=GREEN, r=16, size=18)
    text(d, (624, 332), "什么都不按", 22, GREEN, bold=True)
    paragraph(d, 586, 374, "5 秒后自动启动当前 BOOT 的 App。装好 KeyCmd 后这里就是 keycmd 槽 -> 直接进 KeyCmd。首次烧完 Launcher、还没安装任何 App 时，会停在 Launcher 菜单等你去装。", 17, MUTED, maxw=550, line_h=26)

    rrect(d, (54, 500, 1156, 552), SOFT_AMBER, AMBER, width=2, r=14)
    text(d, (76, 514), "在 KeyCmd 里重启、串口 reboot 或升级引起的复位：不经过 Launcher，直接回到 KeyCmd。", 19, (146, 64, 14), bold=True)
    save(cv, "fig-07-launcher-boot.png")


def fig08():
    W, H = 1200, 660
    cv, d = canvas(W, H)
    section_head(cv, d, W, "一张图看懂两种分区布局（8 MB Flash）", "横条按真实地址比例绘制；地址从 0x000000 到 0x800000（8 MB）", tag="2.3")
    X0, X1 = 70, 1130
    TOTAL = 0x800000
    def sx(addr): return X0 + (X1 - X0) * addr / TOTAL

    def bar(y, title, segs, title_color):
        text(d, (X0, y - 38), title, 23, title_color, bold=True)
        h = 86
        for (a, b, col, lab, tc, sub) in segs:
            xa, xb = sx(a), sx(b)
            d.rectangle((xa, y, xb, y + h), fill=col, outline=(255, 255, 255), width=2)
            if lab:
                f1 = font(20, True)
                f2 = font(14, False, True)
                w1 = d.textlength(lab, font=f1)
                d.text(((xa + xb) / 2 - w1 / 2, y + 16), lab, font=f1, fill=tc)
                if sub:
                    w2 = d.textlength(sub, font=f2)
                    d.text(((xa + xb) / 2 - w2 / 2, y + 48), sub, font=f2, fill=tc)
        return h

    # A bar (official M5Launcher 3.1.0 layout)
    ya = 190
    sys_col = (51, 65, 85)
    bar(ya, "方式 A · 官方 M5Launcher 3.1.0（KeyCmd 装在自动新建的 keycmd 槽）", [
        (0, 0x10000, sys_col, "", (255, 255, 255), ""),
        (0x10000, 0x160000, (37, 99, 235), "app0  Launcher 本体  1.31 MB", (255, 255, 255), "0x10000 - 0x160000"),
        (0x160000, 0x170000, (234, 88, 12), "", (255, 255, 255), ""),
        (0x170000, 0x340000, (5, 150, 105), "keycmd 槽  1.86 MB", (255, 255, 255), "0x170000 - 0x340000"),
        (0x340000, 0x800000, (226, 232, 240), "空闲  4.75 MB", (71, 85, 105), "0x340000 - 0x800000"),
    ], BLUE)
    # callouts for tiny segments
    text(d, (X0, ya + 100), "前 64 KB 系统区：bootloader (32 KB) + 分区表 (3 KB) + nvs (20 KB) + otadata (8 KB)", 16, MUTED)
    arrow(d, (X0 + 22, ya + 96), (sx(0x8000), ya + 90), MUTED, width=2, head=8)
    # coredump callout
    cdx = sx(0x168000)
    arrow(d, (cdx, ya + 146), (cdx, ya + 90), (234, 88, 12), width=2, head=8, dash=5)
    text(d, (cdx - 62, ya + 148), "coredump 64 KB", 15, (194, 65, 12), bold=True)
    # address axis under A
    for addr, lab in [(0x10000, "0x10000"), (0x170000, "0x170000"), (0x340000, "0x340000"), (0x800000, "0x800000")]:
        xx = sx(addr)
        d.line((xx, ya + 86, xx, ya + 94), fill=MUTED, width=2)
        f = font(13, False, True)
        w = d.textlength(lab, font=f)
        anchor_x = min(max(0, xx - w / 2), W - 8 - w)
        d.text((anchor_x, ya + 176), lab, font=f, fill=MUTED)
    text(d, (X0, ya + 204), "实测：KeyCmd 应用 1,860,368 B 对齐到 0x1D0000（1,900,544 B）→ 槽 0x170000..0x340000，剩余 0x4C0000 = 4864 KB 给其他 App。", 15, MUTED)

    # B bar
    yb = 470
    bar(yb, "方式 B · 独立运行（不用 Launcher）", [
        (0, 0x10000, sys_col, "", (255, 255, 255), ""),
        (0x10000, 0x710000, (5, 150, 105), "factory  KeyCmd 固件  7 MB", (255, 255, 255), "0x10000 - 0x710000"),
        (0x710000, 0x800000, (226, 232, 240), "未用 0.94 MB", (71, 85, 105), ""),
    ], GREEN)
    text(d, (X0, yb + 100), "前 64 KB 系统区：bootloader + 分区表 + nvs + phy_init；没有 otadata，开机直接启动 factory", 16, MUTED)
    for addr, lab in [(0x10000, "0x10000"), (0x710000, "0x710000"), (0x800000, "0x800000")]:
        xx = sx(addr)
        d.line((xx, yb + 86, xx, yb + 94), fill=MUTED, width=2)
        f = font(13, False, True)
        w = d.textlength(lab, font=f)
        anchor_x = min(max(0, xx - w / 2), W - 8 - w)
        d.text((anchor_x, yb + 130), lab, font=f, fill=MUTED)
    text(d, (70, 624), "两种布局的 nvs 都在 0x9000（20 KB）：切换/升级只要不擦 NVS，WiFi、API Key、SSH 账号和蓝牙配对都保留。", 16, MUTED)
    cv = cv.crop((0, 0, W, 660))
    save(cv, "fig-08-partitions.png")
def fig09():
    W, H = 1200, 700
    cv, d = canvas(W, H)
    section_head(cv, d, W, "方式 B 手把手：独立运行（不用 M5Launcher）", "适合只跑 KeyCmd 的用户：一步写入、开机直达；代价是不能再同时装其他 Launcher App", tag="2.3")

    x0 = 44
    rrect(d, (x0, 124, 720, 408), CARD, LINE)
    badge(d, x0 + 34, 158, 1, fill=GREEN, r=17, size=20)
    text(d, (x0 + 64, 142), "把合并镜像写到 0x0", 23, INK, bold=True)
    paragraph(d, x0 + 24, 182, "dist/keycmd.bin 是 1,925,904 字节的合并镜像（bootloader + 分区表 + boot_app0 + 应用）：", 16, MUTED, maxw=640, line_h=24)
    cmd_strip(d, x0 + 24, 236, 650, [
        "python3 -m esptool --chip esp32s3 -p <PORT> -b 921600 \\",
        "  write_flash 0x0 dist/keycmd.bin",
    ], size=16)
    text(d, (x0 + 24, 308), "把 <PORT> 换成你的串口名，例如 /dev/cu.usbmodem21101。", 15, MUTED)
    paragraph(d, x0 + 24, 338, "或从源码直接编译上传：PLATFORMIO_CORE_DIR=$PWD/.pio-core .venv/bin/pio run -d cardputer-keymod -e m5stack-cardputer -t upload", 15, MUTED, maxw=640, line_h=23)

    rrect(d, (x0, 428, 720, 556), CARD, LINE)
    badge(d, x0 + 34, 462, 2, fill=GREEN, r=17, size=20)
    text(d, (x0 + 64, 446), "重启，直接进入 KeyCmd", 23, INK, bold=True)
    paragraph(d, x0 + 24, 486, "没有 Launcher 菜单，也不用等 5 秒：上电后先扫描 KeyMod，或直接出现 HID PASSTHROUGH（已配对时约 2 秒回连）。", 17, MUTED, maxw=640, line_h=26)

    rrect(d, (x0, 580, 1156, 660), SOFT_AMBER, AMBER, width=2, r=14)
    text(d, (x0 + 22, 594), "想换回 Launcher？重烧方式 A 第一步的混合镜像即可；", 18, (146, 64, 14), bold=True)
    text(d, (x0 + 22, 624), "会覆盖独立布局，但 NVS 里的配置和配对还在。", 18, (146, 64, 14), bold=True)

    terminal(cv, d, 748, 124, 408, [
        ("$ esptool ... write_flash 0x0", TERM_TXT),
        ("  dist/keycmd.bin", TERM_TXT),
        ("Connecting...", TERM_TXT),
        ("Chip is ESP32-S3 (QFN56)", TERM_TXT),
        ("Writing at 0x00000000... (100%)", TERM_TXT),
        ("Hash of data verified.", TERM_GRN),
        ("Leaving...", TERM_TXT),
        ("Hard resetting via RTS pin...", TERM_TXT),
        ("", TERM_TXT),
        ("(sample output excerpt)", TERM_DIM),
    ], title="方式 B 烧录输出", size=16, pad=18)
    save(cv, "fig-09-install-steps-B.png")


def fig10():
    W, H = 1200, 800
    cv, d = canvas(W, H)
    section_head(cv, d, W, "安装成功的标志：终端输出对照", "左边是成功时应该看到的输出（节选）；如果卡住，看最后一行停在哪一步", tag="2.4")
    lines = [
        ("$ python3 launcher/tools/lc_cmd.py \"partitions\"", TERM_AMB),
        ("== Partition table ==", TERM_DIM),
        ("nvs              type=data subtype=0x02      offset=0x009000 size=0x005000 (20Kb)", TERM_TXT),
        ("otadata          type=data subtype=0x00      offset=0x00E000 size=0x002000 (8Kb)", TERM_TXT),
        ("app0             type=app  subtype=0x20      offset=0x010000 size=0x150000 (1344Kb)", TERM_TXT),
        ("coredump         type=data subtype=0x03      offset=0x160000 size=0x010000 (64Kb)", TERM_TXT),
        ("keycmd           type=app  subtype=ota_0     offset=0x170000 size=0x1D0000 (1856Kb)  <-- BOOT", TERM_GRN),
        ("<free>           offset=0x340000 size=0x4C0000 (4864Kb)", TERM_TXT),
        ("Flash size: 8Mb, free total: 4864Kb", TERM_TXT),
        ("", TERM_TXT),
        ("$ python3 launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode firmware", TERM_AMB),
        ("image dist/keycmd-app.bin: 1860368 bytes; name=KeyCmd mode=firmware", TERM_TXT),
        ("bootscreen seen: True", TERM_TXT),
        ("menu entered, starting upload", TERM_TXT),
        ("device: READY 1860368", TERM_TXT),
        ("  200704/1860368 (6.2s)", TERM_TXT),
        ("  ...", TERM_DIM),
        ("all 1860368 bytes sent in 57.5s; waiting for result...", TERM_TXT),
        ("device: OK flashed, rebooting", TERM_GRN),
        ("result: OK boot log: /tmp/keycmd_boot_after_launcher.log", TERM_GRN),
    ]
    terminal(cv, d, 44, 122, 1112, lines, title="终端 - 安装与验证输出（实机输出节选，默认 40ms/块约 1 分钟）", size=16, pad=20, bar_h=36)
    save(cv, "fig-10-terminal-verify.png")
def fig11():
    W, H = 1200, 830
    cv, d = canvas(W, H)
    section_head(cv, d, W, "连接 KeyMod：从上电到 ready", "已配对时走绿色快路径（约 2 秒）；首次连接多经过一次 Pairing / bonding", tag="3")
    boxes = [
        ("1", "上电自动扫描", "屏幕：Select KeyMod / scanning 0s..；列表显示设备名与信号 dB；配对过的设备带 saved 标记", BLUE, SOFT_BLUE),
        ("2", "Connecting...", "发起 BLE 连接（BLE link to KeyMod）", BLUE, SOFT_BLUE),
        ("3", "Pairing / bonding", "仅首次或配对丢失：显示 passkey 666666（老固件自动改试 000000）", AMBER, SOFT_AMBER),
        ("4", "Setting up GATT", "查服务 FFF0，通知 FFF1，写入 FFF2", VIOLET, SOFT_V),
        ("5", "HID ready", "顶栏显示 KM -55dB + 绿点；可以开始打字", GREEN, SOFT_GREEN),
    ]
    x = 44
    bw, gap = 204, 23
    for i, (n, title, desc, col, bg) in enumerate(boxes):
        rrect(d, (x, 132, x + bw, 318), CARD, col, width=2)
        d.rounded_rectangle((x, 132, x + bw, 132 + 48), radius=16, fill=bg)
        d.rectangle((x, 132 + 32, x + bw, 132 + 48), fill=bg)
        badge(d, x + 24, 156, n, fill=col, r=13, size=16)
        text(d, (x + 46, 146), title, 17, INK, bold=True)
        paragraph(d, x + 12, 190, desc, 14, MUTED, maxw=bw - 24, line_h=21)
        if i < 4:
            arrow(d, (x + bw + 2, 225), (x + bw + gap - 2, 225), col if i != 2 else AMBER, width=3, head=10)
        x += bw + gap
    # fast path note
    rrect(d, (44, 340, 1156, 392), SOFT_GREEN, GREEN, width=2, r=14)
    text(d, (66, 352), "已配对回连：saved 设备一出现就自动连接，跳过第 3 步，直接 Setting up GATT -> HID ready；通常 2 秒左右。", 17, (6, 95, 70), bold=True)

    # screenshots
    screenshot(cv, CLEAN + "shot_scan.png", 68, 424, width=330)
    paragraph(d, 68, 622, "① 扫描列表：w/s 选设备，Enter 连接，R 重扫", 15, MUTED, maxw=330, line_h=22)
    screenshot(cv, CLEAN + "shot_pairing.png", 436, 424, width=330)
    paragraph(d, 436, 622, "② 首次配对：停在 Pairing 是正常现象，等几秒", 15, MUTED, maxw=330, line_h=22)
    # note card
    rrect(d, (800, 420, 1156, 690), CARD, LINE)
    text(d, (822, 434), "连不上时按这个顺序查", 19, INK, bold=True)
    tips = [
        "KeyMod 通电了吗？离 Cardputer 多远？（-70 dB 内较稳）",
        "按 R 重新扫描一轮（约 8 秒）",
        "设备名可能是 KeyMod、KeyMod xxxx 或 BLEdev xxxx",
        "换过 KeyMod / 删过配对？在列表里选它按 Enter 重新配",
        "配对槽满：先在 KeyMod 端清配对，再串口 ~forget 重试",
    ]
    yy = 474
    for t in tips:
        d.ellipse((824, yy + 7, 834, yy + 17), fill=BLUE)
        yy = paragraph(d, 844, yy, t, 14, MUTED, maxw=296, line_h=20) + 6
    text(d, (68, 710), "首次配对时 KeyMod 屏幕只显示配对码，由 Cardputer 自动输入；成功后自动记到 NVS。", 16, MUTED)
    text(d, (68, 740), "配对失败超时约 15 秒：KeyCmd 会断开并回到扫描，串口日志会打印 [km] security timeout。", 16, MUTED)
    cv = cv.crop((0, 0, W, 780))
    save(cv, "fig-11-ble-flow.png")


def fig12():
    W, H = 1200, 800
    cv, d = canvas(W, H)
    section_head(cv, d, W, "五个页面地图：按数字键直达", "按 Fn+Tab 进入菜单后，顶部出现标签栏：1 HID / 2 MACRO / 3 INFO / 4 SSH / 5 AGENT", tag="4")
    items = [
        ("1", "HID 透传", "shot_hid.png", "默认页：键盘直接发给被控主机", BLUE, SOFT_BLUE),
        ("2", "MACRO 宏", "shot_macro.png", "运行内置 / microSD 宏脚本", VIOLET, SOFT_V),
        ("3", "INFO 信息", "shot_info.png", "连接状态、BLE-Eth 能力、媒体键", CYAN, SOFT_CYAN),
        ("4", "SSH 终端", "shot_ssh.png", "通过 KeyMod BLE-Eth 隧道连 shell", GREEN, SOFT_GREEN),
        ("5", "AGENT", "shot_agent.png", "LLM 规划执行 + 语音 + WiFi/LLM 配置", AMBER, SOFT_AMBER),
    ]
    cw, ch, gx, gy = 356, 284, 24, 22
    x0, y0 = 42, 126
    for i, (num, name, shot, desc, col, bg) in enumerate(items):
        r, c = divmod(i, 3)
        x = x0 + c * (cw + gx)
        y = y0 + r * (ch + gy)
        rrect(d, (x, y, x + cw, y + ch), CARD, LINE)
        badge(d, x + 26, y + 24, num, fill=col, r=15, size=18)
        text(d, (x + 50, y + 10), name, 21, INK, bold=True)
        screenshot(cv, CLEAN + shot, x + 10, y + 48, width=336)
        text(d, (x + 14, y + 242), desc, 16, MUTED)
        d.rectangle((x, y, x + cw, y + 5), fill=col)
    # 6th tip card
    r, c = divmod(5, 3)
    x = x0 + c * (cw + gx)
    y = y0 + r * (ch + gy)
    rrect(d, (x, y, x + cw, y + ch), SOFT_AMBER, AMBER, width=2)
    text(d, (x + 18, y + 16), "切换口诀", 21, (146, 64, 14), bold=True)
    # big key
    d.rounded_rectangle((x + 18, y + 58, x + 204, y + 112), radius=12, fill=CARD, outline=AMBER, width=2)
    f = font(26, True, True)
    d.text((x + 36, y + 68), "Fn + Tab", font=f, fill=(146, 64, 14))
    text(d, (x + 216, y + 70), "菜单 <-> HID", 18, (146, 64, 14), bold=True)
    paragraph(d, x + 18, y + 130, "菜单模式下按键只给 KeyCmd 界面用，不会发给被控主机。", 16, (146, 64, 14), maxw=cw - 36, line_h=24)
    paragraph(d, x + 18, y + 190, "想打字给目标机：按 1 或再按一次 Fn+Tab 回到 HID 透传。", 16, (146, 64, 14), maxw=cw - 36, line_h=24)
    save(cv, "fig-12-tabs-map.png")


def fig13():
    W, H = 1200, 690
    cv, d = canvas(W, H)
    section_head(cv, d, W, "鼠标控制：三种进入方式", "Cardputer 带陀螺仪：倾斜机身就能移动被控主机的鼠标指针", tag="5")
    cards = [
        ("①", "按一下 G0：锁存鼠标模式", BLUE, SOFT_BLUE, [
            "按一下机身侧面的 G0 键，屏幕出现 MOUSE LAYER 大字",
            "倾斜机身，陀螺仪带着指针移动",
            "再按一下 G0 退出；按 Fn+Tab 回菜单也会退出",
        ], "Ctrl=左键  Opt=右键  z/x/c=左/右/中键  w/s=滚轮"),
        ("②", "快速双击 G0：指针归中", GREEN, SOFT_GREEN, [
            "连按两下 G0，发送绝对鼠标报告",
            "把指针吸到被控屏幕正中央",
            "Windows 有效；macOS 会忽略绝对坐标（系统行为）",
        ], "不会改变鼠标模式的开关状态"),
        ("③", "按住 Fn+Ctrl / Opt：临时鼠标层", AMBER, SOFT_AMBER, [
            "按住期间：方向键 (; , . /) 移动指针，倾斜机身也能移动",
            "z/x/c 点击，w/s 滚轮",
            "松开按键立即恢复普通打字，不用切换模式",
        ], "适合临时挪一下鼠标指针"),
    ]
    x = 44
    cw = 356
    for num, title, col, bg, steps, foot in cards:
        rrect(d, (x, 130, x + cw, 530), CARD, LINE)
        d.rounded_rectangle((x, 130, x + cw, 214), radius=18, fill=bg)
        d.rectangle((x, 190, x + cw, 214), fill=bg)
        badge(d, x + 30, 164, num, fill=col, r=16, size=18)
        paragraph(d, x + 56, 148, title, 19, INK, maxw=cw - 70, line_h=26, bold=True)
        yy = 236
        for i, st in enumerate(steps, 1):
            badge(d, x + 24, yy + 12, i, fill=col, r=12, size=15)
            yy = paragraph(d, x + 46, yy, st, 16, MUTED, maxw=cw - 62, line_h=24) + 16
        d.line((x + 16, 478, x + cw - 16, 478), fill=LINE, width=2)
        paragraph(d, x + 18, 488, foot, 15, col, maxw=cw - 36, line_h=22, bold=True)
        x += cw + 22
    # bottom gyro
    rrect(d, (44, 548, 1156, 650), CARD, LINE)
    text(d, (66, 562), "灵敏度与方向（在串口控制台输入，写入 NVS，无需重编译）", 19, INK, bold=True)
    cmd_strip(d, 66, 596, 420, ["~gyro sens 14      # 1-100 px/deg, default 14"], size=15)
    cmd_strip(d, 500, 596, 640, ["~gyro inv x        # flip X axis; ~gyro inv y flips Y"], size=15)
    save(cv, "fig-13-mouse-modes.png")


def fig14():
    W, H = 1200, 800
    cv, d = canvas(W, H)
    section_head(cv, d, W, "宏：加载 -> 选择 -> 运行", "Enter 运行选中的宏，运行中有进度条；脚本每行一条，支持延时、按键、鼠标和媒体键", tag="6")
    steps = [
        ("1", "加载", "内置 hello / terminal；插 FAT32 microSD 时自动加载 /macros/*.txt", BLUE),
        ("2", "选择", "Fn+Tab 进菜单，按 2 切到 MACRO；w/s 移动选中项", VIOLET),
        ("3", "运行", "Enter 开始，进度条显示当前步骤；x 随时中止", GREEN),
        ("4", "维护", "l 重新加载脚本；t 运行自检（内置宏是否解析正常）", AMBER),
    ]
    x = 44
    bw, gap = 262, 21
    for i, (n, title, desc, col) in enumerate(steps):
        rrect(d, (x, 126, x + bw, 276), CARD, LINE)
        badge(d, x + 28, 156, n, fill=col, r=15, size=18)
        text(d, (x + 54, 142), title, 21, INK, bold=True)
        paragraph(d, x + 16, 190, desc, 15, MUTED, maxw=bw - 32, line_h=22)
        if i < 3:
            arrow(d, (x + bw + 2, 200), (x + bw + gap - 2, 200), col, width=3, head=10)
        x += bw + gap

    # example card
    rrect(d, (44, 302, 676, 768), CARD, LINE)
    text(d, (66, 318), "示例脚本：打开终端并输入一条命令", 20, INK, bold=True)
    code = [
        ("# open a terminal and type a command", TERM_DIM),
        ("key ctrl+alt+t", TERM_CYAN),
        ("delay 800", TERM_CYAN),
        ("type echo hello from keycmd", TERM_CYAN),
        ("key enter", TERM_CYAN),
    ]
    cmd_strip(d, 64, 358, 590, code, size=18, pad_y=14)
    text(d, (66, 530), "# 开头到行尾是注释（图中第一行）", 15, MUTED)
    paragraph(d, 66, 568, "把这段保存成 microSD 卡上的 /macros/hello.txt，按 l 重新加载后就会出现在列表里。", 16, MUTED, maxw=580, line_h=25)
    paragraph(d, 66, 634, "注意：microSD 读取路径已实现，但尚未在样机上插卡验证；无卡时只用内置宏。", 16, AMBER, maxw=590, line_h=25, bold=True)

    # syntax card
    rrect(d, (700, 302, 1156, 768), CARD, LINE)
    text(d, (722, 318), "常用语法（每行一条）", 20, INK, bold=True)
    rows = [
        ("type <text>", "输入 ASCII 文本"),
        ("key <combo>", "按一个键：key enter、key ctrl+alt+t、key shift+f5"),
        ("down / up <mod>", "按住 / 松开 Ctrl、Shift、Alt、GUI"),
        ("delay <ms>", "等待指定毫秒"),
        ("mouse move <dx> <dy>", "相对移动鼠标"),
        ("mouse click|down|up", "点击 / 按下 / 松开 left、right、middle"),
        ("wheel <n>", "滚轮：正数向上，负数向下"),
        ("media <name>", "volup / voldown / mute / playpause / next / prev / brightup"),
    ]
    yy = 356
    for k, v in rows:
        d.text((722, yy), k, font=font(16, True, True), fill=BLUE)
        text(d, (722, yy + 21), v, 14, MUTED)
        yy += 50
    save(cv, "fig-14-macro-flow.png")


def fig15():
    W, H = 1200, 800
    cv, d = canvas(W, H)
    section_head(cv, d, W, "INFO 页：状态、BLE-Eth 能力与媒体键", "实机截图 + 编号说明；s 查询配对槽位，e 查询 ECM IP / 链路", tag="7")
    sx, sy = 40, 140
    screenshot(cv, CLEAN + "shot_info.png", sx, sy, width=720)
    ys = [124, 160, 196, 232, 268, 356]
    for i, yv in enumerate(ys, 1):
        badge(d, 736, sy + yv, i, fill=BLUE if i < 5 else AMBER, r=15, size=17)
    lx = 806
    items = [
        (1, BLUE, "板型 / 固件 / USB / LED", "KeyMod fw6、USB:ON、LED:- 是 KeyMod 上报的固件版本、被控 USB 状态和指示灯状态。"),
        (2, BLUE, "BLE-Eth 能力四元组", "v1 c2 f246 [Tun SSH Ack Win]：隧道版本、最大连接数、最大分片和四项能力标志。SSH 依赖它，缺少时请升级 KeyMod 固件。"),
        (3, BLUE, "Default target", "保存的默认 SSH 目标地址与端口（如 192.168.20.2:22）；OFF 是当前连接状态。"),
        (4, BLUE, "BLE bond 槽位", "已经占用的配对槽位 / 总数（例如 1 / 8 slot(s) used）。按 s 重新查询；槽满时要在 KeyMod 端清零旧配对。"),
        (5, BLUE, "ECM IP", "按 e 查询 BLE-Eth 网络链路信息；未连接时显示 -。"),
        (6, AMBER, "媒体键", "-/= 音量减/加，0 静音，p 播放/暂停，[/] 上一曲/下一曲，k/j 亮度加/减。"),
    ]
    y = 124
    for n, c, head, body in items:
        badge(d, lx + 15, y + 15, n, fill=c, r=14, size=17)
        text(d, (lx + 40, y + 1), head, 19, INK, bold=True)
        y = paragraph(d, lx + 2, y + 32, body, 15, MUTED, maxw=344, line_h=22) + 14
    text(d, (40, 726), "提示：按 1-5 可以直接切到其他页面；在菜单模式下按这些媒体键只会影响被控主机，不会改 Cardputer 自己的音量。", 16, MUTED)
    save(cv, "fig-15-info-annotated.png")



def fig16():
    W, H = 1200, 840
    cv, d = canvas(W, H)
    section_head(cv, d, W, "SSH 终端：通过 KeyMod 的 BLE-Eth 隧道", "前提：KeyMod 固件支持 BLE-Eth 隧道，被控主机开着 sshd；只支持密码认证", tag="8")
    # top flow
    boxes = [
        ("1", "打开 SSH 页", "按 Fn+Tab 进菜单，再按 4 切到 SSH 标签", BLUE),
        ("2", "填写 4 个字段", "Host / Port / User / Pass；w/s 选，Enter 编辑完成，Fn+Esc 取消", VIOLET),
        ("3", "发起连接", "按 c，或移到 Connect 按 Enter；也可以按 o 先做本地回显测试", GREEN),
    ]
    x = 44
    for n, title, desc, col in boxes:
        rrect(d, (x, 126, x + 358, 236), CARD, LINE)
        badge(d, x + 28, 156, n, fill=col, r=15, size=18)
        text(d, (x + 54, 142), title, 20, INK, bold=True)
        paragraph(d, x + 16, 184, desc, 14, MUTED, maxw=326, line_h=21)
        x += 380
    # status chain
    rrect(d, (44, 252, 1156, 316), CARD, LINE)
    text(d, (66, 268), "连接时顶部状态依次推进：", 17, INK, bold=True)
    states = ["SSH:tunnel...", "SSH:handshake", "SSH:auth", "SSH:opening", "SSH:CONNECTED"]
    xx = 280
    for i, st in enumerate(states):
        f = font(15, True, True)
        w = int(d.textlength(st, font=f)) + 22
        d.rounded_rectangle((xx, 264, xx + w, 298), radius=10, fill=SOFT_GREEN if i == 4 else SOFT_BLUE, outline=GREEN if i == 4 else BLUE, width=2)
        d.text((xx + 11, 271), st, font=f, fill=(6, 95, 70) if i == 4 else BLUE)
        xx += w + 10
        if i < 4:
            arrow(d, (xx - 4, 281), (xx + 8, 281), MUTED, width=2, head=6)
            xx += 14

    # left screenshot
    screenshot(cv, CLEAN + "shot_ssh_local.png", 60, 342, width=360)
    paragraph(d, 60, 554, "SSH 页按 o 进入本地回显终端（不需要 KeyMod）：屏幕 40 列 x 15 行，支持 VT100 / ANSI，可运行 vim、htop。", 15, MUTED, maxw=360, line_h=22)
    rrect(d, (44, 636, 420, 812), CARD, LINE)
    text(d, (66, 650), "本地自测命令（输入后按 Enter）", 17, INK, bold=True)
    for i, (cmd, desc) in enumerate([("help", "显示帮助"), ("status", "查看终端状态"), ("clear", "清屏"), ("echo <text>", "回显一行文本")]):
        yy = 684 + i * 30
        d.text((66, yy), cmd, font=font(15, True, True), fill=BLUE)
        text(d, (200, yy), desc, 15, MUTED)
    text(d, (66, 792), "按 Fn+Esc 关闭并返回 SSH 表单", 14, MUTED)

    # right card
    rrect(d, (444, 332, 1156, 812), CARD, LINE)
    text(d, (466, 346), "终端里怎么操作", 19, INK, bold=True)
    rows = [
        ("普通按键", "直接发给远端 shell"),
        ("Ctrl+]", "隐藏终端视图，但保持会话"),
        ("Fn+Esc", "取消连接 / 关闭并返回表单"),
        ("Opt+↑/↓ 或 Opt+w/s", "逐行滚动回看（右侧有琥珀色滚动条）"),
        ("Opt+←/→ 或 Opt+a/d", "翻页"),
        ("Opt+Enter", "回到最新；有新输出也会自动回到底部"),
        ("Fn+Opt", "切换 Opt 模式：scroll（默认）<-> remote，顶栏显示 O>R"),
    ]
    yy = 388
    for k, v in rows:
        f = font(15, True, False) if any(ord(c) > 127 for c in k) or any(c in k for c in "↑↓←→") else font(15, True, True)
        w = int(d.textlength(k, font=f)) + 22
        d.rounded_rectangle((466, yy, 466 + w, yy + 30), radius=8, fill=SOFT_BLUE, outline=BLUE, width=1)
        d.text((477, yy + 6), k, font=f, fill=BLUE)
        paragraph(d, 486 + w, yy + 4, v, 15, INK, maxw=1156 - (486 + w) - 14, line_h=22)
        yy += 46
    d.line((466, 722, 1134, 722), fill=LINE, width=2)
    text(d, (466, 734), "填表说明", 17, INK, bold=True)
    paragraph(d, 466, 764, "默认 Host 192.168.20.2 / Port 22 / User root / Pass 空；填好自动保存到 NVS。密码明文保存；Opt 模式重启后恢复为 scroll。", 14, MUTED, maxw=670, line_h=21)
    save(cv, "fig-16-ssh-flow.png")


def fig17():
    W, H = 1200, 700
    cv, d = canvas(W, H)
    section_head(cv, d, W, "Agent：从一句话到执行结果", "你给任务 -> 模型返回 JSON 计划 -> 你批准 -> KeyCmd 逐步执行 -> 汇总", tag="9")
    boxes = [
        ("1", "输入任务", "选 Task 按 Enter 打字（Enter 完成）；或按 m 用语音输入", BLUE, SOFT_BLUE),
        ("2", "规划", "按 p 或选 Plan with LLM；全屏显示模型返回（流式 JSON）", VIOLET, SOFT_V),
        ("3", "Plan 页", "显示来源和最多 8 步；Enter/y 批准，n 取消，v 看原始回复", AMBER, SOFT_AMBER),
        ("4", "执行", "逐步执行并显示状态：type / macro / ssh / ping", CYAN, SOFT_CYAN),
        ("5", "汇总", "Summary: N/M OK + 模型总结；Enter 新任务，c 进 LLM 配置", GREEN, SOFT_GREEN),
    ]
    x = 44
    bw, gap = 204, 23
    for i, (n, title, desc, col, bg) in enumerate(boxes):
        rrect(d, (x, 126, x + bw, 306), CARD, col, width=2)
        d.rounded_rectangle((x, 126, x + bw, 174), radius=16, fill=bg)
        d.rectangle((x, 158, x + bw, 174), fill=bg)
        badge(d, x + 24, 150, n, fill=col, r=13, size=16)
        text(d, (x + 46, 140), title, 18, INK, bold=True)
        paragraph(d, x + 12, 186, desc, 14, MUTED, maxw=bw - 24, line_h=21)
        if i < 4:
            arrow(d, (x + bw + 2, 216), (x + bw + gap - 2, 216), col, width=3, head=10)
        x += bw + gap

    # left card step types
    rrect(d, (44, 336, 588, 662), CARD, LINE)
    text(d, (68, 352), "四种步骤类型", 20, INK, bold=True)
    types = [
        ("type", "用 HID 键盘直接打字", BLUE, SOFT_BLUE),
        ("macro", "运行一个宏（见第 6 节）", VIOLET, SOFT_V),
        ("ssh", "在已连接的 SSH shell 里执行命令（未连接会报错跳过）", GREEN, SOFT_GREEN),
        ("ping", "网络探测", AMBER, SOFT_AMBER),
    ]
    yy = 398
    for name, desc, col, bg in types:
        w, _ = pill(d, 66, yy, name, 16, col, bg, bold=True, mono=True)
        paragraph(d, 66 + w + 16, yy + 4, desc, 16, MUTED, maxw=566 - w - 30, line_h=23)
        yy += 58
    text(d, (68, 630), "Plan 页和完成页按 v 可以打开原始回复查看器。", 14, MUTED)

    # right card fallback & shortcuts
    rrect(d, (612, 336, 1156, 662), CARD, LINE)
    text(d, (636, 352), "容错与快捷操作", 20, INK, bold=True)
    rows = [
        ("local fallback", "模型回复出错或连不上时，退回本地规则规划器并在页面标注，不会卡死；按 v 可看具体错误。"),
        ("流式显示", "规划中边收边把 JSON 渲染成 [plan] 标题 + 步骤；WiFi 直连模式收完整回复后一次显示。"),
        ("v", "打开 / 关闭原始回复查看器（w/s 滚动，Fn+Esc 返回）。"),
        ("Enter / c", "完成后 Enter 开始新任务；c 直接进入 LLM 配置。"),
    ]
    yy = 398
    for k, v in rows:
        f = font(15, True, False) if any(ord(c) > 127 for c in k) else font(15, True, True)
        w = int(d.textlength(k, font=f)) + 20
        d.rounded_rectangle((636, yy, 636 + w, yy + 30), radius=8, fill=SOFT_AMBER, outline=AMBER, width=1)
        d.text((646, yy + 6), k, font=f, fill=(146, 64, 14))
        yy = paragraph(d, 652 + w, yy + 3, v, 15, MUTED, maxw=1156 - (652 + w) - 14, line_h=22) + 14
    save(cv, "fig-17-agent-flow.png")


def fig18():
    W, H = 1200, 780
    cv, d = canvas(W, H)
    section_head(cv, d, W, "Agent 的联网路径与 6 个配置字段", "有 WiFi 就直接连（优先）；没有 WiFi 就走 USB 桥接（兜底）", tag="9.3")

    # left wifi card
    rrect(d, (44, 124, 590, 402), CARD, BLUE, width=2)
    d.rounded_rectangle((44, 124, 590, 178), radius=16, fill=SOFT_BLUE)
    d.rectangle((44, 158, 590, 178), fill=SOFT_BLUE)
    text(d, (66, 136), "WiFi 直连（优先）", 22, BLUE, bold=True)
    items = [("Cardputer-Adv", 66), ("WiFi 路由器", 230), ("LLM / STT", 408)]
    for name, xx in items:
        rrect(d, (xx, 198, xx + 140, 256), CARD, BLUE, width=2, r=12)
        paragraph(d, xx + 8, 210, name, 16, INK, maxw=124, line_h=20, bold=True)
    arrow(d, (210, 227), (226, 227), BLUE, width=3, head=9)
    arrow(d, (374, 227), (404, 227), BLUE, width=3, head=9)
    paragraph(d, 66, 274, "设备自己发 HTTPS 请求，不需要电脑。在 WiFi config 填 SSID / Password 并 Save & connect，保存后立即生效，以后每次开机自动连接。规划和语音转写都走这条路径。", 15, MUTED, maxw=500, line_h=23)
    text(d, (66, 374), "WiFi 配置入口：Agent 输入页第 5 行 WiFi config", 14, BLUE, bold=True)

    # right usb card
    rrect(d, (610, 124, 1156, 402), CARD, GREEN, width=2)
    d.rounded_rectangle((610, 124, 1156, 178), radius=16, fill=SOFT_GREEN)
    d.rectangle((610, 158, 1156, 178), fill=SOFT_GREEN)
    text(d, (632, 136), "USB 桥接（兜底）", 22, GREEN, bold=True)
    items = [("Cardputer-Adv", 632), ("电脑 llm_bridge.py", 794), ("LLM / STT", 976)]
    for name, xx in items:
        rrect(d, (xx, 198, xx + 140, 256), CARD, GREEN, width=2, r=12)
        paragraph(d, xx + 8, 206, name, 14, INK, maxw=124, line_h=20, bold=True)
    arrow(d, (774, 227), (790, 227), GREEN, width=3, head=9)
    arrow(d, (936, 227), (972, 227), GREEN, width=3, head=9)
    paragraph(d, 632, 274, "WiFi 未配置、SSID 留空保存（等于关闭 WiFi）或连不上时使用。电脑上运行桥接脚本，由电脑真正发请求；只有 USB 桥模式有逐字流式输出。", 15, MUTED, maxw=500, line_h=23)
    cmd_strip(d, 632, 356, 500, ["python3 cardputer-keymod/tools/llm_bridge.py --port <PORT>"], size=14)

    # fields card
    rrect(d, (44, 424, 1156, 760), CARD, LINE)
    text(d, (66, 438), "LLM config 六个字段（w/s 选择，Enter 编辑/保存，改完选 [ Save & back ]；Fn+Esc 还原）", 18, INK, bold=True)
    fields = [
        ("API URL", "OpenAI 兼容 chat/completions 地址；保持 mock = 本地模拟、不联网"),
        ("Model", "模型名，如 deepseek-… / gpt-…"),
        ("API Key", "对话模型 API Key（显示为星号）"),
        ("STT URL", "语音转写地址；留空显示 (auto)：自动把 /chat/completions 换成 /audio/transcriptions"),
        ("STT Model", "留空默认 whisper-1；也可填 FunAudioLLM/SenseVoiceSmall 等"),
        ("STT Key", "留空显示 (use API Key)：复用对话 API Key"),
    ]
    x0s = [66, 612]
    for i, (name, desc) in enumerate(fields):
        r, c = divmod(i, 2)
        x = x0s[c]
        y = 480 + r * 86
        rrect(d, (x, y, x + 524, y + 74), (248, 250, 252), LINE, width=1, r=10)
        d.text((x + 14, y + 10), name, font=font(17, True, True), fill=BLUE)
        paragraph(d, x + 14, y + 36, desc, 14, MUTED, maxw=496, line_h=20)
    save(cv, "fig-18-agent-config.png")


def fig19():
    W, H = 1200, 500
    cv, d = canvas(W, H)
    section_head(cv, d, W, "语音输入：说一句话，自动填任务并开始规划", "不需要键盘输入长句；单次最长 12 秒，识别文本会自动填入 Task 并直接规划", tag="9.5")
    steps = [
        ("1", "按 m 开始录音", "在 Agent 输入页按 m，或选 Voice input (mic) 后按 Enter。", AMBER),
        ("2", "Listening...", "屏幕显示红色 Listening...、已录时长 X.Xs / 12s 和音量电平条；对着麦克风清楚说话。", RED),
        ("3", "停止并转写", "按 Enter 或 m 停止（12 秒自动停），Fn+Esc 取消；显示 Transcribing...，底部标明走 wifi 还是 usb。", CYAN),
        ("4", "自动填 Task", "自动填入 Task 字段", BLUE),
        ("5", "自动规划", "直接进入规划，显示 Plan 页等你批准。", GREEN),
    ]
    x = 44
    bw, gap = 204, 23
    for i, (n, title, desc, col) in enumerate(steps):
        rrect(d, (x, 126, x + bw, 344), CARD, LINE)
        badge(d, x + 26, 156, n, fill=col, r=14, size=17)
        text(d, (x + 48, 142), title, 18, INK, bold=True)
        paragraph(d, x + 14, 188, desc, 14, MUTED, maxw=bw - 28, line_h=21)
        if i < 4:
            arrow(d, (x + bw + 2, 230), (x + bw + gap - 2, 230), col, width=3, head=10)
        x += bw + gap
    rrect(d, (44, 364, 1156, 478), CARD, LINE)
    text(d, (66, 376), "出错时看这里", 18, INK, bold=True)
    paragraph(d, 66, 406, "识别为空或失败：回到输入页并提示，重新按 m 即可。  HTTP 401 / Token is invalid：STT Key 失效，到 LLM config 重填 STT Key。", 15, MUTED, maxw=1060, line_h=23)
    paragraph(d, 66, 436, "底栏 wifi = 走 WiFi 直连（需要 WiFi 已连）；usb = 走主机桥（需要电脑运行 llm_bridge.py）。麦克风增益已调高，正常距离说话即可。", 15, MUTED, maxw=1060, line_h=23)
    save(cv, "fig-19-voice-flow.png")



def fig20():
    W, H = 1200, 620
    cv, d = canvas(W, H)
    section_head(cv, d, W, "固件升级与恢复", "两种安装方式各有一条升级路线；都不会擦 nvs，所以设置和配对保留", tag="10")

    # A card
    rrect(d, (44, 124, 588, 438), CARD, BLUE, width=2)
    d.rounded_rectangle((44, 124, 588, 178), radius=16, fill=SOFT_BLUE)
    d.rectangle((44, 158, 588, 178), fill=SOFT_BLUE)
    text(d, (66, 136), "方式 A · 带 M5Launcher（官方 3.1.0）升级", 22, BLUE, bold=True)
    a_steps = [
        "重新上电（拔插 USB-C）让 Launcher 启动画面出现。",
        "运行覆盖上传命令（只替换 keycmd 槽）：",
        "看到 OK flashed, rebooting 后自动重启回 KeyCmd（槽 0x170000 不变）。",
    ]
    yy = 192
    for i, st in enumerate(a_steps, 1):
        badge(d, 72, yy + 12, i, fill=BLUE, r=12, size=15)
        yy = paragraph(d, 94, yy, st, 15, MUTED, maxw=470, line_h=22) + 8
        if i == 2:
            yy += cmd_strip(d, 94, yy, 470, ["python3 launcher/tools/lc_upload.py \\", "  dist/keycmd-app.bin --name KeyCmd \\", "  --mode overwrite"], size=13, pad_x=12, pad_y=8) + 14

    # B card
    rrect(d, (612, 124, 1156, 438), CARD, GREEN, width=2)
    d.rounded_rectangle((612, 124, 1156, 178), radius=16, fill=SOFT_GREEN)
    d.rectangle((612, 158, 1156, 178), fill=SOFT_GREEN)
    text(d, (634, 136), "方式 B · 独立版升级", 22, GREEN, bold=True)
    b_steps = [
        "重新把新的合并镜像烧到 0x0（或从源码 pio run -t upload）：",
        "重启后直接进入 KeyCmd，没有等待画面。",
    ]
    yy = 192
    for i, st in enumerate(b_steps, 1):
        badge(d, 640, yy + 12, i, fill=GREEN, r=12, size=15)
        yy = paragraph(d, 662, yy, st, 15, MUTED, maxw=470, line_h=22) + 8
        if i == 1:
            yy += cmd_strip(d, 662, yy, 470, ["python3 -m esptool --chip esp32s3 -p <PORT> \\", "  -b 921600 write_flash 0x0 dist/keycmd.bin"], size=13, pad_x=12, pad_y=8) + 14
    paragraph(d, 662, 356, "注意：/dev/cu.usbmodem21101 默认端口；其他系统换成 ttyACM* 或 COMx。", 14, MUTED, maxw=470, line_h=21)

    # bottom notes
    rrect(d, (44, 460, 1156, 594), SOFT_AMBER, AMBER, width=2, r=14)
    text(d, (66, 474), "配置保留：两种升级都不擦 nvs（0x9000，20 KB），WiFi / LLM / SSH / 配对 PIN / BLE bond 都还在。", 17, (146, 64, 14), bold=True)
    text(d, (66, 510), "忘记 KeyMod 配对：在串口控制台输入 ~forget（或清除 KeyMod 端配对后重新扫描）。", 17, (146, 64, 14), bold=True)
    text(d, (66, 546), "不推荐：esptool 直接写 keycmd 槽（当前 0x170000），会绕过 Launcher 的槽位登记和蓝牙配对保管。", 17, (146, 64, 14), bold=True)
    save(cv, "fig-20-upgrade.png")
def fig21():
    W, H = 1200, 800
    cv, d = canvas(W, H)
    section_head(cv, d, W, "常见问题：按症状找答案", "左边是现象，右边是处理步骤；大多数问题都能在 1 分钟内定位", tag="12")
    items = [
        ("打字没反应，按键变成在选菜单？", "你在菜单模式。按 1（或 Fn+Tab）回到 HID 透传；再确认顶栏显示 KM -xxdB 且绿点亮起（KeyMod 已连接）。", BLUE),
        ("扫描不到 KeyMod？", "确认 KeyMod 已插好通电、在附近；按 R 重扫约 8 秒。列表里设备名可能是 KeyMod、KeyMod xxxx 或 BLEdev xxxx。", BLUE),
        ("配对总是失败？", "KeyCmd 会自动试 666666 和 000000。若 KeyMod 配对槽已满或有残留旧配对：先在 KeyMod 端清除，再串口 ~forget 重试。", AMBER),
        ("SSH 提示 no BLE-Eth 或 0xD0？", "KeyMod 固件不支持 BLE-Eth 隧道，请升级 KeyMod 固件。也可以先按 o 做本地回显测试，确认 Cardputer 终端本身正常。", GREEN),
        ("Agent 显示 mock 或 local fallback？", "默认 URL=mock 是本地模拟器、不联网；去 LLM config 填真实 API URL / Model / API Key 并保存。请求失败会退回本地规则，按 v 看错误。", AMBER),
        ("语音识别不出来？", "靠近麦克风说、单次不超过 12 秒；看底栏是 wifi 还是 usb，usb 模式需要电脑运行 llm_bridge.py；提示 401 / Token invalid 就更新 STT Key。", AMBER),
        ("看不到 M5Launcher 启动画面？", "Launcher 画面只在重新上电（插拔 USB-C / 关开电源）时出现 5 秒；在 KeyCmd 里重启直接回去。别把独立版 7 MB 镜像写到 0x0。", BLUE),
        ("鼠标指针不动 / 方向不对？", "需要进入鼠标层（按 G0，或按住 Fn+Ctrl / Opt）并倾斜机身；方向不对用 ~gyro inv x 或 ~gyro inv y 翻转；双击 G0 归中在 macOS 无效。", GREEN),
        ("设置会丢吗？安全吗？", "WiFi、LLM/STT、SSH 账号、配对 PIN、BLE 配对都存在 NVS，重启和换固件都不丢；但 API Key、WiFi 密码、SSH 密码是明文存在 NVS，请保管好设备。", RED),
        ("还是不行？", "用串口工具以 115200 打开 USB-C 串口看日志： [km] 蓝牙 / [wifi] 网络 / [llm] 模型 / [boot] 启动。或运行 ~mem、~wifi、U、i、g 查看状态。", VIOLET),
    ]
    cw, ch, gx, gy = 544, 116, 24, 16
    x0, y0 = 44, 124
    for i, (sym, fix, col) in enumerate(items):
        r, c = divmod(i, 2)
        x = x0 + c * (cw + gx)
        y = y0 + r * (ch + gy)
        rrect(d, (x, y, x + cw, y + ch), CARD, LINE)
        d.rectangle((x, y + 10, x + 6, y + ch - 10), fill=col)
        text(d, (x + 22, y + 10), sym, 18, INK, bold=True)
        paragraph(d, x + 22, y + 40, fix, 14, MUTED, maxw=cw - 40, line_h=20)
    cv = cv.crop((0, 0, W, 124 + 5 * (ch + gy) + 10))
    save(cv, "fig-21-troubleshoot.png")


def fig22():
    W, H = 1200, 940
    cv, d = canvas(W, H)
    section_head(cv, d, W, "一页速查卡（建议截图保存）", "按键写在左边蓝色胶囊里，右边是作用；组合键先按住前面的键，再按最后的键", tag="13")

    def group(x, y, w, title, rows, col=BLUE, bg=SOFT_BLUE, row_h=34):
        h = 50 + len(rows) * row_h + 10
        rrect(d, (x, y, x + w, y + h), CARD, LINE)
        d.rounded_rectangle((x, y, x + w, y + 42), radius=16, fill=bg)
        d.rectangle((x, y + 26, x + w, y + 42), fill=bg)
        text(d, (x + 18, y + 8), title, 19, col, bold=True)
        yy = y + 52
        for k, v in rows:
            f = font(14, True, False) if any(ord(c) > 127 for c in k) or any(c in k for c in "↑↓←→") else font(14, True, True)
            kw = int(d.textlength(k, font=f)) + 18
            d.rounded_rectangle((x + 16, yy, x + 16 + kw, yy + 26), radius=7, fill=bg, outline=col, width=1)
            d.text((x + 25, yy + 4), k, font=f, fill=col)
            text(d, (x + 30 + kw, yy + 3), v, 15, INK)
            yy += row_h
        return h

    xl, xr, cw = 44, 612, 544
    y = 124
    y += group(xl, y, cw, "通用操作", [
        ("Fn+Tab", "菜单 <-> HID 透传切换"),
        ("1 / 2 / 3 / 4 / 5", "切页：HID / 宏 / 信息 / SSH / Agent"),
        ("w / s", "上下选择（方向键同效）"),
        ("Enter", "确认 / 进入编辑 / 完成"),
        ("Fn+Esc", "取消编辑 / 关闭 / 返回"),
        ("Backspace", "删除字符"),
    ]) + 16
    y += group(xl, y, cw, "HID 与鼠标", [
        ("G0", "按一下：开/关鼠标模式；快速双击：指针归中"),
        ("按住 Fn+Ctrl 或 Opt", "临时鼠标层（松开恢复打字）"),
        ("Ctrl / Opt", "鼠标左键 / 右键（鼠标模式下）"),
        ("z / x / c", "左 / 右 / 中键（鼠标模式下）"),
        ("w / s", "滚轮上 / 下（鼠标模式下）"),
    ], col=GREEN, bg=SOFT_GREEN) + 16
    y += group(xl, y, cw, "宏（MACRO 页）", [
        ("Enter", "运行选中的宏"),
        ("x", "中止正在运行的宏"),
        ("l", "重新加载 microSD 脚本"),
        ("t", "运行自检"),
    ], col=VIOLET, bg=SOFT_V)

    y = 124
    y += group(xr, y, cw, "SSH 终端", [
        ("c", "连接（或移到 Connect 按 Enter）"),
        ("o", "本地回显自测（不需要 KeyMod）"),
        ("Ctrl+]", "隐藏终端（会话保持）"),
        ("Fn+Esc", "关闭会话并返回表单"),
        ("Opt+↑/↓ 或 Opt+w/s", "逐行滚动回看"),
        ("Opt+←/→ 或 Opt+a/d", "翻页；Opt+Enter 回到最新"),
        ("Fn+Opt", "切换 scroll <-> remote（顶栏 O>R）"),
    ], col=GREEN, bg=SOFT_GREEN) + 16
    y += group(xr, y, cw, "Agent 与语音", [
        ("p", "用 LLM 规划任务"),
        ("m", "语音输入（最长 12 秒，Enter 停止）"),
        ("Enter / y", "批准 Plan 并执行；n 取消"),
        ("v", "查看模型原始回复"),
        ("c", "进入 LLM 配置（完成后也可按）"),
        ("Enter", "完成后开始新任务"),
    ], col=AMBER, bg=SOFT_AMBER) + 16
    y += group(xr, y, cw, "配置页（LLM / WiFi）", [
        ("w / s", "选择字段"),
        ("Enter", "编辑 / 保存；最后选 [ Save & back ]"),
        ("Fn+Esc", "取消修改并还原"),
    ], col=BLUE, bg=SOFT_BLUE)
    save(cv, "fig-22-cheatsheet.png")


def fig23():
    W, H = 1200, 600
    cv, d = canvas(W, H)
    section_head(cv, d, W, "串口控制台：调试、脚本注入与截图（高级）", "用任意串口工具打开 Cardputer 的 USB-C 虚拟串口，115200 8N1；普通使用可以忽略", tag="11")
    terminal(cv, d, 44, 126, 640, [
        ("> ~mem", TERM_AMB),
        ("[mem] now heap=87672 total=299340 freeInt=87672", TERM_TXT),
        ("  largest=36852 minfree=52668 alloc=200980 dma_free=79912", TERM_TXT),
        ("[wifi] on=1 gotip=1 disc=1 rssi=-33 up=148s", TERM_TXT),
        ("[cmd] ~ ready=1", TERM_TXT),
        ("", TERM_TXT),
        ("> ~shot", TERM_AMB),
        ("<<FBDUMP8 240 135 8 ... <<FBEND   (screen dump)", TERM_DIM),
    ], title="电脑串口终端 - 实际输出节选", size=15, pad=18, bar_h=34)
    # screenshot command card
    rrect(d, (44, 376, 684, 470), CARD, LINE)
    text(d, (66, 390), "导出屏幕为 PNG", 18, INK, bold=True)
    cmd_strip(d, 66, 420, 596, ["python3 tools/cardputer_bench.py shot /tmp/screen.png"], size=16)
    paragraph(d, 44, 490, "主机写串口时建议 dtr=False, rts=False 打开端口；~shot 渲染当前页面并经串口回传 115200 字节 RGB565 帧缓冲。", 15, MUTED, maxw=640, line_h=22)

    # commands card
    rrect(d, (708, 126, 1156, 590), CARD, LINE)
    text(d, (730, 140), "常用单字符 / ~ 命令", 19, INK, bold=True)
    rows = [
        ("i", "连接 / 配对 / ECM 信息"),
        ("j", "SSH 状态"),
        ("U", "LLM / STT 配置与模式（不打印密钥）"),
        ("R", "断开并重新扫描 KeyMod"),
        ("b", "运行内置 hello 宏"),
        ("o", "离线终端自测（本地回显）"),
        ("S", "打印 microSD 状态和宏列表"),
        ("M", "切换 SSH 的 Opt 模式（等同 Fn+Opt）"),
        ("~mem", "打印内存 / 堆信息"),
        ("~shot", "导出当前屏幕帧缓冲（配合工具存 PNG）"),
        ("~wifi", "查看状态；~wifi off 关闭 WiFi"),
        ("~forget", "清除本机与 KeyMod 的蓝牙配对"),
        ("~gyro sens <1-100>", "设灵敏度；~gyro inv x|y 翻转轴"),
        ("~enter / ~fn+tab", "模拟按键（单键或组合键）"),
    ]
    yy = 178
    for k, v in rows:
        d.text((730, yy), k, font=font(14, True, True), fill=BLUE)
        text(d, (896, yy), v, 14, MUTED)
        yy += 28
    save(cv, "fig-23-serial-console.png")


if __name__ == "__main__":
    want = sys.argv[1:] or ["fig01", "fig02", "fig03", "fig04", "fig05"]
    for w in want:
        globals()[w]()
