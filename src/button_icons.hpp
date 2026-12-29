#pragma once
#include "assets.hpp"
#include "input.hpp"
#include <cstdint>

class SoftFB {
public:
    static constexpr int W = 320;
    static constexpr int H = 200;

    uint32_t pixels[W * H]{};

    void clear(uint32_t argb);
    void put_pixel(int x, int y, uint32_t argb);
    void fill_rect(int x, int y, int w, int h, uint32_t argb);
    void fill_rect_alpha(int x, int y, int w, int h, uint32_t argb, uint8_t alpha);
    void draw_rect(int x, int y, int w, int h, uint32_t argb);
    void fill_circle(int cx, int cy, int r, uint32_t argb);
    void draw_circle(int cx, int cy, int r, uint32_t argb);

    void blit_crx(const CrxImage& crx, int scroll_x = 0, int y_start = 0, int y_end = H);
    void blend_crx(const CrxImage& crx, float alpha, int y_start = 0, int y_end = H);
    void blit_castle_bgs(const CastleBgs& bgs, const Palette& pal, int scroll_x);
    void blit_sprite(const Sprite& sp, const Palette& pal, int dst_x, int dst_y, bool flip_x = false);
    void blit_sprite_clipped(const Sprite& sp, const Palette& pal, int dst_x, int dst_y, int max_y);
    void blit_sprite_scaled(const Sprite& sp, const Palette& pal, int dst_x, int dst_y, int dst_w, int dst_h);
    void apply_fade(float factor);
    void draw_text(const BitmapFont& font, const char* text, int x, int y, uint32_t color, uint32_t shadow = 0xFF000000);
    void draw_mini_text(const char* text, int x, int y, uint32_t color);

    void draw_switch_button(SwitchBtn btn, int cx, int cy, bool highlighted = false, int scale = 1);
    void draw_switch_button_compact(SwitchBtn btn, int cx, int cy, bool highlighted = false, bool completed = false);

    void draw_switch_controller_diagram(int x, int y, SwitchBtn active_btn, DifficultyTier tier);
};
