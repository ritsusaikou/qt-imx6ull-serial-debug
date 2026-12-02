# 串口 / 网络调试终端（i.MX6ULL 嵌入式课设）

一套 Qt 编写的调试工具，把**串口调试**、**网络调试**和**开发板外设控制**集成在同一个界面里，
同一份源码可分别编译为 **Windows x64 版**和 **Linux/ARMv7（armhf）版**（运行在 i.MX6ULL 开发板上）。

![串口调试](docs/screens/ui_serial.png)

| PC 网络调试 + 开发板控制 | Linux/ARMv7 版运行效果 |
| --- | --- |
| ![网络调试](docs/screens/ui_control.png) | ![Linux/ARMv7 版](docs/screens/arm_board.png) |

---

## 0. 先搞清楚三个角色

| 角色 | 跑在哪 | 必须吗 | 作用 |
| --- | --- | --- | --- |
| **上位机 SerialNetTool** | PC（Windows x64；Win11 ARM64 可直接跑 x64 包） | 必须 | 你操作的界面：发指令、看日志 |
| **板端代理 board_agent.py** | i.MX6ULL | 要控制硬件就必须 | 收指令 → 写 sysfs / 读按键触摸 → 回状态 |
| **Linux/ARMv7 版 SerialNetTool** | i.MX6ULL 的屏幕 | 可选 | 让板子自己也能当调试终端（课设要求“提供 ARM 版”） |

**为什么板子上要放东西？**
串口和网线只是“传话”，PC 没法直接操作板子的 GPIO。必须有进程在板子上把
`LED ON` 翻译成 `echo 1 > /sys/class/leds/sys-led/brightness`。
这个进程就是 `board_agent.py`：一个 16 KB 的 Python 脚本，拷上去 `python3` 跑起来即可，
**不用安装、不用编译**。如果只想看串口打印、不控制硬件，板子上什么都不用放。

```
┌──────────────┐   串口 COM9 / TCP 8888   ┌─────────────────────────┐
│ PC 上位机     │ ───────────────────────→ │ 板端代理 board_agent.py  │
│ (调试的人)    │ ←─────────────────────── │  ↓ 写 sysfs / 读 evdev   │
└──────────────┘   OK / EVT / STATUS       │  LED、蜂鸣器、按键、触摸  │
                                           └─────────────────────────┘
```

---

## 1. 功能

### 串口调试
- 端口自动枚举（默认选中 COM9）、刷新，波特率 1200~1500000 可编辑，数据位/校验位/停止位/流控齐全
- 接收区：HEX / ASCII 切换、时间戳、自动换行、自动滚动、关键字过滤、暂停显示、清空、保存日志
- 串口分包自动续行，终端式显示，不会把一句话拆成多行
- ANSI 颜色解析（默认开启）：板端 shell 的彩色提示符按终端配色渲染，ESC 控制符不再以 `[1;31m` 之类的乱码出现；关闭后显示原始字节
- **调试阶段识别**：从串口输出判断当前处于 U-Boot / 内核启动 / Linux，顶栏实时显示；U-Boot 下提示网络调试不可用
- **一键探测板端 IP**：串口执行 `ip addr`，自动填入网络面板，随后可直接切网络调试
- **一键部署板端代理**：把内置的 `board_agent.py` 经串口分块传输到板子（base64 + 校验），约 3 秒完成，无需另开终端或 scp
- 发送区：HEX/ASCII、追加 CRLF、Ctrl+Enter 发送、定时发送、历史发送
- 收发字节数 / 帧数统计，运行时长

### 网络调试
- **SSH 命令**：调用本机 ssh 建立常驻 PTY 会话（需免密登录）
  - 默认「终端模式」：保留提示符与回显，输入框回车即发，像终端一样连续敲；取消勾选则回到“只显示命令结果”
  - `cd`、`export`、`alias` 在会话内保持；输出会去掉提示符、回显与 ANSI 控制符
  - 每条命令用 `__SNT_DONE__<退出码>` 标记切分，超时 20 s 自动截断
  - SSH / Linux shell 下点「LED 亮/灭/翻转、查询状态、蜂鸣」会自动翻译成正点原子文档里的标准命令：
    先 `echo none > /sys/class/leds/sys-led/trigger` 切走 heartbeat，再写 brightness；蜂鸣器直接写 brightness
  - 识别到 U-Boot 时外设按钮置灰：U-Boot 没有 LED/蜂鸣器服务
- TCP 客户端 / TCP 服务端 / UDP 三种模式
- 本地地址、本地端口、目标地址、目标端口可配置
- TCP 服务端支持多客户端接入，发送时广播
- UDP 一个数据报一条指令，板端代理同样监听 8888/UDP 并回包
- 板端代理由 `/etc/init.d/snt-agent` 开机自启，重启后 TCP/UDP 8888 常驻
- 与串口共用同一套日志、发送与统计；外设控制统一放在右侧面板

### 开发板控制（LED / 蜂鸣器 / 按键 / 触摸）
- 右上角「开发板控制」面板，网络模式下一键连接 `192.168.137.91:8888`
- LED：亮 / 灭 / 翻转；蜂鸣器：200ms / 常响 / 关闭；一键全部关闭
- 状态卡片实时显示 LED、蜂鸣器、按键、触摸坐标
- 板端主动上报按键与触摸事件，PC 端实时刷新
- 串口模式下可一键向调试串口发送「启动板端服务」命令

---

## 2. 发布包（Release）

`release/` 下是可直接分发的压缩包，命名遵循 GitHub Release 习惯：

| 平台 | 文件 | 使用方式 |
| --- | --- | --- |
| Windows x64 | `SerialNetTool-1.0.0-win-x64.zip` | 解压，双击 `SerialNetTool.exe` |
| i.MX6ULL (Linux ARMv7) | `SerialNetTool-1.0.0-linux-armv7-imx6ull.tar.gz` | 解压到板子 `/root`，`./run.sh` |

Windows 11 ARM64 可直接运行 x64 包（系统自带 x64 仿真）。
校验和见 `release/SHA256SUMS.txt`。

重新打包：`python tools/package_release.py`（版本号取自 `VERSION`）。
发布流程、Windows on ARM 原生构建、安装包制作见 [docs/发布与运行.md](docs/发布与运行.md)。

## 3. 目录结构

```
SerialNetTool.pro           qmake 工程（Qt5 / Qt6 通用）
VERSION                     版本号（打包脚本读取）
.github/workflows/release.yml  打 tag 自动构建 Windows 包并发布
src/
  main.cpp                  程序入口、命令行参数
  mainwindow.h/.cpp         主窗口、串口/网络页面、收发逻辑
  transport.h/.cpp          通信抽象：串口 / TCP客户端 / TCP服务端 / UDP
  devicepanel.h/.cpp        开发板控制面板
  logview.h/.cpp            彩色日志视图
  theme.h/.cpp              主题、图标、QSS
  protocol.h                板端控制协议常量
board/
  board_agent.py            板端指令代理（TCP + 串口控制台）
  beepd.c                   GPIO 无源蜂鸣器方波驱动
  run_arm.sh                板端启动脚本（framebuffer + 中文字体）
tools/
  build_on_board.sh         板端编译脚本
  setup_arm_toolchain.sh    板端编译环境搭建（一次性）
  deploy_arm.sh             从 PC 一键同步 + 编译 + 部署
  mock_agent.py             本地模拟板端，便于无板调试
dist/
  PC/                       Windows 可执行程序 + 运行库（windeployqt）
  ARM/                      ARM 可执行程序 + 板端脚本
release/                    Release 压缩包 + SHA256SUMS.txt
docs/
  设计说明.md               架构、协议、关键实现与测试记录
  发布与运行.md             各平台运行方式、打包与 GitHub Release 流程
  screens/                  界面截图
```

---

## 4. PC 版

### 直接运行
双击 `dist/PC/SerialNetTool.exe`（已带 Qt 运行库，无需安装 Qt）。

命令行直连：
```bat
SerialNetTool.exe --serial COM9:115200
SerialNetTool.exe --tcp 192.168.137.91:8888
SerialNetTool.exe --tcp 192.168.137.91:8888 --panel
```

### 用 Qt Creator 编译
1. 打开 `SerialNetTool.pro`
2. 选择 Desktop Qt 6.11.2 MinGW 64-bit 套件
3. 构建运行

> 本机 Qt 6.11.2 默认未安装 SerialPort 模块，已用 Qt 官方 qtserialport 源码编译并安装到
> `D:/dev-tools/Qt/6.11.2/mingw_64`。

---

## 5. Linux/ARMv7 版（i.MX6ULL，可选）

板子出厂镜像自带 Qt 5.12.9 运行库和 `moc/uic/rcc`，但没有编译器。项目在板端本地编译，
生成的二进制与板载 glibc 2.23 完全匹配。

### 5.1 一次性准备编译环境
把 `tools/setup_arm_toolchain.sh` 和所需的 deb 包（脚本头部有清单）上传到板子：
```sh
scp tools/setup_arm_toolchain.sh root@192.168.137.91:/root/
scp debs/*.deb                    root@192.168.137.91:/opt/pkgs/
ssh root@192.168.137.91 "sh /root/setup_arm_toolchain.sh"
```

### 5.2 编译
```sh
# PC 端执行（会同步源码、调用板端编译）
sh tools/deploy_arm.sh
```
或直接在板子上：
```sh
cd /root/SerialNetTool
export PATH=/opt/arm-gcc/usr/bin:$PATH
export LD_LIBRARY_PATH=/opt/arm-gcc/usr/lib/arm-linux-gnueabihf:/opt/arm-gcc/usr/lib
qmake SerialNetTool.pro -spec linux-g++
make -j2
```

### 5.3 运行
```sh
cd /root/SerialNetTool
./run.sh                              # 串口调试界面
./run.sh --tcp 127.0.0.1:8888         # 直接连本机代理
./run.sh --tcp 127.0.0.1:8888 --panel # 同时展开右侧控制面板
```
`run.sh` 做了三件事：停掉板载 systemui（否则左上角时钟会盖住界面）、
指定 `QT_QPA_PLATFORM=linuxfb`、指定中文字体目录 `QT_QPA_FONTDIR=/usr/share/fonts/ttf`。

### 5.4 启动板端代理
```sh
# 网络方式（后台常驻，上位机 TCP 连 8888）
python3 /root/board_agent.py --tcp 8888 --daemon --quiet

# 串口方式（占用调试串口控制台，同时仍监听 8888）
python3 /root/board_agent.py --stdio --tcp 8888 --quiet
```
串口方式也可以在上位机里点「通过串口启动板端服务」自动发送该命令。

---

## 6. 控制协议

ASCII 文本，每行以 `\n` 或 `\r\n` 结束。

| 指令 | 说明 | 返回 |
| --- | --- | --- |
| `PING` | 心跳 | `PONG` |
| `VER` | 版本 | `VER BoardAgent 1.0` |
| `STATUS` | 查询状态 | `STATUS LED=1 BEEP=0 KEY=0 TOUCH=512,300` |
| `LED ON` / `LED OFF` / `LED TOGGLE` | 控制 sys-led | `OK LED=1` |
| `LED BLINK 400` | 按周期闪烁 | `OK BLINK=400` |
| `BEEP ON` / `BEEP OFF` | 蜂鸣器常响 / 关闭 | `OK BEEP=1` |
| `BEEP 200` | 鸣响 200ms | `OK BEEP=200` |
| `BEEP FREQ 2700` | 设置驱动频率 | `OK FREQ=2700` |
| `KEY?` | 读取按键 | `KEY=0` |
| `ECHO 文本` | 回显 | `ECHO 文本` |

板端主动上报：

```
EVT KEY DOWN 28
EVT KEY UP 28
EVT TOUCH DOWN 412 268
EVT TOUCH MOVE 468 291
EVT TOUCH UP 468 291
EVT LED 1
```

---

## 7. 常见问题

**蜂鸣器不响？**
板载 beep 是 `gpio-leds` 设备（GPIO1_IO01，低有效），配的是**无源蜂鸣器**，
给恒定高电平只会「咔」一声。项目用 `beepd` 输出 2.7kHz 方波驱动，
`BEEP OFF` 会结束方波进程并把 GPIO 拉低。若声音偏小，可用
`BEEP FREQ 2000` 或 `BEEP FREQ 3000` 找到该蜂鸣器的谐振点。

**串口能打开但没反应？**
调试串口默认是板子的 shell 控制台。要在串口下控制硬件，需先让控制台进入代理模式：
`python3 /root/board_agent.py --stdio --tcp 8888 --quiet`（或点界面上的按钮）。

**网络连不上 192.168.137.91？**
先确认 PC 能 ping 通板子；程序内部已强制 `NoProxy`，避免被系统代理拦截局域网地址。

**板子上界面没有中文？**
用 `run.sh` 启动，或手动 `export QT_QPA_FONTDIR=/usr/share/fonts/ttf`。

**板子上界面被时钟挡住？**
`killall systemui`，或直接用 `run.sh`。恢复：`/opt/ui/systemui &`。
