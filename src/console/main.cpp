// 控制台版入口：只用文本交互测试核心玩法，不依赖 Qt。
//
// 编译（在仓库根目录执行）：
//   g++ -std=c++17 -O2 -I src/core src/core/game.cpp src/console/main.cpp -o game.exe
// 运行前可把 resources/levels.txt 复制到可执行文件同目录；缺失时使用内置关卡。
#include "../core/game.h"

#include <ctime>

int main()
{
    srand(static_cast<unsigned>(time(nullptr)));

    // 读关卡配置文件
    Level levels[5];
    if (!loadLevels("levels.txt", levels, 5))
    {
        loadDefaultLevels(levels);
        std::cout << "[提示] levels.txt 读取失败，使用内置默认关卡\n";
    }

    GameState g;
    startLevel(g, levels, 0);

    std::cout << "=== 宝石迷阵 ===\n";
    std::cout << "操作格式： 行1 列1 行2 列2（交换） | h 行 列（破碎锤） | b 行 列（炸弹）\n\n";

    bool gameOver = false;
    while (!gameOver)
    {
        std::cout << "----------------------------------------\n";
        std::cout << "关卡 " << (g.level + 1)
                  << " | 目标分 " << levels[g.level].targetScore
                  << " | 分数 " << g.score
                  << " | 剩余步数 " << g.movesLeft
                  << " | 锤 " << g.hammer << " 弹 " << g.bomb << "\n";
        printBoard(g);

        char cmd;
        std::cout << "> ";
        std::cin >> cmd;

        if (cmd == 'h')
        {
            int r, c;
            std::cin >> r >> c;
            useHammer(g, r, c);
        }
        else if (cmd == 'b')
        {
            int r, c;
            std::cin >> r >> c;
            useBomb(g, r, c);
        }
        else if (cmd == 'q')
        {
            break;
        }
        else
        {
            std::cin.putback(cmd);
            int r1, c1, r2, c2;
            std::cin >> r1 >> c1 >> r2 >> c2;

            if (!trySwap(g, r1, c1, r2, c2))
            {
                std::cout << "[无效交换] 该交换无法产生消除\n";
                continue;
            }
            --g.movesLeft;
            g.comboRound = 0;
        }

        // 交换或道具之后统一结算下落与连锁（道具内部已结算过，这里不会重复计分）。
        g.busy = true;
        while (resolveMatches(g) > 0)
            dropAndRefill(g);
        g.busy = false;

        if (isDeadlock(g))
        {
            std::cout << "[死局] 自动重排棋盘\n";
            reshuffle(g);
        }

        if (g.score >= levels[g.level].targetScore)
        {
            std::cout << "\n★ 通关！当前分数 " << g.score << " / 目标 "
                      << levels[g.level].targetScore << "\n";
            if (g.level + 1 >= 5)
            {
                std::cout << "☆☆ 全部通关！恭喜！☆☆\n";
                gameOver = true;
            }
            else
            {
                std::cout << "进入下一关...\n\n";
                startLevel(g, levels, g.level + 1);
            }
        }
        else if (g.movesLeft <= 0)
        {
            std::cout << "\n✗ 步数耗尽，挑战失败！分数 " << g.score
                      << " / 目标 " << levels[g.level].targetScore << "\n";
            gameOver = true;
        }
    }

    std::cout << "\n游戏结束。最终分数: " << g.score << "\n";
    return 0;
}
