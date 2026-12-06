#include <raylib.h>
#include <rlgl.h>

#include <algorithm>

#include "game.h"
#include "ui_theme.h"

int main() {
    // 1.2.8：默认窗口模式 1728×1080（逻辑 1152×720 放大 1.5 倍）；F11 切换全屏
    InitWindow(PHYS_W, PHYS_H, "迷宫大冒险 Maze Adventure 1.2.10");
    SetTargetFPS(60);

    Game game;

    while (!WindowShouldClose()) {
        // F11（或 Alt+Enter）切换全屏 / 窗口。窗口模式即当前页面大小。
        if (IsKeyPressed(KEY_F11) ||
            (IsKeyDown(KEY_LEFT_ALT) && IsKeyPressed(KEY_ENTER))) {
            ToggleFullscreen();
        }

        // 按当前屏幕尺寸等比缩放并居中：逻辑坐标 1152×720 始终完整显示。
        // 窗口模式(1728×1080)下 scale=1.5、偏移=0，与旧版行为完全一致。
        const float sw = static_cast<float>(GetScreenWidth());
        const float sh = static_cast<float>(GetScreenHeight());
        const float scale = std::min(sw / WIN_W, sh / WIN_H);
        const float offX = (sw - WIN_W * scale) * 0.5f;
        const float offY = (sh - WIN_H * scale) * 0.5f;
        uiSetViewport(scale, offX, offY);  // 鼠标换算同步使用，全屏下点击依然准确

        const float dt = GetFrameTime();
        const float time = static_cast<float>(GetTime());

        game.update(dt);

        uiBeginHoverFrame();
        BeginDrawing();
        ClearBackground(game.currentBg());  // 1.2.8：清屏色与当前主题背景一致（含全屏留边）
        rlPushMatrix();
        rlTranslatef(offX, offY, 0.0f);
        rlScalef(scale, scale, 1.0f);
        game.draw(time);
        rlPopMatrix();
        EndDrawing();
        uiEndHoverFrame();
    }

    uiUnloadFont();
    CloseWindow();
    return 0;
}
