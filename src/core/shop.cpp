#include "shop.h"
#include <climits>

// 1. 商品顺序表：修改价格只需要改这里。
const Product products[ITEM_COUNT] = {
    {ITEM_HAMMER, "破碎锤", 20, "消除指定的一颗宝石"},
    {ITEM_BOMB, "范围炸弹", 50, "消除指定位置周围3×3宝石"},
    {ITEM_SHUFFLE, "随机重排", 30, "重新排列棋盘"},
    {ITEM_STEPS, "步数增加", 60, "步数模式下增加5步"},
    {ITEM_UNDO, "撤销操作", 100, "恢复最近一次普通有效交换"},
    {ITEM_SWAP, "自由交换", 40, "任意交换两颗宝石"},
    {ITEM_COLOR, "宝石变色", 30, "将一颗普通宝石变为指定颜色"}
};

// 顺序查找：从头到尾查找对应道具，没找到返回 -1。
int findProduct(int id)
{
    for (int i = 0; i < ITEM_COUNT; i++)
    {
        if (products[i].id == id)
            return i;
    }
    return -1;
}

// 2. 金币与购买：余额足够才扣金币、增加对应库存。
bool buyItem(PlayerData &player, int id)
{
    int index = findProduct(id);
    if (index == -1) return false;
    int price = products[index].price;
    if (player.coins < price || player.bought[id] >= MAX_STOCK)
        return false;
    player.coins -= price;
    player.bought[id]++;
    return true;
}

// 每100分奖励1金币，首次通关另外奖励20金币。
int rewardCoins(PlayerData &player, int level, int score)
{
    if (level < 0 || level >= 5 || score < 0) return 0;
    int reward = score / 100;
    if (!player.firstWin[level])
    {
        reward += 20;
        player.firstWin[level] = true;
    }
    if (reward > MAX_COINS - player.coins)
        reward = MAX_COINS - player.coins;
    player.coins += reward;
    return reward;
}

// 3. 显示库存 = 本局的免费数量 + 长期购买数量。
int itemCount(const GameState &g, const PlayerData &player, int id)
{
    if (id < 0 || id >= ITEM_COUNT) return 0;
    int free = 0;
    if (id == ITEM_HAMMER) free = g.hammer;
    if (id == ITEM_BOMB) free = g.bomb;
    if (id == ITEM_SHUFFLE) free = g.reshuffleItem;
    return free + player.bought[id];
}

// 清空历史栈，避免撤销跨过一次道具操作。
void clearHistory(ItemState &items)
{
    while (!items.history.empty())
        items.history.pop();
}

void resetItems(ItemState &items)
{
    clearHistory(items);
    for (int i = 0; i < ITEM_COUNT; i++)
        items.used[i] = false;
}

bool canUseItem(const GameState &g, const PlayerData &player, const ItemState &items, int id)
{
    if (g.busy || itemCount(g, player, id) <= 0) return false;
    if (id >= ITEM_STEPS && items.used[id]) return false;
    if (id == ITEM_UNDO && items.history.empty()) return false;
    return true;
}

// 4. 普通交换：先复制游戏状态，成功后压栈，扣步并复用消除算法。
bool ordinaryMove(GameState &g, ItemState &items, int r1, int c1, int r2, int c2, bool timed)
{
    if (g.busy || (!timed && g.movesLeft <= 0)) return false;
    GameState before = g;
    if (!trySwap(g, r1, c1, r2, c2)) return false;
    if (!items.used[ITEM_UNDO])
        items.history.push(before);
    if (!timed) g.movesLeft--;
    g.comboRound = 0;
    while (resolveMatches(g) > 0)
        dropAndRefill(g);
    return true;
}

// 5. 基础道具：复用原来的函数。原函数只会扣免费数量。
// 如果免费数量为 0，就消耗一个购买库存，临时补 1 个给原函数扣除。
bool useBasicItem(GameState &g, PlayerData &player, ItemState &items, int id, int r, int c)
{
    if (id < ITEM_HAMMER || id > ITEM_SHUFFLE || !canUseItem(g, player, items, id))
        return false;
    if (id != ITEM_SHUFFLE && (r < 0 || r >= ROWS || c < 0 || c >= COLS))
        return false;
    if (id != ITEM_SHUFFLE && g.board[r][c] == SHOULD_DELETE)
        return false;

    clearHistory(items);
    if (id == ITEM_HAMMER)
    {
        if (g.hammer == 0)
        {
            player.bought[id]--;
            g.hammer++;
        }
        useHammer(g, r, c);
    }
    else if (id == ITEM_BOMB)
    {
        if (g.bomb == 0)
        {
            player.bought[id]--;
            g.bomb++;
        }
        useBomb(g, r, c);
    }
    else
    {
        reshuffle(g);
        if (g.reshuffleItem > 0) g.reshuffleItem--;
        else player.bought[id]--;
    }
    return true;
}

// 6. 专属道具：增加步数。
bool addSteps(GameState &g, PlayerData &player, ItemState &items)
{
    if (!canUseItem(g, player, items, ITEM_STEPS) || g.movesLeft > INT_MAX - 5)
        return false;
    g.movesLeft += 5;
    player.bought[ITEM_STEPS]--;
    items.used[ITEM_STEPS] = true;
    clearHistory(items);
    return true;
}

// 7. 撤销：取栈顶的上一步 GameState，整个结构体赋值会复制两个二维数组。
// 保留当前提示次数和免费库存；金币、购买库存本来就不在 GameState 里。
bool undoMove(GameState &g, PlayerData &player, ItemState &items)
{
    if (!canUseItem(g, player, items, ITEM_UNDO)) return false;
    int hint = g.hint;
    int hammer = g.hammer;
    int bomb = g.bomb;
    int shuffle = g.reshuffleItem;
    g = items.history.top();
    items.history.pop();
    g.hint = hint;
    g.hammer = hammer;
    g.bomb = bomb;
    g.reshuffleItem = shuffle;
    player.bought[ITEM_UNDO]--;
    items.used[ITEM_UNDO] = true;
    clearHistory(items);
    return true;
}

// 8. 自由交换：调用原来的交换函数，加一个 true 表示放开交换限制。
// 它同时处理特殊宝石位置和彩虹触发；不消耗普通步数。
bool freeMove(GameState &g, PlayerData &player, ItemState &items, int r1, int c1, int r2, int c2)
{
    if (!canUseItem(g, player, items, ITEM_SWAP)) return false;
    if (!trySwap(g, r1, c1, r2, c2, true)) return false;
    player.bought[ITEM_SWAP]--;
    items.used[ITEM_SWAP] = true;
    clearHistory(items);
    g.comboRound = 0;
    while (resolveMatches(g) > 0)
        dropAndRefill(g);
    return true;
}

// 9. 宝石变色：修改二维数组中的一个元素，然后复用原来的消除算法。
bool recolorGem(GameState &g, PlayerData &player, ItemState &items, int r, int c, int newColor)
{
    // 先检查道具库存、本局限次、坐标和目标颜色，失败不扣道具。
    if (!canUseItem(g, player, items, ITEM_COLOR)) return false;
    if (r < 0 || r >= ROWS || c < 0 || c >= COLS) return false;
    if (newColor < 0 || newColor >= g.gemTypes) return false;
    if (g.board[r][c] == SHOULD_DELETE || g.special[r][c] != NORMAL) return false;
    if (g.board[r][c] == newColor) return false;

    g.board[r][c] = newColor;
    player.bought[ITEM_COLOR]--;
    items.used[ITEM_COLOR] = true;

    // 变色属于道具操作，清空历史栈，防止撤销跨过它。
    clearHistory(items);
    g.comboRound = 0;
    g.swapA = r * COLS + c; // 若形成四连/五连，优先在变色位置生成特殊宝石。
    g.swapB = -1;
    g.rainbowColor = -1;
    while (resolveMatches(g) > 0)
        dropAndRefill(g);
    return true;
}
