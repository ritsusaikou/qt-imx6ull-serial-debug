# 在 VMware 虚拟机里交叉编译 ARM 版

> 本文记录的是**已在本机跑通**的流程，不再是待验证方案。

## 环境事实（2026-11-29 实测）

| 项目 | 值 |
| --- | --- |
| 虚拟机 | `E:\Virtual_Machines\ubuntu16_imx6ull\ubuntu16_imx6ull.vmx` |
| 客户机 | Ubuntu 16.04.7 LTS x86_64，IP `192.168.1.103` |
| 账号 | `alientek` / `123` |
| 连接方式 | **SSH（paramiko）**。注意：`vmrun` 的文件接口在该客户机上异常（连 `/` 都报不存在），但 `listProcessesInGuest` 可用；所以走 SSH 更稳 |
| Yocto SDK | `/opt/fsl-imx-x11/4.1.15-2.1.0` |
| SDK 环境脚本 | `.../environment-setup-cortexa7hf-neon-poky-linux-gnueabi` |
| 交叉编译器 | `arm-poky-linux-gnueabi-g++ (GCC) 5.3.0`，`-march=armv7ve -mfpu=neon -mcpu=cortex-a7` |
| SDK 内 Qt | **5.12.9**（qmake 在 `sysroots/x86_64-pokysdk-linux/usr/bin/qmake`） |
| SDK 内 glibc | **2.23**，与板载镜像一致 |
| 编译耗时 | 全工程 `make -j4` 约 **3.5 秒** |

SDK 里的 Qt 与板子出厂镜像同源，产物的 glibc/Qt 记号与板载库匹配：

```
ELF 32-bit LSB executable, ARM, EABI5, interpreter /lib/ld-linux-armhf.so.3
NEEDED libQt5Widgets.so.5 / libQt5Gui.so.5 / libQt5Network.so.5
       libQt5SerialPort.so.5 / libQt5Core.so.5 / libstdc++.so.6 / libc.so.6
```

## 一键交叉编译（从 Windows 执行）

```bash
python tools/vm_build.py
```

脚本做的事：

1. 把 `SerialNetTool.pro` 和 `src/` 打成 tar.gz；
2. SFTP 上传到 `/home/alientek/snt_src.tar.gz`；
3. SSH 执行：
   ```sh
   . /opt/fsl-imx-x11/4.1.15-2.1.0/environment-setup-cortexa7hf-neon-poky-linux-gnueabi
   qmake SerialNetTool.pro CONFIG+=release && make -j4
   ```
4. 把 `SerialNetTool` 取回到 `build/vm/SerialNetTool`。

## 手动在虚拟机里编译

```bash
cd ~/SerialNetTool
bash tools/build_in_vm.sh .
```

脚本会自动 `find /opt -maxdepth 3 -name "environment-setup-*"`、source、检查 qmake 版本、编译并 `file` 验证。

## 部署到开发板并验证

```bash
scp build/vm/SerialNetTool root@192.168.137.91:/root/SerialNetTool/SerialNetTool.vm
ssh root@192.168.137.91 "cd /root/SerialNetTool && chmod +x SerialNetTool.vm && ./SerialNetTool.vm --tcp 127.0.0.1:8888"
```

验证通过后再替换正式二进制：

```bash
cp build/vm/SerialNetTool dist/ARM/SerialNetTool
python tools/package_release.py --arm
```

## 与板端本地编译的关系

| 方案 | 速度 | 依赖 | 用途 |
| --- | --- | --- | --- |
| 虚拟机交叉编译 | 3.5 s | 虚拟机 + SDK | 日常迭代 |
| 板端本地编译 | 2~4 min | 板子在线 + `/opt/arm-gcc` | 发布前最终验证 |

两条路都产出 armv7 硬浮点二进制；板端编译的 `Tag_FP_arch` 是 `VFPv3-D16`，
SDK 编译的是 `VFPv3`，Cortex-A7 两者都支持。

## 实机验证（2026-11-30）

VM 交叉编译的二进制已部署到开发板并验证：

- `./run.sh --tcp 127.0.0.1:8888 --panel` 正常启动，中文、framebuffer、触摸事件上报都正常；
- 自动 `STATUS` 同步后 LED 卡片显示“点亮”，与板端实际状态一致；
- 截图见 `docs/screens/arm_board.png`。

验证时发现并修复了一个布局问题：Qt linuxfb 报告 `dpr=1.00`、窗口 `994x580`，
但按 `availableGeometry().width() < 1180` 判断窄屏在部分缩放下会失效，导致三栏被挤在 1024 宽度里。
已改为按**物理像素**判断（`geometry().width() * devicePixelRatio()`），
窄屏点开控制面板时用面板替换左栏。

另外：板子上如果还跑着 `/opt/netguard/ng` 之类的全屏程序，它会直接写 `/dev/fb0`，
截屏/演示前需要 `pkill -f /opt/netguard/ng`，否则界面会互相覆盖（没有窗口管理器）。

## 已知问题

- `vmrun` 的 `CopyFileFromHostToGuest` / `directoryExistsInGuest` 在该客户机上报
  "A file was not found" / "The directory does not exist"，但认证和进程枚举正常，
  原因未深究；改用 SSH 后一切正常。
- 虚拟机里 `/usr/bin/qmake` 是坏的 qt4 包装脚本，必须 `source` SDK 后再用 `qmake`。
- 编译产物不要留在 `dist/ARM` 里做试验，否则 `package_release.py --arm` 会把多余文件打进包；
  临时产物放 `build/vm/`。
