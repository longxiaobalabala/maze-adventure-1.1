#pragma once

#include <raylib.h>

#include <vector>

#include "maze.h"

// 结束消散动画参数
constexpr float DISSOLVE_DUR = 2.0f;    // 总时长（秒）
constexpr float FADE_DUR     = 0.6f;    // 单个碎片的飘散时长
constexpr int   PIECE        = 16;      // 碎片边长（像素）

// 开场聚合动画参数（与消散互为逆过程）
constexpr float AGGREGATE_DUR  = 2.0f;
constexpr float AGGREGATE_FADE = 0.6f;

struct Particle {
    float bx, by;    // 初始像素位置
    float vx, vy;    // 漂移速度
    float delay;     // 开始飘散的时刻（自上而下）
    Color color;
    bool  bit;       // 是否为 0/1 数据位碎片
    int   digit;
};

struct AssembleParticle {
    float tx, ty;    // 目标位置
    float sx, sy;    // 起始位置
    float rot;       // 初始旋转角（弧度）
    float delay;     // 开始收拢的时刻
    Color color;
    bool  bit;
    int   digit;
};

std::vector<Particle> buildParticles(const Maze& m);
std::vector<AssembleParticle> buildAssembleParticles(const Maze& m);
void drawDisperseParticles(const std::vector<Particle>& ps, float t);
void drawAssembleParticles(const std::vector<AssembleParticle>& ps, float t);
