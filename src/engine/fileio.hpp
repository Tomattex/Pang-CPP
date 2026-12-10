#pragma once
#include <concepts>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#include "engine/files.hpp"

namespace fx {

// --- Text files (fopen/fgets/fclose) ---
inline constexpr int O_READ = 0, O_WRITE = 1, O_READWRITE = 2, O_UPDATE = 2, O_ZREAD = 3, O_ZWRITE = 4;

int fopen(std::string_view path, int mode);  // handle, 0 on error
void fclose(int handle);
// Next line, keeping its '\n' like Fénix (a CR before it is dropped). The
// result is UTF-8: lines that already are valid UTF-8 are kept, anything else
// is read as Latin-1. "" at end of file.
std::string fgets(int handle);
// The bytes up to the next '\n' (included), as they are in the file.
std::string read_line(int handle);
// Adds bytes to a file opened for writing (written out at fclose()); how many.
size_t fwrite(int handle, const void* data, size_t size);
bool feof(int handle);

// --- Directories ---
struct FileInfo {
    std::string path, name;
    bool directory = false, hidden = false, readonly = false;
    int size = 0;
};
inline FileInfo fileinfo;

// Each call returns the next file matching `pattern` (wildcards in the last
// component) and fills `fileinfo`; "" when there are no more, which also
// restarts the search. Names come in case-insensitive alphabetical order, like
// FindFirstFile on NTFS.
std::string glob(std::string_view pattern);
bool mkdir(std::string_view path);

int len(std::string_view utf8);  // length in characters

// Closes every file and forgets the search in progress, as at start-up.
void reset_files();

// --- save() / load() ---
// Fénix dumps variables as packed little-endian data: int = 4 bytes, word = 2,
// byte = 1, string = int32 length + bytes. Arrays are written element by
// element and structs member by member. Structs take part by providing
//     template <class A> void io(A& a) { a(member1); a(member2); ... }

class SaveWriter {
public:
    std::vector<uint8_t> data;

    template <class T>
        requires std::integral<T>
    void operator()(const T& v) {
        const auto* p = reinterpret_cast<const uint8_t*>(&v);
        data.insert(data.end(), p, p + sizeof(T));
    }
    void operator()(const std::string& s);
    template <class T, size_t N>
    void operator()(const T (&a)[N]) {
        for (const T& e : a) (*this)(e);
    }
    template <class T>
        requires requires(T& t, SaveWriter& w) { t.io(w); }
    void operator()(const T& v) {
        const_cast<T&>(v).io(*this);
    }
};

class SaveReader {
public:
    explicit SaveReader(const std::vector<uint8_t>& d) : data_(d) {}

    // A short file fills what it can and leaves the rest untouched.
    template <class T>
        requires std::integral<T>
    void operator()(T& v) {
        if (pos_ + sizeof(T) > data_.size()) {
            pos_ = data_.size();
            return;
        }
        std::memcpy(&v, data_.data() + pos_, sizeof(T));
        pos_ += sizeof(T);
    }
    void operator()(std::string& s);
    template <class T, size_t N>
    void operator()(T (&a)[N]) {
        for (T& e : a) (*this)(e);
    }
    template <class T>
        requires requires(T& t, SaveReader& r) { t.io(r); }
    void operator()(T& v) {
        v.io(*this);
    }

private:
    const std::vector<uint8_t>& data_;
    size_t pos_ = 0;
};

template <class T>
bool save(std::string_view path, const T& v) {
    SaveWriter w;
    w(v);
    return write_file(resolve(path), w.data.data(), w.data.size());
}

template <class T>
bool load(std::string_view path, T& v) {
    const auto data = read_file(resolve(path));
    if (!data) return false;
    SaveReader r(*data);
    r(v);
    return true;
}

}  // namespace fx
