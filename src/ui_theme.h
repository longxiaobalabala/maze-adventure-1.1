#pragma once

#include <raylib.h>
#include <string>
#include <utility>
#include <vector>

#include "maze.h"

// ---------- 「迷宫大冒险」深色科技风主题 ----------
// 复刻 迷宫UI.zip/index.html 的视觉：slate 深色底 + blue 强调色 + 圆角卡片

extern Font gUiFont;

// 主题色板（对齐 Tailwind slate / blue）
namespace theme {
inline Color C(const Color& c) { return c; }
static const Color T_BG       = {2, 6, 23, 255};    // slate-950
static const Color T_PANEL    = {15, 23, 42, 255};  // slate-900
static const Color T_PANEL_2  = {30, 41, 59, 255};  // slate-800
static const Color T_BORDER   = {30, 41, 59, 255};
static const Color T_BORDER_HI= {51, 65, 85, 255};  // slate-700
static const Color T_TXT      = {248, 250, 252, 255};
static const Color T_TXT_2    = {148, 163, 184, 255};  // slate-400
static const Color T_TXT_3    = {100, 116, 139, 255};  // slate-500
static const Color T_BLUE     = {59, 130, 246, 255};
static const Color T_BLUE_DK  = {37, 99, 235, 255};
static const Color T_BLUE_LT  = {147, 197, 253, 255};
static const Color T_GREEN    = {16, 185, 129, 255};
static const Color T_RED      = {239, 68, 68, 255};
static const Color T_AMBER    = {234, 179, 8, 255};
static const Color T_MUTED    = {51, 65, 85, 255};
}  // namespace theme

// 字体生命周期
void uiLoadFont();
void uiUnloadFont();

// 1.2.7：全屏/窗口自适应视口。main 每帧按当前屏幕尺寸设置缩放与居中偏移；
// 窗口模式(1728x1080)时 scale=UI_SCALE、偏移=0，与旧版行为一致。
void uiSetViewport(float scale, float offX, float offY);
Vector2 uiMouseLogical();    // 物理鼠标像素 -> 逻辑坐标（全屏下同样准确）

// 悬停状态（每帧 Begin/End 成对调用；检测使用逻辑坐标）
void uiBeginHoverFrame();
void uiEndHoverFrame();
bool uiHover(Rectangle r);   // 鼠标是否在矩形内（逻辑坐标），并计入本帧 hover

// 中文文本绘制（x,y 为左上角；centerX/centerY 为以该点为中心）
void uiText(const char* s, float x, float y, int size, Color c,
            bool centerX = false, bool centerY = false);
float uiTextWidth(const char* s, int size);

// 圆角组件
void uiPanel(Rectangle r, Color bg, Color border, float radius = 12.0f,
             float bw = 1.0f);
void uiButton(Rectangle r, const char* label, bool active = false,
              int fontSize = 15, bool filled = false, bool lightTheme = false,
              Color themeBg = Color{2, 6, 23, 255});
void uiProgress(Rectangle r, float ratio, Color fill);

// 迷宫网格（1.2.5：地块/玩家改用 PNG 贴图；alpha 用于地图轮换淡入淡出）
// 1.2.6：heroFacing 0 正面/朝下、1 左、2 右、3 背面/朝上（对应精灵图行）；
//        heroFrame 0..2 为走路动画列（精灵图 4 行 x 3 列、每帧 48x48）。
void uiDrawMaze(const Maze& m, int x, int y, int cell,
                int pr, int pc, bool showPlayer,
                const std::vector<std::pair<int, int>>& trail,
                const std::vector<std::pair<int, int>>& hint,
                bool compact = false, float alpha = 1.0f,
                int heroFacing = 0, int heroFrame = 0);

// 1.3.0：史莱姆绘制（slime.png 4 行 x 3 列、每帧 48x48）
//   行 = 朝向：0 正面、1 朝左、2 朝右、3 背面；列 = 走路动画 3 帧。
//   sr/sc = 所在格；facing/frame 朝向与动画帧；
//   hurtMix 0..1 受伤发红、hopPx 向上跳跃像素、alpha 整体透明度。
void uiDrawSlime(int x, int y, int cell, int sr, int sc,
                 int facing, int frame, float hurtMix, float hopPx,
                 float alpha = 1.0f);
// 史莱姆死亡白色粒子（按消散进度 0..1 绘制）
void uiDrawSlimeDeath(int px, int py, float progress);

// 1.3.2：胜利结算颜文字「੭ ˙ᗜ˙ )੭」的自定义绘制。
// 字库虽在 cmap 中列有 U+0A6D/U+15DC，但实际字形为空（渲染成问号/空白），
// 故用矢量图元画出「握拳向上鼓劲 + 圆眼 + 大笑嘴」，尺寸与 12 号字相当。
// cx,cy 为表情中心（逻辑坐标）。
void uiDrawCheerFace(float cx, float cy, Color c);
float uiCheerFaceWidth();
