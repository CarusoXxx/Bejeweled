# 棱光之旅（Bejeweled）—— Qt 图形版工程文件
# 用法：在 Qt Creator 中打开本文件，或执行 build.cmd。

QT += widgets multimedia

TEMPLATE = app
TARGET = Prism
CONFIG += c++17
CONFIG -= app_bundle

# 核心逻辑（src/core）与界面（src/gui）分目录存放，统一用文件名互相包含。
INCLUDEPATH += src/core src/gui

HEADERS += \
    src/core/game.h \
    src/core/shop.h \
    src/gui/ui.h

SOURCES += \
    src/core/game.cpp \
    src/core/shop.cpp \
    src/gui/main.cpp \
    src/gui/ui.cpp \
    src/gui/shop_ui.cpp

RESOURCES += resources/resources.qrc

DESTDIR = .
