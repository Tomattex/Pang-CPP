#pragma once
#include <string_view>

namespace fx {

// --- Sound effects (WAV) ---
int load_wav(std::string_view path);   // sound id, -1 on error
int play_wav(int sound, int loops);    // channel, -1 on error; loops = extra repetitions (-1 forever)
void stop_wav(int channel);
void set_panning(int channel, int left, int right);  // 0..255 per side

// --- Music (OGG / XM) ---
int load_song(std::string_view path);  // song id, -1 on error
void play_song(int song, int loops);   // loops = extra repetitions (0 plays once, -1 forever)
void stop_song();
void unload_song(int song);
bool is_playing_song();
void fade_music_off(int ms);

// --- CD audio ---
// There is no CD drive to play from: play_cd() does nothing and is_playing_cd()
// is always false, which makes PiX Pang fall back to its OGG soundtrack.
void play_cd(int track, int mode);
void stop_cd();
bool is_playing_cd();

namespace audio {
void init();
void shutdown();
// Nothing loaded or playing, ids start over (the device stays open).
void reset();
// While silent nothing is heard; the music asked for meanwhile starts when it
// ends. Used while a joining machine catches up with the game.
void set_silent(bool on);
// How loud the sound effects and the music play (1: as loaded). The game
// leaves them as they are; the launcher turns them down.
void set_gains(float effects, float music);
}  // namespace audio

}  // namespace fx
