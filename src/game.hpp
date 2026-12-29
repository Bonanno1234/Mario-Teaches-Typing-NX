#pragma once
#include "assets.hpp"
#include "audio.hpp"
#include "button_icons.hpp"
#include "input.hpp"
#include <cstdint>
#include <string>
#include <vector>

enum class GameScreen {
    LOGO,
    GREET,
    MAIN_MENU,
    WORLD_OUTSIDE,
    WORLD_UNDERWATER,
    WORLD_CASTLE,
    PRACTICE,
    REPORT_CARD,
    PREFS,
    CONTROLLER_GUIDE,
    STAGE_RESULT
};

enum class PlayableChar : int {
    MARIO = 0,
    LUIGI = 1,
    PRINCESS = 2
};

struct SaveProfile {
    uint32_t magic = 0x4D544E58;
    int character = 0;
    int best_apm[4] = {0, 0, 0, 0};
    int best_acc[4] = {0, 0, 0, 0};
    int best_combo[4] = {0, 0, 0, 0};
    int total_hits = 0;
    int total_errors = 0;
    int cleared_mask = 0;
    int music_on = 1;
    int sfx_on = 1;
};

struct OutsideTarget {
    float world_x = 160.0f;
    float y = 76.0f;
    float base_y = 76.0f;
    int kind = 0;
    SwitchBtn btn = SwitchBtn::A;
    bool smashed = false;
    bool shell_active = false;
    float shell_vx = 0.0f;
    float bump_vy = 0.0f;
    int anim_seed = 0;
};

struct Particle {
    float x = 0.0f, y = 0.0f;
    float vx = 0.0f, vy = 0.0f;
    int life = 0;
    int kind = 0;
};

struct SeaBubble {
    float world_x = 100.0f;
    float y = 170.0f;
    float speed = 0.45f;
    float phase = 0.0f;
};

class Game {
public:
    bool init(const std::string& romfs_dir, const std::string& save_path, bool headless = false);
    void shutdown();

    void update(const InputState& in, float dt);
    void render();

    bool should_quit() const { return quit_; }
    const SoftFB& framebuffer() const { return fb_; }

    void jump_to_screen(GameScreen scr);
    GameScreen current_screen() const { return screen_; }
    SwitchBtn expected_next_button() const;

private:
    void start_world(GameScreen world, DifficultyTier tier, const std::string& lee_file);
    void build_outside_course();
    void finish_stage();
    void load_save();
    void write_save() const;

    const Palette& active_char_palette() const;
    char active_char_prefix() const;
    const char* active_char_name() const;
    const Sprite* get_idle_sprite(int tick) const;
    DifficultyTier resolved_tier(GameScreen world) const;

    void render_logo_1to1();
    void render_greet_1to1();
    void render_main_menu();
    void render_outside_1to1();
    void render_water_1to1();
    void render_castle_1to1();
    void render_classic_hud(int y_base, SwitchBtn active_btn, bool draw_center_btn);
    void render_conveyor_bar(int cursor_x, int cy);
    void render_practice();
    void render_report_card();
    void render_prefs();
    void render_controller_guide();
    void render_stage_result();
    void render_pause_overlay();

    AssetManager assets_;
    AudioEngine audio_;
    SoftFB fb_;
    SaveProfile save_;
    std::string save_path_;
    std::vector<std::string> idle_frames_[3];

    GameScreen screen_ = GameScreen::LOGO;
    GameScreen return_screen_ = GameScreen::MAIN_MENU;
    bool paused_ = false;
    bool quit_ = false;

    float timer_ = 0.0f;
    int frame_count_ = 0;
    int intro_letters_sfx_ = 0;
    bool intro_voc_played_ = false;
    int menu_sel_ = 0;
    int pref_sel_ = 0;
    int pause_sel_ = 0;

    int tier_mode_ = 0; // 0=AUTO (4/8/12), 1=4-BTN, 2=8-BTN, 3=12-BTN
    DifficultyTier practice_tier_ = DifficultyTier::TIER1_4BTN;
    DifficultyTier active_tier_ = DifficultyTier::TIER1_4BTN;
    std::vector<SwitchBtn> sequence_;
    size_t seq_index_ = 0;

    float cam_x_ = 0.0f;
    float shake_timer_ = 0.0f;
    float conveyor_slide_ = 0.0f;

    float world_x_ = 40.0f;
    float target_world_x_ = 40.0f;
    float char_vx_ = 0.0f;
    float char_y_ = 90.0f;
    float char_vy_ = 0.0f;
    float idle_timer_ = 0.0f;
    bool is_moving_ = false;

    std::vector<OutsideTarget> outside_targets_;
    std::vector<Particle> particles_;
    float sky_bonus_timer_ = 0.0f;
    bool sky_bonus_done_ = false;
    static constexpr int kSkyCoinCount = 11;
    bool sky_coins_got_[kSkyCoinCount] = {};
    float sky_coin_sparkle_[kSkyCoinCount] = {};

    float biter_world_x_ = -70.0f;
    float octo_world_x_ = 260.0f;
    float octo_y_ = 96.0f;
    float octo_vy_ = 0.0f;
    SeaBubble bubbles_[3];

    float thwomp_y_[3] = {40.0f, 40.0f, 40.0f};
    float thwomp_vy_[3] = {0.0f, 0.0f, 0.0f};
    bool thwomp_triggered_[3] = {false, false, false};
    bool thwomp_landed_[3] = {false, false, false};
    float quicksand_sink_ = 0.0f;
    bool in_pipe_ = false;
    int active_pipe_id_ = 0;
    float pipe_progress_ = 0.0f;

    int anim_tick_ = 0;
    int jump_timer_ = 0;
    int hurt_timer_ = 0;
    int feedback_timer_ = 0;
    bool last_hit_ok_ = true;

    float stage_elapsed_ = 0.0f;
    int stage_hits_ = 0;
    int stage_errors_ = 0;
    int stage_combo_ = 0;
    int stage_max_combo_ = 0;
    int stage_last_apm_ = 0;
    int stage_last_acc_ = 100;
    int stage_world_idx_ = 0;
};
