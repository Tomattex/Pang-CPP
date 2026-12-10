#pragma once
// Updates of the port, from a small text file on the web (PIXPANG_UPDATE_URL):
//
//   version=1.0.1
//   archivo=pixpang.exe 5358080 <sha256> 1.0.1/pixpang.exe
//   archivo=pixpang-launcher.exe 2120192 <sha256> 1.0.1/pixpang-launcher.exe
//
// One "archivo=" line per file: its name next to the launcher, its size in
// bytes, its SHA-256 and where to download it (relative to the text file, or a
// full URL). tools/make_release.py writes it. The launcher looks for it in the
// background when it starts; when the version there is newer than its own,
// one click downloads every file, checks it and swaps it in (the old one is
// kept as <name>.old until the next start, since a running program can be
// renamed but not deleted), and the launcher starts again in its new version.
#include <string>

namespace launcher::update {

enum class State {
    Idle,         // no address to look at
    Checking,
    UpToDate,     // also when the server could not be reached: nothing to offer
    Available,    // latest() is newer
    Downloading,  // progress()
    Failed,       // error() says why; another click tries again
    Installed,    // the new files are in place: start the launcher again
};

// Starts looking, in the background, at `url` ("": PIXPANG_UPDATE_URL).
void check(const std::string& url = {});
void install();  // starts downloading what check() found
State state();
std::string latest();
float progress();  // 0..1
std::string error();

// Removes the *.old files a previous update left next to the launcher.
void clean_up();

// "1.0.10" > "1.0.9": each dot-separated number compared in turn.
int compare_versions(const std::string& a, const std::string& b);

}  // namespace launcher::update
