// ============================================================
//  这里是游戏主要代码，无论你是谁都请先读完ReadMe再回来决定你要干嘛
//  ReadMe里面有需求文档以及我一些我懒得一个个写的注释和新的需求
//  ============================================================

#include <iostream>
#include <cstdlib>
#include <ctime>
#include <cstdio>
#include <vector>

// ---------- 常量 ----------
const int ROWS = 8;
const int COLS = 8;

// 宝石类型用数字表示：0红 1橙 2黄 3绿 4蓝 5紫 6白
const int MAX_GEM_TYPES = 7;
const int SHOULD_DELETE = -1;
// ---------- 关卡配置（对应需求文档） ----------
struct Level {
    int targetScore;   // 目标分
    int moves;         // 步数限制
    int gemTypes;      // 本关宝石种类数
};

// 5 个关卡：目标分 / 步数 / 种类
const Level LEVELS[5] = {
    { 800, 30, 5 },
    { 1200, 28, 5 },
    { 1500, 25, 6 },
    { 1800, 25, 6 },
    { 2000, 22, 7 }
};

// ---------- 游戏状态（所有会变化的状态都打包在这里，要添加也往这里加） ----------
struct GameState {
    int  board[ROWS][COLS];   // 棋盘，存宝石编号
    int  score;               // 当前分数
    int  movesLeft;           // 剩余步数
    int  level;               // 当前关卡（0~4）
    int  comboRound;          // 当前连锁轮次（1 起算）
    int  gemTypes;            // 本关宝石种类数

    // 道具数量
    int  hammer;             // 破碎锤
    int  bomb;               // 范围炸弹
    int  reshuffleItem;      // 随机重排
    int  hint;               // 提示次数

    bool busy;               // 是否正在消除/下落（为 true 时禁止玩家操作）
};


// 用随机数字填满棋盘
void initBoardRandom(GameState& g) {
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            g.board[r][c] = rand() % g.gemTypes;
        }
    }
}
//测试打印棋盘，查看是否随机初始化成功，就是个测试的函数
void printBoard(const GameState& g) {
    std::cout << "  ";
    for (int c = 0; c < COLS; c++) std::cout << c << " ";
    std::cout << "\n";
    for (int r = 0; r < ROWS; r++) {
        std::cout << r << " ";
        for (int c = 0; c < COLS; c++) {
            std::cout << g.board[r][c] << " ";
        }
        std::cout << "\n";
    }
    std::cout << "------------------------------\n";
}

const int dir[4][2] = { {0, 1}, {0, -1}, {1, 0}, {-1, 0} };
bool isMatched(const GameState& g, int r, int c) {
    int kind = g.board[r][c];
    int leny = 0;
    int lenx = 0;
    for(int i = 0;i<4;i++){
        int nowy = r;
        int nowx = c;
        for(int k = 0;k<2;k++){
            nowy+=dir[i][0];
            nowx+=dir[i][1];
            if(nowy>=8||nowy<0||nowx>=8||nowx<0)continue;
            if(g.board[nowy][nowx]==kind&&i<2)leny++;
            else if(g.board[nowy][nowx]==kind)lenx++;
            else continue;
        }
        if(leny+1>=3||lenx+1>=3)return true;//该被消除
    }
    return false; //不该被消除
}


// 返回本轮消除的得分
int resolveMatches(GameState& g) {
    int markx[ROWS][COLS] = {0};
    int marky[ROWS][COLS] = {0};
    int erase = 0;
    for(int i = 0;i<ROWS;i++){
        for(int j = 0;j<COLS;j++){
            if(isMatched(g,i,j)){
                if(j>0)markx[i][j] = markx[i][j-1]+1 > 0 ? markx[i][j-1]+1 : 1;
                else markx[i][j] = 1;
                if(i>0)marky[i][j] = marky[i-1][j]+1 > 0 ? marky[i-1][j]+1 : 1;
                else marky[i][j] = 1;
                erase++;
            }
        }
    }
    if(erase==0)return 0;
    
    bool justCombo = false;
    int time = g.comboRound+1;
    for(int i = 0;i<ROWS;i++){
        for(int j = 0;j<COLS;j++){
            if(markx[i][j]>=3&&(j+1>=8||markx[i][j+1]<markx[i][j])){
                if(markx[i][j]<=3){
                    g.score+=30*time;
                }else if(markx[i][j]<=4){
                    g.score+=60*time;
                }else if(markx[i][j]<=5){
                    g.score+=100*time;
                }else{
                    g.score+=(markx[i][j]*10+80)*time;
                }
                    justCombo = true;
            }
            if(marky[i][j]>=3&&(i+1>=8||marky[i+1][j]<marky[i][j])){
                if(marky[i][j]<=3){
                    g.score+=30*time;      
                }else if(marky[i][j]<=4){
                    g.score+=60*time;
                }else if(marky[i][j]<=5){
                    g.score+=100*time;
                }else{
                    g.score+=(marky[i][j]*10+80)*time;
                }
                    if(justCombo){
                        g.score-=10;
                    }else justCombo = true;
            }
        }
}
    if(justCombo){
        g.comboRound++;
    }
    justCombo = false;
    for(int i = 0;i<ROWS;i++){
        for(int j = 0;j<COLS;j++){
            if(markx[i][j]!=0||marky[i][j]!=0){
                g.board[i][j] = SHOULD_DELETE;
            }
        }
    }
       return g.score;
}
void dropAndRefill(GameState& g) {
    for(int k = 0;k<COLS;k++){
        int len = 0;
        int temp[8]={0};
        for(int i = ROWS-1;i>=0;i--){
            if(g.board[i][k]!=-1){
                temp[len]=g.board[i][k];
                len++;
            }
        }
        int length = 8-len;
        for(int i = 0;i<8;i++){
            if(i>=length){
                g.board[i][k] = rand() % g.gemTypes;
            }else{
                g.board[i][k] = temp[len-1];
                len--;
            }
        } 
        
    }
}
bool trySwap(GameState& g, int r1, int c1, int r2, int c2) {
    if(r1==r2&&c1==c2)return false;
    if(r1!=r2&&r1!=r2-1&&r1!=r2+1&&c1!=c2&&c1!=c2-1&&c1!=c2+1)return false;
    int temp1 = g.board[r1][c1];
    int temp2 = g.board[r2][c2];
    g.board[r1][c1] = temp2;
    g.board[r2][c2] = temp1;
    
    if(isMatched(g,r1,c1)||isMatched(g,r2,c2)){
        return true;
    }else{
        g.board[r1][c1] = temp1;
        g.board[r2][c2] = temp2;
    }
    return false;
}

bool isDeadlock(GameState& g) {
    for(int i = 0;i<ROWS;i++){
        for(int j = 0;j<COLS;j++){
            int pos[2][2]={{i,j},{i,j}};
            pos[0][0]++;
            pos[1][1]++;
        for(int k = 0; k < 2; k++){
            if(pos[k][0] < 0 || pos[k][0] >= ROWS || pos[k][1] < 0 || pos[k][1] >= COLS)continue;
            int temp1 = g.board[i][j];
            int temp2 = g.board[pos[k][0]][pos[k][1]];
            g.board[i][j] = temp2;
            g.board[pos[k][0]][pos[k][1]] = temp1;
            if(isMatched(g,i,j) || isMatched(g,pos[k][0],pos[k][1])){
                g.board[i][j] = temp1;
                g.board[pos[k][0]][pos[k][1]] = temp2;
                return false;
            }
    
            g.board[i][j] = temp1;
            g.board[pos[k][0]][pos[k][1]] = temp2;
        }
    }
}
    return true;
}
void reshuffle(GameState& g) {
    while(1){
        int temp[64]={0};
    for(int i = 0;i<ROWS;i++){
        for(int j = 0;j<COLS;j++){
            temp[i*COLS+j] = g.board[i][j];
        }
    }
    for(int i = 63; i > 0; i--){
    int r = rand() % (i+1);
    int t = temp[i];
    temp[i] = temp[r];
    temp[r] = t;
    }
    for(int i = 0;i<ROWS;i++){
        for(int j = 0;j<COLS;j++){
            g.board[i][j] = temp[i*COLS+j];
        }
    }
    bool hasMatch = false;
        for(int i=0;i<ROWS && !hasMatch;i++){
        for(int j=0;j<COLS;j++){
                if(isMatched(g,i,j)){ 
                    hasMatch = true; break;
                }
    }
}
        if(!hasMatch && !isDeadlock(g)) break;

}
}


//从文件读关卡配置，失败则回退硬编码默认值
bool loadLevels(const char* filename, Level levels[], int maxLevels) {
    FILE* f = fopen(filename, "r");
    if (!f) return false;
    int n = 0;
    while (n < maxLevels &&
           fscanf(f, "%d %d %d",
                  &levels[n].targetScore,
                  &levels[n].moves,
                  &levels[n].gemTypes) == 3) {
        n++;
    }
    fclose(f);
    return n > 0;
}

// 硬编码默认关卡（文件丢失时回退用）
void loadDefaultLevels(Level levels[]) {
    levels[0] = { 800, 30, 5 };
    levels[1] = { 1200, 28, 5 };
    levels[2] = { 1500, 25, 6 };
    levels[3] = { 1800, 25, 6 };
    levels[4] = { 2000, 22, 7 };
}

// 破碎锤 —— 消除一格，每颗10分
void useHammer(GameState& g, int r, int c) {
    if (g.hammer <= 0) return;
    if (r < 0 || r >= ROWS || c < 0 || c >= COLS) return;
    g.hammer--;
    g.score += 10;
    g.board[r][c] = SHOULD_DELETE;
    // 消掉这一颗后下落+补新+连锁
    dropAndRefill(g);
    while (resolveMatches(g) > 0) {
        dropAndRefill(g);
    }
}

// 范围炸弹 —— 以(r,c)为中心清3x3，每颗10分
void useBomb(GameState& g, int r, int c) {
    if (g.bomb <= 0) return;
    if (r < 0 || r >= ROWS || c < 0 || c >= COLS) return;
    g.bomb--;
    for (int dr = -1; dr <= 1; dr++) {
        for (int dc = -1; dc <= 1; dc++) {
            int nr = r + dr;
            int nc = c + dc;
            if (nr < 0 || nr >= ROWS || nc < 0 || nc >= COLS) continue;
            if (g.board[nr][nc] != SHOULD_DELETE) {
                g.board[nr][nc] = SHOULD_DELETE;
                g.score += 10;
            }
        }
    }
    dropAndRefill(g);
    while (resolveMatches(g) > 0) {
        dropAndRefill(g);
    }
}
// 开始一个新关卡，重置棋盘、分数、步数、道具
void startLevel(GameState& g, const Level levels[], int levelIdx) {
    g.level = levelIdx;
    g.gemTypes = levels[levelIdx].gemTypes;
    g.score = 0;
    g.movesLeft = levels[levelIdx].moves;
    g.comboRound = 0;
    g.busy = false;
    g.hammer = 2; g.bomb = 1; g.reshuffleItem = 1; g.hint = 2;
    initBoardRandom(g);
    while (isDeadlock(g)) {
        reshuffle(g);
    }
}

int main() {
    srand((unsigned)time(NULL));

    //读关卡配置文件
    Level levels[5];
    if (!loadLevels("levels.txt", levels, 5)) {
        loadDefaultLevels(levels);
        std::cout << "[提示] levels.txt 读取失败，使用内置默认关卡\n";
    }

    GameState g;
    startLevel(g, levels, 0);

    std::cout << "=== 宝石迷阵 ===\n";
    std::cout << "操作格式： 行1 列1 行2 列2（交换） | h 行 列（破碎锤） | b 行 列（炸弹）\n\n";

    bool gameOver = false;
    while (!gameOver) {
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

        if (cmd == 'h') {
            int r, c; std::cin >> r >> c;
            useHammer(g, r, c);
        } else if (cmd == 'b') {
            int r, c; std::cin >> r >> c;
            useBomb(g, r, c);
        } else if (cmd == 'q') {
            break;
        } else {
            std::cin.putback(cmd);
            int r1, c1, r2, c2;
            std::cin >> r1 >> c1 >> r2 >> c2;

            if (!trySwap(g, r1, c1, r2, c2)) {
                std::cout << "[无效交换] 该交换无法产生消除\n";
                continue;
            }
            g.movesLeft--;
            g.comboRound = 0;
        }
        g.busy = true;
        while (resolveMatches(g) > 0) {
            dropAndRefill(g);
        }
        g.busy = false;
        if (isDeadlock(g)) {
            std::cout << "[死局] 自动重排棋盘\n";
            reshuffle(g);
        }

        if (g.score >= levels[g.level].targetScore) {
            std::cout << "\n★ 通关！当前分数 " << g.score << " / 目标 "
                      << levels[g.level].targetScore << "\n";
            if (g.level + 1 >= 5) {
                std::cout << "☆☆ 全部通关！恭喜！☆☆\n";
                gameOver = true;
            } else {
                std::cout << "进入下一关...\n\n";
                startLevel(g, levels, g.level + 1);
            }
        } else if (g.movesLeft <= 0) {
            std::cout << "\n✗ 步数耗尽，挑战失败！分数 " << g.score
                      << " / 目标 " << levels[g.level].targetScore << "\n";
            gameOver = true;
        }
    }

    std::cout << "\n游戏结束。最终分数: " << g.score << "\n";
    return 0;
}
