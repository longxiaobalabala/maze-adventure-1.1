#include "particles.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "config.h"

namespace {

// 确定性哈希：同样的输入永远得到同样的碎片参数
double hash01(int i, int salt) {
    uint32_t h = static_cast<uint32_t>(i + 1) * 374761393u
               ^ static_cast<uint32_t>(salt) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<double>(h) / 4294967296.0;
}

// 碎片颜色取对应地块的主色
Color tileParticleColor(int v) {
    switch (v) {
        case 1:  return Color{60, 64, 76, 255};
        case 2:  return Color{80, 160, 80, 255};
        case 3:  return Color{210, 90, 60, 255};
        case -1: return Color{90, 170, 240, 255};
        case -2: return Color{240, 200, 90, 255};
        default: return Color{110, 130, 160, 255};
    }
}

Color lerpColor(Color a, Color b, float f) {
    auto mix = [f](unsigned char x, unsigned char y) {
        return static_cast<unsigned char>(x + (static_cast<int>(y) - x) * f);
    };
    return Color{mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), 255};
}

// 以 (cx,cy) 为中心、半边长 cs 画一个旋转矩形
void drawRotQuad(float cx, float cy, float cs, float rot, Color c) {
    const Rectangle rec{cx - cs, cy - cs, cs * 2.0f, cs * 2.0f};
    DrawRectanglePro(rec, Vector2{cs, cs}, rot * 57.29578f, c);
}

}  // namespace

std::vector<Particle> buildParticles(const Maze& m) {
    std::vector<Particle> ps;
    const int cols  = (m.cols * TILE) / PIECE;
    const int rowsN = (m.rows * TILE) / PIECE;
    ps.reserve(static_cast<size_t>(cols) * rowsN);

    for (int gy = 0; gy < rowsN; ++gy) {
        for (int gx = 0; gx < cols; ++gx) {
            const int idx = gy * cols + gx;
            const int tr = (gy * PIECE) / TILE;
            const int tc = (gx * PIECE) / TILE;

            Particle p;
            p.bx = static_cast<float>(gx * PIECE);
            p.by = static_cast<float>(TOP + gy * PIECE);
            p.delay = static_cast<float>(gy) / rowsN
                    + static_cast<float>(hash01(idx, 7)) * 0.35f;
            p.vx = static_cast<float>((hash01(idx, 11) - 0.5) * 90.0);
            p.vy = -static_cast<float>(20.0 + hash01(idx, 23) * 90.0);
            p.bit = hash01(idx, 31) < 0.08;
            p.digit = idx & 1;
            p.color = p.bit ? Color{110, 220, 240, 255} : tileParticleColor(m.cell[tr][tc]);
            ps.push_back(p);
        }
    }
    return ps;
}

std::vector<AssembleParticle> buildAssembleParticles(const Maze& m) {
    std::vector<AssembleParticle> ps;
    const int cols  = (m.cols * TILE) / PIECE;
    const int rowsN = (m.rows * TILE) / PIECE;
    ps.reserve(static_cast<size_t>(cols) * rowsN);

    for (int gy = 0; gy < rowsN; ++gy) {
        for (int gx = 0; gx < cols; ++gx) {
            const int idx = gy * cols + gx;
            const int tr = (gy * PIECE) / TILE;
            const int tc = (gx * PIECE) / TILE;

            AssembleParticle p;
            p.tx = static_cast<float>(gx * PIECE);
            p.ty = static_cast<float>(TOP + gy * PIECE);

            // 起始位置：目标位置周边随机散开，形成从画面外飞入的动势
            const double r = hash01(idx, 51) * 1.2 + 0.15;
            const double a = hash01(idx, 53) * 6.283185307;
            p.sx = p.tx + static_cast<float>(std::cos(a) * r * WIN_W * 0.55);
            p.sy = p.ty + static_cast<float>(std::sin(a) * r * WIN_H * 0.55);

            p.rot = static_cast<float>((hash01(idx, 57) - 0.5) * 12.5663706f);
            p.delay = static_cast<float>(gy) / rowsN
                    + static_cast<float>(hash01(idx, 7)) * 0.35f;
            p.bit = hash01(idx, 31) < 0.08;
            p.digit = idx & 1;
            p.color = p.bit ? Color{110, 220, 240, 255} : tileParticleColor(m.cell[tr][tc]);
            ps.push_back(p);
        }
    }
    return ps;
}

void drawDisperseParticles(const std::vector<Particle>& ps, float t) {
    const Color dataCyan{110, 220, 240, 255};
    for (const auto& p : ps) {
        const float local = t - p.delay;

        float alpha, size;
        float px = p.bx, py = p.by;
        Color c = p.color;

        if (local <= 0.0f) {
            alpha = 1.0f;
            size = static_cast<float>(PIECE);
        } else {
            const float f = local / FADE_DUR;
            if (f >= 1.0f) continue;
            alpha = 1.0f - f;
            size = PIECE * (1.0f - 0.55f * f);
            px = p.bx + p.vx * local;
            py = p.by + p.vy * local;
            c = lerpColor(p.color, dataCyan, f * 0.8f);
        }

        const Color draw = Fade(c, alpha);
        if (p.bit) {
            DrawText(p.digit ? "1" : "0", static_cast<int>(px), static_cast<int>(py), 12, draw);
        } else {
            DrawRectangle(static_cast<int>(px), static_cast<int>(py),
                          static_cast<int>(size), static_cast<int>(size), draw);
        }
    }
}

void drawAssembleParticles(const std::vector<AssembleParticle>& ps, float t) {
    for (const auto& p : ps) {
        const float local = t - p.delay;
        if (local <= 0.0f) continue;

        float f = std::min(1.0f, local / AGGREGATE_FADE);
        f = f * f * (3.0f - 2.0f * f);   // 缓动：收拢有吸附感

        const float scale = 0.35f + 0.65f * f;
        const float rot   = p.rot * (1.0f - f);
        const float x = p.sx + (p.tx - p.sx) * f;
        const float y = p.sy + (p.ty - p.sy) * f;
        const Color draw = Fade(p.color, f);

        if (p.bit && f > 0.75f) {
            DrawText(p.digit ? "1" : "0", static_cast<int>(x), static_cast<int>(y), 12, draw);
        } else {
            drawRotQuad(x + PIECE * scale / 2.0f, y + PIECE * scale / 2.0f,
                        PIECE * scale / 2.0f, rot, draw);
        }
    }
}
