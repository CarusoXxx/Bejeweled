# 棱光之旅 · Qt 图形版
用 VS Code 打开项目根目录，按 Ctrl+Shift+B，或在根目录终端执行 .\build.cmd run。
脚本使用本机 Qt 6.11.2 与 MinGW 13.1。换电脑时调整 build.cmd 的 PATH，或在 Qt Creator 打开 Prism.pro，复制 src/levels.txt 到程序旁。
图形入口为 src/ui.cpp，控制台入口为 src/main.cpp。两者独立编译，各自包含 src/game.h。不要同时链接两份入口。
主菜单点击主题卡片后选择关卡。依次左击两颗相邻宝石，右击取消选择。暂停后可以手动保存，保存会覆盖旧进度。回主菜单后读取。
主题、解锁、单槽存档和每关前十名保存在 Qt 用户配置 PrismCourse/Prism.ini。通关时空昵称使用“玩家”。
当前没有音乐和音效。替换关卡配置后重新构建。配置应为五行正整数，宝石种类限 3 到 7。
