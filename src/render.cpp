#include "render.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "config.h"

// ==================== 地形贴图 ====================

namespace {

const char* const kTileFile[TILE_COUNT] = {
    "wall.png", "floor.png", "grass.png", "lava.png", "start.png", "end.png"
};

const char* const kUiFile[UI_COUNT] = {
    "ui/title.png", "ui/subtitle.png", "ui/easy.png", "ui/medium.png",
    "ui/hard.png", "ui/press.png", "ui/ready.png",
};

const char* const kUiFallback[UI_COUNT] = {
    "MAZE ADVENTURE", "SELECT DIFFICULTY", "EASY", "MEDIUM", "HARD",
    "PRESS SPACE TO START", "READY",
};

int tileIdOf(int v) {
    switch (v) {
        case 1:  return WALL;
        case 2:  return GRASS;
        case 3:  return LAVA;
        case -1: return START;
        case -2: return END;
        default: return FLOOR;
    }
}

// 贴图缺失时的兜底色块，保证窗口不会白屏
Color fallbackColor(int v) {
    switch (v) {
        case 1:  return Color{45, 47, 55, 255};
        case 2:  return Color{62, 110, 62, 255};
        case 3:  return Color{165, 65, 45, 255};
        case -1: return Color{80, 160, 230, 255};
        case -2: return Color{235, 195, 90, 255};
        default: return Color{72, 92, 122, 255};
    }
}

}  // namespace

void loadTextures(Textures& t) {
    for (int i = 0; i < TILE_COUNT; ++i) {
        const std::string p = locate(kTileFile[i]);
        if (p.empty()) continue;
        Image img = LoadImage(p.c_str());
        if (img.data == nullptr) continue;
        t.tex[i] = LoadTextureFromImage(img);
        UnloadImage(img);
        t.ok[i] = true;
    }
}

void unloadTextures(Textures& t) {
    for (int i = 0; i < TILE_COUNT; ++i)
        if (t.ok[i]) UnloadTexture(t.tex[i]);
}

void drawTile(const Textures& t, int v, int x, int y) {
    const int id = tileIdOf(v);
    if (t.ok[id]) {
        const float scale = static_cast<float>(TILE) / static_cast<float>(t.tex[id].width);
        DrawTextureEx(t.tex[id], Vector2{static_cast<float>(x), static_cast<float>(y)},
                      0.0f, scale, WHITE);
    } else {
        DrawRectangle(x, y, TILE, TILE, fallbackColor(v));
        DrawRectangleLines(x, y, TILE, TILE, Color{90, 95, 105, 255});
    }
}

// ==================== 中文 UI 贴图 ====================

void loadUi(UiTextures& u) {
    for (int i = 0; i < UI_COUNT; ++i) {
        const std::string p = locate(kUiFile[i]);
        if (p.empty()) continue;
        Image img = LoadImage(p.c_str());
        if (img.data == nullptr) continue;
        u.tex[i] = LoadTextureFromImage(img);
        UnloadImage(img);
        u.ok[i] = true;
    }
}

void unloadUi(UiTextures& u) {
    for (int i = 0; i < UI_COUNT; ++i)
        if (u.ok[i]) UnloadTexture(u.tex[i]);
}

void drawUiCenter(const UiTextures& u, int id, float cx, float cy, Color tint) {
    if (u.ok[id]) {
        DrawTexture(u.tex[id],
                    static_cast<int>(cx - u.tex[id].width / 2.0f),
                    static_cast<int>(cy - u.tex[id].height / 2.0f), tint);
    } else {
        const int fs = 20;
        const int tw = MeasureText(kUiFallback[id], fs);
        DrawText(kUiFallback[id], static_cast<int>(cx - tw / 2.0f),
                 static_cast<int>(cy - fs / 2.0f), fs, Color{255, 210, 90, 255});
    }
}

// ==================== 基础组件 ====================

// 用墙贴图平铺一条砖墙装饰带
void drawBrickBar(const Textures& t, int x, int y, int w, int barH) {
    if (t.ok[WALL]) {
        const float scale = static_cast<float>(barH) / static_cast<float>(t.tex[WALL].width);
        for (int dx = 0; dx < w; dx += barH)
            DrawTextureEx(t.tex[WALL], Vector2{static_cast<float>(x + dx), static_cast<float>(y)},
                          0.0f, scale, WHITE);
    } else {
        DrawRectangle(x, y, w, barH, Color{45, 47, 55, 255});
    }
}

// 像素风按钮：直角 + 顶部高光 + 底部暗边 + 选中金色粗描边
void drawButton(Rectangle r, bool selected) {
    const Color base = selected ? Color{92, 74, 30, 255} : Color{48, 51, 60, 255};
    const Color edge = selected ? Color{255, 203, 0, 255} : Color{86, 90, 100, 255};
    DrawRectangleRec(r, base);
    DrawRectangle(static_cast<int>(r.x), static_cast<int>(r.y),
                  static_cast<int>(r.width), 4,
                  selected ? Color{255, 220, 90, 255} : Color{72, 76, 86, 255});
    DrawRectangle(static_cast<int>(r.x), static_cast<int>(r.y + r.height - 4),
                  static_cast<int>(r.width), 4, Color{26, 28, 34, 255});
    DrawRectangleLinesEx(r, selected ? 3.0f : 2.0f, edge);
}

void drawMazeThumb(const Textures& t, const Maze& m, int x, int y, int cell) {
    for (int r = 0; r < m.rows; ++r) {
        for (int c = 0; c < m.cols; ++c) {
            const int v = m.cell[r][c];
            const int id = tileIdOf(v);
            const int px = x + c * cell, py = y + r * cell;
            if (t.ok[id]) {
                const float scale = static_cast<float>(cell) / static_cast<float>(t.tex[id].width);
                DrawTextureEx(t.tex[id], Vector2{static_cast<float>(px), static_cast<float>(py)},
                              0.0f, scale, WHITE);
            } else {
                DrawRectangle(px, py, cell, cell, fallbackColor(v));
            }
        }
    }
}

Rectangle diffButtonRect(int i) {
    const int bw = 176, bh = 62, gap = 14;
    const int totalW = bw * 3 + gap * 2;
    const int x0 = (WIN_W - totalW) / 2;
    return Rectangle{static_cast<float>(x0 + i * (bw + gap)), 430.0f,
                     static_cast<float>(bw), static_cast<float>(bh)};
}

// ==================== 地图右上角 PATH 按钮 ====================

constexpr int PATH_BTN_W = 172;
constexpr int PATH_BTN_H = 26;
constexpr int PATH_BTN_X = WIN_W - PATH_BTN_W - 8;
constexpr int PATH_BTN_Y = TOP + 3;

Rectangle pathButtonRect() {
    return Rectangle{static_cast<float>(PATH_BTN_X), static_cast<float>(PATH_BTN_Y),
                     static_cast<float>(PATH_BTN_W), static_cast<float>(PATH_BTN_H)};
}

void drawPathButton(bool showPath) {
    const Rectangle r = pathButtonRect();
    drawButton(r, showPath);
    const char* label = showPath ? "PATH: ON  [T]" : "PATH: OFF [T]";
    const int fs = 13;
    const int tw = MeasureText(label, fs);
    DrawText(label, static_cast<int>(r.x + (r.width - tw) / 2.0f),
             static_cast<int>(r.y + (r.height - fs) / 2.0f),
             fs, showPath ? Color{255, 232, 150, 255} : Color{205, 210, 222, 255});
}

// ==================== 顶部 HUD ====================

Rectangle hudBtnRect(int which) {
    switch (which) {
        case HUD_T:    return Rectangle{static_cast<float>(BTN_T_X),    static_cast<float>(BTN_Y), static_cast<float>(BTN_T_W),    static_cast<float>(BTN_H)};
        case HUD_HOME: return Rectangle{static_cast<float>(BTN_HOME_X), static_cast<float>(BTN_Y), static_cast<float>(BTN_HOME_W), static_cast<float>(BTN_H)};
        case HUD_RST:  return Rectangle{static_cast<float>(BTN_RST_X),  static_cast<float>(BTN_Y), static_cast<float>(BTN_RST_W),  static_cast<float>(BTN_H)};
        case HUD_SET:  return Rectangle{static_cast<float>(BTN_SET_X),  static_cast<float>(BTN_Y), static_cast<float>(BTN_SET_W),  static_cast<float>(BTN_H)};
    }
    return Rectangle{0.0f, 0.0f, 0.0f, 0.0f};
}

// 像素小人头像
void drawPixelAvatar(int x, int y, int s) {
    const int p = s / 4;
    DrawRectangle(x, y, s, s, Color{28, 32, 42, 255});
    DrawRectangle(x, y, s, p * 2, Color{58, 70, 96, 255});
    DrawRectangle(x + p, y + p, s - 2 * p, s - 2 * p, Color{235, 192, 140, 255});
    DrawRectangle(x + p, y + p * 2, p, p, Color{32, 42, 62, 255});
    DrawRectangle(x + s - 2 * p, y + p * 2, p, p, Color{32, 42, 62, 255});
    DrawRectangle(x + s / 2, y + p * 3, p, p, Color{150, 84, 70, 255});
    DrawRectangleLines(x, y, s, s, Color{20, 24, 34, 255});
}

// 像素红心
void drawPixelHeart(int x, int y, int s) {
    const int p = s / 4;
    const Color red{220, 62, 62, 255};
    DrawRectangle(x, y + p, p * 2, p * 2, red);
    DrawRectangle(x + s - p * 2, y + p, p * 2, p * 2, red);
    DrawRectangle(x + p, y + p * 2, s - 2 * p, p, red);
    DrawRectangle(x + p, y + p * 3, p * 2, p, red);
    DrawRectangle(x + p * 2, y + p * 4, p, p, red);
    DrawRectangleLines(x, y, s, s, Color{120, 28, 28, 255});
}

// 主页 / 设置 / 重新开始 三个小图标
void drawHomeIcon(int x, int y, int s, Color c, Color hole) {
    const float cx = static_cast<float>(x) + s / 2.0f;
    DrawPoly(Vector2{cx, static_cast<float>(y + 7)}, 3, 8.0f, 270.0f, c);  // 屋顶
    DrawRectangle(x + 4, y + 10, s - 8, s - 11, c);                        // 屋身
    DrawRectangle(x + 8, y + 13, s - 16, s - 14, hole);                    // 门
}

void drawGearIcon(int x, int y, int s, Color c, Color hole) {
    const float cx = static_cast<float>(x + s / 2), cy = static_cast<float>(y + s / 2);
    for (int k = 0; k < 8; ++k) {
        const Rectangle tooth{cx - 2.0f, cy - 10.0f, 4.0f, 5.0f};
        DrawRectanglePro(tooth, Vector2{2.0f, 10.0f}, k * 45.0f, c);
    }
    DrawCircle(static_cast<int>(cx), static_cast<int>(cy), 7.0f, c);
    DrawCircle(static_cast<int>(cx), static_cast<int>(cy), 2.5f, hole);
}

void drawRestartIcon(int x, int y, int s, Color c) {
    const Vector2 center{static_cast<float>(x + s / 2), static_cast<float>(y + s / 2)};
    DrawRing(center, 6.5f, 9.5f, 0.0f, 360.0f, 32, c);
    DrawPoly(Vector2{center.x - 7.0f, center.y - 7.0f}, 3, 4.5f, 0.0f, c);
}

// 速度进度横线：熔岩红 / 草地绿（固定 1/3）/ 常态蓝
void drawSpeedBar(int lavaHits, bool onGrass, float ratio) {
    DrawRectangle(SPEED_X, SPEED_Y, SPEED_W, SPEED_H, Color{45, 48, 56, 255});
    if (onGrass)
        DrawRectangle(SPEED_X, SPEED_Y, SPEED_W, SPEED_H, Color{90, 200, 90, 120});
    DrawRectangleLines(SPEED_X, SPEED_Y, SPEED_W, SPEED_H, Color{92, 97, 108, 255});

    Color c;
    float r;
    if (lavaHits >= 1) {
        c = Color{220, 70, 60, 255};
        r = onGrass ? 1.0f / 3.0f : 1.0f;
    } else if (onGrass) {
        c = Color{90, 200, 90, 255};
        r = 1.0f / 3.0f;
    } else {
        c = Color{90, 175, 255, 255};
        r = 1.0f;
    }
    r = std::max(0.0f, std::min(1.0f, r));
    DrawRectangle(SPEED_X + 2, SPEED_Y + 2,
                  static_cast<int>((SPEED_W - 4) * r), SPEED_H - 4, c);
}

// label 为 nullptr 时画图标（1 主页 / 2 设置 / 3 重新开始）
void drawHudButton(int x, int w, const char* label, bool on, int icon) {
    const Rectangle r{static_cast<float>(x), static_cast<float>(BTN_Y),
                      static_cast<float>(w), static_cast<float>(BTN_H)};
    drawButton(r, on);

    const Color ic = on ? Color{255, 225, 130, 255} : Color{205, 210, 222, 255};
    const Color hole = on ? Color{92, 74, 30, 255} : Color{48, 51, 60, 255};

    if (label) {
        const int fs = 11;
        const int tw = MeasureText(label, fs);
        DrawText(label, x + (w - tw) / 2, BTN_Y + (BTN_H - fs) / 2, fs, ic);
    } else if (icon == 1) {
        drawHomeIcon(x + (w - 20) / 2, BTN_Y + (BTN_H - 20) / 2, 20, ic, hole);
    } else if (icon == 2) {
        drawGearIcon(x + (w - 20) / 2, BTN_Y + (BTN_H - 20) / 2, 20, ic, hole);
    } else if (icon == 3) {
        drawRestartIcon(x + (w - 20) / 2, BTN_Y + (BTN_H - 20) / 2, 20, ic);
    }
}

// 设置面板：收纳全部游戏读数（全英文）
void drawSettingsPanel(const Maze& m, int pr, int pc, int steps, int lavaHits,
                       int loadedDiff, int loadedMap, bool showPath,
                       long long pathCost, bool lastStepSlow) {
    DrawRectangle(0, 0, WIN_W, WIN_H, Color{12, 13, 18, 210});

    const Rectangle panel{120.0f, 138.0f, static_cast<float>(WIN_W - 240), 416.0f};
    DrawRectangleRec(panel, Color{24, 26, 33, 255});
    DrawRectangle(static_cast<int>(panel.x), static_cast<int>(panel.y),
                  static_cast<int>(panel.width), 5, Color{255, 203, 0, 255});
    DrawRectangleLinesEx(panel, 3.0f, Color{255, 203, 0, 255});

    DrawText("SETTINGS / PARAMETERS", static_cast<int>(panel.x + 24),
             static_cast<int>(panel.y + 14), 20, Color{255, 215, 90, 255});

    const int st = edgeGlowState(m, pr, pc, lavaHits);
    const char* glow = st == 0 ? "none" : (st == 1 ? "grass green" :
                       (st == 2 ? "lava red (locked)" : "lava red + grass green"));

    int yy = static_cast<int>(panel.y + 56);
    const int x0 = static_cast<int>(panel.x + 24);
    const int lh = 24;
    DrawText(("DIFFICULTY : " + std::string(kDiffEn[loadedDiff])).c_str(), x0, yy, 14, LIGHTGRAY); yy += lh;
    DrawText(("MAP        : #" + std::to_string(loadedMap) + " / 5").c_str(), x0, yy, 14, LIGHTGRAY); yy += lh;
    DrawText(("POSITION   : (" + std::to_string(pr) + ", " + std::to_string(pc) + ")").c_str(), x0, yy, 14, LIGHTGRAY); yy += lh;
    DrawText(("STEPS      : " + std::to_string(steps)).c_str(), x0, yy, 14, LIGHTGRAY); yy += lh;
    DrawText(("LAVA HITS  : " + std::to_string(lavaHits) + " / 2").c_str(), x0, yy, 14,
             lavaHits >= 1 ? Color{240, 120, 110, 255} : LIGHTGRAY); yy += lh;
    DrawText(("PATH HINT  : " + std::string(showPath ? "ON" : "OFF")).c_str(), x0, yy, 14, LIGHTGRAY); yy += lh;
    DrawText(("PATH COST  : " + std::to_string(showPath ? pathCost : 0)).c_str(), x0, yy, 14, LIGHTGRAY); yy += lh;
    DrawText(("GLOW       : " + std::string(glow)).c_str(), x0, yy, 14, LIGHTGRAY); yy += lh;
    DrawText(("MAZE SIZE  : " + std::to_string(m.rows) + " x " + std::to_string(m.cols)).c_str(),
             x0, yy, 14, LIGHTGRAY); yy += lh;
    DrawText(("MOVE SPEED : " + std::string(lastStepSlow ? "x1/10 (GRASS)" : "x1")).c_str(),
             x0, yy, 14, LIGHTGRAY);

    const float blink = 0.55f + 0.45f * std::sin(static_cast<float>(GetTime()) * 4.0f);
    DrawText("CLICK SET BUTTON OR PRESS ESC TO RESUME",
             static_cast<int>(WIN_W / 2 - 190), static_cast<int>(panel.y + panel.height - 34),
             14, Fade(WHITE, blink));
}

// ==================== 地块氛围光 ====================

constexpr int GLOW_LAYERS = 4;
constexpr int GLOW_STEP   = 4;
constexpr unsigned char GLOW_ALPHA[GLOW_LAYERS] = {140, 108, 78, 48};   // 外 → 内递减
constexpr unsigned char GLOW_GRASS[3] = {130, 245, 150};
constexpr unsigned char GLOW_LAVA[3]  = {255, 120, 120};

// 状态位：bit0 草地绿光，bit1 熔岩红光
int edgeGlowState(const Maze& m, int pr, int pc, int lavaHits) {
    const bool green = m.cell[pr][pc] == 2;
    const bool red   = lavaHits >= 1;
    return (green ? 1 : 0) | (red ? 2 : 0);
}

void drawEdgeGlow(const Maze& m, int ox,
                  unsigned char r, unsigned char g, unsigned char b, int inset0) {
    const float w = static_cast<float>(m.cols * TILE);
    const float h = static_cast<float>(m.rows * TILE);
    for (int i = 0; i < GLOW_LAYERS; ++i) {
        const float inset = static_cast<float>(inset0 + i * GLOW_STEP);
        const Color c{r, g, b, GLOW_ALPHA[i]};
        DrawRectangleLinesEx(
            Rectangle{static_cast<float>(ox) + inset, static_cast<float>(TOP) + inset,
                      w - 2.0f * inset, h - 2.0f * inset},
            static_cast<float>(GLOW_STEP), c);
    }
}

void drawLavaGlow(const Maze& m, int ox) {
    drawEdgeGlow(m, ox, GLOW_LAVA[0], GLOW_LAVA[1], GLOW_LAVA[2], 0);
}

void drawTileGlow(const Maze& m, int ox, int pr, int pc, int lavaHits) {
    const int st = edgeGlowState(m, pr, pc, lavaHits);
    if (st & 2) drawLavaGlow(m, ox);
    if (st & 1)
        drawEdgeGlow(m, ox, GLOW_GRASS[0], GLOW_GRASS[1], GLOW_GRASS[2],
                     (st & 2) ? GLOW_LAYERS * GLOW_STEP : 0);
}
