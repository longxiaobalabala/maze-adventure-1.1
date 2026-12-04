#pragma once

#include <utility>
#include <vector>

#include "maze.h"

struct PathResult {
    std::vector<std::pair<int, int>> cells;   // 从起点到终点的格子序列
    long long cost = 0;                       // 总行走成本
};

// 带权 Dijkstra：返回从 (sr,sc) 到迷宫终点的最短路径
PathResult shortestPath(const Maze& m, int sr, int sc);
