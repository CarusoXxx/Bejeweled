# 金币商城和专属道具——Java 初学者交接说明

这份代码基于最新上传的 GitHub main 分支（提交 12de5916...）。特殊宝石、音乐、四套主题、计时模式、原关卡、存档和排行榜都保留。新增功能按课程学习内容编写，核心逻辑不用 Qt、不用高级 C++ 模板，不定义复杂类层次。

## 1. 开发环境与运行

原项目 README 记录的 Windows 环境：
- IDE：Qt Creator（编辑、构建、调试）。
- Qt 6.11.2（Qt Widgets 和 Qt Multimedia 模块都要安装）。
- MinGW 13.1 64-bit（与 Qt 的 MinGW 套件匹配，提供 g++ 编译器）。
- C++17，qmake（项目配置由 Prism.pro 管理）。

如果组员已经配置好，可以直接用他们完全相同的 Qt 版本和 Desktop Kit，不需要另外安装 Java 或数据库。
若没有这些工具，使用 Qt 安装器选择 Qt 6 的 MinGW 64 位桌面套件、匹配的 MinGW 编译器、Qt Multimedia 模块及 Qt Creator；不要把 MSVC 与 MinGW 套件混用。

1. 解压项目到本地目录（建议全英文路径，如 D:\Prism）。
2. 启动 Qt Creator，File → Open File or Project，打开根目录的 Prism.pro。
3. 选择 Desktop Qt 6.x MinGW 64-bit Kit，点击 Configure Project。
4. 左下角绿色三角形 Run（或 Ctrl+R）构建并启动。
5. 找不到 levels.txt 时程序会使用内置关卡；如需自定义配置，把 resources/levels.txt 复制到 Prism.exe 所在目录。
6. 原 build.cmd 也可以运行：如果 Qt 与 MinGW 已配置到 PATH，在 PowerShell 打开项目目录，输入 .\build.cmd run。

## 2. 哪些文件是你负责的？

| 文件 | 内容 |
| --- | --- |
| src/core/shop.h | 定义商品、玩家长期数据、单局道具数据，声明函数 |
| src/core/shop.cpp | 你的主要代码：金币、购买、库存统计、撤销栈、四种专属道具 |
| src/gui/shop_ui.cpp | 你的商城界面和长期数据存储（Qt） |
| src/core/game.h / game.cpp | 只修改 trySwap 的参数和判断，让自由交换复用原特殊宝石算法 |
| src/gui/ui.h / ui.cpp | 接入商城按钮、道具、胜利奖励、存档和操作调度；修复原先每次动画结束就停掉倒计时的问题 |
| Prism.pro | 添加新增源/头文件，使 Qt 构建时编译它们 |
| tests/test_shop.cpp | 你的核心功能测试，与 Qt 独立 |
| tests/test_shop_gui.pro / .cpp | GUI 集成测试，需 Qt 开发环境 |

**阅读建议：先看 shop.h，然后只看 shop.cpp 的 8 个小节。** 不需要先读完整的 ui.cpp。core/game.cpp 里的匹配、掉落和特殊宝石算法主要是组员已有实现。

## 3. Java 和 C++ 的对应关系

| C++ 写法 | Java 中可以怎样理解 |
| --- | --- |
| struct Product | 类似只有字段的简单 class Product |
| Product products[7] | 类似长度为7的 Product[] 顺序表 |
| int bought[7] = {} | 类似 new int[7]，初始全为 0 |
| bool / true / false | 类似 boolean / true / false |
| PlayerData &player | 引用原变量，修改 player 会影响调用者，不是复制一份 |
| const GameState &g | 引用原变量，但此函数不能直接修改它 |
| GameState before = g | C++ 结构体值复制，两个内嵌二维数组也会复制；Java 的对象赋值通常只复制引用，需要手动深复制 |
| std::stack<GameState> | 类似 Java Stack<GameState> |
| history.push(before) | Java stack.push(before)，入栈 |
| history.top() | Java stack.peek()，查看栈顶 |
| history.pop() | 出栈。C++ pop 不会返回元素，所以先 top 再 pop |
| history.empty() | Java stack.isEmpty() |

这里没有要求你掌握指针管理、new/delete、复杂继承、迭代器或智能指针。Qt 部分使用原项目已有的类和函数。

## 4. 逐个讲功能

### 金币及商城
PlayerData 中 coins 表示金币，bought[id] 表示购买的第 id 种道具数量。
products[7] 是商品顺序表。findProduct 逐个遍历查找编号；buyItem 判断余额，足够就扣钱并增加库存：

```cpp
if (player.coins < price) return false;
player.coins -= price;
player.bought[id]++;
```

实际函数还判断商品是否合法以及库存上限。通关每 100 分奖励 1 金币，向下取整；每关首次领取额外 20 金币。初始金币为 0。首次通关标记从安装新版商城开始记录。

### 道具数量
GameState 里的 hammer / bomb / reshuffleItem 是本局免费额度；PlayerData 的 bought[] 是跨关卡库存。
显示数量 = 免费数量 + 已购数量。
每局免费锤2、炸弹1、重排1。优先扣免费。原来的锤和炸弹函数自己会扣一次免费数量，因此仅在免费为0且有购买库存时，先扣1个购买库存，再临时给原函数1个道具；原函数执行后该临时额度归零。重排由本模块直接完成扣除。
新游戏只重置 GameState 和 ItemState，不重置 PlayerData。

### 步数增加
```cpp
g.movesLeft += 5;
player.bought[ITEM_STEPS]--;
items.used[ITEM_STEPS] = true;
```
检查有库存且本局未使用过。只用于步数模式；计时模式按钮禁用，不擅自改成加时间。

### 撤销（答辩重点）
普通有效交换前复制 GameState，并把副本压入栈。使用撤销时恢复栈顶：
```cpp
GameState before = g;
items.history.push(before);
// 使用撤销道具时：
g = items.history.top();
items.history.pop();
```
实际代码在确认交换有效后才压栈，恢复时保留已用提示、免费道具库存；购买库存、金币、专属道具使用标记本来就在其他结构体中，不会被回滚。两个二维数组 board 和 special 一起复制，特殊宝石也会恢复。每局只能撤销一次；保存时只记录栈顶。使用其他改变棋盘/步数的道具会清空栈，不能跨道具撤销。计时模式下不恢复已流逝时间，原 rand() 随机数序列也不回滚。

### 自由交换
在普通交换函数 trySwap 增加 bool freeSwap = false，当它为 true 时放宽相邻和匹配限制。调用原算法交换颜色和特殊宝石类型，正常触发彩虹和后续连锁，不扣步数。点击同一格或颜色及类型都完全相同且不是彩虹的两格时没有有效变化，不扣库存；若特殊标记不同，即使同色也允许交换。

### 宝石变色
商城价格30金币，每局最多使用一次。点击道具栏“宝石变色”，选一颗普通宝石，再从右侧选择本关的一种不同颜色。右键或者点击“取消变色”取消，不扣库存。不能选择特殊宝石，也不能选择相同颜色。

核心函数 recolorGem 位于 shop.cpp 第9节。判断合法性后，只需要修改二维数组的一项：

```cpp
g.board[r][c] = newColor;
player.bought[ITEM_COLOR]--;
items.used[ITEM_COLOR] = true;
```

随后调用原有 resolveMatches 和 dropAndRefill，处理消除、计分、特殊宝石生成和连锁；没有形成匹配也可以成功变色，不额外消耗步数。成功变色后清除旧撤销栈，防止撤销跨过道具操作。
界面用 tool == 7 表示宝石变色，action(300+颜色编号) 确认；数组下标0～6依次为红、橙、黄、绿、蓝、紫、白。只有本关允许的颜色才能选择。
旧版本的商城存档（6种道具）可继续读取，变色库存默认为0、当局变色使用标记默认为未用。新存档采用扩展版本标记，旧程序无法读取新商城存档。金币和已有库存使用原设置键，不会因为升级而重置。

## 5. 数据结构答辩

| 课程章节 | 实现 | 复杂度 |
| --- | --- | --- |
| 线性表 | 固定商品数组 products | 顺序遍历 O(n) |
| 查找 | findProduct 按商品编号顺序查找 | O(n) |
| 数组 | bought 用道具编号做下标 | 访问、修改 O(1) |
| 栈 | history 保存有效交换前的 GameState | 栈顶、出栈的容器操作 O(1)，棋盘复制另计 |
| 二维数组 | 自由交换、变色、撤销中的 board 和 special | 两格交换或单格变色 O(1)，全盘复制/恢复 O(R×C) |

历史栈中 k 个状态的棋盘存储空间 O(k×R×C)。自由交换后的消除与连锁是独立算法，不要说整个操作都为 O(1)。金币运算、加步数只是普通算术，不单独算数据结构知识点。栈的后进先出符合撤销最近一次操作的需求；若严格只保存一个快照也可实现撤销，采用栈是为了表达历史操作顺序以及便于将来拓展多步撤销。

## 6. 商城定价与存档

| 道具 | 价格 |
| --- | ---: |
| 破碎锤 | 20 |
| 范围炸弹 | 50 |
| 随机重排 | 30 |
| 步数增加 | 60 |
| 撤销操作 | 100 |
| 自由交换 | 40 |
| 宝石变色 | 30 |

价格及奖励是初始建议值，可在 shop.cpp 修改。每种专属道具每局限一次。商城可从主菜单、暂停菜单、游戏右上角打开。计时模式在商城期间暂停倒计时，与原暂停功能保持一致。
长期金币和购买库存使用 QSettings 的 shop/ 路径，和原关卡存档 slot 分开。每次购买、用道具、通关均保存。旧存档可以读，新增存档还保存专属道具使用记录和撤销栈顶。仍然仅允许步数模式手动存档。读档不重新免费发放道具。
为防止反复读旧档重复领取同一笔通关奖励，继续存档后的首次实际操作会清除该旧检查点；之后可再次暂停保存。如果仅浏览商城或菜单、没有实际关卡操作，则保存的棋盘检查点仍在。金币库存不被单局读档覆盖。

## 7. 测试与演示

在项目根目录（已装 g++）运行：
```powershell
g++ -std=c++17 -I src/core src/core/game.cpp src/core/shop.cpp tests/test_shop.cpp -o test_shop.exe
.\test_shop.exe
```
终端显示 shop tests passed 说明核心测试完成。
原版核心测试：
```powershell
g++ -std=c++17 -I src/core src/core/game.cpp tests/test_core.cpp -o test_core.exe
.\test_core.exe resources/levels.txt
```

答辩前手动测试图形版：
1. 通关后查看奖励与余额，再打开商城。
2. 买锤后在本局连续用三次：前两次扣本局免费额度，第三次扣购买库存。
3. 购买步数增加并使用，确认加 5 步、库存减 1、重复使用按钮不可点。
4. 普通交换后使用撤销，当次获得的分数、普通和特殊宝石、步数恢复。
5. 自由交换两格相隔较远的宝石；不产生三连也可以成功；彩虹交换后能正常引爆。
6. 暂停保存再读取，已用专属标志保留，读档不重新赠送基础道具。
7. 关闭软件再进入，金币与购买库存仍在。计时模式的步数增加按钮禁用，倒计时正常。
8. 购买宝石变色，点击普通宝石并选不同颜色，测试不扣步、扣库存、连锁及限次；再测试取消、同色、特殊宝石选择和旧档读档。

验证结果：在当前开发环境中，原核心 594 项检查无失败，商城及新增变色测试通过，原控制台编译并退出正常。当前环境没有 Qt SDK 开发头文件与有效的 qmake，图形界面和 Qt 集成测试尚未实际构建运行；请在你们已有的 Qt 套件中验证。不要直接覆盖远端代码，先使用单独分支测试并让组员评审。
