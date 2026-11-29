#!/bin/sh
# =============================================================================
# i.MX6ULL 板端编译环境搭建（一次性）
#
# 前提：把下列 deb 包放到开发板 /opt/pkgs/ 目录（在 PC 端用 apt 镜像下载后 scp 上传）
#   gcc-5_5.4.0-6ubuntu1~16.04.12_armhf.deb
#   g++-5_5.4.0-6ubuntu1~16.04.12_armhf.deb
#   cpp-5_5.4.0-6ubuntu1~16.04.12_armhf.deb
#   libgcc-5-dev_5.4.0-6ubuntu1~16.04.12_armhf.deb
#   libstdc++-5-dev_5.4.0-6ubuntu1~16.04.12_armhf.deb
#   binutils_2.26.1-1ubuntu1~16.04.8_armhf.deb
#   libisl15_0.16.1-1_armhf.deb  libmpc3_1.0.3-1_armhf.deb  libmpfr4_3.1.4-1_armhf.deb
#   libc6-dev_2.23-0ubuntu11.3_armhf.deb   linux-libc-dev_4.4.0-210.242_armhf.deb
#   qtbase5-dev_5.12.8+dfsg-0ubuntu2.1_armhf.deb
#   libqt5serialport5-dev_5.12.8-0ubuntu1_armhf.deb
#   qt5-qmake_5.12.8+dfsg-0ubuntu1_armhf.deb
#
# 说明：板子出厂镜像自带 Qt 5.12.9 运行库与 moc/uic/rcc，但缺 gcc。
#      这里使用 glibc 2.23 对应的 Ubuntu 16.04 工具链，保证 ABI 一致。
# =============================================================================
set -e

PKG=/opt/pkgs
TC=/opt/arm-gcc
QT=/opt/qtstage
QTINC=$TC/usr/include/arm-linux-gnueabihf/qt5

echo "[1/7] 解包编译器"
mkdir -p $TC $QT $PKG
cd $PKG
for d in gcc-5_5.4.0-6ubuntu1~16.04.12_armhf.deb \
         g++-5_5.4.0-6ubuntu1~16.04.12_armhf.deb \
         cpp-5_5.4.0-6ubuntu1~16.04.12_armhf.deb \
         libgcc-5-dev_5.4.0-6ubuntu1~16.04.12_armhf.deb \
         libstdc++-5-dev_5.4.0-6ubuntu1~16.04.12_armhf.deb \
         binutils_2.26.1-1ubuntu1~16.04.8_armhf.deb \
         libisl15_0.16.1-1_armhf.deb libmpc3_1.0.3-1_armhf.deb libmpfr4_3.1.4-1_armhf.deb \
         libc6-dev_2.23-0ubuntu11.3_armhf.deb linux-libc-dev_4.4.0-210.242_armhf.deb ; do
    [ -f "$d" ] && dpkg-deb -x "$d" $TC
done

echo "[2/7] 解包 Qt 头文件与 mkspecs"
dpkg-deb -x qtbase5-dev_5.12.8+dfsg-0ubuntu2.1_armhf.deb $QT
dpkg-deb -x libqt5serialport5-dev_5.12.8-0ubuntu1_armhf.deb $QT
dpkg-deb -x qt5-qmake_5.12.8+dfsg-0ubuntu1_armhf.deb $QT

echo "[3/7] 安装头文件目录"
if [ ! -e /usr/include ]; then
    ln -s $TC/usr/include /usr/include
fi
mkdir -p $TC/usr/include/arm-linux-gnueabihf
cp -a $QT/usr/include/arm-linux-gnueabihf/qt5 $TC/usr/include/arm-linux-gnueabihf/ 2>/dev/null || true

echo "[4/7] 合并 mkspecs（feature + module pri）"
SPEC=$QT/usr/lib/arm-linux-gnueabihf/qt5/mkspecs
mkdir -p $SPEC/modules
cp -a $QT/usr/lib/arm-linux-gnueabihf/qt5/mkspecs/modules/. $SPEC/modules/ 2>/dev/null || true
rm -rf /usr/lib/mkspecs
ln -s $SPEC /usr/lib/mkspecs

echo "[5/7] 编译器命令链接"
ln -sf $TC/usr/bin/arm-linux-gnueabihf-gcc-5   $TC/usr/bin/gcc
ln -sf $TC/usr/bin/arm-linux-gnueabihf-g++-5   $TC/usr/bin/g++
ln -sf $TC/usr/bin/arm-linux-gnueabihf-gcc-5   $TC/usr/bin/cc
ln -sf $TC/usr/bin/arm-linux-gnueabihf-g++-5   $TC/usr/bin/c++

echo "[6/7] 补齐多架构库路径"
mkdir -p /usr/lib/arm-linux-gnueabihf /lib/arm-linux-gnueabihf
for f in /lib/lib*.so.*; do
    b=$(basename "$f")
    [ -e "/usr/lib/arm-linux-gnueabihf/$b" ] || ln -s "$f" "/usr/lib/arm-linux-gnueabihf/$b"
    [ -e "/lib/arm-linux-gnueabihf/$b" ]   || ln -s "$f" "/lib/arm-linux-gnueabihf/$b"
done
for a in $TC/usr/lib/arm-linux-gnueabihf/*.a; do
    b=$(basename "$a")
    [ -e "/usr/lib/arm-linux-gnueabihf/$b" ] || ln -s "$a" "/usr/lib/arm-linux-gnueabihf/$b"
done
ln -sf /usr/lib/libGLESv2.so.2 /usr/lib/arm-linux-gnueabihf/libGLESv2.so
ln -sf /usr/lib/libGLESv2.so.2 /usr/lib/arm-linux-gnueabihf/libGLESv2.so.2

echo "[7/7] 自检"
export PATH=$TC/usr/bin:$PATH
export LD_LIBRARY_PATH=$TC/usr/lib/arm-linux-gnueabihf:$TC/usr/lib
cd /tmp
echo 'int main(void){return 0;}' > tc.c
gcc tc.c -o tcheck
rm -f tcheck tc.c
echo "OK: 板端编译环境就绪（/opt/arm-gcc）"
