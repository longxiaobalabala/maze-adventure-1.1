#pragma once

#include <string>
#include <utility>
#include <vector>

#include "config.h"
#include "maze.h"
#include "maze_gen.h"
#include "pathfind.h"
#include "ui_theme.h"

// 「迷宫大冒险」1.1 版：深色科技风 UI + 完整游戏流程
enum class Scene { Menu, Play };

class Game {
public:
    Game();
    void update(float dt);
    void draw(float time);

private:
    // ---- 状态切换 ----
    void startGame();
    void goHome();
    void resetRun();
    void setDiff(int d);
    void toggleHint();
    void tryMove(int dr, int dc);
    void finish(bool win);
    void runDemo(float dt);

    // ---- 更新 ----
    void updateMenu();
    void updatePlay(float dt);
    int  heldDir() const;   // 当前按住的方向：0 上 1 左 2 下 3 右，-1 无
    void handleClick(Vector2 mouse);

    // ---- 绘制 ----
    void drawTopBar();
    void drawMenu();
    void drawPlay(float time);
    void drawSettings();
    void drawHelp();
    void drawResult(float time);
    void drawToast();
    void showToast(const std::string& msg);

    // ---- 按钮矩形 ----
    Rectangle diffCardRect(int i) const;
    Rectangle startBtnRect() const;
    Rectangle navBtnRect(int i) const;         // 0 设置 1 帮助 2 反馈
    Rectangle moveBtnRect(int dir) const;       // 0 W 1 A 2 S 3 D
    Rectangle actionBtnRect(int i) const;       // 0 路径提示 1 重置
    Rectangle overlayBtnRect(int which) const;

    Maze preview[3];
    Maze maze;
    Scene scene = Scene::Menu;

    int diff = 0;
    int pr = 0, pc = 0;
    int steps = 0;
    int lavaHits = 0;
    int optimal = 0;
    bool showPath = false;
    bool won = false, lost = false;
    bool showSettings = false, showHelp = false;
    bool demo = false;
    float demoTimer = 0.0f;
    float cooldown = 0.0f;
    float cooldownMax = MOVE_PLAIN;
    bool lastStepSlow = false;
    // 1.2.4：方向键高亮渐隐——松开方向键后延长 0.25 秒熄灭，避免闪眼
    int glowDir = -1;
    float glowTimer = 0.0f;
    int bestSteps[3] = {0, 0, 0};

    std::vector<std::pair<int, int>> trail;
    std::vector<std::pair<int, int>> playerPath;
    std::string toast;
    float toastTimer = 0.0f;
};
