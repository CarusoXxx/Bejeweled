#include "game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

DropCallback onDrop = nullptr;
SoundCallback onSound = nullptr;

const Level DEFAULT_LEVELS[5] = {
    {800, 30, 5},
    {1200, 28, 5},
    {1500, 25, 6},
    {1800, 25, 6},
    {2000, 22, 7}};

namespace
{
// 一条同色连线：axis 为 0 表示横向、1 表示纵向；line 为行号或列号；
// from～to 为这条线在 axis 方向上的起止下标；color 为该连线的颜色。
struct Run
{
    int axis, line, from, to, color;
};

// 收集棋盘上所有长度 ≥3 的同色连线，返回条数（最多 32 条）。
int scanRuns(const GameState &g, Run runs[32])
{
    int n = 0;
    for (int axis = 0; axis < 2; ++axis)
    {
        for (int line = 0; line < 8; ++line)
        {
            auto value = [&](int j) { return axis ? g.board[j][line] : g.board[line][j]; };
            for (int i = 0, end; i < 8; i = end)
            {
                end = i + 1;
                while (end < 8 && value(end) == value(i))
                    ++end;
                if (end - i < 3 || value(i) == SHOULD_DELETE)
                    continue;
                if (n < 32)
                    runs[n++] = Run{axis, line, i, end - 1, value(i)};
            }
        }
    }
    return n;
}

// 棋盘上某种颜色还剩几颗；彩虹被连锁引爆时挑最多的一种清除。
int countColor(const GameState &g, int color)
{
    int count = 0;
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
            if (g.board[r][c] == color)
                ++count;
    return count;
}

// 把 (r,c) 和相邻格交换后是否会产生消除（只改棋盘副本，不触碰原状态）。
bool swapWouldMatch(const GameState &g, int r1, int c1, int r2, int c2)
{
    GameState copy = g;
    std::swap(copy.board[r1][c1], copy.board[r2][c2]);
    return isMatched(copy, r1, c1) || isMatched(copy, r2, c2);
}
} // namespace

// ============================================================ 匹配判断
bool isMatched(const GameState &g, int r, int c)
{
    if (r < 0 || r >= ROWS || c < 0 || c >= COLS)
        return false;
    const int kind = g.board[r][c];
    if (kind == SHOULD_DELETE)
        return false;

    // 分别检查水平方向和垂直方向，统计包含本格在内的连续同色长度。
    for (int axis = 0; axis < 2; ++axis)
    {
        int length = 1;
        for (int sign : {-1, 1})
        {
            for (int step = 1; step <= 2; ++step)
            {
                int nr = r + (axis ? sign * step : 0);
                int nc = c + (axis ? 0 : sign * step);
                if (nr < 0 || nr >= ROWS || nc < 0 || nc >= COLS)
                    break;
                if (g.board[nr][nc] != kind)
                    break;
                ++length;
            }
        }
        if (length >= 3)
            return true;
    }
    return false;
}

// ============================================================ 消除结算
int resolveMatches(GameState &g)
{
    bool removed[ROWS][COLS] = {};
    bool fired[ROWS][COLS] = {};     // 这一轮已经引爆过的特殊宝石
    int drop[ROWS][COLS] = {};       // 消除后留在原格的新特殊宝石
    int dropColor[ROWS][COLS] = {};  // 新特殊宝石继承的颜色
    int points = 0;
    bool rainbowHit = false;

    // ---- 1. 彩虹刚被交换：清除目标颜色的全部宝石和场上所有彩虹。
    if (g.rainbowColor >= 0)
    {
        rainbowHit = true;
        for (int r = 0; r < ROWS; ++r)
            for (int c = 0; c < COLS; ++c)
                if (g.board[r][c] == g.rainbowColor || g.special[r][c] == RAINBOW)
                    removed[r][c] = true;
        g.rainbowColor = -1;
    }

    // ---- 2. 横竖逐段扫描连线，标记待消除格并累加长连奖励。
    // 交叉格只会被标记一次，基础分在步骤 4 统一按格计算。
    Run runs[32];
    int runCount = scanRuns(g, runs);
    bool inH[ROWS][COLS] = {};
    bool inV[ROWS][COLS] = {};
    for (int k = 0; k < runCount; ++k)
    {
        const Run &run = runs[k];
        int n = run.to - run.from + 1;
        points += n == 4 ? 20 : n == 5 ? 50 : n >= 6 ? 80 : 0;
        for (int j = run.from; j <= run.to; ++j)
        {
            int row = run.axis ? j : run.line;
            int col = run.axis ? run.line : j;
            (run.axis ? inV : inH)[row][col] = true;
            removed[row][col] = true;
        }
    }

    // ---- 3. 长连生成特殊宝石：
    //     横向四连 -> 横向线宝石（清整行）；纵向四连 -> 纵向线宝石（清整列）；
    //     五连及以上 -> 彩虹；横竖交叉处 -> 炸弹。
    //     优先落在交叉点，其次落在玩家刚交换过的格子，否则取连线中点。
    for (int k = 0; k < runCount; ++k)
    {
        const Run &run = runs[k];
        int n = run.to - run.from + 1;
        int kind = n >= 5 ? RAINBOW : n == 4 ? (run.axis ? LINE_V : LINE_H) : NORMAL;
        if (kind == NORMAL)
            continue;

        int pick = -1;
        for (int j = run.from; j <= run.to && pick < 0; ++j)
        {
            int row = run.axis ? j : run.line;
            int col = run.axis ? run.line : j;
            if (inH[row][col] && inV[row][col])
                pick = j;
        }
        for (int j = run.from; j <= run.to && pick < 0; ++j)
        {
            int row = run.axis ? j : run.line;
            int col = run.axis ? run.line : j;
            if (row * COLS + col == g.swapA || row * COLS + col == g.swapB)
                pick = j;
        }
        if (pick < 0)
            pick = (run.from + run.to) / 2;

        int row = run.axis ? pick : run.line;
        int col = run.axis ? run.line : pick;
        drop[row][col] = kind;
        dropColor[row][col] = run.color;
    }
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
            if (inH[r][c] && inV[r][c])
            {
                drop[r][c] = BOMB;
                dropColor[r][c] = g.board[r][c];
            }

    // ---- 4. 被消除的特殊宝石连锁引爆。
    //      线宝石清整行/整列，炸弹清 3×3，彩虹清掉场上最多的一种颜色。
    //      新标记为 removed 的格子可能再次触发特殊宝石，因此循环到稳定为止。
    for (bool again = true; again;)
    {
        again = false;
        for (int r = 0; r < ROWS; ++r)
        {
            for (int c = 0; c < COLS; ++c)
            {
                int kind = g.special[r][c];
                if (!removed[r][c] || fired[r][c] || kind == NORMAL)
                    continue;
                fired[r][c] = true;
                again = true;
                if (kind == LINE_H)
                {
                    for (int j = 0; j < COLS; ++j)
                        removed[r][j] = true;
                }
                else if (kind == LINE_V)
                {
                    for (int i = 0; i < ROWS; ++i)
                        removed[i][c] = true;
                }
                else if (kind == BOMB)
                {
                    for (int i = r - 1; i <= r + 1; ++i)
                        for (int j = c - 1; j <= c + 1; ++j)
                            if (i >= 0 && i < ROWS && j >= 0 && j < COLS)
                                removed[i][j] = true;
                }
                else
                {
                    rainbowHit = true;
                    int most = 0;
                    for (int k = 1; k < g.gemTypes; ++k)
                        if (countColor(g, k) > countColor(g, most))
                            most = k;
                    for (int i = 0; i < ROWS; ++i)
                        for (int j = 0; j < COLS; ++j)
                            if (g.board[i][j] == most)
                                removed[i][j] = true;
                }
            }
        }
    }

    // ---- 5. 每颗被消除的宝石加 10 分，然后清空棋盘上的标记格。
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
            if (removed[r][c])
            {
                points += 10;
                g.board[r][c] = SHOULD_DELETE;
                g.special[r][c] = NORMAL;
            }

    // ---- 6. 新生成的特殊宝石留在原格，颜色跟随刚才的连线。
    bool made = false;
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
            if (drop[r][c] != NORMAL)
            {
                g.board[r][c] = dropColor[r][c];
                g.special[r][c] = drop[r][c];
                made = true;
            }

    if (!points)
        return 0;

    // ---- 7. 连锁倍率：第 1、2、3、4 轮分别乘 1、2、3、4，最高 4 倍。
    ++g.comboRound;
    points *= g.comboRound > 4 ? 4 : g.comboRound;
    g.score += points;

    if (onSound)
        onSound(rainbowHit ? SOUND_RAINBOW : made ? SOUND_SPECIAL : g.comboRound > 1 ? SOUND_COMBO : SOUND_MATCH);
    return points;
}

// ============================================================ 下落补充
void dropAndRefill(GameState &g)
{
    // 通知界面：消除完成、下落开始（fy 为 false）。GUI 用这个快照做消除动画。
    if (onDrop)
        onDrop(g, false);

    for (int c = 0; c < COLS; ++c)
    {
        // 自底向上收集该列尚未消除的宝石，gem[0] 是最底下的。
        int gem[ROWS] = {};
        int sp[ROWS] = {};
        int count = 0;
        for (int r = ROWS - 1; r >= 0; --r)
        {
            if (g.board[r][c] == SHOULD_DELETE)
                continue;
            gem[count] = g.board[r][c];
            sp[count] = g.special[r][c];
            ++count;
        }

        // 顶部空出的位置补新宝石，其余宝石依次下落（保持原有上下顺序）。
        int missing = ROWS - count;
        for (int r = 0; r < ROWS; ++r)
        {
            if (r < missing)
            {
                g.board[r][c] = rand() % g.gemTypes;
                g.special[r][c] = NORMAL;
            }
            else
            {
                --count;
                g.board[r][c] = gem[count];
                g.special[r][c] = sp[count];
            }
        }
    }

    // 通知界面：下落后的棋盘已就绪（fy 为 true）。
    if (onDrop)
        onDrop(g, true);
}

// ============================================================ 交换
bool trySwap(GameState &g, int r1, int c1, int r2, int c2, bool freeSwap)
{
    if (r1 < 0 || r1 >= ROWS || c1 < 0 || c1 >= COLS ||
        r2 < 0 || r2 >= ROWS || c2 < 0 || c2 >= COLS ||
        (r1 == r2 && c1 == c2) ||
        (!freeSwap && std::abs(r1 - r2) + std::abs(c1 - c2) != 1))
        return false;
    // 自由交换也要有实际变化：同色同类型且不是彩虹时不消耗道具。
    if (freeSwap && g.board[r1][c1] == g.board[r2][c2] &&
        g.special[r1][c1] == g.special[r2][c2] && g.special[r1][c1] != RAINBOW)
        return false;

    std::swap(g.board[r1][c1], g.board[r2][c2]);
    std::swap(g.special[r1][c1], g.special[r2][c2]);
    g.rainbowColor = -1;

    // 彩虹和任意相邻宝石交换都算有效：记录要清除的颜色，交给 resolveMatches 引爆。
    if (g.special[r1][c1] == RAINBOW || g.special[r2][c2] == RAINBOW)
    {
        int rr = g.special[r1][c1] == RAINBOW ? r1 : r2;
        int rc = g.special[r1][c1] == RAINBOW ? c1 : c2;
        // 交换后彩虹位于 (rr,rc)，另一颗宝石位于它交换前所在的格子。
        // 注意必须同时比较行和列：横向交换时 rr 仍等于 r1，只看行会取错格子。
        bool rainbowAtFirst = (rr == r1 && rc == c1);
        int orow = rainbowAtFirst ? r2 : r1;
        int ocol = rainbowAtFirst ? c2 : c1;
        g.rainbowColor = g.board[orow][ocol];
        g.swapA = rr * COLS + rc;
        g.swapB = orow * COLS + ocol;
        return true;
    }

    if (freeSwap || isMatched(g, r1, c1) || isMatched(g, r2, c2))
    {
        g.swapA = r1 * COLS + c1;
        g.swapB = r2 * COLS + c2;
        return true;
    }

    // 无效交换：换回原状，不扣步数。
    std::swap(g.board[r1][c1], g.board[r2][c2]);
    std::swap(g.special[r1][c1], g.special[r2][c2]);
    return false;
}

// ============================================================ 死局检测与重排
bool isDeadlock(const GameState &g)
{
    // 场上有彩虹，随便换一颗都能清，不算死局。
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
            if (g.special[r][c] == RAINBOW)
                return false;

    // 只需尝试每个格子与右邻、下邻交换，就能覆盖全部相邻交换。
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
        {
            if (c + 1 < COLS && swapWouldMatch(g, r, c, r, c + 1))
                return false;
            if (r + 1 < ROWS && swapWouldMatch(g, r, c, r + 1, c))
                return false;
        }
    return true;
}

void reshuffle(GameState &g)
{
    for (;;)
    {
        int boardFlat[ROWS * COLS] = {};
        int specialFlat[ROWS * COLS] = {};
        for (int r = 0; r < ROWS; ++r)
            for (int c = 0; c < COLS; ++c)
            {
                boardFlat[r * COLS + c] = g.board[r][c];
                specialFlat[r * COLS + c] = g.special[r][c];
            }

        // Fisher-Yates 洗牌：颜色和特殊标记一起移动。
        for (int i = ROWS * COLS - 1; i > 0; --i)
        {
            int j = rand() % (i + 1);
            std::swap(boardFlat[i], boardFlat[j]);
            std::swap(specialFlat[i], specialFlat[j]);
        }

        for (int r = 0; r < ROWS; ++r)
            for (int c = 0; c < COLS; ++c)
            {
                g.board[r][c] = boardFlat[r * COLS + c];
                g.special[r][c] = specialFlat[r * COLS + c];
            }

        bool hasMatch = false;
        for (int r = 0; r < ROWS && !hasMatch; ++r)
            for (int c = 0; c < COLS; ++c)
                if (isMatched(g, r, c))
                {
                    hasMatch = true;
                    break;
                }

        if (!hasMatch && !isDeadlock(g))
            break;
    }
}

// ============================================================ 关卡配置
bool loadLevels(const char *filename, Level levels[], int maxLevels)
{
    FILE *file = std::fopen(filename, "r");
    if (!file)
        return false;

    int n = 0;
    while (n < maxLevels &&
           std::fscanf(file, "%d %d %d",
                       &levels[n].targetScore,
                       &levels[n].moves,
                       &levels[n].gemTypes) == 3)
    {
        if (levels[n].gemTypes < 3 || levels[n].gemTypes > MAX_GEM_TYPES ||
            levels[n].moves <= 0 || levels[n].targetScore <= 0)
            break;
        ++n;
    }
    std::fclose(file);
    return n == maxLevels;
}

void loadDefaultLevels(Level levels[])
{
    for (int i = 0; i < 5; ++i)
        levels[i] = DEFAULT_LEVELS[i];
}

void startLevel(GameState &g, const Level levels[], int levelIdx)
{
    g.level = levelIdx;
    g.gemTypes = levels[levelIdx].gemTypes;
    g.score = 0;
    g.movesLeft = levels[levelIdx].moves;
    g.comboRound = 0;
    g.busy = false;
    g.swapA = g.swapB = -1;
    g.rainbowColor = -1;
    g.hammer = 2;
    g.bomb = 1;
    g.reshuffleItem = 1;
    g.hint = 2;

    // 随机生成开局棋盘：填每格时避免直接形成三连，填完再确认不是死局。
    // 若恰好是死局则整盘重新生成。
    do
    {
        for (int r = 0; r < ROWS; ++r)
            for (int c = 0; c < COLS; ++c)
            {
                int &v = g.board[r][c];
                g.special[r][c] = NORMAL;
                do
                {
                    v = rand() % g.gemTypes;
                } while ((r >= 2 && v == g.board[r - 1][c] && v == g.board[r - 2][c]) ||
                         (c >= 2 && v == g.board[r][c - 1] && v == g.board[r][c - 2]));
            }
    } while (isDeadlock(g));
}

// ============================================================ 道具
void useHammer(GameState &g, int r, int c)
{
    if (g.hammer <= 0)
        return;
    if (r < 0 || r >= ROWS || c < 0 || c >= COLS)
        return;

    g.comboRound = 0;
    --g.hammer;
    g.score += 10;
    g.board[r][c] = SHOULD_DELETE;
    g.special[r][c] = NORMAL;

    // 消掉这一颗后下落、补新并结算连锁。
    dropAndRefill(g);
    while (resolveMatches(g) > 0)
        dropAndRefill(g);
}

void useBomb(GameState &g, int r, int c)
{
    if (g.bomb <= 0)
        return;
    if (r < 0 || r >= ROWS || c < 0 || c >= COLS)
        return;

    g.comboRound = 0;
    --g.bomb;
    for (int dr = -1; dr <= 1; ++dr)
        for (int dc = -1; dc <= 1; ++dc)
        {
            int nr = r + dr;
            int nc = c + dc;
            if (nr < 0 || nr >= ROWS || nc < 0 || nc >= COLS)
                continue;
            if (g.board[nr][nc] != SHOULD_DELETE)
            {
                g.board[nr][nc] = SHOULD_DELETE;
                g.special[nr][nc] = NORMAL;
                g.score += 10;
            }
        }

    // 炸弹范围清空后同样下落、补新并结算连锁。
    dropAndRefill(g);
    while (resolveMatches(g) > 0)
        dropAndRefill(g);
}

// ============================================================ 控制台输出
void printBoard(const GameState &g)
{
    std::cout << "  ";
    for (int c = 0; c < COLS; ++c)
        std::cout << c << " ";
    std::cout << "\n";
    for (int r = 0; r < ROWS; ++r)
    {
        std::cout << r << " ";
        for (int c = 0; c < COLS; ++c)
            std::cout << g.board[r][c] << " ";
        std::cout << "\n";
    }
    std::cout << "------------------------------\n";
}
