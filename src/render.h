#pragma once

#include <raylib.h>

#include "maze.h"

// ---------- 地形贴图 ----------
enum TileId { WALL, FLOOR, GRASS, LAVA, START, END, TILE_COUNT };

struct Textures {
    Texture2D tex[TILE_COUNT]{};
    bool ok[TILE_COUNT]{};
};

void loadTextures(Textures& t);
void unloadTextures(Textures& t);
void drawTile(const Textures& t, int v, int x, int y);

// ---------- 中文 UI 贴图（raylib 默认字体不含中文，缺失时回退英文） ----------
enum UiId { UI_TITLE, UI_SUBTITLE, UI_EASY, UI_MEDIUM, UI_HARD, UI_PRESS, UI_READY, UI_COUNT };

struct UiTextures {
    Texture2D tex[UI_COUNT]{};
    bool ok[UI_COUNT]{};
};

void loadUi(UiTextures& u);
void unloadUi(UiTextures& u);
void drawUiCenter(const UiTextures& u, int id, float cx, float cy, Color tint);

// ---------- 基础组件 ----------
void drawBrickBar(const Textures& t, int x, int y, int w, int barH);
void drawButton(Rectangle r, bool selected);
void drawMazeThumb(const Textures& t, const Maze& m, int x, int y, int cell);
Rectangle diffButtonRect(int i);

// ---------- 地图右上角 PATH 按钮 ----------
Rectangle pathButtonRect();
void drawPathButton(bool showPath);

// ---------- 顶部 HUD 布局 ----------
constexpr int AVATAR_X = 8,  AVATAR_Y = 8,  AVATAR_S = 36;   // 像素头像
constexpr int HEART_X  = 48, HEART_Y  = 14, HEART_S  = 12;   // 像素红心
constexpr int STEPS_X  = 76, STEPS_Y  = 16;                   // 步数
constexpr int SPEED_X  = 168, SPEED_Y = 18, SPEED_W = 128, SPEED_H = 14;
constexpr int BTN_Y = 12, BTN_H = 24;
constexpr int BTN_T_X    = 306, BTN_T_W    = 58;
constexpr int BTN_HOME_X = 470, BTN_HOME_W = 50;
constexpr int BTN_RST_X  = 526, BTN_RST_W  = 50;
constexpr int BTN_SET_X  = 582, BTN_SET_W  = 50;

enum HudBtn { HUD_T, HUD_HOME, HUD_RST, HUD_SET, HUD_BTN_COUNT };

Rectangle hudBtnRect(int which);
void drawPixelAvatar(int x, int y, int s);
void drawPixelHeart(int x, int y, int s);
void drawSpeedBar(int lavaHits, bool onGrass, float ratio);
void drawHudButton(int x, int w, const char* label, bool on, int icon);
void drawSettingsPanel(const Maze& m, int pr, int pc, int steps, int lavaHits,
                       int loadedDiff, int loadedMap, bool showPath,
                       long long pathCost, bool lastStepSlow);

// ---------- 地块氛围光 ----------
int edgeGlowState(const Maze& m, int pr, int pc, int lavaHits);
void drawEdgeGlow(const Maze& m, int ox,
                  unsigned char r, unsigned char g, unsigned char b, int inset0);
void drawLavaGlow(const Maze& m, int ox);
void drawTileGlow(const Maze& m, int ox, int pr, int pc, int lavaHits);
