# -*- coding: utf-8 -*-
"""生成 GitHub Release 用的发布包。

用法：
    python tools/package_release.py            # 打包 Windows + ARM
    python tools/package_release.py --win      # 只打 Windows
    python tools/package_release.py --arm      # 只打 ARM

产物（release/ 目录）：
    SerialNetTool-<ver>-win-x64.zip
    SerialNetTool-<ver>-linux-armv7-imx6ull.tar.gz
    SHA256SUMS.txt
"""
import argparse
import hashlib
import os
import shutil
import sys
import tarfile
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RELEASE_DIR = os.path.join(ROOT, "release")
STAGING_DIR = os.path.join(RELEASE_DIR, ".staging")

WIN_SRC = os.path.join(ROOT, "dist", "PC")
ARM_SRC = os.path.join(ROOT, "dist", "ARM")

WIN_README = """串口 / 网络调试终端 {ver}  (Windows x64 绿色版)
================================================================

一、运行
    双击 SerialNetTool.exe 即可，无需安装。
    目录内的 DLL 与 platforms/ 等文件夹是 Qt 运行库，请勿删除或改名。

    命令行（可选）：
        SerialNetTool.exe --serial COM9:115200
        SerialNetTool.exe --tcp 192.168.137.91:8888
        SerialNetTool.exe --tcp 192.168.137.91:8888 --panel

二、环境要求
    Windows 10 / 11 x64。
    Windows 11 ARM64 可直接运行本 x64 包（系统自带 x64 仿真），无需另外的 ARM 版本。

三、连接开发板
    串口：USB 转串口接板子调试口，选择 COM 口，115200-8-N-1，点“打开串口”。
          在板端控制台执行  python3 /root/board_agent.py --stdio --tcp 8888 --quiet
          （也可点界面上的“通过串口启动板端服务”）。
    网络：板端执行      python3 /root/board_agent.py --tcp 8888 --daemon --quiet
          PC 端切换到“网络调试”，TCP 客户端，目标 192.168.137.91:8888，点“连接 / 监听”。

四、开发板控制
    右侧“开发板控制”面板可控制 LED、蜂鸣器，并显示按键/触摸事件。
    蜂鸣器为无源器件，由 2.7kHz 方波驱动；声音偏小可用 BEEP FREQ 2000 调整。

五、常见问题
    1) 串口打不开：确认没有被其他串口助手占用。
    2) 网络连不上：先 ping 192.168.137.91；程序已禁用系统代理。
    3) 无中文：本程序使用系统字体，正常系统无需额外设置。

项目主页 / 源码：见仓库 README.md
"""

ARM_README = """串口 / 网络调试终端 {ver}  (i.MX6ULL / Linux ARMv7)
================================================================

一、部署
    把整个目录拷贝到开发板，例如：
        scp -r SerialNetTool-{ver}-linux-armv7-imx6ull root@192.168.137.91:/root/SerialNetTool
    或解压后：
        tar xzf SerialNetTool-{ver}-linux-armv7-imx6ull.tar.gz -C /root
        mv /root/SerialNetTool-{ver}-linux-armv7-imx6ull /root/SerialNetTool

二、运行界面
        cd /root/SerialNetTool
        chmod +x SerialNetTool beepd run.sh
        ./run.sh                                  # 串口调试界面
        ./run.sh --tcp 127.0.0.1:8888             # 连本机代理
        ./run.sh --tcp 127.0.0.1:8888 --panel     # 展开右侧控制面板

    run.sh 会先停掉板载 systemui（否则左上角时钟会覆盖界面），
    并设置 linuxfb 平台与中文字体目录。恢复桌面： /opt/ui/systemui &

三、启动板端代理
    网络方式（推荐，后台常驻）：
        python3 board_agent.py --tcp 8888 --daemon --quiet
    串口方式（占用调试串口控制台，同时仍监听 8888）：
        python3 board_agent.py --stdio --tcp 8888 --quiet

四、依赖
    - 板载 Qt 5.12.9 运行库（出厂镜像自带：libQt5Core/Gui/Widgets/Network/SerialPort）
    - /dev/fb0 (1024x600)、/dev/input/event1（触摸）、event2（按键）
    - 中文字体 /usr/share/fonts/ttf/*.otf
    - beepd 为 GPIO 无源蜂鸣器方波驱动，需与 board_agent.py 同目录或放在 /root/

五、控制协议（ASCII 行协议，\n 结尾）
    PING / VER / STATUS
    LED ON|OFF|TOGGLE|BLINK <ms>
    BEEP ON|OFF|<ms> / BEEP FREQ <hz>
    KEY? / ECHO <text>
    板端上报：EVT KEY DOWN|UP <code>、EVT TOUCH DOWN|MOVE|UP <x> <y>

源码与完整说明见仓库 README.md / docs/设计说明.md
"""


def read_version():
    with open(os.path.join(ROOT, "VERSION"), "r", encoding="utf-8") as f:
        return f.read().strip()


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def make_zip(src_dir, arc_root, out_path, readme_text):
    with zipfile.ZipFile(out_path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for base, dirs, files in os.walk(src_dir):
            dirs.sort()
            for name in sorted(files):
                full = os.path.join(base, name)
                rel = os.path.relpath(full, src_dir)
                z.write(full, os.path.join(arc_root, rel).replace("\\", "/"))
        z.writestr(os.path.join(arc_root, "README.txt").replace("\\", "/"),
                   readme_text.encode("utf-8-sig"))


def make_tar(src_dir, arc_root, out_path, readme_text):
    def set_mode(info):
        name = os.path.basename(info.name)
        if info.isdir():
            info.mode = 0o755
            info.uid = info.gid = 0
            info.uname = info.gname = "root"
            return info
        if name in ("SerialNetTool", "beepd", "run.sh", "board_agent.py"):
            info.mode = 0o755
            info.uid = info.gid = 0
            info.uname = info.gname = "root"
        return info

    with tarfile.open(out_path, "w:gz") as t:
        t.add(src_dir, arcname=arc_root, filter=set_mode)
        data = readme_text.encode("utf-8")
        import io as _io
        info = tarfile.TarInfo(arc_root + "/README.txt")
        info.size = len(data)
        info.mode = 0o644
        info.mtime = int(os.path.getmtime(os.path.join(ROOT, "VERSION")))
        t.addfile(info, _io.BytesIO(data))


def build_win(ver):
    if not os.path.isdir(WIN_SRC):
        print("缺少 dist/PC，先编译 Windows 版")
        return None
    arc = "SerialNetTool-%s-win-x64" % ver
    stage = os.path.join(STAGING_DIR, arc)
    if os.path.isdir(stage):
        shutil.rmtree(stage)
    shutil.copytree(WIN_SRC, stage)
    out = os.path.join(RELEASE_DIR, arc + ".zip")
    make_zip(stage, arc, out, WIN_README.format(ver=ver))
    return out


def build_arm(ver):
    if not os.path.isdir(ARM_SRC):
        print("缺少 dist/ARM，先编译 ARM 版")
        return None
    arc = "SerialNetTool-%s-linux-armv7-imx6ull" % ver
    stage = os.path.join(STAGING_DIR, arc)
    if os.path.isdir(stage):
        shutil.rmtree(stage)
    shutil.copytree(ARM_SRC, stage)
    out = os.path.join(RELEASE_DIR, arc + ".tar.gz")
    make_tar(stage, arc, out, ARM_README.format(ver=ver))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--win", action="store_true")
    ap.add_argument("--arm", action="store_true")
    args = ap.parse_args()
    if not args.win and not args.arm:
        args.win = args.arm = True

    ver = read_version()
    os.makedirs(RELEASE_DIR, exist_ok=True)

    outputs = []
    if args.win:
        p = build_win(ver)
        if p:
            outputs.append(p)
    if args.arm:
        p = build_arm(ver)
        if p:
            outputs.append(p)

    if not outputs:
        sys.exit(1)

    # 校验和覆盖 release 目录下全部发布包，避免单平台打包时丢失另一平台的记录
    all_pkgs = sorted(
        os.path.join(RELEASE_DIR, n) for n in os.listdir(RELEASE_DIR)
        if n.endswith(".zip") or n.endswith(".tar.gz"))
    sums = os.path.join(RELEASE_DIR, "SHA256SUMS.txt")
    with open(sums, "w", encoding="utf-8") as f:
        for p in all_pkgs:
            line = "%s  %s\n" % (sha256(p), os.path.basename(p))
            f.write(line)
            print(line.strip())

    if os.path.isdir(STAGING_DIR):
        shutil.rmtree(STAGING_DIR)

    print("\n发布包已生成：")
    for p in outputs:
        print("  %-60s %6.1f MB" % (os.path.relpath(p, ROOT), os.path.getsize(p) / 1048576.0))
    print("  %-60s" % os.path.relpath(sums, ROOT))


if __name__ == "__main__":
    main()
