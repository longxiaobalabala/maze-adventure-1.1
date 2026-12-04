#include <raylib.h>

#include "game.h"
#include "ui_theme.h"

int main() {
    InitWindow(WIN_W, WIN_H, "迷宫大冒险 Maze Adventure 1.1");
    SetTargetFPS(60);

    Game game;

    while (!WindowShouldClose()) {
        const float dt = GetFrameTime();
        const float time = static_cast<float>(GetTime());

        game.update(dt);

        BeginDrawing();
        ClearBackground(theme::T_BG);
        game.draw(time);
        EndDrawing();
    }

    uiUnloadFont();
    CloseWindow();
    return 0;
}
