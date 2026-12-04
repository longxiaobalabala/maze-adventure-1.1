#pragma once

#include <string>
#include <vector>

// 迷宫数据：格子里存原始编号（-2 终点 / -1 起点 / 0 地面 / 1 墙 / 2 草地 / 3 熔岩）
struct Maze {
    int rows = 0, cols = 0;
    int sr = 0, sc = 0;   // 起点
    int er = 0, ec = 0;   // 终点
    std::vector<std::vector<int>> cell;
};

// 依次尝试 res/、../res/、../../res/ 和当前目录，返回找到的路径
std::string locate(const std::string& name);

Maze fallbackMaze();                              // 读图失败时的兜底迷宫
bool loadMaze(const std::string& path, Maze& m);  // 从文本文件加载迷宫

bool walkable(const Maze& m, int r, int c);
int  tileCost(int v);
int  stepCost(const Maze& m, int fr, int fc, int tr, int tc);
bool stepOnGrass(const Maze& m, int fr, int fc, int tr, int tc);
float stepDuration(const Maze& m, int fr, int fc, int tr, int tc);

// 三档难度
enum { DIFF_COUNT = 3 };
extern const char* const kDiffKey[DIFF_COUNT];
extern const char* const kDiffEn[DIFF_COUNT];
extern const char* const kDiffHint[DIFF_COUNT];

std::string mapPath(int diff, int n);   // maps/<难度>_<编号>.txt
