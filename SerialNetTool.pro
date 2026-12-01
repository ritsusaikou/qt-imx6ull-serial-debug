QT       += core gui widgets network serialport

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET   = SerialNetTool
TEMPLATE = app
CONFIG  += c++11
CONFIG  -= app_bundle

DEFINES += QT_DEPRECATED_WARNINGS

INCLUDEPATH += src

SOURCES += \
    src/main.cpp \
    src/mainwindow.cpp \
    src/transport.cpp \
    src/logview.cpp \
    src/devicepanel.cpp \
    src/theme.cpp

HEADERS += \
    src/mainwindow.h \
    src/transport.h \
    src/logview.h \
    src/devicepanel.h \
    src/theme.h \
    src/protocol.h

# ---------------- ARM (i.MX6ULL) 本地编译适配 ----------------
# 板端 Qt 头文件位于 /usr/include/arm-linux-gnueabihf/qt5
unix:!macx {
    QT_ARM_INC = /usr/include/arm-linux-gnueabihf/qt5
    exists($$QT_ARM_INC) {
        INCLUDEPATH += $$QT_ARM_INC
        INCLUDEPATH += $$QT_ARM_INC/QtCore $$QT_ARM_INC/QtGui \
                       $$QT_ARM_INC/QtWidgets $$QT_ARM_INC/QtNetwork \
                       $$QT_ARM_INC/QtSerialPort
        QMAKE_CXXFLAGS += -fPIC
    }
    target.path = /root/SerialNetTool
    INSTALLS += target
}

win32 {
    RC_ICONS =
}

RESOURCES += resources.qrc
