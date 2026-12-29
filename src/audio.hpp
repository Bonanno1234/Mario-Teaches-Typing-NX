#pragma once
#include "assets.hpp"
#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>

#ifdef __SWITCH__
#include <switch.h>
#else
#include <SDL2/SDL.h>
#endif

class AudioEngine {
public:
    bool init(bool headless = false);
    void shutdown();
    void pump_switch(); // Refills released libnx audout buffers (no-op on desktop)

    void play_bgm(const XmiTrack* track, bool loop = true);
    void stop_bgm();
    void play_sfx(const XmiTrack* sfx);
    void play_voc(const VocSample* voc);

    void set_music_enabled(bool en) { music_enabled_ = en; }
    void set_sfx_enabled(bool en)   { sfx_enabled_ = en; }
    bool music_enabled() const { return music_enabled_; }
    bool sfx_enabled() const   { return sfx_enabled_; }

private:
    struct Voice {
        bool active = false;
        double phase = 0.0;
        double mod_phase = 0.0;
        double freq = 440.0;
        double elapsed = 0.0;
        double duration = 0.2;
        float gain = 0.2f;
        bool is_percussion = false;
        bool is_sfx = false;
        uint8_t program = 0;
    };

    void mix(int16_t* out, int num_frames, double sample_rate);
    void trigger_voice(const XmiEvent& ev, bool is_sfx);

#ifdef __SWITCH__
    static constexpr int NUM_BUFS = 3;
    static constexpr int FRAMES_PER_BUF = 1600; // ~33ms @ 48kHz
    bool aud_ready_ = false;
    AudioOutBuffer aud_bufs_[NUM_BUFS]{};
    void* raw_bufs_[NUM_BUFS]{};
    size_t buf_data_size_ = 0;
#else
    static void sdl_callback(void* userdata, Uint8* stream, int len);
    SDL_AudioDeviceID dev_ = 0;
#endif

    std::mutex mtx_;

    const XmiTrack* bgm_ = nullptr;
    size_t bgm_idx_ = 0;
    double bgm_time_ = 0.0;
    bool bgm_loop_ = true;

    const XmiTrack* sfx_ = nullptr;
    size_t sfx_idx_ = 0;
    double sfx_time_ = 0.0;

    const VocSample* voc_ = nullptr;
    double voc_pos_ = 0.0;

    static constexpr int MAX_VOICES = 20;
    Voice voices_[MAX_VOICES];
    uint8_t chan_prog_[16]{};

    std::atomic<bool> music_enabled_{true};
    std::atomic<bool> sfx_enabled_{true};
};
