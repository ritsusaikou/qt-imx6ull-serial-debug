#!/bin/sh
# i.MX6ULL 板端启动脚本：framebuffer + 中文字体
# 用法： ./run.sh [--tcp 192.168.137.91:8888]
cd "$(dirname "$0")" || exit 1

# 板载系统 UI 会在左上角绘制时钟，覆盖本程序界面，演示前先停掉
pkill -f /opt/ui/systemui 2>/dev/null

export QT_QPA_PLATFORM=linuxfb
export QT_QPA_PLATFORM_PLUGIN_PATH=/usr/lib/plugins/platforms
export QT_QPA_FONTDIR=/usr/share/fonts/ttf

exec ./SerialNetTool "$@"
