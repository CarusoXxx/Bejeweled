#pragma once
#include "game.h"
#include <QtWidgets>
struct Skin
{
    QString name, bg, base, panel, ink, accent, contrast;
};
class Window : public QWidget
{
  public:
    enum Page
    {
        Home,
        Levels,
        Play,
        Pause,
        Win,
        Loss,
        Ranks
    };
    Page page = Home;
    Level levels[5];
    GameState g{}, shown{};
    QSettings prefs;
    int skin = 0, unlocked = 0, rankLevel = 0, selected = -1, tool = -1, ha = -1, hb = -1, from = -1, to = -1;
    QString note;
    QElapsedTimer elapsed;
    QTimer timer;
    QList<QPair<QRect, int>> hits;
    QPoint mouse{-1, -1};
    Skin t;
    // 窗口初始化与关卡
    Window();
    void resetChoice();
    void begin(int n);
    // 通关结算与排行榜
    QString key();
    void finish();
    // 动画播放与棋盘操作
    int duration();
    void tick();
    void act(int i);
    // 存档与恢复
    void save();
    void restore();
    // 鼠标事件与菜单操作
    QPoint logical(QMouseEvent *e) const;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void action(int id);
    // 界面控件与宝石绘制
    void label(QPainter &p, QRect r, QString s, int size, QString color = "", bool bold = false);
    void box(QPainter &p, QRect r, QColor color, bool marked = false);
    void button(QPainter &p, QRect r, QString text, int id, bool primary = false, bool enabled = true);
    void gem(QPainter &p, QPointF pos, int type, double radius, int style);
    // 棋盘和页面布局
    void board(QPainter &p);
    void paintEvent(QPaintEvent *) override;
};
