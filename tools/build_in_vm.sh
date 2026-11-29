#!/bin/bash
# 在正点原子 Ubuntu 虚拟机里交叉编译 SerialNetTool
#
# 用法（在虚拟机里执行）：
#     bash build_in_vm.sh /home/atom/SerialNetTool
#
# 依赖：虚拟机自带的 Yocto SDK（/opt/*/environment-setup-*）
# 产物：当前目录下的 SerialNetTool（ARM 可执行文件）

set -e

PROJ=${1:-$PWD}
cd "$PROJ"

echo "== 0. 系统信息 =="
uname -a
cat /etc/os-release 2>/dev/null | head -2 || true

echo
echo "== 1. 查找 Yocto SDK =="
SDK=$(find /opt -maxdepth 3 -name "environment-setup-*" 2>/dev/null | head -1 || true)
if [ -z "$SDK" ]; then
    echo "未在 /opt 下找到 environment-setup-*，列出 /opt 与 /usr/local/arm 供排查："
    ls /opt 2>/dev/null || true
    ls /usr/local/arm 2>/dev/null || true
    echo
    echo "如果只有独立交叉编译器（如 /usr/local/arm/gcc-linaro-*），"
    echo "还需要一份带 Qt 5.12.9 头文件和库的 sysroot 才能编译本项目。"
    exit 1
fi
echo "SDK: $SDK"

# shellcheck disable=SC1090
. "$SDK"

echo
echo "== 2. 工具链与 qmake =="
echo "CC  = ${CC:-未设置}"
echo "CXX = ${CXX:-未设置}"
if ! command -v qmake >/dev/null 2>&1; then
    echo "SDK 中找不到 qmake：请确认该 SDK 包含 qtbase 开发文件。"
    exit 1
fi
qmake -v

echo
echo "== 3. 编译 =="
qmake SerialNetTool.pro CONFIG+=release
make -j"$(nproc)"

echo
echo "== 4. 产物 =="
file SerialNetTool
ls -lh SerialNetTool
echo
echo "下一步：把 SerialNetTool 拷到开发板"
echo "  scp SerialNetTool root@192.168.137.91:/root/SerialNetTool/"
echo "  ssh root@192.168.137.91 'cd /root/SerialNetTool && chmod +x SerialNetTool && ./run.sh'"
