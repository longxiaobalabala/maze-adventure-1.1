#include "ui_theme.h"

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>

#include "config.h"

Font gUiFont{};

namespace {
bool gHoverAny = false;  // 本帧是否有任意可交互控件被悬停
}

void uiBeginHoverFrame() { gHoverAny = false; }
void uiEndHoverFrame() {
    SetMouseCursor(gHoverAny ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_ARROW);
}
bool uiHover(Rectangle r) {
    // GetMouseX/Y 返回物理像素；布局是逻辑坐标，需按 UI_SCALE 反算
    const Vector2 m{GetMouseX() / UI_SCALE, GetMouseY() / UI_SCALE};
    if (CheckCollisionPointRec(m, r)) { gHoverAny = true; return true; }
    return false;
}

namespace {
// 需要覆盖的中文字符（UI 中所有会显示的汉字与符号）
const char* const kGlyphs =
    "迷宫大冒险简单中等困难开始挑战参数设置最佳步数地图编号当前难度"
    "步最佳熔岩路径提示重置设置帮助反馈返回主菜单再玩一次胜利失败"
    "玩法说明参数与控制显示与操作结果演示沿最短路线自动巡回演示胜利演示失败"
    "重新开始关闭草丛减速踩中两次判定失败感谢我们会继续打磨细节"
    "前方是砖墙已显示最短路线已关闭路径提示已回到起点"
    "选一条路穿过砖墙与草丛绕开熔岩抵达终点用的步数越少成绩越好"
    "通道宽阔熔岩少弯道增多熔岩适中唯一通路熔岩密集"
    "方向键或移动走到右下角的金色菱形即通关"
    "第一次计为失误第二次直接判定失败会减速步数消耗更多绕开它成绩更好"
    "显示当前位置到终点的最短路线回到起点打开设置"
    "步抵达终点路线重新规划吧按空格键开始游戏准备就绪游戏胜利游戏失败"
    "普通地面墙草地熔岩起点终点历史最佳 progress steps lava move"
    "Maze AdventureMENUPLAYVICTORYGAMEOVEREASYMEDIUMHARD"
    "EnterSpaceESCAPEUTF8试试看操作提示恭喜通关再接再厉"
    // 1.2.1：补全此前缺失、导致显示为问号的符号与字符
    "↑↓←→·？！，。：；（）[]/-+*="
    "新纪录！最佳步抵达终点难度提示开关已回到起点已重新开始"
    "感谢反馈我们会继续打磨细节前方是砖墙"
    "已显示最短路线已关闭路径提示打开设置"
    "沿最短路线自动巡回演示失败准备就绪"
    "普通地面墙草地熔岩起点终点历史最佳";

std::vector<int> codepointsOf(const char* text) {
    std::set<int> uniq;
    const unsigned char* p = reinterpret_cast<const unsigned char*>(text);
    while (*p) {
        unsigned char c = *p;
        int cp = 0, n = 1;
        if (c < 0x80) { cp = c; }
        else if ((c & 0xE0) == 0xC0) { cp = ((c & 0x1F) << 6) | (p[1] & 0x3F); n = 2; }
        else if ((c & 0xF0) == 0xE0) { cp = ((c & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); n = 3; }
        else { cp = ((c & 0x07) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) | (p[3] & 0x3F); n = 4; }
        if (cp >= 32) uniq.insert(cp);
        p += n;
    }
    // ASCII 可打印区全部纳入
    for (int i = 32; i < 127; ++i) uniq.insert(i);
    return std::vector<int>(uniq.begin(), uniq.end());
}
}  // namespace

void uiLoadFont() {
    std::vector<int> cps = codepointsOf(kGlyphs);
    // 用 96px 生成字形图集：显示字号最大 44，缩小采样更锐利（对齐网页版清晰度）
    gUiFont = LoadFontEx("res/font.ttf", 96, cps.data(), static_cast<int>(cps.size()));
    if (gUiFont.texture.id == 0) {
        gUiFont = GetFontDefault();
    } else {
        SetTextureFilter(gUiFont.texture, TEXTURE_FILTER_ANISOTROPIC_16X);
    }
}

void uiUnloadFont() {
    if (gUiFont.texture.id != GetFontDefault().texture.id) UnloadFont(gUiFont);
}

void uiText(const char* s, float x, float y, int size, Color c,
            bool centerX, bool centerY) {
    if (!s) return;
    const Vector2 m = MeasureTextEx(gUiFont, s, static_cast<float>(size), 1.0f);
    float px = centerX ? x - m.x / 2.0f : x;
    float py = centerY ? y - m.y / 2.0f : y;
    DrawTextEx(gUiFont, s, Vector2{px, py}, static_cast<float>(size), 1.0f, c);
}

float uiTextWidth(const char* s, int size) {
    return MeasureTextEx(gUiFont, s, static_cast<float>(size), 1.0f).x;
}

void uiPanel(Rectangle r, Color bg, Color border, float radius, float bw) {
    DrawRectangleRounded(r, radius / 40.0f, 8, bg);
    if (bw > 0.0f) DrawRectangleRoundedLinesEx(r, radius / 40.0f, 8, bw, border);
}

void uiButton(Rectangle r, const char* label, bool active, int fontSize, bool filled) {
    const bool hov = uiHover(r);  // 网页版 hover 反馈
    Color bg = filled ? (active ? theme::T_BLUE_DK : theme::T_BLUE)
                      : (active ? Color{30, 58, 95, 255} : theme::T_PANEL_2);
    Color bd = (active || filled) ? theme::T_BLUE : theme::T_BORDER_HI;
    Color fg = (active || filled) ? theme::T_TXT : theme::T_TXT_2;
    float bw = (active || filled) ? 2.0f : 1.0f;
    if (hov) {
        // hover:bg-blue-700 / hover:border-slate-700 / hover:text-white
        if (filled)      bg = Color{29, 78, 216, 255};        // blue-700
        else if (active) bg = Color{30, 64, 110, 255};
        else             bg = Color{44, 56, 76, 255};         // slate-800
        bd = filled ? theme::T_BLUE_LT : theme::T_BLUE;
        fg = theme::T_TXT;
        bw = 2.0f;
    }
    uiPanel(r, bg, bd, 11.0f, bw);
    uiText(label, r.x + r.width / 2.0f, r.y + r.height / 2.0f,
           fontSize, fg, true, true);
}

void uiProgress(Rectangle r, float ratio, Color fill) {
    uiPanel(r, theme::T_PANEL_2, theme::T_PANEL_2, 6.0f, 0.0f);
    ratio = std::max(0.0f, std::min(1.0f, ratio));
    if (ratio > 0.0f) {
        DrawRectangleRounded(Rectangle{r.x, r.y, r.width * ratio, r.height},
                             6.0f / 40.0f, 8, fill);
    }
}

// ---------- 迷宫网格 ----------
void uiDrawMaze(const Maze& m, int x, int y, int cell,
                int pr, int pc, bool showPlayer,
                const std::vector<std::pair<int, int>>& trail,
                const std::vector<std::pair<int, int>>& hint,
                bool compact) {
    // 外墙底色（砖灰）
    DrawRectangle(x, y, m.cols * cell, m.rows * cell, Color{154, 161, 169, 255});
    // 非墙地块按 HTML SVG 的沙地/草地/熔岩配色
    for (int r = 0; r < m.rows; ++r) {
        for (int c = 0; c < m.cols; ++c) {
            const int v = m.cell[r][c];
            if (v == 1) continue;  // 砖墙底色已铺
            Color col{234, 225, 198, 255};  // sand
            if (v == 2) col = Color{63, 125, 58, 255};
            else if (v == 3) col = Color{178, 58, 46, 255};
            DrawRectangle(x + c * cell, y + r * cell, cell, cell, col);
            if (!compact && cell >= 20) {
                if (v == 2) {
                    DrawCircle(x + c * cell + cell / 3, y + r * cell + cell / 4,
                               cell * 0.13f, Color{84, 158, 70, 255});
                    DrawCircle(x + c * cell + cell * 2 / 3, y + r * cell + cell * 2 / 3,
                               cell * 0.15f, Color{47, 106, 47, 255});
                } else if (v == 3) {
                    DrawCircle(x + c * cell + cell / 3, y + r * cell + cell / 3,
                               cell * 0.14f, Color{224, 102, 58, 255});
                    DrawCircle(x + c * cell + cell * 2 / 3, y + r * cell + cell * 2 / 3,
                               cell * 0.10f, Color{242, 162, 74, 255});
                } else if (v == 0) {
                    DrawCircle(x + c * cell + cell / 4, y + r * cell + cell / 4,
                               cell * 0.05f, Color{217, 205, 169, 255});
                    DrawCircle(x + c * cell + cell * 3 / 4, y + r * cell + cell * 3 / 4,
                               cell * 0.04f, Color{217, 205, 169, 255});
                }
            }
        }
    }
    // 走过的轨迹（蓝 14%）
    for (const auto& p : trail) {
        DrawRectangle(x + p.second * cell + 2, y + p.first * cell + 2,
                      cell - 4, cell - 4, Color{37, 99, 235, 45});
    }
    // 最短路径提示（蓝 30%）
    for (const auto& p : hint) {
        DrawRectangle(x + p.second * cell + 2, y + p.first * cell + 2,
                      cell - 4, cell - 4, Color{59, 130, 246, 90});
    }
    // 起点：白色圆 + 蓝色描边
    DrawCircle(x + m.sc * cell + cell / 2, y + m.sr * cell + cell / 2,
               cell * 0.30f, Color{241, 245, 249, 255});
    DrawRing(Vector2{static_cast<float>(x + m.sc * cell + cell / 2),
                     static_cast<float>(y + m.sr * cell + cell / 2)},
             cell * 0.24f, cell * 0.30f, 0, 360, 32, theme::T_BLUE_DK);
    // 终点：金色菱形 + 内层浅金
    const float ex = static_cast<float>(x + m.ec * cell + cell / 2);
    const float ey = static_cast<float>(y + m.er * cell + cell / 2);
    DrawRectanglePro(Rectangle{ex - cell * 0.27f, ey - cell * 0.27f,
                               cell * 0.54f, cell * 0.54f},
                     Vector2{cell * 0.27f, cell * 0.27f}, 45.0f, theme::T_AMBER);
    DrawRectanglePro(Rectangle{ex - cell * 0.10f, ey - cell * 0.10f,
                               cell * 0.20f, cell * 0.20f},
                     Vector2{cell * 0.10f, cell * 0.10f}, 45.0f,
                     Color{254, 243, 199, 255});
    // 小人：白色圆 + 蓝色描边
    if (showPlayer) {
        const float px = static_cast<float>(x + pc * cell + cell / 2);
        const float py = static_cast<float>(y + pr * cell + cell / 2);
        DrawCircle(px, py, cell * 0.34f, Color{248, 250, 252, 255});
        DrawRing(Vector2{px, py}, cell * 0.28f, cell * 0.34f, 0, 360, 32, theme::T_BLUE_DK);
    }
}
