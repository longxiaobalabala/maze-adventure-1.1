#include "ui_theme.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <string>

#include "config.h"

Font gUiFont{};

namespace {
bool gHoverAny = false;  // 本帧是否有任意可交互控件被悬停
// 1.2.7：动态视口（全屏/窗口自适应）
float gViewScale = UI_SCALE;
float gViewOffX = 0.0f;
float gViewOffY = 0.0f;
}

void uiSetViewport(float scale, float offX, float offY) {
    gViewScale = scale;
    gViewOffX = offX;
    gViewOffY = offY;
}

Vector2 uiMouseLogical() {
    // 物理鼠标像素 -> 逻辑坐标：先减去居中黑边偏移，再按缩放反算
    return Vector2{(GetMouseX() - gViewOffX) / gViewScale,
                   (GetMouseY() - gViewOffY) / gViewScale};
}

void uiBeginHoverFrame() { gHoverAny = false; }
void uiEndHoverFrame() {
    SetMouseCursor(gHoverAny ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_ARROW);
}
bool uiHover(Rectangle r) {
    const Vector2 m = uiMouseLogical();
    if (CheckCollisionPointRec(m, r)) { gHoverAny = true; return true; }
    return false;
}

namespace {
// 需要覆盖的中文字符（UI 中所有会显示的汉字与符号）
const char* const kGlyphs =
    // 1.2.3：从全部界面文案自动收集，覆盖所有汉字与符号，杜绝问号
    "·×—←↑→↓、。「」一三七上下不与丛两个中为主之二于互交人仍从以们件价任优会位住体余作佳使依侧保信倍停像元先光免兜入全关内再冒冗净准减出分切划列初删判利到制刻前副加动助势勿区半单卡印即历厉原去参及反取变口句只可史右号合同名后向否吧含启吸周命和哈唯喜回困围固图圆在地场坐块型域基墙增备复外多大失头好如始子字存它完定宫宽密寸对导小少尝就尺局层居屋屏展岩巡左已布希带帧帮常干平并序应底度开弧弯弹强当录形径很得徽心态思性总恭息悬意感慢戏成我或战所手打找技抵拆拉拟拢按挑换据掉排接控描提操收改放散数整文新方旋无时明是显普景晰暗更最有期未本机权杜束条板果某染标栏样格框案档检模横次止正此步母每氛水永汉沙没沿法流浅测消涉深清渲游源溢漂演灰点熔片版物状率玩环理生用由画界留白的盖目直看矩短砖础确碎磨示离种科秒移程空穿窄窗章符第等简算类粗素红纪纳线组细终结绕绘绝统继绩绪续绿缓编缩缺网置翻考者而耗聚胜能腾自致色节英草菜菱落蓝行补被装要覆观规视览觉角计认让设访证试该误说读调谢负败贴走起超越距路跳踩身轨转载较辑输辨边达过返进远述迷迹退适逆选递通速逻道避部配采里重量金钮铺锐错键长门闭问间阔队防阵附除险随隔难集需非面页顶项预题颜风飘飞饰馈高黑默鼠齐！（），：；？"
    // 1.2.5：新标语「以你的想法，选择心仪的地图，开始一段属于你的冒险！」及地图编号说明
    "以你的想法选择心仪地图开始一段属于你的冒险！地图编号轮换第张共"
    // 1.3.0：史莱姆机制旁白与结算文案全文（逐个汉字都需进图集，否则显示问号）
    "七步之后，人畜无害的史莱姆将向你发起冲锋！史莱姆试图在岩浆里游泳..."
    "你竟然不敌一只史莱姆Σ( ° △ °|||)︴！？？你在与史莱姆的搏斗中不幸牺牲(Ｔ▽Ｔ)"
    "你试图在岩浆里游泳！！！(╯°Д°)╯ ┻━┻你真的做到了，我们是冠军！｣ ˙∪˙ )｣"
    "按下空格开始一段属于你的冒险！史莱姆来袭";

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
    // 1.2.2：字号统一放大 2 倍；字体本身已换为思源黑体 Bold，无需模拟描边加粗
    const float fs = static_cast<float>(size) * UI_FONT_SCALE;
    const Vector2 m = MeasureTextEx(gUiFont, s, fs, 1.0f);
    const float px = centerX ? x - m.x / 2.0f : x;
    const float py = centerY ? y - m.y / 2.0f : y;
    DrawTextEx(gUiFont, s, Vector2{px, py}, fs, 1.0f, c);
}

float uiTextWidth(const char* s, int size) {
    return MeasureTextEx(gUiFont, s, static_cast<float>(size) * UI_FONT_SCALE, 1.0f).x;
}

void uiPanel(Rectangle r, Color bg, Color border, float radius, float bw) {
    DrawRectangleRounded(r, radius / 40.0f, 8, bg);
    if (bw > 0.0f) DrawRectangleRoundedLinesEx(r, radius / 40.0f, 8, bw, border);
}

namespace {
// 1.2.8：按钮配色从传入的背景派生同色系，深/浅两套按连续明暗权重混合，
// 背景渐变时按钮颜色平滑过渡，不会因布尔阈值翻转而硬跳。
float uiLerpF(float a, float b, float t) { return a + (b - a) * std::max(0.0f, std::min(1.0f, t)); }
Color uiLerp(Color a, Color b, float t) {
    t = std::max(0.0f, std::min(1.0f, t));
    return Color{static_cast<unsigned char>(a.r + (b.r - a.r) * t),
                 static_cast<unsigned char>(a.g + (b.g - a.g) * t),
                 static_cast<unsigned char>(a.b + (b.b - a.b) * t), 255};
}
float uiLightness(Color c) {
    const float lum = (0.299f * c.r + 0.587f * c.g + 0.114f * c.b) / 255.0f;
    float t = std::max(0.0f, std::min(1.0f, (lum - 0.38f) / 0.24f));
    return t * t * (3.0f - 2.0f * t);
}
// 1.2.9：强调色从背景派生（深底→提亮版、浅底→加深版），保留背景色相，
// 避免固定蓝在深红/暖橙背景上变突兀。
Color accentOf(Color c) {
    const float w = uiLightness(c);
    const Color darkAccent  = uiLerp(c, Color{255, 255, 255, 255}, 0.62f);
    const Color lightAccent = uiLerp(c, Color{15, 23, 42, 255}, 0.72f);
    return uiLerp(darkAccent, lightAccent, w);
}
}  // namespace

void uiButton(Rectangle r, const char* label, bool active, int fontSize,
              bool filled, bool lightTheme, Color themeBg) {
    const bool hov = uiHover(r);  // 网页版 hover 反馈
    // 若调用方标记为浅色主题，用其传入的背景算连续权重；否则视为深色主题(权重0)。
    const float w = lightTheme ? uiLightness(themeBg) : 0.0f;
    const Color white{255, 255, 255, 255};
    const Color ink{15, 23, 42, 255};
    Color bg, bd, fg;
    float bw;

    if (filled) {
        // 实心主按钮（开始挑战）：从背景派生同色系强调色，与全局配色一致。
        // 浅底→深色按钮配白字，深底→浅色按钮配深字，始终和背景同源。
        Color darkBtn  = uiLerp(themeBg, ink, 0.86f);     // 深色强调
        Color lightBtn = uiLerp(themeBg, white, 0.48f);   // 浅色强调
        bg = uiLerp(lightBtn, darkBtn, w);                // w=1浅底→深按钮, w=0深底→浅按钮
        if (hov) bg = uiLerp(bg, w > 0.5f ? white : ink, 0.18f);  // hover 提亮/加深
        bd = uiLerp(bg, w > 0.5f ? white : ink, 0.30f);
        fg = uiLerp(ink, white, w);                       // 深按钮配白字、浅按钮配深字
        bw = 2.0f;
    } else {
        // 1.2.9：非实心按钮深/浅两套都从 themeBg 派生同色系，按 w 连续混合。
        // 修复困难模式（深红底）下「路径提示/重置」仍是固定藏青 T_PANEL_2 的问题——
        // 现在深底也向白色微提亮得到同色系卡片，与背景同源、不再突兀。
        Color bgDark  = active ? uiLerp(themeBg, white, 0.24f)
                               : (hov ? uiLerp(themeBg, white, 0.18f) : uiLerp(themeBg, white, 0.12f));
        Color bgLight = active ? uiLerp(themeBg, white, 0.42f)
                               : (hov ? uiLerp(themeBg, white, 0.66f) : uiLerp(themeBg, white, 0.38f));
        bg = uiLerp(bgDark, bgLight, w);

        Color bdDark  = (active || hov) ? accentOf(themeBg) : uiLerp(themeBg, white, 0.28f);
        Color bdLight = (active || hov) ? accentOf(themeBg) : uiLerp(themeBg, ink, 0.28f);
        bd = uiLerp(bdDark, bdLight, w);

        Color fgDark  = (active || hov) ? uiLerp(themeBg, white, 0.85f) : uiLerp(themeBg, white, 0.68f);
        Color fgLight = (active || hov) ? uiLerp(uiLerp(themeBg, ink, 0.72f), accentOf(themeBg), 0.45f)
                                        : uiLerp(themeBg, ink, 0.72f);
        fg = uiLerp(fgDark, fgLight, w);

        bw = (active || hov) ? 2.0f : 1.0f;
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
namespace {
// 1.2.5：地块与玩家改用 res 下的 PNG 贴图，替换原先的纯色块/白色光点
enum SkinId { SK_WALL, SK_FLOOR, SK_GRASS, SK_LAVA, SK_START, SK_END, SK_COUNT };
const char* const kSkinFile[SK_COUNT] = {
    "wall.png", "floor.png", "grass.png", "lava.png", "start.png", "end.png"
};
Texture2D gSkinTex[SK_COUNT]{};
bool gSkinOk[SK_COUNT] = {};
Texture2D gHeroTex{};
bool gHeroOk = false;
// 1.3.0：史莱姆贴图
Texture2D gSlimeTex{};
bool gSlimeOk = false;

void ensureSkins() {
    static bool loaded = false;
    if (loaded) return;
    loaded = true;
    for (int i = 0; i < SK_COUNT; ++i) {
        const std::string p = locate(kSkinFile[i]);
        if (p.empty()) continue;
        Image img = LoadImage(p.c_str());
        if (img.data == nullptr) continue;
        gSkinTex[i] = LoadTextureFromImage(img);
        UnloadImage(img);
        gSkinOk[i] = true;
    }
    const std::string hp = locate("character.png");
    if (!hp.empty()) {
        Image img = LoadImage(hp.c_str());
        if (img.data != nullptr) {
            gHeroTex = LoadTextureFromImage(img);
            UnloadImage(img);
            gHeroOk = true;
        }
    }
    // 1.3.0：史莱姆贴图
    const std::string sp = locate("slime.png");
    if (!sp.empty()) {
        Image img = LoadImage(sp.c_str());
        if (img.data != nullptr) {
            gSlimeTex = LoadTextureFromImage(img);
            UnloadImage(img);
            gSlimeOk = true;
        }
    }
}

int skinIdOf(int v) {
    switch (v) {
        case 1:  return SK_WALL;
        case 2:  return SK_GRASS;
        case 3:  return SK_LAVA;
        case -1: return SK_START;
        case -2: return SK_END;
        default: return SK_FLOOR;
    }
}

Color skinFallback(int v) {
    switch (v) {
        case 1:  return Color{45, 47, 55, 255};
        case 2:  return Color{63, 125, 58, 255};
        case 3:  return Color{178, 58, 46, 255};
        case -1: return Color{80, 160, 230, 255};
        case -2: return Color{234, 179, 8, 255};
        default: return Color{234, 225, 198, 255};
    }
}
}  // namespace

void uiDrawMaze(const Maze& m, int x, int y, int cell,
                int pr, int pc, bool showPlayer,
                const std::vector<std::pair<int, int>>& trail,
                const std::vector<std::pair<int, int>>& hint,
                bool compact, float alpha, int heroFacing, int heroFrame) {
    ensureSkins();
    const float a = std::max(0.0f, std::min(1.0f, alpha));
    const Color tint = Fade(WHITE, a);

    // 逐格用贴图铺满；贴图缺失时回退色块，保证不白屏
    for (int r = 0; r < m.rows; ++r) {
        for (int c = 0; c < m.cols; ++c) {
            const int v = m.cell[r][c];
            const int id = skinIdOf(v);
            const float px = static_cast<float>(x + c * cell);
            const float py = static_cast<float>(y + r * cell);
            if (gSkinOk[id]) {
                const float scale = static_cast<float>(cell) / static_cast<float>(gSkinTex[id].width);
                DrawTextureEx(gSkinTex[id], Vector2{px, py}, 0.0f, scale, tint);
            } else {
                DrawRectangle(x + c * cell, y + r * cell, cell, cell, Fade(skinFallback(v), a));
            }
        }
    }
    // 1.2.7：去掉人物走过的蓝色轨迹；最短路径提示（蓝 30%）保留，跟随渐变
    if (a > 0.0f) {
        for (const auto& p : hint) {
            DrawRectangle(x + p.second * cell + 2, y + p.first * cell + 2,
                          cell - 4, cell - 4, Fade(Color{59, 130, 246, 90}, a));
        }
    }
    (void)trail;  // 1.2.7：保留接口，轨迹不再绘制
    // 1.2.6 玩家精灵：character.png 144x192 实际是 4 行 x 3 列、每帧 48x48
    //   行 = 朝向：0 正面/朝下、1 左、2 右、3 背面/朝上
    //   列 = 走路动画 3 帧（原地踏步：抬脚 → 落脚 → 另一脚）
    //   注意：此前误按 4 列(36x48)切分，导致人物被错位切掉半边、动画像整体滚动。
    if (showPlayer && a > 0.0f) {
        const float cx = static_cast<float>(x + pc * cell + cell / 2);
        // 脚底落在方块正中央；1.2.7：整体下移 HERO_FOOT_DY，人物不再显得偏高
        const float footY = static_cast<float>(y + pr * cell + cell / 2) + HERO_FOOT_DY;
        // 脚底透明光圈：两层柔和浅蓝椭圆，便于在贴图地面上辨认人物
        if (a > 0.0f) {
            DrawEllipse(cx, footY, cell * 0.40f, cell * 0.16f,
                        Fade(Color{147, 197, 253, 70}, a));
            DrawEllipse(cx, footY, cell * 0.27f, cell * 0.10f,
                        Fade(Color{219, 234, 254, 110}, a));
        }
        if (gHeroOk) {
            const int cols = 3;  // 每行 3 帧
            const float fw = static_cast<float>(gHeroTex.width) / cols;    // 48
            const float fh = static_cast<float>(gHeroTex.height) / 4.0f;   // 48
            const int row = std::max(0, std::min(3, heroFacing));
            const int col = std::max(0, std::min(cols - 1, heroFrame));
            const Rectangle src{col * fw, row * fh, fw, fh};
            // 人物按帧高 = 一格等比缩放，脚底对齐 footY（格中央），水平天然居中
            const float scale = static_cast<float>(cell) / fh;
            const float w = fw * scale;
            const Rectangle dst{cx - w / 2.0f, footY - static_cast<float>(cell),
                                w, static_cast<float>(cell)};
            DrawTexturePro(gHeroTex, src, dst, Vector2{0.0f, 0.0f}, 0.0f, tint);
        } else {
            DrawCircle(cx, footY - cell * 0.28f, cell * 0.30f,
                       Fade(Color{248, 250, 252, 255}, a));
        }
    }
    (void)compact;
}

// 1.3.0：史莱姆绘制。slime.png 与人物同规格：144x192 = 4 行 x 3 列、每帧 48x48。
// 行 0 正面 / 1 朝左 / 2 朝右 / 3 背面；列为走路动画帧。
void uiDrawSlime(int x, int y, int cell, int sr, int sc,
                 int facing, int frame, float hurtMix, float hopPx,
                 float alpha) {
    ensureSkins();
    if (sr < 0 || sc < 0 || alpha <= 0.0f) return;
    const float a = std::max(0.0f, std::min(1.0f, alpha));
    const float cx = static_cast<float>(x + sc * cell + cell / 2);
    // 脚底落在格子中央，史莱姆比人物矮一档，光圈略小；跳跃时整体上移 hopPx
    const float footY = static_cast<float>(y + sr * cell + cell / 2) + 2.0f - hopPx;
    // 红色透明脚底光圈（两层），受伤时更亮更红
    DrawEllipse(cx, footY, cell * 0.36f, cell * 0.13f,
                Fade(Color{239, 68, 68, static_cast<unsigned char>(70 + 60 * hurtMix)}, a));
    DrawEllipse(cx, footY, cell * 0.23f, cell * 0.08f,
                Fade(Color{254, 202, 202, static_cast<unsigned char>(110 + 60 * hurtMix)}, a));

    if (!gSlimeOk) {  // 贴图缺失回退：一个红色圆点，保证机制可见
        DrawCircle(cx, footY - cell * 0.22f, cell * 0.28f,
                   Fade(Color{56, 189, 248, 255}, a));
        return;
    }
    const int cols = 3;
    const float fw = static_cast<float>(gSlimeTex.width) / cols;   // 48
    const float fh = static_cast<float>(gSlimeTex.height) / 4.0f;  // 48
    const int row = std::max(0, std::min(3, facing));
    const int col = std::max(0, std::min(cols - 1, frame));
    const Rectangle src{col * fw, row * fh, fw, fh};
    // 史莱姆比人物矮：按帧宽等比缩放，高度取贴图的 0.8 倍，脚底对齐 footY
    const float scale = static_cast<float>(cell) / fh;
    const float w = fw * scale;
    const float h = fh * scale * 0.82f;
    const Rectangle dst{cx - w / 2.0f, footY - h, w, h};
    Color tint = Fade(WHITE, a);
    if (hurtMix > 0.0f) {  // 受伤发红：向红色叠加
        tint = Fade(Color{255,
                          static_cast<unsigned char>(255 - 160 * hurtMix),
                          static_cast<unsigned char>(255 - 160 * hurtMix), 255}, a);
    }
    DrawTexturePro(gSlimeTex, src, dst, Vector2{0.0f, 0.0f}, 0.0f, tint);
}

// 1.3.0：史莱姆掉进岩浆后的死亡消散——白色粒子从中心向外飘散并淡出。
// progress 0..1；用确定性的角度/速度分布，避免每帧闪烁。
void uiDrawSlimeDeath(int px, int py, float progress) {
    const float t = std::max(0.0f, std::min(1.0f, progress));
    if (t >= 1.0f) return;
    constexpr int N = 18;
    for (int i = 0; i < N; ++i) {
        const float ang = 6.2831853f * i / N + i * 0.37f;
        const float speed = 0.6f + (i % 5) * 0.22f;
        const float rad = (14.0f + speed * 46.0f) * t;   // 向外扩散
        const float dx = std::cos(ang) * rad;
        const float dy = std::sin(ang) * rad - 24.0f * t * t;  // 微微上飘
        const float sz = 6.0f * (1.0f - t) + 2.0f;
        const unsigned char al = static_cast<unsigned char>(230 * (1.0f - t));
        DrawCircle(static_cast<int>(px + dx), static_cast<int>(py + dy), sz,
                   Color{255, 255, 255, al});
    }
}

// 1.3.4：胜利颜文字矢量绘制——按参考截图精确收小两侧「手」与右弧：
// 参考图手的竖线只有约 16px 高（上一版约 31px），右弧短且紧贴右手。
// 圆眼与下半圆大笑嘴保持不变。
float uiCheerFaceWidth() { return 74.0f; }

void uiDrawCheerFace(float cx, float cy, Color c) {
    const float T = 2.0f;  // 线条粗细

    // 1.3.5：两只手做成完全一样的形状（都用原来左手的「」形：竖线在右、横脚向左）。
    // 左手往右移一点贴近脸；右手照搬左手形状放到右侧；原来的右弧保留。
    DrawRectangle(cx - 27, cy - 5, T, 11, c);   // 左手竖线（右移 4px）
    DrawRectangle(cx - 32, cy + 4, 5, T, c);    // 左手横脚
    DrawRectangle(cx + 32, cy - 5, T, 11, c);   // 右手竖线（与左手同形）
    DrawRectangle(cx + 27, cy + 4, 5, T, c);    // 右手横脚（与左手同形）

    // 圆眼（对应原表情的 ˙ ˙）
    DrawCircle(cx - 8, cy - 3, 1.8f, c);
    DrawCircle(cx + 8, cy - 3, 1.8f, c);

    // 大笑嘴：下半圆填充，开口向上、幅度饱满但不夸张
    DrawCircleSector(Vector2{cx, cy + 1}, 7.5f, 0.0f, 180.0f, 14, c);

    // 右侧弧线 )：保留原来的短弧（高度约 12px）
    DrawLine(cx + 17, cy - 6, cx + 19, cy - 2, c);
    DrawLine(cx + 19, cy - 2, cx + 19, cy + 2, c);
    DrawLine(cx + 19, cy + 2, cx + 17, cy + 5, c);
}
