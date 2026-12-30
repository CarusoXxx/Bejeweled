#include "shop.h"
#include <cassert>
#include <cstdlib>
#include <iostream>

// 检查整个棋盘和特殊宝石是否都恢复。
void sameBoard(const GameState &a, const GameState &b)
{
    for (int r=0; r<ROWS; r++)
        for (int c=0; c<COLS; c++)
        {
            assert(a.board[r][c] == b.board[r][c]);
            assert(a.special[r][c] == b.special[r][c]);
        }
    assert(a.score == b.score);
    assert(a.movesLeft == b.movesLeft);
    assert(a.comboRound == b.comboRound);
}

// 找到任意能正常交换的两个格子。
void findMove(const GameState &g, int &a, int &b)
{
    for (int i=0; i<64; i++)
        for (int j : {i+1, i+8})
        {
            GameState copy = g;
            if (trySwap(copy, i/8, i%8, j/8, j%8))
            {
                a=i; b=j; return;
            }
        }
    assert(false);
}

int main()
{
    srand(42);
    PlayerData p;
    ItemState items;
    GameState g;
    startLevel(g, DEFAULT_LEVELS, 0);

    assert(!buyItem(p, ITEM_HAMMER));
    assert(!buyItem(p, -1));
    assert(rewardCoins(p, 0, 800) == 28);
    assert(rewardCoins(p, 0, 800) == 8);
    assert(p.coins == 36);
    p.coins = 1000;
    for (int i=0; i<ITEM_COUNT; i++) assert(buyItem(p,i));
    assert(p.coins == 670);

    assert(itemCount(g,p,ITEM_HAMMER) == 3);
    assert(!useBasicItem(g,p,items,ITEM_HAMMER,-1,0));
    assert(g.hammer == 2 && p.bought[ITEM_HAMMER] == 1);
    assert(useBasicItem(g,p,items,ITEM_HAMMER,0,0));
    assert(g.hammer == 1 && p.bought[ITEM_HAMMER] == 1);
    assert(useBasicItem(g,p,items,ITEM_HAMMER,0,0));
    assert(g.hammer == 0 && p.bought[ITEM_HAMMER] == 1);
    assert(useBasicItem(g,p,items,ITEM_HAMMER,0,0));
    assert(g.hammer == 0 && p.bought[ITEM_HAMMER] == 0);
    assert(!useBasicItem(g,p,items,ITEM_HAMMER,0,0));
    assert(useBasicItem(g,p,items,ITEM_BOMB,0,0));
    assert(g.bomb == 0 && p.bought[ITEM_BOMB] == 1);

    startLevel(g,DEFAULT_LEVELS,1);
    resetItems(items);
    assert(g.hammer == 2 && g.bomb == 1 && p.bought[ITEM_BOMB] == 1);
    int steps = g.movesLeft;
    assert(addSteps(g,p,items));
    assert(g.movesLeft == steps+5 && p.bought[ITEM_STEPS] == 0);
    p.bought[ITEM_STEPS] = 1;
    assert(!addSteps(g,p,items));

    // 彩虹交换后撤销：包含特殊标记、得分、步数和连锁轮次。
    g.special[0][0] = RAINBOW;
    g.special[2][2] = LINE_H;
    GameState before = g;
    assert(!ordinaryMove(g,items,0,0,7,7,false));
    assert(items.history.empty());
    assert(ordinaryMove(g,items,0,0,0,1,false));
    assert(g.score > before.score && g.movesLeft == before.movesLeft-1);
    assert(items.history.size() == 1);
    g.hint--; // 撤销不退回已用提示
    assert(undoMove(g,p,items));
    sameBoard(g,before);
    assert(g.hint == before.hint-1 && p.bought[ITEM_UNDO] == 0);
    p.bought[ITEM_UNDO] = 1;
    assert(!undoMove(g,p,items));

    startLevel(g,DEFAULT_LEVELS,0);
    resetItems(items);
    int a=-1,b=-1;
    findMove(g,a,b);
    assert(ordinaryMove(g,items,a/8,a%8,b/8,b%8,false));
    assert(!items.history.empty());
    assert(useBasicItem(g,p,items,ITEM_BOMB,0,0));
    assert(items.history.empty() && !undoMove(g,p,items));

    // 构造无三连的棋盘：交换不同类型的特殊宝石而不触发消除。
    startLevel(g,DEFAULT_LEVELS,0);
    resetItems(items);
    bool found = false;
    for (int i=0; i<64 && !found; i++)
        for (int j=i+1; j<64 && !found; j++)
        {
            if (abs(i/8-j/8)+abs(i%8-j%8)<=1) continue;
            GameState copy = g;
            copy.special[i/8][i%8] = LINE_V;
            if (!trySwap(copy,i/8,i%8,j/8,j%8,true)) continue;
            if (resolveMatches(copy) == 0) { a=i; b=j; found=true; }
        }
    assert(found);
    g.special[a/8][a%8] = LINE_V;
    before=g;
    assert(!freeMove(g,p,items,0,0,0,0));
    assert(freeMove(g,p,items,a/8,a%8,b/8,b%8));
    assert(g.special[b/8][b%8] == LINE_V);
    assert(g.board[b/8][b%8] == before.board[a/8][a%8]);
    assert(g.movesLeft == before.movesLeft && g.score == before.score);
    assert(p.bought[ITEM_SWAP] == 0 && items.used[ITEM_SWAP]);
    p.bought[ITEM_SWAP]=1;
    assert(!freeMove(g,p,items,a/8,a%8,b/8,b%8));

    // 远距离交换彩虹宝石仍然引爆，且不扣普通步数。
    startLevel(g,DEFAULT_LEVELS,0);
    resetItems(items);
    g.special[0][0] = RAINBOW;
    steps = g.movesLeft;
    assert(freeMove(g,p,items,0,0,7,7));
    assert(g.score > 0 && g.movesLeft == steps);
    assert(p.bought[ITEM_SWAP] == 0);
    // 变色测试：30金币、无免费额度、同色/特殊宝石/越界不消耗库存。
    assert(p.bought[ITEM_COLOR] == 1);
    assert(buyItem(p, ITEM_COLOR));
    resetItems(items);
    g = GameState{};
    g.gemTypes = 5;
    g.movesLeft = 10;
    for (int r=0; r<ROWS; r++)
        for (int c=0; c<COLS; c++)
            g.board[r][c] = (c + 2*r) % 5;
    g.special[3][3] = LINE_H;
    items.history.push(g);
    before = g;
    assert(itemCount(g,p,ITEM_COLOR) == 2);
    assert(!recolorGem(g,p,items,-1,0,1));
    assert(!recolorGem(g,p,items,0,0,5));
    assert(!recolorGem(g,p,items,0,0,-1));
    assert(!recolorGem(g,p,items,0,0,g.board[0][0]));
    assert(!recolorGem(g,p,items,3,3,0));
    sameBoard(g,before);
    assert(!items.history.empty() && p.bought[ITEM_COLOR] == 2);

    // 不产生三连也可以成功变色，不加分、不扣步，特殊宝石保持原状。
    assert(recolorGem(g,p,items,0,0,3));
    assert(g.board[0][0] == 3 && g.special[3][3] == LINE_H);
    assert(g.score == before.score && g.movesLeft == before.movesLeft);
    assert(p.bought[ITEM_COLOR] == 1 && items.used[ITEM_COLOR]);
    assert(items.history.empty() && !undoMove(g,p,items));
    assert(!recolorGem(g,p,items,0,0,4)); // 本局只能用一次
    assert(p.bought[ITEM_COLOR] == 1);

    // 新一局恢复使用资格；构造变色后横向三连，验证正常结算。
    resetItems(items);
    g = before;
    g.board[0][0] = 0; g.board[0][1] = 1; g.board[0][2] = 0;
    steps = g.movesLeft;
    assert(recolorGem(g,p,items,0,1,0));
    assert(g.score >= 30 && g.movesLeft == steps);
    assert(p.bought[ITEM_COLOR] == 0 && items.used[ITEM_COLOR]);
    startLevel(g,DEFAULT_LEVELS,0);
    resetItems(items);
    assert(itemCount(g,p,ITEM_COLOR) == 0);
    assert(!canUseItem(g,p,items,ITEM_COLOR));
    std::cout << "shop tests passed\n";
}
