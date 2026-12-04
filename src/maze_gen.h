#pragma once

#include <vector>

#include "maze.h"

struct MazePreset {
    const char* key;      // easy / medium / hard
    const char* label;    // 中文标题
    const char* sub;      // 副标题
    const char* tag;      // 地图编号展示，如 "#10 / 20"
    unsigned int seed;
    int loop;
    int grass;
    int lava;
};

extern const MazePreset kPresets[3];

// 按难度生成 20x20 迷宫（与 HTML 原型 mulberry32 同种子，结果一致）
Maze generateMaze(int diff);

// 从当前位置到终点的 BFS 步数（无权重，用于进度条与最优步数展示）
int bfsSteps(const Maze& m, int sr, int sc);
