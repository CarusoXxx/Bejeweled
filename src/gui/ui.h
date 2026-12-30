#pragma once

#include "game.h"
#include "shop.h"

#include <QtWidgets>

// 一套界面主题的全部配色。
struct Skin
{
    QString name;     // 主题名称
    QString bg;       // 窗口背景渐变起始色
    QString base;     // 窗口背景渐变结束色
    QString panel;    // 面板底色
    QString ink;      // 正文文字颜色
    QString accent;   // 强调色（主按钮、进度条、当前分数）
    QString contrast; // 主按钮上的文字颜色
};

// 游戏主窗口：自绘整个界面，并按页面状态分发鼠标 / 键盘操作。
class Window : public QWidget
{
  public:
    // 界面页面：主菜单、关卡选择、游戏中、暂停、胜利、失败、排行榜。
    enum Page
    {
        Home,
        Levels,
        Play,
        Pause,
        Win,
        Loss,
        Ranks,
        Shop
    };

    // ------------------------------------------------------------ 状态数据
    Page page = Home;
    Level levels[5] = {};          // 当前关卡配置（来自 levels.txt 或内置默认值）
    GameState g{};                 // 真实游戏状态
    GameState shown{};             // 当前屏幕上显示的动画快照
    QSettings prefs;               // 主题、解锁进度、排行榜、存档等本地配置

    // 新增商城数据（长期库存与单局状态分别记录）。
    PlayerData player;
    ItemState items;
    Page shopBack = Home;
    int winReward = 0;
    bool savedCurrent = false;
    void loadPlayer();
    void savePlayer();
    void invalidateSavedGame();
    void openShop(Page back);
    void finishAction();
    void drawShop(QPainter &p);

    int skin = 0;       // 当前主题下标 0～3
    int unlocked = 0;   // 已解锁到的最远关卡下标
    int rankLevel = 0;  // 排行榜当前查看的关卡
    int selected = -1;  // 已选中的棋盘格（0～63），-1 表示无
    int tool = -1;      // 当前道具：0 锤、1 炸弹、2 重排、3 提示、6 自由交换、7 宝石变色
    int ha = -1, hb = -1; // 提示高亮的两格
    int from = -1, to = -1; // 正在播放交换动画的两格

    int mode = 0;       // 0 步数模式；1 计时模式
    int timeLeft = 0;   // 计时模式剩余秒数
    bool muted = false; // 是否关闭背景音乐和音效

    QString note;        // 页面底部的提示文字
    QElapsedTimer elapsed; // 当前动画帧已经播放的时间
    QTimer timer;        // 动画帧刷新定时器（约 60 FPS）
    QTimer clock;        // 计时模式秒表（1 秒一跳）

    QList<QPair<QRect, int>> hits; // 本帧可点击区域及其操作编号
    QPoint mouse{-1, -1};          // 鼠标在逻辑坐标中的位置
    Skin t;                        // 当前主题的配色缓存

    // ------------------------------------------------------------ 窗口初始化与关卡
    Window();
    int limit(int n); // 第 n 关在计时模式下的限时（秒）
    void seconds();   // 秒表到时处理
    void resetChoice(); // 清空宝石选择、道具选择、提示高亮和提示文字
    void begin(int n);  // 开始第 n 关

    // ------------------------------------------------------------ 通关结算与排行榜
    QString key(); // 当前排行榜关卡对应的 QSettings 键
    void finish(); // 动画播完后判定胜负、解锁下一关并记录排行榜

    // ------------------------------------------------------------ 动画播放与棋盘操作
    int duration();  // 当前队首动画帧的播放时长（毫秒）
    void tick();     // 定时推进动画帧
    void act(int i); // 玩家点击第 i 格：交换宝石或使用道具

    // ------------------------------------------------------------ 存档与恢复
    void save();    // 把当前进度写入 QSettings（带 SHA-256 校验）
    void restore(); // 读取并校验存档，成功后进入游戏页面

    // ------------------------------------------------------------ 鼠标 / 键盘事件与菜单操作
    QPoint logical(QMouseEvent *e) const; // 将窗口坐标换算为 1040×760 的逻辑坐标
    void mouseMoveEvent(QMouseEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override; // F11 切换全屏，Esc 退出全屏
    void action(int id); // 执行按钮操作编号

    // ------------------------------------------------------------ 界面绘制
    void label(QPainter &p, QRect r, QString s, int size, QString color = "", bool bold = false);
    void box(QPainter &p, QRect r, QColor color, bool marked = false);
    void button(QPainter &p, QRect r, QString text, int id, bool primary = false, bool enabled = true);

    // 绘制一颗宝石；special 为 0 时画普通宝石，否则叠加特殊宝石标记。
    void gem(QPainter &p, QPointF pos, int type, double radius, int style, int special = 0);

    // 绘制整个窗口：棋盘页调用 board()，其余页面在这里直接绘制。
    void board(QPainter &p);
    void paintEvent(QPaintEvent *) override;
};
