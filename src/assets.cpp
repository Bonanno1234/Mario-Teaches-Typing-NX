#include "assets.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

static uint16_t rd16le(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

static uint32_t rd32le(const uint8_t* p) {
    return static_cast<uint32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24));
}

static uint32_t rd32be(const uint8_t* p) {
    return static_cast<uint32_t>((p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]);
}

const Sprite* SpriteBank::get(const std::string& name) const {
    auto it = sprites.find(name);
    if (it != sprites.end()) return &it->second;
    return nullptr;
}

const Sprite* SpriteBank::get_by_index(size_t idx) const {
    if (idx >= order.size()) return nullptr;
    return get(order[idx]);
}

std::vector<uint8_t> AssetManager::read_file(const std::string& filename) const {
    auto try_open = [&](const std::string& fn) -> std::vector<uint8_t> {
        std::string full = base_dir_ + "/" + fn;
        std::ifstream f(full, std::ios::binary | std::ios::ate);
        if (!f) return {};
        auto sz = f.tellg();
        if (sz <= 0) return {};
        f.seekg(0, std::ios::beg);
        std::vector<uint8_t> buf(static_cast<size_t>(sz));
        f.read(reinterpret_cast<char*>(buf.data()), sz);
        return buf;
    };

    auto data = try_open(filename);
    if (!data.empty()) return data;

    std::string upper = filename;
    std::transform(upper.begin(), upper.end(), upper.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    data = try_open(upper);
    if (!data.empty()) return data;

    std::string lower = filename;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return try_open(lower);
}

std::vector<uint8_t> AssetManager::lzss_decompress(const uint8_t* src, size_t src_len, size_t max_out) {
    uint8_t ring[4096];
    std::memset(ring, 0, sizeof(ring));
    int r = 4078; // 0xFEE

    std::vector<uint8_t> out;
    out.reserve(std::min<size_t>(max_out, 65536));

    size_t i = 0;
    uint32_t flags = 0;
    while (i < src_len && out.size() < max_out) {
        flags >>= 1;
        if ((flags & 0x100u) == 0) {
            flags = static_cast<uint32_t>(src[i++]) | 0xFF00u;
            if (i >= src_len) break;
        }
        if (flags & 1u) {
            uint8_t c = src[i++];
            out.push_back(c);
            ring[r] = c;
            r = (r + 1) & 0xFFF;
        } else {
            if (i + 1 >= src_len) break;
            uint8_t b1 = src[i++];
            uint8_t b2 = src[i++];
            int pos = b1 | ((b2 & 0xF0) << 4);
            int len = (b2 & 0x0F) + 3;
            for (int k = 0; k < len && out.size() < max_out; ++k) {
                uint8_t c = ring[(pos + k) & 0xFFF];
                out.push_back(c);
                ring[r] = c;
                r = (r + 1) & 0xFFF;
            }
        }
    }
    return out;
}

static void fill_palette_6bit(const uint8_t* src768, Palette& out) {
    for (int i = 0; i < 256; ++i) {
        uint8_t r = static_cast<uint8_t>(std::min(255, src768[i * 3 + 0] * 255 / 63));
        uint8_t g = static_cast<uint8_t>(std::min(255, src768[i * 3 + 1] * 255 / 63));
        uint8_t b = static_cast<uint8_t>(std::min(255, src768[i * 3 + 2] * 255 / 63));
        out.colors[i] = 0xFF000000u | (static_cast<uint32_t>(r) << 16) |
                        (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(b);
    }
    out.loaded = true;
}

bool AssetManager::load_palette(const std::string& gpo_name, Palette& out) const {
    auto data = read_file(gpo_name);
    if (data.size() < 768) return false;
    fill_palette_6bit(data.data(), out);
    return true;
}

bool AssetManager::load_crx(const std::string& crx_name, CrxImage& out) const {
    auto data = read_file(crx_name);
    if (data.size() <= 768) return false;
    fill_palette_6bit(data.data(), out.palette);
    out.pixels = lzss_decompress(data.data() + 768, data.size() - 768, 64000);
    if (out.pixels.size() < 64000) out.pixels.resize(64000, 0);
    out.width = 320;
    out.height = 200;
    out.loaded = true;
    return true;
}

bool AssetManager::load_castle_bgs(const std::string& bgs_name, CastleBgs& out) const {
    auto data = read_file(bgs_name);
    if (data.size() < 8) return false;
    out.screens.clear();
    size_t pos = 0;
    while (pos + 4 <= data.size()) {
        uint32_t clen = rd32le(data.data() + pos);
        pos += 4;
        if (clen == 0 || pos + clen > data.size()) break;
        auto dec = lzss_decompress(data.data() + pos, clen, CastleBgs::SCREEN_W * CastleBgs::HEIGHT);
        if (dec.size() < static_cast<size_t>(CastleBgs::SCREEN_W * CastleBgs::HEIGHT)) {
            dec.resize(CastleBgs::SCREEN_W * CastleBgs::HEIGHT, 0);
        }
        out.screens.push_back(std::move(dec));
        pos += clen;
    }
    out.loaded = !out.screens.empty();
    return out.loaded;
}

bool AssetManager::load_ani(const std::string& ani_name, AniSequence& out) const {
    auto buf = read_file(ani_name);
    if (buf.size() < 16) return false;
    out.frames.clear();
    size_t pos = 0;
    while (pos + 8 <= buf.size()) {
        uint16_t fx = rd16le(buf.data() + pos + 0);
        uint16_t fy = rd16le(buf.data() + pos + 2);
        uint32_t off = rd32le(buf.data() + pos + 4);
        pos += 8;
        if (off == 0) break;
        if (off + 8 > buf.size()) break;
        AniFrame fr;
        fr.x = fx;
        fr.y = fy;
        fr.sprite.x = rd16le(buf.data() + off + 0);
        fr.sprite.y = rd16le(buf.data() + off + 2);
        fr.sprite.w = rd16le(buf.data() + off + 4);
        fr.sprite.h = rd16le(buf.data() + off + 6);
        size_t pix_cnt = static_cast<size_t>(fr.sprite.w) * static_cast<size_t>(fr.sprite.h);
        if (pix_cnt == 0 || off + 8 + pix_cnt > buf.size()) continue;
        fr.sprite.pixels.assign(buf.begin() + off + 8, buf.begin() + off + 8 + pix_cnt);
        out.frames.push_back(std::move(fr));
    }
    out.loaded = !out.frames.empty();
    return out.loaded;
}

bool AssetManager::load_sprite_bank(const std::string& base_name, bool compressed_gco, SpriteBank& out) const {
    std::string idx_ext = compressed_gco ? ".GCK" : ".GSK";
    std::string dat_ext = compressed_gco ? ".GCO" : ".GSO";

    auto idx_buf = read_file(base_name + idx_ext);
    auto dat_buf = read_file(base_name + dat_ext);
    if (idx_buf.empty() || dat_buf.empty()) return false;

    std::string idx_str(idx_buf.begin(), idx_buf.end());
    std::istringstream iss(idx_str);
    std::string line;
    while (std::getline(iss, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' '))
            line.pop_back();
        auto colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::string name = line.substr(0, colon);
        size_t off = static_cast<size_t>(std::strtoul(line.c_str() + colon + 1, nullptr, 10));
        if (off + 8 > dat_buf.size()) continue;

        Sprite sp;
        sp.x = rd16le(dat_buf.data() + off + 0);
        sp.y = rd16le(dat_buf.data() + off + 2);
        sp.w = rd16le(dat_buf.data() + off + 4);
        sp.h = rd16le(dat_buf.data() + off + 6);
        size_t pix_cnt = static_cast<size_t>(sp.w) * static_cast<size_t>(sp.h);
        if (pix_cnt == 0 || pix_cnt > 128000) continue;

        if (!compressed_gco) {
            if (off + 8 + pix_cnt > dat_buf.size()) continue;
            sp.pixels.assign(dat_buf.begin() + off + 8, dat_buf.begin() + off + 8 + pix_cnt);
        } else {
            if (off + 12 > dat_buf.size()) continue;
            uint32_t comp_len = rd32le(dat_buf.data() + off + 8);
            if (off + 12 + comp_len > dat_buf.size()) continue;
            sp.pixels = lzss_decompress(dat_buf.data() + off + 12, comp_len, pix_cnt);
            if (sp.pixels.size() < pix_cnt) sp.pixels.resize(pix_cnt, 0);
        }
        out.order.push_back(name);
        out.sprites[name] = std::move(sp);
    }
    return !out.sprites.empty();
}

bool AssetManager::load_font(const std::string& font_base, const std::string& sprite_prefix, BitmapFont& out) const {
    auto fnt_buf = read_file(font_base + ".FNT");
    if (fnt_buf.empty()) return false;
    std::string fnt_str(fnt_buf.begin(), fnt_buf.end());
    std::istringstream iss(fnt_str);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.size() < 2) continue;
        int val = std::atoi(line.c_str() + 1);
        if (line[0] == 'F') out.first_char = val;
        else if (line[0] == 'N') out.num_chars = val;
        else if (line[0] == 'W') out.glyph_w = val;
        else if (line[0] == 'H') out.glyph_h = val;
    }
    out.prefix = sprite_prefix;
    out.loaded = load_sprite_bank(font_base, false, out.bank);
    return out.loaded;
}

bool AssetManager::load_msd(const std::string& msd_name) {
    auto buf = read_file(msd_name);
    if (buf.size() < 4) return false;
    uint16_t count = rd16le(buf.data());
    size_t base_off = 4 + static_cast<size_t>(count) * 4;
    if (base_off > buf.size()) return false;

    for (uint16_t i = 0; i < count; ++i) {
        uint16_t sid = rd16le(buf.data() + 4 + i * 4);
        uint16_t soff = rd16le(buf.data() + 4 + i * 4 + 2);
        size_t start = base_off + soff;
        if (start >= buf.size()) continue;
        size_t end = start;
        while (end < buf.size() && buf[end] != 0) ++end;
        strings_[sid] = std::string(reinterpret_cast<const char*>(buf.data() + start), end - start);
    }
    return !strings_.empty();
}

const std::string& AssetManager::get_string(uint16_t id) const {
    auto it = strings_.find(id);
    if (it != strings_.end()) return it->second;
    return empty_str_;
}

bool AssetManager::load_voc(const std::string& voc_name, VocSample& out) const {
    auto buf = read_file(voc_name);
    if (buf.size() < 32) return false;
    if (std::memcmp(buf.data(), "Creative Voice File", 19) != 0) return false;

    size_t off = rd16le(buf.data() + 20);
    std::vector<uint8_t> raw_u8;
    int sr = 17857;

    while (off < buf.size()) {
        uint8_t btype = buf[off];
        if (btype == 0) break;
        if (off + 4 > buf.size()) break;
        uint32_t blen = buf[off + 1] | (buf[off + 2] << 8) | (buf[off + 3] << 16);
        size_t bstart = off + 4;
        if (bstart + blen > buf.size()) break;

        if (btype == 1 && blen > 2) {
            uint8_t sr_div = buf[bstart];
            uint8_t pack = buf[bstart + 1];
            if (pack == 0) {
                sr = 1000000 / (256 - sr_div);
                raw_u8.insert(raw_u8.end(), buf.begin() + bstart + 2, buf.begin() + bstart + blen);
            }
        } else if (btype == 2) {
            raw_u8.insert(raw_u8.end(), buf.begin() + bstart, buf.begin() + bstart + blen);
        }
        off = bstart + blen;
    }

    if (raw_u8.empty()) return false;
    out.sample_rate = sr;
    double ratio = 44100.0 / static_cast<double>(sr);
    size_t dst_len = static_cast<size_t>(raw_u8.size() * ratio);
    out.pcm_44k.resize(dst_len);
    for (size_t i = 0; i < dst_len; ++i) {
        double src_pos = static_cast<double>(i) / ratio;
        size_t idx = static_cast<size_t>(src_pos);
        double frac = src_pos - static_cast<double>(idx);
        int s0 = (static_cast<int>(raw_u8[std::min(idx, raw_u8.size() - 1)]) - 128) * 200;
        int s1 = (static_cast<int>(raw_u8[std::min(idx + 1, raw_u8.size() - 1)]) - 128) * 200;
        out.pcm_44k[i] = static_cast<int16_t>(s0 + (s1 - s0) * frac);
    }
    out.loaded = true;
    return true;
}

static uint32_t read_vlq(const uint8_t* p, size_t& pos, size_t end) {
    uint32_t val = 0;
    for (int k = 0; k < 4 && pos < end; ++k) {
        uint8_t b = p[pos++];
        val = (val << 7) | (b & 0x7Fu);
        if ((b & 0x80u) == 0) break;
    }
    return val;
}

bool AssetManager::load_xmi(const std::string& xmi_name, XmiTrack& out) const {
    auto buf = read_file(xmi_name);
    if (buf.size() < 24) return false;

    size_t evnt_pos = 0;
    uint32_t evnt_len = 0;
    for (size_t i = 0; i + 8 < buf.size(); ++i) {
        if (std::memcmp(buf.data() + i, "EVNT", 4) == 0) {
            evnt_len = rd32be(buf.data() + i + 4);
            evnt_pos = i + 8;
            break;
        }
    }
    if (evnt_pos == 0 || evnt_pos + evnt_len > buf.size()) return false;

    size_t pos = evnt_pos;
    size_t end = evnt_pos + evnt_len;
    double cur_sec = 0.0;
    constexpr double SEC_PER_TICK = 1.0 / 120.0;

    while (pos < end) {
        uint8_t b = buf[pos];
        if (b < 0x80) {
            uint32_t ticks = 0;
            while (pos < end && buf[pos] < 0x80) {
                ticks += buf[pos++];
                if (buf[pos - 1] < 0x7F) break;
            }
            cur_sec += static_cast<double>(ticks) * SEC_PER_TICK;
            continue;
        }

        uint8_t status = buf[pos++];
        uint8_t type = status & 0xF0;

        if (status == 0xFF) {
            if (pos >= end) break;
            uint8_t meta_type = buf[pos++];
            uint32_t mlen = read_vlq(buf.data(), pos, end);
            if (meta_type == 0x2F) break;
            pos = std::min(end, pos + mlen);
        } else if (status == 0xF0 || status == 0xF7) {
            uint32_t slen = read_vlq(buf.data(), pos, end);
            pos = std::min(end, pos + slen);
        } else if (type == 0x90) {
            if (pos + 2 > end) break;
            uint8_t key = buf[pos++];
            uint8_t vel = buf[pos++];
            uint32_t dur_ticks = read_vlq(buf.data(), pos, end);
            if (vel > 0) {
                XmiEvent ev;
                ev.time_sec = cur_sec;
                ev.status = status;
                ev.data1 = key;
                ev.data2 = vel;
                ev.duration_sec = std::max(0.05, static_cast<double>(dur_ticks) * SEC_PER_TICK);
                out.events.push_back(ev);
                if (cur_sec + ev.duration_sec > out.total_duration)
                    out.total_duration = cur_sec + ev.duration_sec;
            }
        } else if (type == 0xC0 || type == 0xD0) {
            if (pos + 1 > end) break;
            XmiEvent ev;
            ev.time_sec = cur_sec;
            ev.status = status;
            ev.data1 = buf[pos++];
            out.events.push_back(ev);
        } else if (type == 0x80 || type == 0xA0 || type == 0xB0 || type == 0xE0) {
            if (pos + 2 > end) break;
            pos += 2;
        }
    }

    if (out.total_duration < 0.2 && !out.events.empty())
        out.total_duration = out.events.back().time_sec + 0.3;
    out.loaded = !out.events.empty();
    return out.loaded;
}

std::vector<SwitchBtn> AssetManager::load_lesson_buttons(const std::string& lee_name, DifficultyTier tier, size_t max_len) const {
    auto buf = read_file(lee_name);
    int n_btns = tier_button_count(tier);
    std::vector<SwitchBtn> seq;
    seq.reserve(max_len);

    int streak = 0;
    SwitchBtn prev = SwitchBtn::NONE;
    uint32_t hash_state = 0x13579BDFu + static_cast<uint32_t>(tier) * 97u;

    for (size_t i = 0; i < buf.size() && seq.size() < max_len; ++i) {
        unsigned char c = buf[i];
        if (c < 33 || c > 126 || c == '~' || c == '`') continue;

        int idx = 0;
        if (n_btns == 4) {
            switch (std::tolower(c)) {
                case 'a': case 'f': case 'j': case 'e': case 't': case '1': idx = 0; break;
                case 's': case 'g': case 'k': case 'r': case 'y': case '2': idx = 1; break;
                case 'd': case 'h': case 'l': case 'w': case 'u': case '3': idx = 2; break;
                default:                                                     idx = 3; break;
            }
        } else {
            hash_state = hash_state * 1103515245u + c * 31u + 12345u;
            idx = static_cast<int>((c + (hash_state >> 16)) % static_cast<uint32_t>(n_btns));
        }

        SwitchBtn b = static_cast<SwitchBtn>(idx);
        if (b == prev) {
            ++streak;
            if (streak >= 2) {
                b = static_cast<SwitchBtn>((idx + 1 + (i % (n_btns - 1))) % n_btns);
                streak = 0;
            }
        } else {
            streak = 0;
        }
        prev = b;
        seq.push_back(b);
    }

    if (seq.empty()) {
        for (size_t i = 0; i < max_len; ++i)
            seq.push_back(static_cast<SwitchBtn>((i * 3 + i / 4) % n_btns));
    }
    return seq;
}

bool AssetManager::init(const std::string& base_dir) {
    base_dir_ = base_dir;

    load_crx("LOGO.CRX", crx_logo);
    load_crx("GREET.CRX", crx_greet);
    load_crx("GREETBG.CRX", crx_greetbg);
    load_crx("MAINMENU.CRX", crx_mainmenu);
    load_crx("OUTSIDE.CRX", crx_outside);
    load_crx("WATER.CRX", crx_water);
    load_crx("CASTLE.CRX", crx_castle);
    load_crx("BLACKBRD.CRX", crx_blackbrd);
    load_crx("OCASTLE.CRX", crx_ocastle);
    load_crx("WCAS0001.CRX", crx_wcas);
    load_crx("ENDF.CRX", crx_endf);
    load_crx("OUTSKY.CRX", crx_outsky);
    load_crx("RCARD.CRX", crx_rcard);
    load_crx("CERTIF.CRX", crx_certif);
    load_crx("PREFS.CRX", crx_prefs);
    load_crx("HELP.CRX", crx_help);

    load_castle_bgs("CASTLE.BGS", castle_bgs);
    load_ani("MOUT.ANI", ani_mout);
    load_ani("LOUT.ANI", ani_lout);
    load_ani("POUT.ANI", ani_pout);

    load_palette("MPALLET.GPO", pal_mario);
    load_palette("LPALLET.GPO", pal_luigi);
    load_palette("PPALLET.GPO", pal_princess);
    load_palette("CPALLET.GPO", pal_castle);
    load_palette("TURTLE.GPO", pal_turtle);
    load_palette("BITER.GPO", pal_biter);
    load_palette("FINGER.GPO", pal_finger);

    load_sprite_bank("WALKING", false, sp_walking);
    load_sprite_bank("OUTSIDE", false, sp_outside);
    load_sprite_bank("WATER", false, sp_water);
    load_sprite_bank("CASTLE", false, sp_castle);
    load_sprite_bank("GREET", false, sp_greet);
    load_sprite_bank("GREET2", false, sp_greet2);
    load_sprite_bank("PRACTICE", false, sp_practice);
    load_sprite_bank("IDLE", true, sp_idle);
    load_sprite_bank("FINGER", false, sp_finger);

    load_font("FONT3H", "font3", font3);
    load_font("FONT5H", "font5", font5);
    load_font("FONT7H", "font7", font7);
    load_font("FONT9H", "font9", font9);

    load_msd("ENGLISH.MSD");

    load_voc("WELCOME.VOC", voc_welcome);
    load_voc("READY.VOC", voc_ready);
    load_voc("CONGRATS.VOC", voc_congrats);
    load_voc("TOOBAD.VOC", voc_toobad);

    load_xmi("ATYP1.XMI", bgm_menu);
    load_xmi("ATYP2.XMI", bgm_outside);
    load_xmi("ATYP3.XMI", bgm_water);
    load_xmi("ATYP4.XMI", bgm_castle);

    load_xmi("SFX01.ADL", sfx_hit);
    load_xmi("SFX02.ADL", sfx_err);
    load_xmi("SFX03.ADL", sfx_jump);
    load_xmi("SFX05.ADL", sfx_win);
    load_xmi("SFX08.ADL", sfx_click);

    return crx_mainmenu.loaded && font5.loaded;
}
