cmake_minimum_required(VERSION 3.20)

project(maze_game LANGUAGES CXX)

# ---------- C++ 标准 ----------
# 只用到标准库（vector / queue / string / random 等），GCC 11+ / Clang 14+ / MSVC 2022 均可编译。
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)   # 编译器不支持 C++20 时直接报错，避免静默降级
set(CMAKE_CXX_EXTENSIONS OFF)
# set(CMAKE_BUILD_TYPE Debug)         # 使用 CLion / Visual Studio 多配置生成器时请保持注释

# ---------- raylib 依赖 ----------
# 默认从官方 GitHub 拉取 raylib 6.0，任何能联网的电脑都能直接构建。
# 校内网络想下载更快时，可在配置时换成课程镜像（无需改本文件）：
#   cmake -S . -B build -DRAYLIB_REPO=http://47.95.246.101:3000/xinyun/raylib6.git -DRAYLIB_TAG=trimmed-6.0
# 完全离线时，可先把 raylib 源码 clone 到本地，再把 RAYLIB_REPO 指向该目录。
# 更换地址前请先删除旧的 build/ 目录（FetchContent 会缓存首次拉取的仓库）。
set(RAYLIB_REPO "https://github.com/raysan5/raylib.git"
    CACHE STRING "raylib Git 仓库地址（默认官方仓库）")
set(RAYLIB_TAG "6.0"
    CACHE STRING "raylib 版本 tag（官方 6.0 / 课程镜像 trimmed-6.0）")

include(FetchContent)
FetchContent_Declare(raylib
    GIT_REPOSITORY ${RAYLIB_REPO}
    GIT_TAG        ${RAYLIB_TAG}
)
FetchContent_MakeAvailable(raylib)

# ---------- 可执行文件 ----------
# 源码按功能拆分为多个模块，统一放在 src/ 目录
add_executable(game
    main.cpp
    src/maze.cpp
    src/pathfind.cpp
    src/render.cpp
    src/particles.cpp
    src/maze_gen.cpp
    src/ui_theme.cpp
    src/game.cpp
)
target_include_directories(game PRIVATE src)
target_link_libraries(game PRIVATE raylib)

# ---------- 跨电脑运行 ----------
# MinGW 静态链接 C++ 运行库，MSVC 使用静态 CRT。这样生成的 exe 连同 res/ 复制到
# 别的电脑也能直接双击运行，不需要额外安装运行库。
if(MINGW)
    target_link_options(game PRIVATE -static-libgcc -static-libstdc++ -static)
elseif(MSVC)
    set_property(TARGET game PROPERTY MSVC_RUNTIME_LIBRARY
                 "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ---------- 资源同步 ----------
# 每次构建后把 res/ 复制到可执行文件所在目录。程序内部用相对路径 locate()
# 依次尝试 res/、../res/、../../res/，因此无论从源码目录还是 build 目录运行，
# 都能找到贴图与迷宫；整个工程不含任何绝对路径，换电脑可直接编译运行。
add_custom_command(TARGET game POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/res"
        "$<TARGET_FILE_DIR:game>/res"
    COMMENT "Sync res/ next to the executable after every build"
)
