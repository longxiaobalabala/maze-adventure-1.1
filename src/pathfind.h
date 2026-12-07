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

// 1.3.1：带权 Dijkstra 到任意目标格——路径提示与史莱姆追踪共用同一套算法。
// 史莱姆每走一步都重新调用，从它当前位置实时重算到玩家所在格的最小代价路径。
PathResult shortestPathTo(const Maze& m, int sr, int sc, int tr, int tc);
