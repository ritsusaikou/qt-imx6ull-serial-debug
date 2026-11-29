#!/bin/sh
set -e
export PATH=/opt/arm-gcc/usr/bin:$PATH
export LD_LIBRARY_PATH=/opt/arm-gcc/usr/lib/arm-linux-gnueabihf:/opt/arm-gcc/usr/lib
cd /root/SerialNetTool
qmake SerialNetTool.pro -spec linux-g++ CONFIG+=release
make -j2
ls -l SerialNetTool
