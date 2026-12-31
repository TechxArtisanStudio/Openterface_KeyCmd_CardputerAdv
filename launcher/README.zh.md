# Cardputer-Adv 上的 M5Launcher：官方 3.1.0 路径（推荐）+ 可选的自定义 4 MB 构建

*语言：**中文** | [English](README.md)*

## 推荐：原厂 M5Launcher 3.1.0 —— 不需要自定义 Launcher（2026-12-29 验证）

原厂 Launcher 的 `app0` 槽（`0x150000`，1.31 MB）只放 Launcher 本身。安装的应用由 Launcher 在空闲 flash 区按需创建 OTA 槽（`launcherPartitionCreateOtaApp` / `launcherSelectInstallLayout`），所以 1.86 MB 的 KeyCmd app 完全装得下。

在 Cardputer-Adv（8 MB）上验证过的步骤：

1. 把官方 `Launcher-m5stack-cardputer.bin`（3.1.0 发行版，1,386,928 B，sha256 `5f3f74c8…ecb25a`）烧到 `0x0`。要保留已有 NVS 设置，请分开写 `0x0..0x9000`（bootloader + 分区表）和 `0x10000..`（app）；合并镜像在 NVS 区域是 `0xFF`，整文件盲写 `0x0` 会把它清掉。
2. 在 Launcher 启动画面（`Press the button to enter the Launcher!`）安装纯 app 镜像：

```sh
.venv/bin/python launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode firmware
# 以后升级，同一槽：
.venv/bin/python launcher/tools/lc_upload.py dist/keycmd-app.bin --name KeyCmd --mode overwrite
```

Launcher 的 WUI 或 SD 卡安装也用同一个 `keycmd-app.bin`（WUI 页面已在 2026-12-31 实机打开过：HTTP 200，登录 `admin` / `launcher`；通过它浏览器上传和 SD 卡安装未实测——没插 SD 卡）。

也可以在线安装：KeyCmd v1.0.0 已进入 Launcher 在线目录（OTA 菜单搜 `KeyCmd`），数据来自 LauncherHub（fid `2138449841549950978`）。LauncherHub 存的是合并的 M5Burner 镜像，标注 app 偏移 `0x10000`、大小 1,774,048 B，Launcher 会自行从中提取 app——不需要线缆或 SD 卡。2026-12-31 已在样机上实测（见下面「LauncherHub OTA」一节）。

观察到的结果：

| 项目 | 结果 |
| --- | --- |
| Launcher 版本 | `Launcher 3.1.0` |
| 默认布局 | `app0` 0x10000/0x150000，`coredump` 0x160000/0x10000，空闲 0x170000..0x800000（6720 KB） |
| 安装后 | `keycmd` `app/ota_0` @ `0x170000`，标记 `<-- BOOT`。2026-12-29 用当时的 1,860,368 B 镜像测得大小 `0x1D0000`（1856 KB，空闲 `0x340000..0x800000` = 4864 KB）；v1.0.0 默认版 1,774,048 B 全新安装的槽是 `0x1C0000`（1792 KB，空闲 `0x330000..0x800000` = 4928 KB），见下表 |
| 槽内容 | 与 `dist/keycmd-app.bin` 逐字节一致（v1.0.0：`1c593036…1b6aed`；2026-12-29 旧镜像为 `dffe3ee8…495b43b`） |
| otadata | 指向 `ota_0`，表项与之前自定义布局状态相同 |
| NVS | 所有 `kmcomp` 项完好（WiFi SSID/密码、LLM/STT URL+Key、SSH 主机）；Launcher 新增了 `l_apps/keycmd*`、`l_bonds/owner=keycmd`、`launcher/last_app=KeyCmd` |
| KeyCmd 启动 | `[km] ready rssi=-58 mtu=247`，`bonding done ok=1`（无需重新配对），WiFi `got_ip <bench-ip> rssi=-32`，堆约 88 KB，`frames` 递增且 `txerr=0` |
| 升级（`--mode overwrite`） | 复用 `0x170000` 的同一个槽（不产生重复分区），内容再次与 `keycmd-app.bin` 一致，KeyCmd 重启后绑定 + WiFi 都在 |
| 串口上传速度 | 默认 `--pace-ms 40` 在官方 3.1.0 上耗时 57.5 s，没有看门狗复位 |
| 主机侧注意点 | 收到 `READY` 后要等 `--start-delay-ms 3000`（现为默认）再发第一块：0 ms 或 1.5 s 时设备回 `ERR Stream read timeout` 并丢数据；3.0 s 稳定可用。 |

说明：
- 用 `keycmd-app.bin`（纯 app）。**不要**通过 Launcher 安装 `dist/keycmd.bin`（合并的 7 MB factory 镜像）：它带自己的 bootloader + 分区表，只用于独立 USB 烧写。
- 进 Launcher 菜单需要开机/深睡复位；普通复位（USB 串口、看门狗、`reboot`）直接启动选中的应用。
- 官方 3.1.0 的串口上传即使在 57 s 也没触发任务看门狗（下面的补丁 0002 只对我们用 KeyCmd platform 配置自建的 Launcher 需要，那种情况下同样的上传约 30 s 就会触发）。
- 之前自定义布局的旧数据可能留在新的空闲区（例如旧的 `0x420000` 槽）；Launcher 会忽略未分区的字节，新槽会覆盖它们。

## LauncherHub OTA 安装（2026-12-31 实机验证）

在样机上烧入原厂官方 M5Launcher 3.1.0（`Launcher-m5stack-cardputer.bin`，1,386,928 B，sha256 `5f3f74c8…ecb25a`），只写 `0x0..0x9000` + `0x10000..`（NVS 区 `0x9000..0xE000` 未动），此时是一个没有安装任何应用的干净 Launcher。KeyCmd v1.0.0 完全通过设备上的 OTA 菜单安装，只用 Launcher 串口控制台驱动（`nav` + 按日志关键字同步，没有再用线刷写 KeyCmd）：

1. 启动画面 → `SelPress` → 菜单（没插 SD 卡，第一项就是 `OTA`）。
2. `OTA` → LauncherHub 列表（默认 `order_by=downloads`，472 条，KeyCmd 排得很靠后）→ `[Refine Search]` → `Order by latest` → KeyCmd 是第 3 项（index 3）→ `SelPress`。
3. 详情请求 `getInfo: GET ok status=200 bytes=635` → `SelPress` → `OTA Install`。
4. 安装日志：`Display Red Stripe: Installing FW` → `HTTP install 1774048 bytes, stream` → `Writing table` → `Setting boot` → `BLE bonds: ?(5) -> keycmd` → `App registry: save label=keycmd name=KeyCmd fat= spiffs= appNum=35787186 source=KeyCmd.1.0.0.bin ok=1` → `Restarting` → `rst:0xc (RTC_SW_CPU_RST),boot:0x2b` → `[boot] Turned on because (1= POWERON_RESET or 5==ESP_RST_DEEPSLEEP) --> 12` → `[boot] KeyCmd v1.0.0 (default build)`。从点 `OTA Install` 到 KeyCmd 启动约 31 s。

观察到的结果：

| 项目 | 结果 |
| --- | --- |
| Launcher | `Launcher 3.1.0`（原厂官方版），默认分区表 `app0` 0x10000/0x150000、`coredump` 0x160000/0x10000、空闲 0x170000..0x800000 |
| Launcher 控制台配网 | `wifi connect <ssid> <pass>` → `OK connected to <ssid>, ip=<bench-ip>`；Launcher WUI 也起来了，`GET http://<bench-ip>/` 返回 HTTP 200（`Usr: admin Pwd: launcher`） |
| OTA 创建的槽 | `keycmd` `app` @ `0x170000`，大小 `0x1C0000`（1792 KB）——1,774,048 B 按 64 KB 对齐，布局与串口安装相同，但比旧的 `0x1D0000` 小一档 |
| 槽内容 | sha256 `1c593036…1b6aed` = `dist/keycmd-app.bin`（逐字节一致） |
| OTA 后的 NVS | 未被改动：`[wifi] config ssid=<ssid> passlen=8 configured=1`、`[ssh] prefs load …`、`[llm] config …`、`[macro] selftest ok … files=17 sd=1` |
| BLE 绑定 | 经过 Launcher 暂存切换后仍在：`[km] bonding done ok=1`、`[km] ready rssi=-63 mtu=247 noRsp=1`（无需重新配对） |
| 启动后 WiFi | `[wifi] got_ip <bench-ip> rssi=-30`、`[webkbd] listening http://<bench-ip>/w/…` |
| 回归 | `tools/keycmd_regress.py --port /dev/cu.usbmodem21201 --tls-rounds 0`：18 通过 / 0 警告 / 0 失败（`REGRESSION OK`） |

驱动 Launcher 时见到的几个小坑：
- 菜单刚出现的第一秒内发 `wifi connect` 可能回 `ERR wrong password`；原样重发即可连上。
- Launcher 控制台在 `wifi …` 后会打印 `saveConfigs: failed to open config.conf for writing` / `write failed (written=0)`；WiFi 配置实际仍然写进了 NVS（`OK connected`，重启后仍在）。
- OTA 完成、绑定暂存刚切换后的第一次 KeyCmd 启动，`[km] ready` 可能比平时晚几秒出现；回归脚本默认的启动抓取窗口（5 s）没抓到，重跑一次抓到 11 s，18 项全过。
- 启动时的 `esp_core_dump_flash: Incorrect size of core dump image` 是无害噪声（默认分区表里没有 coredump 分区）。
- OTA 列表默认按下载量排序、约 470 条，小屏上建议用 `Refine Search → Order by latest`（或 `Text Search`）。

### 设备上已装 KeyCmd 时再走一次 OTA（2026-12-31 当天晚些时候）

上面的记录是在干净的 Launcher 上测的。在已经有 `keycmd` @`0x170000`（之前用串口上传装的）的设备上再走一次同样的 OTA 安装，**不会**原位更新这个槽：LauncherHub 的 `KeyCmd.1.0.0.bin` 走的是菜单 OTA 流程，会申请下一个可用的 app 标签，于是 Launcher 又建了一个**新槽**，并把启动标志和 BLE 绑定暂存切了过去：

- 分区表：`keycmd` 0x170000/0x1C0000（原样未动，`ota_0`）之外多了 `keycm1` 0x330000/0x1C0000（`ota_1`）；
- `Setting boot` → `BLE bonds: keycmd(5) -> keycm1` → `App registry: save label=keycm1 name=KeyCmd fat= spiffs= appNum=35787186 source=KeyCmd.1.0.0.bin ok=1` → `Restarting`，KeyCmd 从 `keycm1` 启动；
- 两个槽的内容都和 `dist/keycmd-app.bin` 逐字节一致（分别在 0x170000 和 0x330000 回读，sha256 都是 `1c593036…1b6aed`）；
- 之后用 `lc_upload.py --mode overwrite --name KeyCmd` 又写回了原有的 `keycmd` 槽（`BLE bonds: keycm1(5) -> keycmd`、`App registry: save label=keycmd … ok=1`、`OK flashed, rebooting`）；随后在 Launcher 控制台用 `partition delete keycm1` 删掉多余的槽（`OK partition deleted`，应用列表只剩 `keycmd`），分区表回到干净的 `keycmd` 0x170000/0x1C0000 + `<free>` 0x330000/0x4D0000（4928 KB）。

也就是说，在已经跑着 KeyCmd 的设备上走菜单 OTA 安装会产生一个重复槽（`keycm1`），并把启动标志和绑定暂存切到它上面，旧槽不会自动删除。想原位更新 `keycmd` 请用串口 `--mode overwrite`，或者装完后到 Launcher 的应用菜单 / 用 `partition delete <label>` 把多余的槽删掉。

在这次第二次 OTA 中，用同一套控制台脚本还要在拿到安装清单（`getInfo … bytes=635`）之后**再补发一次 `nav SelPress`** 安装才真正开始（`Display Red Stripe: Installing FW` / `HTTP install 1774048 bytes, stream`）。

## 可选的自定义构建：自建 Launcher，单个 4 MB app 槽

这个目录也包含构建并烧写 **自定义 M5Launcher**（Cardputer-Adv，8 MB flash，布局为**一个 4 MB app 槽**）所需的一切。只有在你用 KeyCmd 的 platform 从源码构建 Launcher（我们本地构建的 Launcher 约 1.53 MB，比原厂 1.31 MB 的 `app0` 大），或者想把串口上传看门狗修复内置进去时才需要它。对 KeyCmd 用户来说，上面那个原厂官方二进制是推荐路径。

镜像是混合体：

| 区域 | 来源 |
| --- | --- |
| `0x0000..0x8000` bootloader | 上游 `Launcher-2.9.1-cardputer.bin`（官方发行版）。它的 `[boot]` 钩子在开机 / 深睡复位时显示 "Press the button to enter the Launcher!" 启动画面，其他复位直接启动选中的应用。 |
| `0x8000..0x8C00` 分区表 | 由 `partitions/custom_8Mb_4mb.csv` 构建 |
| `0x8C00..0x10000` | `0xFF`（`0xE000..0x10000` 的 otadata 空白 → 首次启动停留在 Launcher） |
| `0x10000..` app | 我们的 M5Launcher 构建（上游 `d32bf1f`）加上 `patches/` 里的补丁 |

## 分区布局

`partitions/custom_8Mb_4mb.csv`：

```
nvs,      data, nvs,      0x9000,   0x5000,
otadata,  data, ota,      0xE000,   0x2000,
app0,     app,  test,     0x10000,  0x400000,
coredump, data, coredump, 0x410000, 0x10000,
```

* `0x10000..0x410000`（4 MB）是 Launcher 本身（`app0`，类型 `app`，子类型 `test`）。
* `0x420000..0x800000`（约 3.9 MB）空着给安装的应用。装入 KeyCmd 时，Launcher 在 `0x420000` 创建 `keycmd`（`app/ota_0`），1,900,544 B（1,856 KB），标记 BOOT；之后空闲空间为 `0x5F0000`，2,112 KB（够再放一个 1.8 MB 应用）。
* `nvs`（20 KB）存放 `kmcomp`（KeyCmd 设置）、`nimble_bond`（BLE 绑定）和 M5GFX/PHY 数据；Launcher 的 BLE 绑定暂存放在同一 NVS 分区里它自己的 `l_bonds` 命名空间，所以烧写这个镜像**不会**清掉 KeyCmd 设置。

## 补丁（在 `patches/`，适用于 M5Stick-Launcher `d32bf1f`）

1. `0001-partition-table-idf6-flash-write-guard.patch` —— ESP-IDF 6.x 拒绝（开了 `CONFIG_SPI_FLASH_DANGEROUS_WRITE_ABORTS=y` 时会中止）对正在运行 app 之外区域的 flash 擦写。M5Launcher 需要重写 `0x8000` 处的分区表，所以 `LauncherFlashWriteGuard` 临时换入一份 `region_protected = nullptr` 的 `os_func` 副本。
2. `0002-serial-console-upload-watchdog.patch` —— 每个串口上传 ACK 后 `vTaskDelay(1)`：控制台任务在流式发送 1.8 MB app 时会占住 CPU 0，否则约 30 s 后触发任务看门狗。
3. `0003-cardputer-4mb-slot.patch` —— 把 `m5stack-cardputer` 板级 env 指向 `support_files/custom_8Mb_4mb.csv` 并加入这个 CSV。

对 `platformio.ini` 的本地构建改动（没做成补丁，因为路径因机器而异；构建复用 KeyCmd 的 PlatformIO core 和内置 platform，不下载包）：

```diff
-core_dir = .pio/core
+; core_dir = .pio/core  # use PLATFORMIO_CORE_DIR shared with KeyCmd build
-platform = https://github.com/pioarduino/platform-espressif32/releases/download/61.04.00/platform-espressif32.zip
-platform_packages = framework-arduinoespressif32-libs @ https://github.com/bmorcelli/myLibBuilder/releases/download/builds/launcher_v4_esp32-arduino-libs-20261201-132518.tar.gz
+platform = file:///ABS/PATH/cardputer-keymod/platform/espressif32
+; platform_packages disabled for local build: reuse cached framework-arduinoespressif32-libs 6.1.1
 extra_scripts =
-    pre:support_files/check_submodules.py
     pre:support_files/prep_web_files.py
```

## 构建并烧写 Launcher 镜像

```sh
# 1. 取上游源码并打补丁
git clone https://github.com/bmorcelli/M5Stick-Launcher /tmp/M5Stick-Launcher
cd /tmp/M5Stick-Launcher && git checkout d32bf1f
git apply /ABS/PATH/launcher/patches/0001-*.patch \
          /ABS/PATH/launcher/patches/0002-*.patch \
          /ABS/PATH/launcher/patches/0003-*.patch
# 2. 按上面的 diff 修改 platformio.ini（共享 .pio-core + 本地 platform 路径）
PLATFORMIO_CORE_DIR=/ABS/PATH/.pio-core /ABS/PATH/.venv/bin/pio run -e m5stack-cardputer
# -> .pio/build/m5stack-cardputer/firmware.bin（1,525,968 B）+ partitions.bin

# 3. 下载官方 Cardputer 发行版 bin（2.9.1）作为 bootloader
#    -> /tmp/Launcher-2.9.1-cardputer.bin（1,422,720 B，sha256 2adff1ad…acb024）

# 4. 构建混合镜像（这次构建期望 sha256 0f5f0af0…b85e9d）
python3 /ABS/PATH/launcher/tools/make_hybrid.py \
  --base /tmp/Launcher-2.9.1-cardputer.bin \
  --app /tmp/M5Stick-Launcher/.pio/build/m5stack-cardputer/firmware.bin \
  --partitions /tmp/M5Stick-Launcher/.pio/build/m5stack-cardputer/partitions.bin \
  -o m5launcher-cardputer-4mb.bin

# 5. 整包烧到 0x0（bootloader + 分区表 + app）
.venv/bin/python .pio-core/packages/tool-esptoolpy/esptool.py --chip esp32s3 \
  -p /dev/cu.usbmodem21101 -b 921600 write_flash 0x0 m5launcher-cardputer-4mb.bin
```

`make_hybrid.py` 会打印生成的分区表和 sha256，并拒绝大于 4 MB 槽的 app。

## 把 KeyCmd 装进 Launcher 槽

Launcher 镜像烧好后，设备启动到 Launcher 启动画面（5 s 计时，或按任意键 / `SelPress`），此时 `otadata` 空白，所以会停留在 Launcher。

**通过 Launcher 串口控制台**（推荐；能让 Launcher 管理的槽、启动标志和 BLE 绑定暂存保持一致）：

```sh
# 设备必须停在 "Press the button to enter the Launcher!"
launcher/tools/lc_upload.py cardputer-keymod/.pio/build/m5stack-cardputer/firmware.bin \
  --name KeyCmd --mode firmware
# 以后原地替换 app：
launcher/tools/lc_upload.py .../firmware.bin --name KeyCmd --mode overwrite
```

上传工具先把 RTS 拉低再拉低 DTR 打开端口，等启动画面出现后用 `nav SelPress` 进菜单（一次只发一个按键，重复到出现 `Type 'help' for Serial commands.` 横幅为止，原因见文末说明），执行 `flash firmware KeyCmd <size>`，按 2048 字节分块发送并等待每个 `ACK n/<size>`，最后抓取重启后 KeyCmd 的启动日志。原厂 3.1.0 + v1.0.0 镜像实测（1,774,048 B，`READY 1774048`，`--mode overwrite` 覆盖已有 `keycmd` 槽）：按了 4 次 `nav SelPress` 菜单才打开，默认 40 ms 间隔传输 55.4 s，`BLE bonds: keycm1(5) -> keycmd`、`App registry: save label=keycmd name=KeyCmd … appNum=7be8cf15 source=KeyCmd ok=1`、`OK flashed, rebooting`；随后启动日志为 `[boot] KeyCmd v1.0.0 (default build)`、NVS 完好，`keycmd` @0x170000 回读与 `dist/keycmd-app.bin` 逐字节一致（sha256 `1c593036…1b6aed`）。

Launcher 收到 `flash firmware` 时做的事（在设备上观察到的）：

* 在 `0x420000` 创建 `keycmd`（`app/ota_0`，1,900,544 B），标记 BOOT，写 otadata；
* 把当前生效的 `nimble_bond` 记录换进它自己的 `l_bonds` 暂存区（按 app 标签索引），按标签启动应用时再恢复目标的暂存区（`launcherBootAppByLabel` → `launcherBleBondsSwitchTo`），这样从 Launcher 菜单启动也能保住配对/绑定。

**或者直接用 esptool**（调试时用的快速路径）：

```sh
.venv/bin/python .pio-core/packages/tool-esptoolpy/esptool.py --chip esp32s3 \
  -p /dev/cu.usbmodem21101 -b 921600 write_flash 0x420000 \
  cardputer-keymod/.pio/build/m5stack-cardputer/firmware.bin
```

这样会绕过 Launcher 的绑定暂存切换和槽注册表，所以正常安装请优先用串口控制台上传。

## 硬件验证（Cardputer-Adv，MAC b8:1f:3f:71:fc:a0，2026-12-29）

* 混合镜像 1,591,504 B，sha256 `0f5f0af0827ea811ad725113505293013f3917f2bc57996ece9d23efb9b85e9d`，烧到 `0x0`；Launcher `version` → `Launcher dev`，控制台在 115200、DTR/RTS = False 下有响应。
* 装入 KeyCmd 后（经 Launcher 串口上传）的 `partitions`：

  ```
  nvs  data/nvs  @0x009000  0x005000  (20 KB)
  otadata data/ota @0x00E000 0x002000 (8 KB)
  app0 app/test  @0x010000  0x400000  (4096 KB)   # Launcher
  coredump data/coredump @0x410000 0x010000 (64 KB)
  keycmd app/ota_0 @0x420000 0x1D0000 (1856 KB)  <-- BOOT
  <free> @0x5F0000 0x210000 (2112 KB)
  ```

  Flash 大小 8 MB。
* 启动 KeyCmd（槽 `0x420000`，1,860,368 B，sha256 `dffe3ee8…495b43b`）：BLE 已绑定重连 KeyMod（`<keymod-mac>`）成功（`[km] bonding done ok=1`，`[km] ready rssi=-57 mtu=247 noRsp=1`），WiFi station 连上（`[wifi] got_ip <bench-ip> rssi=-32`），堆空闲 87 KB / 最大块 36,852 B，心跳帧和 KeyMod `[rx]` 帧持续递增且 `txerr=0`。
* 观察到的启动路由：开机/深睡复位 → Launcher 启动画面；Launcher 超时 / `SelPress` → Launcher 菜单；Launcher `reboot` 或选择启动 KeyCmd → KeyCmd（`[boot] Turned on because … --> 12`）。

## 串口控制台参考（Launcher，常开，115200 8N1）

命令（`launcher/tools/lc_cmd.py "<cmd>"`）：

* `help`、`version`、`whoami`
* `nav NextPress|PrevPress|SelPress|EscPress|UpPress|DownPress` —— 模拟按键；启动画面上 `SelPress` 进入菜单。
* `partitions`；`partition create|delete|deleteall|edit …`
* `flash firmware|overwrite <name> <size>` —— 二进制上传（见上）
* `wifi …`、`settings get`、`settings set <json>`（如 `bootToApp`、`bootTimer`）、`calibrate`、`reboot`

说明：

* 打开端口时先把 RTS 清掉、再清 DTR（`ser.rts = False; ser.dtr = False`）。pyserial 打开端口时会把 DTR、RTS 都置为有效；在 RTS 还是 `True` 的时候写 `dtr = False`，对 ESP32-S3 USB-Serial/JTAG 口就是一次芯片复位脉冲（`rst:0x15 USB_UART_CHIP_RESET`），芯片直接重启进选中的应用、跳过启动画面。Launcher 下 `dtr=True, rts=False` 也能用。
* 启动画面上 `nav SelPress` 是一场竞态：启动画面显示期间 `LongPress` 为 true，Launcher 的输入任务每 ~10 ms 就调用一次 `resetGlobals()`，把 `nav` 设置的 `SelPress` 标志清掉；只有启动画面循环的 `check(SelPress)` 恰好在那段很短的时间窗口里轮询到才会生效。原厂 3.1.0 实测：间隔 500 ms 连发 5 次单按全部丢失，启动画面继续打印，5 秒自动启动在传输到约 20 KB 时重启进 KeyCmd。主机端稳妥的做法是：一次只发一个按键，等它回显 `OK nav SelPress`，再等最多 250 ms 看是否出现 `Type 'help' for Serial commands.` 横幅，没出现才发下一次（`lc_upload.py` 就是这么做的；样机上按了 4 次）。菜单可能已经打开之后不要再发按键——菜单里多出来的 `SelPress` 会选中当前高亮项（`OTA`、`SD` 等）。
* 直接从启动画面发 `flash overwrite KeyCmd 1774048` 也可以（控制台任务在启动画面期间照常处理 flash 命令）。但自动启动计时器仍在跑，所以那次样机测试先用 `settings set <json>` 临时把 `bootTimer` 调大（JSON 取自 `settings get`，只把 `"bootTimer"` 改成 200 → 启动画面停留约 201 s），测完再恢复默认值 `4`（约 5 秒启动画面）（两次都回 `OK settings loaded`，`settings get` 确认 `"bootTimer":4`）。
* 软件复位（Launcher `reboot`、`ESP.restart`）直接启动选中的应用（`keycmd`）——启动画面只在开机或深睡复位时出现。重新插拔 USB 回到 Launcher。
* 在 Cardputer-Adv 的原生 USB-Serial/JTAG 口上，深睡会让 USB 设备消失；端口重新枚举时主机可能会复位芯片。

## 文件

```
launcher/
  README.md
  README.zh.md
  partitions/custom_8Mb_4mb.csv
  patches/0001-partition-table-idf6-flash-write-guard.patch
  patches/0002-serial-console-upload-watchdog.patch
  patches/0003-cardputer-4mb-slot.patch
  tools/make_hybrid.py    hybrid image builder (bootloader + PT + app)
  tools/lc_cmd.py         send one command to the Launcher serial console
  tools/lc_upload.py      upload an app image over the Launcher serial console
  tools/nvs_decode.py     decode an ESP-IDF NVS partition dump (strings, blobs)
```
