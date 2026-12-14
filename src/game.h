#pragma once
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
            else break;
        }
        if(leny+1>=3||lenx+1>=3)return true;//该被消除
    }
    return false; //不该被消除
}


// 返回本轮消除的得分
int resolveMatches(GameState& g) {
    bool removed[ROWS][COLS] = {};
    int points = 0;
    // 横竖逐段扫描，交叉格仅计一次基础分
    for (int axis=0; axis<2; ++axis) {
        for (int line=0; line<8; ++line) {
            auto value = [&](int j){return axis ? g.board[j][line] : g.board[line][j];};
            for (int i=0, end; i<8; i=end) {
                end=i+1;
                while (end<8 && value(end)==value(i)) ++end;
                int n=end-i;
                if (n<3 || value(i)==SHOULD_DELETE) continue;
                points += n==4 ? 20 : n==5 ? 50 : n>=6 ? 80 : 0;
                for(int j=i;j<end;++j) removed[axis?j:line][axis?line:j]=true;
            }
        }
    }
    for(int r=0;r<ROWS;++r) for(int c=0;c<COLS;++c)
        if(removed[r][c]) { points+=10; g.board[r][c]=SHOULD_DELETE; }
    if(!points) return 0;
    ++g.comboRound;
    points *= g.comboRound>4 ? 4 : g.comboRound;
    g.score+=points;
    return points;
}

// GUI 可选监听，控制台不记录快照
static void (*onDrop)(const GameState&, bool) = nullptr;
void dropAndRefill(GameState& g) {
    if(onDrop) onDrop(g,false);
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
            if(i<length){
                g.board[i][k] = rand() % g.gemTypes;
            }else{
                g.board[i][k] = temp[len-1];
                len--;
            }
        } 
        
    }
    if(onDrop) onDrop(g,true);
}
bool trySwap(GameState& g, int r1, int c1, int r2, int c2) {
    if(r1<0 || r1>=ROWS || c1<0 || c1>=COLS ||
       r2<0 || r2>=ROWS || c2<0 || c2>=COLS ||
       std::abs(r1-r2)+std::abs(c1-c2)!=1) return false;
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
        if(levels[n].gemTypes<3 || levels[n].gemTypes>7 || levels[n].moves<=0 || levels[n].targetScore<=0) break;
        n++;
    }
    fclose(f);
    return n == maxLevels;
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
    g.comboRound=0; g.hammer--;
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
    g.comboRound=0; g.bomb--;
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
    do {
        for(int r=0;r<ROWS;++r) for(int c=0;c<COLS;++c){
            int &v=g.board[r][c];
            do { v=rand()%g.gemTypes; }
            while((r>=2 && v==g.board[r-1][c] && v==g.board[r-2][c]) ||
                  (c>=2 && v==g.board[r][c-1] && v==g.board[r][c-2]));
        }
    } while(isDeadlock(g));

}


