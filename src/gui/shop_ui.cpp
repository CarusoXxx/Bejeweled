#include "ui.h"

// Qt 对接代码：负责保存长期数据和绘制商城。
// 具体金币及道具规则都在 core/shop.cpp 中，避免在界面里重复写算法。
void Window::loadPlayer()
{
    player.coins = qBound(0, prefs.value("shop/coins", 0).toInt(), MAX_COINS);
    for (int i = 0; i < ITEM_COUNT; i++)
        player.bought[i] = qBound(0, prefs.value("shop/stock/" + QString::number(i), 0).toInt(), MAX_STOCK);
    for (int i = 0; i < 5; i++)
        player.firstWin[i] = prefs.value("shop/firstWin/" + QString::number(i), false).toBool();
    player.coins = 1000; // 临时测试金币
}

void Window::savePlayer()
{
    prefs.setValue("shop/coins", player.coins);
    for (int i = 0; i < ITEM_COUNT; i++)
        prefs.setValue("shop/stock/" + QString::number(i), player.bought[i]);
    for (int i = 0; i < 5; i++)
        prefs.setValue("shop/firstWin/" + QString::number(i), player.firstWin[i]);
    prefs.sync();
    if (prefs.status() != QSettings::NoError)
        note = "金币或库存保存失败";
}

// 当前存档只能继续一次有效操作，否则可能反复通关刷取同一份金币。
void Window::invalidateSavedGame()
{
    if (savedCurrent)
    {
        prefs.remove("slot");
        prefs.sync();
        savedCurrent = false;
    }
}

void Window::openShop(Page back)
{
    resetChoice();
    shopBack = back;
    page = Shop;
}

// 复用原界面的 label、box、button，配色自动跟随四套主题。
void Window::drawShop(QPainter &p)
{
    button(p, {48, 38, 150, 48}, "‹ 返回", 14);
    label(p, {240, 38, 560, 58}, "道具商城", 34, "", true);
    label(p, {800, 38, 200, 48}, QString("金币 %1").arg(player.coins), 22, t.accent, true);

    for (int i = 0; i < ITEM_COUNT; i++)
    {
        int x = 76 + (i % 2) * 450;
        int y = 105 + (i / 2) * 143;
        box(p, {x, y, 438, 133}, QColor(t.panel));
        label(p, {x+12, y+3, 414, 30}, QString::fromUtf8(products[i].name), 24, "", true);
        label(p, {x+12, y+33, 414, 26}, QString::fromUtf8(products[i].description), 16);
        QString type = i < ITEM_STEPS ? "基础道具" : "商城专属";
        label(p, {x+12, y+59, 414, 25},
              type + QString(" · 已购库存 %1").arg(player.bought[i]), 15);
        button(p, {x+100, y+88, 238, 36}, QString("购买 · %1 金币").arg(products[i].price),
               200+i, true, player.coins >= products[i].price && player.bought[i] < MAX_STOCK);
    }
    QString message = note.isEmpty() ? "每100分奖励1金币；购买库存跨关卡保留" : note;
    label(p, {60, 690, 920, 45}, message, 17);
}
