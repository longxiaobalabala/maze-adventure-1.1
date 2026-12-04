#include "game.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <string>

namespace {
constexpr float HINT_DUR = 0.16f;  // 自动巡回每步间隔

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
    for (int d = 0; d < 3; ++d) preview[d] = generateMaze(d);
    maze = preview[0];
    resetRun();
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
    optimal = bfsSteps(maze, pr, pc);
    trail.clear();
    playerPath.clear();
    playerPath.push_back(std::make_pair(pr, pc));
}

void Game::setDiff(int d) {
    if (d < 0 || d > 2) return;
    diff = d;
    maze = generateMaze(diff);
    resetRun();
}

void Game::startGame() {
    maze = generateMaze(diff);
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
    preview[diff] = generateMaze(diff);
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

    if (scene == Scene::Menu) updateMenu();
    else {
        updatePlay(dt);
        if (demo) runDemo(dt);
    }
}

void Game::updateMenu() {
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed('A')) setDiff((diff + 2) % 3);
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed('D')) setDiff((diff + 1) % 3);
    if (IsKeyPressed('1')) setDiff(0);
    if (IsKeyPressed('2')) setDiff(1);
    if (IsKeyPressed('3')) setDiff(2);
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) startGame();
}

void Game::updatePlay(float dt) {
    if (IsKeyPressed('T')) toggleHint();
    if (IsKeyPressed('R')) { resetRun(); showToast("已回到起点"); }
    if (demo) return;

    int dr = 0, dc = 0;
    if (IsKeyDown(KEY_UP) || IsKeyDown('W')) dr = -1;
    else if (IsKeyDown(KEY_DOWN) || IsKeyDown('S')) dr = 1;
    else if (IsKeyDown(KEY_LEFT) || IsKeyDown('A')) dc = -1;
    else if (IsKeyDown(KEY_RIGHT) || IsKeyDown('D')) dc = 1;
    if (dr == 0 && dc == 0) { cooldown = 0.0f; return; }
    cooldown -= dt;
    if (cooldown > 0.0f) return;
    tryMove(dr, dc);
}

// ==================== 按钮矩形 ====================

Rectangle Game::diffCardRect(int i) const {
    const float w = 196, h = 92, gap = 14;
    const float x0 = 48;
    return Rectangle{x0 + i * (w + gap), 286, w, h};
}
Rectangle Game::startBtnRect() const { return Rectangle{48, 404, 196, 52}; }
Rectangle Game::settingsBtnRect() const { return Rectangle{258, 404, 160, 52}; }
Rectangle Game::navBtnRect(int i) const { return Rectangle{900 + i * 68, 16, 60, 32}; }
Rectangle Game::moveBtnRect(int dir) const {
    switch (dir) {
        case 0: return Rectangle{744, 386, 52, 44};  // 上
        case 1: return Rectangle{688, 434, 52, 44};  // 左
        case 2: return Rectangle{744, 434, 52, 44};  // 下
        default: return Rectangle{800, 434, 52, 44}; // 右
    }
}
Rectangle Game::actionBtnRect(int i) const {
    return Rectangle{660 + i * 150, 520, 140, 40};
}
Rectangle Game::overlayBtnRect(int which) const {
    // 1.2.1：帮助弹窗优先判定，避免在主菜单打开帮助时关闭按钮
    // 错误地使用设置弹窗的按钮矩形（此前导致帮助弹窗关闭点不动）
    if (showHelp) return Rectangle{744, 96, 60, 30};  // 帮助弹窗内部右上角关闭按钮
    if (showSettings || scene == Scene::Menu) {
        switch (which) {
            case 0: return Rectangle{346, 214, 140, 40};   // 简单
            case 1: return Rectangle{506, 214, 140, 40};   // 中等
            case 2: return Rectangle{666, 214, 140, 40};   // 困难
            case 3: return Rectangle{346, 318, 460, 42};   // 路径提示
            case 4: return Rectangle{346, 386, 220, 40};   // 自动巡回
            case 5: return Rectangle{586, 386, 220, 40};   // 返回主页
            case 6: return Rectangle{346, 452, 460, 40};   // 重新开始
            case 7: return Rectangle{686, 16, 120, 32};    // 关闭
        }
    }
    switch (which) {
        case 0: return Rectangle{436, 452, 280, 46};  // 再玩一次
        default: return Rectangle{436, 510, 280, 42}; // 返回主菜单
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
        if (CheckCollisionPointRec(mouse, settingsBtnRect())) { showSettings = true; return; }
        return;
    }

    // PLAY
    if (CheckCollisionPointRec(mouse, actionBtnRect(0))) { toggleHint(); return; }
    if (CheckCollisionPointRec(mouse, actionBtnRect(1))) { resetRun(); showToast("已回到起点"); return; }
    if (CheckCollisionPointRec(mouse, actionBtnRect(2))) { showSettings = true; return; }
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
    uiPanel(Rectangle{48, 16, 32, 32}, Color{30, 58, 95, 255}, theme::T_BLUE, 8, 1);
    DrawRectangle(60, 28, 9, 9, theme::T_BLUE);
    uiText("迷宫大冒险", 92, 18, 15, theme::T_TXT);
    uiText("Maze Adventure", 92, 38, 10, theme::T_TXT_3);
    const char* badge = scene == Scene::Menu ? "MENU" : "PLAY";
    uiPanel(Rectangle{226, 18, 62, 24}, Color{30, 58, 95, 255}, theme::T_BLUE, 6, 1);
    uiText(badge, 257, 30, 11, theme::T_BLUE_LT, true, true);
    const char* labels[3] = {"设置", "帮助", "反馈"};
    for (int i = 0; i < 3; ++i) {
        const Rectangle r = navBtnRect(i);
        const bool hov = uiHover(r);
        uiPanel(r, hov ? Color{30, 41, 59, 255} : theme::T_PANEL,
                hov ? theme::T_BORDER_HI : theme::T_BORDER, 8, hov ? 2 : 1);
        uiText(labels[i], r.x + r.width / 2, r.y + r.height / 2, 13,
               hov ? theme::T_TXT : theme::T_TXT_2, true, true);
    }
}

void Game::drawMenu() {
    DrawRectangle(0, 0, WIN_W, WIN_H, theme::T_BG);
    drawTopBar();

    uiText("MAZE ADVENTURE", 60, 100, 11, theme::T_BLUE);
    DrawRectangle(48, 118, 30, 1, theme::T_BLUE);
    uiText("迷宫大冒险", 48, 136, 44, theme::T_TXT);
    uiText("选一条路，穿过砖墙与草丛，绕开熔岩。", 48, 206, 14, theme::T_TXT_2);
    uiText("抵达终点用的步数越少，成绩越好。", 48, 230, 14, theme::T_TXT_2);

    for (int i = 0; i < 3; ++i) {
        const Rectangle r = diffCardRect(i);
        const bool active = i == diff;
        const bool hov = uiHover(r);
        Color bg = active ? Color{30, 58, 95, 255} : theme::T_PANEL;
        Color bd = active ? theme::T_BLUE : theme::T_BORDER;
        if (hov && !active) { bg = Color{15, 23, 42, 255}; bd = theme::T_BORDER_HI; }
        else if (hov) { bg = Color{33, 63, 106, 255}; }
        uiPanel(r, bg, bd, 12, active || hov ? 2 : 1);
        const char* en[3] = {"EASY", "MEDIUM", "HARD"};
        uiText(en[i], r.x + 16, r.y + 12, 11, active ? theme::T_BLUE_LT : theme::T_TXT_3);
        uiText(kPresets[i].label, r.x + 16, r.y + 32, 18,
               (active || hov) ? theme::T_TXT : theme::T_TXT_2);
        uiText(kPresets[i].sub, r.x + 16, r.y + 64, 11, theme::T_TXT_3);
        if (active) DrawCircle(r.x + r.width - 18, r.y + 18, 4, theme::T_BLUE);
    }

    uiButton(startBtnRect(), "开始挑战", true, 15, true);
    uiText("Enter", 224, 416, 10, Color{255, 255, 255, 200});
    uiButton(settingsBtnRect(), "参数设置", false, 14);
    uiText("← → 切换难度 · 1 / 2 / 3 直选 · Enter / 空格开始", 48, 476, 11, theme::T_TXT_3);

    DrawRectangle(48, 506, 620, 1, theme::T_BORDER);
    const int bx[3] = {48, 256, 464};
    const char* bk[3] = {"最佳步数", "地图编号", "当前难度"};
    for (int i = 0; i < 3; ++i) {
        uiText(bk[i], bx[i], 522, 12, theme::T_TXT_3);
        const std::string val = i == 0 ? (bestSteps[diff] ? std::to_string(bestSteps[diff]) : "—")
                              : i == 1 ? kPresets[diff].tag : kPresets[diff].label;
        uiText(val.c_str(), bx[i], 546, 20, theme::T_TXT_2);
    }

    uiPanel(Rectangle{704, 96, 400, 500}, theme::T_PANEL, theme::T_BORDER, 16, 1);
    uiText("Preview", 724, 114, 11, theme::T_TXT_3);
    uiText(kPresets[diff].tag, 1084, 114, 11, theme::T_TXT_3, true);
    uiPanel(Rectangle{724, 140, 360, 360}, theme::T_BG, theme::T_BORDER, 12, 1);
    uiDrawMaze(preview[diff], 724, 140, 18, -1, -1, false, {}, {}, true);
    uiText("↑↓←→ / WASD 移动   ·   T 路径提示", 724, 520, 12, theme::T_TXT_3);
    uiText("草地减速   ·   熔岩两次判负", 724, 544, 12, theme::T_TXT_3);

    // 1.2.1 修复：主菜单下点击「帮助 / 设置 / 反馈」后也要绘制弹窗与 Toast，
    // 此前这些只在 drawPlay() 里调用，导致菜单里点了没任何反应。
    drawToast();
    if (showSettings) drawSettings();
    if (showHelp) drawHelp();
}

void Game::drawPlay(float time) {
    DrawRectangle(0, 0, WIN_W, WIN_H, theme::T_BG);
    drawTopBar();

    uiPanel(Rectangle{24, 80, 608, 608}, theme::T_PANEL, theme::T_BORDER, 16, 1);
    uiPanel(Rectangle{MAZE_X, MAZE_Y, 560, 560}, theme::T_BG, theme::T_BORDER, 10, 1);
    std::vector<std::pair<int, int>> hint;
    if (showPath && !won && !lost) hint = bfsPath(maze, pr, pc);
    uiDrawMaze(maze, MAZE_X, MAZE_Y, TILE, pr, pc, true, trail, hint);
    if (lavaHits >= 1) {
        const float blink = 0.5f + 0.5f * std::sin(static_cast<float>(time) * 3.0f);
        DrawRectangleLinesEx(Rectangle{MAZE_X - 3, MAZE_Y - 3, 566, 566}, 3,
                             Fade(theme::T_RED, 0.25f + 0.25f * blink));
    }

    const float sx = 648, sw = 456;
    uiPanel(Rectangle{sx, 80, sw, 132}, theme::T_PANEL, theme::T_BORDER, 16, 1);
    uiText("Steps", sx + 20, 96, 11, theme::T_TXT_3);
    uiText(std::to_string(steps).c_str(), sx + 20, 112, 40, theme::T_TXT);
    uiText("步", sx + 20 + uiTextWidth(std::to_string(steps).c_str(), 40) + 8, 138, 13, theme::T_TXT_3);
    const std::string best = bestSteps[diff] ? std::to_string(bestSteps[diff]) : "—";
    uiText(("最佳 " + best).c_str(), sx + sw - 20, 138, 13, theme::T_TXT_2, true);
    uiProgress(Rectangle{sx + 20, 164, sw - 40, 8},
               static_cast<float>(steps) / static_cast<float>(std::max(1, optimal)), theme::T_BLUE);
    uiText(kPresets[diff].label, sx + 20, 182, 12, theme::T_TXT_3);
    uiText(kPresets[diff].tag, sx + sw - 20, 182, 12, theme::T_TXT_3, true);

    uiPanel(Rectangle{sx, 224, sw, 112}, theme::T_PANEL, theme::T_BORDER, 16, 1);
    uiText("Lava", sx + 20, 240, 11, theme::T_TXT_3);
    uiText((std::to_string(lavaHits) + " / 2").c_str(), sx + sw - 20, 238, 16, theme::T_TXT_2, true);
    for (int i = 0; i < 2; ++i)
        uiProgress(Rectangle{sx + 20 + i * 48, 270, 40, 7}, i < lavaHits ? 1.0f : 0.0f, theme::T_RED);
    uiText("踩中两次熔岩判定失败。草丛会明显减速。", sx + 20, 292, 12, theme::T_TXT_3);

    uiPanel(Rectangle{sx, 348, sw, 332}, theme::T_PANEL, theme::T_BORDER, 16, 1);
    uiText("Move", sx + 20, 364, 11, theme::T_TXT_3);
    uiText("↑↓←→ / WASD", sx + sw - 20, 364, 11, theme::T_TXT_3, true);
    for (int d = 0; d < 4; ++d) {
        const Rectangle r = moveBtnRect(d);
        const bool hov = uiHover(r);
        uiPanel(r, hov ? Color{44, 56, 76, 255} : theme::T_PANEL_2,
                hov ? theme::T_BLUE : theme::T_BORDER_HI, 10, hov ? 2 : 1);
        const char* arrow[4] = {"↑", "←", "↓", "→"};
        uiText(arrow[d], r.x + r.width / 2, r.y + r.height / 2, 20,
               hov ? theme::T_TXT : theme::T_TXT_2, true, true);
    }
    const char* acts[3] = {"路径提示", "重置", "设置"};
    for (int i = 0; i < 3; ++i)
        uiButton(actionBtnRect(i), acts[i], i == 0 && showPath, 12);

    drawToast();
    if (won || lost) drawResult(time);
    if (showSettings) drawSettings();
    if (showHelp) drawHelp();
}

void Game::drawSettings() {
    DrawRectangle(0, 0, WIN_W, WIN_H, Color{2, 6, 23, 200});
    uiPanel(Rectangle{326, 0, 500, 560}, theme::T_PANEL, theme::T_BORDER_HI, 16, 2);
    uiText("SETTINGS", 346, 32, 11, theme::T_BLUE);
    uiText("参数与控制", 346, 54, 22, theme::T_TXT);
    uiButton(overlayBtnRect(7), "ESC 关闭", false, 12);

    uiText("难度", 346, 122, 12, theme::T_TXT_3);
    for (int i = 0; i < 3; ++i)
        uiButton(overlayBtnRect(i), kPresets[i].label, i == diff, 13);

    uiText("显示与操作", 346, 228, 12, theme::T_TXT_3);
    uiButton(overlayBtnRect(3), showPath ? "路径提示（开） T" : "路径提示（关） T", showPath, 13);
    uiText("开启后，地图上会用蓝色标出当前位置到终点的最短路线。", 346, 372, 11, theme::T_TXT_3);

    uiText("演示", 346, 392, 12, theme::T_TXT_3);
    uiButton(overlayBtnRect(4), "沿最短路线自动巡回", false, 12);
    uiButton(overlayBtnRect(5), "返回主菜单", false, 12);
    uiButton(overlayBtnRect(6), "重新开始", false, 13);
}

void Game::drawHelp() {
    DrawRectangle(0, 0, WIN_W, WIN_H, Color{2, 6, 23, 200});
    uiPanel(Rectangle{336, 80, 480, 360}, theme::T_PANEL, theme::T_BORDER_HI, 16, 2);
    uiText("How to play", 360, 108, 11, theme::T_BLUE);
    uiText("玩法说明", 360, 130, 22, theme::T_TXT);
    uiButton(overlayBtnRect(0), "关闭", false, 12);
    const char* lines[4] = {
        "方向键或 WASD 移动，走到右下角金色菱形即通关。",
        "熔岩踩中一次计为失误，第二次直接判定失败。",
        "草丛会减速，步数消耗更多，绕开它成绩更好。",
        "T 显示最短路线，R 回到起点，ESC 打开设置。",
    };
    for (int i = 0; i < 4; ++i) {
        DrawCircle(364, 202 + i * 46, 3, theme::T_BLUE);
        uiText(lines[i], 380, 194 + i * 46, 13, theme::T_TXT_2);
    }
}

void Game::drawResult(float time) {
    DrawRectangle(0, 0, WIN_W, WIN_H, Color{2, 6, 23, 210});
    uiPanel(Rectangle{406, 140, 340, 440}, theme::T_PANEL,
            won ? theme::T_GREEN : theme::T_RED, 18, 2);
    DrawCircle(576, 200, 24, won ? Color{16, 185, 129, 40} : Color{239, 68, 68, 40});
    uiText(won ? "OK" : "X", 576, 200, 24, won ? theme::T_GREEN : theme::T_RED, true, true);
    uiText(won ? "VICTORY" : "GAME OVER", 576, 262, 30, theme::T_TXT, true, true);
    uiText(won ? ("用 " + std::to_string(steps) + " 步抵达终点").c_str()
              : "熔岩两次，路线重新规划吧",
           576, 308, 14, theme::T_TXT_2, true);
    DrawRectangle(436, 342, 280, 1, theme::T_BORDER);
    uiText("难度", 446, 358, 12, theme::T_TXT_3);
    uiText(kPresets[diff].label, 446, 380, 16, theme::T_TXT_2);
    uiText("步数", 606, 358, 12, theme::T_TXT_3);
    uiText(std::to_string(steps).c_str(), 606, 380, 16, theme::T_TXT_2);
    uiButton(overlayBtnRect(0), "再玩一次  Space", true, 14, true);
    uiButton(overlayBtnRect(1), "返回主菜单", false, 13);
    const float blink = 0.55f + 0.45f * std::sin(static_cast<float>(time) * 4.0f);
    uiText(won ? "恭喜通关 · 试试更短路线" : "再接再厉 · 绕开熔岩",
           576, 586, 11, Fade(theme::T_TXT_3, blink), true);
}

void Game::drawToast() {
    if (toastTimer <= 0.0f || toast.empty()) return;
    const float w = uiTextWidth(toast.c_str(), 13) + 32;
    const float a = std::min(1.0f, toastTimer * 3.0f);
    const Rectangle r{WIN_W / 2 - w / 2, WIN_H - 60, w, 36};
    uiPanel(r, Fade(theme::T_PANEL_2, a), Fade(theme::T_BORDER_HI, a), 18, 1);
    uiText(toast.c_str(), WIN_W / 2, WIN_H - 42, 13, Fade(theme::T_TXT, a), true, true);
}

void Game::draw(float time) {
    if (scene == Scene::Menu) drawMenu();
    else drawPlay(time);
}
