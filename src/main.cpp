#include "game.hpp"
#include <cstdio>
#include <cstring>
#include <string>

#ifdef __SWITCH__
#include <switch.h>
#include <sys/stat.h>

static inline uint32_t argb_to_abgr(uint32_t c) {
    return (c & 0xFF00FF00u) | ((c & 0x00FF0000u) >> 16) | ((c & 0x000000FFu) << 16);
}

static bool file_exists(const std::string& p) {
    struct stat st{};
    return stat(p.c_str(), &st) == 0;
}

static std::string detect_asset_dir() {
    const char* candidates[3] = {
        "sdmc:/switch/MarioTypingNX/data",
        "sdmc:/switch/MarioTypingNX",
        "romfs:"
    };
    for (const char* dir : candidates) {
        std::string d(dir);
        if (file_exists(d + "/MAINMENU.CRX") || file_exists(d + "/mainmenu.crx")) {
            return d;
        }
    }
    return {};
}

static void show_missing_assets_screen() {
    consoleInit(nullptr);
    std::printf("\n\n");
    std::printf("  ========================================================\n");
    std::printf("   MARIO TEACHES TYPING NX (v4.4.5)\n");
    std::printf("   Ported and Remastered by Bonano\n");
    std::printf("  ========================================================\n\n");
    std::printf("   Original 1992 MS-DOS game files were not found!\n\n");
    std::printf("   Please copy your legally owned Mario Teaches Typing\n");
    std::printf("   V1.1 (MS-DOS) game files into your SD card at:\n\n");
    std::printf("     sdmc:/switch/MarioTypingNX/data/\n\n");
    std::printf("   Required files include: MAINMENU.CRX, OUTSIDE.CRX,\n");
    std::printf("   CASTLE.BGS, WALKING.GSO, WATER.CRX, MOUT.ANI, etc.\n\n");
    std::printf("   Press + (PLUS) or B to exit.\n");
    consoleUpdate(nullptr);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 down = padGetButtonsDown(&pad);
        if (down & (HidNpadButton_Plus | HidNpadButton_B)) break;
        consoleUpdate(nullptr);
    }
    consoleExit(nullptr);
}

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    romfsInit();

    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/MarioTypingNX", 0777);
    mkdir("sdmc:/switch/MarioTypingNX/data", 0777);

    std::string asset_dir = detect_asset_dir();
    if (asset_dir.empty()) {
        show_missing_assets_screen();
        romfsExit();
        return 0;
    }

    Game game;
    if (!game.init(asset_dir, "sdmc:/switch/MarioTypingNX/save.dat", false)) {
        show_missing_assets_screen();
        romfsExit();
        return 1;
    }

    InputManager input;
    input.init();

    // Native Nintendo Switch 1280x720 linear framebuffer (zero external portlib dependency!)
    constexpr u32 FB_W = 1280;
    constexpr u32 FB_H = 720;
    NWindow* win = nwindowGetDefault();
    Framebuffer nx_fb;
    framebufferCreate(&nx_fb, win, FB_W, FB_H, PIXEL_FORMAT_RGBA_8888, 2);
    framebufferMakeLinear(&nx_fb);

    // Precompute nearest-neighbor lookup tables for crisp centered 960x720 viewport (x=160..1120)
    int x_lut[960];
    int y_lut[720];
    for (int x = 0; x < 960; ++x) x_lut[x] = (x * SoftFB::W) / 960;
    for (int y = 0; y < 720; ++y) y_lut[y] = (y * SoftFB::H) / 720;

    u64 prev_tick = armGetSystemTick();
    const double tick_freq = static_cast<double>(armGetSystemTickFreq());

    InputState in{};
    while (appletMainLoop() && !game.should_quit()) {
        u64 now = armGetSystemTick();
        float dt = static_cast<float>(static_cast<double>(now - prev_tick) / tick_freq);
        prev_tick = now;
        if (dt > 0.1f) dt = 0.016f;

        input.poll(in, FB_W, FB_H);
        game.update(in, dt);
        game.render();

        u32 stride = 0;
        u32* dst = reinterpret_cast<u32*>(framebufferBegin(&nx_fb, &stride));
        if (dst) {
            u32 stride_px = stride / 4;
            const uint32_t* src = game.framebuffer().pixels;
            constexpr u32 BG_ABGR = 0xFF120A08u; // Deep dark border

            for (u32 y = 0; y < FB_H; ++y) {
                u32* row = dst + y * stride_px;
                const uint32_t* srow = src + y_lut[y] * SoftFB::W;
                for (u32 x = 0; x < 160; ++x) row[x] = BG_ABGR;
                for (u32 x = 0; x < 960; ++x) row[160 + x] = argb_to_abgr(srow[x_lut[x]]);
                for (u32 x = 1120; x < FB_W; ++x) row[x] = BG_ABGR;
            }
            framebufferEnd(&nx_fb);
        }
    }

    framebufferClose(&nx_fb);
    input.shutdown();
    game.shutdown();
    romfsExit();
    return 0;
}

#else
#include <SDL2/SDL.h>

static void save_bmp_rgba(const char* path, const uint32_t* pixels, int w, int h) {
    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormatFrom(
        const_cast<uint32_t*>(pixels), w, h, 32, w * 4, SDL_PIXELFORMAT_ARGB8888);
    if (surf) {
        SDL_SaveBMP(surf, path);
        SDL_FreeSurface(surf);
    }
}

int main(int argc, char** argv) {
    bool headless_test = false;
    std::string romfs_dir = "romfs";
    std::string save_path = "save.dat";
    std::string shot_dir = "test_shots";

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--headless-test") == 0) headless_test = true;
        else if (std::strcmp(argv[i], "--romfs") == 0 && i + 1 < argc) romfs_dir = argv[++i];
        else if (std::strcmp(argv[i], "--shots") == 0 && i + 1 < argc) shot_dir = argv[++i];
    }

    if (headless_test) SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");

    Uint32 sdl_flags = SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER;
    if (!headless_test) sdl_flags |= SDL_INIT_AUDIO;
    if (SDL_Init(sdl_flags) != 0) return 1;

    Game game;
    if (!game.init(romfs_dir, save_path, headless_test)) {
        SDL_Quit();
        return 1;
    }

    InputManager input;
    input.init();

    int win_w = 1280, win_h = 720;
    SDL_Window* win = SDL_CreateWindow(
        "Mario Teaches Typing NX", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        win_w, win_h, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_RenderSetLogicalSize(ren, 1280, 720);

    SDL_Texture* tex = SDL_CreateTexture(
        ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SoftFB::W, SoftFB::H);
    SDL_Rect dst_rect{160, 0, 960, 720};

    Uint64 prev_ticks = SDL_GetPerformanceCounter();
    const double freq = static_cast<double>(SDL_GetPerformanceFrequency());

    InputState in{};
    while (!game.should_quit()) {
        Uint64 now = SDL_GetPerformanceCounter();
        float dt = static_cast<float>(static_cast<double>(now - prev_ticks) / freq);
        prev_ticks = now;
        if (dt > 0.1f) dt = 0.016f;

        SDL_GetWindowSize(win, &win_w, &win_h);
        input.poll(in, win_w, win_h);
        game.update(in, dt);
        game.render();

        SDL_UpdateTexture(tex, nullptr, game.framebuffer().pixels, SoftFB::W * 4);
        SDL_SetRenderDrawColor(ren, 8, 10, 18, 255);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, nullptr, &dst_rect);
        SDL_RenderPresent(ren);
    }

    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    input.shutdown();
    game.shutdown();
    SDL_Quit();
    return 0;
}
#endif
