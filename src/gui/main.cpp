// 图形版入口：创建 Qt 应用并显示主窗口。
// 控制台版入口位于 src/console/main.cpp，两者各自编译为独立程序。
#include "ui.h"

#include <QApplication>
#include <QDir>

#include <ctime>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    // 统一从可执行文件所在目录读取 levels.txt，保证双击运行时也能找到配置。
    QDir::setCurrent(app.applicationDirPath());

    // 核心逻辑使用 C 标准库随机数生成宝石；棋盘初始化依赖 rand()。
    srand(static_cast<unsigned>(time(nullptr)));

    Window window;
    window.show();
    return app.exec();
}
