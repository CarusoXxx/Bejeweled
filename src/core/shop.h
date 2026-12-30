#pragma once
#include "game.h"
#include <stack>

// 道具编号从 0 开始，正好可以作为数组下标。
const int ITEM_COUNT = 7;
enum ItemId
{
    ITEM_HAMMER, ITEM_BOMB, ITEM_SHUFFLE,
    ITEM_STEPS, ITEM_UNDO, ITEM_SWAP, ITEM_COLOR
};

struct Product
{
    int id;
    const char *name;
    int price;
    const char *description;
};

// 商城顺序表（数组）；实际内容写在 shop.cpp 中。
extern const Product products[ITEM_COUNT];

// 玩家的长期数据：购买库存不会随关卡重置。
struct PlayerData
{
    int coins = 0;
    int bought[ITEM_COUNT] = {};
    bool firstWin[5] = {};
};

// 本局数据：使用标记与历史栈，每开一局重新初始化。
struct ItemState
{
    bool used[ITEM_COUNT] = {};
    std::stack<GameState> history;
};

const int MAX_COINS = 1000000000;
const int MAX_STOCK = 9999;
int findProduct(int id);
bool buyItem(PlayerData &player, int id);
int rewardCoins(PlayerData &player, int level, int score);
int itemCount(const GameState &g, const PlayerData &player, int id);
void clearHistory(ItemState &items);
void resetItems(ItemState &items);
bool canUseItem(const GameState &g, const PlayerData &player, const ItemState &items, int id);
bool ordinaryMove(GameState &g, ItemState &items, int r1, int c1, int r2, int c2, bool timed);
bool useBasicItem(GameState &g, PlayerData &player, ItemState &items, int id, int r, int c);
bool addSteps(GameState &g, PlayerData &player, ItemState &items);
bool undoMove(GameState &g, PlayerData &player, ItemState &items);
bool freeMove(GameState &g, PlayerData &player, ItemState &items, int r1, int c1, int r2, int c2);
bool recolorGem(GameState &g, PlayerData &player, ItemState &items, int r, int c, int newColor);
