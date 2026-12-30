# AGENTS.md

## 项目概况

Klipper 远程显示屏：ESP32 固件（ESP-IDF 5.5.5）+ 桌面端（Windows MinGW / Linux / macOS / Android，调试用同一套 UI 代码）。LVGL 9.3，MIT。仓库：`umeiko/KlipperScreen-esp`。

## 外部编码代理与 Token 控制

- 委派的目标若是节省 Codex token，小型、边界清楚的改动默认由当前 Agent 直接完成；不要使用 `Kimi ACP + K3-256k + Thinking Max + 全量流式监控`。一次桌面键盘适配实测让 Kimi 使用约 167k token，同时消耗约 5% Codex 周限额，成本高于直接实现。
- 用户明确要求使用 Kimi 时，优先调用 `python tools/kimi-delegate.py -p "..."`；它在本地消费 ACP 流，只输出最终答复。默认 `--approval ask`：遇到工具审批或 AskUserQuestion 时只显示一条 `[kimi-request]` 摘要，通过同一进程 stdin 回复选项编号后原 turn 继续；自动策略必须显式传 `--approval reject|allow-once|allow-always`。主 Agent 只读取最终报告、`git diff` 和少量验证结果。不要直接把 `kimi acp` 接到会话终端；确需保留原始协议时才显式传 `--log <path>`，该日志可能很大。
- 委派启动时会立即输出 `run-id`，并在 `tmp/kimi-delegate-state/` 原子维护限长状态快照。监工默认只等待原委派进程的最终输出或 `[kimi-request]`，一次等待 45～60 秒；不要同时查询进程树、包管理器日志或 ACP 状态。若原进程句柄丢失，使用 `python tools/kimi-delegate.py wait --run-id <id> --timeout 55 --quiet-timeout`：它只在完成、失败、取消或需要审批时输出，无变化超时不产生上下文。`status --run-id <id> --max-chars 800 --since <cursor>` 仅用于两轮以上静默、怀疑卡死时的一次性诊断，不作常规轮询。快照不含 thought 或 raw tool output。
- 推荐默认档位为 `python tools/kimi-delegate.py --thinking low --mode auto --approval ask -p "..."`；低档不足再升 `high`，只有用户明确要求或任务确实需要时才用 `max`。平时不要开 `--verbose` 或 `--log`；长提示词用 `-f <prompt-file>`，需要追问或审批后续接时复用 `--session-id`。提示词只给必要上下文，并要求最终答复简短列出改动文件、验证结果和遗留问题。
- 主 Agent 验收外部代理时只看最终报告、`git diff --stat`、目标文件 diff、`git diff --check` 和一个针对性 build/smoke；不要把 ACP 的思考流、完整工具输出或无关大 diff 重新灌入上下文。这样才可能真正节省 Codex token；ACP 只是传输协议，本身不保证省 token。
- 外部命令仍在运行但没有新输出是正常状态，不等于卡死。只有达到委派提示词里的超时/停止条件、代理主动报错，或连续两次低噪声等待后仍需判断是否人工介入，才查看一份限长状态；底层进程和安装日志只在状态明确显示失败且最终报告不足以定位时检查。
- 状态快照属于非关键旁路：Windows 上目标 JSON 被扫描器或读取进程短暂占用时，中间件会重试并跳过本次快照，绝不能因此终止 ACP turn。中间件若异常退出，优先从快照取 `sessionId` 用 `--session-id` 接续，不重新执行已经完成的工作。
- `kimi acp` 与 `tools/kimi-delegate.py` 默认使用当前 `KIMI_CODE_HOME`（未设置时为 `~/.kimi-code`）中的 Kimi Code 登录凭证。切换订阅账号要先 `kimi logout` 再 `kimi login`，切换后建议重启 ACP 进程；若要同时隔离多个账号，为每个进程设置不同的 `KIMI_CODE_HOME` 并分别登录，委派工具会继承该环境变量。
- `Thinking Max` 只用于确有复杂推理需求的任务；常规实现使用低/高档思考。提示词必须写清修改边界、最小验证和停止条件，happy path 已证明后立即收尾，不继续追逐截图时机、动画中间态等非阻塞现象。
- 委派前后分别检查 `git status --short --branch`；要求外部代理自行清理调试打印、自动 demo、截图和临时文件。验收只做与风险相称的 `git diff --check`、目标构建或一个 smoke check，不因委派自动扩大测试范围。

## 构建/烧录

- ESP32：`bash tools/build-esp32.sh <board> [flash COMx]`，board ∈ `cyd_2432s028r` / `cyd_2432s028r_plus`（CYD 的 ST7789 变种，WROOM-32E，引脚同 CYD、无 RST 脚，与 CYD 共用 BSP 文件的 `#if` 分支）/ `e32r35t` / `esp32s3-st7789-320_240-ec11`（原 ec11_knob_minimal，S3+ST7789）/ `esp32-st7735s-128_160-ec11`（原 ec11_knob_esp32，ESP32+ST7735S）/ `esp32-st7789-320_240-ec11`（ESP32+ST7789 320x240，引脚同 st7735s 板）/ `esp32-ILI9341-320_240-ec11`（ESP32+ILI9341 320x240，引脚同 st7789 板）/ `esp32-ST7796-320_240-ec11`（ESP32+ST7796 320x240，引脚同 ILI9341 板）/ `esp32s3-st7796-480_320-xpt2046-ec11`（S3+ST7796S+XPT2046 共总线+EC11）/ `esp32s3-ILI9488-480_320-xpt2046-ec11`（S3+ILI9488+XPT2046 共总线+EC11，MKS PI-TS35，引脚同 st7796 板；18-bit SPI，atanisoft/esp_lcd_ili9488，flush 必须等 DMA 完成保内部共享转换缓冲；无出厂触摸校准，首启两点校准）/ `esp32s3-ILI9341-320_240-xpt2046-ec11`（S3+ILI9341 320x240+XPT2046 共总线+EC11，引脚同 st7796 板；面板参数沿用 CYD 实测：BGR/mirror(true,true)/INVOFF，就地字节交换；无出厂触摸校准，首启两点校准）/ `jc8048w550` / `esp32s3-sensecap-indicator`（Seeed SenseCAP Indicator，S3+4" 480x480 ST7701S RGB 并口+FT5x06 电容触摸，GX 批次触摸地址 0x48；与 JC8048 共用 rgb44 DIRECT 双缓冲，PCLK 12MHz；TCA9535 扩展器管 CS/RST/TP_RST/RP2040_RST；烧录走 CH340 的 "USB-SERIAL" 口，另一个 Type-C 是 RP2040 的别碰）/ `esp32s3-4848s040`（Guition ESP32-4848S040C_I / _I_Y_1 / _I_Y_3，S3 N16R8+4.0" 480x480 ST7701S RGB 并口+GT911 电容触摸；直连 GPIO 3 线 9-bit SPI 初始化，无 LCD RST 走 SWRESET，`0xCD=0x00`+INVOFF `0x20`，rgb44 DIRECT 双缓冲 PCLK 12MHz，复用 JC8048 16MB 分区表+全表字库；GT911 I2C0 19/45 探测 0x5D/0x14；背光 GPIO38 1kHz PWM；GPIO0=LCD R4 不注册息屏键；CH340 UART0 串口）/ `esp32s3-JLC-SZP` / `esp32s3-retro-go`（Chaeng retro-go S3 掌机，ST7789+GPIO 按键）/ `esp32c3-st7789-320_240-ec11`（C3 单核无 PCNT：编码器走 2ms 定时轮询软件正交解码，flash DIO，USB-Serial-JTAG 控制台；合宙 CORE USB 版与 Super Mini 通用）/ `all`。烧录前必须先断开串口占用（`mcp__serial-mcp__close_port`），烧后重连（115200）。
- 桌面端：`bash tools/build-desktop.sh`。
- Android：`bash tools/fetch-android-deps.sh`（拉 SDL2 2.30.9 源码 + cJSON + SDLActivity 胶水层，均 gitignored）后 `cd src/ports/android && bash gradlew assembleRelease`（需 JDK17 + Android SDK 34 + NDK；产物 `app/build/outputs/apk/release/app-release.apk`）；CI `android` job 出 `android-apk-<ref>` artifact。
- **sdkconfig 大坑**：改 `sdkconfig.defaults.<board>` 对已生成的 `sdkconfig.<board>` 不生效——要改必须两个文件都改（sdkconfig 里翻 canonical 行，注意 `# CONFIG_XXX is not set` 会覆盖 defaults）。
- IDF 源码在 `C:/esp/v5.5.5/esp-idf`。GitHub 走代理 `curl --proxy http://127.0.0.1:7890`。
- 系统有 pio（`C:\Users\m9291\.platformio\penv\Scripts\pio.exe`）；`tmp/pio_music` 是厂商 demo 的 PIO 对照工程，增量编译+上传约 25 秒，做显示实验比 IDF 全量快得多。

## 发版约定

- 版本号维护在 `src/core/version.h`（`KR_VERSION`，设置页和 Moonraker identify 都用它）；发版 = 改它 + 打同名 `vX.Y.Z` tag 推送。
- CI 固件按 esp32 / esp32s3 两个 shard 在同一 IDF 容器内顺序合并构建（共享按 shard 分开的 ccache，单板失败不中断其余板型），package 统一为单 Job 聚合产物。
- CI  release 资产名**不带版本号**：固件 `ESP-IDFv5.5-<board>.zip`、桌面 `desktop-win-x86_64.zip` / `desktop-macos-arm64.zip`、Linux 上位机 `desktop-linux-x86_64.tar.gz` / `desktop-linux-arm64.tar.gz`（ubuntu-22.04 / ubuntu-22.04-arm runner 静态编译 SDL2+cJSON，glibc≥2.35；tarball 内含 bin/KlipperScreen-esp + scripts/linux 的 install/uninstall/systemd/启动脚本）（`ESP-IDFv5.5` 是构建框架版本，不表示目标芯片都是 ESP32）；文档站下载直链走 `releases/latest/download/...`；tag 含 `wip` 标为预发布。旧 `klipper-remote-*` 遗留资产由 release job 在新资产上传成功后自动按 id 清理。
- **命名约定**：产品二进制与 systemd 服务统一叫 `KlipperScreen-esp`（`KlipperScreen-esp.exe` / `bin/KlipperScreen-esp` / `KlipperScreen-esp.service`），`klipper-remote` 一名已停用；Moonraker identify 的 client_name 同步为 `KlipperScreen-esp[-平台]`。开发模拟器仍叫 `klipper_remote_simulator`。**部署大坑**：桌面构建目录里 `KlipperScreen-esp`（真机）与 `klipper_remote_simulator`（mock 假数据）并存，往真机/Linux 上位机部署时必须拷 `build/KlipperScreen-esp`；误拷 simulator 表现为文件列表是假文件、无缩略图、不连 Moonraker。
- CI 会强推移动标签 `latest` 到最新正式版提交。
- Android APK 走 `android` job，产物名 `KlipperScreen-esp-android.apk`（artifact `android-apk-<ref>`）；**暂未接入 release job**——试用确认后再加进 needs/files 并换正式签名密钥（当前 release 构建用入库的固定测试密钥 `src/ports/android/debug-test.p12` 签名，CI 各轮签名一致可覆盖安装，仅供侧载测试）。APK 的 versionName/versionCode 由 `app/build.gradle` 自动从 `src/core/version.h` 的 `KR_VERSION` 派生，无需单独维护。
- 固件 zip 内的 `flash.cfg` 第四行是 `TOUCH_CAL=0/1`（CI 按板型名单写入，电阻屏=1）。用户侧刷机脚本 `tools/release/flash.bat` / `flash.sh` 开头询问中文/English（非 tty 默认英文；bat 靠 `chcp 65001`+UTF-8 存盘显中文，goto 结构避开 cmd 括号块 `%VAR%` 解析期展开的坑）；`TOUCH_CAL=1` 时刷完询问是否进入触摸校准，答 y 经串口发 `caltouch`（bat 用 `mode`+`echo > \\.\COMx`，已实测可靠；sh 用 esptool 必带的 pyserial）。开发路径 `tools/build-esp32.sh ... flash` 刷完同样会问（用 IDF python_env 的 pyserial）。
- `src/ui/CMakeLists.txt` 是 GLOB 收集源文件：新增面板/字体文件后若链接报 undefined，先 touch 它触发 CMake 重配（不能加 CONFIGURE_DEPENDS，IDF script 模式会报错）。

## 虚拟打印机（无真机调试）

- `scripts/virtual-printer/`：**假 klippy（`fake_klippy.py`，纯标准库，配置驱动）+ 真官方主线 Moonraker**（`repos/` 浅克隆 + `patches/` 自动应用），对局域网伪装成正常打印机。安装/启动：`install.sh`（幂等；`--update` 拉主线重放 patch；`--force-config` 重置配置）→ `run.sh` / `stop.sh` / `status.sh`；端到端冒烟 `python3 tests/smoke_test.py`（25 项，模拟 App 全流程）。细节见 `scripts/virtual-printer/README.md`。
- Windows 运行时 = `tools/msys64` 的 MSYS2 python（Windows 原生无 `AF_UNIX`；MSYS2 的 asyncio 不支持 AF_UNIX **客户端**，故 klippy 传输走 `tcp://127.0.0.1:7126`——patch 0001；`file_system_observer: none` + patch 0004 保启动时 gcode 元数据/缩略图扫描；libnacl 需要 `usr/bin/libsodium.so` 由 install.sh 从 mingw64 DLL 拷贝）。Linux 主机零 patch 原生跑（unix socket）。GitHub 克隆走代理自动回退。
- 示例 gcode 由 `tools/make_sample_gcode.py` 生成（纯标准库 PNG 编码器，带 32/64/300px 缩略图 + PrusaSlicer 尾注；**缩略图头部声明的长度是 base64 字符数不是 PNG 字节数**，Moonraker 按此校验）。调打印速度：`FAKE_KLIPPY_BPS=4096 bash run.sh`（默认 16384 B/s）。
- 桌面 App 验证：`build/KlipperScreen-esp.exe` 连 `127.0.0.1:7125`（Windows 配置在 `%APPDATA%\KlipperRemote\moonraker.conf`，键 `host_0/port_0/name_0/active`；**文件已存在就不会播种默认值**）。截图模式 `<毫秒> <out.bmp> [面板名]` 在 t=0 直开面板——文件/详情等在 create() 拉数据的面板会因 WS 尚未连上显示"获取失败"，属截图模式时序问题非后端 bug；键盘验证注意列表面板确认键是**右方向键**不是 Enter。

## UI 约定

- 小屏（160x128，`ui_scale() < 1.0f`）专属待遇：标题栏用 ≤2 字短标题——面板注册时在 `panel_def_t` 里填 `.title_s`（NULL 则用 `.title`），新增词条要同步补 `src/ui/lang.c` 五语言 dict；子面板标题栏不显示温度（panel_mgr.c show() 里按 ui_scale 判断）；SVG 图标统一用 0.45x 预生成变体（tools/icongen 生成 `_sm` 图标，`ui_layout.c` 的 `icon_sm()` 按映射表替换，新图标要同步进 `icon_sm_map`；`panel_printers.c` 槽位 logo 有自己的 scale 需单独乘 0.45）。
- **面板不常驻**：非主面板离开时屏幕+导航组即销毁（panel_mgr.c `destroy_left_panel()`，CYD 无 PSRAM 扛不住 17 个面板全缓存，曾是 OOM 卡死根因）。面板每次进入都重跑 `create()`，静态对象指针不得假设跨访问存活；标题长/与打印控制无关的面板在 `panel_def_t` 置 `.hide_temps = 1`。标题栏右上角可挂「关闭电机」按钮（M84+二次确认，`panel_def_t.show_motor_off = 1`，仅 `PRINTER_CAP_MOVE` 后端显示，当前只有移动面板用）。
- **切语言**：ESP32 保存后渐暗重启重建 UI；桌面端免重启——`panel_mgr_reload()`（异步调用，先切临时空屏再销毁全部面板树重建）后回语言页。
- **大字档（desktop only）**：`ui_scale() >= 3.0`（720p+，如红米4 5寸 293dpi）走 huge 档——字体 40/48（`font_cjk_40/48.c`，gen_fonts.py `DESKTOP_ONLY_SIZES`，文件体带 `#ifndef ESP_PLATFORM` 守卫，ESP32 GLOB 编进工程也是空文件）、图标经 `icon_lg_map` 映射到 2x 变体（`_64`/`_112`/`_48`，ESP32 不编译该表，不引用不链接）。
- **方向键导航白名单**（分派在 `ui_buttons.c`，实现在 `ui_nav.c`，ESP32 实体键与桌面键盘共用）：未标记组保持原生——上下=LVGL 线性 NEXT/PREV、左右原样送达控件、回车确认、Esc 返回。面板在 `create()` 里对默认组标记：`ui_nav_group_set_list()`（纯列表页：左=返回、右=进入/确定）或 `ui_nav_group_set_spatial()`（网格布局：四方向按屏幕坐标几何就近聚焦；禁用/隐藏项始终跳过，两轮扫描——严格正交邻居找不到时放宽到该方向最近可选项，防灰色项困死焦点）。当前 spatial：主界面/温度/机器模式/切换打印机/挤出/打印状态/拓竹设置/数字键盘（keypad.c）；list：设置/语言/显示/WiFi/文件/文件详情/Moonraker/拓竹连接。屏幕键盘（lv_keyboard 焦点）与展开的下拉框自动四键原样送达，无需标记；组编辑态（`lv_group_get_editing`，如温度调值、IP 段）左右自动原样。桌面端文本输入会话中方向键+回车归导航（回车=按虚拟键盘高亮键=输入字符），**F1=提交表单**；确认框（confirm.c）上下左右都切换按钮。

## 串口 CLI（JC8048 / esp32 端）

`help|scan|wifi|wifioff|wifion|mr|mrstart|status|ps|printer|gc|ls|cd|pwd|cat|rm|mem|ht|caltouch`，实现在 `src/ports/esp32/entry/debug_cli.c`（`mem` 查堆水位、`ht` heap trace 抓未释放块、`caltouch` 写标记文件重启后强制进入触摸两点校准（仅电阻屏机型：CYD/E32R35T/st7796-ec11，其余机型直接拒绝；门控用 BSP 层能力宏 `BSP_HAS_TOUCH_CAL`，板型能力统一登记在 `src/bsp/bsp_caps.h`，上层不得直接判 `CONFIG_BOARD_*`））。

## 息屏/唤醒按钮（ESP32 端）

- BSP 接口：`bsp_screen_off()` / `bsp_screen_wake()` / `bsp_screen_is_off()`（`src/bsp/bsp.h`），与自动超时息屏共享同一 `screen_off` 状态；desktop 端经 `bsp_screen_power` 状态机联动背光回调（Linux 写 sysfs，Windows/macOS 仅打日志）。
- 通用驱动 `src/bsp/esp32/bsp_sleep_button.c`：多 GPIO 轮询消抖（10ms 轮询 / 30ms 消抖，最多 8 个），任意按钮按下即在息屏/唤醒间切换。各板在 `bsp_init` 里用 `bsp_sleep_button_init()` 注册自己的按钮表。
- 现有按钮：CYD / CYD-PLUS / E32R35T / JC8048 / esp32-st7735s-128_160-ec11 / esp32-st7789-320_240-ec11 = 板载 BOOT 键（GPIO0，低电平有效）；esp32s3-st7789-320_240-ec11（S3）/ esp32s3-st7796-480_320-xpt2046-ec11（S3）/ esp32s3-ILI9488-480_320-xpt2046-ec11（S3）/ esp32s3-ILI9341-320_240-xpt2046-ec11（S3）= BOOT（GPIO0）+ 外挂息屏按钮（GPIO39──按键──GND，内部上拉、低电平有效）；esp32c3-st7789-320_240-ec11（C3）= 板载 BOOT 键（GPIO9，低电平有效）。

## GPIO 导航按键（ESP32 端，仅 esp32s3-retro-go）

- 通用后端 `src/bsp/esp32/bsp_gpio_buttons.[ch]`：6 键语义（上/下/左/右/确定/返回）喂 `ui_buttons_send()`；逐 GPIO 独立配置内部上拉/下拉/浮空与高/低电平有效；同一语义键可挂多 GPIO（确定键 1..3 个，任一按下即按下、全部抬起才算抬起，按下计数）。10ms 轮询 + 30ms 消抖，必须在持 LVGL 锁的 lvgl_task 里 `bsp_gpio_buttons_poll()`；事件经 handler 函数指针由 entry（app_main.c）接到语义层（避免 bsp→ui 组件反向依赖；两边枚举同序，静态断言钉死）。息屏时第一次按键只唤醒（bsp_screen_activity 吞键）。
- 板型能力宏 `BSP_HAS_BUTTONS`（`bsp_caps.h`）目前仅 esp32s3-retro-go = 1；键表在各板 `bsp_init` 里 `bsp_gpio_buttons_bind()` 注册，后端不含任何板型引脚。retro-go 键表：UP=7 / DOWN=20 / LEFT=19 / RIGHT=6，OK=A(15)/START(17)/SELECT(16) 并联，BACK=B(5)；MENU(18)/OPTION(8)/BOOT(0) 保留未映射，GPIO0 不注册息屏按钮。

## Linux 上位机（桌面 Linux 端口）

- 能力宏（`bsp_caps.h`）：`BSP_HAS_DISPLAY_ROTATION`（Windows/Linux/macOS 桌面=1，LVGL SDL 驱动软件旋转；Android=0 方向跟随系统）、`BSP_HAS_LINUX_HOST`（仅 `__linux__` 桌面=1，sysfs 背光 + evdev 电源键）、`BSP_HAS_BACKLIGHT`（ESP32/Linux 上位机=1）、`BSP_HAS_WIFI`（ESP32/Windows/Linux=1，macOS/Android=0 设置页隐藏无线网络入口）、`BSP_HAS_GCODE_THUMB`（gcode 缩略图：Linux=1；ESP32 需 `CONFIG_SPIRAM` + `CONFIG_LV_USE_LODEPNG` 同时开，仅 PSRAM 板型启用）。
- **拓竹后端（POSIX 实现，与 Android 共用）**：`src/ports/desktop/bambu_cloud_posix.c`（登录状态机：密码/邮箱验证码/短信验证码/TFA + 设备列表 + JWT/Profile 解析 user_id，逻辑与 `bambu_cloud_winhttp.c` 一致）+ `bambu_monitor_posix.c`（MQTT/TLS 云监视，逻辑同 `bambu_monitor_openssl.c`）+ `bambu_tls_mbedtls.c`（薄 TLS 传输层：超时 connect、SO_RCVTIMEO 1s 轮询读、SNI+主机名校验、TLS≥1.2）。**统一用 mbedTLS**（`third_party/mbedtls`，git clone 带 framework 子模块——官方源码包不含，CI 踩过坑；静态链接不破坏"只依赖 glibc"的发行约定），**CA 用构建期内嵌的 Mozilla bundle**（`third_party/cacert.pem` → CMake `file(READ ... HEX)` 转 `bambu_ca_bundle.c`，尾部必须补 0x00，mbedtls PEM 按含 NUL 长度解析；**CA 链必须引用静态存储的解析结果，浅拷贝到栈上会在函数返回后悬垂**）。令牌 POSIX 端按明文三行存 `bambu_cloud.secret`（Windows 是 DPAPI 密文，互不通用）。**真机踩过的坑**：pushall 必须等 SUBACK 到齐再发（ESP32 是订阅确认事件里发），订阅+pushall 连发会被 broker 踢线（connack 后 ~1.4s 掉线反复横跳，adb logcat 实证）；`MQTT_PACKET_MAX` POSIX=1MB（pushall 带 AMS 轻松超 64KB，ESP32 流式解析无此问题）。排障利器：离线冒烟 harness（tmp/bambu_smoke，MSYS POSIX gcc 全量编译 + 真连 bambulab.cn：错误密码登录→FAILED 验证 HTTPS/JSON/状态机；种假 JWT secret→broker CONNACK 拒绝→AUTH_ERROR 验证 MQTT TLS 全链路）——曾用它抓出 base64 padding 移位 bug（pad=1 时漏发第二字节，jwt_user_id 静默失败）。会话生命周期有 SDL_Log 落 logcat/stderr（connack rc、包大小、掉线 errno）。
- **gcode 缩略图**（`src/core/gcode_thumbnail.c` + `src/ui/widgets/gcode_thumb.c`）：两条路径共用 `BSP_HAS_GCODE_THUMB` 门控。Linux=本地解析 `; thumbnail begin WxH len` base64 PNG 块（扫头/尾各 512KB，取最大块），LVGL lodepng 解码，根目录 `$KLIPPER_GCODES_DIR` 或 `~/printer_data/gcodes`；ESP32=异步任务经 Moonraker HTTP 先取 `/server/files/metadata` 的 thumbnails 相对路径、再按返回的 `relative_path` 下载 PNG（常见目录为 `.thumbs/`，不硬编码目录名），lodepng_decode32 转**灰度 RGB565**（大 malloc 靠 `SPIRAM_USE_MALLOC` 自动落 PSRAM），lv_async_call 投递回 LVGL 线程。挂件统一做等比适配缩放（放大上限 4x）；文件详情卡中部与打印状态进度环下方展示。ESP32 侧所有权约定：fetch 保证恰好投递一次，结构体由 DELETE/投递的"后到者"释放。
- **Moonraker 视频监视**（`src/core/camera*.c` + `src/ui/panels/panel_camera.c`）：菜单页入口，`BSP_HAS_CAMERA` 门控（Windows/Linux/macOS/Android=1；ESP32 需 `CONFIG_SPIRAM` + `CONFIG_LV_USE_TJPGD`，仅 PSRAM 板型启用）。`server.webcams.list` 发现摄像头，支持多摄像头切换、flip/90/180/270 旋转、MJPEG 持续流与 snapshot 回退；相对 `stream_url` 按上游 KlipperScreen 走 `http://<host>/...`（通常 nginx/crowsnest 80，不是 Moonraker 7125），连接失败才回退 Moonraker 端口，绝对 URL 不重写。uStreamer/nginx 的 `Transfer-Encoding: chunked` 必须先经 `camera_chunked` 去分块（chunk 边界可落在 JPEG 内），再做 MJPEG SOI/EOI 分帧；接收/解码在独立 worker（ESP32 绑核 0；普通帧优先级 1 保帧率，>1MB 高码率帧降优先级 0 避免饿死 idle/看门狗），只保留最新帧，UI 66ms 轮询，不经非线程安全的 `lv_async_call`；面板销毁释放 UI 引用并 shutdown socket，worker 自释放。**TJPGD 坑**：`JD_FORMAT=0` 实际按 B/G/R 字节输出，转 RGB565 时必须按 BGR 取色；ESP32 使用官方 `esp_jpeg` 1.3.2（`src/core/idf_component.yml`，关闭 ROM 解码并启用 `JD_FASTDECODE_TABLE`，DCT 降采样后允许最多 3x 放大保帧率），desktop 用私有 `JD_USE_SCALE=1` 变体；JPEG 直接采样到目标尺寸，避免 ESP32 动态缩放 RGB565 的花屏路径。
- **屏幕方向 0/90/180/270**：`lv_display_set_rotation()`（SDL 驱动 flush 时 `lv_draw_sw_rotate`，触摸坐标 LVGL 内核自动反变换），设置存 `klipperscreen.conf display_rotation`，改动后 `bsp_restart()` 重建布局。竖屏逻辑分辨率自动生效：`ui_layout.c` 的 `scale_f` 按 `min(w,h)/240` 取档（横屏 min 即高，行为不变）。**大坑**：desktop lv_conf 必须 `LV_SDL_RENDER_MODE = LV_DISPLAY_RENDER_MODE_PARTIAL`——SDL 驱动只在 PARTIAL 路径的 flush 里做 `lv_draw_sw_rotate`，默认 DIRECT 模式旋转 90/270 不转像素、fb 行宽与 texture 错位 → 花屏（LVGL snapshot 截图走逻辑层验不出这个 bug，只能真机或窗口实拍验）。
- **硬件联动**（`src/bsp/desktop/bsp_linux_host.c`）：背光写 `/sys/class/backlight/<首个>/brightness`（install.sh 装 udev 规则放权给 video 组）；电源键枚举 `/dev/input/event*` 找 KEY_POWER 设备（红米2/4 = pm8941_pwrkey），主循环 `bsp_linux_powerkey_poll()` 轮询，按下 = 息屏/唤醒（install.sh 写 logind drop-in `HandlePowerKey=ignore`，否则 logind 先关机）；X11 后端再联动 `xset dpms force off/on`（2s timeout 防显示栈挂死 LVGL 线程，失败降级纯背光并记 `dpms_state`；息屏时背光+DPMS 全不可用会 toast「无背光控制，无法息屏」）。
- **触摸输入只走鼠标路径**（`bsp_sdl2.c`）：lv_sdl_mouse 处理 `SDL_FINGER*` 时把窗口归一化坐标乘逻辑分辨率（旋转 90/270 后宽高交换）→ release 坐标错位（下拉选错项、滑条拖不到头）。`bsp_init` 强制 `SDL_HINT_TOUCH_MOUSE_EVENTS=1`，`screen_input_filter` 丢弃全部 FINGER 事件，触摸统一经 SDL touch→mouse 合成（窗口像素坐标，任意旋转正确）。third_party/lvgl 是 CI 现拉的 vanilla 9.3.0（gitignored），不能靠改它修。
- **后台线程投递 LVGL 必须加锁**：desktop 的 `LV_USE_OS=LV_OS_NONE`，`lv_async_call()` 会直接修改 timer 链表，并不是线程安全队列。POSIX worker 调用前后必须持 `bsp_lvgl_lock()`，与主循环的 `lv_timer_handler()` 互斥；否则随机 SIGSEGV/SIGABRT。
- **Wayland kiosk 不让 LVGL SDL 驱动处理 QUIT/CLOSE**（`bsp_sdl2.c`）：LVGL 9.3 的顺序是 `SDL_Quit()` 后 `lv_deinit()`，显示析构器再 `SDL_Destroy*` 会跳进已卸载的 SDL 回调崩溃。全屏服务在 event filter 丢弃 compositor close 请求，并在 `SDL_Init()` 前设 `SDL_HINT_NO_SIGNAL_HANDLERS=1`，保证 systemd 的 SIGTERM 仍正常终止进程；普通桌面窗口行为不变。

## Android 端口（src/ports/android）

- 形态：SDL2 官方 android-project 模式（AGP 8.1.1 / Gradle 8.1.1 wrapper，jar 入库自官方 8.1.1 发行版）——`MainActivity extends SDLActivity` 加载 `SDL2`+`main` 两个 so；`app/jni/CMakeLists.txt` 以源码子工程编 SDL2（`add_subdirectory($SDL2_ROOT)`，CI 传 `-DSDL2_ROOT`，默认 `third_party/SDL2`），`libmain.so` 与 desktop Linux 产品目标同源（POSIX sockets + 同一套拓竹 POSIX 后端；WiFi stub），入口同为 `src/ports/desktop/main.c` 的 `main`（SDL.h 在 `__ANDROID__` 下改名 `SDL_main`）。拓竹登录/云监视 = `bambu_cloud_posix.c` + `bambu_monitor_posix.c` + `bambu_tls_mbedtls.c`（mbedTLS `third_party/mbedtls` + 内嵌 `third_party/cacert.pem` CA bundle，均由 `tools/fetch-android-deps.sh` 拉取；**注意 mbedTLS 必须 git clone 带 framework 子模块，官方源码 tar 包不含**）。SDLActivity 胶水层 Java 与 `third_party/SDL2`、`third_party/cjson` 均 gitignored，`tools/fetch-android-deps.sh` 拉取/拷入。启动器图标由 `tools/android-launcher-icon.py` 从 `boot_logo_path.h` 渲染（纯标准库，PNG 已入库，注意 `.gitignore` 里有 `*.png` 全局规则的豁免）。
- 能力面：与 macOS 相同的"非 Linux 上位机"裁剪——`BSP_HAS_LINUX_HOST` 在 `__ANDROID__` 下=0（无 sysfs 背光/电源键/本地 gcode 缩略图/检查更新），WiFi 走 `bsp_wifi_stub.c` 且设置页隐藏「无线网络」入口（`BSP_HAS_WIFI`=0：WiFi 由系统管理；该宏 ESP32/Windows/Linux=1，macOS/Android=0），`BSP_HAS_DISPLAY_ROTATION`=0（方向完全跟随系统，不做应用内旋转），`BSP_HAS_BACKLIGHT`=0（无可控背光，显示设置隐藏「背光」「自动息屏」行；该宏 ESP32/Linux 上位机=1，Windows/macOS/Android=0）。**Android 适配铁律**：`__linux__` 在 Android 上同样定义，凡按 `defined(__linux__)` 圈 Linux 上位机能力的守卫都要补 `&& !defined(__ANDROID__)`（`bsp_conf_default_printer` 已补：手机上 127.0.0.1 不是打印机、getpwuid 只得 u0_aXX 沙箱名）。
- 显示/输入：**方向完全跟随系统**（manifest `fullSensor`，系统开/关自动旋转都按系统语义），应用内不提供旋转设置。链条：系统旋转 → 窗口 resize → LVGL SDL 驱动 `WINDOWEVENT_RESIZED` → `lv_display_set_resolution` → `LV_EVENT_RESOLUTION_CHANGED` → 异步整树重建。**四个坑都已踩过**：①手机上 `SDL_GetCurrentDisplayMode` 给的是设备自然方向（竖屏），与实际全屏方向可能正交——`bsp_init` 建显示后先跑"就位泵"（≤500ms 内跑 `lv_timer_handler` 等真实 RESIZED），让 `ui_app_create` 按真分辨率建布局，迟到的由重建兜底；②LVGL 的 `lv_sdl_window_set_zoom()` 与 `lv_display_set_rotation()` **无实际变化也发** `LV_EVENT_RESOLUTION_CHANGED`（桌面端每次启动经 main.c 的 set_rotation(0°) 必触发伪事件）——回调里必须跟踪上次分辨率、只响应真实变化，否则启动即被重建、`--panel` 直达被重置回主面板，还引入过程序启动期间歇 segfault；③重建光调 `panel_mgr_reload()` 不够——`ui_layout_init()` 的分辨率/缩放档位是静态缓存（不重算会按旧档布局、底部留黑带），常驻标题栏挂 `layer_top` 面板重建碰不到（需 `titlebar_refresh()` 显式重建）；④**UAF（adb 实锤 SIGSEGV）**：`titlebar_refresh` 删栏重建时，`ui_nav` 的 `global_obj` 仍持旧返回键指针，`panel_mgr_init → ui_nav_activate → lv_group_remove_obj(悬垂)` 崩——桌面端 freed 块内容幸存所以不炸，bionic 立刻改写堆元数据必崩；`titlebar_refresh` 必须先 `ui_nav_set_global_obj(NULL, false)` 在旧栏活着时摘除引用。**沉浸式全屏**：Android 下 `LV_SDL_FULLSCREEN=1`（lv_conf.h 按 `__ANDROID__` 条件定义）——LVGL 建窗带 `SDL_WINDOW_FULLSCREEN`，SDL Android 经 `Android_JNI_SetWindowStyle` 切沉浸式粘性全屏（`SYSTEM_UI_FLAG_FULLSCREEN|HIDE_NAVIGATION|IMMERSIVE_STICKY`），系统状态栏与三大金刚导航栏全隐藏，顶部还给应用标题栏/返回键；不设此 flag 时 SDL 按"窗口模式"显示系统状态栏，会压住应用标题栏（曾导致返回键不可见）。`SDL_HINT_ENABLE_SCREEN_KEYBOARD=0`：LVGL SDL 驱动建窗即 `SDL_StartTextInput()`，Android 上会弹系统软键盘；关掉 ShowScreenKeyboard 不影响物理键盘的 SDL_TEXTINPUT，文本输入用应用自带 lv_keyboard。系统返回键映射 `SDLK_AC_BACK → UI_BTN_BACK`。桌面窗口 resize 同样走这条重建链（Windows 模拟器 SetWindowPos 实测双向重建与原生启动布局一致）。已知边界：模态框（确认框）开着时旋转仍有栈悬垂风险（modal_stack 的 restore 指向被销毁的 panel 组），暂未处理。
- Manifest 要点：`usesCleartextTraffic=true`（Moonraker 局域网 ws/http 明文，targetSdk 28+ 默认禁明文必须开）、`INTERNET`/`ACCESS_NETWORK_STATE`、长 `configChanges`（防旋转/键盘事件重建 Activity）、`fullSensor`、`singleInstance`。配置存 `SDL_AndroidGetInternalStoragePath()`（bsp_conf_file.c 的 `__ANDROID__` 分支，应用卸载随包清除）。
- 已知取舍：语言/主题切换均动态重建免重启（主题走 `theme_set_dark` + `panel_mgr_reload` 后回显示设置页）；分辨率变化重建回主面板（导航栈不保留）；无应用内旋转/背光/息屏/缩略图；release 构建以入库的固定测试密钥 `debug-test.p12` 签名（CI 各轮签名一致、可覆盖安装；AGP 自带的 `~/.android/debug.keystore` 每轮新生成会签名冲突，已踩过）。**自更新已支持**（0.7.0 起）：`src/core/self_update_android.c` 实现 `self_update.h` 的 supd_* 同接口（GitHub latest release 查询 → bambu_tls 流式下载 APK 到私有目录 → .md5 边车校验（mbedtls_md5）→ JNI 调 `MainActivity.installApk()` 跳系统安装器）；需要 manifest 的 `REQUEST_INSTALL_PACKAGES` + androidx.core 的 FileProvider（`@xml/file_paths` 覆盖 files 目录），gradle 依赖 `androidx.core:core`。检查更新面板对 Android 开放（panel_update/panel_about/panel_mgr 的门禁是 `BSP_HAS_LINUX_HOST || __ANDROID__`；supd_apply 在 Android 不重启——系统安装器接管）。release job 会给 APK 生成 .md5 边车（自更新校验用）。

---

## 立创实战派（esp32s3-JLC-SZP）显示驱动——排障记录（**已解决**）

现象：背光亮但整屏全黑，串口一切正常（`BSP ready`、无 abort）。根因叠加了三层：

1. **教程文档（`.reff/szp.md`）的参数是错的**：spi_mode=2（下降沿采样，ST7789 要上升沿）、CS 拉低保持。实测可亮的基准是用户 Arduino 工程（`.reff/jlc-shizhanpai-esp32s3-arduino-lvgl` + 其 fork 的 TFT_eSPI，`.reff/tft_espi_umeiko`）。
2. **面板要求每笔 SPI 交易都有 CS 下降沿**（CS 在 PCA9557 P0 上，常低/常高均全黑）。esp_lcd 面板驱动无法经 I2C 扩展器逐笔翻 CS → 本板 BSP **不用 esp_lcd 面板驱动**，直接 SPI master + 手动控 CS/DC（`src/bsp/esp32/bsp_esp32s3_jlc_szp.c`），ST7789 初始化序列照抄 TFT_eSPI `ST7789_Init.h`（含 SWRESET+150ms，本板无 RST 脚）。
3. **PCA9557 其余脚位必须对齐 Arduino 实测状态**：config=0xFA（P1 保持输入）、空闲 output=0xFB（P2=0"摄像头电源"开，疑似与 TFT 逻辑供电共用，P2=1 整屏黑）。

最终可用配置：SPI3 mode 3 @ 80MHz、BGR、横屏 MADCTL=0x68（180°=0xC8）、**必须 INVON**（INVOFF 全屏反色；`bsp_disp_set_invert` 语义取反，同 esp32-st7735s-128_160-ec11）、像素高字节先发。诊断手法：I2C 扫描 + PCA9557 寄存器回读 + 触摸初始化前整屏推红区分 LCD 链路与外设。

---

## JC8048W550 画面 X 方向抽动/撕裂——排障记录（**已解决**）

现象：画面持续 X 方向抖动/抽动，滑动时狂闪。CYD 2432S028R（SPI 屏）无此问题，仅 RGB 并口屏的 JC8048 有。
**完整排坑指南见 `docs/jc8048w550-rgb-display-guide.md`**（机制链、测量方法、LVGL 内部机制、最终方案全部细节）。

### 已确立的事实（用户实测，可信）

- **厂商 Arduino_GFX demo（`tmp/pio_music`，PCLK 16MHz）：画面稳定**。硬件/时序无恙。
- **IDF 5.5.5 官方 rgbtest 例程（`tmp/rgbtest`）：稳定**。
- JC8048W550 当前 PCLK 为 14.5 MHz。#10 复测时 16 MHz 切页抖动，15 MHz 滚动轻微闪烁，14 MHz 开机白屏，12 MHz 循环变色。实测方法见显示指南第 13 节。
- **GFX 的 `Arduino_ESP32RGBPanel` 底层就是 `esp_lcd_new_rgb_panel`**（见 `tmp/pio_music/lib/Arduino_GFX-master/src/databus/Arduino_ESP32RGBPanel.cpp`）——与我们是同一个 IDF 驱动。GFX 稳定的秘诀不在驱动而在用法：**拿到 fb 指针后直接 CPU 写 fb，从不再调 draw_bitmap、从不 msync、从不等 vsync**。注意：GFX 不显式 msync 也能显示正确，是靠每次 flush 近百 KB 的 memcpy 制造 cache 驱逐压力被动回写脏行——**不是**因为"EDMA 经 cache 读 PSRAM 与 CPU 天然一致"（此说法已被证伪，见下方最终方案第 5 条）。
- IDF 驱动 `esp_lcd_panel_rgb.c` 的 `rgb_panel_draw_bitmap`：非 direct 路径每次 flush 都 `esp_cache_msync` **整帧 768KB**（686 行附近）；direct 路径（699 行）只刷脏行。整帧 msync 曾高度怀疑是"每秒抽风"（对上 1Hz 时钟刷新）的元凶。

### 已排除项（逐项实测均仍抽）

1. WiFi 干扰——CLI `wifioff` 彻底关驱动后仍抽
2. XIP（代码/常量放 PSRAM）——开也抽、关也抽（两个方向都测过），已决定不开（与 Arduino 对齐）
3. bounce buffer 10/20 行——两次都出随机细线+狂抽，已弃用（`bounce_buffer_size_px = 0`）
4. LVGL 全屏 PSRAM 缓冲 + PARTIAL——更差，已弃用
5. LVGL DIRECT 模式直渲 fb（`esp_lcd_rgb_panel_get_frame_buffer` 拿 fb 给 LVGL）——**更闪**（边扫边画撕裂可见），已弃用
6. smartdisplay 对齐配置（PLL160M / sram_trans_align=4 / psram_trans_align=64 / idle_low=0）——无改善
7. **GFX 同款 flush 路径：内部 SRAM 60 行缓冲 + flush 逐行 memcpy 直写 fb，完全不调 draw_bitmap/msync**（当前 `bsp_jc8048w550.c` 的状态）——**仍抽**。至此写屏路径与 GFX 完全等价，差异必在别处。
8. 应用代码——`tmp/lvtest` 空 IDF 工程（我们的 sdkconfig + LVGL 9.3 + 同款 flush）跑 lv_demo_widgets 也抽 → 问题在系统层
9. CPU 频率——lvtest 降 160MHz 仍抽；cache/PSRAM/flash 配置与 Arduino 工程 diff 后确认一致

### 根因与最终方案（lvtest 已实测：滑动抽动/卷轴错位消除，静态 39fps 纹丝不动）

排障后期用 ISR 测量实锤了完整机制链：

1. **节拍无抖动**：vsync 间隔 25632~25640µs（<10µs），39.0fps 恒定——不是时序问题。
2. **`dma_late`（vsync 到了 DMA 还没发完上帧=欠载帧）只在用户滑动时飙高**（56/46/89 每 5s）→ LVGL 大面积 memcpy 写 fb 挤爆 MSPI 总线 → EDMA 一帧拉不完 → FIFO 见底 → 单帧脏 → 肉眼"抽动"。佐证：widgets demo 里整屏滑动的 Profile/Shop 页抽，只动小图表的 Analytics 页不抽。
3. **IDF 5.5.5 驱动的两种模式都放大了欠载的后果**：stream 模式 `auto_next_frame=true` LCD 永不停 + DMA 环形链 → 欠载后错位**永久保持**（卷轴错位）；`RESTART_IN_VSYNC` 模式 LCD 不停就重启 DMA，靠跳 FIFO_PRESERVE 像素猜 ISR 延迟，猜错就单帧错位（周期性抽动）。
4. **最终方案 = 自研 rgb44 驱动（`tmp/lvtest/main/rgb44.c`，~300 行）+ LVGL DIRECT 双缓冲**：
   - 传输模型照搬 IDF 4.4（厂商 GFX demo 稳的原因）：`auto_next_frame=false` LCD 每帧扫完自动停 + 一次性 DMA 链 + VSYNC_END ISR 里全量重启（gdma_reset→lcd stop→fifo reset→gdma_start→1us→lcd start）。LCD 停着所以重启零竞态，**欠载帧下一帧必然自愈**。
   - 双 fb（PSRAM 各 768KB）+ vsync 换页（ISR 里只换 `gdma_start` 链头，零拷贝）；LVGL `LV_DISPLAY_RENDER_MODE_DIRECT` 直渲两块 fb，零 memcpy → 总线争抢源头消失。
   - **flush_cb 必须阻塞等换页在 vsync 真正生效再 `flush_ready`**（rgb44 提供 swap 信号量，仅在实际换页的 vsync 给出）：否则 LVGL 缓冲轮转与物理扫描脱钩，会往正在扫描的 fb 里渲染/同步拷贝 → 小元素花屏。
   - **换页前必须 `esp_cache_msync(fb, 整帧, DIR_C2M)` 回写**：S3 的 GDMA 读 PSRAM 不过 cache，CPU 渲染的脏行不回写 EDMA 就一直扫旧数据。小面积更新脏行少、长期驻留 cache → 屏幕显示"没变/微微花"；大面积渲染靠驱逐压力被动回写所以看着正常。这是排障最后一块拼图，用户实测确认修复。

### DIRECT 双缓冲的 LVGL 侧要点（`managed_components/lvgl__lvgl/src/core/lv_refr.c`）

- LVGL 9 自己做双缓冲同步：`refr_sync_areas()` 每帧把上帧渲过的区域从"在屏缓冲"拷到"离屏缓冲"，两块 fb 内容保持一致。
- flush_cb 的 `px_map` = `layer->draw_buf->data`（buf_act 基址，无偏移）。
- **一段刷新有多个脏区时会调多次 flush_cb，且 DIRECT 模式下 `buf_act` 只在最后一次 flush（`flushing_last`）后才交换**（`draw_buf_flush` 1376 行）。中途换页 = 后续脏区渲进正在扫描的 fb。

### 关键源码位置

- 本板 BSP：`src/bsp/esp32/bsp_jc8048w550.c`（rgb44 DIRECT 双缓冲、flush_cb 三条铁律）
- 自研驱动：`src/bsp/esp32/rgb44.c` / `rgb44.h`（4.4 传输模型 + 双 fb vsync 换页 + swap 信号量；实验原型在 `tmp/lvtest/main/`）
- IDF RGB 驱动：`C:/esp/v5.5.5/esp-idf/components/esp_lcd/rgb/esp_lcd_panel_rgb.c`
- 厂商 demo：`tmp/pio_music/src/lvgl_music_gt911_5.0.ino`（LVGL 缓冲 2×800×480/8 像素内部 RAM）

### 第二轮排障备忘（全表字库引入的滑动抽动，已解决）

换 GB2312 全表字库后滑动抽动复发：根因是 5.4MB 字形表在 flash 走 XIP cache 读，
表大 cache 局部性差，文本渲染的 flash 突发在 MSPI 上与 EDMA 扫描争抢 → 帧中
EDMA 饥饿（所有计数器都看不见）。修复：JC8048 链 `_min` 最小子集字体
（`ui_layout.c` 的 `UI_FONT_MIN` 开关），抽动消失。全程细节见 docs 指南第 12 节。
JC8048 当前配置：DIRECT 双缓冲 + -O2 + refr15 + cache line 32B + UI_FONT_MIN=1。

### 排障原则（用户明确要求）

- 不要拉 Arduino core 作依赖；GFX 已经证明就是 esp_lcd，魔改库无意义。
- 每次实验只改一个变量；用 `tmp/pio_music`（25 秒迭代）做驱动级假设验证。
