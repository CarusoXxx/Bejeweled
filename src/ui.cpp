#include "ui.h"
#include <cmath>
// 主题配色和动画快照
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
static void capture(const GameState &s, bool filled)
{
    frames.append(Frame{s, filled ? 2 : 1});
}
static QPointF center(int i)
{
    return {106. + 72 * (i % 8), 144. + 72 * (i / 8)};
}
static int gemAt(const GameState &s, int i)
{
    return s.board[i / 8][i % 8];
}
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

// 窗口初始化与关卡
Window::Window() : prefs(QSettings::IniFormat, QSettings::UserScope, "PrismCourse", "Prism")
{
    setWindowTitle("棱光 · 三消之旅");
    auto available = QGuiApplication::primaryScreen()->availableSize();
    setFixedSize(QSize(1040, 760).scaled(qMin(1040, available.width() - 24), qMin(760, available.height() - 68),
                                         Qt::KeepAspectRatio));
    setMouseTracking(true);
    skin = qBound(0, prefs.value("theme").toInt(), 3);
    unlocked = qBound(0, prefs.value("open").toInt(), 4);
    if (!loadLevels("levels.txt", levels, 5))
        loadDefaultLevels(levels);
    onDrop = capture;
    connect(&timer, &QTimer::timeout, this, [this] { tick(); });
}
void Window::resetChoice()
{
    selected = tool = ha = hb = -1;
    note.clear();
}
void Window::begin(int n)
{
    startLevel(g, levels, n);
    shown = g;
    page = Play;
    resetChoice();
}
// 通关结算与排行榜
QString Window::key()
{
    return "rank/" + QString::number(rankLevel);
}
void Window::finish()
{
    timer.stop();
    hits.clear();
    g.busy = false;
    shown = g;
    if (g.score >= levels[g.level].targetScore)
    {
        page = Win;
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
    else if (!g.movesLeft)
        page = Loss;
}
// 动画播放与棋盘操作
int Window::duration()
{
    return frames.first().kind == 2 ? 270 : 175;
}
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
void Window::act(int i)
{
    if (g.busy || page != Play)
        return;
    ha = hb = -1;
    note.clear();
    if (tool < 0)
    {
        if (selected == i)
        {
            selected = -1;
            return;
        }
        if (selected < 0 || abs(selected / 8 - i / 8) + abs(selected % 8 - i % 8) != 1)
        {
            selected = i;
            return;
        }
        from = selected;
        to = i;
        auto swapped = g;
        std::swap(swapped.board[from / 8][from % 8], swapped.board[i / 8][i % 8]);
        frames.append(Frame{swapped, 0});
        if (trySwap(g, from / 8, from % 8, i / 8, i % 8))
        {
            --g.movesLeft;
            g.comboRound = 0;
            while (resolveMatches(g) > 0)
                dropAndRefill(g);
        }
        else
            frames.append(Frame{g, 0});
    }
    else if (tool == 0)
        useHammer(g, i / 8, i % 8);
    else if (tool == 1)
        useBomb(g, i / 8, i % 8);
    else
    {
        reshuffle(g);
        --g.reshuffleItem;
        frames.append(Frame{g, 3});
    }
    resetChoice();
    if (isDeadlock(g))
    {
        reshuffle(g);
        frames.append(Frame{g, 3});
        note = "无可用交换，已自动重排";
    }
    g.busy = true;
    elapsed.restart();
    timer.start(16);
}
// 存档与恢复
void Window::save()
{
    QByteArray data;
    QDataStream out(&data, QIODevice::WriteOnly);
    out << g.level << unlocked << g.score << g.movesLeft << g.gemTypes << g.hammer << g.bomb << g.reshuffleItem
        << g.hint;
    for (auto &row : g.board)
        for (int v : row)
            out << v;
    prefs.setValue("slot", data + QCryptographicHash::hash(data, QCryptographicHash::Sha256));
    prefs.sync();
    note = prefs.status() == QSettings::NoError ? "进度已保存" : "写入失败";
}
void Window::restore()
{
    auto raw = prefs.value("slot").toByteArray();
    if (raw.isEmpty())
    {
        note = "还没有保存的进度";
        return;
    }
    note = "存档损坏或关卡配置已变更";
    auto data = raw.chopped(qMin(32, raw.size()));
    if (raw.right(32) != QCryptographicHash::hash(data, QCryptographicHash::Sha256))
        return;
    QDataStream in(data);
    GameState s{};
    int n = 0;
    in >> s.level >> n >> s.score >> s.movesLeft >> s.gemTypes >> s.hammer >> s.bomb >> s.reshuffleItem >> s.hint;
    if (s.level < 0 || s.level > n || n > 4 || s.gemTypes != levels[s.level].gemTypes || s.movesLeft <= 0 ||
        s.movesLeft > levels[s.level].moves || s.score < 0 || s.score >= levels[s.level].targetScore ||
        unsigned(s.hammer) > 2 || unsigned(s.hint) > 2 || unsigned(s.bomb) > 1 || unsigned(s.reshuffleItem) > 1)
        return;
    for (auto &row : s.board)
        for (int &v : row)
        {
            in >> v;
            if (v < 0 || v >= s.gemTypes)
                return;
        }
    if (in.status() != QDataStream::Ok || !in.atEnd() || isDeadlock(s))
        return;
    for (int i = 0; i < 64; i++)
        if (isMatched(s, i / 8, i % 8))
            return;
    unlocked = qMax(unlocked, n);
    shown = g = s;
    page = Play;
    resetChoice();
}
// 鼠标事件与菜单操作
QPoint Window::logical(QMouseEvent *e) const
{
    return {e->pos().x() * 1040 / width(), e->pos().y() * 760 / height()};
}
void Window::mouseMoveEvent(QMouseEvent *e)
{
    mouse = logical(e);
    update();
}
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
void Window::action(int id)
{
    note.clear();
    if (id >= 100)
    {
        skin = id - 100;
        prefs.setValue("theme", skin);
    }
    else if (id >= 50)
        rankLevel = id - 50;
    else if (id >= 30)
        begin(id - 30);
    else if (id >= 20)
    {
        selected = ha = hb = -1;
        tool = tool == id - 20 ? -1 : id - 20;
        if (tool == 2)
            act(0);
        if (tool == 3)
        {
            tool = -1;
            if (hintPair(g, ha, hb))
            {
                --g.hint;
                shown = g;
            }
        }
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
            save();
            break;
        case 8:
            close();
            break;
        }
}
// 界面控件与宝石绘制
void Window::label(QPainter &p, QRect r, QString s, int size, QString color, bool bold)
{
    QFont f(skin == 3 ? "Microsoft YaHei UI" : "Microsoft YaHei");
    f.setPixelSize(size);
    f.setBold(bold);
    p.setFont(f);
    p.setPen(QColor(color.isEmpty() ? t.ink : color));
    p.drawText(r, Qt::AlignCenter, QFontMetrics(f).elidedText(s, Qt::ElideRight, r.width()));
}
void Window::box(QPainter &p, QRect r, QColor color, bool marked)
{
    p.setBrush(color);
    p.setPen(marked ? QPen(QColor(t.accent), 3) : QPen(Qt::NoPen));
    int radius[] = {13, 26, 9, 0};
    p.drawRoundedRect(r, radius[skin], radius[skin]);
}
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
void Window::gem(QPainter &p, QPointF pos, int type, double radius, int style)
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
    p.restore();
}
// 棋盘和页面布局
void Window::board(QPainter &p)
{
    label(p, {60, 30, 230, 50}, QString("第  %1  关").arg(g.level + 1), 28, "", true);
    button(p, {504, 32, 142, 46}, "暂停  Ⅱ", 5);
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
        double size = 27;
        if (kind == 0 && (i == from || i == to))
            pos += (center(i == from ? to : from) - pos) * (u * u * (3 - 2 * u));
        if (kind == 1 && gemAt(next, i) < 0)
            size *= 1 - u;
        if (kind == 2)
        {
            v = gemAt(next, i);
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
                v = gemAt(next, i);
        }
        gem(p, pos, v, size, skin);
    }
    p.restore();
    int goal = levels[g.level].targetScore;
    box(p, {696, 108, 284, 246}, QColor(t.panel));
    label(p, {710, 125, 256, 32}, "得分  /  目标 " + QString::number(goal), 17);
    label(p, {710, 162, 256, 65}, QString::number(shown.score), 46, t.accent, true);
    p.fillRect(724, 244, 228, 7, QColor(127, 127, 127, 70));
    p.fillRect(724, 244, qMin(228, int(228. * shown.score / goal)), 7, QColor(t.accent));
    label(p, {710, 270, 256, 60}, "剩余步数   " + QString::number(shown.movesLeft), 25, "", true);
    QStringList names = {"破碎锤", "范围炸弹", "随机重排", "提示"};
    int stock[] = {shown.hammer, shown.bomb, shown.reshuffleItem, shown.hint};
    for (int k = 0; k < 4; k++)
        button(p, {696, 382 + k * 74, 284, 58}, names[k] + "     × " + QString::number(stock[k]), 20 + k, tool == k,
               stock[k] > 0);
    QString msg = tool >= 0 ? "点击使用道具，右键取消" : "依次点击相邻宝石进行交换";
    if (!note.isEmpty())
        msg = note;
    if (g.busy && shown.comboRound > 1)
        msg = QString("连锁 × %1").arg(shown.comboRound);
    label(p, {60, 701, 920, 42}, msg, 17);
}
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
        button(p, {300, 586, 210, 54}, "读取进度", 2);
        button(p, {530, 586, 210, 54}, "排行榜", 3);
        button(p, {460, 680, 120, 44}, "退出", 8);
        label(p, {0, 645, 1040, 32}, note, 15);
        return;
    }
    button(p, {48, 38, 150, 48}, "‹  主菜单", 4);
    if (page == Levels)
    {
        label(p, {0, 112, 1040, 74}, "选择关卡", 35, "", true);
        for (int i = 0; i < 5; i++)
        {
            auto l = levels[i];
            int x = 284, y = 213 + 89 * i;
            button(p, {x, y, 472, 68},
                   QString("第 %1 关     %2 分   ·   %3 步    %4")
                       .arg(i + 1)
                       .arg(l.targetScore)
                       .arg(l.moves)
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
        QString title = page == Pause ? "已暂停" : page == Loss ? "步数已用完" : g.level == 4 ? "全部通关" : "挑战成功";
        label(p, {0, 230, 1040, 74}, title, 40, "", true);
        label(p, {0, 312, 1040, 45},
              QString("第 %1 关    ·    %2 分    ·    剩余 %3 步").arg(g.level + 1).arg(g.score).arg(g.movesLeft), 21);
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
                             : 1);
        label(p, {0, 568, 1040, 44}, note, 18);
    }
}

#ifndef PRISM_TEST
int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QDir::setCurrent(app.applicationDirPath());
    srand(unsigned(time(nullptr)));
    Window window;
    window.show();
    return app.exec();
}
#endif
