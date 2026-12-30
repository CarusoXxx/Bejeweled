// 图形版集成测试：使用独立临时设置目录，不会覆盖真实玩家进度。
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "ui.h"
#include <QTemporaryDir>
#include <QDataStream>
#include <QCryptographicHash>
#include <cassert>
#include <cstdlib>
#include <iostream>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir dir;
    assert(dir.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());
    QSettings prefs(QSettings::IniFormat, QSettings::UserScope, "PrismCourse", "Prism");
    prefs.setValue("mute", true);
    prefs.sync();
    srand(42);

    Window w;
    w.player.coins = 1000;
    w.savePlayer();
    w.action(13);
    assert(w.page == Window::Shop);
    for (int i=0; i<ITEM_COUNT; i++) w.action(200+i);
    assert(w.player.coins == 670);
    w.action(14);
    w.begin(0);
    w.levels[0].targetScore = 1000000;
    int oldMoves = w.g.movesLeft;
    w.action(24);
    assert(w.g.movesLeft == oldMoves+5 && w.player.bought[ITEM_STEPS] == 0);

    // 放置彩虹确保普通交换成功，且可以测试特殊宝石的存档恢复。
    w.g.special[0][0] = RAINBOW;
    w.shown = w.g;
    GameState old = w.g;
    w.act(0);
    w.act(1);
    w.finish(); // 测试直接跳过动画播放
    assert(w.g.score > old.score);
    w.action(5);
    w.action(7);
    assert(w.savedCurrent);
    // 模拟升级前的6种道具存档，验证旧格式也能恢复撤销栈。
    QByteArray oldData;
    QDataStream out(&oldData, QIODevice::WriteOnly);
    out << w.g.level << w.unlocked << w.g.score << w.g.movesLeft << w.g.gemTypes
        << w.g.hammer << w.g.bomb << w.g.reshuffleItem << w.g.hint;
    for (auto &row : w.g.board) for (int v : row) out << v;
    for (auto &row : w.g.special) for (int v : row) out << v;
    out << quint32(0x53484F50) << w.g.comboRound;
    for (int i=0; i<6; i++) out << w.items.used[i];
    out << true;
    GameState snap = w.items.history.top();
    out << snap.score << snap.movesLeft << snap.comboRound << snap.swapA << snap.swapB;
    for (int r=0; r<ROWS; r++)
        for (int c=0; c<COLS; c++) out << snap.board[r][c] << snap.special[r][c];
    w.prefs.setValue("slot", oldData + QCryptographicHash::hash(oldData, QCryptographicHash::Sha256));
    w.prefs.sync();
    w.clock.stop();

    Window loaded;
    loaded.levels[0].targetScore = 1000000;
    loaded.restore();
    assert(loaded.page == Window::Play && loaded.savedCurrent);
    assert(loaded.items.used[ITEM_STEPS] && loaded.items.history.size() == 1);
    assert(!loaded.items.used[ITEM_COLOR]);
    assert(loaded.player.coins == 670 && loaded.player.bought[ITEM_UNDO] == 1);
    loaded.action(25);
    loaded.finish();
    assert(loaded.g.score == old.score && loaded.g.movesLeft == old.movesLeft);
    for (int r=0; r<ROWS; r++)
        for (int c=0; c<COLS; c++)
        {
            assert(loaded.g.board[r][c] == old.board[r][c]);
            assert(loaded.g.special[r][c] == old.special[r][c]);
        }
    assert(!loaded.prefs.contains("slot"));
    assert(loaded.player.bought[ITEM_UNDO] == 0 && loaded.items.used[ITEM_UNDO]);
    loaded.action(5);
    loaded.action(7);
    loaded.clock.stop();

    Window restored;
    restored.levels[0].targetScore = 1000000;
    restored.restore();
    assert(restored.items.used[ITEM_UNDO]);
    assert(restored.g.hammer == 2 && itemCount(restored.g,restored.player,ITEM_HAMMER) == 3);
    restored.action(20);
    restored.act(0);
    restored.finish();
    assert(restored.g.hammer == 1 && restored.player.bought[ITEM_HAMMER] == 1);
    restored.begin(0);
    assert(restored.g.hammer == 2 && restored.player.bought[ITEM_HAMMER] == 1);
    // 变色的界面入口、被取消的选择、成功后扣库存及存档限次。
    restored.action(27);
    restored.act(0);
    assert(restored.selected == 0);
    int oldColor = restored.g.board[0][0];
    restored.action(300+oldColor);
    assert(restored.player.bought[ITEM_COLOR] == 1 && !restored.items.used[ITEM_COLOR]);
    restored.action(307);
    assert(restored.tool == -1 && restored.player.bought[ITEM_COLOR] == 1);
    restored.action(27);
    restored.act(0);
    oldMoves = restored.g.movesLeft;
    restored.action(300+(oldColor+1)%restored.g.gemTypes);
    restored.finish();
    assert(restored.g.movesLeft == oldMoves && restored.player.bought[ITEM_COLOR] == 0);
    assert(restored.items.used[ITEM_COLOR]);
    restored.action(5);
    restored.action(7);
    restored.clock.stop();
    Window colorLoaded;
    colorLoaded.levels[0].targetScore = 1000000;
    colorLoaded.restore();
    assert(colorLoaded.page == Window::Play);
    assert(colorLoaded.items.used[ITEM_COLOR] && colorLoaded.player.bought[ITEM_COLOR] == 0);
    colorLoaded.clock.stop();
    restored.mode = 1;
    restored.begin(0);
    oldMoves = restored.g.movesLeft;
    restored.action(24);
    assert(restored.g.movesLeft == oldMoves);
    assert(restored.clock.isActive());
    std::cout << "shop GUI integration tests passed\n";
}
