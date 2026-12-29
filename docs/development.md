# 开发文档

本文面向继续维护和扩展游戏的开发者，说明核心数据结构、算法流程与代码约定。原来的 `资料文件夹/ReadMe.txt` 是早期控制台版的交接笔记，其中「全部代码都在 main.cpp」「不要新建函数」等内容已经过时；整理后以本文和源码注释为准。

## 一、总体架构

```text
src/core/game.h + game.cpp      纯 C++ 核心规则，不依赖 Qt
        ▲                 ▲
        │                 │
src/gui/ui.cpp       src/console/main.cpp       tests/test_core.cpp
  Qt 图形界面          文本交互入口              核心单元测试
```

- 核心负责一切会改变游戏结果的事情：匹配、计分、特殊宝石、下落、道具、重排、关卡加载。
- 图形界面只负责状态展示、动画快照、鼠标 / 键盘操作、音频和本地持久化。
- 控制台版与测试直接调用同一套核心函数，保证三处规则一致。
- **只有一个核心实现**：`game.h` 只有声明，定义全部在 `game.cpp`，不要再把实现写回头文件。

## 二、核心数据结构

### 常量与枚举

| 名称 | 含义 |
| --- | --- |
| `ROWS`、`COLS` | 棋盘尺寸 8×8 |
| `MAX_GEM_TYPES` | 宝石种类上限 7（颜色编号 0～6） |
| `SHOULD_DELETE` | `-1`，标记已消除、等待下落的格子 |
| `SpecialGem` | `NORMAL=0`、`LINE_H=1`、`LINE_V=2`、`BOMB=3`、`RAINBOW=4` |
| `SoundId` | `SOUND_MATCH=1` … `SOUND_WIN=7`，通过 `onSound` 回调传给界面 |

### `Level`

```cpp
struct Level { int targetScore; int moves; int gemTypes; };
```

`moves` 同时用于步数模式的可用步数和计时模式的限时（`moves * 5` 秒）；`gemTypes` 合法范围为 3～7。内置默认五关定义在 `DEFAULT_LEVELS[5]`。

### `GameState`

所有会变化的状态都集中在 `GameState`：

| 字段 | 说明 |
| --- | --- |
| `board[8][8]` | 每格的宝石颜色编号；`-1` 表示待下落补充 |
| `special[8][8]` | 每格的特殊宝石类型，见 `SpecialGem` |
| `score`、`movesLeft`、`level`、`gemTypes` | 得分、剩余步数、当前关卡下标、本关种类数 |
| `comboRound` | 当前连锁轮次，`resolveMatches` 每次得分时自增，倍率最高 4 |
| `hammer`、`bomb`、`reshuffleItem`、`hint` | 道具 / 提示剩余次数（每关初始 2 / 1 / 1 / 2） |
| `busy` | 动画播放期间为 `true`，禁止玩家操作（主要由界面维护） |
| `swapA`、`swapB` | 最近一次有效交换两格的一维下标（0～63），用于决定生成位置 |
| `rainbowColor` | 彩虹被交换后要清除的颜色；`-1` 表示无 |

### 回调

```cpp
extern DropCallback onDrop;   // void(const GameState&, bool filled)
extern SoundCallback onSound; // void(int soundId)
```

- `onDrop(state, false)`：`resolveMatches` 标记消除之后、`dropAndRefill` 实际下落之前；GUI 把它记录为一帧「消除」。
- `onDrop(state, true)`：下落补充完成之后的完整棋盘；GUI 记录为「下落」。
- `resolveMatches` 结束时会按事件类型调用 `onSound`。控制台与测试不设置回调（保持 `nullptr`）即可。

## 三、核心函数

### 匹配与结算

1. `bool isMatched(const GameState& g, int r, int c)`
   判断 `(r,c)` 是否属于至少三颗同色的横向或纵向连续段；忽略 `SHOULD_DELETE`。
2. `int resolveMatches(GameState& g)`
   结算一轮棋盘上的所有连线，返回本轮得分（已乘连锁倍率）；没有消除时返回 0，不加分、不增加连锁轮次。步骤：
   - 若存在 `rainbowColor`，标记目标颜色和所有彩虹待消除；
   - `scanRuns`（内部）收集所有长度 ≥3 的横 / 竖同色段，交叉格只标一次；
   - 累加长连奖励：4 连 +20、5 连 +50、6 连及以上 +80；
   - 生成特殊宝石：横向四连 → `LINE_H`，纵向四连 → `LINE_V`，五连及以上 → `RAINBOW`，横竖交叉点 → `BOMB`；
   - 遍历被标记消除的旧特殊宝石并引爆：线宝石清行 / 列，炸弹清 3×3，彩虹清场上数量最多的颜色；新波及的特殊宝石继续进入循环；
   - 每颗被消除的宝石 +10 分并置为 `SHOULD_DELETE`，再把本轮新生成的特殊宝石恢复回原格；
   - `++comboRound`，得分乘以 `min(comboRound, 4)` 后加入 `score`，调用 `onSound`。
   - 生成落点优先级：交叉点 → 本次交换的两格 → 连线中点。
3. `void dropAndRefill(GameState& g)`
   每列从底部向上收集未消除的宝石（颜色与特殊标记一起移动），顶部空位填充随机新宝石；前后分别触发 `onDrop` 回调。

### 交换、死局与重排

4. `bool trySwap(GameState& g, int r1, int c1, int r2, int c2)`
   先校验坐标合法且曼哈顿距离为 1。交换颜色与特殊标记后：
   - 若交换涉及彩虹：无论是否形成三连都算有效，记录「对方宝石的颜色」到 `rainbowColor` 并返回 `true`；
   - 若交换后任一格 `isMatched` 为真：记录 `swapA/swapB` 并返回 `true`；
   - 否则换回原状返回 `false`。
   - 注意：横向交换时彩虹交换前后的行号相同，判断彩虹新位置必须同时比较行和列（见 `game.cpp` 中的注释与单元测试）。
   - 本函数不修改 `movesLeft` 与 `comboRound`，由调用方在返回 `true` 后重置连锁、扣步数（界面的计时模式不扣步数）。
5. `bool isDeadlock(const GameState& g)`
   场上有彩虹直接返回 `false`；否则尝试每个格子与右邻、下邻交换，若存在能形成连线的交换则返回 `false`，全部失败返回 `true`。交换在棋盘副本上进行，不修改原状态。
6. `void reshuffle(GameState& g)`
   把颜色与特殊标记一起做 Fisher-Yates 洗牌，重复直到既无现成三连也不是死局。

### 关卡与道具

7. `bool loadLevels(const char* filename, Level levels[], int maxLevels)`
   逐行读取 `目标分 步数 种类数`，校验种类 3～7、步数和目标分为正；必须读满 `maxLevels` 行才返回 `true`。
8. `void loadDefaultLevels(Level levels[])`
   复制内置 `DEFAULT_LEVELS`。
9. `void startLevel(GameState& g, const Level levels[], int levelIdx)`
   重置分数、步数、道具（2 / 1 / 1 / 2）、连锁与特殊字段；逐格随机生成且避免三连，整盘完成后若不是非死局则重来，确保开局无现成三连且有有效交换。
10. `void useHammer(GameState& g, int r, int c)`
    次数 >0 且坐标合法时消耗一次破碎锤，单格 +10 分并置删，随后 `dropAndRefill` 并循环 `resolveMatches` 直到没有连锁。
11. `void useBomb(GameState& g, int r, int c)`
    消耗一次范围炸弹，把以目标格为中心的 3×3（裁剪越界）内非删除格各计 10 分并置删，随后下落、补充、连锁结算。
12. `void printBoard(const GameState& g)`
    控制台打印棋盘供调试 / 控制台版使用。

## 四、界面层如何配合核心

- `Window::act(int i)` 处理玩家点击的格子：
  - 普通模式：先记录交换动画快照，再调用 `trySwap`；有效则扣步（仅步数模式）、清零 `comboRound`，循环 `while (resolveMatches(g) > 0) dropAndRefill(g)`；无效则补一帧回弹动画并切换为无效音效。
  - 道具模式：调用 `useHammer` / `useBomb` / `reshuffle`；核心内部通过 `onDrop` 自动把每轮消除 / 下落的快照压入帧队列。
- 帧队列 `frames` 是 `QList<Frame>`，`Frame.kind`：0 交换、1 消除、2 下落、3 重排。`tick()` 根据 `duration()`（175ms / 270ms）推进 `shown`，队列为空时调用 `finish()`。
- `finish()` 先停止动画与秒表，再按 `score >= targetScore` 判定胜利；胜利会解锁下一关、记录排行榜并弹出昵称输入框；否则当步数或时间耗尽时显示失败。
- `save()` / `restore()` 只序列化 `GameState` 的持久字段（不含 `busy`、交换位置等临时信息），附加 SHA-256 校验。恢复时同时验证关卡配置、宝石范围、特殊宝石范围、非死局且无现成三连。
- 界面版 `main.cpp` 调用 `QDir::setCurrent(app.applicationDirPath())`，所以无论从哪里启动都从 `Prism.exe` 同目录读取 `levels.txt`。

## 五、目录与编码约定

```text
src/core/      纯 C++ 核心；不要在这里 include Qt
src/gui/       只放图形界面与入口
src/console/   只放控制台入口
resources/     levels.txt、resources.qrc、sounds/*.wav
docs/          说明与课程需求
tests/         不依赖 Qt 的核心测试
tools/         生成资源等辅助脚本
```

- 新增核心规则：在 `src/core/game.h` 声明、`game.cpp` 实现，并在 `tests/test_core.cpp` 补测试；不要在界面层复制规则。
- 新增音效：在 `SoundId` 增加编号，在 `resources/sounds/` 放同名资源并更新 `resources/resources.qrc` 和 `src/gui/ui.cpp` 的加载列表；同时更新 `tools/generate_sounds.py`（如需要生成的占位音）。
- 新增构建源文件时记得同时更新根目录 `Prism.pro` 的 `SOURCES` / `HEADERS` / `RESOURCES`。
- 源码与 Markdown 统一 UTF-8、LF；`build.cmd` 保持 ASCII 字符并使用 CRLF，避免不同代码页的 cmd 乱码。
- 不提交 `build/`、`*.exe`、`*.o`、`*.pro.user*`、`Makefile*` 等生成物，`.gitignore` 已覆盖。
- 提交前至少运行：
  - 核心测试（见根目录 README）；
  - `build.cmd` 的 Qt 图形版构建；
  - 控制台版的 `g++` 编译与一次 `q` 退出冒烟测试。
