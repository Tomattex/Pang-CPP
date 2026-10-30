// fxview: asset browser and runtime sandbox for the PiX Pang port.
//
//   F1  FPG browser     (Left/Right: file, Up/Down: page)
//   F2  font viewer     (C: toggle CP850 / ISO-8859-1)
//   F3  sandbox         (balls with pixel-perfect collision against a
//                        rotating, scaling sprite that follows the mouse)
//   Esc quit
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "engine/fenix.hpp"

using namespace fx;

namespace {

std::vector<fs::path> list_files(const fs::path& dir, const char* ext) {
    std::vector<fs::path> out;
    std::error_code ec;
    for (const auto& e : fs::recursive_directory_iterator(dir, ec))
        if (e.is_regular_file() && e.path().extension() == ext) out.push_back(e.path());
    std::sort(out.begin(), out.end());
    return out;
}

std::string relative_name(const fs::path& p) {
    const auto u8 = fs::relative(p, data_dir()).generic_u8string();
    return std::string(u8.begin(), u8.end());
}

// Edge-triggered key reading.
class Keys {
public:
    bool pressed(int code) {
        const bool now = key(code), before = held_[code];
        held_[code] = now;
        return now && !before;
    }

private:
    bool held_[kKeyCount] = {};
};

struct Thumb : Process {
    Thumb(int f, int g, int px, int py, int s) {
        file = f, graph = g, x = px, y = py, size = s;
    }
    Task run() override {
        for (;;) co_await frame();
    }
};

struct Spinner : Process {
    Task run() override {
        graph = 704;  // big ball from pixpang.fpg
        z = -10;
        int t = 0;
        for (;;) {
            x = mouse.x, y = mouse.y;
            angle += 1500;
            size = 100 + get_distx(t * 3000, 60);
            flags = key(_m) ? B_HMIRROR : 0;
            ++t;
            co_await frame();
        }
    }
};

struct Ball : Process {
    int vx, vy = 0;
    Ball(int px, int py, int g, int dir) : vx(dir) { x = px, y = py, graph = g; }
    Task run() override {
        const int h = graphic_info(0, graph, G_HEIGHT), w = graphic_info(0, graph, G_WIDE);
        for (;;) {
            vy += 1;
            x += vx, y += vy;
            if (y > 580 - h / 2) y = 580 - h / 2, vy = -22;
            if (x < w / 2 || x > 800 - w / 2) vx = -vx;
            // Translucent while touching the spinner.
            flags = collision<Spinner>() ? B_TRANSLUCENT : 0;
            co_await frame();
        }
    }
};

struct Viewer : Process {
    enum Mode { kFpg, kFonts, kSandbox };

    Task run() override {
        set_title("fxview - PiX Pang port");
        set_fps(60, 2);
        const auto fpgs = list_files(data_dir() / "fpg", ".fpg");
        const auto fnts = list_files(data_dir() / "fnt", ".fnt");
        std::map<fs::path, int> loaded;
        std::vector<int> font_ids;
        for (const auto& f : fnts) font_ids.push_back(load_fnt(relative_name(f)));

        Mode mode = kFpg;
        int current = 0, page = 0, font_charset = 1;
        for (size_t i = 1; i + 1 < argv.size(); ++i) {  // --mode N --file N --page N --iso
            if (argv[i] == "--mode") mode = static_cast<Mode>(atoi(argv[i + 1]));
            if (argv[i] == "--file") current = atoi(argv[i + 1]);
            if (argv[i] == "--page") page = atoi(argv[i + 1]);
        }
        for (const auto& a : argv)
            if (a == "--iso") font_charset = 0;
        bool rebuild = true;
        Keys keys;

        for (;;) {
            if (key(_esc)) exit();
            if (keys.pressed(_f1)) mode = kFpg, rebuild = true;
            if (keys.pressed(_f2)) mode = kFonts, rebuild = true;
            if (keys.pressed(_f3)) mode = kSandbox, rebuild = true;

            if (mode == kFpg && !fpgs.empty()) {
                const int n = static_cast<int>(fpgs.size());
                if (keys.pressed(_right)) current = (current + 1) % n, page = 0, rebuild = true;
                if (keys.pressed(_left)) current = (current + n - 1) % n, page = 0, rebuild = true;
                if (keys.pressed(_down)) ++page, rebuild = true;
                if (keys.pressed(_up) && page > 0) --page, rebuild = true;
            }
            if (mode == kFonts && keys.pressed(_c)) font_charset ^= 1, rebuild = true;
            if (mode == kSandbox && keys.pressed(_space)) spawn<Ball>(rand(100, 700), 100, rand(701, 705), rand(0, 1) ? 3 : -3);

            if (rebuild) {
                rebuild = false;
                signal<Thumb>(s_kill);
                signal<Ball>(s_kill);
                signal<Spinner>(s_kill);
                delete_text(all_text);
                write(0, 8, 8, 0, "F1 FPG   F2 fuentes   F3 sandbox   Esc salir");

                if (mode == kFpg) show_fpg(fpgs, loaded, current, page);
                if (mode == kFonts) show_fonts(fnts, font_ids, font_charset);
                if (mode == kSandbox) {
                    write(0, 8, 24, 0, "Espacio: bola nueva   M: espejar   (las bolas se vuelven translucidas al chocar)");
                    write_int(0, 792, 8, 2, &fps);
                    spawn<Spinner>();
                    for (int i = 0; i < 6; ++i) spawn<Ball>(100 + i * 110, 120, 701 + i % 5, i % 2 ? 3 : -3);
                }
            }
            co_await frame();
        }
    }

    void show_fpg(const std::vector<fs::path>& fpgs, std::map<fs::path, int>& loaded, int current, int& page) {
        if (fpgs.empty()) {
            write(0, 400, 300, 4, "No hay FPGs");
            return;
        }
        const fs::path& path = fpgs[current];
        if (!loaded.contains(path)) loaded[path] = load_fpg(relative_name(path));
        const int lib_file = loaded[path];
        const Library* lib = graphics().library(lib_file);
        const std::vector<int> codes = lib ? lib->codes() : std::vector<int>{};

        constexpr int kCols = 8, kRows = 5, kCell = 100;
        const int pages = std::max(1, (static_cast<int>(codes.size()) + kCols * kRows - 1) / (kCols * kRows));
        page = std::min(page, pages - 1);
        write(0, 8, 24, 0,
              relative_name(path) + "  (file " + itoa(lib_file) + ", " + itoa(static_cast<int>(codes.size())) +
                  " graficos)  pagina " + itoa(page + 1) + "/" + itoa(pages) + "   Izq/Der: archivo  Arr/Abj: pagina");

        for (int i = 0; i < kCols * kRows; ++i) {
            const size_t idx = static_cast<size_t>(page) * kCols * kRows + i;
            if (idx >= codes.size()) break;
            const int code = codes[idx];
            const Map* m = graphics().get(lib_file, code);
            const int cx = 50 + (i % kCols) * kCell, cy = 90 + (i / kCols) * kCell;
            const int biggest = std::max(m->width(), m->height());
            const int sz = biggest > 80 ? 80 * 100 / biggest : 100;
            const Point c = m->center();
            // Centre the thumbnail on its cell regardless of the control point.
            const int ox = (c.x - m->width() / 2) * sz / 100, oy = (c.y - m->height() / 2) * sz / 100;
            spawn<Thumb>(lib_file, code, cx + ox, cy + oy, sz);
            write(0, cx, cy + 44, 1, itoa(code) + " " + itoa(m->width()) + "x" + itoa(m->height()));
        }
    }

    void show_fonts(const std::vector<fs::path>& fnts, const std::vector<int>& ids, int cp850) {
        write(0, 8, 24, 0, std::string("C: cambiar charset (actual: ") + (cp850 ? "CP850" : "ISO-8859-1") + ")");
        int line_y = 50;
        for (size_t i = 0; i < ids.size(); ++i) {
            Font* f = fonts().get(ids[i]);
            if (!f) continue;
            f->set_charset(cp850 ? Charset::Cp850 : Charset::Iso8859_1);
            write(0, 8, line_y, 0, relative_name(fnts[i]));
            write(ids[i], 8, line_y + 12, 0, "PiX Pang 2.0 - 0123456789");
            write(ids[i], 8, line_y + 12 + text_height(ids[i], "Ag") + 4, 0, "¡Él pingüino ñandú! ¿Qué? çàèòü l·l");
            line_y += 30 + 2 * text_height(ids[i], "Ag");
        }
    }
};

void boot() {
    locate_data_dir("fpg/pixpang.fpg");
    load_fpg("fpg/pixpang.fpg");  // file 0, like the game
    spawn<Viewer>();
}

}  // namespace

int main(int argc, char** args) {
    RunOptions opts;
    opts.title = "fxview";
    return run(argc, args, opts, boot);
}
