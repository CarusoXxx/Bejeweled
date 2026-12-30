#include "ui.h"

#include <QAudioOutput>
#include <QMediaPlayer>
#include <QSoundEffect>
#include <cmath>
#include <algorithm>
#include <QDataStream>
#include <QCryptographicHash>

// ============================================================================
//  棱光之旅 —— Qt 图形界面实现
//
//  文件分区：
//    1. 音频、主题与动画工具
//    2. 窗口初始化与关卡
//    3. 通关结算与排行榜
//    4. 动画播放与棋盘操作
//    5. 存档与恢复
//    6. 鼠标 / 键盘事件与菜单操作
//    7. 界面绘制（控件、宝石、棋盘、各页面）
//
//  界面统一使用 1040×760 的逻辑坐标绘制，窗口可自由缩放；
//  鼠标坐标经 logical() 换算回逻辑坐标后再参与点击判定。
// ============================================================================

// ------------------------------------------------------------ 1. 音频
// 背景音乐循环播放，音效由 QSoundEffect 即时触发。
// 音效编号见 game.h 的 SoundId：1 普通消除、2 连锁、3 特殊宝石、
// 4 彩虹、5 无效交换、6 道具、7 通关。
static QMediaPlayer *music = nullptr;
static QAudioOutput *speaker = nullptr;
static QSoundEffect *fx[8] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
static bool quiet = false;

static void beep(int kind)
{
    if (quiet || kind < SOUND_MATCH || kind > SOUND_WIN || !fx[kind])
        return;
    fx[kind]->stop();
    fx[kind]->play();
}

// ------------------------------------------------------------ 主题与动画工具
// 四套主题：暗黑魔幻、卡通休闲、极简现代、像素复古。
const Skin skins[] = {{"暗黑魔幻", "#281d49", "#0b0c20", "#302653", "#fff1da", "#ffcd80", "#38203b"},
                      {"卡通休闲", "#adecf4", "#fff2cc", "#fffdf3", "#32335c", "#e54b71", "#ffffff"},
                      {"极简现代", "#ebf5f1", "#d1dfdc", "#ffffff", "#153b39", "#00796b", "#ffffff"},
                      {"像素复古", "#161434", "#070a20", "#242553", "#e0f5ff", "#60ffcc", "#101339"}};

struct Frame
{
    GameState state;
    int kind;
}; // 0 交换，1 消除，2 下落，3 重排

static QList<Frame> frames;

// 作为核心的 onDrop 回调：把每个动画阶段的棋盘状态压入帧队列。
static void capture(const GameState &s, bool filled)
{
    frames.append(Frame{s, filled ? 2 : 1});
}

// 根据棋盘的一维位置计算宝石中心的逻辑坐标。
static QPointF center(int i)
{
    return {106. + 72 * (i % 8), 144. + 72 * (i / 8)};
}

// 根据一维位置读取棋盘中的宝石颜色。
static int gemAt(const GameState &s, int i)
{
    return s.board[i / 8][i % 8];
}

// 查找一组可以形成消除（或涉及彩虹）的相邻宝石，用作提示。
static bool hintPair(const GameState &s, int &a, int &b)
{
    for (int i = 0; i < 64; i++)
        for (int j : {i + 1, i + 8})
        {
            auto copy = s;
            if (trySwap(copy, i / 8, i % 8, j / 8, j % 8))
            {
                a = i;
                b = j;
                return true;
            }
        }
    return false;
}

// ------------------------------------------------------------ 2. 窗口初始化与关卡
// 初始化窗口大小、主题、关卡、定时器和音频，并注册核心回调。
Window::Window() : prefs(QSettings::IniFormat, QSettings::UserScope, "PrismCourse", "Prism")
{
    setWindowTitle("棱光 · 三消之旅");
    // 允许自由缩放与最大化；默认尺寸按屏幕可用区域等比缩小，窗口居中
    setMinimumSize(860, 620);
    auto available = QGuiApplication::primaryScreen()->availableSize();
    QSize def = QSize(1040, 760).scaled(available.width() - 24, available.height() - 68, Qt::KeepAspectRatio);
    resize(def);
    move((available.width() - def.width()) / 2, (available.height() - def.height()) / 2);
    setMouseTracking(true);
    skin = qBound(0, prefs.value("theme").toInt(), 3);
    unlocked = qBound(0, prefs.value("open").toInt(), 4);
    if (!loadLevels("levels.txt", levels, 5))
        loadDefaultLevels(levels);
    loadPlayer();
    onDrop = capture;
    onSound = beep;
    connect(&timer, &QTimer::timeout, this, [this] { tick(); });
    connect(&clock, &QTimer::timeout, this, [this] { seconds(); });
    // 音频初始化：背景音乐无限循环，七种音效各备一个实例。
    muted = prefs.value("mute").toBool();
    quiet = muted;
    speaker = new QAudioOutput(this);
    speaker->setVolume(.35);
    music = new QMediaPlayer(this);
    music->setAudioOutput(speaker);
    music->setSource(QUrl("qrc:/sounds/bgm.wav"));
    music->setLoops(QMediaPlayer::Infinite);
    const char *names[] = {"match", "combo", "special", "rainbow", "invalid", "tool", "win"};
    for (int k = 0; k < 7; k++)
    {
        fx[k + 1] = new QSoundEffect(this);
        fx[k + 1]->setSource(QUrl(QString("qrc:/sounds/%1.wav").arg(names[k])));
        fx[k + 1]->setVolume(.7);
    }
    if (!muted)
        music->play();
}

// 计时模式下每关限时 = 可用步数 × 5 秒。
int Window::limit(int n)
{
    return levels[n].moves * 5;
}

// 秒表每秒触发一次：只在游戏进行中倒计时，归零即结算。
void Window::seconds()
{
    if (page != Play || mode != 1 || timeLeft <= 0)
        return;
    if (--timeLeft <= 0)
    {
        timeLeft = 0;
        finish();
    }
    update();
}

// 取消宝石选择、道具选择、提示高亮和临时提示文字。
void Window::resetChoice()
{
    selected = tool = ha = hb = -1;
    note.clear();
}

// 开始指定关卡：重置游戏状态并启动秒表。
void Window::begin(int n)
{
    resetItems(items);
    savedCurrent = false;
    winReward = 0;
    startLevel(g, levels, n);
    shown = g;
    page = Play;
    resetChoice();
    timeLeft = limit(n);
    clock.start(1000);
}

// ------------------------------------------------------------ 3. 通关结算与排行榜
// 生成当前查看的排行榜关卡对应的 QSettings 键。
QString Window::key()
{
    return "rank/" + QString::number(rankLevel);
}

// 动画播完后调用：停止定时器，按分数判定胜负，并更新解锁进度与排行榜。
void Window::finish()
{
    timer.stop();
    hits.clear();
    frames.clear();
    g.busy = false;
    shown = g;
    if (page == Win || page == Loss) // 计时模式时间到时动画可能还没播完，避免重复结算
        return;
    if (g.score >= levels[g.level].targetScore)
    {
        page = Win;
        clock.stop();
        invalidateSavedGame();
        winReward = rewardCoins(player, g.level, g.score);
        savePlayer();
        clearHistory(items);
        beep(SOUND_WIN);
        rankLevel = g.level;
        unlocked = qMax(unlocked, qMin(4, g.level + 1));
        prefs.setValue("open", unlocked);
        update();
        auto name = QInputDialog::getText(this, "挑战成功", "排行榜昵称", QLineEdit::Normal,
                                          prefs.value("name", "玩家").toString())
                        .trimmed()
                        .left(12);
        if (name.isEmpty())
            name = "玩家";
        prefs.setValue("name", name);
        auto list = prefs.value(key()).toList();
        list.append(
            QVariant(QVariantList{g.score, g.movesLeft, QDateTime::currentDateTime().toMSecsSinceEpoch(), name}));
        std::stable_sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
            auto x = a.toList(), y = b.toList();
            for (int i : {0, 1})
                if (x[i] != y[i])
                    return x[i].toInt() > y[i].toInt();
            return x[2].toLongLong() < y[2].toLongLong();
        });
        prefs.setValue(key(), list.mid(0, 10));
        prefs.sync();
    }
    else if (mode == 1 ? timeLeft <= 0 : !g.movesLeft)
    {
        page = Loss;
        clock.stop();
        invalidateSavedGame();
        clearHistory(items);
    }
}

// ------------------------------------------------------------ 4. 动画播放与棋盘操作
// 消除 / 交换帧 175ms，下落帧 270ms。
int Window::duration()
{
    return frames.first().kind == 2 ? 270 : 175;
}

// 每约 16ms 检查一次当前帧是否播放完毕，播完就切换到下一帧。
void Window::tick()
{
    if (elapsed.elapsed() >= duration())
    {
        shown = frames.takeFirst().state;
        elapsed.restart();
        if (frames.isEmpty())
            finish();
    }
    update();
}

// 玩家点击棋盘第 i 格：根据当前是否选中道具，执行交换 / 使用道具 / 重排。
void Window::act(int i)
{
    if (g.busy || page != Play || i < 0 || i >= 64) return;
    ha = hb = -1;
    note.clear();

    // 变色道具先选择普通宝石，再点击右侧的目标颜色，不立即扣库存。
    if (tool == 7)
    {
        if (!canUseItem(g, player, items, ITEM_COLOR)) { resetChoice(); return; }
        if (g.special[i/8][i%8] != NORMAL || g.board[i/8][i%8] == SHOULD_DELETE)
        {
            selected = -1;
            note = "只能选择普通宝石";
            return;
        }
        selected = i;
        return;
    }

    // 自由交换与普通交换共用选中、交换动画和后续消除流程。
    if (tool < 0 || tool == 6)
    {
        bool free = tool == 6;
        if (free && !canUseItem(g, player, items, ITEM_SWAP)) { resetChoice(); return; }
        if (selected == i) { selected = -1; return; }
        if (selected < 0 || (!free && abs(selected/8-i/8)+abs(selected%8-i%8)!=1))
        {
            selected = i;
            return;
        }
        from = selected;
        to = i;
        GameState swapped = g;
        std::swap(swapped.board[from/8][from%8], swapped.board[i/8][i%8]);
        std::swap(swapped.special[from/8][from%8], swapped.special[i/8][i%8]);
        frames.append(Frame{swapped, 0});

        bool success;
        if (free)
            success = freeMove(g, player, items, from/8, from%8, i/8, i%8);
        else
            success = ordinaryMove(g, items, from/8, from%8, i/8, i%8, mode == 1);

        if (success)
        {
            invalidateSavedGame();
            if (free) { savePlayer(); beep(SOUND_TOOL); }
        }
        else
        {
            beep(SOUND_INVALID);
            frames.append(Frame{g, 0});
        }
    }
    else if (tool >= 0 && tool <= 2)
    {
        if (!useBasicItem(g, player, items, tool, i/8, i%8))
        {
            resetChoice();
            return;
        }
        invalidateSavedGame();
        savePlayer();
        beep(SOUND_TOOL);
        if (tool == 2) frames.append(Frame{g, 3});
    }
    else return;

    selected = tool = ha = hb = -1;
    finishAction();
}

// 每次操作后统一检查死局，再播放已有动画；没有动画直接结算。
void Window::finishAction()
{
    bool active = g.score < levels[g.level].targetScore && (mode == 1 ? timeLeft > 0 : g.movesLeft > 0);
    if (active && isDeadlock(g))
    {
        reshuffle(g);
        frames.append(Frame{g, 3});
        note = "无可用交换，已自动重排";
    }
    if (frames.isEmpty())
    {
        finish();
    }
    else
    {
        g.busy = true;
        elapsed.restart();
        timer.start(16);
    }
}

// ------------------------------------------------------------ 5. 存档与恢复
// 将进度序列化到 QSettings 的 slot 键，并在末尾附加 32 字节 SHA-256 校验值。
void Window::save()
{
    QByteArray data;
    QDataStream out(&data, QIODevice::WriteOnly);
    out << g.level << unlocked << g.score << g.movesLeft << g.gemTypes << g.hammer << g.bomb << g.reshuffleItem
        << g.hint;
    for (auto &row : g.board)
        for (int v : row)
            out << v;
    for (auto &row : g.special)
        for (int v : row)
            out << v;
    // 新增字段追加到原格式末尾，旧版存档仍可读取。
    out << quint32(0x53484F51) << g.comboRound; // 新版商城存档有7种道具
    for (int i = 0; i < ITEM_COUNT; i++) out << items.used[i];
    bool hasHistory = !items.history.empty() && !items.used[ITEM_UNDO];
    out << hasHistory;
    if (hasHistory)
    {
        // 每局只允许撤销一次，存档只需保存栈顶。
        GameState before = items.history.top();
        out << before.score << before.movesLeft << before.comboRound << before.swapA << before.swapB;
        for (int r=0; r<ROWS; r++)
            for (int c=0; c<COLS; c++) out << before.board[r][c] << before.special[r][c];
    }
    prefs.setValue("slot", data + QCryptographicHash::hash(data, QCryptographicHash::Sha256));
    prefs.sync();
    savedCurrent = prefs.status() == QSettings::NoError;
    note = savedCurrent ? "进度已保存" : "写入失败";
}

// 读取存档并校验哈希、关卡配置、棋盘范围与死局状态。
// 兼容旧版存档：读取完棋盘后若数据已结束，则特殊宝石全部按普通宝石处理。
void Window::restore()
{
    auto raw = prefs.value("slot").toByteArray();
    if (raw.isEmpty())
    {
        note = "还没有保存的进度";
        return;
    }
    note = "存档损坏或关卡配置已变更";
    if (raw.size() < 32) return;
    auto data = raw.chopped(32);
    if (raw.right(32) != QCryptographicHash::hash(data, QCryptographicHash::Sha256))
        return;
    QDataStream in(data);
    GameState s{};
    int n = 0;
    in >> s.level >> n >> s.score >> s.movesLeft >> s.gemTypes >> s.hammer >> s.bomb >> s.reshuffleItem >> s.hint;
    if (s.level < 0 || s.level > n || n > 4 || s.gemTypes != levels[s.level].gemTypes || s.movesLeft <= 0 ||
        qint64(s.movesLeft) > qint64(levels[s.level].moves) + 5 || s.score < 0 || s.score >= levels[s.level].targetScore ||
        unsigned(s.hammer) > 2 || unsigned(s.hint) > 2 || unsigned(s.bomb) > 1 || unsigned(s.reshuffleItem) > 1)
        return;
    for (auto &row : s.board)
        for (int &v : row)
        {
            in >> v;
            if (v < 0 || v >= s.gemTypes)
                return;
        }
    if (!in.atEnd()) // 兼容最早没有特殊宝石字段的存档
    {
        for (auto &row : s.special)
            for (int &v : row)
            {
                in >> v;
                if (v < NORMAL || v > RAINBOW) return;
            }
    }
    ItemState loaded;
    if (!in.atEnd())
    {
        quint32 version = 0;
        bool hasHistory = false;
        in >> version >> s.comboRound;
        if ((version != 0x53484F50 && version != 0x53484F51) || s.comboRound < 0) return;
        // 老版只有6个使用标记；新增的变色道具默认未使用。
        int savedItemCount = version == 0x53484F50 ? 6 : ITEM_COUNT;
        for (int i=0; i<savedItemCount; i++) in >> loaded.used[i];
        if (loaded.used[0] || loaded.used[1] || loaded.used[2]) return;
        in >> hasHistory;
        if (hasHistory)
        {
            GameState before = s;
            in >> before.score >> before.movesLeft >> before.comboRound >> before.swapA >> before.swapB;
            if (loaded.used[ITEM_UNDO] || before.score < 0 || before.score > s.score ||
                qint64(before.movesLeft) != qint64(s.movesLeft) + 1 || before.comboRound < 0 ||
                before.swapA < -1 || before.swapA >= 64 || before.swapB < -1 || before.swapB >= 64)
                return;
            for (int r=0; r<ROWS; r++)
                for (int c=0; c<COLS; c++)
                {
                    in >> before.board[r][c] >> before.special[r][c];
                    if (before.board[r][c] < 0 || before.board[r][c] >= s.gemTypes ||
                        before.special[r][c] < NORMAL || before.special[r][c] > RAINBOW) return;
                }
            if (isDeadlock(before)) return;
            for (int i=0; i<64; i++) if (isMatched(before,i/8,i%8)) return;
            loaded.history.push(before);
        }
    }
    if (qint64(s.movesLeft) > qint64(levels[s.level].moves) + (loaded.used[ITEM_STEPS] ? 5 : 0) ||
        in.status() != QDataStream::Ok || !in.atEnd() || isDeadlock(s)) return;
    for (int i=0; i<64; i++)
        if (isMatched(s,i/8,i%8)) return;
    unlocked = qMax(unlocked, n);
    shown = g = s;
    items = loaded;
    mode = 0; // 原项目只允许步数模式存档
    savedCurrent = true;
    winReward = 0;
    page = Play;
    resetChoice();
    timeLeft = limit(s.level);
    clock.start(1000);
}

// ------------------------------------------------------------ 6. 鼠标 / 键盘事件与菜单操作
// 把窗口像素坐标换算成设计分辨率 1040×760 下的逻辑坐标。
QPoint Window::logical(QMouseEvent *e) const
{
    return {e->pos().x() * 1040 / width(), e->pos().y() * 760 / height()};
}

void Window::mouseMoveEvent(QMouseEvent *e)
{
    mouse = logical(e);
    update();
}

// 左键：在棋盘上选择 / 交换宝石或使用道具，在其他区域触发按钮；
// 右键：取消当前选择。动画播放期间忽略所有输入。
void Window::mousePressEvent(QMouseEvent *e)
{
    if (g.busy)
        return;
    if (e->button() == Qt::RightButton)
    {
        resetChoice();
        update();
        return;
    }
    auto p = logical(e);
    if (page == Play && QRect(70, 108, 576, 576).contains(p))
    {
        act((p.y() - 108) / 72 * 8 + (p.x() - 70) / 72);
    }
    else
        for (auto hit : hits)
            if (hit.first.contains(p))
            {
                action(hit.second);
                break;
            }
    update();
}

// F11 切换全屏 / 窗口；全屏时按 Esc 退出全屏
void Window::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_F11)
    {
        if (isFullScreen())
            showNormal();
        else
            showFullScreen();
    }
    else if (e->key() == Qt::Key_Escape && isFullScreen())
        showNormal();
    else
        QWidget::keyPressEvent(e);
}

// 按钮操作编号：
//   1～14 页面 / 系统按钮；20～27 道具；30～34 开始关卡；
//   50～54 切换排行榜关卡；100～103 切换主题。
void Window::action(int id)
{
    if (g.busy) return;
    note.clear();
    // 200~206：七种商城商品购买按钮。
    if (id >= 200 && id < 200 + ITEM_COUNT && page == Shop)
    {
        if (buyItem(player, id - 200))
        {
            note = "购买成功";
            savePlayer();
        }
        else note = "金币不足或库存已满";
    }
    else if (id == 13 && (page == Home || page == Pause || page == Play)) openShop(page);
    else if (id == 14 && page == Shop) { page = shopBack; resetChoice(); }
    else if (id >= 100 && id <= 103 && page == Home)
    {
        skin = id - 100;
        prefs.setValue("theme", skin);
    }
    else if (id >= 50 && id <= 54 && page == Ranks)
        rankLevel = id - 50;
    else if (id >= 30 && id <= 34 && id - 30 <= unlocked)
        begin(id - 30);
    // 300~306 对应颜色编号0~6；307取消变色。
    else if (id == 307 && page == Play && tool == 7)
        resetChoice();
    else if (id >= 300 && id < 307 && page == Play && tool == 7)
    {
        int color = id - 300;
        if (selected < 0 || selected >= 64 || color >= g.gemTypes)
        {
            note = "请先选择普通宝石";
            return;
        }
        int r = selected / 8;
        int c = selected % 8;
        // 先录入变色画面，后面的消除动画由原回调自动记录。
        GameState changed = g;
        changed.board[r][c] = color;
        frames.append(Frame{changed, 3});
        if (!recolorGem(g, player, items, r, c, color))
        {
            frames.removeLast();
            note = "请选择与原宝石不同的可用颜色";
            return;
        }
        invalidateSavedGame();
        savePlayer();
        beep(SOUND_TOOL);
        selected = tool = ha = hb = -1;
        finishAction();
    }
    else if (id >= 20 && id <= 27 && page == Play)
    {
        selected = ha = hb = -1;
        int k = id - 20;
        tool = tool == k ? -1 : k;
        if (k == 3)
        {
            tool = -1;
            if (g.hint > 0 && hintPair(g, ha, hb))
            {
                g.hint--;
                shown = g;
                invalidateSavedGame();
            }
        }
        else if (k == 4 || k == 5)
        {
            tool = -1;
            bool success = false;
            if (k == 4 && mode == 0) success = addSteps(g, player, items);
            if (k == 5) success = undoMove(g, player, items);
            if (success)
            {
                invalidateSavedGame();
                savePlayer();
                beep(SOUND_TOOL);
                if (k == 5) frames.append(Frame{g, 3});
                finishAction();
            }
        }
        else if (k == 2 && tool == 2) act(0);
        else if (k == 6 && !canUseItem(g, player, items, ITEM_SWAP)) tool = -1;
        else if (k == 7 && !canUseItem(g, player, items, ITEM_COLOR)) tool = -1;
        else if (k <= 1 && !canUseItem(g, player, items, k)) tool = -1;
    }
    else
        switch (id)
        {
        case 1:
            page = Levels;
            break;
        case 2:
            restore();
            break;
        case 3:
            page = Ranks;
            break;
        case 4:
            page = Home;
            savedCurrent = false;
            resetChoice();
            break;
        case 5:
            page = Pause;
            resetChoice();
            break;
        case 6:
            page = Play;
            break;
        case 7:
            if (mode)
                note = "计时模式不保存进度";
            else
                save();
            break;
        case 8:
            close();
            break;
        case 9:
            muted = !muted;
            quiet = muted;
            prefs.setValue("mute", muted);
            if (muted)
                music->pause();
            else
                music->play();
            break;
        case 10:
        case 11:
            mode = id - 10;
            break;
        case 12:
            if (isFullScreen())
                showNormal();
            else
                showFullScreen();
            break;
        }
}

// ------------------------------------------------------------ 7. 界面绘制
// 在矩形 r 内居中绘制单行文字，并设置字体大小、颜色和粗体。
void Window::label(QPainter &p, QRect r, QString s, int size, QString color, bool bold)
{
    QFont f(skin == 3 ? "Microsoft YaHei UI" : "Microsoft YaHei");
    f.setPixelSize(size);
    f.setBold(bold);
    p.setFont(f);
    p.setPen(QColor(color.isEmpty() ? t.ink : color));
    p.drawText(r, Qt::AlignCenter, QFontMetrics(f).elidedText(s, Qt::ElideRight, r.width()));
}

// 绘制带主题圆角（像素复古主题为直角）的面板；marked 为 true 时加高亮边框。
void Window::box(QPainter &p, QRect r, QColor color, bool marked)
{
    p.setBrush(color);
    p.setPen(marked ? QPen(QColor(t.accent), 3) : QPen(Qt::NoPen));
    int radius[] = {13, 26, 9, 0};
    p.drawRoundedRect(r, radius[skin], radius[skin]);
}

// 绘制按钮并记录可点击区域；悬停时加高亮边框，禁用时降低透明度。
void Window::button(QPainter &p, QRect r, QString text, int id, bool primary, bool enabled)
{
    if (enabled)
        hits.append({r, id});
    p.save();
    if (!enabled)
        p.setOpacity(.48);
    bool hover = enabled && r.contains(mouse);
    if (skin == 1 || skin == 3)
        box(p, r.translated(0, 4), QColor(0, 0, 0, 50));
    box(p, r, QColor(primary ? t.accent : t.panel), hover);
    label(p, r, text, 19, primary ? t.contrast : t.ink, true);
    p.restore();
}

// 按主题风格绘制一颗宝石：几何形状、渐变、高光或像素块；
// 再按 special 叠加线宝石箭头、炸弹或彩虹图案。
void Window::gem(QPainter &p, QPointF pos, int type, double radius, int style, int special)
{
    if (type < 0 || radius < .1)
        return;
    static const QColor colors[] = {QColor("#fa415d"), QColor("#ff8627"), QColor("#ffda31"), QColor("#14cd89"),
                                    QColor("#3295ff"), QColor("#ad58f5"), QColor("#e4edf8")};
    QColor c = colors[type];
    p.save();
    p.translate(pos);
    p.scale(radius / 28, radius / 28);
    p.setRenderHint(QPainter::Antialiasing, style != 3);
    int sides[] = {6, 5, 8, 4, 7, 3, 10};
    QPolygonF poly;
    for (int k = 0; k < sides[type]; k++)
    {
        double a = 6.283185 * k / sides[type] - 1.570796;
        poly << QPointF(28 * cos(a), 28 * sin(a));
    }
    QLinearGradient grad(-10, -24, 10, 26);
    grad.setColorAt(0, c.lighter(145));
    grad.setColorAt(.52, c);
    grad.setColorAt(1, c.darker(165));
    p.setPen(QPen(c.darker(150), style == 1 ? 4 : 1));
    p.setBrush(grad);
    if (style == 3)
    {
        for (int y = -6; y <= 6; y++)
            for (int x = -6; x <= 6; x++)
                if (poly.containsPoint({x * 4., y * 4.}, Qt::OddEvenFill))
                    p.fillRect(x * 4 - 2, y * 4 - 2, 4, 4, x + y < -3 ? c.lighter(145) : x + y > 2 ? c.darker(155) : c);
        p.fillRect(-6, -6, 8, 4, Qt::white);
    }
    else if (style == 1)
    {
        QPainterPath path;
        path.addPolygon(poly);
        path.closeSubpath();
        p.setPen(QPen(c.darker(125), 7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(path);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawEllipse(QRectF(-10, -14, 10, 7));
        p.setBrush(QColor("#32223f"));
        for (int x : {-6, 6})
            p.drawEllipse(QPoint(x, 2), 2, 3);
    }
    else
    {
        p.drawPolygon(poly);
        if (style == 0)
        {
            p.setPen(Qt::NoPen);
            for (int k = 0; k < poly.size(); k++)
            {
                auto a = poly[k], b = poly[(k + 1) % poly.size()];
                p.setBrush(k % 2 ? QColor(255, 255, 255, 100) : QColor(44, 0, 76, 65));
                p.drawPolygon(QPolygonF{a, b, b * .57, a * .57});
            }
        }
        else
        {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(Qt::white, 1.5));
            p.scale(.7, .7);
            p.drawPolygon(poly);
        }
    }
    // 特殊宝石标记：线宝石画两个箭头、炸弹是带火花的黑球、彩虹是渐变圆
    if (special == LINE_H || special == LINE_V)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        for (int s : {-1, 1})
        {
            QPolygonF arrow;
            if (special == LINE_H)
                arrow << QPointF(s * 18., 0) << QPointF(s * 5., -9) << QPointF(s * 5., 9);
            else
                arrow << QPointF(0, s * 18.) << QPointF(-9, s * 5.) << QPointF(9, s * 5.);
            p.drawPolygon(arrow);
        }
    }
    else if (special == BOMB)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(26, 18, 38, 240));
        p.drawEllipse(QPointF(0, 0), 15., 15.);
        p.setPen(QPen(QColor("#ffcd80"), 2.5));
        for (int k = 0; k < 4; k++)
        {
            double a = 1.570796 * k + .785398;
            p.drawLine(QPointF(cos(a) * 16, sin(a) * 16), QPointF(cos(a) * 23, sin(a) * 23));
        }
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#fff1da"));
        p.drawEllipse(QPointF(-5, -5), 3.5, 3.5);
    }
    else if (special == RAINBOW)
    {
        QConicalGradient rain(0, 0, 0);
        for (int k = 0; k <= 6; k++)
            rain.setColorAt(k / 6., QColor::fromHsv(k * 51, 205, 255));
        p.setPen(QPen(Qt::white, 2));
        p.setBrush(rain);
        p.drawEllipse(QPointF(0, 0), 21., 21.);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(0, 0), 6., 6.);
    }
    p.restore();
}

// 绘制游戏进行中的界面：棋盘、分数 / 时间、道具栏和状态提示。
void Window::board(QPainter &p)
{
    label(p, {60, 30, 230, 50}, QString("第  %1  关").arg(g.level + 1), 28, "", true);
    button(p, {504, 32, 142, 46}, "暂停  Ⅱ", 5);
    button(p, {696, 32, 284, 46}, QString("商城 · %1 金币").arg(player.coins), 13);
    box(p, {58, 96, 600, 600}, QColor(t.panel));
    double u = frames.isEmpty() ? 0 : qMin(1., elapsed.elapsed() / double(duration()));
    int kind = frames.isEmpty() ? -1 : frames.first().kind;
    auto &next = frames.isEmpty() ? shown : frames.first().state;
    p.save();
    p.setClipRect(70, 108, 576, 576);
    for (int i = 0; i < 64; i++)
    {
        QRect r(72 + i % 8 * 72, 110 + i / 8 * 72, 68, 68);
        box(p, r, QColor(90, 123, 160, ((i + i / 8) % 2) ? 44 : 24), i == selected || i == ha || i == hb);
    }
    for (int i = 0; i < 64; i++)
    {
        QPointF pos = center(i);
        int v = gemAt(shown, i);
        int sp = shown.special[i / 8][i % 8];
        double size = 27;
        if (kind == 0 && (i == from || i == to))
            pos += (center(i == from ? to : from) - pos) * (u * u * (3 - 2 * u));
        if (kind == 1 && gemAt(next, i) < 0)
            size *= 1 - u;
        if (kind == 2)
        {
            v = gemAt(next, i);
            sp = next.special[i / 8][i % 8];
            int old = 7, count = 7 - i / 8;
            for (; old >= 0; --old)
                if (shown.board[old][i % 8] >= 0 && count-- == 0)
                    break;
            if (old < 0)
                old = -1 - count;
            pos.ry() -= (i / 8 - old) * 72 * (1 - u * u);
        }
        if (kind == 3)
        {
            size *= abs(1 - 2 * u);
            if (u > .5)
            {
                v = gemAt(next, i);
                sp = next.special[i / 8][i % 8];
            }
        }
        gem(p, pos, v, size, skin, sp);
    }
    p.restore();
    int goal = levels[g.level].targetScore;
    box(p, {696, 108, 284, 246}, QColor(t.panel));
    label(p, {710, 125, 256, 32}, "得分  /  目标 " + QString::number(goal), 17);
    label(p, {710, 162, 256, 65}, QString::number(shown.score), 46, t.accent, true);
    p.fillRect(724, 244, 228, 7, QColor(127, 127, 127, 70));
    p.fillRect(724, 244, qMin(228, int(228. * shown.score / goal)), 7, QColor(t.accent));
    if (mode == 0)
        label(p, {710, 270, 256, 60}, "剩余步数   " + QString::number(shown.movesLeft), 25, "", true);
    else
    {
        int cap = qMax(1, limit(g.level));
        label(p, {710, 262, 256, 44},
              "剩余时间   " + QString("%1:%2").arg(timeLeft / 60, 2, 10, QChar('0')).arg(timeLeft % 60, 2, 10, QChar('0')),
              25, timeLeft <= 10 ? "#fa415d" : "", true);
        p.fillRect(724, 306, 228, 7, QColor(127, 127, 127, 70));
        p.fillRect(724, 306, qMin(228, 228 * timeLeft / cap), 7, QColor(timeLeft <= 10 ? "#fa415d" : t.accent));
    }
    if (tool == 7)
    {
        // 只提供本关配置允许的颜色，未选宝石或同色时按钮不可用。
        QStringList colors = {"红色", "橙色", "黄色", "绿色", "蓝色", "紫色", "白色"};
        for (int color=0; color<g.gemTypes; color++)
        {
            int y = 365 + color*39;
            bool enabled = selected >= 0 && g.board[selected/8][selected%8] != color;
            button(p, {696, y, 284, 34}, colors[color], 300+color, false, enabled);
            gem(p, QPointF(723, y+17), color, 12, skin);
        }
        button(p, {696, 638, 284, 34}, "取消变色", 307);
    }
    else
    {
        QStringList names = {"破碎锤", "范围炸弹", "随机重排", "提示", "步数增加", "撤销操作", "自由交换", "宝石变色"};
        for (int k=0; k<8; k++)
        {
            int id = k < 3 ? k : k - 1; // 提示不属于商城，后面的编号需减1
            int count = k == 3 ? shown.hint : itemCount(shown, player, id);
            bool enabled = k == 3 ? shown.hint > 0 : canUseItem(g, player, items, id);
            QString text = names[k] + " ×" + QString::number(count);
            if (k >= 4 && items.used[id]) text = names[k] + "（已用）";
            if (k == 4 && mode == 1) { enabled = false; text = "步数增加（步数模式）"; }
            button(p, {696, 365+k*39, 284, 34}, text, 20+k, tool==k, enabled);
        }
    }
    QString msg = "依次点击相邻宝石进行交换";
    if (tool == 7)
        msg = selected < 0 ? "请点击一颗普通宝石，右键取消" : "请在右侧选择目标颜色，右键取消";
    else if (tool == 6) msg = "选择两颗宝石自由交换，右键取消";
    else if (tool >= 0) msg = "点击使用道具，右键取消";
    if (!note.isEmpty())
        msg = note;
    if (g.busy && shown.comboRound > 1)
        msg = QString("连锁 × %1").arg(shown.comboRound);
    label(p, {60, 701, 920, 42}, msg, 17);
}

// Qt 绘制入口：先画主题背景与装饰，再按当前页面绘制内容。
void Window::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.scale(width() / 1040., height() / 760.);
    hits.clear();
    t = skins[skin];
    p.setRenderHint(QPainter::Antialiasing, skin != 3);
    QLinearGradient bg(0, 0, 460, 760);
    bg.setColorAt(0, QColor(t.bg));
    bg.setColorAt(1, QColor(t.base));
    p.fillRect(QRect(0, 0, 1040, 760), bg);
    p.setPen(Qt::NoPen);
    if (skin == 0 || skin == 3)
    {
        for (int i = 0; i < 160; i++)
        {
            int x = (i * 179) % 1040, y = (i * i * 31 + 17 * i) % 760;
            p.fillRect(x, y, 2, 2, QColor(255, 255, 255, 95));
            if (i % 9 == 0)
            {
                p.fillRect(x - 3, y, 8, 2, QColor(t.accent));
                p.fillRect(x, y - 3, 2, 8, QColor(t.accent));
            }
        }
    }
    else
    {
        p.setBrush(QColor(255, 255, 255, 80));
        p.drawEllipse(-160, 360, 430, 430);
        p.drawEllipse(770, -190, 500, 500);
    }
    if (page == Play)
    {
        board(p);
        return;
    }
    if (page == Home)
    {
        for (int k = 0; k < 7; k++)
            gem(p, {340. + 60 * k, 94. + 4 * abs(3 - k)}, k, 28 - 3 * abs(3 - k), skin);
        label(p, {0, 143, 1040, 90}, "棱 光 之 旅", 56, "", true);
        label(p, {0, 240, 1040, 40}, "P  R  I  S  M     /     选择你的主题", 16, t.accent, true);
        for (int i = 0; i < 4; i++)
        {
            QRect r(62 + i * 234, 310, 214, 138);
            hits.append({r, 100 + i});
            box(p, r, QColor(skins[i].panel), skin == i || r.contains(mouse));
            for (int j = 0; j < 3; j++)
                gem(p, {r.x() + 55. + j * 52, r.y() + 54.}, j * 2, 22, i);
            label(p, r.adjusted(0, 83, 0, -13), skins[i].name, 18, skins[i].ink, true);
        }
        button(p, {300, 502, 440, 64}, "选择关卡    →", 1, true);
        button(p, {180, 586, 210, 54}, "读取进度", 2);
        button(p, {415, 586, 210, 54}, "排行榜", 3);
        button(p, {650, 586, 210, 54}, QString("商城 · %1 金币").arg(player.coins), 13);
        button(p, {296, 680, 152, 44}, muted ? "音乐：关" : "音乐：开", 9);
        button(p, {460, 680, 120, 44}, "退出", 8);
        button(p, {600, 680, 140, 44}, isFullScreen() ? "退出全屏" : "全屏", 12);
        label(p, {0, 645, 1040, 32}, note, 15);
        return;
    }
    if (page == Shop) { drawShop(p); return; }
    button(p, {48, 38, 150, 48}, "‹  主菜单", 4);
    if (page == Levels)
    {
        label(p, {0, 112, 1040, 74}, "选择关卡", 35, "", true);
        button(p, {612, 150, 146, 48}, "步数模式", 10, mode == 0);
        button(p, {770, 150, 146, 48}, "计时模式", 11, mode == 1);
        for (int i = 0; i < 5; i++)
        {
            auto l = levels[i];
            int x = 284, y = 213 + 89 * i;
            button(p, {x, y, 472, 68},
                   QString("第 %1 关     %2 分   ·   %3    %4")
                       .arg(i + 1)
                       .arg(l.targetScore)
                       .arg(mode ? QString("限时 %1 秒").arg(limit(i)) : QString("%1 步").arg(l.moves))
                       .arg(i <= unlocked ? "挑战" : "未解锁"),
                   30 + i, i == unlocked, i <= unlocked);
            gem(p, {x - 52., y + 34.}, i, 23, skin);
        }
    }
    else if (page == Ranks)
    {
        label(p, {240, 38, 560, 56}, "本地排行榜", 32, "", true);
        for (int k = 0; k < 5; k++)
            button(p, {145 + 152 * k, 125, 140, 46}, QString("第 %1 关").arg(k + 1), 50 + k, k == rankLevel);
        auto list = prefs.value(key()).toList();
        if (list.isEmpty())
            label(p, {0, 355, 1040, 60}, "本关还没有通关记录", 22);
        for (int i = -1; i < list.size(); i++)
        {
            QStringList fields = {"名次", "玩家", "得分", "余步", "完成时间"};
            if (i >= 0)
            {
                auto row = list[i].toList();
                if (row.size() != 4)
                    continue;
                fields = {QString::number(i + 1), row[3].toString(), row[0].toString(), row[1].toString(),
                          QDateTime::fromMSecsSinceEpoch(row[2].toLongLong()).toString("yyyy-MM-dd HH:mm:ss")};
            }
            int x = 120, widths[] = {90, 210, 125, 100, 275};
            for (int j = 0; j < 5; j++)
            {
                label(p, {x, 248 + i * 46, widths[j], 42}, fields[j], 17, i < 0 ? t.accent : t.ink, i <= 0);
                x += widths[j];
            }
        }
    }
    else
    {
        gem(p, {520, 155}, page == Win ? 2 : 4, 52, skin);
        QString title = page == Pause ? "已暂停"
                        : page == Loss ? (mode ? "时间到" : "步数已用完")
                        : g.level == 4   ? "全部通关"
                                         : "挑战成功";
        label(p, {0, 230, 1040, 74}, title, 40, "", true);
        label(p, {0, 312, 1040, 45},
              mode ? QString("第 %1 关    ·    %2 分    ·    剩余 %3 秒").arg(g.level + 1).arg(g.score).arg(timeLeft)
                   : QString("第 %1 关    ·    %2 分    ·    剩余 %3 步").arg(g.level + 1).arg(g.score).arg(g.movesLeft),
              21);
        bool advance = page == Win && g.level < 4;
        button(p, {350, 400, 340, 64},
               page == Pause ? "继续游戏"
               : advance     ? "下一关"
                             : "重新挑战",
               page == Pause ? 6 : 30 + g.level + int(advance), true);
        button(p, {350, 484, 340, 64},
               page == Pause ? "保存进度"
               : page == Win ? "排行榜"
                             : "选择关卡",
               page == Pause ? 7
               : page == Win ? 3
                             : 1,
               false, page != Pause || mode == 0);
        if (page == Pause)
            button(p, {350, 568, 340, 52}, QString("道具商城 · %1 金币").arg(player.coins), 13);
        if (page == Win)
            label(p, {0, 555, 1040, 42}, QString("通关奖励 +%1 金币 · 余额 %2").arg(winReward).arg(player.coins),
                  22, t.accent, true);
        label(p, {0, 631, 1040, 44}, note, 18);
    }
}
