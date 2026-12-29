#include "game.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>

struct Rect { int x, y, w, h; };
static constexpr Rect MENU_CARDS[6] = {
    {234,  10, 68, 29},
    {234,  41, 68, 29},
    {234,  72, 68, 29},
    {234, 103, 68, 29},
    {234, 134, 68, 29},
    {234, 165, 68, 23},
};

static int sprite_foot_y(const Sprite& sp) {
    for (int y = static_cast<int>(sp.h) - 1; y >= 0; --y) {
        const uint8_t* row = sp.pixels.data() + y * sp.w;
        for (int x = 0; x < sp.w; ++x) {
            if (row[x] != 0) return y + 1;
        }
    }
    return static_cast<int>(sp.h);
}

bool Game::init(const std::string& romfs_dir, const std::string& save_path, bool headless) {
    save_path_ = save_path;
    if (!assets_.init(romfs_dir)) {
        std::fprintf(stderr, "Failed to load game assets from %s\n", romfs_dir.c_str());
        return false;
    }
    for (int i = 0; i < 3; ++i) idle_frames_[i].clear();
    for (const auto& name : assets_.sp_idle.order) {
        if (name.rfind("mstd", 0) == 0) idle_frames_[0].push_back(name);
        else if (name.rfind("lstd", 0) == 0) idle_frames_[1].push_back(name);
        else if (name.rfind("pstd", 0) == 0) idle_frames_[2].push_back(name);
    }

    audio_.init(headless);
    load_save();
    audio_.set_music_enabled(save_.music_on != 0);
    audio_.set_sfx_enabled(save_.sfx_on != 0);
    screen_ = GameScreen::LOGO;
    timer_ = 0.0f;
    return true;
}

void Game::shutdown() {
    write_save();
    audio_.shutdown();
}

void Game::load_save() {
    std::ifstream f(save_path_, std::ios::binary);
    if (!f) return;
    SaveProfile tmp{};
    f.read(reinterpret_cast<char*>(&tmp), sizeof(tmp));
    if (f.gcount() == sizeof(tmp) && tmp.magic == 0x4D544E58) save_ = tmp;
}

void Game::write_save() const {
    if (save_path_.empty()) return;
    std::ofstream f(save_path_, std::ios::binary | std::ios::trunc);
    if (f) f.write(reinterpret_cast<const char*>(&save_), sizeof(save_));
}

const Palette& Game::active_char_palette() const {
    switch (static_cast<PlayableChar>(save_.character)) {
        case PlayableChar::LUIGI:    return assets_.pal_luigi;
        case PlayableChar::PRINCESS: return assets_.pal_princess;
        default:                     return assets_.pal_mario;
    }
}

char Game::active_char_prefix() const {
    switch (static_cast<PlayableChar>(save_.character)) {
        case PlayableChar::LUIGI:    return 'l';
        case PlayableChar::PRINCESS: return 'p';
        default:                     return 'm';
    }
}

const char* Game::active_char_name() const {
    switch (static_cast<PlayableChar>(save_.character)) {
        case PlayableChar::LUIGI:    return "LUIGI";
        case PlayableChar::PRINCESS: return "PRINCESS";
        default:                     return "MARIO";
    }
}

const Sprite* Game::get_idle_sprite(int tick) const {
    int c = std::clamp(save_.character, 0, 2);
    if (!idle_frames_[c].empty()) {
        size_t idx = (static_cast<size_t>(tick / 6)) % idle_frames_[c].size();
        if (const Sprite* sp = assets_.sp_idle.get(idle_frames_[c][idx])) return sp;
    }
    char nm[32];
    std::snprintf(nm, sizeof(nm), "%crun0001_1", active_char_prefix());
    return assets_.sp_walking.get(nm);
}

DifficultyTier Game::resolved_tier(GameScreen world) const {
    if (tier_mode_ == 1) return DifficultyTier::TIER1_4BTN;
    if (tier_mode_ == 2) return DifficultyTier::TIER2_8BTN;
    if (tier_mode_ == 3) return DifficultyTier::TIER3_12BTN;
    if (world == GameScreen::WORLD_UNDERWATER) return DifficultyTier::TIER2_8BTN;
    if (world == GameScreen::WORLD_CASTLE)     return DifficultyTier::TIER3_12BTN;
    if (world == GameScreen::PRACTICE)         return practice_tier_;
    return DifficultyTier::TIER1_4BTN;
}

void Game::jump_to_screen(GameScreen scr) {
    paused_ = false;
    timer_ = 0.0f;
    if (scr == GameScreen::WORLD_OUTSIDE)         start_world(GameScreen::WORLD_OUTSIDE, resolved_tier(GameScreen::WORLD_OUTSIDE), "HLETTERS.LEE");
    else if (scr == GameScreen::WORLD_UNDERWATER) start_world(GameScreen::WORLD_UNDERWATER, resolved_tier(GameScreen::WORLD_UNDERWATER), "BWORDS.LEE");
    else if (scr == GameScreen::WORLD_CASTLE)     start_world(GameScreen::WORLD_CASTLE, resolved_tier(GameScreen::WORLD_CASTLE), "SLETTERS.LEE");
    else if (scr == GameScreen::PRACTICE)         start_world(GameScreen::PRACTICE, resolved_tier(GameScreen::PRACTICE), "HWORDS.LEE");
    else {
        screen_ = scr;
        if (scr == GameScreen::MAIN_MENU) audio_.play_bgm(&assets_.bgm_menu, true);
    }
}

SwitchBtn Game::expected_next_button() const {
    if (seq_index_ < sequence_.size()) return sequence_[seq_index_];
    return SwitchBtn::NONE;
}

void Game::build_outside_course() {
    outside_targets_.clear();
    float wx = 136.0f;
    for (size_t i = 0; i < sequence_.size(); ++i) {
        OutsideTarget t;
        t.world_x = wx;
        t.kind = ((i % 3) == 2) ? 1 : 0;
        t.base_y = (t.kind == 0) ? 76.0f : 124.0f;
        t.y = t.base_y;
        t.btn = sequence_[i];
        t.smashed = false;
        t.shell_active = false;
        t.shell_vx = 0.0f;
        t.anim_seed = static_cast<int>(i * 7);
        outside_targets_.push_back(t);
        wx += (t.kind == 1) ? 98.0f : 86.0f;
    }
}

void Game::start_world(GameScreen world, DifficultyTier tier, const std::string& lee_file) {
    screen_ = world;
    active_tier_ = tier;
    paused_ = false;
    pause_sel_ = 0;

    size_t lesson_len = (world == GameScreen::PRACTICE) ? 60 : 45;
    sequence_ = assets_.load_lesson_buttons(lee_file, tier, lesson_len);
    seq_index_ = 0;
    particles_.clear();
    sky_bonus_timer_ = 0.0f;
    sky_bonus_done_ = false;
    for (int i = 0; i < kSkyCoinCount; ++i) { sky_coins_got_[i] = false; sky_coin_sparkle_[i] = 0.0f; }

    cam_x_ = 0.0f;
    shake_timer_ = 0.0f;
    conveyor_slide_ = 0.0f;

    world_x_ = 46.0f;
    target_world_x_ = 46.0f;
    char_vx_ = 0.0f;
    char_y_ = (world == GameScreen::WORLD_UNDERWATER) ? 104.0f : 90.0f;
    char_vy_ = 0.0f;
    idle_timer_ = 0.0f;
    is_moving_ = false;

    jump_timer_ = 0;
    hurt_timer_ = 0;
    feedback_timer_ = 0;

    biter_world_x_ = -32.0f;
    octo_world_x_ = 250.0f;
    octo_y_ = 98.0f;
    octo_vy_ = 0.0f;
    for (int i = 0; i < 3; ++i) {
        bubbles_[i] = SeaBubble{80.0f + i * 95.0f, 120.0f + i * 25.0f, 0.35f + i * 0.12f, i * 2.1f};
    }

    for (int i = 0; i < 3; ++i) {
        thwomp_y_[i] = 40.0f;
        thwomp_vy_[i] = 0.0f;
        thwomp_triggered_[i] = false;
        thwomp_landed_[i] = false;
    }
    quicksand_sink_ = 0.0f;
    in_pipe_ = false;
    active_pipe_id_ = 0;
    pipe_progress_ = 0.0f;

    stage_elapsed_ = 0.0f;
    stage_hits_ = 0;
    stage_errors_ = 0;
    stage_combo_ = 0;
    stage_max_combo_ = 0;

    if (world == GameScreen::WORLD_OUTSIDE) {
        stage_world_idx_ = 0;
        build_outside_course();
        if (!outside_targets_.empty()) target_world_x_ = outside_targets_[0].world_x - 36.0f;
        audio_.play_bgm(&assets_.bgm_outside, true);
    } else if (world == GameScreen::WORLD_UNDERWATER) {
        stage_world_idx_ = 1;
        world_x_ = 36.0f;
        target_world_x_ = 36.0f;
        cam_x_ = 0.0f;
        octo_world_x_ = -48.0f;
        octo_y_ = 104.0f;
        biter_world_x_ = -64.0f;
        bubbles_[0] = SeaBubble{104.0f, 174.0f, 0.32f, 0.0f};
        audio_.play_bgm(&assets_.bgm_water, true);
    } else if (world == GameScreen::WORLD_CASTLE) {
        stage_world_idx_ = 2;
        world_x_ = 26.0f;
        target_world_x_ = 26.0f;
        char_y_ = 92.0f;
        audio_.play_bgm(&assets_.bgm_castle, true);
    } else {
        stage_world_idx_ = 3;
        audio_.play_bgm(&assets_.bgm_menu, true);
    }
    audio_.play_voc(&assets_.voc_ready);
}

void Game::finish_stage() {
    float mins = std::max(0.05f, stage_elapsed_ / 60.0f);
    stage_last_apm_ = static_cast<int>(static_cast<float>(stage_hits_) / mins);
    int total = stage_hits_ + stage_errors_;
    stage_last_acc_ = (total > 0) ? (stage_hits_ * 100 / total) : 100;

    int idx = std::clamp(stage_world_idx_, 0, 3);
    if (stage_last_apm_ > save_.best_apm[idx])    save_.best_apm[idx] = stage_last_apm_;
    if (stage_last_acc_ > save_.best_acc[idx])    save_.best_acc[idx] = stage_last_acc_;
    if (stage_max_combo_ > save_.best_combo[idx]) save_.best_combo[idx] = stage_max_combo_;
    save_.total_hits += stage_hits_;
    save_.total_errors += stage_errors_;
    if (idx < 3 && stage_last_acc_ >= 65) save_.cleared_mask |= (1 << idx);
    write_save();

    audio_.play_sfx(&assets_.sfx_win);
    audio_.play_voc(stage_last_acc_ >= 65 ? &assets_.voc_congrats : &assets_.voc_toobad);
    screen_ = GameScreen::STAGE_RESULT;
    timer_ = 0.0f;
}

void Game::update(const InputState& in, float dt) {
    audio_.pump_switch();
    if (in.quit_requested) { quit_ = true; return; }

    timer_ += dt;
    ++frame_count_;
    if (feedback_timer_ > 0) --feedback_timer_;
    if (hurt_timer_ > 0) --hurt_timer_;
    if (shake_timer_ > 0.0f) shake_timer_ = std::max(0.0f, shake_timer_ - dt);
    if (conveyor_slide_ > 0.0f) conveyor_slide_ *= 0.55f;
    if (conveyor_slide_ < 0.4f) conveyor_slide_ = 0.0f;

    switch (screen_) {
        case GameScreen::LOGO:
            if (timer_ >= 4.8f || in.is_down(SwitchBtn::A) || in.is_down(SwitchBtn::B) || in.is_down(SwitchBtn::PLUS)) {
                screen_ = GameScreen::GREET;
                timer_ = 0.0f;
                intro_letters_sfx_ = 0;
                intro_voc_played_ = false;
                audio_.play_bgm(&assets_.bgm_menu, true);
            }
            break;

        case GameScreen::GREET: {
            if (timer_ >= 5.0f) {
                int shown = std::min(13, static_cast<int>((timer_ - 5.0f) / 0.30f) + 1);
                if (shown > intro_letters_sfx_) {
                    intro_letters_sfx_ = shown;
                    audio_.play_sfx(&assets_.sfx_hit);
                }
            }
            if (!intro_voc_played_ && timer_ >= 8.9f) {
                intro_voc_played_ = true;
                audio_.play_voc(&assets_.voc_welcome);
            }
            if (timer_ >= 14.5f || in.is_down(SwitchBtn::A) || in.is_down(SwitchBtn::B) || in.is_down(SwitchBtn::PLUS)) {
                if (!intro_voc_played_) {
                    intro_voc_played_ = true;
                    audio_.play_voc(&assets_.voc_welcome);
                }
                screen_ = GameScreen::MAIN_MENU;
                timer_ = 0.0f;
            }
            break;
        }

        case GameScreen::MAIN_MENU:
            if (in.nav_up)   { menu_sel_ = (menu_sel_ + 5) % 6; audio_.play_sfx(&assets_.sfx_click); }
            if (in.nav_down) { menu_sel_ = (menu_sel_ + 1) % 6; audio_.play_sfx(&assets_.sfx_click); }
            if (in.nav_left || in.nav_right) {
                save_.character = (save_.character + (in.nav_right ? 1 : 2)) % 3;
                audio_.play_sfx(&assets_.sfx_click);
                write_save();
            }
            if (in.pointer_clicked) {
                for (int i = 0; i < 6; ++i) {
                    const auto& r = MENU_CARDS[i];
                    if (in.pointer_x >= r.x && in.pointer_x < r.x + r.w &&
                        in.pointer_y >= r.y && in.pointer_y < r.y + r.h) {
                        menu_sel_ = i;
                        audio_.play_sfx(&assets_.sfx_click);
                        if (menu_sel_ == 0) start_world(GameScreen::WORLD_OUTSIDE, resolved_tier(GameScreen::WORLD_OUTSIDE), "HLETTERS.LEE");
                        else if (menu_sel_ == 1) start_world(GameScreen::WORLD_UNDERWATER, resolved_tier(GameScreen::WORLD_UNDERWATER), "BWORDS.LEE");
                        else if (menu_sel_ == 2) start_world(GameScreen::WORLD_CASTLE, resolved_tier(GameScreen::WORLD_CASTLE), "SLETTERS.LEE");
                        else if (menu_sel_ == 3) start_world(GameScreen::PRACTICE, resolved_tier(GameScreen::PRACTICE), "HWORDS.LEE");
                        else if (menu_sel_ == 4) screen_ = GameScreen::REPORT_CARD;
                        else if (menu_sel_ == 5) screen_ = GameScreen::PREFS;
                        return;
                    }
                }
            }
            if (in.is_down(SwitchBtn::MINUS)) {
                return_screen_ = GameScreen::MAIN_MENU;
                screen_ = GameScreen::CONTROLLER_GUIDE;
                audio_.play_sfx(&assets_.sfx_click);
            } else if (in.is_down(SwitchBtn::A)) {
                audio_.play_sfx(&assets_.sfx_click);
                if (menu_sel_ == 0) start_world(GameScreen::WORLD_OUTSIDE, resolved_tier(GameScreen::WORLD_OUTSIDE), "HLETTERS.LEE");
                else if (menu_sel_ == 1) start_world(GameScreen::WORLD_UNDERWATER, resolved_tier(GameScreen::WORLD_UNDERWATER), "BWORDS.LEE");
                else if (menu_sel_ == 2) start_world(GameScreen::WORLD_CASTLE, resolved_tier(GameScreen::WORLD_CASTLE), "SLETTERS.LEE");
                else if (menu_sel_ == 3) start_world(GameScreen::PRACTICE, resolved_tier(GameScreen::PRACTICE), "HWORDS.LEE");
                else if (menu_sel_ == 4) screen_ = GameScreen::REPORT_CARD;
                else if (menu_sel_ == 5) screen_ = GameScreen::PREFS;
            } else if (in.is_down(SwitchBtn::PLUS)) {
                quit_ = true;
            }
            break;

        case GameScreen::WORLD_OUTSIDE:
        case GameScreen::WORLD_UNDERWATER:
        case GameScreen::WORLD_CASTLE:
        case GameScreen::PRACTICE: {
            if (in.is_down(SwitchBtn::PLUS)) {
                paused_ = !paused_;
                pause_sel_ = 0;
                audio_.play_sfx(&assets_.sfx_click);
                break;
            }
            if (in.is_down(SwitchBtn::MINUS)) {
                return_screen_ = screen_;
                screen_ = GameScreen::CONTROLLER_GUIDE;
                audio_.play_sfx(&assets_.sfx_click);
                break;
            }
            if (paused_) {
                if (in.nav_up)   { pause_sel_ = (pause_sel_ + 2) % 3; audio_.play_sfx(&assets_.sfx_click); }
                if (in.nav_down) { pause_sel_ = (pause_sel_ + 1) % 3; audio_.play_sfx(&assets_.sfx_click); }
                if (in.is_down(SwitchBtn::B)) { paused_ = false; }
                else if (in.is_down(SwitchBtn::A)) {
                    audio_.play_sfx(&assets_.sfx_click);
                    if (pause_sel_ == 0) paused_ = false;
                    else if (pause_sel_ == 1) { return_screen_ = screen_; paused_ = false; screen_ = GameScreen::CONTROLLER_GUIDE; }
                    else { paused_ = false; screen_ = GameScreen::MAIN_MENU; audio_.play_bgm(&assets_.bgm_menu, true); }
                }
                break;
            }

            if (screen_ == GameScreen::PRACTICE && active_tier_ != DifficultyTier::TIER3_12BTN) {
                if (in.is_down(SwitchBtn::R)) {
                    practice_tier_ = static_cast<DifficultyTier>((static_cast<int>(active_tier_) + 1) % 3);
                    if (tier_mode_ != 0) tier_mode_ = static_cast<int>(practice_tier_) + 1;
                    start_world(GameScreen::PRACTICE, practice_tier_, "HWORDS.LEE");
                    break;
                }
            }

            stage_elapsed_ += dt;
            ++anim_tick_;

            for (auto& pt : particles_) {
                if (pt.life > 0) {
                    pt.x += pt.vx;
                    pt.y += pt.vy;
                    if (pt.kind == 0) pt.vy += 0.14f;
                    else if (pt.kind == 2) { pt.vy -= 0.02f; pt.x += std::sin(stage_elapsed_ * 8.0f) * 0.25f; }
                    else if (pt.kind == 3) pt.vy += 0.09f;
                    --pt.life;
                }
            }

            if (screen_ == GameScreen::WORLD_OUTSIDE) {
                if (sky_bonus_timer_ > 0.0f) {
                    static constexpr float kSkyBonusDur = 4.4f;
                    static constexpr int kSkyCoins[kSkyCoinCount][2] = {
                        { 30,  76}, { 62,  76}, { 88,  76},
                        {117,  21}, {140,  21},
                        {168, 132}, {195, 132},
                        {207,  78}, {228,  78},
                        {276, 132}, {303, 132}
                    };
                    sky_bonus_timer_ -= dt;
                    float p = std::clamp(1.0f - sky_bonus_timer_ / kSkyBonusDur, 0.0f, 1.0f);
                    const AniSequence& seq = (active_char_prefix() == 'l') ? assets_.ani_lout
                                           : (active_char_prefix() == 'p') ? assets_.ani_pout
                                           : assets_.ani_mout;
                    int fx = static_cast<int>(p * 302.0f), fy = 70, fw = 32, fh = 36;
                    if (seq.loaded && !seq.frames.empty()) {
                        size_t fi = std::min(seq.frames.size() - 1, static_cast<size_t>(p * seq.frames.size()));
                        fx = seq.frames[fi].x;
                        fy = seq.frames[fi].y;
                        fw = seq.frames[fi].sprite.w;
                        fh = seq.frames[fi].sprite.h;
                    }
                    for (int c = 0; c < kSkyCoinCount; ++c) {
                        if (sky_coin_sparkle_[c] > 0.0f) {
                            sky_coin_sparkle_[c] = std::max(0.0f, sky_coin_sparkle_[c] - dt);
                        }
                        if (!sky_coins_got_[c]) {
                            int cx = kSkyCoins[c][0];
                            int cy = kSkyCoins[c][1];
                            if (cx >= fx - 6 && cx <= fx + fw + 6 && cy >= fy - 6 && cy <= fy + fh + 6) {
                                sky_coins_got_[c] = true;
                                sky_coin_sparkle_[c] = 0.45f;
                                audio_.play_sfx(&assets_.sfx_hit);
                            }
                        }
                    }
                    if (sky_bonus_timer_ <= 0.0f) {
                        sky_bonus_timer_ = 0.0f;
                        char_y_ = 90.0f;
                        if (seq_index_ < outside_targets_.size()) {
                            world_x_ = outside_targets_[seq_index_].world_x - 38.0f;
                            target_world_x_ = world_x_;
                            cam_x_ = std::max(0.0f, world_x_ - 76.0f);
                        }
                    }
                    break;
                }

                if (jump_timer_ > 0) {
                    --jump_timer_;
                    char_y_ += char_vy_;
                    char_vy_ += 0.52f;
                    if (char_y_ >= 90.0f) { char_y_ = 90.0f; char_vy_ = 0.0f; }
                } else {
                    char_y_ = 90.0f;
                }

                float dx = target_world_x_ - world_x_;
                if (std::fabs(dx) > 1.5f) {
                    float desired_vx = std::clamp(dx * 0.16f, -3.5f, 4.4f);
                    char_vx_ += (desired_vx - char_vx_) * 0.25f;
                    world_x_ += char_vx_;
                    is_moving_ = true;
                    idle_timer_ = 0.0f;
                } else {
                    char_vx_ *= 0.6f;
                    is_moving_ = false;
                    idle_timer_ += dt;
                }

                for (size_t i = 0; i < outside_targets_.size(); ++i) {
                    auto& t = outside_targets_[i];
                    if (t.shell_active) {
                        t.world_x += t.shell_vx;
                        if (t.world_x - cam_x_ > 340.0f) t.shell_active = false;
                    } else if (!t.smashed && t.kind == 1 && i >= seq_index_) {
                        t.y = t.base_y + std::sin(stage_elapsed_ * 4.0f + t.anim_seed) * 0.8f;
                    }
                }

                float want_cam = std::max(0.0f, world_x_ - 78.0f);
                cam_x_ += (want_cam - cam_x_) * 0.10f;
            } else if (screen_ == GameScreen::WORLD_UNDERWATER) {
                cam_x_ = 0.0f;
                float dx = target_world_x_ - world_x_;
                float desired_vx = (dx > 1.0f) ? std::clamp(dx * 0.14f, 0.25f, 3.2f) : 0.12f;
                char_vx_ += (desired_vx - char_vx_) * 0.16f;
                world_x_ += char_vx_;
                is_moving_ = true;

                if (world_x_ > 316.0f) {
                    world_x_ = -42.0f;
                    target_world_x_ = 26.0f;
                    octo_world_x_ = -112.0f;
                    biter_world_x_ = -118.0f;
                }

                float sink_off = (hurt_timer_ > 0) ? 14.0f : 0.0f;
                float target_y = 104.0f + std::sin(stage_elapsed_ * 2.4f) * 8.0f + sink_off;
                char_y_ += (target_y - char_y_) * 0.08f;

                idle_timer_ += dt;
                float threat = std::min(46.0f, idle_timer_ * 10.0f);

                // Blooper chases behind Mario (lap 0, 2...), Biter chases behind Mario (lap 1, 3...)
                float want_chaser = world_x_ - 86.0f + threat;
                octo_world_x_ += (want_chaser - octo_world_x_) * 0.06f;
                biter_world_x_ += ((world_x_ - 92.0f + threat) - biter_world_x_) * 0.06f;

                float want_oy = char_y_ - 6.0f + std::sin(stage_elapsed_ * 3.2f) * 10.0f;
                octo_y_ += (std::clamp(want_oy, 76.0f, 134.0f) - octo_y_) * 0.08f;

                // Single authentic bubble rising gently from the clamshell on the ocean floor
                bubbles_[0].y -= bubbles_[0].speed;
                if (bubbles_[0].y < 68.0f) {
                    bubbles_[0].y = 174.0f;
                    bubbles_[0].world_x = 104.0f;
                }
            } else if (screen_ == GameScreen::WORLD_CASTLE) {
                if (in_pipe_) {
                    pipe_progress_ += dt * 0.58f;
                    float pipe_start = (active_pipe_id_ == 1) ? 320.0f : 960.0f;
                    float pipe_end   = (active_pipe_id_ == 1) ? 635.0f : 1265.0f;
                    world_x_ = pipe_start + std::min(1.0f, pipe_progress_) * (pipe_end - pipe_start);
                    target_world_x_ = world_x_;
                    if (pipe_progress_ >= 1.0f) {
                        in_pipe_ = false;
                        if (active_pipe_id_ == 1) {
                            world_x_ = 648.0f;
                            target_world_x_ = 664.0f;
                            quicksand_sink_ = 0.0f;
                        } else {
                            finish_stage();
                            break;
                        }
                    }
                } else {
                    float dx = target_world_x_ - world_x_;
                    if (std::fabs(dx) > 1.2f) {
                        float desired_vx = std::clamp(dx * 0.14f, -2.5f, 3.6f);
                        char_vx_ += (desired_vx - char_vx_) * 0.22f;
                        world_x_ += char_vx_;
                        is_moving_ = true;
                        idle_timer_ = 0.0f;
                    } else {
                        char_vx_ *= 0.65f;
                        is_moving_ = false;
                        idle_timer_ += dt;
                    }

                    if (active_pipe_id_ == 0 && world_x_ >= 310.0f) {
                        in_pipe_ = true;
                        active_pipe_id_ = 1;
                        pipe_progress_ = 0.0f;
                        audio_.play_sfx(&assets_.sfx_jump);
                    } else if (active_pipe_id_ == 1 && world_x_ >= 954.0f) {
                        in_pipe_ = true;
                        active_pipe_id_ = 2;
                        pipe_progress_ = 0.0f;
                        audio_.play_sfx(&assets_.sfx_jump);
                    }

                    if (world_x_ >= 688.0f && world_x_ <= 874.0f) {
                        quicksand_sink_ = std::min(14.0f, quicksand_sink_ + dt * 2.6f);
                    } else {
                        quicksand_sink_ = 0.0f;
                    }
                }

                float want_cam = std::clamp(world_x_ - 110.0f, 0.0f, 960.0f);
                cam_x_ += (want_cam - cam_x_) * 0.10f;

                const float thwomp_xs[3] = {64.0f, 156.0f, 248.0f};
                for (int i = 0; i < 3; ++i) {
                    if (!thwomp_triggered_[i] && world_x_ > thwomp_xs[i] + 56.0f) {
                        thwomp_triggered_[i] = true;
                        thwomp_vy_[i] = 1.5f;
                    }
                    if (thwomp_triggered_[i] && !thwomp_landed_[i]) {
                        thwomp_vy_[i] += 0.75f;
                        thwomp_y_[i] += thwomp_vy_[i];
                        if (thwomp_y_[i] >= 100.0f) {
                            thwomp_y_[i] = 100.0f;
                            thwomp_landed_[i] = true;
                            shake_timer_ = 0.22f;
                            for (int k = 0; k < 6; ++k) {
                                particles_.push_back(Particle{thwomp_xs[i] + 12.0f + k * 5.0f, 138.0f, (k - 2.5f) * 0.7f, -1.2f, 20, 3});
                            }
                        }
                    } else if (!thwomp_triggered_[i]) {
                        thwomp_y_[i] = 40.0f + std::sin(stage_elapsed_ * 3.0f + i * 1.4f) * 1.8f;
                    }
                }
            }

            SwitchBtn pressed = in.first_gameplay_btn_down();
            if (pressed != SwitchBtn::NONE && seq_index_ < sequence_.size()) {
                SwitchBtn expected = sequence_[seq_index_];
                if (pressed == expected) {
                    ++stage_hits_;
                    ++stage_combo_;
                    if (stage_combo_ > stage_max_combo_) stage_max_combo_ = stage_combo_;
                    last_hit_ok_ = true;
                    feedback_timer_ = 16;
                    idle_timer_ = 0.0f;
                    conveyor_slide_ = 16.0f;
                    audio_.play_sfx(&assets_.sfx_hit);

                    if (screen_ == GameScreen::WORLD_OUTSIDE) {
                        if (seq_index_ < outside_targets_.size()) {
                            auto& t = outside_targets_[seq_index_];
                            t.smashed = true;
                            jump_timer_ = 19;
                            char_vy_ = (t.kind == 0) ? -5.1f : -3.5f;
                            if (t.kind == 0) {
                                const float vxs[4] = {-2.2f, 2.2f, -1.5f, 1.5f};
                                const float vys[4] = {-2.8f, -2.8f, -1.0f, -1.0f};
                                for (int k = 0; k < 4; ++k) {
                                    particles_.push_back(Particle{t.world_x + 4.0f, t.y + 4.0f, vxs[k], vys[k], 30, 0});
                                }
                            } else {
                                t.shell_active = true;
                                t.shell_vx = 3.8f;
                            }
                        }
                        ++seq_index_;
                        if (seq_index_ >= sequence_.size()) { finish_stage(); break; }
                        if (!sky_bonus_done_ && seq_index_ == 15 && assets_.crx_outsky.loaded) {
                            sky_bonus_done_ = true;
                            sky_bonus_timer_ = 4.4f;
                            for (int c = 0; c < kSkyCoinCount; ++c) { sky_coins_got_[c] = false; sky_coin_sparkle_[c] = 0.0f; }
                            audio_.play_sfx(&assets_.sfx_jump);
                        } else if (seq_index_ < outside_targets_.size()) {
                            target_world_x_ = outside_targets_[seq_index_].world_x - 36.0f;
                        }
                    } else if (screen_ == GameScreen::WORLD_UNDERWATER) {
                        target_world_x_ += 19.0f;
                        ++seq_index_;
                        if (seq_index_ >= sequence_.size()) finish_stage();
                    } else if (screen_ == GameScreen::WORLD_CASTLE) {
                        if (!in_pipe_) {
                            if (world_x_ < 380.0f) {
                                target_world_x_ += 19.0f;
                            } else {
                                target_world_x_ += 13.5f;
                                quicksand_sink_ = std::max(0.0f, quicksand_sink_ - 4.5f);
                                for (int k = 0; k < 4; ++k) {
                                    particles_.push_back(Particle{world_x_ + 18.0f, 100.0f, (k - 1.5f) * 0.9f, -1.6f, 16, 3});
                                }
                            }
                        }
                        ++seq_index_;
                        if (seq_index_ >= sequence_.size()) finish_stage();
                    } else {
                        ++seq_index_;
                        if (seq_index_ >= sequence_.size()) finish_stage();
                    }
                } else {
                    ++stage_errors_;
                    stage_combo_ = 0;
                    last_hit_ok_ = false;
                    hurt_timer_ = 16;
                    feedback_timer_ = 16;
                    shake_timer_ = 0.12f;
                    audio_.play_sfx(&assets_.sfx_err);
                }
            }
            break;
        }

        case GameScreen::REPORT_CARD:
        case GameScreen::STAGE_RESULT:
            if (in.is_down(SwitchBtn::A) || in.is_down(SwitchBtn::B) || in.is_down(SwitchBtn::PLUS)) {
                audio_.play_sfx(&assets_.sfx_click);
                screen_ = GameScreen::MAIN_MENU;
                audio_.play_bgm(&assets_.bgm_menu, true);
            }
            break;

        case GameScreen::CONTROLLER_GUIDE:
            if (in.is_down(SwitchBtn::B) || in.is_down(SwitchBtn::A) || in.is_down(SwitchBtn::MINUS)) {
                audio_.play_sfx(&assets_.sfx_click);
                screen_ = return_screen_;
            }
            break;

        case GameScreen::PREFS:
            if (in.nav_up)   { pref_sel_ = (pref_sel_ + 3) % 4; audio_.play_sfx(&assets_.sfx_click); }
            if (in.nav_down) { pref_sel_ = (pref_sel_ + 1) % 4; audio_.play_sfx(&assets_.sfx_click); }
            if (in.nav_left || in.nav_right || in.is_down(SwitchBtn::A)) {
                audio_.play_sfx(&assets_.sfx_click);
                if (pref_sel_ == 0) save_.character = (save_.character + (in.nav_left ? 2 : 1)) % 3;
                else if (pref_sel_ == 1) { save_.music_on = !save_.music_on; audio_.set_music_enabled(save_.music_on != 0); }
                else if (pref_sel_ == 2) { save_.sfx_on = !save_.sfx_on; audio_.set_sfx_enabled(save_.sfx_on != 0); }
                else if (pref_sel_ == 3) {
                    tier_mode_ = (tier_mode_ + (in.nav_left ? 3 : 1)) % 4;
                    if (tier_mode_ > 0) practice_tier_ = static_cast<DifficultyTier>(tier_mode_ - 1);
                }
                write_save();
            }
            if (in.is_down(SwitchBtn::B) || in.is_down(SwitchBtn::PLUS)) {
                audio_.play_sfx(&assets_.sfx_click);
                screen_ = GameScreen::MAIN_MENU;
            }
            break;
    }
}

void Game::render() {
    switch (screen_) {
        case GameScreen::LOGO:              render_logo_1to1(); break;
        case GameScreen::GREET:             render_greet_1to1(); break;
        case GameScreen::MAIN_MENU:         render_main_menu(); break;
        case GameScreen::WORLD_OUTSIDE:     render_outside_1to1(); if (paused_) render_pause_overlay(); break;
        case GameScreen::WORLD_UNDERWATER:  render_water_1to1();   if (paused_) render_pause_overlay(); break;
        case GameScreen::WORLD_CASTLE:      render_castle_1to1();  if (paused_) render_pause_overlay(); break;
        case GameScreen::PRACTICE:          render_practice();     if (paused_) render_pause_overlay(); break;
        case GameScreen::REPORT_CARD:       render_report_card();  break;
        case GameScreen::PREFS:             render_prefs();        break;
        case GameScreen::CONTROLLER_GUIDE:  render_controller_guide(); break;
        case GameScreen::STAGE_RESULT:      render_stage_result(); break;
    }
}

void Game::render_logo_1to1() {
    fb_.blit_crx(assets_.crx_logo);
    fb_.draw_mini_text("PORTED AND REMASTERED BY BONANO", 68, 185, 0xFF000000);
    fb_.draw_mini_text("PORTED AND REMASTERED BY BONANO", 67, 184, 0xFFFFE040);
    float fade = 1.0f;
    if (timer_ < 0.8f) fade = timer_ / 0.8f;
    else if (timer_ > 4.0f) fade = 1.0f - (timer_ - 4.0f) / 0.8f;
    fb_.apply_fade(fade);
}

void Game::render_greet_1to1() {
    const Palette& gpal = assets_.crx_greetbg.loaded ? assets_.crx_greetbg.palette : assets_.crx_greet.palette;
    uint32_t base_purple = (assets_.crx_greetbg.loaded && !assets_.crx_greetbg.pixels.empty())
                               ? assets_.crx_greetbg.palette.colors[assets_.crx_greetbg.pixels[0]]
                               : 0xFF7018B0u;

    // 0.0s - 0.6s: Pure purple fade-in from black
    if (timer_ < 0.6f) {
        fb_.clear(base_purple);
        fb_.apply_fade(timer_ / 0.6f);
        return;
    }

    // 0.6s - 1.4s: Embossed MARIO TEACHES TYPING tiled purple background fades in
    if (timer_ < 1.4f) {
        fb_.clear(base_purple);
        fb_.blend_crx(assets_.crx_greetbg, (timer_ - 0.6f) / 0.8f);
        return;
    }

    // 1.4s - 4.3s: Giant MARIO logo zooms in, holds, then shrinks & flies to top-left
    if (timer_ < 4.3f) {
        fb_.blit_crx(assets_.crx_greetbg);
        if (const Sprite* lm = assets_.sp_greet.get("lmario_1")) {
            if (timer_ < 2.2f) {
                float t = (timer_ - 1.4f) / 0.8f;
                float ease = 1.0f - (1.0f - t) * (1.0f - t);
                float sc = 0.25f + 0.75f * ease;
                int dw = std::max(8, static_cast<int>(lm->w * sc));
                int dh = std::max(8, static_cast<int>(lm->h * sc));
                int dx = (SoftFB::W - dw) / 2;
                int dy = (SoftFB::H - dh) / 2;
                fb_.blit_sprite_scaled(*lm, gpal, dx, dy, dw, dh);
            } else if (timer_ < 3.4f) {
                fb_.blit_sprite(*lm, gpal, 6, 40);
            } else {
                float t = (timer_ - 3.4f) / 0.9f;
                float ease = t * t * (3.0f - 2.0f * t);
                int dx = static_cast<int>(6.0f + (5.0f - 6.0f) * ease);
                int dy = static_cast<int>(40.0f + (4.0f - 40.0f) * ease);
                int dw = static_cast<int>(308.0f + (119.0f - 308.0f) * ease);
                int dh = static_cast<int>(120.0f + (48.0f - 120.0f) * ease);
                fb_.blit_sprite_scaled(*lm, gpal, dx, dy, dw, dh);
            }
        }
        return;
    }

    // 4.3s - 14.5s: Full cast illustration (GREET.CRX) reveals + TEACHES TYPING stamps letter-by-letter
    if (timer_ < 4.9f) {
        fb_.blit_crx(assets_.crx_greetbg);
        fb_.blend_crx(assets_.crx_greet, (timer_ - 4.3f) / 0.6f);
    } else {
        fb_.blit_crx(assets_.crx_greet);
    }

    if (const Sprite* sm = assets_.sp_greet.get("smario_1")) {
        fb_.blit_sprite(*sm, gpal, 5, 4);
    }

    if (timer_ >= 5.0f) {
        static const char* kLetters[13] = {
            "greettxt_T", "greettxt_E", "greettxt_A", "greettxt_C", "greettxt_H", "greettxt_E", "greettxt_S",
            "greettxt_T", "greettxt_Y", "greettxt_P", "greettxt_I", "greettxt_N", "greettxt_G"
        };
        int shown = std::min(13, static_cast<int>((timer_ - 5.0f) / 0.30f) + 1);
        int lx = 122;
        for (int i = 0; i < shown; ++i) {
            if (i == 7) lx += 6; // space between TEACHES and TYPING
            if (const Sprite* ch = assets_.sp_greet.get(kLetters[i])) {
                fb_.blit_sprite(*ch, gpal, lx, 7);
                lx += static_cast<int>(ch->w) - 3;
            }
        }
    }

    if (timer_ > 13.7f) {
        fb_.apply_fade(1.0f - (timer_ - 13.7f) / 0.8f);
    }
}

void Game::render_main_menu() {
    fb_.blit_crx(assets_.crx_mainmenu);
    int blink_mod = frame_count_ % 180;
    if (blink_mod >= 172 && blink_mod <= 178) {
        const char* en = (blink_mod == 172 || blink_mod == 178) ? "eyes0044_halfway" : "eyes0043_closed";
        if (const Sprite* ey = assets_.sp_greet2.get(en)) {
            fb_.blit_sprite(*ey, assets_.crx_mainmenu.palette, 50, 47);
        }
    }

    const auto& r = MENU_CARDS[menu_sel_];
    uint32_t glow = ((frame_count_ / 10) % 2 == 0) ? 0xFFFFFF00 : 0xFFFF6600;
    fb_.draw_rect(r.x - 1, r.y - 1, r.w + 2, r.h + 2, glow);
    fb_.draw_rect(r.x - 2, r.y - 2, r.w + 4, r.h + 4, glow);

    auto tier_label = [](DifficultyTier t) -> const char* {
        if (t == DifficultyTier::TIER1_4BTN) return "4 BTN: A B X Y";
        if (t == DifficultyTier::TIER2_8BTN) return "8 BTN: + DPAD";
        return "12 BTN: FULL";
    };
    const char* title_lines[6][3] = {
        {"1. OUTSIDE",  "BEGINNER",   tier_label(resolved_tier(GameScreen::WORLD_OUTSIDE))},
        {"2. WATER",    "INTERMED.",  tier_label(resolved_tier(GameScreen::WORLD_UNDERWATER))},
        {"3. CASTLE",   "ADVANCED",   tier_label(resolved_tier(GameScreen::WORLD_CASTLE))},
        {"4. PRACTICE", "CHALKBOARD", tier_label(resolved_tier(GameScreen::PRACTICE))},
        {"5. REPORT",   "PROGRESS",   "BEST SCORES"},
        {"OPTIONS",     "CHARACTER",  "AUDIO & TIER"}
    };
    fb_.draw_mini_text(title_lines[menu_sel_][0], 136, 28, 0xFFCC0000);
    fb_.draw_mini_text(title_lines[menu_sel_][1], 138, 40, 0xFF183070);
    fb_.draw_mini_text(title_lines[menu_sel_][2], 128, 52, 0xFF006622);

    char ch_buf[40];
    std::snprintf(ch_buf, sizeof(ch_buf), "< %s >", active_char_name());
    fb_.fill_rect_alpha(122, 168, 102, 14, 0xFF141828, 215);
    fb_.draw_rect(122, 168, 102, 14, 0xFF60A0FF);
    fb_.draw_mini_text(ch_buf, 134, 172, 0xFFFFE040);

    fb_.fill_rect_alpha(2, 1, 194, 11, 0xFF10121E, 210);
    fb_.draw_mini_text("PORTED AND REMASTERED BY BONANO", 6, 3, 0xFFFFE040);

    fb_.fill_rect_alpha(0, 187, 320, 13, 0xFF10121E, 230);
    fb_.draw_mini_text("DPAD:MOVE  A:OK  -:GUIDE  +:EXIT", 48, 190, 0xFFFFFFFF);
    if (timer_ < 0.45f) fb_.apply_fade(timer_ / 0.45f);
}

void Game::render_classic_hud(int y_base, SwitchBtn active_btn, bool draw_center_btn) {
    int sec_tot = static_cast<int>(stage_elapsed_);
    int hh = sec_tot / 3600;
    int mm = (sec_tot / 60) % 60;
    int ss = sec_tot % 60;
    float mins = std::max(0.05f, stage_elapsed_ / 60.0f);
    int apm = static_cast<int>(static_cast<float>(stage_hits_) / mins);

    char time_buf[32], hits_buf[32], wpm_buf[32], err_buf[32];
    std::snprintf(time_buf, sizeof(time_buf), "%d:%02d:%02d", hh, mm, ss);
    std::snprintf(hits_buf, sizeof(hits_buf), "Typed:%3d", stage_hits_);
    std::snprintf(wpm_buf,  sizeof(wpm_buf),  "APM:%3d", apm);
    std::snprintf(err_buf,  sizeof(err_buf),  "Errors:%2d", stage_errors_);

    fb_.draw_text(assets_.font5, time_buf, 12,  y_base + 5,  0xFFFFF040, 0xFF000000);
    fb_.draw_text(assets_.font5, hits_buf, 4,   y_base + 21, 0xFFFFF040, 0xFF000000);
    fb_.draw_text(assets_.font5, wpm_buf,  248, y_base + 5,  0xFFFFF040, 0xFF000000);
    fb_.draw_text(assets_.font5, err_buf,  240, y_base + 21, 0xFFFFF040, 0xFF000000);

    int glove_y = std::max(0, y_base - 1);
    bool left_hand = (active_btn == SwitchBtn::UP || active_btn == SwitchBtn::DOWN ||
                      active_btn == SwitchBtn::LEFT || active_btn == SwitchBtn::RIGHT ||
                      active_btn == SwitchBtn::L || active_btn == SwitchBtn::ZL);
    int tap_lift = (feedback_timer_ > 10 && last_hit_ok_) ? -2 : 0;
    int ly = glove_y + (left_hand ? tap_lift : 0);
    int ry = glove_y + ((!left_hand && active_btn != SwitchBtn::NONE) ? tap_lift : 0);
    if (const Sprite* lg = assets_.sp_finger.get("finger_11")) fb_.blit_sprite(*lg, assets_.pal_finger, 94, ly);
    if (const Sprite* rg = assets_.sp_finger.get("finger_12")) fb_.blit_sprite(*rg, assets_.pal_finger, 184, ry);

    if (active_btn != SwitchBtn::NONE && draw_center_btn) {
        fb_.draw_switch_button(active_btn, 158, y_base + 20, true, 1);
    }
}

void Game::render_conveyor_bar(int cursor_x, int cy) {
    int slide = static_cast<int>(conveyor_slide_);
    fb_.fill_rect(cursor_x - 9, cy - 8, 18, 16, 0xFFFFFFFF);

    for (int back = 2; back >= 1; --back) {
        if (seq_index_ >= static_cast<size_t>(back)) {
            int bx = cursor_x - back * 28 + slide;
            if (bx >= 8 && bx < cursor_x - 10) {
                fb_.draw_switch_button_compact(sequence_[seq_index_ - static_cast<size_t>(back)], bx, cy, false, true);
            }
        }
    }
    for (size_t k = 0; k < 10 && (seq_index_ + k) < sequence_.size(); ++k) {
        int bx = cursor_x + static_cast<int>(k) * 28 + slide;
        if (bx > 314) break;
        fb_.draw_switch_button_compact(sequence_[seq_index_ + k], bx, cy, false, false);
    }
}

void Game::render_outside_1to1() {
    if (sky_bonus_timer_ > 0.0f && assets_.crx_outsky.loaded) {
        static constexpr float kSkyBonusDur = 4.4f;
        static constexpr int kSkyCoins[kSkyCoinCount][2] = {
            { 30,  76}, { 62,  76}, { 88,  76},
            {117,  21}, {140,  21},
            {168, 132}, {195, 132},
            {207,  78}, {228,  78},
            {276, 132}, {303, 132}
        };
        // Authentic 1:1 full-screen 320x200 OUTSKY.CRX cutscene (all clouds + smiling sun intact)
        fb_.blit_crx(assets_.crx_outsky, 0);
        float p = std::clamp(1.0f - sky_bonus_timer_ / kSkyBonusDur, 0.0f, 1.0f);

        // Spinning oval golden coins & classic DOS 4-point sparkle crosses
        for (int c = 0; c < kSkyCoinCount; ++c) {
            int cx = kSkyCoins[c][0];
            int cy = kSkyCoins[c][1];
            if (!sky_coins_got_[c]) {
                int rx = std::max(1, static_cast<int>(std::round(std::fabs(std::cos(stage_elapsed_ * 8.0f + c * 0.9f)) * 4.0f)));
                // Dark gold rounded silhouette
                fb_.fill_rect(cx - rx, cy - 4, rx * 2 + 1, 9, 0xFF783800);
                fb_.fill_rect(cx - std::max(0, rx - 1), cy - 5, std::max(1, rx * 2 - 1), 11, 0xFF783800);
                // Rich golden fill
                if (rx >= 2) {
                    fb_.fill_rect(cx - (rx - 1), cy - 3, (rx - 1) * 2 + 1, 7, 0xFFFFC810);
                    fb_.fill_rect(cx - std::max(0, rx - 2), cy - 4, std::max(1, (rx - 2) * 2 + 1), 9, 0xFFFFC810);
                    // Vertical bright glint
                    fb_.fill_rect(cx - 1, cy - 3, 2, 7, 0xFFFFFFA8);
                } else {
                    fb_.fill_rect(cx, cy - 4, 1, 9, 0xFFFFE040);
                }
            } else if (sky_coin_sparkle_[c] > 0.0f) {
                int arm = (sky_coin_sparkle_[c] > 0.22f) ? 4 : 2;
                fb_.fill_rect(cx - arm, cy, arm * 2 + 1, 1, 0xFFFFD840);
                fb_.fill_rect(cx, cy - arm, 1, arm * 2 + 1, 0xFFFFD840);
                fb_.fill_rect(cx - 1, cy - 1, 3, 3, 0xFFFFFFFF);
            }
        }

        // Exact original DOS 55-frame cloud-running animation from MOUT.ANI / LOUT.ANI / POUT.ANI
        const AniSequence& seq = (active_char_prefix() == 'l') ? assets_.ani_lout
                               : (active_char_prefix() == 'p') ? assets_.ani_pout
                               : assets_.ani_mout;
        if (seq.loaded && !seq.frames.empty()) {
            size_t fi = std::min(seq.frames.size() - 1, static_cast<size_t>(p * seq.frames.size()));
            const AniFrame& fr = seq.frames[fi];
            fb_.blit_sprite(fr.sprite, active_char_palette(), fr.x, fr.y);
        }
        return;
    }

    int cam_i = static_cast<int>(cam_x_);
    fb_.blit_crx(assets_.crx_outside, 0, 0, 140);
    fb_.blit_crx(assets_.crx_outside, cam_i, 140, 157);
    fb_.blit_crx(assets_.crx_outside, 0, 157, 200);

    if (const Sprite* ex = assets_.sp_outside.get("expls1_1")) {
        for (const auto& pt : particles_) {
            if (pt.life > 0 && pt.kind == 0) {
                int sx = static_cast<int>(pt.x - cam_x_);
                if (sx > -16 && sx < 328) fb_.blit_sprite(*ex, assets_.crx_outside.palette, sx, static_cast<int>(pt.y));
            }
        }
    }

    char cur_name[16];
    std::snprintf(cur_name, sizeof(cur_name), "cursor_%d", (anim_tick_ / 5) % 4 + 1);
    const Sprite* star_sp = assets_.sp_outside.get(cur_name);

    for (size_t i = 0; i < outside_targets_.size(); ++i) {
        const auto& t = outside_targets_[i];
        int tx = static_cast<int>(t.world_x - cam_x_);
        int ty = static_cast<int>(t.y);
        if (tx < -40 || tx > 340) continue;

        if (t.smashed) {
            if (t.shell_active) {
                if (const Sprite* sh = assets_.sp_outside.get("turt1_2")) {
                    fb_.blit_sprite(*sh, assets_.pal_turtle, tx, ty);
                }
            }
            continue;
        }

        bool is_active = (i == seq_index_);
        if (t.kind == 0) {
            if (const Sprite* br = assets_.sp_outside.get("brick1_1")) {
                fb_.blit_sprite(*br, assets_.crx_outside.palette, tx, ty);
            }
            fb_.draw_switch_button_compact(t.btn, tx + 10, ty + 8, false, false);
            if (is_active && star_sp) {
                int star_bob = static_cast<int>(std::sin(stage_elapsed_ * 8.0f) * 1.5f);
                fb_.blit_sprite(*star_sp, assets_.crx_outside.palette, tx + 13, ty - 9 + star_bob);
            }
        } else {
            int walk_bob = (((anim_tick_ + t.anim_seed) / 10) % 2 == 0) ? 0 : -1;
            if (const Sprite* tu = assets_.sp_outside.get("turt1_1")) {
                fb_.blit_sprite(*tu, assets_.pal_turtle, tx, ty + walk_bob);
            }
            fb_.draw_switch_button_compact(t.btn, tx + 16, ty + 8 + walk_bob, false, false);
            if (is_active && star_sp) {
                int star_bob = static_cast<int>(std::sin(stage_elapsed_ * 8.0f) * 1.5f);
                fb_.blit_sprite(*star_sp, assets_.crx_outside.palette, tx + 10, ty - 12 + star_bob);
            }
        }
    }

    char sp_name[32];
    const Sprite* char_sp = nullptr;
    if (jump_timer_ > 0) {
        int jf = 8 + (19 - jump_timer_) * 12 / 19;
        std::snprintf(sp_name, sizeof(sp_name), "%cjmp00%02d_1", active_char_prefix(), std::clamp(jf, 8, 20));
        char_sp = assets_.sp_walking.get(sp_name);
    } else if (!is_moving_ && idle_timer_ > 0.25f) {
        char_sp = get_idle_sprite(anim_tick_);
    } else {
        std::snprintf(sp_name, sizeof(sp_name), "%crun00%02d_1", active_char_prefix(), (anim_tick_ / 3) % 12 + 1);
        char_sp = assets_.sp_walking.get(sp_name);
    }
    if (char_sp && (hurt_timer_ == 0 || (hurt_timer_ % 4) < 2)) {
        int jump_dy = static_cast<int>(char_y_ - 90.0f);
        int draw_y = 141 - sprite_foot_y(*char_sp) + jump_dy;
        fb_.blit_sprite(*char_sp, active_char_palette(), static_cast<int>(world_x_ - cam_x_), draw_y);
    }

    render_classic_hud(160, expected_next_button(), true);
}

void Game::render_water_1to1() {
    // Original DOS Underwater scene is a crisp, stationary full-frame underwater diorama
    fb_.blit_crx(assets_.crx_water, 0);

    render_classic_hud(2, expected_next_button(), false);
    render_conveyor_bar(76, 54);

    // Authentic single bubble rising gently from the clamshell
    if (const Sprite* bb = assets_.sp_water.get("bonbub_1")) {
        int bx = static_cast<int>(bubbles_[0].world_x + std::sin(stage_elapsed_ * 2.5f) * 3.0f);
        fb_.blit_sprite(*bb, assets_.crx_water.palette, bx, static_cast<int>(bubbles_[0].y));
    }

    // Chaser behind Mario: Blooper on even laps, Biter fish on odd laps
    bool use_biter = ((seq_index_ / 15) % 2) == 1;
    if (use_biter) {
        int biter_sx = static_cast<int>(biter_world_x_);
        if (biter_sx > -60 && biter_sx < 320) {
            char bn[32];
            std::snprintf(bn, sizeof(bn), "bite000%d_1", (anim_tick_ / 6) % 5 + 1);
            if (const Sprite* sp = assets_.sp_water.get(bn)) {
                fb_.blit_sprite(*sp, assets_.pal_biter, biter_sx, static_cast<int>(char_y_) - 6);
            }
        }
    } else {
        int octo_sx = static_cast<int>(octo_world_x_);
        if (octo_sx > -52 && octo_sx < 324) {
            char on[32];
            std::snprintf(on, sizeof(on), "octo00%02d_1", (anim_tick_ / 5) % 10 + 1);
            if (const Sprite* sp = assets_.sp_water.get(on)) {
                fb_.blit_sprite(*sp, assets_.crx_water.palette, octo_sx, static_cast<int>(octo_y_));
            }
        }
    }

    char sn[32];
    if (hurt_timer_ > 0) {
        std::snprintf(sn, sizeof(sn), "sunk_%cswm", active_char_prefix());
    } else {
        std::snprintf(sn, sizeof(sn), "%cswm000%d_1", active_char_prefix(), (anim_tick_ / 5) % 6 + 1);
    }
    if (const Sprite* sp = assets_.sp_water.get(sn)) {
        if (hurt_timer_ == 0 || (hurt_timer_ % 4) < 2) {
            fb_.blit_sprite(*sp, active_char_palette(), static_cast<int>(world_x_), static_cast<int>(char_y_));
        }
    }
}

void Game::render_castle_1to1() {
    int shake_x = (shake_timer_ > 0.0f) ? (((frame_count_ % 2) == 0) ? 2 : -2) : 0;
    int cam_i = std::clamp(static_cast<int>(cam_x_) + shake_x, 0, 960);

    fb_.blit_crx(assets_.crx_castle, 0);
    for (int cy = 6; cy <= 21; ++cy) {
        for (int cx = 64; cx <= 72; ++cx) {
            fb_.pixels[cy * 320 + cx] = fb_.pixels[cy * 320 + (cx - 10)];
        }
    }
    fb_.blit_castle_bgs(assets_.castle_bgs, assets_.crx_castle.palette, cam_i);
    render_conveyor_bar(68, 13);

    const float thwomp_xs[3] = {64.0f, 156.0f, 248.0f};
    for (int i = 0; i < 3; ++i) {
        int rx = static_cast<int>(thwomp_xs[i] - cam_i);
        if (rx > -60 && rx < 320) {
            const char* rn = ((anim_tick_ / 14 + i) % 2 == 0) ? "rockface_1" : "rockface_2";
            if (const Sprite* sp = assets_.sp_castle.get(rn)) {
                fb_.blit_sprite(*sp, assets_.crx_castle.palette, rx, static_cast<int>(thwomp_y_[i]));
            }
        }
    }

    if (in_pipe_) {
        static constexpr int kPipe1X[5] = {416, 520, 416, 364, 508};
        static constexpr int kPipe1Y[5] = {108,  98,  76,  42,  52};
        static constexpr int kPipe2X[5] = {1054, 1078, 1114, 1122, 1162};
        static constexpr int kPipe2Y[5] = {  72,  112,   70,   34,  104};
        int idx = std::clamp(static_cast<int>(pipe_progress_ * 5.0f), 0, 4);
        char pn[24];
        std::snprintf(pn, sizeof(pn), "pip%d0002_bump%d", active_pipe_id_, idx + 1);
        if (const Sprite* bp = assets_.sp_castle.get(pn)) {
            int wx = (active_pipe_id_ == 1) ? kPipe1X[idx] : kPipe2X[idx];
            int wy = (active_pipe_id_ == 1) ? kPipe1Y[idx] : kPipe2Y[idx];
            int bx = wx - cam_i;
            if (bx > -40 && bx < 320) fb_.blit_sprite(*bp, assets_.crx_castle.palette, bx, wy);
        }
    }

    for (const auto& pt : particles_) {
        if (pt.life > 0 && pt.kind == 3) {
            int sx = static_cast<int>(pt.x - cam_i);
            if (sx >= 0 && sx < 320) fb_.fill_circle(sx, static_cast<int>(pt.y), 2, 0xFFFFD070);
        }
    }

    if (!in_pipe_) {
        int mx = static_cast<int>(world_x_ - cam_i);
        if (world_x_ >= 688.0f && world_x_ <= 874.0f) {
            // Submerged genuinely inside the quicksand pit (sand surface at y = 92, x = 702..888)
            char sp_name[32];
            std::snprintf(sp_name, sizeof(sp_name), "%csin000%d_1", active_char_prefix(), (anim_tick_ / 7) % 5 + 1);
            if (const Sprite* sp = assets_.sp_walking.get(sp_name)) {
                if (hurt_timer_ == 0 || (hurt_timer_ % 4) < 2) {
                    int sink_px = 14 + static_cast<int>(quicksand_sink_) + static_cast<int>(std::sin(stage_elapsed_ * 4.5f) * 1.5f);
                    int draw_y = 92 - sprite_foot_y(*sp) + sink_px;
                    fb_.blit_sprite_clipped(*sp, active_char_palette(), mx, draw_y, 92);
                }
            }
        } else {
            const Sprite* sp = nullptr;
            if (!is_moving_ && idle_timer_ > 0.25f) {
                sp = get_idle_sprite(anim_tick_);
            } else {
                char sp_name[32];
                std::snprintf(sp_name, sizeof(sp_name), "%crun00%02d_1", active_char_prefix(), (anim_tick_ / 3) % 12 + 1);
                sp = assets_.sp_walking.get(sp_name);
            }
            if (sp && (hurt_timer_ == 0 || (hurt_timer_ % 4) < 2)) {
                // Thwomp room floor = y:144; Raised brick ledges before & after quicksand = y:89
                int floor_y = (world_x_ >= 640.0f) ? 89 : 144;
                int draw_y = floor_y - sprite_foot_y(*sp);
                fb_.blit_sprite(*sp, active_char_palette(), mx, draw_y);
            }
        }
    }

    render_classic_hud(160, expected_next_button(), false);
}

void Game::render_practice() {
    fb_.blit_crx(assets_.crx_blackbrd);
    fb_.fill_rect_alpha(0, 0, 320, 18, 0xFF101420, 220);
    char hdr[80];
    std::snprintf(hdr, sizeof(hdr), "PRACTICE (%d-BTN)   HITS:%d  ERR:%d",
                  tier_button_count(active_tier_), stage_hits_, stage_errors_);
    fb_.draw_mini_text(hdr, 10, 5, 0xFFFFE040);

    fb_.draw_mini_text("PRESS HIGHLIGHTED BUTTON:", 44, 38, 0xFFFFFFFF);
    for (size_t k = 0; k < 5 && (seq_index_ + k) < sequence_.size(); ++k) {
        int bx = 56 + static_cast<int>(k) * 28;
        fb_.draw_switch_button(sequence_[seq_index_ + k], bx, 68, k == 0, 1);
    }
    fb_.draw_switch_controller_diagram(70, 106, expected_next_button(), active_tier_);
    fb_.fill_rect_alpha(0, 174, 320, 26, 0xFF101420, 238);
    fb_.draw_mini_text("+:PAUSE   -:GUIDE   R:CHANGE TIER", 58, 183, 0xFFAADDFF);
}

void Game::render_report_card() {
    fb_.blit_crx(assets_.crx_rcard);
    fb_.fill_rect_alpha(24, 24, 272, 152, 0xFF141828, 225);
    fb_.draw_rect(24, 24, 272, 152, 0xFFFFD54F);
    fb_.draw_text(assets_.font5, "REPORT CARD", 112, 32, 0xFFFFE040);
    const char* wnames[4] = {"OUTSIDE (4B)", "WATER   (8B)", "CASTLE (12B)", "PRACTICE    "};
    for (int i = 0; i < 4; ++i) {
        char row[80];
        const char* clr = (i < 3 && (save_.cleared_mask & (1 << i))) ? "OK" : "--";
        std::snprintf(row, sizeof(row), "%s  APM:%3d  ACC:%3d%%  %s",
                      wnames[i], save_.best_apm[i], save_.best_acc[i], clr);
        fb_.draw_mini_text(row, 34, 56 + i * 20, 0xFFFFFFFF);
    }
    char tot[80];
    std::snprintf(tot, sizeof(tot), "TOTAL HITS: %d   ERRORS: %d", save_.total_hits, save_.total_errors);
    fb_.draw_mini_text(tot, 46, 142, 0xFF80FFB0);
    fb_.draw_mini_text("PRESS A OR B TO RETURN", 88, 160, 0xFFFFE040);
}

void Game::render_prefs() {
    fb_.blit_crx(assets_.crx_prefs);
    fb_.fill_rect_alpha(36, 28, 248, 144, 0xFF141828, 230);
    fb_.draw_rect(36, 28, 248, 144, 0xFF4FC3F7);
    fb_.draw_text(assets_.font5, "OPTIONS", 126, 36, 0xFFFFE040);
    const char* tname = (tier_mode_ == 0) ? "AUTO (4/8/12)" :
                        (tier_mode_ == 1) ? "4-BTN (A/B/X/Y)" :
                        (tier_mode_ == 2) ? "8-BTN (+DPAD)" : "12-BTN (FULL)";
    char lines[4][64];
    std::snprintf(lines[0], sizeof(lines[0]), "CHARACTER : %s", active_char_name());
    std::snprintf(lines[1], sizeof(lines[1]), "MUSIC BGM : %s", save_.music_on ? "ON" : "OFF");
    std::snprintf(lines[2], sizeof(lines[2]), "SFX/VOICE : %s", save_.sfx_on ? "ON" : "OFF");
    std::snprintf(lines[3], sizeof(lines[3]), "BTN MODE  : %s", tname);
    for (int i = 0; i < 4; ++i) {
        if (pref_sel_ == i) fb_.fill_rect_alpha(48, 64 + i * 22 - 3, 224, 15, 0xFF284880, 200);
        fb_.draw_mini_text(lines[i], 56, 64 + i * 22, (pref_sel_ == i) ? 0xFFFFE040 : 0xFFE0E8F0);
    }
    fb_.draw_mini_text("DPAD:SELECT  A:CHANGE  B:BACK", 64, 154, 0xFFAADDFF);
}

void Game::render_controller_guide() {
    fb_.blit_crx(assets_.crx_help);
    fb_.fill_rect_alpha(16, 12, 288, 176, 0xFF101422, 235);
    fb_.draw_rect(16, 12, 288, 176, 0xFFFFD54F);
    fb_.draw_mini_text("NINTENDO SWITCH CONTROLLER GUIDE", 60, 20, 0xFFFFE040);
    fb_.draw_mini_text("TIER 1 OUTSIDE : A(R) B(D) X(U) Y(L)", 32, 34, 0xFFFFFFFF);
    fb_.draw_mini_text("TIER 2 WATER   : + DPAD UP DN LT RT", 32, 46, 0xFF80F0FF);
    fb_.draw_mini_text("TIER 3 CASTLE  : + L  R  ZL  ZR", 32, 58, 0xFFFFB060);
    fb_.draw_switch_controller_diagram(70, 74, SwitchBtn::A, DifficultyTier::TIER3_12BTN);
    fb_.draw_mini_text("FACE LAYOUT: X=TOP A=RIGHT B=BOT Y=LEFT", 36, 146, 0xFF90FF90);
    fb_.draw_mini_text("PRESS A OR B TO CLOSE", 92, 168, 0xFFFFE040);
}

void Game::render_stage_result() {
    if (stage_world_idx_ == 0 && assets_.crx_ocastle.loaded) fb_.blit_crx(assets_.crx_ocastle);
    else if (stage_world_idx_ == 1 && assets_.crx_wcas.loaded) fb_.blit_crx(assets_.crx_wcas);
    else if (stage_world_idx_ == 2 && assets_.crx_endf.loaded) fb_.blit_crx(assets_.crx_endf);
    else fb_.blit_crx(assets_.crx_certif);

    bool pass = (stage_last_acc_ >= 65);

    // Animated Mario/Luigi/Princess running across the grass into the castle doorway (0.0s - 2.3s)
    if (stage_world_idx_ < 3 && timer_ < 2.3f) {
        float p = std::clamp(timer_ / 2.2f, 0.0f, 1.0f);
        int mx = static_cast<int>(-20.0f + p * 204.0f);
        char sp_name[32];
        std::snprintf(sp_name, sizeof(sp_name), "%crun00%02d_1", active_char_prefix(), (frame_count_ / 3) % 12 + 1);
        if (const Sprite* sp = assets_.sp_walking.get(sp_name)) {
            int draw_y = 160 - sprite_foot_y(*sp);
            fb_.blit_sprite(*sp, active_char_palette(), mx, draw_y);
        }
    }

    // Animated celebratory fireworks in the night sky above the castle (2.0s+)
    if (pass && stage_world_idx_ < 3 && timer_ >= 2.0f) {
        static constexpr int kFwX[5] = {62, 160, 258, 108, 214};
        static constexpr int kFwY[5] = {54, 42, 56, 48, 44};
        static constexpr uint32_t kFwCol[5] = {0xFFFF4040, 0xFFFFE040, 0xFF40E8FF, 0xFF60FF60, 0xFFFF70FF};
        for (int b = 0; b < 5; ++b) {
            float cycle = std::fmod(timer_ - 2.0f + b * 0.55f, 2.75f);
            if (cycle < 0.0f || cycle > 1.15f) continue;
            float t = cycle / 1.15f;
            float radius = t * 26.0f;
            for (int k = 0; k < 12; ++k) {
                float ang = static_cast<float>(k) * (6.283185f / 12.0f);
                int sx = kFwX[b] + static_cast<int>(std::cos(ang) * radius);
                int sy = kFwY[b] + static_cast<int>(std::sin(ang) * radius + t * t * 10.0f);
                if (sx >= 2 && sx < 318 && sy >= 2 && sy < 130) {
                    uint32_t col = (t < 0.35f) ? 0xFFFFFFFFu : kFwCol[b];
                    fb_.fill_rect(sx, sy, (t < 0.7f) ? 2 : 1, (t < 0.7f) ? 2 : 1, col);
                }
            }
        }
    }

    fb_.draw_text(assets_.font5, pass ? "YOU REACHED YOUR GOAL!" : "TRY AGAIN!", 70, 14, 0xFFFFF040, 0xFF000000);

    char l1[64], l2[64];
    std::snprintf(l1, sizeof(l1), "APM: %d   ACC: %d%%   COMBO: %d", stage_last_apm_, stage_last_acc_, stage_max_combo_);
    std::snprintf(l2, sizeof(l2), "Press A to continue...");
    fb_.draw_text(assets_.font5, l1, 44, 32, 0xFFFFFFFF, 0xFF000000);
    fb_.draw_text(assets_.font5, l2, 74, 178, 0xFFFFF040, 0xFF000000);
}

void Game::render_pause_overlay() {
    fb_.fill_rect_alpha(86, 56, 148, 88, 0xFF101424, 235);
    fb_.draw_rect(86, 56, 148, 88, 0xFFFFD54F);
    fb_.draw_mini_text("PAUSED", 140, 64, 0xFFFFE040);
    const char* items[3] = {"RESUME", "CONTROLLER GUIDE", "MAIN MENU"};
    for (int i = 0; i < 3; ++i) {
        if (pause_sel_ == i) fb_.fill_rect_alpha(96, 82 + i * 18 - 3, 128, 14, 0xFF284880, 220);
        fb_.draw_mini_text(items[i], 104, 82 + i * 18, (pause_sel_ == i) ? 0xFFFFE040 : 0xFFFFFFFF);
    }
}
