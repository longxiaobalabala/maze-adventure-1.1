#include "maze_gen.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <random>
#include <utility>

const MazePreset kPresets[3] = {
    // 1.2.3：副标题改两行、去掉间隔号，文案换成更直观的路线 / 熔岩描述
    {"easy",   "简单", "多条通关路线\n较少的熔岩地块", "#10 / 20", 1010, 16, 16, 6},
    {"medium", "中等", "少量通关路线\n适量的熔岩地块", "#4 / 20",  2024, 8, 24, 12},
    {"hard",   "困难", "唯一通关路线\n很多很多的熔岩地块\n史莱姆来袭", "#17 / 20", 3317, 0, 32, 20},
};

namespace {
constexpr int N = 20;

// 与 JS Math.imul + mulberry32 等价
struct Mulberry32 {
    uint32_t a;
    explicit Mulberry32(uint32_t seed) : a(seed) {}
    double next() {
        a = a + 0x6D2B79F5u;
        uint32_t t = a;
        t = static_cast<uint32_t>(t * (1u | (t ^ (t >> 15))));
        t ^= t + static_cast<uint32_t>(t * (61u | (t ^ (t >> 7))));
        return static_cast<double>(t ^ (t >> 14)) / 4294967296.0;
    }
};

void shuffle(std::vector<std::pair<int, int>>& v, Mulberry32& rnd) {
    for (int i = static_cast<int>(v.size()) - 1; i > 0; --i) {
        const int j = static_cast<int>(rnd.next() * (i + 1));
        std::swap(v[i], v[j]);
    }
}

// 起点区域（避开熔岩）能否绕开熔岩到达终点
bool lavaOk(const std::vector<std::vector<int>>& cells, const MazePreset& /*cfg*/) {
    const int sr = 0, sc = 0, er = 18, ec = 18;
    std::vector<std::vector<char>> seen(N, std::vector<char>(N, 0));
    std::deque<std::pair<int, int>> q;
    q.push_back(std::make_pair(sr, sc));
    seen[sr][sc] = 1;
    const int dr[4] = {1, -1, 0, 0}, dc[4] = {0, 0, 1, -1};
    while (!q.empty()) {
        const auto f = q.front(); const int r=f.first, c=f.second; q.pop_front();
        if (r == er && c == ec) return true;
        for (int k = 0; k < 4; ++k) {
            const int nr = r + dr[k], nc = c + dc[k];
            if (nr < 0 || nc < 0 || nr >= N || nc >= N) continue;
            if (seen[nr][nc] || cells[nr][nc] == 1 || cells[nr][nc] == 3) continue;
            seen[nr][nc] = 1;
            q.push_back(std::make_pair(nr, nc));
        }
    }
    return false;
}
}  // namespace

Maze generateMaze(int diff) {
    const MazePreset& cfg = kPresets[diff];
    Mulberry32 rnd(cfg.seed);

    Maze m;
    m.rows = m.cols = N;
    m.sr = m.sc = 0;
    m.er = m.ec = 18;
    m.cell.assign(N, std::vector<int>(N, 1));

    std::vector<std::vector<char>> seen(N, std::vector<char>(N, 0));
    m.cell[0][0] = 0;
    seen[0][0] = 1;
    std::vector<std::pair<int, int>> stack{{0, 0}};
    while (!stack.empty()) {
        const auto top = stack.back(); const int cx=top.first, cy=top.second;
        std::vector<std::pair<int, int>> order{{2, 0}, {-2, 0}, {0, 2}, {0, -2}};
        shuffle(order, rnd);
        bool moved = false;
        for (const auto& d : order) {
            const int nx = cx + d.first, ny = cy + d.second;
            if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
            if (seen[ny][nx]) continue;
            m.cell[cy + d.second / 2][cx + d.first / 2] = 0;
            m.cell[ny][nx] = 0;
            seen[ny][nx] = 1;
            stack.push_back(std::make_pair(nx, ny));
            moved = true;
            break;
        }
        if (!moved) stack.pop_back();
    }

    // 打通部分环路，让通道变宽
    for (int i = 0; i < cfg.loop; ++i) {
        const int ax = 2 * static_cast<int>(rnd.next() * 10);
        const int ay = 2 * static_cast<int>(rnd.next() * 10);
        const bool horiz = rnd.next() < 0.5;
        const int bx = horiz ? ax + 2 : ax;
        const int by = horiz ? ay : ay + 2;
        if (bx >= N || by >= N) continue;
        m.cell[ay][ax] = 0;
        m.cell[by][bx] = 0;
        m.cell[(ay + by) / 2][(ax + bx) / 2] = 0;
    }

    m.cell[m.er][m.ec] = 0;

    std::vector<std::pair<int, int>> pool;
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            if (m.cell[y][x] != 0) continue;
            if (x + y < 4) continue;
            if (std::abs(x - m.ec) + std::abs(y - m.er) < 3) continue;
            pool.push_back(std::make_pair(x, y));
        }
    }
    shuffle(pool, rnd);

    int placedLava = 0;
    for (size_t i = 0; i < pool.size() && placedLava < cfg.lava; ++i) {
        const int lx = pool[i].first, ly = pool[i].second;
        if (m.cell[ly][lx] != 0) continue;
        m.cell[ly][lx] = 3;
        if (!lavaOk(m.cell, cfg)) { m.cell[ly][lx] = 0; continue; }
        ++placedLava;
    }
    int placedGrass = 0;
    for (size_t i = 0; i < pool.size() && placedGrass < cfg.grass; ++i) {
        const int gx = pool[i].first, gy = pool[i].second;
        if (m.cell[gy][gx] != 0) continue;
        m.cell[gy][gx] = 2;
        ++placedGrass;
    }

    m.cell[m.sr][m.sc] = -1;
    m.cell[m.er][m.ec] = -2;
    return m;
}

int bfsSteps(const Maze& m, int sr, int sc) {
    if (sr < 0 || sc < 0 || sr >= m.rows || sc >= m.cols) return 0;
    const int goal = m.er * m.cols + m.ec;
    std::vector<int> dist(m.rows * m.cols, -1);
    std::deque<int> q;
    q.push_back(sr * m.cols + sc);
    dist[sr * m.cols + sc] = 0;
    const int dr[4] = {1, -1, 0, 0}, dc[4] = {0, 0, 1, -1};
    while (!q.empty()) {
        const int cur = q.front(); q.pop_front();
        if (cur == goal) return dist[cur];
        const int r = cur / m.cols, c = cur % m.cols;
        for (int k = 0; k < 4; ++k) {
            const int nr = r + dr[k], nc = c + dc[k];
            if (nr < 0 || nc < 0 || nr >= m.rows || nc >= m.cols) continue;
            if (m.cell[nr][nc] == 1) continue;
            const int ni = nr * m.cols + nc;
            if (dist[ni] >= 0) continue;
            dist[ni] = dist[cur] + 1;
            q.push_back(ni);
        }
    }
    return 0;
}
