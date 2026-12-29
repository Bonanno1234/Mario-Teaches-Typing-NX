#include "audio.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

static constexpr double TWO_PI = 6.28318530717958647692;

bool AudioEngine::init(bool headless) {
    if (headless) return true;

#ifdef __SWITCH__
    if (R_FAILED(audoutInitialize())) return false;
    if (R_FAILED(audoutStartAudioOut())) {
        audoutExit();
        return false;
    }
    buf_data_size_ = FRAMES_PER_BUF * 2 * sizeof(int16_t);
    size_t aligned_size = (buf_data_size_ + 0xFFF) & ~static_cast<size_t>(0xFFF);
    for (int i = 0; i < NUM_BUFS; ++i) {
        raw_bufs_[i] = std::aligned_alloc(0x1000, aligned_size);
        std::memset(raw_bufs_[i], 0, aligned_size);
        aud_bufs_[i].next = nullptr;
        aud_bufs_[i].buffer = raw_bufs_[i];
        aud_bufs_[i].buffer_size = aligned_size;
        aud_bufs_[i].data_size = buf_data_size_;
        aud_bufs_[i].data_offset = 0;
        audoutAppendAudioOutBuffer(&aud_bufs_[i]);
    }
    aud_ready_ = true;
    return true;
#else
    SDL_AudioSpec want{}, have{};
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = &AudioEngine::sdl_callback;
    want.userdata = this;

    dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (dev_ == 0) return false;
    SDL_PauseAudioDevice(dev_, 0);
    return true;
#endif
}

void AudioEngine::shutdown() {
#ifdef __SWITCH__
    if (aud_ready_) {
        audoutStopAudioOut();
        audoutExit();
        for (int i = 0; i < NUM_BUFS; ++i) {
            if (raw_bufs_[i]) {
                std::free(raw_bufs_[i]);
                raw_bufs_[i] = nullptr;
            }
        }
        aud_ready_ = false;
    }
#else
    if (dev_ != 0) {
        SDL_CloseAudioDevice(dev_);
        dev_ = 0;
    }
#endif
}

void AudioEngine::pump_switch() {
#ifdef __SWITCH__
    if (!aud_ready_) return;
    AudioOutBuffer* released = nullptr;
    u32 count = 0;
    while (R_SUCCEEDED(audoutGetReleasedAudioOutBuffer(&released, &count)) && count > 0 && released != nullptr) {
        mix(static_cast<int16_t*>(released->buffer), FRAMES_PER_BUF, 48000.0);
        audoutAppendAudioOutBuffer(released);
    }
#endif
}

void AudioEngine::play_bgm(const XmiTrack* track, bool loop) {
    std::lock_guard<std::mutex> lk(mtx_);
    if (bgm_ == track && track != nullptr) return;
    bgm_ = (track && track->loaded) ? track : nullptr;
    bgm_idx_ = 0;
    bgm_time_ = 0.0;
    bgm_loop_ = loop;
    for (auto& v : voices_) {
        if (!v.is_sfx) v.active = false;
    }
}

void AudioEngine::stop_bgm() {
    std::lock_guard<std::mutex> lk(mtx_);
    bgm_ = nullptr;
    for (auto& v : voices_) {
        if (!v.is_sfx) v.active = false;
    }
}

void AudioEngine::play_sfx(const XmiTrack* sfx) {
    if (!sfx_enabled_ || !sfx || !sfx->loaded) return;
    std::lock_guard<std::mutex> lk(mtx_);
    sfx_ = sfx;
    sfx_idx_ = 0;
    sfx_time_ = 0.0;
}

void AudioEngine::play_voc(const VocSample* voc) {
    if (!sfx_enabled_ || !voc || !voc->loaded) return;
    std::lock_guard<std::mutex> lk(mtx_);
    voc_ = voc;
    voc_pos_ = 0.0;
}

void AudioEngine::trigger_voice(const XmiEvent& ev, bool is_sfx) {
    uint8_t ch = ev.status & 0x0F;
    uint8_t type = ev.status & 0xF0;
    if (type == 0xC0) {
        chan_prog_[ch] = ev.data1;
        return;
    }
    if (type != 0x90) return;

    int slot = -1;
    double oldest = -1.0;
    for (int i = 0; i < MAX_VOICES; ++i) {
        if (!voices_[i].active) { slot = i; break; }
        if (voices_[i].elapsed > oldest) { oldest = voices_[i].elapsed; slot = i; }
    }
    if (slot < 0) return;

    Voice& v = voices_[slot];
    v.active = true;
    v.phase = 0.0;
    v.mod_phase = 0.0;
    v.freq = 440.0 * std::pow(2.0, (static_cast<int>(ev.data1) - 69) / 12.0);
    v.elapsed = 0.0;
    v.duration = std::clamp(ev.duration_sec, 0.05, 1.5);
    v.gain = (static_cast<float>(ev.data2) / 127.0f) * (is_sfx ? 0.24f : 0.14f);
    v.is_percussion = (ch == 9);
    v.is_sfx = is_sfx;
    v.program = chan_prog_[ch];
}

#ifndef __SWITCH__
void AudioEngine::sdl_callback(void* userdata, Uint8* stream, int len) {
    auto* self = static_cast<AudioEngine*>(userdata);
    int frames = len / (2 * static_cast<int>(sizeof(int16_t)));
    self->mix(reinterpret_cast<int16_t*>(stream), frames, 44100.0);
}
#endif

void AudioEngine::mix(int16_t* out, int num_frames, double sample_rate) {
    std::lock_guard<std::mutex> lk(mtx_);
    const double dt = 1.0 / sample_rate;
    const double voc_step = 44100.0 / sample_rate;

    for (int i = 0; i < num_frames; ++i) {
        if (bgm_ && music_enabled_) {
            while (bgm_idx_ < bgm_->events.size() && bgm_->events[bgm_idx_].time_sec <= bgm_time_) {
                trigger_voice(bgm_->events[bgm_idx_++], false);
            }
            bgm_time_ += dt;
            if (bgm_time_ >= bgm_->total_duration + 0.15) {
                if (bgm_loop_) {
                    bgm_time_ = 0.0;
                    bgm_idx_ = 0;
                } else {
                    bgm_ = nullptr;
                }
            }
        }

        if (sfx_ && sfx_enabled_) {
            while (sfx_idx_ < sfx_->events.size() && sfx_->events[sfx_idx_].time_sec <= sfx_time_) {
                trigger_voice(sfx_->events[sfx_idx_++], true);
            }
            sfx_time_ += dt;
            if (sfx_idx_ >= sfx_->events.size()) {
                sfx_ = nullptr;
            }
        }

        float acc = 0.0f;
        for (int k = 0; k < MAX_VOICES; ++k) {
            Voice& v = voices_[k];
            if (!v.active) continue;

            if ((!v.is_sfx && !music_enabled_) || (v.is_sfx && !sfx_enabled_)) {
                v.active = false;
                continue;
            }

            float env = 1.0f;
            if (v.elapsed < 0.008) {
                env = static_cast<float>(v.elapsed / 0.008);
            } else {
                double rem = v.duration - v.elapsed;
                if (rem <= 0.0) {
                    v.active = false;
                    continue;
                }
                env = static_cast<float>(std::min(1.0, rem / std::max(0.04, v.duration * 0.45)));
            }

            float sample = 0.0f;
            if (v.is_percussion) {
                uint32_t n = static_cast<uint32_t>(v.elapsed * 11025.0) * 1664525u + 1013904223u;
                sample = (static_cast<float>((n >> 16) & 0xFFFF) / 32768.0f - 1.0f) * 0.45f;
            } else {
                double mod_ratio = (v.program % 3 == 0) ? 2.0 : ((v.program % 3 == 1) ? 1.0 : 3.0);
                double mod_index = (v.is_sfx ? 2.2 : 1.35) * env;
                double mod = std::sin(v.mod_phase) * mod_index;
                sample = static_cast<float>(std::sin(v.phase + mod));
                v.phase += TWO_PI * v.freq * dt;
                v.mod_phase += TWO_PI * v.freq * mod_ratio * dt;
                if (v.phase > TWO_PI) v.phase -= TWO_PI;
                if (v.mod_phase > TWO_PI) v.mod_phase -= TWO_PI;
            }

            acc += sample * v.gain * env;
            v.elapsed += dt;
        }

        if (voc_ && sfx_enabled_) {
            size_t vi = static_cast<size_t>(voc_pos_);
            if (vi < voc_->pcm_44k.size()) {
                acc += static_cast<float>(voc_->pcm_44k[vi]) / 32768.0f * 0.9f;
                voc_pos_ += voc_step;
            } else {
                voc_ = nullptr;
            }
        }

        float clamped = std::clamp(acc, -0.95f, 0.95f);
        int16_t s16 = static_cast<int16_t>(clamped * 32767.0f);
        out[i * 2 + 0] = s16;
        out[i * 2 + 1] = s16;
    }
}
