#include "button_icons.hpp"
#include <algorithm>
#include <cctype>
#include <cstring>

struct MiniGlyph { char ch; uint8_t rows[7]; };
static const MiniGlyph MINI_GLYPHS[] = {
    {'A', {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}},
    {'B', {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}},
    {'C', {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}},
    {'D', {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}},
    {'E', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}},
    {'F', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}},
    {'G', {0x0E,0x11,0x10,0x17,0x11,0x11,0x0E}},
    {'H', {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}},
    {'I', {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}},
    {'J', {0x07,0x02,0x02,0x02,0x12,0x12,0x0C}},
    {'K', {0x11,0x12,0x14,0x18,0x14,0x12,0x11}},
    {'L', {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}},
    {'M', {0x11,0x1B,0x15,0x11,0x11,0x11,0x11}},
    {'N', {0x11,0x19,0x15,0x13,0x11,0x11,0x11}},
    {'O', {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}},
    {'P', {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}},
    {'Q', {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}},
    {'R', {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}},
    {'S', {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}},
    {'T', {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}},
    {'U', {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}},
    {'V', {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}},
    {'W', {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}},
    {'X', {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}},
    {'Y', {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}},
    {'Z', {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}},
    {'0', {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}},
    {'1', {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}},
    {'2', {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}},
    {'3', {0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}},
    {'4', {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}},
    {'5', {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}},
    {'6', {0x0E,0x10,0x1E,0x11,0x11,0x11,0x0E}},
    {'7', {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}},
    {'8', {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}},
    {'9', {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}},
    {'+', {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}},
    {'-', {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}},
    {':', {0x00,0x04,0x04,0x00,0x04,0x04,0x00}},
    {'%', {0x19,0x1A,0x02,0x04,0x08,0x0B,0x13}},
    {'/', {0x01,0x02,0x02,0x04,0x08,0x08,0x10}},
    {'(', {0x02,0x04,0x08,0x08,0x08,0x04,0x02}},
    {')', {0x08,0x04,0x02,0x02,0x02,0x04,0x08}},
    {'!', {0x04,0x04,0x04,0x04,0x04,0x00,0x04}},
    {'.', {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}},
    {'=', {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}},
    {'^', {0x04,0x0E,0x1F,0x04,0x04,0x04,0x04}},
    {'v', {0x04,0x04,0x04,0x04,0x1F,0x0E,0x04}},
    {'<', {0x04,0x0C,0x1F,0x1F,0x0C,0x04,0x00}},
    {'>', {0x04,0x06,0x1F,0x1F,0x06,0x04,0x00}},
};

void SoftFB::clear(uint32_t argb) { std::fill(pixels, pixels + W * H, argb); }

void SoftFB::put_pixel(int x, int y, uint32_t argb) {
    if (x >= 0 && x < W && y >= 0 && y < H) pixels[y * W + x] = argb;
}

void SoftFB::fill_rect(int x, int y, int w, int h, uint32_t argb) {
    int x0 = std::max(0, x), y0 = std::max(0, y);
    int x1 = std::min(W, x + w), y1 = std::min(H, y + h);
    for (int py = y0; py < y1; ++py) {
        uint32_t* row = pixels + py * W;
        for (int px = x0; px < x1; ++px) row[px] = argb;
    }
}

void SoftFB::fill_rect_alpha(int x, int y, int w, int h, uint32_t argb, uint8_t alpha) {
    int x0 = std::max(0, x), y0 = std::max(0, y);
    int x1 = std::min(W, x + w), y1 = std::min(H, y + h);
    uint32_t sr = (argb >> 16) & 0xFF, sg = (argb >> 8) & 0xFF, sb = argb & 0xFF;
    uint32_t inv = 255 - alpha;
    for (int py = y0; py < y1; ++py) {
        uint32_t* row = pixels + py * W;
        for (int px = x0; px < x1; ++px) {
            uint32_t d = row[px];
            uint32_t dr = (d >> 16) & 0xFF, dg = (d >> 8) & 0xFF, db = d & 0xFF;
            row[px] = 0xFF000000u |
                      (((sr * alpha + dr * inv) / 255) << 16) |
                      (((sg * alpha + dg * inv) / 255) << 8) |
                      ((sb * alpha + db * inv) / 255);
        }
    }
}

void SoftFB::draw_rect(int x, int y, int w, int h, uint32_t argb) {
    for (int px = x; px < x + w; ++px) { put_pixel(px, y, argb); put_pixel(px, y + h - 1, argb); }
    for (int py = y; py < y + h; ++py) { put_pixel(x, py, argb); put_pixel(x + w - 1, py, argb); }
}

void SoftFB::fill_circle(int cx, int cy, int r, uint32_t argb) {
    for (int dy = -r; dy <= r; ++dy)
        for (int dx = -r; dx <= r; ++dx)
            if (dx * dx + dy * dy <= r * r) put_pixel(cx + dx, cy + dy, argb);
}

void SoftFB::draw_circle(int cx, int cy, int r, uint32_t argb) {
    for (int dy = -r; dy <= r; ++dy)
        for (int dx = -r; dx <= r; ++dx) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= r * r && d2 >= (r - 1) * (r - 1)) put_pixel(cx + dx, cy + dy, argb);
        }
}

void SoftFB::blit_crx(const CrxImage& crx, int scroll_x, int y_start, int y_end) {
    if (!crx.loaded) return;
    int ys = std::max(0, y_start), ye = std::min(H, y_end);
    int sx = ((scroll_x % W) + W) % W;
    for (int y = ys; y < ye; ++y) {
        const uint8_t* src_row = crx.pixels.data() + y * W;
        uint32_t* dst_row = pixels + y * W;
        for (int x = 0; x < W; ++x) dst_row[x] = crx.palette.colors[src_row[(x + sx) % W]];
    }
}

void SoftFB::blend_crx(const CrxImage& crx, float alpha, int y_start, int y_end) {
    if (!crx.loaded || alpha <= 0.0f) return;
    if (alpha >= 0.995f) { blit_crx(crx, 0, y_start, y_end); return; }
    int ys = std::max(0, y_start), ye = std::min(H, y_end);
    uint32_t a = static_cast<uint32_t>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
    uint32_t inv = 255u - a;
    for (int y = ys; y < ye; ++y) {
        const uint8_t* src_row = crx.pixels.data() + y * W;
        uint32_t* dst_row = pixels + y * W;
        for (int x = 0; x < W; ++x) {
            uint32_t s = crx.palette.colors[src_row[x]];
            uint32_t d = dst_row[x];
            uint32_t r = (((s >> 16) & 0xFF) * a + ((d >> 16) & 0xFF) * inv) / 255u;
            uint32_t g = (((s >> 8)  & 0xFF) * a + ((d >> 8)  & 0xFF) * inv) / 255u;
            uint32_t b = ((s & 0xFF) * a + (d & 0xFF) * inv) / 255u;
            dst_row[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    }
}

void SoftFB::blit_sprite_scaled(const Sprite& sp, const Palette& pal, int dst_x, int dst_y, int dst_w, int dst_h) {
    if (!pal.loaded || sp.w == 0 || sp.h == 0 || dst_w <= 0 || dst_h <= 0) return;
    for (int dy = 0; dy < dst_h; ++dy) {
        int py = dst_y + dy;
        if (py < 0 || py >= H) continue;
        int sy = (dy * sp.h) / dst_h;
        const uint8_t* srow = sp.pixels.data() + sy * sp.w;
        uint32_t* drow = pixels + py * W;
        for (int dx = 0; dx < dst_w; ++dx) {
            int px = dst_x + dx;
            if (px < 0 || px >= W) continue;
            int sx = (dx * sp.w) / dst_w;
            uint8_t idx = srow[sx];
            if (idx != 0) drow[px] = pal.colors[idx];
        }
    }
}

void SoftFB::apply_fade(float factor) {
    if (factor >= 0.995f) return;
    if (factor <= 0.005f) { clear(0xFF000000u); return; }
    uint32_t f = static_cast<uint32_t>(std::clamp(factor, 0.0f, 1.0f) * 256.0f);
    for (int i = 0; i < W * H; ++i) {
        uint32_t c = pixels[i];
        uint32_t r = (((c >> 16) & 0xFF) * f) >> 8;
        uint32_t g = (((c >> 8)  & 0xFF) * f) >> 8;
        uint32_t b = ((c & 0xFF) * f) >> 8;
        pixels[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
    }
}

void SoftFB::blit_castle_bgs(const CastleBgs& bgs, const Palette& pal, int scroll_x) {
    if (!bgs.loaded || !pal.loaded || bgs.screens.empty()) return;
    int total_w = static_cast<int>(bgs.screens.size()) * CastleBgs::SCREEN_W;
    int sx = ((scroll_x % total_w) + total_w) % total_w;

    for (int y = 0; y < CastleBgs::HEIGHT; ++y) {
        uint32_t* dst_row = pixels + (CastleBgs::Y_OFFSET + y) * W;
        for (int x = 0; x < W; ++x) {
            int gx = (sx + x) % total_w;
            int sc = gx / CastleBgs::SCREEN_W;
            int lx = gx % CastleBgs::SCREEN_W;
            uint8_t idx = bgs.screens[sc][y * CastleBgs::SCREEN_W + lx];
            dst_row[x] = pal.colors[idx];
        }
    }
}

void SoftFB::blit_sprite_clipped(const Sprite& sp, const Palette& pal, int dst_x, int dst_y, int max_y) {
    if (!pal.loaded || sp.w == 0 || sp.h == 0) return;
    int lim_y = std::min(H, max_y);
    for (int sy = 0; sy < sp.h; ++sy) {
        int py = dst_y + sy;
        if (py < 0 || py >= lim_y) continue;
        const uint8_t* srow = sp.pixels.data() + sy * sp.w;
        uint32_t* drow = pixels + py * W;
        for (int sx = 0; sx < sp.w; ++sx) {
            uint8_t idx = srow[sx];
            if (idx == 0) continue;
            int px = dst_x + sx;
            if (px >= 0 && px < W) drow[px] = pal.colors[idx];
        }
    }
}

void SoftFB::blit_sprite(const Sprite& sp, const Palette& pal, int dst_x, int dst_y, bool flip_x) {
    if (!pal.loaded || sp.w == 0 || sp.h == 0) return;
    for (int sy = 0; sy < sp.h; ++sy) {
        int py = dst_y + sy;
        if (py < 0 || py >= H) continue;
        const uint8_t* srow = sp.pixels.data() + sy * sp.w;
        uint32_t* drow = pixels + py * W;
        for (int sx = 0; sx < sp.w; ++sx) {
            uint8_t idx = srow[flip_x ? (sp.w - 1 - sx) : sx];
            if (idx == 0) continue;
            int px = dst_x + sx;
            if (px >= 0 && px < W) drow[px] = pal.colors[idx];
        }
    }
}

void SoftFB::draw_text(const BitmapFont& font, const char* text, int x, int y, uint32_t color, uint32_t shadow) {
    if (!text) return;
    if (!font.loaded) { draw_mini_text(text, x, y, color); return; }
    int cx = x;
    for (const char* p = text; *p; ++p) {
        unsigned char ch = static_cast<unsigned char>(*p);
        if (ch < font.first_char || ch >= font.first_char + font.num_chars) { cx += font.glyph_w; continue; }
        char key[32];
        std::snprintf(key, sizeof(key), "%s_%u", font.prefix.c_str(), static_cast<unsigned>(ch));
        const Sprite* sp = font.bank.get(key);
        if (sp) {
            for (int sy = 0; sy < sp->h; ++sy)
                for (int sx = 0; sx < sp->w; ++sx)
                    if (sp->pixels[sy * sp->w + sx] != 0) {
                        if (shadow != 0) put_pixel(cx + sx + 1, y + sy + 1, shadow);
                        put_pixel(cx + sx, y + sy, color);
                    }
            cx += sp->w;
        } else {
            cx += font.glyph_w;
        }
    }
}

void SoftFB::draw_mini_text(const char* text, int x, int y, uint32_t color) {
    if (!text) return;
    int cx = x;
    for (const char* p = text; *p; ++p) {
        char c = *p;
        if (c != 'v') c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        const MiniGlyph* g = nullptr;
        for (const auto& mg : MINI_GLYPHS) { if (mg.ch == c) { g = &mg; break; } }
        if (g) {
            for (int ry = 0; ry < 7; ++ry) {
                uint8_t bits = g->rows[ry];
                for (int rx = 0; rx < 5; ++rx)
                    if (bits & (0x10u >> rx)) put_pixel(cx + rx, y + ry, color);
            }
        }
        cx += 6;
    }
}

void SoftFB::draw_switch_button_compact(SwitchBtn btn, int cx, int cy, bool highlighted, bool completed) {
    uint32_t bg = switch_btn_color(btn);
    if (completed) {
        uint32_t r = ((bg >> 16) & 0xFF) / 2 + 40;
        uint32_t g = ((bg >> 8) & 0xFF) / 2 + 20;
        uint32_t b = (bg & 0xFF) / 2 + 20;
        bg = 0xFF000000u | (r << 16) | (g << 8) | b;
    }
    uint32_t border = highlighted ? 0xFFFFFFFF : (completed ? 0xFF553333 : 0xFF101018);
    uint32_t fg = completed ? 0xFFDDDDCC : ((btn == SwitchBtn::B) ? 0xFF101018 : 0xFFFFFFFF);
    bool is_shoulder = (btn == SwitchBtn::L || btn == SwitchBtn::R || btn == SwitchBtn::ZL || btn == SwitchBtn::ZR);
    bool is_dpad = (btn == SwitchBtn::UP || btn == SwitchBtn::DOWN || btn == SwitchBtn::LEFT || btn == SwitchBtn::RIGHT);

    if (highlighted) {
        if (is_shoulder) fill_rect(cx - 9, cy - 6, 18, 12, 0xFFFFFFFF);
        else             fill_rect(cx - 8, cy - 8, 16, 16, 0xFFFFFFFF);
    }

    if (is_shoulder) {
        fill_rect(cx - 8, cy - 5, 16, 10, border);
        fill_rect(cx - 7, cy - 4, 14, 8, bg);
        const char* lbl = switch_btn_name(btn);
        int lw = static_cast<int>(std::strlen(lbl)) * 6 - 1;
        draw_mini_text(lbl, cx - lw / 2, cy - 3, fg);
    } else if (is_dpad) {
        fill_rect(cx - 6, cy - 6, 12, 12, border);
        fill_rect(cx - 5, cy - 5, 10, 10, bg);
        const char* arrow = "^";
        if (btn == SwitchBtn::DOWN)  arrow = "v";
        if (btn == SwitchBtn::LEFT)  arrow = "<";
        if (btn == SwitchBtn::RIGHT) arrow = ">";
        draw_mini_text(arrow, cx - 2, cy - 3, 0xFF101820);
    } else {
        fill_circle(cx, cy, 6, border);
        fill_circle(cx, cy, 5, bg);
        draw_mini_text(switch_btn_name(btn), cx - 2, cy - 3, fg);
    }
}

void SoftFB::draw_switch_button(SwitchBtn btn, int cx, int cy, bool highlighted, int scale) {
    uint32_t bg = switch_btn_color(btn);
    uint32_t border = highlighted ? 0xFFFFFFFF : 0xFF181820;
    uint32_t fg = (btn == SwitchBtn::B) ? 0xFF181820 : 0xFFFFFFFF;

    bool is_shoulder = (btn == SwitchBtn::L || btn == SwitchBtn::R || btn == SwitchBtn::ZL || btn == SwitchBtn::ZR);
    bool is_dpad = (btn == SwitchBtn::UP || btn == SwitchBtn::DOWN || btn == SwitchBtn::LEFT || btn == SwitchBtn::RIGHT);

    if (highlighted) {
        if (is_shoulder) fill_rect(cx - 11 * scale, cy - 7 * scale, 22 * scale, 14 * scale, 0xFFFFF066);
        else             fill_circle(cx, cy, 9 * scale + 1, 0xFFFFF066);
    }

    if (is_shoulder) {
        int hw = 10 * scale, hh = 6 * scale;
        fill_rect(cx - hw, cy - hh, hw * 2, hh * 2, border);
        fill_rect(cx - hw + 1, cy - hh + 1, hw * 2 - 2, hh * 2 - 2, bg);
        const char* lbl = switch_btn_name(btn);
        int lw = static_cast<int>(std::strlen(lbl)) * 6 - 1;
        draw_mini_text(lbl, cx - lw / 2, cy - 3, fg);
    } else if (is_dpad) {
        int hw = 8 * scale;
        fill_rect(cx - hw, cy - hw, hw * 2, hw * 2, border);
        fill_rect(cx - hw + 1, cy - hw + 1, hw * 2 - 2, hw * 2 - 2, bg);
        const char* arrow = "^";
        if (btn == SwitchBtn::DOWN)  arrow = "v";
        if (btn == SwitchBtn::LEFT)  arrow = "<";
        if (btn == SwitchBtn::RIGHT) arrow = ">";
        draw_mini_text(arrow, cx - 2, cy - 3, 0xFF101820);
    } else {
        int r = 8 * scale;
        fill_circle(cx, cy, r, border);
        fill_circle(cx, cy, r - 1, bg);
        draw_mini_text(switch_btn_name(btn), cx - 2, cy - 3, fg);
    }
}

void SoftFB::draw_switch_controller_diagram(int x, int y, SwitchBtn active_btn, DifficultyTier tier) {
    int n_btns = tier_button_count(tier);
    fill_rect_alpha(x, y, 180, 62, 0xFF161822, 230);
    draw_rect(x, y, 180, 62, 0xFF5A6578);

    fill_rect(x + 2, y + 14, 18, 44, 0xFF00A8E8);
    fill_rect(x + 160, y + 14, 18, 44, 0xFFE60012);
    fill_rect(x + 56, y + 16, 68, 40, 0xFF232836);
    draw_rect(x + 56, y + 16, 68, 40, 0xFF455068);
    draw_mini_text("SWITCH", x + 72, y + 26, 0xFFAAB8CC);
    const char* tname = (tier == DifficultyTier::TIER1_4BTN) ? "4-BTN" :
                        (tier == DifficultyTier::TIER2_8BTN) ? "8-BTN" : "12-BTN";
    draw_mini_text(tname, x + 74, y + 38, 0xFFFFE040);

    if (n_btns >= 12) {
        draw_switch_button(SwitchBtn::ZL, x + 16,  y + 7, active_btn == SwitchBtn::ZL);
        draw_switch_button(SwitchBtn::L,  x + 42,  y + 7, active_btn == SwitchBtn::L);
        draw_switch_button(SwitchBtn::R,  x + 138, y + 7, active_btn == SwitchBtn::R);
        draw_switch_button(SwitchBtn::ZR, x + 164, y + 7, active_btn == SwitchBtn::ZR);
    }
    if (n_btns >= 8) {
        int dcx = x + 36, dcy = y + 36;
        draw_switch_button(SwitchBtn::UP,    dcx,      dcy - 12, active_btn == SwitchBtn::UP);
        draw_switch_button(SwitchBtn::DOWN,  dcx,      dcy + 12, active_btn == SwitchBtn::DOWN);
        draw_switch_button(SwitchBtn::LEFT,  dcx - 13, dcy,      active_btn == SwitchBtn::LEFT);
        draw_switch_button(SwitchBtn::RIGHT, dcx + 13, dcy,      active_btn == SwitchBtn::RIGHT);
    } else {
        draw_mini_text("LOCK", x + 24, y + 33, 0xFF606878);
    }
    int fcx = x + 144, fcy = y + 36;
    draw_switch_button(SwitchBtn::X, fcx,      fcy - 12, active_btn == SwitchBtn::X);
    draw_switch_button(SwitchBtn::A, fcx + 13, fcy,      active_btn == SwitchBtn::A);
    draw_switch_button(SwitchBtn::B, fcx,      fcy + 12, active_btn == SwitchBtn::B);
    draw_switch_button(SwitchBtn::Y, fcx - 13, fcy,      active_btn == SwitchBtn::Y);
}
