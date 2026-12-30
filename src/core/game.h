#pragma once

// ============================================================================
//  Bejeweled（棱光之旅）—— 游戏核心接口
//
//  本文件只包含数据结构和函数声明，具体实现位于 game.cpp。
//  核心逻辑不依赖 Qt，图形界面、控制台版和单元测试共用这一份代码。
//
//  棋盘坐标：行 r、列 c 均从 0 开始，左上角为 (0, 0)。
//  棋盘内容：board 保存宝石颜色编号；special 保存特殊宝石类型。
//  消除中的格子用 SHOULD_DELETE(-1) 标记，随后由 dropAndRefill 补全。
// ============================================================================

#include <iostream>

// ---------------------------------------------------------------- 棋盘常量
constexpr int ROWS = 8;
constexpr int COLS = 8;

// 宝石颜色编号：0 红、1 橙、2 黄、3 绿、4 蓝、5 紫、6 白。
constexpr int MAX_GEM_TYPES = 7;

// 棋盘上表示“该格已被消除、等待下落补充”的标记值。
constexpr int SHOULD_DELETE = -1;

// ---------------------------------------------------------------- 特殊宝石
// special[r][c] 中保存的值；NORMAL 表示普通宝石。
enum SpecialGem
{
    NORMAL = 0,   // 普通宝石
    LINE_H = 1,   // 横向线宝石：被消除时清空整行
    LINE_V = 2,   // 纵向线宝石：被消除时清空整列
    BOMB = 3,     // 炸弹：被消除时清空周围 3×3
    RAINBOW = 4   // 彩虹：交换时清除对方颜色的全部宝石
};

// ---------------------------------------------------------------- 音效编号
// 通过 onSound 回调传给界面层，控制台版不注册回调即可忽略。
enum SoundId
{
    SOUND_MATCH = 1,   // 普通消除
    SOUND_COMBO = 2,   // 连锁消除
    SOUND_SPECIAL = 3, // 生成或触发特殊宝石
    SOUND_RAINBOW = 4, // 彩虹宝石
    SOUND_INVALID = 5, // 无效交换
    SOUND_TOOL = 6,    // 使用道具
    SOUND_WIN = 7      // 通关
};

// ---------------------------------------------------------------- 关卡配置
struct Level
{
    int targetScore; // 目标分数
    int moves;       // 步数上限；计时模式下每步折算为 5 秒
    int gemTypes;    // 本关使用的宝石种类数（3～7）
};

// levels.txt 缺失或格式错误时使用的内置五关配置。
extern const Level DEFAULT_LEVELS[5];

// ---------------------------------------------------------------- 游戏状态
// 全部会变化的数据都放在这里，GUI 会整体复制它来制作动画快照。
struct GameState
{
    int board[ROWS][COLS]{};   // 棋盘：每格的宝石颜色编号
    int special[ROWS][COLS]{}; // 特殊宝石标记，见 SpecialGem

    int score = 0;       // 当前得分
    int movesLeft = 0;   // 剩余步数
    int level = 0;       // 当前关卡下标（0～4）
    int comboRound = 0;  // 当前连锁轮次，从 1 开始计倍率
    int gemTypes = 0;    // 本关宝石种类数

    // 每关开始时的道具数量
    int hammer = 0;        // 破碎锤：消除单格
    int bomb = 0;          // 范围炸弹：消除 3×3
    int reshuffleItem = 0; // 手动重排
    int hint = 0;          // 提示次数

    bool busy = false; // 动画播放中为 true，此时禁止玩家操作

    // 最近一次有效交换的两格（0～63），用于决定四连/五连生成的特殊宝石落点。
    int swapA = -1;
    int swapB = -1;

    // 彩虹宝石被交换后待引爆的颜色；-1 表示当前没有待引爆的彩虹。
    int rainbowColor = -1;
};

// ---------------------------------------------------------------- 界面回调
// GUI 通过这两个全局回调录制动画帧和播放音效；控制台版保持 nullptr 即可。
using DropCallback = void (*)(const GameState &, bool);
using SoundCallback = void (*)(int);

extern DropCallback onDrop;  // 每次消除 / 下落前后回调，bool 表示下落是否完成
extern SoundCallback onSound; // 消除事件发生时回调，参数为 SoundId

// ---------------------------------------------------------------- 核心算法
// 判断 (r,c) 的宝石是否处于至少三颗同色的横向或纵向连线中。
bool isMatched(const GameState &g, int r, int c);

// 结算当前棋盘上的全部连线：
//   * 计分（长连奖励、基础分、连锁倍率）；
//   * 生成线宝石、彩虹宝石和炸弹；
//   * 触发被消除的特殊宝石（可连锁引爆）。
// 返回本轮得分；返回 0 表示棋盘上没有可消除的连线。
int resolveMatches(GameState &g);

// 让已标记 SHOULD_DELETE 的格子下落，并在顶部补充新随机宝石。
void dropAndRefill(GameState &g);

// 尝试交换两格。必须上下左右相邻：
//   * 能形成消除（或涉及彩虹宝石）时保留交换并返回 true；
//   * 否则自动换回原状并返回 false。
// 本函数不修改步数和连锁计数，由调用方负责。
// freeSwap 为 true 时允许远距离或不产生匹配的交换（用于商城道具）。
bool trySwap(GameState &g, int r1, int c1, int r2, int c2, bool freeSwap = false);

// 穷举所有相邻交换，判断棋盘是否已无可行走法（死局）。
// 场上有彩虹宝石时始终返回 false。
bool isDeadlock(const GameState &g);

// Fisher-Yates 随机重排，直到棋盘既没有现成连线也不是死局。
void reshuffle(GameState &g);

// ---------------------------------------------------------------- 初始化与关卡
// 读取关卡配置，每行三个整数：目标分数、步数、宝石种类数。
// 必须恰好读满 maxLevels 行有效配置才返回 true。
bool loadLevels(const char *filename, Level levels[], int maxLevels);

// 把关卡配置恢复为内置的 DEFAULT_LEVELS。
void loadDefaultLevels(Level levels[]);

// 开始第 levelIdx 关：重置分数、步数、道具和棋盘，保证开局无三连且非死局。
void startLevel(GameState &g, const Level levels[], int levelIdx);

// ---------------------------------------------------------------- 道具
// 破碎锤：消除 (r,c) 单格，之后正常下落与连锁。
void useHammer(GameState &g, int r, int c);

// 范围炸弹：消除以 (r,c) 为中心的 3×3 范围，之后正常下落与连锁。
void useBomb(GameState &g, int r, int c);

// 控制台打印棋盘（调试 / 控制台版使用）。
void printBoard(const GameState &g);
