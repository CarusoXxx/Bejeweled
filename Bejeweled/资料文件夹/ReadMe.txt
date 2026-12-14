编译方法（Windows，g++）：
  g++ -std=c++11 -Wall -o game.exe main.cpp
运行：
  game.exe
（levels.txt 要和 game.exe 放同一目录，否则自动用内置默认关卡）

操作指令：
  输入 行1 列1 行2 列2  → 交换两个相邻宝石
  输入 h 行 列         → 使用破碎锤（单格消除）
  输入 b 行 列         → 使用范围炸弹（3x3消除）
  输入 q              → 退出游戏
（棋盘行列都是 0~7，左上角是 0 0）
文件说明：
  main.cpp     —— 全部核心逻辑 + 主循环（约430行）
  levels.txt   —— 5个关卡的配置（目标分 步数 宝石种类），可外部修改

***不需要创建有功能的道具/棋盘对象，除非你是在搞动画，这个程序不是面向对象的设计，没有必要。


现在的游戏已经实现了：
游戏主循环
关卡设置（具体设置在levels里面）
两个小道具（范围炸弹和锤子）
死局检测
根据需求文档写的游戏规则

不建议现在修改游戏的代码，如果没有需要就不要改。
但main里面交互那一块可以改一些，那只是测试用的，可以拿出去变成函数或者注释掉，用于测试。

关于数据结构：
写了一个记录状态的结构体，里面board是宝石分布图。
到时候可以在做GUI的时候新建一个宝石数据结构参照board的信息。
***不需要创建有功能的道具/棋盘对象，除非你是在搞动画，这个程序不是面向对象的设计，没有必要。
不建议直接用这个数组，考虑到还有动画以及钻石状态啥的的问题。
建议参照更新后的board给的状态进行动画的播放。
不知道动画咋搞的所以没有在更新状态的函数里做特殊设置。
busy可以用来锁定状态，有这么一个busy用来判断现在能不能操作别忘了用。

关于拓展功能：
现在完成了关卡、道具、不同的游戏目标、死局重排这几个拓展功能。
现在死局没有惩罚是直接重排，测试的时候觉得没有挑战性可以改。
提示、计时等内容需要GUI层面实现，我这边没做。

====================================================
函数清单（全项目唯一实现，不要重复定义）
====================================================

【常量/全局】
  ROWS, COLS            棋盘尺寸 8x8
  MAX_GEM_TYPES         宝石类型上限 7
  SHOULD_DELETE         消除标记值 -1
  LEVELS[5]             硬编码默认关卡（levels.txt 丢失时回退用）
  dir[4][2]             四方向偏移表（isMatched 内部用）

【数据结构】
  struct Level          { targetScore, moves, gemTypes }
  struct GameState      { board[8][8], score, movesLeft, level,
                          comboRound, gemTypes, hammer, bomb,
                          reshuffleItem, hint, busy }

----------------------------------------------------
核心算法（按调用顺序）
----------------------------------------------------

1. bool isMatched(const GameState& g, int r, int c)
   作用：判断 board[r][c] 这颗宝石是否属于某个三连（横/竖）
   返回：true=该被消除
   调用：resolveMatches / trySwap / isDeadlock / reshuffle

2. int resolveMatches(GameState& g)
   作用：扫描全盘，消除所有三连，按需求计分（含连锁倍率），置空
   返回：本轮消除的得分（>0 表示有消除，连锁循环靠它判断继续）
   调用：main 连锁循环 / useHammer / useBomb

3. void dropAndRefill(GameState& g)
   作用：消除后列内沉降 + 顶部补新随机宝石
   调用：main 连锁循环 / useHammer / useBomb

4. bool trySwap(GameState& g, int r1, int c1, int r2, int c2)
   作用：尝试交换两相邻格；产生消除则保留，否则撤回
   返回：true=交换有效；false=无效（棋盘已自动还原）
   调用：main

5. bool isDeadlock(GameState& g)
   作用：穷举所有相邻交换，判断是否还有可消除的走法
   返回：true=死局（无活路）
   调用：reshuffle / startLevel / main

6. void reshuffle(GameState& g)
   作用：Fisher-Yates 随机重排，直到无现成三连且非死局
   调用：startLevel / main（死局时自动调用）

----------------------------------------------------
初始化与关卡
----------------------------------------------------

7. void initBoardRandom(GameState& g)
   作用：用随机数字填满棋盘（简单版，可能有现成三连）
   调用：startLevel

8. void startLevel(GameState& g, const Level levels[], int levelIdx)
   作用：开始指定关卡——重置分数/步数/道具/棋盘，确保非死局
   调用：main

9. bool loadLevels(const char* filename, Level levels[], int maxLevels)
   作用：从文件读关卡配置（目标分 步数 宝石种类）
   返回：true=读取成功
   调用：main

10. void loadDefaultLevels(Level levels[])
    作用：文件丢失时的硬编码回退
    调用：main

----------------------------------------------------
道具
----------------------------------------------------

11. void useHammer(GameState& g, int r, int c)
    作用：破碎锤——单格消除（+10分），随后下落+连锁
    调用：main

12. void useBomb(GameState& g, int r, int c)
    作用：范围炸弹——3x3 消除（边界裁剪，每颗+10分），随后下落+连锁
    调用：main

----------------------------------------------------
打印/输出
----------------------------------------------------

13. void printBoard(const GameState& g)
    作用：控制台打印棋盘
    调用：main

----------------------------------------------------
主流程
----------------------------------------------------

14. int main()
    作用：读关卡配置 → startLevel → 主循环
    主循环：读指令 → trySwap/道具 → 连锁结算 → 死局检测 → 胜负判定

====================================================
接手规则（重要）
====================================================
1. 以上函数全部已实现，不要重新定义同名函数
2. 核心算法(1-6)不要改，改了会破坏连锁/计分/死局逻辑
3. main 里的交互输入是测试用的，可以改成 GUI 调用
4. 新增道具：仿照 useHammer/useBomb 的结构——
   标记 SHOULD_DELETE → dropAndRefill → while(resolveMatches>0) dropAndRefill
5. 新增关卡：直接在 levels.txt 加一行"目标分 步数 宝石种类"即可