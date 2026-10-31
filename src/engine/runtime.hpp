#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace fx {

// --- Fénix globals ---
inline int timer[10] = {};       // hundredths of a second, freely writable
inline bool full_screen = false;  // applied by set_mode()
inline int fps = 0;               // frames actually shown during the last second
inline std::vector<std::string> argv;

// Globals the game assigns but the port does not need: the screen is redrawn
// whole every frame, colour depth is fixed and the mixer picks its own format.
inline int dump_type = 0, restore_type = 0;
inline int graph_mode = 16, alpha_steps = 16;
inline int sound_freq = 22050, sound_mode = 1;
inline constexpr int mode_16bits = 16;

// Video modes as Fénix encodes them: width * 10000 + height.
inline constexpr int m320x200 = 3200200, m640x480 = 6400480, m800x600 = 8000600, m1024x768 = 10240768;

// --- Video / timing ---
void set_mode(int width, int height, int depth = 16);
void set_mode(int mode);  // set_mode(m800x600)
void set_fps(int frames_per_second, int max_skip);
void set_title(std::string_view title);
void set_icon(int file, int graph);
void select_joy(int n);  // only joystick 0 is supported

// Debug output (Fénix say()).
void say(std::string_view text);

// --- Date ---
// The clock starts with the program and moves with the game's own time, so a
// replay of the game (engine/journal.hpp) sees the same dates.
int time();                                      // seconds since 1970
std::string ftime(std::string_view format, int t);  // strftime() in the local time of the start

// Ends the program (Fénix exit()): the calling process stops right there, no
// other process runs and the frame is not drawn. The game calls it both as
// exit("text", n) and exit(0, 0).
void exit(std::string_view message, int code = 0);
void exit(int message = 0, int code = 0);
bool exit_requested();

// --- Maths (angles in thousandths of a degree, y axis pointing down) ---
// rand() uses the generator of Windows' C runtime, seeded with the time, like
// Fénix 0.84: a + (b - a + 1) * rand() / 32768.
int rand(int min, int max);
void rand_seed(unsigned seed);
int get_distx(int angle, int dist);
int get_disty(int angle, int dist);
int fget_angle(int x1, int y1, int x2, int y2);
int fget_dist(int x1, int y1, int x2, int y2);
int get_dist(int id);    // from the running process to `id`
int get_angle(int id);   // from the running process to `id`
void advance(int dist);  // moves the running process along its angle

// --- Strings (Fénix helpers) ---
std::string itoa(int v);
int atoi(std::string_view s);
std::string substr(std::string_view s, int start, int count);
std::string chr(int code);  // Latin-1 code -> UTF-8

struct RunOptions {
    std::string title = "PiX Pang";
    int width = 800, height = 600;
    std::string data_marker;  // a file that tells where the game data is (see locate_data_dir())
    // Puts the game's own globals back to their start-up values (online play
    // starts the game over in place when joining someone's game).
    void (*reset_game)() = nullptr;
};

// Creates the window, then runs `boot` (which spawns the first process) and the
// main loop until exit() is called or no process is left. Returns the exit code.
// Everything the game depends on is kept in the journal (engine/journal.hpp).
//
// Command-line arguments end up in fx::argv. Some are handled here, for testing:
//   --shot <file.png>  save the screen after a number of frames and quit
//   --frames <n>       frames to run before the screenshot (default 30)
//   --keys <f:k,...>   hold key code k during frame f (e.g. "40:28,90:57")
//   --mouse <f:x:y:b,...>  move the mouse to (x, y) at frame f, buttons b
//   --seed <n>         fixed rand() seed
//   --fast             no frame pacing (runs as fast as possible; --shot implies it)
//   --paced            frame pacing even with --shot (timers still move a whole frame each)
int run(int argc, char** args, const RunOptions& options, void (*boot)());

}  // namespace fx
