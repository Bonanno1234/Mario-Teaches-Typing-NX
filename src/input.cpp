#include "input.hpp"

#ifdef __SWITCH__
#include <switch.h>
static PadState g_pad;
static bool g_pad_ready = false;
#else
#include <SDL2/SDL.h>
static SDL_GameController* g_controller = nullptr;
#endif

const char* switch_btn_name(SwitchBtn b) {
    switch (b) {
        case SwitchBtn::A:     return "A";
        case SwitchBtn::B:     return "B";
        case SwitchBtn::X:     return "X";
        case SwitchBtn::Y:     return "Y";
        case SwitchBtn::UP:    return "UP";
        case SwitchBtn::DOWN:  return "DN";
        case SwitchBtn::LEFT:  return "LT";
        case SwitchBtn::RIGHT: return "RT";
        case SwitchBtn::L:     return "L";
        case SwitchBtn::R:     return "R";
        case SwitchBtn::ZL:    return "ZL";
        case SwitchBtn::ZR:    return "ZR";
        case SwitchBtn::PLUS:  return "+";
        case SwitchBtn::MINUS: return "-";
        default:               return "?";
    }
}

uint32_t switch_btn_color(SwitchBtn b) {
    switch (b) {
        case SwitchBtn::A:     return 0xFFE60012; // Switch Red
        case SwitchBtn::B:     return 0xFFE8B800; // Warm Gold/Yellow
        case SwitchBtn::X:     return 0xFF0088F0; // Switch Blue
        case SwitchBtn::Y:     return 0xFF18B848; // Emerald Green
        case SwitchBtn::UP:
        case SwitchBtn::DOWN:
        case SwitchBtn::LEFT:
        case SwitchBtn::RIGHT: return 0xFF00B8D4; // Cyan D-Pad
        case SwitchBtn::L:
        case SwitchBtn::R:     return 0xFFFF7A00; // Orange Shoulder
        case SwitchBtn::ZL:
        case SwitchBtn::ZR:    return 0xFF9C27B0; // Purple Trigger
        case SwitchBtn::PLUS:
        case SwitchBtn::MINUS: return 0xFF607D8B; // Slate System
        default:               return 0xFFFFFFFF;
    }
}

void InputManager::init() {
#ifdef __SWITCH__
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&g_pad);
    hidInitializeTouchScreen();
    g_pad_ready = true;
#else
    if (SDL_NumJoysticks() > 0 && SDL_IsGameController(0)) {
        g_controller = SDL_GameControllerOpen(0);
    }
#endif
}

void InputManager::shutdown() {
#ifndef __SWITCH__
    if (g_controller) {
        SDL_GameControllerClose(g_controller);
        g_controller = nullptr;
    }
#endif
}

void InputManager::inject_synthetic_press(SwitchBtn b) {
    if (b < SwitchBtn::COUNT) {
        synthetic_mask_ |= (1u << static_cast<int>(b));
    }
}

void InputManager::poll(InputState& out, int win_w, int win_h) {
    out.pointer_clicked = false;
    out.nav_up = out.nav_down = out.nav_left = out.nav_right = false;
    out.quit_requested = false;

    uint32_t mask = synthetic_mask_;
    synthetic_mask_ = 0;

#ifdef __SWITCH__
    (void)win_w;
    (void)win_h;
    if (g_pad_ready) {
        padUpdate(&g_pad);
        u64 kHeld = padGetButtons(&g_pad);

        // Exact Nintendo Switch physical layout via libnx HidNpadButton_*
        if (kHeld & HidNpadButton_A)     mask |= (1u << static_cast<int>(SwitchBtn::A));
        if (kHeld & HidNpadButton_B)     mask |= (1u << static_cast<int>(SwitchBtn::B));
        if (kHeld & HidNpadButton_X)     mask |= (1u << static_cast<int>(SwitchBtn::X));
        if (kHeld & HidNpadButton_Y)     mask |= (1u << static_cast<int>(SwitchBtn::Y));
        if (kHeld & HidNpadButton_Up)    mask |= (1u << static_cast<int>(SwitchBtn::UP));
        if (kHeld & HidNpadButton_Down)  mask |= (1u << static_cast<int>(SwitchBtn::DOWN));
        if (kHeld & HidNpadButton_Left)  mask |= (1u << static_cast<int>(SwitchBtn::LEFT));
        if (kHeld & HidNpadButton_Right) mask |= (1u << static_cast<int>(SwitchBtn::RIGHT));
        if (kHeld & HidNpadButton_L)     mask |= (1u << static_cast<int>(SwitchBtn::L));
        if (kHeld & HidNpadButton_R)     mask |= (1u << static_cast<int>(SwitchBtn::R));
        if (kHeld & HidNpadButton_ZL)    mask |= (1u << static_cast<int>(SwitchBtn::ZL));
        if (kHeld & HidNpadButton_ZR)    mask |= (1u << static_cast<int>(SwitchBtn::ZR));
        if (kHeld & HidNpadButton_Plus)  mask |= (1u << static_cast<int>(SwitchBtn::PLUS));
        if (kHeld & HidNpadButton_Minus) mask |= (1u << static_cast<int>(SwitchBtn::MINUS));

        // Left analog stick for smooth menu navigation
        HidAnalogStickState stick = padGetStickPos(&g_pad, 0);
        if (stick_cooldown_ > 0) --stick_cooldown_;
        if (stick_cooldown_ == 0) {
            constexpr s32 DEADZONE = 16000;
            if (stick.y > DEADZONE)       { out.nav_up = true; stick_cooldown_ = 12; }
            else if (stick.y < -DEADZONE) { out.nav_down = true; stick_cooldown_ = 12; }
            else if (stick.x < -DEADZONE) { out.nav_left = true; stick_cooldown_ = 12; }
            else if (stick.x > DEADZONE)  { out.nav_right = true; stick_cooldown_ = 12; }
        }

        // Handheld touch screen -> virtual 320x200 click (accounting for 960x720 centered viewport at x=160)
        static s32 prev_touch_count = 0;
        HidTouchScreenState touch = {0};
        if (hidGetTouchScreenStates(&touch, 1)) {
            if (touch.count > 0 && prev_touch_count == 0) {
                int tx = static_cast<int>(touch.touches[0].x) - 160;
                int ty = static_cast<int>(touch.touches[0].y);
                if (tx >= 0 && tx < 960 && ty >= 0 && ty < 720) {
                    out.pointer_clicked = true;
                    out.pointer_x = tx * 320 / 960;
                    out.pointer_y = ty * 200 / 720;
                }
            }
            prev_touch_count = touch.count;
        }
    }
#else
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) {
            out.quit_requested = true;
        } else if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
            if (win_w > 0 && win_h > 0) {
                out.pointer_clicked = true;
                out.pointer_x = ev.button.x * 320 / win_w;
                out.pointer_y = ev.button.y * 200 / win_h;
            }
        } else if (ev.type == SDL_CONTROLLERDEVICEADDED && !g_controller) {
            if (SDL_IsGameController(ev.cdevice.which)) {
                g_controller = SDL_GameControllerOpen(ev.cdevice.which);
            }
        } else if (ev.type == SDL_CONTROLLERDEVICEREMOVED && g_controller) {
            SDL_GameControllerClose(g_controller);
            g_controller = nullptr;
        }
    }

    const Uint8* ks = SDL_GetKeyboardState(nullptr);
    if (ks[SDL_SCANCODE_L] || ks[SDL_SCANCODE_RETURN] || ks[SDL_SCANCODE_Z]) mask |= (1u << static_cast<int>(SwitchBtn::A));
    if (ks[SDL_SCANCODE_K] || ks[SDL_SCANCODE_BACKSPACE] || ks[SDL_SCANCODE_X]) mask |= (1u << static_cast<int>(SwitchBtn::B));
    if (ks[SDL_SCANCODE_I] || ks[SDL_SCANCODE_C]) mask |= (1u << static_cast<int>(SwitchBtn::X));
    if (ks[SDL_SCANCODE_J] || ks[SDL_SCANCODE_V]) mask |= (1u << static_cast<int>(SwitchBtn::Y));
    if (ks[SDL_SCANCODE_UP] || ks[SDL_SCANCODE_W]) mask |= (1u << static_cast<int>(SwitchBtn::UP));
    if (ks[SDL_SCANCODE_DOWN] || ks[SDL_SCANCODE_S]) mask |= (1u << static_cast<int>(SwitchBtn::DOWN));
    if (ks[SDL_SCANCODE_LEFT] || ks[SDL_SCANCODE_A]) mask |= (1u << static_cast<int>(SwitchBtn::LEFT));
    if (ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D]) mask |= (1u << static_cast<int>(SwitchBtn::RIGHT));
    if (ks[SDL_SCANCODE_Q]) mask |= (1u << static_cast<int>(SwitchBtn::L));
    if (ks[SDL_SCANCODE_E]) mask |= (1u << static_cast<int>(SwitchBtn::R));
    if (ks[SDL_SCANCODE_1]) mask |= (1u << static_cast<int>(SwitchBtn::ZL));
    if (ks[SDL_SCANCODE_3]) mask |= (1u << static_cast<int>(SwitchBtn::ZR));
    if (ks[SDL_SCANCODE_ESCAPE]) mask |= (1u << static_cast<int>(SwitchBtn::PLUS));
    if (ks[SDL_SCANCODE_TAB] || ks[SDL_SCANCODE_H]) mask |= (1u << static_cast<int>(SwitchBtn::MINUS));

    if (g_controller) {
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_B)) mask |= (1u << static_cast<int>(SwitchBtn::A));
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_A)) mask |= (1u << static_cast<int>(SwitchBtn::B));
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_Y)) mask |= (1u << static_cast<int>(SwitchBtn::X));
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_X)) mask |= (1u << static_cast<int>(SwitchBtn::Y));
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_DPAD_UP))    mask |= (1u << static_cast<int>(SwitchBtn::UP));
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_DPAD_DOWN))  mask |= (1u << static_cast<int>(SwitchBtn::DOWN));
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_DPAD_LEFT))  mask |= (1u << static_cast<int>(SwitchBtn::LEFT));
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) mask |= (1u << static_cast<int>(SwitchBtn::RIGHT));
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_LEFTSHOULDER))  mask |= (1u << static_cast<int>(SwitchBtn::L));
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) mask |= (1u << static_cast<int>(SwitchBtn::R));
        if (SDL_GameControllerGetAxis(g_controller, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 12000)  mask |= (1u << static_cast<int>(SwitchBtn::ZL));
        if (SDL_GameControllerGetAxis(g_controller, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 12000) mask |= (1u << static_cast<int>(SwitchBtn::ZR));
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_START)) mask |= (1u << static_cast<int>(SwitchBtn::PLUS));
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_BACK))  mask |= (1u << static_cast<int>(SwitchBtn::MINUS));
    }
#endif

    out.prev_mask = prev_mask_;
    out.held_mask = mask;
    out.down_mask = mask & (~prev_mask_);
    prev_mask_ = mask;

    if (out.is_down(SwitchBtn::UP))    out.nav_up = true;
    if (out.is_down(SwitchBtn::DOWN))  out.nav_down = true;
    if (out.is_down(SwitchBtn::LEFT))  out.nav_left = true;
    if (out.is_down(SwitchBtn::RIGHT)) out.nav_right = true;
}
