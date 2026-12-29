#pragma once
#include "input.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct Palette {
    std::array<uint32_t, 256> colors{};
    bool loaded = false;
};

struct CrxImage {
    int width = 320;
    int height = 200;
    Palette palette;
    std::vector<uint8_t> pixels; // 64000 bytes
    bool loaded = false;
};

// 4-screen (1280x129) scrolling Castle background from CASTLE.BGS
struct CastleBgs {
    static constexpr int SCREEN_W = 320;
    static constexpr int HEIGHT   = 129;
    static constexpr int Y_OFFSET = 26;
    std::vector<std::vector<uint8_t>> screens; // 4 x (320*129)
    bool loaded = false;
};

struct Sprite {
    uint16_t x = 0;
    uint16_t y = 0;
    uint16_t w = 0;
    uint16_t h = 0;
    std::vector<uint8_t> pixels;
};

struct AniFrame {
    uint16_t x = 0;
    uint16_t y = 0;
    Sprite sprite;
};

struct AniSequence {
    std::vector<AniFrame> frames;
    bool loaded = false;
};

struct SpriteBank {
    std::unordered_map<std::string, Sprite> sprites;
    std::vector<std::string> order;
    const Sprite* get(const std::string& name) const;
    const Sprite* get_by_index(size_t idx) const;
};

struct BitmapFont {
    int first_char = 32;
    int num_chars = 96;
    int glyph_w = 8;
    int glyph_h = 10;
    std::string prefix;
    SpriteBank bank;
    bool loaded = false;
};

struct VocSample {
    int sample_rate = 17857;
    std::vector<int16_t> pcm_44k;
    bool loaded = false;
};

struct XmiEvent {
    double time_sec = 0.0;
    uint8_t status = 0;
    uint8_t data1 = 0;
    uint8_t data2 = 0;
    double duration_sec = 0.15;
};

struct XmiTrack {
    std::vector<XmiEvent> events;
    double total_duration = 0.0;
    bool loaded = false;
};

class AssetManager {
public:
    bool init(const std::string& base_dir);

    std::vector<uint8_t> read_file(const std::string& filename) const;
    static std::vector<uint8_t> lzss_decompress(const uint8_t* src, size_t src_len, size_t max_out);

    bool load_palette(const std::string& gpo_name, Palette& out) const;
    bool load_crx(const std::string& crx_name, CrxImage& out) const;
    bool load_castle_bgs(const std::string& bgs_name, CastleBgs& out) const;
    bool load_ani(const std::string& ani_name, AniSequence& out) const;
    bool load_sprite_bank(const std::string& base_name, bool compressed_gco, SpriteBank& out) const;
    bool load_font(const std::string& font_base, const std::string& sprite_prefix, BitmapFont& out) const;
    bool load_msd(const std::string& msd_name);
    bool load_voc(const std::string& voc_name, VocSample& out) const;
    bool load_xmi(const std::string& xmi_name, XmiTrack& out) const;

    std::vector<SwitchBtn> load_lesson_buttons(const std::string& lee_name, DifficultyTier tier, size_t max_len = 90) const;
    const std::string& get_string(uint16_t id) const;

    CrxImage crx_logo, crx_greet, crx_greetbg, crx_mainmenu;
    CrxImage crx_outside, crx_water, crx_castle, crx_blackbrd;
    CrxImage crx_ocastle, crx_wcas, crx_endf, crx_outsky;
    CrxImage crx_rcard, crx_certif, crx_prefs, crx_help;
    CastleBgs castle_bgs;
    AniSequence ani_mout, ani_lout, ani_pout;

    Palette pal_mario, pal_luigi, pal_princess, pal_castle, pal_turtle, pal_biter, pal_finger;
    SpriteBank sp_walking, sp_outside, sp_water, sp_castle, sp_greet, sp_greet2, sp_practice, sp_idle, sp_finger;

    BitmapFont font3, font5, font7, font9;

    VocSample voc_welcome, voc_ready, voc_congrats, voc_toobad;
    XmiTrack bgm_menu, bgm_outside, bgm_water, bgm_castle;
    XmiTrack sfx_hit, sfx_err, sfx_jump, sfx_win, sfx_click;

private:
    std::string base_dir_;
    std::unordered_map<uint16_t, std::string> strings_;
    std::string empty_str_;
};
