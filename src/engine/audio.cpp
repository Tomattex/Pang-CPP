// Sound effects and music, mixed by SDL3. Mirrors what Fénix 0.84 did with
// SDL_mixer: 8 sound channels (a sound is dropped when all are busy), per-channel
// panning, and one music track (OGG, XM, or IT/MOD/S3M through libxmp).
#include "engine/audio.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "engine/files.hpp"

#include <xmp.h>

// stb_vorbis is compiled in stb_impl.cpp; only its declarations are needed here.
#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"

// jar_xm.h has C-only inline helpers in its header part, so only the functions
// used here are declared (the library is compiled in codecs_impl.c).
extern "C" {
typedef struct jar_xm_context_s jar_xm_context_t;
int jar_xm_create_context_safe(jar_xm_context_t** ctx, const char* moddata, size_t moddata_length, uint32_t rate);
void jar_xm_free_context(jar_xm_context_t* ctx);
void jar_xm_generate_samples(jar_xm_context_t* ctx, float* output, size_t numsamples);
uint8_t jar_xm_get_loop_count(jar_xm_context_t* ctx);
}

namespace fx {

namespace {

constexpr int kRate = 44100;
constexpr int kChannels = 8;  // SDL_mixer's default, which Fénix kept
const SDL_AudioSpec kMixSpec{SDL_AUDIO_F32, 2, kRate};

struct Sound {
    std::vector<float> frames;  // interleaved stereo at kRate
};

struct Channel {
    SDL_AudioStream* stream = nullptr;
    const Sound* sound = nullptr;  // nullptr: free
    size_t pos = 0;                // in frames
    int loops = 0;
    float left = 1, right = 1;
};

enum class SongType { Ogg, Xm, Module };

struct Song {
    SongType type;
    // Shared between every load of the same file: PiX Pang loads the level
    // music again for every level and never unloads it (it unloads the wrong id).
    std::shared_ptr<const std::vector<uint8_t>> data;
};

struct Music {
    SDL_AudioStream* stream = nullptr;
    const Song* song = nullptr;
    stb_vorbis* ogg = nullptr;
    jar_xm_context_t* xm = nullptr;
    xmp_context module = nullptr;
    int channels = 2;
    int rate = kRate;  // of the decoded frames
    int loops = 0;
    bool playing = false;
    uint64_t fade_total = 0, fade_left = 0;  // in frames; 0 = not fading
    uint8_t xm_loops_seen = 0;
};

SDL_AudioDeviceID g_device = 0;
// audio::set_silent(): the song the game would be playing.
struct Silence {
    bool on = false;
    int song = -1, loops = 0;
} g_silence;
std::map<int, std::unique_ptr<Sound>> g_sounds;
std::map<int, std::unique_ptr<Song>> g_songs;
std::map<fs::path, std::weak_ptr<const std::vector<uint8_t>>> g_song_files;
int g_next_sound = 1, g_next_song = 1;
std::array<Channel, kChannels> g_channels;
Music g_music;

class StreamLock {
public:
    explicit StreamLock(SDL_AudioStream* s) : s_(s) {
        if (s_) SDL_LockAudioStream(s_);
    }
    ~StreamLock() {
        if (s_) SDL_UnlockAudioStream(s_);
    }
    StreamLock(const StreamLock&) = delete;
    StreamLock& operator=(const StreamLock&) = delete;

private:
    SDL_AudioStream* s_;
};

// The rate a `src` Hz stream really played at in Fénix. SDL 1.2's
// SDL_BuildAudioCVT (used by SDL_mixer for WAVs and OGG music) only halves or
// doubles the rate; when what is left is not a match it "punts" and plays the
// samples as if they were already at the mixer rate. A 48 kHz OGG on PiX
// Pang's 44.1 kHz mixer comes out about 8% slower and lower in pitch.
int sdl12_played_rate(int src) {
    if (src <= 0 || src == kRate) return kRate;
    const bool down = src > kRate;
    int lo = down ? kRate : src;
    const int hi = down ? src : kRate;
    int factor = 1;
    while ((lo * 2) / 100 <= hi / 100) lo *= 2, factor *= 2;
    if (lo / 100 == hi / 100) return src;  // converted properly
    return down ? kRate * factor : kRate / factor;
}

// --- Sound channels ----------------------------------------------------------------------

void SDLCALL channel_callback(void* userdata, SDL_AudioStream* stream, int additional, int /*total*/) {
    Channel& ch = *static_cast<Channel*>(userdata);
    float buf[1024 * 2];
    int frames_needed = additional / int(sizeof(float) * 2);
    while (frames_needed > 0 && ch.sound) {
        const std::vector<float>& src = ch.sound->frames;
        const size_t total = src.size() / 2;
        if (ch.pos >= total) {
            if (ch.loops == 0) {
                ch.sound = nullptr;
                break;
            }
            if (ch.loops > 0) --ch.loops;
            ch.pos = 0;
            if (total == 0) {
                ch.sound = nullptr;
                break;
            }
        }
        const int n = static_cast<int>(std::min<size_t>({size_t(frames_needed), total - ch.pos, 1024}));
        for (int i = 0; i < n; ++i) {
            buf[i * 2] = src[(ch.pos + i) * 2] * ch.left;
            buf[i * 2 + 1] = src[(ch.pos + i) * 2 + 1] * ch.right;
        }
        SDL_PutAudioStreamData(stream, buf, n * int(sizeof(float) * 2));
        ch.pos += n;
        frames_needed -= n;
    }
}

// --- Music -----------------------------------------------------------------------------------

// The module player set up as SDL_mixer 1.2 set up MikMod for Fénix: no
// interpolation, full stereo separation, master volume 96 of 128; the song
// stops at its end (wrap = loop = 0) and the music loop starts it again.
bool start_module() {
    if (xmp_start_player(g_music.module, kRate, 0) != 0) return false;
    xmp_set_player(g_music.module, XMP_PLAYER_INTERP, XMP_INTERP_NEAREST);
    xmp_set_player(g_music.module, XMP_PLAYER_MIX, 100);
    xmp_set_player(g_music.module, XMP_PLAYER_VOLUME, 75);
    return true;
}

void close_music_decoders() {
    if (g_music.ogg) stb_vorbis_close(g_music.ogg);
    if (g_music.xm) jar_xm_free_context(g_music.xm);
    if (g_music.module) {
        xmp_end_player(g_music.module);
        xmp_release_module(g_music.module);
        xmp_free_context(g_music.module);
    }
    g_music.ogg = nullptr;
    g_music.xm = nullptr;
    g_music.module = nullptr;
}

// Decodes up to `frames` frames into `out` (channels per frame = g_music.channels).
// Returns the frames written; 0 at the end of the song.
int decode_music(float* out, int frames) {
    if (g_music.ogg) return stb_vorbis_get_samples_float_interleaved(g_music.ogg, g_music.channels, out, frames * g_music.channels);
    if (g_music.xm) {
        if (jar_xm_get_loop_count(g_music.xm) != g_music.xm_loops_seen) return 0;  // reached its end
        jar_xm_generate_samples(g_music.xm, out, static_cast<size_t>(frames));
        return frames;
    }
    if (g_music.module) {
        int16_t pcm[1024 * 2];
        frames = std::min(frames, 1024);
        if (xmp_play_buffer(g_music.module, pcm, frames * 4, 1) != 0) return 0;  // reached its end
        for (int i = 0; i < frames * 2; ++i) out[i] = pcm[i] / 32768.0f;
        return frames;
    }
    return 0;
}

bool restart_music() {
    if (g_music.ogg) return stb_vorbis_seek_start(g_music.ogg) != 0;
    if (g_music.xm) {
        g_music.xm_loops_seen = jar_xm_get_loop_count(g_music.xm);  // the module restarts by itself
        return true;
    }
    if (g_music.module) {
        xmp_end_player(g_music.module);
        return start_module();
    }
    return false;
}

void SDLCALL music_callback(void* /*userdata*/, SDL_AudioStream* stream, int additional, int /*total*/) {
    if (!g_music.playing) return;
    float buf[1024 * 2];
    const int frame_bytes = int(sizeof(float)) * g_music.channels;
    int frames_needed = additional / frame_bytes;
    while (frames_needed > 0 && g_music.playing) {
        int n = decode_music(buf, std::min(frames_needed, 1024));
        if (n <= 0) {
            if (g_music.loops == 0 || !restart_music()) {
                g_music.playing = false;
                break;
            }
            if (g_music.loops > 0) --g_music.loops;
            continue;
        }
        if (g_music.fade_total) {
            for (int i = 0; i < n; ++i) {
                const float gain = float(g_music.fade_left) / float(g_music.fade_total);
                for (int c = 0; c < g_music.channels; ++c) buf[i * g_music.channels + c] *= gain;
                if (g_music.fade_left) --g_music.fade_left;
            }
            if (!g_music.fade_left) g_music.playing = false;
        }
        SDL_PutAudioStreamData(stream, buf, n * frame_bytes);
        frames_needed -= n;
    }
}

void stop_music_locked() {
    g_music.playing = false;
    g_music.fade_total = g_music.fade_left = 0;
    close_music_decoders();
    g_music.song = nullptr;
}

std::string lower_ext(const fs::path& p) {
    const auto u8 = p.extension().u8string();
    std::string e(u8.begin(), u8.end());
    for (char& c : e) c = static_cast<char>(SDL_tolower(c));
    return e;
}

}  // namespace

// --- Sound effects ---------------------------------------------------------------------------

int load_wav(std::string_view path) {
    const fs::path file = resolve(path);
    auto data = read_file(file);
    if (!data) {
        SDL_Log("load_wav: no se pudo leer %s", file.string().c_str());
        return -1;
    }
    SDL_AudioSpec spec;
    Uint8* buf = nullptr;
    Uint32 len = 0;
    if (!SDL_LoadWAV_IO(SDL_IOFromConstMem(data->data(), data->size()), true, &spec, &buf, &len)) {
        SDL_Log("load_wav: %s: %s", file.string().c_str(), SDL_GetError());
        return -1;
    }
    spec.freq = sdl12_played_rate(spec.freq);
    Uint8* out = nullptr;
    int out_len = 0;
    const bool ok = SDL_ConvertAudioSamples(&spec, buf, static_cast<int>(len), &kMixSpec, &out, &out_len);
    SDL_free(buf);
    if (!ok) return -1;
    auto sound = std::make_unique<Sound>();
    sound->frames.assign(reinterpret_cast<float*>(out), reinterpret_cast<float*>(out) + out_len / sizeof(float));
    SDL_free(out);
    const int id = g_next_sound++;
    g_sounds[id] = std::move(sound);
    return id;
}

int play_wav(int sound, int loops) {
    auto it = g_sounds.find(sound);
    if (!g_device || it == g_sounds.end() || g_silence.on) return -1;
    for (int c = 0; c < kChannels; ++c) {
        Channel& ch = g_channels[c];
        StreamLock lock(ch.stream);
        if (ch.sound) continue;
        ch.sound = it->second.get();
        ch.pos = 0;
        ch.loops = loops;
        return c;
    }
    return -1;  // every channel busy: the sound is dropped, like SDL_mixer does
}

void stop_wav(int channel) {
    if (channel < 0 || channel >= kChannels) return;
    StreamLock lock(g_channels[channel].stream);
    g_channels[channel].sound = nullptr;
}

void set_panning(int channel, int left, int right) {
    if (channel < 0 || channel >= kChannels) return;
    Channel& ch = g_channels[channel];
    StreamLock lock(ch.stream);
    if (!ch.sound) return;  // only while playing (Mix_Playing check in Fénix)
    // Kept after the sound ends, like an SDL_mixer panning effect.
    ch.left = static_cast<uint8_t>(left) / 255.0f;
    ch.right = static_cast<uint8_t>(right) / 255.0f;
}

// --- Music -----------------------------------------------------------------------------------

int load_song(std::string_view path) {
    const fs::path file = resolve(path);
    const std::string ext = lower_ext(file);
    SongType type;
    if (ext == ".ogg") type = SongType::Ogg;
    else if (ext == ".xm") type = SongType::Xm;
    else if (ext == ".it" || ext == ".mod" || ext == ".s3m") type = SongType::Module;
    else {
        SDL_Log("load_song: formato no soportado: %s", file.string().c_str());
        return -1;
    }
    std::shared_ptr<const std::vector<uint8_t>> data = g_song_files[file].lock();
    if (!data) {
        auto bytes = read_file(file);
        if (!bytes) {
            SDL_Log("load_song: no se pudo leer %s", file.string().c_str());
            return -1;
        }
        data = std::make_shared<const std::vector<uint8_t>>(std::move(*bytes));
        g_song_files[file] = data;
    }
    const int id = g_next_song++;
    g_songs[id] = std::make_unique<Song>(Song{type, std::move(data)});
    return id;
}

void play_song(int song, int loops) {
    if (g_silence.on) {
        g_silence.song = song, g_silence.loops = loops;
        return;
    }
    auto it = g_songs.find(song);
    if (!g_device || it == g_songs.end()) return;
    const Song& s = *it->second;

    StreamLock lock(g_music.stream);
    stop_music_locked();
    int channels = 2, rate = kRate;
    if (s.type == SongType::Ogg) {
        int err = 0;
        g_music.ogg = stb_vorbis_open_memory(s.data->data(), static_cast<int>(s.data->size()), &err, nullptr);
        if (!g_music.ogg) {
            SDL_Log("play_song: OGG no valido (error %d)", err);
            return;
        }
        const stb_vorbis_info info = stb_vorbis_get_info(g_music.ogg);
        channels = std::clamp(info.channels, 1, 2);
        rate = sdl12_played_rate(static_cast<int>(info.sample_rate));
    } else if (s.type == SongType::Module) {
        g_music.module = xmp_create_context();
        if (!g_music.module || xmp_load_module_from_memory(g_music.module, s.data->data(), static_cast<long>(s.data->size())) != 0) {
            if (g_music.module) xmp_free_context(g_music.module);
            g_music.module = nullptr;
            SDL_Log("play_song: modulo no valido");
            return;
        }
        if (!start_module()) {
            xmp_release_module(g_music.module);
            xmp_free_context(g_music.module);
            g_music.module = nullptr;
            SDL_Log("play_song: no se pudo empezar el modulo");
            return;
        }
    } else {
        if (jar_xm_create_context_safe(&g_music.xm, reinterpret_cast<const char*>(s.data->data()), s.data->size(),
                                       kRate) != 0) {
            g_music.xm = nullptr;
            SDL_Log("play_song: XM no valido");
            return;
        }
        g_music.xm_loops_seen = jar_xm_get_loop_count(g_music.xm);
    }
    const SDL_AudioSpec src{SDL_AUDIO_F32, channels, rate};
    SDL_SetAudioStreamFormat(g_music.stream, &src, nullptr);
    SDL_ClearAudioStream(g_music.stream);
    g_music.channels = channels;
    g_music.rate = rate;
    g_music.song = &s;
    g_music.loops = loops;
    g_music.playing = true;
}

void stop_song() {
    g_silence.song = -1;
    StreamLock lock(g_music.stream);
    stop_music_locked();
    if (g_music.stream) SDL_ClearAudioStream(g_music.stream);
}

void unload_song(int song) {
    if (song == g_silence.song) g_silence.song = -1;
    auto it = g_songs.find(song);
    if (it == g_songs.end()) return;
    StreamLock lock(g_music.stream);
    if (g_music.song == it->second.get()) stop_music_locked();
    g_songs.erase(it);
}

bool is_playing_song() {
    if (g_silence.on) return g_silence.song >= 0;
    StreamLock lock(g_music.stream);
    return g_music.playing;
}

void fade_music_off(int ms) {
    g_silence.song = -1;
    StreamLock lock(g_music.stream);
    if (!g_music.playing) return;
    if (ms <= 0) {
        stop_music_locked();
        return;
    }
    g_music.fade_total = g_music.fade_left = static_cast<uint64_t>(ms) * g_music.rate / 1000;
}

void play_cd(int /*track*/, int /*mode*/) {}
void stop_cd() {}
bool is_playing_cd() { return false; }

// --- Device ------------------------------------------------------------------------------------

namespace audio {

void init() {
    g_device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &kMixSpec);
    if (!g_device) {
        SDL_Log("Sin audio: %s", SDL_GetError());
        return;
    }
    for (Channel& ch : g_channels) {
        ch.stream = SDL_CreateAudioStream(&kMixSpec, nullptr);
        SDL_SetAudioStreamGetCallback(ch.stream, channel_callback, &ch);
        SDL_BindAudioStream(g_device, ch.stream);
    }
    g_music.stream = SDL_CreateAudioStream(&kMixSpec, nullptr);
    SDL_SetAudioStreamGetCallback(g_music.stream, music_callback, nullptr);
    SDL_BindAudioStream(g_device, g_music.stream);
}

void shutdown() {
    if (!g_device) return;
    for (Channel& ch : g_channels) {
        SDL_DestroyAudioStream(ch.stream);
        ch = Channel{};
    }
    SDL_DestroyAudioStream(g_music.stream);
    g_music.stream = nullptr;
    stop_music_locked();
    SDL_CloseAudioDevice(g_device);
    g_device = 0;
    g_sounds.clear();
    g_songs.clear();
    g_song_files.clear();
}

void reset() {
    for (Channel& ch : g_channels) {
        StreamLock lock(ch.stream);
        ch.sound = nullptr;
        ch.pos = 0, ch.loops = 0;
        ch.left = ch.right = 1;
    }
    stop_song();
    g_sounds.clear();
    g_songs.clear();
    g_next_sound = g_next_song = 1;
    g_silence = Silence{};
}

void set_silent(bool on) {
    const Silence was = g_silence;
    g_silence = Silence{};
    g_silence.on = on;
    if (!on && was.on && was.song >= 0) play_song(was.song, was.loops);
}

void set_gains(float effects, float music) {
    for (Channel& ch : g_channels)
        if (ch.stream) SDL_SetAudioStreamGain(ch.stream, effects);
    if (g_music.stream) SDL_SetAudioStreamGain(g_music.stream, music);
}

}  // namespace audio
}  // namespace fx
