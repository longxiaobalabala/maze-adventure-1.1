#include "maze.h"

#include <algorithm>
#include <fstream>

#include "config.h"

const char* const kDiffKey[DIFF_COUNT] = {"easy", "medium", "hard"};
const char* const kDiffEn[DIFF_COUNT]  = {"EASY", "MEDIUM", "HARD"};
const char* const kDiffHint[DIFF_COUNT] = {
    "OPEN MAZE  -  SHORT PATH  -  FEW HAZARDS",
    "BALANCED   -  SOME GRASS / LAVA",
    "DEAD ENDS  -  LONG PATH  -  MOST HAZARDS",
};

namespace {

bool fileOk(const std::string& p) {
    std::ifstream f(p);
    return f.good();
}

}  // namespace

std::string locate(const std::string& name) {
    static const char* dirs[] = {"res/", "../res/", "../../res/", ""};
    for (const char* d : dirs) {
        std::string p = std::string(d) + name;
        if (fileOk(p)) return p;
    }
    return "";
}

Maze fallbackMaze() {
    Maze m;
    m.rows = m.cols = 8;
    m.cell.assign(8, std::vector<int>(8, 0));
    for (int i = 0; i < 8; ++i) {
        m.cell[0][i] = m.cell[7][i] = 1;
        m.cell[i][0] = m.cell[i][7] = 1;
    }
    m.sr = m.sc = 1;
    m.er = m.ec = 6;
    m.cell[1][1] = -1;
    m.cell[6][6] = -2;
    return m;
}

bool loadMaze(const std::string& path, Maze& m) {
    std::ifstream in(path);
    if (!in) return false;

    int r = 0, c = 0;
    if (!(in >> r >> c)) return false;
    if (r < 2 || c < 2 || r > 200 || c > 200) return false;

    m.rows = r;
    m.cols = c;
    m.cell.assign(r, std::vector<int>(c, 1));

    bool hasStart = false, hasEnd = false;
    for (int i = 0; i < r; ++i) {
        for (int j = 0; j < c; ++j) {
            int v = 1;
            if (!(in >> v)) return false;
            m.cell[i][j] = v;
            if (v == -1) { m.sr = i; m.sc = j; hasStart = true; }
            if (v == -2) { m.er = i; m.ec = j; hasEnd = true; }
        }
    }
    return hasStart && hasEnd;
}

std::string mapPath(int diff, int n) {
    return std::string("maps/") + kDiffKey[diff] + "_" + std::to_string(n) + ".txt";
}

bool walkable(const Maze& m, int r, int c) {
    return r >= 0 && r < m.rows && c >= 0 && c < m.cols && m.cell[r][c] != 1;
}

int tileCost(int v) {
    if (v == 2) return COST_GRASS;
    if (v == 3) return COST_LAVA;
    return COST_PLAIN;
}

// 一步的起点或终点涉及某类地块时，取两者中较高的成本
int stepCost(const Maze& m, int fr, int fc, int tr, int tc) {
    return std::max(tileCost(m.cell[fr][fc]), tileCost(m.cell[tr][tc]));
}

bool stepOnGrass(const Maze& m, int fr, int fc, int tr, int tc) {
    return m.cell[fr][fc] == 2 || m.cell[tr][tc] == 2;
}

float stepDuration(const Maze& m, int fr, int fc, int tr, int tc) {
    return stepOnGrass(m, fr, fc, tr, tc) ? MOVE_GRASS : MOVE_PLAIN;
}
