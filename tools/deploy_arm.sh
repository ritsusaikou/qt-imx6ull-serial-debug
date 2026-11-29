#!/bin/sh
# 从 PC 同步源码到开发板编译，并取回 ARM 二进制
# 用法： sh tools/deploy_arm.sh [root@192.168.137.91]
set -e

BOARD=${1:-root@192.168.137.91}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
SSH_OPTS="-o StrictHostKeyChecking=no -o HostKeyAlgorithms=+ssh-rsa -o PubkeyAcceptedKeyTypes=+ssh-rsa"
DEST=/root/SerialNetTool

echo "[1/3] 同步源码到 $BOARD:$DEST"
ssh $SSH_OPTS "$BOARD" "mkdir -p $DEST"
tar cf - -C "$ROOT" SerialNetTool.pro src | ssh $SSH_OPTS "$BOARD" "cd $DEST && tar xf -"

echo "[2/3] 板端编译"
ssh $SSH_OPTS "$BOARD" "sh -s" < "$ROOT/tools/build_on_board.sh"

echo "[3/3] 取回二进制"
mkdir -p "$ROOT/dist/ARM"
scp $SSH_OPTS "$BOARD:$DEST/SerialNetTool" "$ROOT/dist/ARM/"
cp "$ROOT/board/run_arm.sh" "$ROOT/dist/ARM/run.sh"
cp "$ROOT/board/board_agent.py" "$ROOT/dist/ARM/"
echo "完成：dist/ARM/SerialNetTool"
