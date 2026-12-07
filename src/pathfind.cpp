#include "pathfind.h"

#include <algorithm>
#include <functional>
#include <limits>
#include <queue>

PathResult shortestPath(const Maze& m, int sr, int sc) {
    return shortestPathTo(m, sr, sc, m.er, m.ec);
}

// 1.3.1：通用 Dijkstra——终点由参数指定（迷宫终点或玩家格），其余逻辑与
// 原 shortestPath 完全相同；权重沿用 stepCost（普通 1 / 草丛 3 / 熔岩 1000）。
PathResult shortestPathTo(const Maze& m, int sr, int sc, int tr, int tc) {
    PathResult result;
    if (sr < 0 || sc < 0 || tr < 0 || tc < 0 ||
        sr >= m.rows || sc >= m.cols || tr >= m.rows || tc >= m.cols) return result;

    const int total = m.rows * m.cols;
    const long long INF = std::numeric_limits<long long>::max() / 4;

    std::vector<long long> dist(total, INF);
    std::vector<int> pre(total, -2);   // -2 未访问，-1 起点

    auto id = [&](int r, int c) { return r * m.cols + c; };
    const int src = id(sr, sc);
    const int goal = id(tr, tc);

    using Node = std::pair<long long, int>;   // (距离, 格子编号)
    std::priority_queue<Node, std::vector<Node>, std::greater<Node>> pq;

    dist[src] = 0;
    pre[src] = -1;
    pq.push({0, src});

    const int dr[4] = {1, -1, 0, 0};
    const int dc[4] = {0, 0, 1, -1};

    while (!pq.empty()) {
        const auto top = pq.top();
        const long long d = top.first;
        const int cur = top.second;
        pq.pop();
        if (d != dist[cur]) continue;   // 跳过过期队列项
        if (cur == goal) break;

        const int r = cur / m.cols, c = cur % m.cols;
        for (int k = 0; k < 4; ++k) {
            const int nr = r + dr[k], nc = c + dc[k];
            if (!walkable(m, nr, nc)) continue;

            const int ni = id(nr, nc);
            const long long nd = d + stepCost(m, r, c, nr, nc);
            if (nd < dist[ni]) {
                dist[ni] = nd;
                pre[ni] = cur;
                pq.push({nd, ni});
            }
        }
    }

    if (pre[goal] == -2) return result;   // 没有通路

    for (int cur = goal; cur != -1; cur = pre[cur])
        result.cells.emplace_back(cur / m.cols, cur % m.cols);
    std::reverse(result.cells.begin(), result.cells.end());
    result.cost = dist[goal];
    return result;
}
