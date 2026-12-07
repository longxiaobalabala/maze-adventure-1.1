#pragma once

// ---------- 窗口与格子尺寸 ----------
// 1.1 版复刻「迷宫大冒险」深色科技风 UI：左侧迷宫 + 右侧信息栏
constexpr int WEB_W  = 1152; // 窗口宽度（对齐 HTML 原型 max-w-6xl）
constexpr int WEB_H  = 720;  // 窗口高度
constexpr int TOP    = 64;   // 顶栏高度
// 1.2.3：地图放大（每格 30px = 600px），为它腾出更大的展示空间
constexpr int TILE   = 30;   // 每格 30px（20 列 = 600px）
constexpr int MAZE_X = 20;   // PLAY 场景迷宫左上角
constexpr int MAZE_Y = 80;
constexpr int WIN_W  = WEB_W;   // 逻辑分辨率（布局坐标沿用此尺寸，勿改）
constexpr int WIN_H  = WEB_H;

// 1.2 版：窗口放大 1.5 倍（逻辑坐标不变，渲染时用缩放矩阵放大到物理窗口）
constexpr float UI_SCALE = 1.5f;

// 1.2.2 版：在 1.2.1 字号基础上整体放大 2 倍（布局坐标不变，由 uiText 统一换算）
constexpr float UI_FONT_SCALE = 2.0f;
constexpr int   PHYS_W   = static_cast<int>(WEB_W * UI_SCALE);  // 1728
constexpr int   PHYS_H   = static_cast<int>(WEB_H * UI_SCALE);  // 1080

// 行走成本：只用于最短路径计算。普通 1，涉及草地 3，涉及熔岩 1000。
constexpr int COST_PLAIN = 1;
constexpr int COST_GRASS = 3;
constexpr int COST_LAVA  = 1000;

// 行走速度：只用于按键移动手感，涉及草地时慢 10 倍
constexpr float MOVE_PLAIN = 0.13f;
constexpr float MOVE_GRASS = MOVE_PLAIN * 10.0f;

// 1.2.4 版：方向键高亮松手后延长 0.25 秒熄灭
constexpr float KEY_GLOW_TAIL = 0.25f;

// 1.2.6 版：人物走路动画（精灵图每行 3 帧，每帧 0.15 秒一轮）
constexpr float WALK_FRAME_SEC = 0.15f;
constexpr int   WALK_FRAMES    = 3;

// 1.2.7 版：人物脚底相对格子中心的垂直偏移（正值=下移，让高个子人物落回地面感）
constexpr float HERO_FOOT_DY   = 3.0f;

// 1.2.8 版：背景色渐变时长（切换地图/难度时，背景在两色间平滑过渡）
constexpr float BG_FADE_SEC = 1.3f;  // 1.2.9：略微延长，字色/卡片过渡更从容

// 1.2.5 版：主菜单地图轮换节奏（1.2.6 停留延长到 5 秒）
constexpr int   MAPS_PER_DIFF = 5;       // 每个难度的地图数量（maps/<key>_1..5.txt）
constexpr float MAP_HOLD_SEC = 5.0f;     // 每张地图停留 5 秒（编号与迷宫共同停留）
constexpr float MAP_FADE_SEC = 0.5f;     // 编号 + 迷宫淡入淡出渐变时长
constexpr int   MAP_PREVIEW_CELL = 19;   // 预览区地图格子尺寸（360→380）

// 1.3.0 版：史莱姆机制参数（1.3.1 调整唤醒步数与困惑时长）
constexpr int   SLIME_WAKE_MOVES = 7;    // 1.3.1：玩家移动 7 格后史莱姆开始追踪（原 5）
constexpr float NARRATION_SEC = 3.0f;    // 旁白文字持续 3 秒
constexpr float SLIME_CONFUSE_SEC = 2.5f;// 1.3.1：玩家进草丛后史莱姆左顾右盼 2.5 秒（原 2），期间不可被打断
constexpr float SLIME_ALERT_SEC = 1.0f;  // 恢复追踪时 ！！ 显示时长
constexpr float SLIME_DEATH_SEC = 1.1f;  // 史莱姆掉岩浆死亡动画总时长
