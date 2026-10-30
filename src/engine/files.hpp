#pragma once
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace fx {

namespace fs = std::filesystem;

// Directory that holds the game data (fpg/, fnt/, wav/...). Located at start-up.
const fs::path& data_dir();
void set_data_dir(fs::path dir);

// Searches `start` and its parents for a directory containing `marker`
// (e.g. "fpg/pixpang.fpg"). Returns the first match.
std::optional<fs::path> find_data_dir(const fs::path& start, const fs::path& marker);

// Sets the data directory to the first folder containing `marker`, looking from
// the working directory and then from the executable's folder upwards.
bool locate_data_dir(const fs::path& marker);

// Turns a Fénix path (".\fpg\x.fpg", "c:\PiXPang\opciones.dat") into a real path
// under the data directory. The game hardcoded "c:\PiXPang\" as its install dir,
// so that prefix is treated the same as ".\".
fs::path resolve(std::string_view fenix_path);

bool file_exists(std::string_view fenix_path);

std::optional<std::vector<uint8_t>> read_file(const fs::path& path);
bool write_file(const fs::path& path, const void* data, size_t size);

// Reads a file that may be gzip-compressed (Fénix FPG/FNT/MAP files often are).
// The gzip CRC is deliberately not verified: several original PiX Pang FPGs carry
// a wrong CRC even though their deflate stream is intact, and Fénix accepted them.
std::optional<std::vector<uint8_t>> read_maybe_gzip(const fs::path& path);

}  // namespace fx
