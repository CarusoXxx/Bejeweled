// 核心逻辑单元测试（不依赖 Qt）。
//
// 编译并运行（在仓库根目录执行）：
//   g++ -std=c++17 -O2 -I src/core src/core/game.cpp tests/test_core.cpp -o tests/test_core.exe
//   .\tests\test_core.exe resources\levels.txt

#include "game.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

static int gChecks = 0;
static int gFailures = 0;

#define CHECK(condition)                                                       \
    do                                                                         \
    {                                                                          \
        ++gChecks;                                                             \
        if (!(condition))                                                      \
        {                                                                      \
            ++gFailures;                                                       \
            std::printf("  [FAIL] %s:%d  %s\n", __FILE__, __LINE__, #condition); \
        }                                                                      \
    } while (0)

// 构造一个没有三连、也没有死局的确定性棋盘：颜色编号 = (列 + 2×行) mod 类型数。
static GameState stripedBoard()
{
    GameState g;
    g.gemTypes = 5;
    g.movesLeft = 10;
    g.hammer = 2;
    g.bomb = 1;
    g.reshuffleItem = 1;
    g.hint = 2;
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
        {
            g.board[r][c] = (c + 2 * r) % g.gemTypes;
            g.special[r][c] = NORMAL;
        }
    return g;
}

static bool boardIsClean(const GameState &g)
{
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
            if (g.board[r][c] < 0 || g.board[r][c] >= g.gemTypes)
                return false;
    return true;
}

static void testLevels(const char *levelsPath)
{
    Level levels[5] = {};
    loadDefaultLevels(levels);
    CHECK(levels[0].targetScore == 800 && levels[0].moves == 30 && levels[0].gemTypes == 5);
    CHECK(levels[4].targetScore == 2000 && levels[4].moves == 22 && levels[4].gemTypes == 7);

    // 仓库中的 resources/levels.txt 应与内置默认关卡一致，并且能够完整读满 5 关。
    Level fileLevels[5] = {};
    bool loaded = loadLevels(levelsPath, fileLevels, 5);
    CHECK(loaded);
    if (loaded)
        for (int i = 0; i < 5; ++i)
            CHECK(std::memcmp(&levels[i], &fileLevels[i], sizeof(Level)) == 0);

    CHECK(!loadLevels("no-such-levels-file.txt", fileLevels, 5));
}

static void testStartLevel(const Level levels[])
{
    for (unsigned seed = 1; seed <= 30; ++seed)
    {
        srand(seed);
        GameState g;
        startLevel(g, levels, 0);
        CHECK(g.level == 0);
        CHECK(g.gemTypes == levels[0].gemTypes);
        CHECK(g.score == 0);
        CHECK(g.movesLeft == levels[0].moves);
        CHECK(g.comboRound == 0);
        CHECK(g.hammer == 2 && g.bomb == 1 && g.reshuffleItem == 1 && g.hint == 2);
        CHECK(g.rainbowColor == -1 && g.swapA == -1 && g.swapB == -1);
        CHECK(boardIsClean(g));

        bool hasInitialMatch = false;
        bool hasSpecial = false;
        for (int r = 0; r < ROWS; ++r)
            for (int c = 0; c < COLS; ++c)
            {
                hasInitialMatch = hasInitialMatch || isMatched(g, r, c);
                hasSpecial = hasSpecial || g.special[r][c] != NORMAL;
            }
        CHECK(!hasInitialMatch);
        CHECK(!hasSpecial);
        CHECK(!isDeadlock(g));
    }
}

static void testInvalidAndValidSwap(const Level levels[])
{
    GameState g = stripedBoard();

    // 不相邻 / 越界 / 与自身交换都必须被拒绝。
    GameState before = g;
    CHECK(!trySwap(g, 0, 0, 2, 2));
    CHECK(!trySwap(g, 0, 0, 0, 0));
    CHECK(!trySwap(g, -1, 0, 0, 0));
    CHECK(!trySwap(g, 0, 0, 0, COLS));
    CHECK(std::memcmp(g.board, before.board, sizeof(g.board)) == 0);
    CHECK(std::memcmp(g.special, before.special, sizeof(g.special)) == 0);

    // 不能形成消除的相邻交换应自动还原。
    GameState stripe = stripedBoard();
    GameState copy = stripe;
    CHECK(!trySwap(stripe, 0, 0, 0, 1));
    CHECK(std::memcmp(stripe.board, copy.board, sizeof(stripe.board)) == 0);
    CHECK(stripe.rainbowColor == -1);

    // 随机开局保证非死局，因此一定能找到至少一个有效交换。
    srand(20261229);
    GameState random = g;
    startLevel(random, levels, 0);
    bool found = false;
    for (int r = 0; r < ROWS && !found; ++r)
        for (int c = 0; c < COLS && !found; ++c)
        {
            if (c + 1 < COLS)
            {
                GameState trial = random;
                if (trySwap(trial, r, c, r, c + 1))
                {
                    found = true;
                    CHECK(trial.board[r][c] == random.board[r][c + 1]);
                    CHECK(trial.board[r][c + 1] == random.board[r][c]);
                    break;
                }
            }
            if (r + 1 < ROWS)
            {
                GameState trial = random;
                if (trySwap(trial, r, c, r + 1, c))
                    found = true;
            }
        }
    CHECK(found);
}

static void testFourRunCreatesLineGem()
{
    GameState g = stripedBoard();
    // 第 0 行前四格改成同色 → 横向四连，应在中点 (0,1) 生成横向线宝石。
    for (int c = 0; c < 4; ++c)
        g.board[0][c] = 0;

    CHECK(isMatched(g, 0, 0));
    CHECK(isMatched(g, 0, 1));
    CHECK(isMatched(g, 0, 3));
    CHECK(!isMatched(g, 0, 4));

    int points = resolveMatches(g);
    CHECK(points == 60); // 4 颗基础分 40 + 四连奖励 20，首轮倍率 ×1
    CHECK(g.score == 60);
    CHECK(g.comboRound == 1);
    CHECK(g.board[0][1] == 0);
    CHECK(g.special[0][1] == LINE_H);
    CHECK(g.board[0][0] == SHOULD_DELETE);
    CHECK(g.board[0][2] == SHOULD_DELETE);
    CHECK(g.board[0][3] == SHOULD_DELETE);
    CHECK(resolveMatches(g) == 0); // 已无连线，返回 0 且不再加分
    CHECK(g.score == 60);

    // 下落补充后棋盘应该完整、没有残留的删除标记，且特殊宝石保留。
    dropAndRefill(g);
    CHECK(boardIsClean(g));
    CHECK(g.special[0][1] == LINE_H);
}

static void testSpecialLineClearsRow()
{
    GameState g = stripedBoard();
    // 在 (0,1) 放一颗横向线宝石，再构造包含它的四连。
    // 四连触发旧线宝石清空整行，同时原格会重新生成一颗新的线宝石。
    g.special[0][1] = LINE_H;
    for (int c = 0; c < 4; ++c)
        g.board[0][c] = 0;

    int points = resolveMatches(g);
    CHECK(points == 100); // 四连奖励 20 + 整行 8 颗 × 10
    CHECK(g.comboRound == 1);
    CHECK(g.special[0][1] == LINE_H);
    CHECK(g.board[0][1] == 0);
    for (int c = 0; c < COLS; ++c)
        if (c != 1)
            CHECK(g.board[0][c] == SHOULD_DELETE); // 整行都被线宝石波及
    for (int r = 1; r < ROWS; ++r)
        CHECK(g.board[r][0] != SHOULD_DELETE); // 其他行不受影响
}

static void testRainbowSwap()
{
    GameState g = stripedBoard();
    const int targetColor = g.board[0][1];
    g.special[0][0] = RAINBOW;

    CHECK(trySwap(g, 0, 0, 0, 1));
    CHECK(g.rainbowColor == targetColor);
    CHECK(g.special[0][1] == RAINBOW);

    int points = resolveMatches(g);
    CHECK(points > 0);
    CHECK(g.score == points);
    CHECK(g.rainbowColor == -1);

    // 被交换的彩虹会清除目标颜色的全部宝石以及场上所有彩虹。
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
        {
            CHECK(g.board[r][c] != targetColor);
            CHECK(g.special[r][c] != RAINBOW);
        }
}

static void testTools()
{
    srand(7);
    GameState g = stripedBoard();

    int scoreBefore = g.score;
    useHammer(g, ROWS - 1, COLS - 1);
    CHECK(g.hammer == 1);
    CHECK(g.score >= scoreBefore + 10);
    CHECK(boardIsClean(g));

    // 次数耗尽后道具不应再生效。
    GameState exhausted = g;
    exhausted.hammer = 0;
    int score = exhausted.score;
    useHammer(exhausted, 0, 0);
    CHECK(exhausted.score == score);
    CHECK(std::memcmp(exhausted.board, g.board, sizeof(g.board)) == 0);

    g.bomb = 1;
    scoreBefore = g.score;
    useBomb(g, 0, 0); // 角落炸弹覆盖 2×2 = 4 格
    CHECK(g.bomb == 0);
    CHECK(g.score >= scoreBefore + 40);
    CHECK(boardIsClean(g));

    // 使用范围炸弹后剩余空格会被补齐，棋盘上不会有 SHOULD_DELETE。
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
            CHECK(g.board[r][c] >= 0);
}

static void testReshuffle()
{
    srand(99);
    GameState g = stripedBoard();
    // 人为制造三连，reshuffle 后必须既无现成连线也不是死局。
    g.board[0][0] = g.board[0][1] = g.board[0][2] = 2;
    g.special[3][3] = BOMB;
    reshuffle(g);

    bool hasMatch = false;
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
            hasMatch = hasMatch || isMatched(g, r, c);
    CHECK(!hasMatch);
    CHECK(!isDeadlock(g));
    CHECK(boardIsClean(g));

    int specialCount = 0;
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
            specialCount += g.special[r][c] != NORMAL;
    CHECK(specialCount == 1); // 重排只打乱位置，不丢弃特殊宝石

    // 含彩虹的棋盘永远不算死局。
    GameState rainbow = stripedBoard();
    rainbow.special[4][4] = RAINBOW;
    CHECK(!isDeadlock(rainbow));
}

int main(int argc, char **argv)
{
    const char *levelsPath = argc > 1 ? argv[1] : "resources/levels.txt";
    Level levels[5] = {};
    loadDefaultLevels(levels);

    testLevels(levelsPath);
    testStartLevel(levels);
    testInvalidAndValidSwap(levels);
    testFourRunCreatesLineGem();
    testSpecialLineClearsRow();
    testRainbowSwap();
    testTools();
    testReshuffle();

    std::printf("core tests: %d checks, %d failed\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
