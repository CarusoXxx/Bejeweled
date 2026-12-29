# 棱光之旅 · Qt 图形版说明

## 一、开发环境

- 操作系统：Windows
- 编程语言：C++17
- 图形框架：Qt 6 Widgets
- 音频：Qt 6 Multimedia
- 已测试版本：Qt 6.11.2 + MinGW 13.1 64 位
- 开发工具：Qt Creator / VS Code

完整的构建命令见仓库根目录的 [README](../README.md)。

## 二、编译与运行

### 使用 build.cmd

确保 `qmake` 和配套的 `mingw32-make` 在 `PATH` 中；否则先设置 `QT_BIN`、`MINGW_BIN`：

```powershell
$env:QT_BIN = "D:\Qt\6.11.2\mingw_64\bin"
$env:MINGW_BIN = "D:\Qt\Tools\mingw1310_64\bin"
.\build.cmd run
```

脚本在 `build/` 中进行 shadow build，产物位于 `build\release\Prism.exe`；脚本还会把 `resources\levels.txt` 复制到可执行文件旁，再启动游戏。

### 使用 Qt Creator

1. 用 Qt Creator 打开根目录的 `Prism.pro`，选择 Qt 6 MinGW 开发套件（需要安装 Qt Multimedia）。
2. 构建并运行。
3. 把 `resources/levels.txt` 复制到生成的 `Prism.exe` 所在目录（找不到时使用内置默认关卡）。

> 图形版入口已经拆到 `src/gui/main.cpp`；`src/console/main.cpp` 是控制台版入口，两者各自有 `main()`，不要链接到同一个可执行文件。

## 三、代码结构

| 文件 | 功能 |
| --- | --- |
| `src/core/game.h` | 核心接口与数据结构：`Level`、`GameState`、特殊宝石 / 音效枚举、函数声明 |
| `src/core/game.cpp` | 核心实现：匹配、消除结算、特殊宝石、下落、道具、重排、关卡读取 |
| `src/gui/main.cpp` | 应用入口：创建 `QApplication`、切到可执行文件目录、显示 `Window` |
| `src/gui/ui.h` | `Window` 类声明：页面、状态、动画、存档与绘制函数 |
| `src/gui/ui.cpp` | 界面实现：主题、音频、鼠标 / 键盘、动画帧、关卡与排行榜、绘制 |
| `src/console/main.cpp` | 控制台测试入口，只依赖核心逻辑 |
| `resources/levels.txt` | 五关配置 |
| `resources/resources.qrc`、`resources/sounds/` | 内嵌的背景音乐与音效 |
| `tools/generate_sounds.py` | 生成占位 WAV 资源的脚本 |

核心逻辑不依赖 Qt；界面通过 `onDrop`、`onSound` 两个函数指针回调获知消除过程和音效事件。

## 四、界面与页面

窗口以固定的 1040×760 逻辑坐标绘制，再按窗口实际大小缩放。鼠标坐标由 `Window::logical()` 换算回逻辑坐标；窗口可自由缩放、最大化，主菜单或 `F11` 可切换全屏，`Esc` 退出全屏。

| 页面 | 说明 |
| --- | --- |
| `Home` | 主菜单：选择四套主题之一，进入关卡选择、读取进度、查看排行榜、音乐开关、全屏、退出 |
| `Levels` | 选择步数模式 / 计时模式，选择已解锁的关卡 |
| `Play` | 游戏进行中：棋盘、得分 / 目标进度、剩余步数或倒计时、四个道具按钮、暂停 |
| `Pause` | 继续游戏、保存进度（仅步数模式）、返回主菜单 |
| `Win` / `Loss` | 结算页面：下一关 / 重新挑战、查看排行榜或返回关卡选择 |
| `Ranks` | 每关独立的前 10 名排行榜，包含名次、玩家、得分、余步和完成时间 |

## 五、操作与动画

- 依次左击两颗相邻宝石进行交换；再次点击已选中的宝石可取消选择；右击清空当前选择和道具状态。
- 选择道具后点击棋盘格子使用；再次点击道具按钮可取消；随机重排按钮点击即生效。
- 每次有效交换、道具使用或重排都会产生一组 `Frame` 动画帧（交换、消除、下落、重排），由约 60 FPS 的定时器推进。
- 动画期间 `g.busy = true`，鼠标点击被忽略，防止重复操作；帧队列播放完毕后调用 `finish()` 判定胜负。
- 特殊宝石会在棋盘上叠加专属标记：线宝石为方向箭头，炸弹为带火花的黑色圆球，彩虹为渐变圆。
- 提示功能通过复制棋盘尝试交换来查找一对可行走法，并用高亮框标出两颗宝石，不消耗步数。

## 六、两种模式

- **步数模式**：有效交换扣 1 步，最后一步的连锁全部结算后判定胜负；可在暂停菜单存档。
- **计时模式**：每关限时 = 该关步数 × 5 秒，由 1 秒定时器 `clock` 倒计时。有效交换不扣步数，时间归零时若尚未达标则判负；计时模式不保存进度，暂停会停止倒计时。

## 七、音频

- `QMediaPlayer` + `QAudioOutput` 循环播放内嵌的 `qrc:/sounds/bgm.wav`。
- 7 个 `QSoundEffect` 分别对应普通消除、连锁、特殊宝石、彩虹、无效交换、道具、通关。
- 核心通过 `onSound(SoundId)` 触发消除类音效；界面在交换彩虹、无效交换、使用道具和通关时调用内部 `beep()`。
- 主菜单的「音乐：开 / 关」按钮切换静音状态，并写入 QSettings 的 `mute` 键。

## 八、数据保存

- 使用 `QSettings(QSettings::IniFormat, QSettings::UserScope, "PrismCourse", "Prism")`，配置文件名通常为 `PrismCourse/Prism.ini`。
- 保存项：主题（`theme`）、解锁进度（`open`）、静音（`mute`）、玩家昵称（`name`）、各关排行榜（`rank/<关卡下标>`）以及单槽存档（`slot`）。
- 存档字段依次为关卡、已解锁进度、得分、剩余步数、宝石种类数、四种道具数量、64 格棋盘颜色和 64 格特殊宝石标记；末尾附加 32 字节 SHA-256 校验值。
- 读取时会检查哈希、关卡配置一致性、数值范围和死局 / 三连状态；缺少特殊宝石字段的旧存档按普通宝石处理。

## 九、注意事项

- `build/` 为自动生成的编译目录，不提交到仓库。
- 修改关卡配置后需要重新复制 `levels.txt`，或重新运行构建脚本。
- 修改 `resources/sounds/` 下的音频后需要重新构建，让 Qt 资源重新嵌入可执行文件。
- 内嵌音频是整理时生成的占位素材（见 [音频资源说明](../README.md#音频资源说明)），可以直接用同名正式音频替换。
