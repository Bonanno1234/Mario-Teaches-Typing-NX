#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Exact Nintendo Switch controller button enum (Nintendo layout: Right=A, Bottom=B, Top=X, Left=Y)
enum class SwitchBtn : uint8_t {
    // Tier 1: Outside (Beginner) - 4 face buttons
    A = 0,
    B = 1,
    X = 2,
    Y = 3,
    // Tier 2: Underwater (Intermediate) - +4 D-Pad = 8 buttons
    UP = 4,
    DOWN = 5,
    LEFT = 6,
    RIGHT = 7,
    // Tier 3: Castle (Advanced) - +4 Shoulders/Triggers = 12 buttons
    L = 8,
    R = 9,
    ZL = 10,
    ZR = 11,
    // System buttons
    PLUS = 12,
    MINUS = 13,
    COUNT = 14,
    NONE = 255
};

enum class DifficultyTier : int {
    TIER1_4BTN  = 0, // A, B, X, Y (4 buttons)
    TIER2_8BTN  = 1, // + D-Pad Up, Down, Left, Right (8 buttons)
    TIER3_12BTN = 2  // + L, R, ZL, ZR (12 buttons)
};

inline int tier_button_count(DifficultyTier t) {
    switch (t) {
        case DifficultyTier::TIER1_4BTN:  return 4;
        case DifficultyTier::TIER2_8BTN:  return 8;
        case DifficultyTier::TIER3_12BTN: return 12;
    }
    return 4;
}

const char* switch_btn_name(SwitchBtn b);
uint32_t switch_btn_color(SwitchBtn b); // ARGB8888

struct InputState {
    uint32_t held_mask = 0;
    uint32_t down_mask = 0;
    uint32_t prev_mask = 0;

    // Menu navigation repeat helpers (D-Pad + Left Stick)
    bool nav_up = false;
    bool nav_down = false;
    bool nav_left = false;
    bool nav_right = false;

    // Touch screen / Mouse click in 320x200 virtual coordinates
    bool pointer_clicked = false;
    int pointer_x = 0;
    int pointer_y = 0;

    bool quit_requested = false;

    bool is_down(SwitchBtn b) const {
        return b < SwitchBtn::COUNT && ((down_mask & (1u << static_cast<int>(b))) != 0);
    }
    bool is_held(SwitchBtn b) const {
        return b < SwitchBtn::COUNT && ((held_mask & (1u << static_cast<int>(b))) != 0);
    }

    // Returns the first gameplay button (0..11) pressed this frame, or NONE
    SwitchBtn first_gameplay_btn_down() const {
        for (int i = 0; i < 12; ++i) {
            if (down_mask & (1u << i)) return static_cast<SwitchBtn>(i);
        }
        return SwitchBtn::NONE;
    }
};

class InputManager {
public:
    void init();
    void shutdown();
    void poll(InputState& out, int win_w, int win_h);
    void inject_synthetic_press(SwitchBtn b); // Used for automated VM verification

private:
    uint32_t prev_mask_ = 0;
    uint32_t synthetic_mask_ = 0;
    int stick_cooldown_ = 0;
};
