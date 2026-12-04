#include <raylib.h>
#include <rlgl.h>

#include "game.h"
#include "ui_theme.h"

int main() {
    // 物理窗口放大 1.5 倍，内部布局仍按 1152×720 逻辑坐标绘制
    InitWindow(PHYS_W, PHYS_H, "迷宫大冒险 Maze Adventure 1.2.3");
    SetTargetFPS(60);

    Game game;

    while (!WindowShouldClose()) {
        const float dt = GetFrameTime();
        const float time = static_cast<float>(GetTime());

        game.update(dt);

        uiBeginHoverFrame();
        BeginDrawing();
        ClearBackground(theme::T_BG);
        rlPushMatrix();
        rlScalef(UI_SCALE, UI_SCALE, 1.0f);  // 逻辑坐标 -> 物理窗口
        game.draw(time);
        rlPopMatrix();
        EndDrawing();
        uiEndHoverFrame();
    }

    uiUnloadFont();
    CloseWindow();
    return 0;
}
