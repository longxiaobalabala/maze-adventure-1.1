#include "game.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <random>
#include <string>

namespace {
constexpr float HINT_DUR = 0.16f;  // 自动巡回每步间隔

// 1.2.8 / 1.2.9：三难度 × 5 张地图的纯色背景色卡。
//   原则：每个难度内部保持同一色系，5 张之间做同色系梯度；三档难度之间拉开整体氛围。
//   1.2.9：按反馈把同组跨度和缓加大，让 5 秒轮换的背景变化更可感知；
//         同时严格守住明暗分界——简单/中等亮度 >0.75（深字）、困难 <0.4（浅字），
//         字色不会因地图轮换跨过阈值而跳变。
//   简单=浅蓝青（放松自在）：浅天蓝→浅湖蓝→浅薄荷→浅青绿→浅青灰，文字统一深色。
//   中等=暖橙棕（长河落日圆）：柔沙→浅杏→蜜桃→陶土→暖棕，文字统一深色。
//   困难=深红（大敌当前）：暗红→酒红→深红→砖红→绛红，文字统一浅色。
const Color kBgPalette[3][MAPS_PER_DIFF] = {
    { Color{194, 224, 250, 255},  // #C2E0FA 浅天蓝
      Color{192, 232, 246, 255},  // #C0E8F6 浅湖蓝
      Color{196, 240, 230, 255},  // #C4F0E6 浅薄荷
      Color{212, 244, 220, 255},  // #D4F4DC 浅青绿
      Color{226, 242, 228, 255} },// #E2F2E4 浅青灰
    { Color{252, 232, 204, 255},  // #FCE8CC 柔沙
      Color{249, 220, 186, 255},  // #F9DCBA 浅杏
      Color{246, 208, 166, 255},  // #F6D0A6 蜜桃
      Color{242, 196, 150, 255},  // #F2C496 陶土
      Color{238, 186, 138, 255} },// #EEBA8A 暖棕
    { Color{104, 22, 30, 255},    // #68161E 暗红
      Color{122, 28, 36, 255},    // #7A1C24 酒红
      Color{140, 36, 44, 255},    // #8C242C 深红
      Color{158, 42, 50, 255},    // #9E2A32 砖红
      Color{176, 50, 56, 255} },  // #B03238 绛红
};

Color lerpColor(Color a, Color b, float t) {
    t = std::max(0.0f, std::min(1.0f, t));
    return Color{
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        255};
}

float lerpF(float a, float b, float t) { return a + (b - a) * std::max(0.0f, std::min(1.0f, t)); }

// 1.2.8：明暗权重（连续而非布尔阈值）。背景渐变跨过明暗分界时，
// 字色/控件色随权重平滑过渡，不会瞬间深→浅硬跳。lum 低(深底)→0，高(浅底)→1，
// 中间用 smoothstep 平滑。
// 1.2.10：区间由 [0.40,0.75] 收窄为 [0.38,0.62]。浅底深字、深底浅字两条
// 相反渐变必在中途相交（撞色点数学上无法消除），收窄后把低对比窗口从 11 帧
// 压到约 7 帧，切换更利落；同时守住分组安全：困难最亮 0.347<0.38、简单/中等
// 最暗 0.855/0.769>0.62，组内切图不会误触发明暗翻转。
float lightnessWeight(Color c) {
    const float lum = (0.299f * c.r + 0.587f * c.g + 0.114f * c.b) / 255.0f;
    float t = std::max(0.0f, std::min(1.0f, (lum - 0.38f) / 0.24f));
    return t * t * (3.0f - 2.0f * t);  // smoothstep
}

// 1.2.8：文字色从背景派生，保留背景色相；深底→浅字、浅底→深字，按权重连续混合。
Color inkStrong(Color bg) {
    const float w = lightnessWeight(bg);
    return lerpColor(lerpColor(bg, Color{255, 255, 255, 255}, 0.90f),
                     lerpColor(bg, Color{15, 23, 42, 255}, 0.90f), w);
}
Color inkMid(Color bg) {
    const float w = lightnessWeight(bg);
    return lerpColor(lerpColor(bg, Color{255, 255, 255, 255}, 0.70f),
                     lerpColor(bg, Color{15, 23, 42, 255}, 0.74f), w);
}
Color inkWeak(Color bg) {
    const float w = lightnessWeight(bg);
    return lerpColor(lerpColor(bg, Color{255, 255, 255, 255}, 0.50f),
                     lerpColor(bg, Color{15, 23, 42, 255}, 0.60f), w);
}
Color inkLine(Color bg) {
    const float w = lightnessWeight(bg);
    return lerpColor(lerpColor(bg, Color{255, 255, 255, 255}, 0.26f),
                     lerpColor(bg, Color{15, 23, 42, 255}, 0.42f), w);
}

// 1.2.8：控件配色从当前背景派生同色系版本，深/浅两套按权重连续混合，
// 卡片与背景同源、切换时无跳变。强调色统一用蓝。
Color cardBg(Color bg, bool active, bool hov) {
    const Color white{255, 255, 255, 255};
    const float w = lightnessWeight(bg);
    if (active) {
        Color dark  = hov ? lerpColor(bg, white, 0.30f) : lerpColor(bg, white, 0.22f);
        Color light = hov ? lerpColor(bg, white, 0.55f) : lerpColor(bg, white, 0.42f);
        return lerpColor(dark, light, w);
    }
    if (hov)    return lerpColor(bg, white, lerpF(0.26f, 0.66f, w));
    return lerpColor(bg, white, lerpF(0.12f, 0.38f, w));
}
Color cardBd(Color bg, bool active, bool hov) {
    if (active || hov) return theme::T_BLUE;
    const float w = lightnessWeight(bg);
    return lerpColor(lerpColor(bg, Color{255, 255, 255, 255}, 0.24f),
                     lerpColor(bg, Color{30, 41, 59, 255}, 0.28f), w);
}
Color cardFg(Color bg, bool active, bool hov) {
    const Color base = inkMid(bg);
    return (active || hov) ? lerpColor(base, theme::T_BLUE, 0.45f) : base;
}
Color cardSub(Color bg) { return inkWeak(bg); }

// 1.2.8：强调色从背景派生（深底→提亮版、浅底→加深版），保留背景色相。
// 用于方向键高亮等交互反馈，避免固定蓝色在红/暖背景上突兀。
Color accentColor(Color bg) {
    const float w = lightnessWeight(bg);
    const Color lightAccent = lerpColor(bg, Color{15, 23, 42, 255}, 0.72f);   // 浅底→深色强调
    const Color darkAccent  = lerpColor(bg, Color{255, 255, 255, 255}, 0.62f); // 深底→亮色强调
    return lerpColor(darkAccent, lightAccent, w);
}

// 1.2.8：游戏内信息面板同样从背景派生，与背景同源、连续过渡
Color panelBg(Color bg) {
    const float w = lightnessWeight(bg);
    return lerpColor(bg, Color{255, 255, 255, 255}, lerpF(0.10f, 0.42f, w));
}
Color panelBd(Color bg) {
    const float w = lightnessWeight(bg);
    return lerpColor(lerpColor(bg, Color{255, 255, 255, 255}, 0.22f),
                     lerpColor(bg, Color{30, 41, 59, 255}, 0.28f), w);
}
Color trackBg(Color bg) {
    const float w = lightnessWeight(bg);
    return lerpColor(lerpColor(bg, Color{255, 255, 255, 255}, 0.10f),
                     lerpColor(bg, Color{30, 41, 59, 255}, 0.14f), w);
}

// 1.2.6：移动方向 → 精灵图行（0 正面/下、1 左、2 右、3 背面/上）
int facingOf(int dr, int dc) {
    if (dr < 0) return 3;  // 上 → 背面
    if (dr > 0) return 0;  // 下 → 正面
    if (dc < 0) return 1;  // 左
    return 2;              // 右
}

// BFS 最短路径（无权重，与 UI 原型的路径提示一致）
std::vector<std::pair<int, int>> bfsPath(const Maze& m, int sr, int sc) {
    std::vector<std::pair<int, int>> path;
    if (sr < 0 || sc < 0 || sr >= m.rows || sc >= m.cols) return path;
    const int goal = m.er * m.cols + m.ec;
    const int total = m.rows * m.cols;
    std::vector<int> pre(total, -2);
    std::deque<int> q;
    q.push_back(sr * m.cols + sc);
    pre[sr * m.cols + sc] = -1;
    const int dr[4] = {1, -1, 0, 0}, dc[4] = {0, 0, 1, -1};
    while (!q.empty()) {
        const int cur = q.front(); q.pop_front();
        if (cur == goal) break;
        const int r = cur / m.cols, c = cur % m.cols;
        for (int k = 0; k < 4; ++k) {
            const int nr = r + dr[k], nc = c + dc[k];
            if (nr < 0 || nc < 0 || nr >= m.rows || nc >= m.cols) continue;
            if (m.cell[nr][nc] == 1) continue;
            const int ni = nr * m.cols + nc;
            if (pre[ni] != -2) continue;
            pre[ni] = cur;
            q.push_back(ni);
        }
    }
    if (pre[goal] == -2) return path;
    for (int cur = goal; cur != -1; cur = pre[cur])
        path.push_back(std::make_pair(cur / m.cols, cur % m.cols));
    std::reverse(path.begin(), path.end());
    return path;
}

// 1.3.0：BFS 最短路径（史莱姆用）——从 (sr,sc) 到任意目标 (tr,tc)，只避墙。
// 与路径提示同一套逻辑，只是终点改为玩家所在格。
std::vector<std::pair<int, int>> bfsTo(const Maze& m, int sr, int sc, int tr, int tc) {
    std::vector<std::pair<int, int>> path;
    if (sr < 0 || sc < 0 || tr < 0 || tc < 0 ||
        sr >= m.rows || sc >= m.cols || tr >= m.rows || tc >= m.cols) return path;
    const int goal = tr * m.cols + tc;
    const int total = m.rows * m.cols;
    std::vector<int> pre(total, -2);
    std::deque<int> q;
    q.push_back(sr * m.cols + sc);
    pre[sr * m.cols + sc] = -1;
    const int dr[4] = {1, -1, 0, 0}, dc[4] = {0, 0, 1, -1};
    while (!q.empty()) {
        const int cur = q.front(); q.pop_front();
        if (cur == goal) break;
        const int r = cur / m.cols, c = cur % m.cols;
        for (int k = 0; k < 4; ++k) {
            const int nr = r + dr[k], nc = c + dc[k];
            if (nr < 0 || nc < 0 || nr >= m.rows || nc >= m.cols) continue;
            if (m.cell[nr][nc] == 1) continue;
            const int ni = nr * m.cols + nc;
            if (pre[ni] != -2) continue;
            pre[ni] = cur;
            q.push_back(ni);
        }
    }
    if (pre[goal] == -2) return path;
    for (int cur = goal; cur != -1; cur = pre[cur])
        path.push_back(std::make_pair(cur / m.cols, cur % m.cols));
    std::reverse(path.begin(), path.end());
    return path;
}
}  // namespace

Game::Game() {
    uiLoadFont();
    initMapPool();
    maze = preview[0];
    // 1.2.8：背景色初始化为当前难度当前地图对应色（ launching 即主题色，不再有藏青）
    bgColor = bgColorFor(diff, mapOrder[diff][mapCursor[diff]]);
    bgFrom = bgTo = bgColor;
    bgBlend = 1.0f;
    bgLight = isLightColor(bgColor);
    resetRun();
}

// ==================== 1.2.5 地图轮换 ====================

void Game::shuffleOrder(int d) {
    // 用当前时间做种子，保证每次重新洗牌的结果不同（随机但不重复）
    static std::mt19937 rng(static_cast<unsigned int>(std::time(nullptr)) ^
                            static_cast<unsigned int>(GetTime() * 1000.0f));
    for (int i = 0; i < MAPS_PER_DIFF; ++i) mapOrder[d][i] = i;
    std::shuffle(mapOrder[d], mapOrder[d] + MAPS_PER_DIFF, rng);
    mapCursor[d] = 0;
}

void Game::initMapPool() {
    for (int d = 0; d < 3; ++d) {
        for (int n = 1; n <= MAPS_PER_DIFF; ++n) {
            const std::string p = locate(mapPath(d, n));
            if (p.empty() || !loadMaze(p, mapPool[d][n - 1])) {
                // 文件缺失时用程序化迷宫兜底，保证仍可游玩
                mapPool[d][n - 1] = generateMaze(d);
            }
        }
        shuffleOrder(d);
        rotationTimer[d] = 0.0f;
        rotationAlpha[d] = 1.0f;
        rotationPhase[d] = 0;
        preview[d] = mapPool[d][mapOrder[d][0]];
    }
}

void Game::advanceMap(int d) {
    ++mapCursor[d];
    if (mapCursor[d] >= MAPS_PER_DIFF) {
        // 五张全部展示过一遍，重新洗牌随机选一张开始下一轮
        shuffleOrder(d);
    }
    preview[d] = mapPool[d][mapOrder[d][mapCursor[d]]];
    // 1.2.8：当前难度的地图换了 → 背景色跟随渐变到新地图对应色
    if (d == diff) refreshBgTarget();
}

void Game::updateRotation(float dt) {
    if (scene != Scene::Menu) return;
    for (int d = 0; d < 3; ++d) {
        rotationTimer[d] += dt;
        if (rotationPhase[d] == 0) {
            // 停留 5 秒：编号与迷宫都不透明
            rotationAlpha[d] = 1.0f;
            if (rotationTimer[d] >= MAP_HOLD_SEC) {
                rotationPhase[d] = 1;
                rotationTimer[d] = 0.0f;
            }
        } else if (rotationPhase[d] == 1) {
            // 淡出：迷宫 + 编号同步渐隐
            rotationAlpha[d] = 1.0f - std::min(1.0f, rotationTimer[d] / MAP_FADE_SEC);
            if (rotationTimer[d] >= MAP_FADE_SEC) {
                advanceMap(d);  // 换到下一张（洗牌序列保证不重复）
                rotationPhase[d] = 2;
                rotationTimer[d] = 0.0f;
            }
        } else {
            // 淡入：新地图 + 新编号同步渐显
            rotationAlpha[d] = std::min(1.0f, rotationTimer[d] / MAP_FADE_SEC);
            if (rotationTimer[d] >= MAP_FADE_SEC) {
                rotationPhase[d] = 0;
                rotationTimer[d] = 0.0f;
                rotationAlpha[d] = 1.0f;
            }
        }
    }
}

// ==================== 1.2.8 动态背景色 ====================

Color Game::bgColorFor(int d, int mapIdx) {
    const int i = std::max(0, std::min(MAPS_PER_DIFF - 1, mapIdx));
    return kBgPalette[std::max(0, std::min(2, d))][i];
}

bool Game::isLightColor(Color c) {
    // 感知亮度（sRGB 加权），>0.62 视为浅底 → 背景上文字用深色
    const float lum = (0.299f * c.r + 0.587f * c.g + 0.114f * c.b) / 255.0f;
    return lum > 0.62f;
}

void Game::refreshBgTarget() {
    // 以当前渐变值为起点，平滑过渡到新目标；不经过藏青色
    bgFrom = bgColor;
    bgTo = bgColorFor(diff, mapOrder[diff][mapCursor[diff]]);
    bgBlend = 0.0f;
}

void Game::updateBackground(float dt) {
    if (bgBlend < 1.0f) {
        bgBlend = std::min(1.0f, bgBlend + dt / BG_FADE_SEC);
        // 缓入缓出，过渡更柔和
        const float t = bgBlend;
        const float e = t < 0.5f ? 2.0f * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 2.0f) / 2.0f;
        bgColor = lerpColor(bgFrom, bgTo, e);
    }
    bgLight = isLightColor(bgColor);
}

void Game::showToast(const std::string& msg) {
    toast = msg;
    toastTimer = 2.0f;
}

// ==================== 状态切换 ====================

// 1.3.0：史莱姆初始化——仅困难模式启用，出生在地图右上角最近的可走格。
void Game::initSlime() {
    slimeOn = (diff == 2);
    slimeAwake = false;
    slimeWakeMoves = 0;
    slimeJustAwakeNarr = false;
    slimeConfused = 0;
    slimeConfuseTimer = 0.0f;
    slimeAlertTimer = 0.0f;
    slimeDying = false;
    slimeDeathTimer = 0.0f;
    slimeDead = false;
    slimeFacing = 0;
    slimeFrame = 0;
    slimeAnimTimer = 0.0f;
    loseCause = 0;
    loseLine.clear();
    narration.clear();
    narrationTimer = 0.0f;
    if (!slimeOn) return;
    // 从右上角 (0, cols-1) 起，按离右上角距离找最近的可走格
    int best = -1, bestD = 1 << 30;
    for (int r = 0; r < maze.rows; ++r) {
        for (int c = 0; c < maze.cols; ++c) {
            if (!walkable(maze, r, c)) continue;
            const int d = r + (maze.cols - 1 - c);  // 曼哈顿距离到右上角
            if (d < bestD) { bestD = d; best = r * maze.cols + c; }
        }
    }
    if (best < 0) { slimeR = maze.sr; slimeC = maze.sc; return; }
    slimeR = best / maze.cols;
    slimeC = best % maze.cols;
}

void Game::resetRun() {
    pr = maze.sr; pc = maze.sc;
    steps = 0;
    lavaHits = 0;
    showPath = false;
    won = false; lost = false;
    demo = false;
    demoTimer = 0.0f;
    cooldown = 0.0f;
    lastStepSlow = false;
    // 1.2.6：人物回到正面站立帧
    heroFacing = 0;
    heroFrame = 0;
    heroAnimTimer = 0.0f;
    heroWalking = false;
    optimal = bfsSteps(maze, pr, pc);
    trail.clear();
    playerPath.clear();
    playerPath.push_back(std::make_pair(pr, pc));
    // 1.3.0：重置时同步重置史莱姆（困难模式启用）
    initSlime();
}

void Game::setDiff(int d) {
    if (d < 0 || d > 2) return;
    diff = d;
    // 1.2.5：切换难度直接使用该难度当前轮换到的预览地图
    maze = preview[diff];
    // 1.2.8：切换难度 → 背景色渐变到该难度当前地图对应色
    refreshBgTarget();
    resetRun();
}

void Game::startGame() {
    // 1.2.5：开始挑战后游玩的地图与主页当前展示的地图一致
    maze = preview[diff];
    resetRun();
    scene = Scene::Play;
    showSettings = false;
    showHelp = false;
}

void Game::goHome() {
    scene = Scene::Menu;
    showSettings = false;
    showHelp = false;
    demo = false;
    won = lost = false;
    // 1.2.5：回主页后继续当前轮换序列，不重新生成地图
}

void Game::finish(bool win) {
    won = win;
    lost = !win;
    demo = false;
    // 1.3.0：失败提示词按原因确定（进入结算时锁定，避免重绘跳变）
    if (!win) {
        static const char* kSlimeLines[2] = {
            "你竟然不敌一只史莱姆Σ( ° △ °|||)︴！？？",
            "你在与史莱姆的搏斗中不幸牺牲(Ｔ▽Ｔ)",
        };
        if (loseCause == 1) {
            // 史莱姆：随机取一条
            static std::mt19937 rng(static_cast<unsigned int>(std::time(nullptr)) ^
                                    static_cast<unsigned int>(GetTime() * 1000.0f));
            loseLine = kSlimeLines[rng() % 2];
        } else {
            // 两次踩岩浆
            loseLine = "你试图在岩浆里游泳！！！(╯°Д°)╯ ┻━┻";
        }
    }
    if (win && (bestSteps[diff] == 0 || steps < bestSteps[diff])) {
        bestSteps[diff] = steps;
        showToast("新纪录！最佳 " + std::to_string(steps) + " 步");
    }
}

void Game::toggleHint() {
    showPath = !showPath;
    showToast(showPath ? "已显示最短路线" : "已关闭路径提示");
}

// ==================== 1.3.0：史莱姆机制 ====================

bool Game::slimeNextToward(int tr, int tc, int& nr, int& nc) const {
    const auto path = bfsTo(maze, slimeR, slimeC, tr, tc);
    if (path.size() < 2) return false;  // 已在目标格或无路
    nr = path[1].first;
    nc = path[1].second;
    return true;
}

void Game::showNarration(const std::string& text, bool follow, int px, int py) {
    narration = text;
    narrationTimer = NARRATION_SEC;
    narrationFollow = follow;
    narrationX = px;
    narrationY = py;
}

// 史莱姆走一步：沿到玩家的最短路径。每步都重新计算路径（每动一次修正一次）。
void Game::slimeStep() {
    int nr = slimeR, nc = slimeC;
    if (!slimeNextToward(pr, pc, nr, nc)) return;
    // 朝向：与人物一致（上背面/下正面/左/右）
    const int dr = nr - slimeR, dc = nc - slimeC;
    slimeFacing = (dr < 0) ? 3 : (dr > 0) ? 0 : (dc < 0) ? 1 : 2;
    slimeR = nr; slimeC = nc;
    slimeFrame = (slimeFrame + 1) % WALK_FRAMES;

    // 走到玩家格 → 相撞判负
    if (slimeR == pr && slimeC == pc) {
        loseCause = 1;  // 被史莱姆抓到
        finish(false);
        return;
    }
    // 走到岩浆格 → 受伤红闪 + 跳跃 + 白粒子消散，然后死亡
    if (maze.cell[slimeR][slimeC] == 3) {
        slimeDying = true;
        slimeDeathTimer = 0.0f;
        slimeDeathPx = MAZE_X + slimeC * TILE + TILE / 2;
        slimeDeathPy = MAZE_Y + slimeR * TILE + TILE / 2;
        showNarration("史莱姆试图在岩浆里游泳...", false,
                      slimeDeathPx - 130, slimeDeathPy - 70);
    }
}

// 玩家成功移动一步后调用：驱动唤醒、追踪、丢失目标、旁白。
void Game::onPlayerMoved(bool intoGrass) {
    if (!slimeOn || slimeDead || slimeDying || won || lost) return;

    // 玩家主动走进史莱姆所在格 → 相撞判负
    if (slimeAwake && pr == slimeR && pc == slimeC) {
        loseCause = 1;
        finish(false);
        return;
    }

    // 首次移动：在玩家周边播 3 秒旁白提示
    if (!slimeJustAwakeNarr) {
        slimeJustAwakeNarr = true;
        showNarration("五步之后，人畜无害的史莱姆将向你发起冲锋！", true);
    }

    // 唤醒计数（无论是否已激活都累加，激活后无副作用）
    if (!slimeAwake) {
        ++slimeWakeMoves;
        if (slimeWakeMoves >= SLIME_WAKE_MOVES) slimeAwake = true;
        return;  // 唤醒前史莱姆不动
    }

    // 已激活：玩家踏入草丛 → 史莱姆丢失目标，左顾右盼 2 秒
    if (intoGrass) {
        slimeConfused = 1;
        slimeConfuseTimer = SLIME_CONFUSE_SEC;
        slimeAlertTimer = 0.0f;
        return;  // 困惑期间不移动
    }

    // 玩家不在草丛：若处于困惑态则结束困惑、显示 ！！ 后恢复追踪
    if (slimeConfused == 1) {
        slimeConfused = 0;
        slimeAlertTimer = SLIME_ALERT_SEC;
    }
    slimeStep();
}

void Game::tryMove(int dr, int dc) {
    if (won || lost || showSettings || showHelp || demo) return;
    // 1.2.6：人物朝移动方向转身（点击方向键按钮移动时也生效）
    heroFacing = facingOf(dr, dc);
    const int nr = pr + dr, nc = pc + dc;
    if (nr < 0 || nc < 0 || nr >= maze.rows || nc >= maze.cols) return;
    int v = maze.cell[nr][nc];
    if (v == 1) { showToast("前方是砖墙"); cooldown = 0.08f; return; }

    const bool grass = (v == 2);
    if (v == -1) v = 0;
    if (v == -2) v = 0;
    pr = nr; pc = nc;
    steps += (v == 2) ? 2 : (v == 3 ? 3 : 1);
    trail.push_back(std::make_pair(pr, pc));
    playerPath.push_back(std::make_pair(pr, pc));
    lastStepSlow = grass;
    cooldownMax = stepDuration(maze, nr, nc, nr, nc);
    cooldown = cooldownMax;

    if (grass) showToast("草丛减速 +2 步");
    if (v == 3) {
        ++lavaHits;
        if (lavaHits >= 2) { loseCause = 0; finish(false); return; }
        showToast("踩到熔岩！再踩一次就失败");
    }
    if (pr == maze.er && pc == maze.ec) { finish(true); return; }
    // 1.3.0：玩家移动成功后驱动史莱姆（唤醒/追踪/丢失目标/相撞判定）
    onPlayerMoved(grass);
}

void Game::runDemo(float dt) {
    if (!demo) return;
    demoTimer -= dt;
    if (demoTimer > 0.0f) return;
    demoTimer = HINT_DUR;
    const auto path = bfsPath(maze, pr, pc);
    if (path.size() <= 1) { demo = false; return; }
    const auto nxt = path[1];
    // 1.2.6：自动巡回也让人物朝行进方向转身
    heroFacing = facingOf(nxt.first - pr, nxt.second - pc);
    pr = nxt.first; pc = nxt.second;
    ++steps;
    trail.push_back(std::make_pair(pr, pc));
    playerPath.push_back(std::make_pair(pr, pc));
    if (pr == maze.er && pc == maze.ec) { finish(true); return; }
    showPath = true;
}

// ==================== 更新 ====================

void Game::update(float dt) {
    if (toastTimer > 0.0f) toastTimer -= dt;
    if (narrationTimer > 0.0f) narrationTimer -= dt;

    // 1.2.5：主菜单地图轮换（停留 5 秒 → 淡出 → 换图 → 淡入），三个难度同时推进
    updateRotation(dt);

    // 1.2.8：背景色渐变驱动（跟随地图/难度切换，菜单与游戏内都持续推进）
    updateBackground(dt);

    // 1.2.4：方向键高亮渐隐。按住时持续点亮并重置尾巴；松开后按剩余时间渐隐，
    // 熄灭延长 KEY_GLOW_TAIL(0.25s)，避免瞬间熄灭闪眼。
    if (scene == Scene::Play && !showSettings && !showHelp && !won && !lost && !demo) {
        const int hd = heldDir();
        if (hd >= 0) { glowDir = hd; glowTimer = KEY_GLOW_TAIL; }
    }
    if (glowTimer > 0.0f) glowTimer = std::max(0.0f, glowTimer - dt);

    // 1.2.6：朝向 + 走路动画。朝向每帧直接跟随当前按住的方向键——
    // 不再依赖 tryMove 是否真正移动成功，避免移动冷却期/撞墙时换方向却
    // "卡"在旧方向（表现为人物贴图固定在某个方向）。松开后保留最后朝向。
    if (scene == Scene::Play && !showSettings && !showHelp && !won && !lost) {
        const int hd = heldDir();
        if (hd >= 0) {
            // heldDir: 0 上 / 1 左 / 2 下 / 3 右 → 精灵图行: 3 背面 / 1 左 / 0 正面 / 2 右
            static const int faceRow[4] = {3, 1, 0, 2};
            heroFacing = faceRow[hd];
        }
        const bool moving = (hd >= 0) || demo;
        if (moving) {
            heroWalking = true;
            heroAnimTimer += dt;
            heroFrame = (static_cast<int>(heroAnimTimer / WALK_FRAME_SEC)) % WALK_FRAMES;
        } else if (heroWalking) {
            heroWalking = false;
            heroAnimTimer = 0.0f;
            heroFrame = 0;
        }
    }

    // 鼠标物理像素 -> 逻辑坐标（1.2.7：走动态视口，全屏下同样准确）
    const Vector2 mouse = uiMouseLogical();
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) handleClick(mouse);

    // ESC 关闭弹窗 / 返回
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (showSettings) showSettings = false;
        else if (showHelp) showHelp = false;
        else if (scene == Scene::Play) goHome();
        return;
    }
    if (showSettings || showHelp || won || lost) {
        if ((won || lost) && (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER))) {
            resetRun();
        }
        return;
    }

    if (scene == Scene::Menu) updateMenu(dt);
    else {
        updatePlay(dt);
        if (demo) runDemo(dt);
    }
}

void Game::updateMenu(float /*dt*/) {
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed('A')) setDiff((diff + 2) % 3);
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed('D')) setDiff((diff + 1) % 3);
    if (IsKeyPressed('1')) setDiff(0);
    if (IsKeyPressed('2')) setDiff(1);
    if (IsKeyPressed('3')) setDiff(2);
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) startGame();
}

int Game::heldDir() const {
    if (IsKeyDown(KEY_UP) || IsKeyDown('W')) return 0;
    if (IsKeyDown(KEY_LEFT) || IsKeyDown('A')) return 1;
    if (IsKeyDown(KEY_DOWN) || IsKeyDown('S')) return 2;
    if (IsKeyDown(KEY_RIGHT) || IsKeyDown('D')) return 3;
    return -1;
}

void Game::updatePlay(float dt) {
    if (IsKeyPressed('T')) toggleHint();
    if (IsKeyPressed('R')) { resetRun(); showToast("已回到起点"); }
    if (demo) return;

    // 1.3.0：史莱姆相关计时（困惑左顾右盼、！！提示、死亡消散动画、走路帧）
    if (slimeOn) {
        slimeAnimTimer += dt;
        if (slimeAnimTimer >= WALK_FRAME_SEC) {
            slimeAnimTimer -= WALK_FRAME_SEC;
            if (slimeAwake && !slimeDying && !slimeDead && slimeConfused == 0)
                slimeFrame = (slimeFrame + 1) % WALK_FRAMES;
        }
        if (slimeConfused == 1) {
            slimeConfuseTimer -= dt;
            if (slimeConfuseTimer <= 0.0f) {
                slimeConfused = 0;
                // 2 秒后玩家若已不在草丛 → 显示 ！！ 并恢复追踪
                const bool onGrass = maze.cell[pr][pc] == 2;
                if (!onGrass) { slimeAlertTimer = SLIME_ALERT_SEC; }
                else { slimeConfused = 1; slimeConfuseTimer = SLIME_CONFUSE_SEC; }
            }
        }
        if (slimeAlertTimer > 0.0f) slimeAlertTimer -= dt;
        if (slimeDying) {
            slimeDeathTimer += dt;
            if (slimeDeathTimer >= SLIME_DEATH_SEC) { slimeDying = false; slimeDead = true; }
        }
    }

    const int dir = heldDir();
    if (dir < 0) { cooldown = 0.0f; return; }
    cooldown -= dt;
    if (cooldown > 0.0f) return;
    const int dr[4] = {-1, 0, 1, 0}, dc[4] = {0, -1, 0, 1};
    tryMove(dr[dir], dc[dir]);
}

// ==================== 按钮矩形 ====================

Rectangle Game::diffCardRect(int i) const {
    // 1.2.3：左侧文字区整体上移，卡片随之上移
    const float w = 210, h = 124, gap = 8;
    const float x0 = 48;
    return Rectangle{x0 + i * (w + gap), 280, w, h};
}
Rectangle Game::startBtnRect() const {
    // 1.2.2：删掉「参数设置」后，开始按钮移到左半区正中并加宽；1.2.3 随文字区上移
    return Rectangle{231, 424, 280, 64};
}
Rectangle Game::navBtnRect(int i) const { return Rectangle{float(860 + i * 92), 10, 86, 44}; }
Rectangle Game::moveBtnRect(int dir) const {
    // 1.2.3：右信息栏缩小（x=664..1104，中心 884），方向键区随之居中
    switch (dir) {
        case 0: return Rectangle{846, 460, 76, 64};  // W 上
        case 1: return Rectangle{762, 532, 76, 64};  // A 左
        case 2: return Rectangle{846, 532, 76, 64};  // S 下
        default:return Rectangle{930, 532, 76, 64};  // D 右
    }
}
Rectangle Game::actionBtnRect(int i) const {
    // 1.2.3：右栏缩窄后底部两按钮重新居中（中心 884）
    return Rectangle{float(678 + i * 216), 630, 196, 56};
}
Rectangle Game::overlayBtnRect(int which) const {
    // 1.2.1：帮助弹窗优先判定，避免在主菜单打开帮助时关闭按钮
    // 错误地使用设置弹窗的按钮矩形（此前导致帮助弹窗关闭点不动）
    if (showHelp) return Rectangle{760, 88, 80, 48};  // 帮助弹窗内部右上角关闭按钮
    if (showSettings || scene == Scene::Menu) {
        switch (which) {
            case 0: return Rectangle{300, 200, 172, 56};   // 简单
            case 1: return Rectangle{488, 200, 172, 56};   // 中等
            case 2: return Rectangle{676, 200, 172, 56};   // 困难
            case 3: return Rectangle{300, 316, 548, 56};   // 路径提示
            case 4: return Rectangle{300, 476, 268, 52};   // 自动巡回
            case 5: return Rectangle{580, 476, 268, 52};   // 返回主页
            case 6: return Rectangle{300, 544, 548, 52};   // 重新开始
            case 7: return Rectangle{740, 60, 120, 48};    // 关闭
        }
    }
    switch (which) {
        case 0: return Rectangle{400, 440, 352, 60};  // 再玩一次
        default:return Rectangle{400, 516, 352, 56}; // 返回主菜单
    }
}

void Game::handleClick(Vector2 mouse) {
    // 弹窗优先
    if (showHelp) {
        if (CheckCollisionPointRec(mouse, overlayBtnRect(0))) showHelp = false;
        return;
    }
    if (showSettings) {
        for (int i = 0; i < 3; ++i)
            if (CheckCollisionPointRec(mouse, overlayBtnRect(i))) { setDiff(i); return; }
        if (CheckCollisionPointRec(mouse, overlayBtnRect(3))) { toggleHint(); return; }
        if (CheckCollisionPointRec(mouse, overlayBtnRect(4))) {
            showSettings = false; demo = true; demoTimer = 0.0f;
            if (scene != Scene::Play) startGame();
            showToast("沿最短路线自动巡回"); return;
        }
        if (CheckCollisionPointRec(mouse, overlayBtnRect(5))) { goHome(); return; }
        if (CheckCollisionPointRec(mouse, overlayBtnRect(6))) { resetRun(); showToast("已重新开始"); return; }
        if (CheckCollisionPointRec(mouse, overlayBtnRect(7))) { showSettings = false; return; }
        return;
    }
    if (won || lost) {
        if (CheckCollisionPointRec(mouse, overlayBtnRect(0))) { resetRun(); return; }
        if (CheckCollisionPointRec(mouse, overlayBtnRect(1))) { goHome(); return; }
        return;
    }

    // 顶栏按钮
    for (int i = 0; i < 3; ++i) {
        if (!CheckCollisionPointRec(mouse, navBtnRect(i))) continue;
        if (i == 0) showSettings = true;
        else if (i == 1) showHelp = true;
        else showToast("感谢反馈，我们会继续打磨细节");
        return;
    }

    if (scene == Scene::Menu) {
        for (int i = 0; i < 3; ++i)
            if (CheckCollisionPointRec(mouse, diffCardRect(i))) { setDiff(i); return; }
        if (CheckCollisionPointRec(mouse, startBtnRect())) { startGame(); return; }
        return;
    }

    // PLAY
    if (CheckCollisionPointRec(mouse, actionBtnRect(0))) { toggleHint(); return; }
    if (CheckCollisionPointRec(mouse, actionBtnRect(1))) { resetRun(); showToast("已回到起点"); return; }
    const int dirs[4][2] = {{-1, 0}, {0, -1}, {1, 0}, {0, 1}};
    for (int d = 0; d < 4; ++d)
        if (CheckCollisionPointRec(mouse, moveBtnRect(d))) {
            tryMove(dirs[d][0], dirs[d][1]); return;
        }
}

// ==================== 绘制 ====================

void Game::drawTopBar() {
    // 1.2.8：顶栏底色跟随主题背景；分隔线按明暗自适应
    DrawRectangle(0, 0, WIN_W, TOP, bgColor);
    DrawRectangle(0, TOP - 1, WIN_W, 1, inkLine(bgColor));
    // 1.2.3：移除顶栏左侧的图标 + 游戏名 + MENU/PLAY 徽章（与左侧主标题重复），
    // 顶栏只保留右侧的设置 / 帮助 / 反馈入口，画面更干净。
    const char* labels[3] = {"设置", "帮助", "反馈"};
    for (int i = 0; i < 3; ++i) {
        const Rectangle r = navBtnRect(i);
        const bool hov = uiHover(r);
        // 1.2.8：顶栏小按钮同样跟随背景明暗，浅底不再出现深色块
        uiPanel(r, cardBg(bgColor, false, hov), cardBd(bgColor, false, hov),
                8, hov ? 2 : 1);
        uiText(labels[i], r.x + r.width / 2, r.y + r.height / 2, 12,
               cardFg(bgColor, false, hov), true, true);
    }
}

void Game::drawMenu() {
    // 1.2.8：整屏背景为当前地图主题色（纯色、随地图渐变切换）
    DrawRectangle(0, 0, WIN_W, WIN_H, bgColor);
    drawTopBar();

    // 1.2.5：标语改为「以你的想法，选择心仪的地图，开始一段属于你的冒险！」
    // 1.2.8：直接画在背景上的文字按明暗自适应，浅底用深字保证可读
    uiText("迷宫大冒险", 48, 76, 44, inkStrong(bgColor));
    uiText("以你的想法，选择心仪的地图，", 48, 184, 14, inkMid(bgColor));
    // 1.3.0：标语第二行强调空格启动
    uiText("按下空格开始一段属于你的冒险！", 48, 224, 14, inkMid(bgColor));

    for (int i = 0; i < 3; ++i) {
        const Rectangle r = diffCardRect(i);
        const bool active = i == diff;
        const bool hov = uiHover(r);
        // 1.2.8：卡片配色跟随背景明暗，浅底用浅色卡片+深色文字，消除突兀深色块
        uiPanel(r, cardBg(bgColor, active, hov), cardBd(bgColor, active, hov),
                12, active || hov ? 2 : 1);
        // 1.2.3：去掉 EASY / MEDIUM / HARD 英文，中文标题上提
        uiText(kPresets[i].label, r.x + 14, r.y + 12, 18,
               cardFg(bgColor, active, hov));
        // 1.2.3：副标题去掉间隔号；1.3.0：困难新增第三行「史莱姆来袭」
        const std::string sub(kPresets[i].sub);
        size_t begin = 0;
        int line = 0;
        while (begin <= sub.size() && line < 3) {
            const size_t end = sub.find('\n', begin);
            const std::string part = sub.substr(begin, end == std::string::npos ? std::string::npos : end - begin);
            uiText(part.c_str(), r.x + 12, r.y + 58 + line * 22, 10, cardSub(bgColor));
            ++line;
            if (end == std::string::npos) break;
            begin = end + 1;
        }
        if (active) DrawCircle(r.x + r.width - 18, r.y + 18, 4, theme::T_BLUE);
    }

    // 1.2.2：删掉与右上角重合的「参数设置」，开始按钮居中；1.2.3 去掉英文 Enter 提示
    uiButton(startBtnRect(), "开始挑战", true, 15, true, true, bgColor);
    uiText("← → 切换难度 · 1 / 2 / 3 直选 · Enter 开始", 48, 524, 11, inkWeak(bgColor));

    // 1.2.8：三列统计加入从背景派生的浅色卡片，与难度卡片风格统一
    const int bx[3] = {48, 256, 464};
    const char* bk[3] = {"最佳步数", "地图编号", "当前难度"};
    // 1.2.5：地图编号 = 当前轮换到的同组第几张 / 5，随地图一起淡入淡出
    const std::string mapTag = "#" + std::to_string(mapOrder[diff][mapCursor[diff]] + 1) + " / 5";
    for (int i = 0; i < 3; ++i) {
        const Rectangle card{static_cast<float>(bx[i] - 12), 558.0f, 184.0f, 76.0f};
        uiPanel(card, cardBg(bgColor, false, false), cardBd(bgColor, false, false), 12, 1);
        uiText(bk[i], bx[i], 570, 12, inkWeak(bgColor));
        const std::string val = i == 0 ? (bestSteps[diff] ? std::to_string(bestSteps[diff]) : "—")
                              : i == 1 ? mapTag : kPresets[diff].label;
        // 1.2.8：背景上文字按明暗自适应；地图编号随地图淡入淡出
        const Color vc = (i == 1) ? Fade(inkMid(bgColor), rotationAlpha[diff]) : inkMid(bgColor);
        uiText(val.c_str(), bx[i], 596, 20, vc);
    }

    // 1.2.5：彻底去掉预览区包裹面板的边框；地图与「当前地图 + 编号」同步渐变
    // 1.2.8：标题/编号按背景明暗自适应
    uiText("当前地图", 722, 92, 16, Fade(inkMid(bgColor), rotationAlpha[diff]));
    uiText(mapTag.c_str(), 1078, 92, 13, Fade(inkWeak(bgColor), rotationAlpha[diff]), true);
    uiDrawMaze(preview[diff], 724, 132, MAP_PREVIEW_CELL, -1, -1, false,
               {}, {}, true, rotationAlpha[diff]);

    drawToast();
    if (showSettings) drawSettings();
    if (showHelp) drawHelp();
}

void Game::drawPlay(float time) {
    // 1.2.8：进入游戏后背景色仍是当前地图对应的主题色（与主页一致）
    DrawRectangle(0, 0, WIN_W, WIN_H, bgColor);
    drawTopBar();

    // 1.2.3：去掉地图图层外的圆角大边框，地图直接放大展示
    std::vector<std::pair<int, int>> hint;
    if (showPath && !won && !lost) hint = bfsPath(maze, pr, pc);
    uiDrawMaze(maze, MAZE_X, MAZE_Y, TILE, pr, pc, true, trail, hint,
               false, 1.0f, heroFacing, heroFrame);
    if (lavaHits >= 1) {
        const float blink = 0.5f + 0.5f * std::sin(static_cast<float>(time) * 3.0f);
        DrawRectangleLinesEx(Rectangle{MAZE_X - 3, MAZE_Y - 3, TILE * 20 + 6.0f, TILE * 20 + 6.0f}, 3,
                             Fade(theme::T_RED, 0.25f + 0.25f * blink));
    }

    // 1.3.0：史莱姆（仅困难模式）
    if (slimeOn && !slimeDead) {
        float hurt = 0.0f, hop = 0.0f;
        if (slimeDying) {
            const float p = std::min(1.0f, slimeDeathTimer / SLIME_DEATH_SEC);
            hurt = p < 0.45f ? (p / 0.45f) : std::max(0.0f, 1.0f - (p - 0.45f) / 0.25f);
            // 向上跳一下：前 45% 抬升，之后回落
            hop = p < 0.45f ? (18.0f * (p / 0.45f)) : (18.0f * std::max(0.0f, 1.0f - (p - 0.45f) / 0.35f));
        }
        // 困惑左顾右盼：0.35 秒一轮在左/右/正面间切换，最后回正面
        int sFace = slimeFacing;
        if (slimeConfused == 1) {
            const float phase = std::fmod(SLIME_CONFUSE_SEC - slimeConfuseTimer, 1.05f);
            sFace = phase < 0.35f ? 1 : (phase < 0.70f ? 2 : 0);
        }
        uiDrawSlime(MAZE_X, MAZE_Y, TILE, slimeR, slimeC, sFace, slimeFrame, hurt, hop);
        // 状态标记：困惑时右上角 ？！；恢复追踪时左上角 ！！
        const int sx0 = MAZE_X + slimeC * TILE;
        const int sy0 = MAZE_Y + slimeR * TILE;
        if (slimeConfused == 1) {
            uiText("？！", sx0 + TILE - 2, sy0 - 6, 9, Color{255, 210, 90, 255}, true, true);
        } else if (slimeAlertTimer > 0.0f) {
            uiText("！！", sx0 + 4, sy0 - 6, 9, Color{239, 68, 68, 255}, true, true);
        }
        // 死亡消散白粒子
        if (slimeDying && slimeDeathTimer > SLIME_DEATH_SEC * 0.35f) {
            const float dp = (slimeDeathTimer / SLIME_DEATH_SEC - 0.35f) / 0.65f;
            uiDrawSlimeDeath(slimeDeathPx, slimeDeathPy - 10, dp);
        }
    }

    // 1.2.3：右栏缩窄，为地图腾出空间
    const float sx = 664, sw = 440;
    // 1.2.2：字号翻倍，三块信息面板重新分配高度
    // 1.2.8：信息面板配色随背景明暗自适应
    uiPanel(Rectangle{sx, 80, sw, 196}, panelBg(bgColor), panelBd(bgColor), 16, 1);
    uiText("Steps", sx + 20, 88, 11, inkWeak(bgColor));
    const std::string stepStr = std::to_string(steps);
    uiText(stepStr.c_str(), sx + 20, 112, 40, inkStrong(bgColor));
    uiText("步", sx + 20 + uiTextWidth(stepStr.c_str(), 40) + 8, 176, 13, inkWeak(bgColor));
    const std::string best = bestSteps[diff] ? std::to_string(bestSteps[diff]) : "—";
    uiText(("最佳 " + best).c_str(), sx + sw - 20, 176, 13, inkMid(bgColor), true);
    DrawRectangleRounded(Rectangle{sx + 20, 214, sw - 40, 10}, 6.0f / 40.0f, 8, trackBg(bgColor));
    DrawRectangleRounded(Rectangle{sx + 20, 214,
                             (sw - 40) * std::max(0.0f, std::min(1.0f,
                                 static_cast<float>(steps) / static_cast<float>(std::max(1, optimal)))), 10},
                         6.0f / 40.0f, 8, theme::T_BLUE);
    uiText(kPresets[diff].label, sx + 20, 234, 11, inkWeak(bgColor));
    // 1.2.5：游戏内编号与主页当前展示的地图一致
    const std::string playTag = "#" + std::to_string(mapOrder[diff][mapCursor[diff]] + 1) + " / 5";
    uiText(playTag.c_str(), sx + sw - 20, 234, 11, inkWeak(bgColor), true);

    uiPanel(Rectangle{sx, 286, sw, 120}, panelBg(bgColor), panelBd(bgColor), 16, 1);
    uiText("Lava", sx + 20, 294, 11, inkWeak(bgColor));
    uiText((std::to_string(lavaHits) + " / 2").c_str(), sx + sw - 20, 292, 16, inkMid(bgColor), true);
    for (int i = 0; i < 2; ++i) {
        DrawRectangleRounded(Rectangle{sx + 20 + i * 100, 336, 88, 12}, 6.0f / 40.0f, 8, trackBg(bgColor));
        if (i < lavaHits)
            DrawRectangleRounded(Rectangle{sx + 20 + i * 100, 336, 88, 12}, 6.0f / 40.0f, 8, theme::T_RED);
    }
    uiText("踩中两次熔岩判定失败。草丛会明显减速。", sx + 20, 358, 11, inkWeak(bgColor));

    uiPanel(Rectangle{sx, 416, sw, 288}, panelBg(bgColor), panelBd(bgColor), 16, 1);
    uiText("Move", sx + 20, 424, 11, inkWeak(bgColor));
    // 1.2.2：删除参考图1的「↑↓←→ / WASD」文字行；方向键改为 W/A/S/D 并居中
    const char* keys[4] = {"W", "A", "S", "D"};
    for (int d = 0; d < 4; ++d) {
        const Rectangle r = moveBtnRect(d);
        const bool hov = uiHover(r);
        // 1.2.4：亮度降低 + 熄灭延长 0.25 秒。按住时满亮，松开后按剩余时间渐隐。
        const bool active = (d == glowDir && glowTimer > 0.0f);
        const float glow = active ? std::min(1.0f, glowTimer / KEY_GLOW_TAIL) : 0.0f;
        // 1.2.8：方向键底色与高亮都从背景派生，与背景同源；高亮态过渡到强调色
        const Color baseBg = cardBg(bgColor, false, hov);
        const Color accent = accentColor(bgColor);
        const Color hotBg = lerpColor(baseBg, accent, 0.5f);
        const Color bg = active ? Color{
            static_cast<unsigned char>(baseBg.r + (hotBg.r - baseBg.r) * glow),
            static_cast<unsigned char>(baseBg.g + (hotBg.g - baseBg.g) * glow),
            static_cast<unsigned char>(baseBg.b + (hotBg.b - baseBg.b) * glow), 255}
                        : baseBg;
        const Color bd = (active || hov) ? accent : cardBd(bgColor, false, false);
        // 字母在高亮时随渐隐由强调色过渡回常态色
        const Color hotFg = accent;
        const Color idleFg = cardFg(bgColor, false, hov);
        const Color fg = active ? Color{
            static_cast<unsigned char>(idleFg.r + (hotFg.r - idleFg.r) * glow),
            static_cast<unsigned char>(idleFg.g + (hotFg.g - idleFg.g) * glow),
            static_cast<unsigned char>(idleFg.b + (hotFg.b - idleFg.b) * glow), 255}
                        : idleFg;
        uiPanel(r, bg, bd, 10, active ? (2.0f + glow) : (hov ? 2.0f : 1.0f));
        uiText(keys[d], r.x + r.width / 2, r.y + r.height / 2, 20, fg, true, true);
    }
    // 1.2.2：底部只保留「路径提示 / 重置」，设置统一走右上角
    const char* acts[2] = {"路径提示", "重置"};
    for (int i = 0; i < 2; ++i)
        uiButton(actionBtnRect(i), acts[i], i == 0 && showPath, 12, false, true, bgColor);

    drawNarration();
    drawToast();
    if (won || lost) drawResult(time);
    if (showSettings) drawSettings();
    if (showHelp) drawHelp();
}

void Game::drawSettings() {
    DrawRectangle(0, 0, WIN_W, WIN_H, Color{2, 6, 23, 200});
    uiPanel(Rectangle{276, 48, 600, 624}, theme::T_PANEL, theme::T_BORDER_HI, 16, 2);
    uiText("SETTINGS", 300, 72, 11, theme::T_BLUE);
    uiText("参数与控制", 300, 104, 22, theme::T_TXT);
    uiButton(overlayBtnRect(7), "ESC 关闭", false, 12);

    uiText("难度", 300, 168, 12, theme::T_TXT_3);
    for (int i = 0; i < 3; ++i)
        uiButton(overlayBtnRect(i), kPresets[i].label, i == diff, 13);

    uiText("显示与操作", 300, 280, 12, theme::T_TXT_3);
    uiButton(overlayBtnRect(3), showPath ? "路径提示（开） T" : "路径提示（关） T", showPath, 12);
    uiText("开启后地图会用蓝色标出最短路线。", 300, 388, 11, theme::T_TXT_3);

    uiText("演示", 300, 440, 12, theme::T_TXT_3);
    uiButton(overlayBtnRect(4), "沿最短路线自动巡回", false, 12);
    uiButton(overlayBtnRect(5), "返回主菜单", false, 12);
    uiButton(overlayBtnRect(6), "重新开始", false, 13);
}

void Game::drawHelp() {
    DrawRectangle(0, 0, WIN_W, WIN_H, Color{2, 6, 23, 200});
    uiPanel(Rectangle{280, 48, 592, 624}, theme::T_PANEL, theme::T_BORDER_HI, 16, 2);
    uiText("How to play", 304, 72, 11, theme::T_BLUE);
    uiText("玩法说明", 304, 104, 22, theme::T_TXT);
    uiButton(overlayBtnRect(0), "关闭", false, 12);
    // 1.2.2：字号翻倍后拆成 6 行短句，避免超出弹窗
    const char* lines[6] = {
        "WASD 或方向键移动，抵达金色菱形通关。",
        "熔岩踩中一次计失误，两次判定失败。",
        "草丛会明显减速，步数消耗更多。",
        "T 显示最短路线，R 回到起点。",
        "F11 切换全屏，ESC 关闭弹窗。",
        "步数越少成绩越好，试试更短路线。",
    };
    for (int i = 0; i < 6; ++i) {
        DrawCircle(308, 205 + i * 76, 4, theme::T_BLUE);
        uiText(lines[i], 326, 190 + i * 76, 13, theme::T_TXT_2);
    }
}

void Game::drawResult(float time) {
    // 1.2.9：结算画面整体仍保持深色庄重感，但遮罩/面板从当前地图背景色派生出
    // 带背景色相的深色版本（胜利、失败同一套），切换难度后结算色调也跟着变化。
    // 胜负语义色（绿/红）保留，作为明确反馈不被背景色吞掉。
    const Color resultMask  = lerpColor(bgColor, Color{2, 6, 23, 255}, 0.90f);
    const Color resultPanel = lerpColor(bgColor, Color{15, 23, 42, 255}, 0.82f);
    const Color resultPanelLt = lerpColor(bgColor, Color{30, 41, 59, 255}, 0.78f);
    const Color resultTxt  = lerpColor(theme::T_TXT,  bgColor, 0.10f);
    const Color resultTxt2 = lerpColor(theme::T_TXT_2, bgColor, 0.10f);
    const Color resultTxt3 = lerpColor(theme::T_TXT_3, bgColor, 0.12f);
    const Color resultLine = lerpColor(theme::T_BORDER, bgColor, 0.18f);
    DrawRectangle(0, 0, WIN_W, WIN_H, Color{resultMask.r, resultMask.g, resultMask.b, 210});
    uiPanel(Rectangle{366, 96, 420, 528}, resultPanel,
            won ? theme::T_GREEN : theme::T_RED, 18, 2);
    DrawCircle(576, 160, 28, won ? Color{16, 185, 129, 40} : Color{239, 68, 68, 40});
    uiText(won ? "OK" : "X", 576, 160, 24, won ? theme::T_GREEN : theme::T_RED, true, true);
    uiText(won ? "VICTORY" : "GAME OVER", 576, 232, 30, resultTxt, true, true);
    // 1.3.0：更有人情味的结算文案。
    // 注：原颜文字「੭ ˙ᗜ˙ )੭」中的 ੭(U+0A6D)、ᗜ(U+15DC) 不在思源黑体字库内，
    // 会显示成问号，故用字形相近且字体支持的 ｣(举手)、⌒(猫嘴) 替代，神态一致。
    uiText(won ? "你真的做到了，我们是冠军！｣ ˙⌒˙ )｣"
              : loseLine.c_str(),
           576, 300, 12, resultTxt2, true);
    DrawRectangle(396, 346, 360, 1, resultLine);
    uiText("难度", 396, 362, 12, resultTxt3);
    uiText(kPresets[diff].label, 396, 394, 16, resultTxt2);
    uiText("步数", 576, 362, 12, resultTxt3);
    uiText(std::to_string(steps).c_str(), 576, 394, 16, resultTxt2);
    // 结算按钮：以深色面板为基准派生同色系按钮（filled 主按钮、描边次按钮）
    uiButton(overlayBtnRect(0), "再玩一次  Space", true, 14, true, true, resultPanelLt);
    uiButton(overlayBtnRect(1), "返回主菜单", false, 13, false, true, resultPanelLt);
    const float blink = 0.55f + 0.45f * std::sin(static_cast<float>(time) * 4.0f);
    uiText(won ? "恭喜通关 · 试试更短路线" : "再接再厉 · 绕开熔岩",
           576, 592, 11, Fade(resultTxt3, blink), true);
}

// 1.3.0：旁白文字——半透明气泡，跟随玩家或固定在某像素点，持续 3 秒后淡出。
void Game::drawNarration() {
    if (narrationTimer <= 0.0f || narration.empty()) return;
    const float a = std::min(1.0f, narrationTimer / 0.6f);  // 末尾 0.6 秒淡出
    const int size = 11;
    const float tw = uiTextWidth(narration.c_str(), size);
    const float padX = 14.0f, padY = 9.0f;
    const float w = tw + padX * 2;
    const float h = size * UI_FONT_SCALE + padY * 2;
    // 锚点
    float ax = narrationFollow ? static_cast<float>(MAZE_X + pc * TILE + TILE / 2)
                               : static_cast<float>(narrationX);
    float ay = narrationFollow ? static_cast<float>(MAZE_Y + pr * TILE)
                               : static_cast<float>(narrationY);
    // 气泡放在锚点上方，clamp 在屏幕内
    float bx = ax - w / 2.0f;
    float by = ay - h - 8.0f;
    bx = std::max(6.0f, std::min(bx, static_cast<float>(WIN_W) - w - 6.0f));
    by = std::max(6.0f, std::min(by, static_cast<float>(WIN_H) - h - 6.0f));
    const Rectangle r{bx, by, w, h};
    uiPanel(r, Fade(Color{15, 23, 42, 235}, a), Fade(Color{59, 130, 246, 200}, a), 10, 1);
    // 小尖角指向锚点
    const float tipX = std::max(bx + 12.0f, std::min(ax, bx + w - 12.0f));
    DrawTriangle(Vector2{tipX - 6, by + h - 1}, Vector2{tipX + 6, by + h - 1},
                 Vector2{tipX, by + h + 7}, Fade(Color{15, 23, 42, 235}, a));
    uiText(narration.c_str(), bx + w / 2.0f, by + h / 2.0f, size,
           Fade(Color{248, 250, 252, 255}, a), true, true);
}

void Game::drawToast() {
    if (toastTimer <= 0.0f || toast.empty()) return;
    const float w = uiTextWidth(toast.c_str(), 13) + 40;
    const float a = std::min(1.0f, toastTimer * 3.0f);
    const Rectangle r{WIN_W / 2 - w / 2, WIN_H - 80, w, 60};
    uiPanel(r, Fade(theme::T_PANEL_2, a), Fade(theme::T_BORDER_HI, a), 18, 1);
    uiText(toast.c_str(), WIN_W / 2, WIN_H - 50, 13, Fade(theme::T_TXT, a), true, true);
}

void Game::draw(float time) {
    if (scene == Scene::Menu) drawMenu();
    else drawPlay(time);
}
