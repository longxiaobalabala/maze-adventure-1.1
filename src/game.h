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
    // 1.2.8：当前背景色（供全屏清屏使用，保证留黑边区域也与主题一致）
    Color currentBg() const { return bgColor; }
    bool bgIsLight() const { return bgLight; }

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

    // ---- 1.3.0：史莱姆机制（仅困难模式）----
    void initSlime();                       // 重置史莱姆状态（放在地图右上角可走格）
    void onPlayerMoved(bool intoGrass);     // 玩家成功移动一步后驱动史莱姆
    void slimeStep();                       // 史莱姆沿最短路径走一步
    bool slimeNextToward(int tr, int tc, int& nr, int& nc) const;  // 到目标的 Dijkstra 下一格（1.3.1）
    void showNarration(const std::string& text, bool follow,
                       int px = 0, int py = 0);  // 旁白：跟随玩家或固定在像素点
    void drawNarration();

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

    // 1.2.8：动态背景色渐变状态
    Color bgColor{2, 6, 23, 255};   // 当前渐变得到的背景色
    Color bgFrom{2, 6, 23, 255};    // 渐变起点
    Color bgTo{2, 6, 23, 255};      // 渐变目标
    float bgBlend = 1.0f;           // 0..1 渐变进度
    bool  bgLight = false;          // 当前背景是否为浅色（决定背景上文字用深/浅）
    void  refreshBgTarget();        // 按当前难度+地图重设渐变目标
    void  updateBackground(float dt);
    static Color bgColorFor(int d, int mapIdx);
    static bool  isLightColor(Color c);

    int bestSteps[3] = {0, 0, 0};

    std::vector<std::pair<int, int>> trail;
    std::vector<std::pair<int, int>> playerPath;
    std::string toast;
    float toastTimer = 0.0f;

    // ---- 1.3.0：史莱姆机制（仅困难模式 diff==2）----
    bool  slimeOn = false;          // 当前难度是否启用史莱姆
    int   slimeR = 0, slimeC = 0;   // 史莱姆所在格
    int   slimeFacing = 0;          // 0 正面 1 左 2 右 3 背面
    int   slimeFrame = 0;           // 走路动画帧 0..2
    float slimeAnimTimer = 0.0f;
    bool  slimeAwake = false;       // 玩家已移动 7 格，史莱姆开始追踪（1.3.1）
    int   slimeWakeMoves = 0;       // 已移动的格数（用于唤醒）
    bool  slimeJustAwakeNarr = false;  // 首次移动旁白是否已播
    // 丢失目标（玩家进草丛）：0 正常 1 左顾右盼（1.3.1：满 2.5 秒，玩家动作不可打断）2 恢复追踪显示！！
    int   slimeConfused = 0;
    float slimeConfuseTimer = 0.0f;
    float slimeAlertTimer = 0.0f;   // 显示 ！！ 的剩余时间
    // 死亡（掉进岩浆）：hurt 红闪+跳跃 → 白粒子消散
    bool  slimeDying = false;
    float slimeDeathTimer = 0.0f;   // 死亡动画计时
    bool  slimeDead = false;        // 是否已消散完毕
    int   slimeDeathPx = 0, slimeDeathPy = 0;  // 消散中心像素坐标
    // 失败原因：0 岩浆 1 史莱姆（用于结算随机文案）
    int   loseCause = 0;
    std::string loseLine;           // 结算失败提示词（进入结算时确定，避免重绘跳变）

    // 旁白文字：在玩家/史莱姆附近持续显示 3 秒
    std::string narration;
    float narrationTimer = 0.0f;
    bool  narrationFollow = true;   // true 跟随玩家；false 固定在 px,py
    int   narrationX = 0, narrationY = 0;
};
