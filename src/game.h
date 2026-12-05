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

    // ---- 1.2.5 地图轮换 ----
    void initMapPool();
    void shuffleOrder(int d);
    void advanceMap(int d);
    void updateRotation(float dt);

    // ---- 更新 ----
    void updateMenu(float dt);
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

    // 1.2.5：每个难度 5 张地图池 + 洗牌顺序，按 5 秒轮换展示（1.2.6 延长）
    Maze mapPool[3][MAPS_PER_DIFF];
    int  mapOrder[3][MAPS_PER_DIFF]{};   // 本轮洗牌后的地图下标序列
    int  mapCursor[3]{};                 // 当前轮到第几个
    float rotationTimer[3]{};            // 当前地图停留计时
    float rotationAlpha[3] = {1.0f, 1.0f, 1.0f};  // 编号 + 迷宫的淡入淡出透明度
    int  rotationPhase[3]{};             // 0 停留 / 1 淡出 / 2 淡入

    Maze preview[3];  // 当前展示的地图（= mapPool[diff][mapOrder[diff][mapCursor[diff]]]）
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
    // 1.2.6：人物朝向与走路动画
    int  heroFacing = 0;     // 0 正面/下、1 左、2 右、3 背面/上
    int  heroFrame = 0;      // 0..3 走路动画帧（0/2 站立、1/3 迈步）
    float heroAnimTimer = 0.0f;
    bool heroWalking = false;

    int bestSteps[3] = {0, 0, 0};

    std::vector<std::pair<int, int>> trail;
    std::vector<std::pair<int, int>> playerPath;
    std::string toast;
    float toastTimer = 0.0f;
};
