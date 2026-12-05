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
}  // namespace

Game::Game() {
    uiLoadFont();
    initMapPool();
    maze = preview[0];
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

void Game::showToast(const std::string& msg) {
    toast = msg;
    toastTimer = 2.0f;
}

// ==================== 状态切换 ====================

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
}

void Game::setDiff(int d) {
    if (d < 0 || d > 2) return;
    diff = d;
    // 1.2.5：切换难度直接使用该难度当前轮换到的预览地图
    maze = preview[diff];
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
    if (win && (bestSteps[diff] == 0 || steps < bestSteps[diff])) {
        bestSteps[diff] = steps;
        showToast("新纪录！最佳 " + std::to_string(steps) + " 步");
    }
}

void Game::toggleHint() {
    showPath = !showPath;
    showToast(showPath ? "已显示最短路线" : "已关闭路径提示");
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
        if (lavaHits >= 2) { finish(false); return; }
        showToast("踩到熔岩！再踩一次就失败");
    }
    if (pr == maze.er && pc == maze.ec) { finish(true); return; }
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

    // 1.2.5：主菜单地图轮换（停留 3.5 秒 → 淡出 → 换图 → 淡入），三个难度同时推进
    updateRotation(dt);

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

    // 鼠标物理像素 -> 逻辑坐标（渲染用 1.5 倍缩放矩阵）
    const Vector2 mouse{GetMouseX() / UI_SCALE, GetMouseY() / UI_SCALE};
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
    DrawRectangle(0, 0, WIN_W, TOP, theme::T_BG);
    DrawRectangle(0, TOP - 1, WIN_W, 1, theme::T_BORDER);
    // 1.2.3：移除顶栏左侧的图标 + 游戏名 + MENU/PLAY 徽章（与左侧主标题重复），
    // 顶栏只保留右侧的设置 / 帮助 / 反馈入口，画面更干净。
    const char* labels[3] = {"设置", "帮助", "反馈"};
    for (int i = 0; i < 3; ++i) {
        const Rectangle r = navBtnRect(i);
        const bool hov = uiHover(r);
        uiPanel(r, hov ? Color{30, 41, 59, 255} : theme::T_PANEL,
                hov ? theme::T_BORDER_HI : theme::T_BORDER, 8, hov ? 2 : 1);
        uiText(labels[i], r.x + r.width / 2, r.y + r.height / 2, 12,
               hov ? theme::T_TXT : theme::T_TXT_2, true, true);
    }
}

void Game::drawMenu() {
    DrawRectangle(0, 0, WIN_W, WIN_H, theme::T_BG);
    drawTopBar();

    // 1.2.5：标语改为「以你的想法，选择心仪的地图，开始一段属于你的冒险！」
    uiText("迷宫大冒险", 48, 76, 44, theme::T_TXT);
    uiText("以你的想法，选择心仪的地图，", 48, 184, 14, theme::T_TXT_2);
    uiText("开始一段属于你的冒险！", 48, 224, 14, theme::T_TXT_2);

    for (int i = 0; i < 3; ++i) {
        const Rectangle r = diffCardRect(i);
        const bool active = i == diff;
        const bool hov = uiHover(r);
        Color bg = active ? Color{30, 58, 95, 255} : theme::T_PANEL;
        Color bd = active ? theme::T_BLUE : theme::T_BORDER;
        if (hov && !active) { bg = Color{15, 23, 42, 255}; bd = theme::T_BORDER_HI; }
        else if (hov) { bg = Color{33, 63, 106, 255}; }
        uiPanel(r, bg, bd, 12, active || hov ? 2 : 1);
        // 1.2.3：去掉 EASY / MEDIUM / HARD 英文，中文标题上提
        uiText(kPresets[i].label, r.x + 14, r.y + 12, 18,
               (active || hov) ? theme::T_TXT : theme::T_TXT_2);
        // 1.2.3：副标题拆成两行、去掉间隔号（字号 10 防止长文案溢出卡片）
        const std::string sub(kPresets[i].sub);
        const size_t nl = sub.find('\n');
        if (nl != std::string::npos) {
            uiText(sub.substr(0, nl).c_str(), r.x + 12, r.y + 60, 10, theme::T_TXT_3);
            uiText(sub.substr(nl + 1).c_str(), r.x + 12, r.y + 86, 10, theme::T_TXT_3);
        } else {
            uiText(sub.c_str(), r.x + 12, r.y + 60, 10, theme::T_TXT_3);
        }
        if (active) DrawCircle(r.x + r.width - 18, r.y + 18, 4, theme::T_BLUE);
    }

    // 1.2.2：删掉与右上角重合的「参数设置」，开始按钮居中；1.2.3 去掉英文 Enter 提示
    uiButton(startBtnRect(), "开始挑战", true, 15, true);
    uiText("← → 切换难度 · 1 / 2 / 3 直选 · Enter 开始", 48, 524, 11, theme::T_TXT_3);

    DrawRectangle(48, 562, 620, 1, theme::T_BORDER);
    const int bx[3] = {48, 256, 464};
    const char* bk[3] = {"最佳步数", "地图编号", "当前难度"};
    // 1.2.5：地图编号 = 当前轮换到的同组第几张 / 5，随地图一起淡入淡出
    const std::string mapTag = "#" + std::to_string(mapOrder[diff][mapCursor[diff]] + 1) + " / 5";
    for (int i = 0; i < 3; ++i) {
        uiText(bk[i], bx[i], 572, 12, theme::T_TXT_3);
        const std::string val = i == 0 ? (bestSteps[diff] ? std::to_string(bestSteps[diff]) : "—")
                              : i == 1 ? mapTag : kPresets[diff].label;
        const Color vc = (i == 1) ? Fade(theme::T_TXT_2, rotationAlpha[diff]) : theme::T_TXT_2;
        uiText(val.c_str(), bx[i], 606, 20, vc);
    }

    // 1.2.5：彻底去掉预览区包裹面板的边框；地图与「当前地图 + 编号」同步渐变
    uiText("当前地图", 722, 92, 16, Fade(theme::T_TXT_2, rotationAlpha[diff]));
    uiText(mapTag.c_str(), 1078, 92, 13, Fade(theme::T_TXT_3, rotationAlpha[diff]), true);
    uiDrawMaze(preview[diff], 724, 132, MAP_PREVIEW_CELL, -1, -1, false,
               {}, {}, true, rotationAlpha[diff]);

    drawToast();
    if (showSettings) drawSettings();
    if (showHelp) drawHelp();
}

void Game::drawPlay(float time) {
    DrawRectangle(0, 0, WIN_W, WIN_H, theme::T_BG);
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

    // 1.2.3：右栏缩窄，为地图腾出空间
    const float sx = 664, sw = 440;
    // 1.2.2：字号翻倍，三块信息面板重新分配高度
    uiPanel(Rectangle{sx, 80, sw, 196}, theme::T_PANEL, theme::T_BORDER, 16, 1);
    uiText("Steps", sx + 20, 88, 11, theme::T_TXT_3);
    const std::string stepStr = std::to_string(steps);
    uiText(stepStr.c_str(), sx + 20, 112, 40, theme::T_TXT);
    uiText("步", sx + 20 + uiTextWidth(stepStr.c_str(), 40) + 8, 176, 13, theme::T_TXT_3);
    const std::string best = bestSteps[diff] ? std::to_string(bestSteps[diff]) : "—";
    uiText(("最佳 " + best).c_str(), sx + sw - 20, 176, 13, theme::T_TXT_2, true);
    uiProgress(Rectangle{sx + 20, 214, sw - 40, 10},
               static_cast<float>(steps) / static_cast<float>(std::max(1, optimal)), theme::T_BLUE);
    uiText(kPresets[diff].label, sx + 20, 234, 11, theme::T_TXT_3);
    // 1.2.5：游戏内编号与主页当前展示的地图一致
    const std::string playTag = "#" + std::to_string(mapOrder[diff][mapCursor[diff]] + 1) + " / 5";
    uiText(playTag.c_str(), sx + sw - 20, 234, 11, theme::T_TXT_3, true);

    uiPanel(Rectangle{sx, 286, sw, 120}, theme::T_PANEL, theme::T_BORDER, 16, 1);
    uiText("Lava", sx + 20, 294, 11, theme::T_TXT_3);
    uiText((std::to_string(lavaHits) + " / 2").c_str(), sx + sw - 20, 292, 16, theme::T_TXT_2, true);
    for (int i = 0; i < 2; ++i)
        uiProgress(Rectangle{sx + 20 + i * 100, 336, 88, 12}, i < lavaHits ? 1.0f : 0.0f, theme::T_RED);
    uiText("踩中两次熔岩判定失败。草丛会明显减速。", sx + 20, 358, 11, theme::T_TXT_3);

    uiPanel(Rectangle{sx, 416, sw, 288}, theme::T_PANEL, theme::T_BORDER, 16, 1);
    uiText("Move", sx + 20, 424, 11, theme::T_TXT_3);
    // 1.2.2：删除参考图1的「↑↓←→ / WASD」文字行；方向键改为 W/A/S/D 并居中
    const char* keys[4] = {"W", "A", "S", "D"};
    for (int d = 0; d < 4; ++d) {
        const Rectangle r = moveBtnRect(d);
        const bool hov = uiHover(r);
        // 1.2.4：亮度降低 + 熄灭延长 0.25 秒。按住时满亮，松开后按剩余时间渐隐。
        const bool active = (d == glowDir && glowTimer > 0.0f);
        const float glow = active ? std::min(1.0f, glowTimer / KEY_GLOW_TAIL) : 0.0f;
        const Color baseBg = hov ? Color{44, 56, 76, 255} : theme::T_PANEL_2;
        // 1.2.6：1.2.4 从纯白(248,250,252)降为(196,208,224)偏暗，现回调到中间档
        // 浅蓝灰(220,231,242)——比当前亮、仍比最初的纯白柔和
        const Color hotBg{220, 231, 242, 255};
        const Color bg = active ? Color{
            static_cast<unsigned char>(baseBg.r + (hotBg.r - baseBg.r) * glow),
            static_cast<unsigned char>(baseBg.g + (hotBg.g - baseBg.g) * glow),
            static_cast<unsigned char>(baseBg.b + (hotBg.b - baseBg.b) * glow), 255}
                        : baseBg;
        const Color bd = (active || hov) ? theme::T_BLUE : theme::T_BORDER_HI;
        // 字母在高亮时随渐隐由蓝色过渡回常态色
        const Color hotFg = theme::T_BLUE;
        const Color idleFg = hov ? theme::T_TXT : theme::T_TXT_2;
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
        uiButton(actionBtnRect(i), acts[i], i == 0 && showPath, 12);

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
        "ESC 关闭弹窗，右上角可打开设置。",
        "步数越少成绩越好，试试更短路线。",
    };
    for (int i = 0; i < 6; ++i) {
        DrawCircle(308, 205 + i * 76, 4, theme::T_BLUE);
        uiText(lines[i], 326, 190 + i * 76, 13, theme::T_TXT_2);
    }
}

void Game::drawResult(float time) {
    DrawRectangle(0, 0, WIN_W, WIN_H, Color{2, 6, 23, 210});
    uiPanel(Rectangle{366, 96, 420, 528}, theme::T_PANEL,
            won ? theme::T_GREEN : theme::T_RED, 18, 2);
    DrawCircle(576, 160, 28, won ? Color{16, 185, 129, 40} : Color{239, 68, 68, 40});
    uiText(won ? "OK" : "X", 576, 160, 24, won ? theme::T_GREEN : theme::T_RED, true, true);
    uiText(won ? "VICTORY" : "GAME OVER", 576, 232, 30, theme::T_TXT, true, true);
    uiText(won ? ("用 " + std::to_string(steps) + " 步抵达终点").c_str()
              : "熔岩两次，路线重新规划吧",
           576, 300, 14, theme::T_TXT_2, true);
    DrawRectangle(396, 346, 360, 1, theme::T_BORDER);
    uiText("难度", 396, 362, 12, theme::T_TXT_3);
    uiText(kPresets[diff].label, 396, 394, 16, theme::T_TXT_2);
    uiText("步数", 576, 362, 12, theme::T_TXT_3);
    uiText(std::to_string(steps).c_str(), 576, 394, 16, theme::T_TXT_2);
    uiButton(overlayBtnRect(0), "再玩一次  Space", true, 14, true);
    uiButton(overlayBtnRect(1), "返回主菜单", false, 13);
    const float blink = 0.55f + 0.45f * std::sin(static_cast<float>(time) * 4.0f);
    uiText(won ? "恭喜通关 · 试试更短路线" : "再接再厉 · 绕开熔岩",
           576, 592, 11, Fade(theme::T_TXT_3, blink), true);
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
