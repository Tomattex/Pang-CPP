// Online play: the online screens, the pictures they use and their words (see
// online.hpp). Port addition.
#include "game/online.hpp"

#include <algorithm>
#include <memory>
#include <vector>

#include "engine/net.hpp"
#include "game/game.hpp"

namespace {

// --- Words -----------------------------------------------------------------------------------

enum class W { Waiting, JoinTitle, AskAddress, JoinKeys, BackKey, Count };
constexpr int kNetWords = static_cast<int>(fx::net::Text::Desync) + 1;
constexpr int kMenuWords = static_cast<int>(W::Count);

struct Language {
    const char* name;              // lng file name
    const char* net[kNetWords];    // in fx::net::Text order
    const char* menu[kMenuWords];  // in W order
};

// One entry per lng/*.lng file of the game.
const Language kLanguages[] = {
    {"espanol",
     {"Tu IP: %s", "Código de sala: %s", "Conectando con el servidor de salas...",
      "El jugador 2 se está conectando...", "El jugador 2 se está uniendo... %s", "Conectando con %s...",
      "Uniéndose a la partida... %s", "El puerto %s está ocupado", "No se pudo conectar (%s)",
      "El otro jugador tiene otra versión del juego", "El otro jugador tiene otros archivos del juego",
      "Esa sala no existe", "No se pudo usar el servidor de salas",
      "Para usar un código falta el servidor en online.cfg", "Se cortó la conexión con el otro jugador",
      "Las partidas dejaron de coincidir: conexión cortada"},
     {"Esperando al jugador 2...", "Unirse a una partida", "IP del otro jugador:", "Intro - Unirse     Esc - Volver",
      "Esc - Volver"}},
    {"english",
     {"Your IP: %s", "Room code: %s", "Connecting to the room server...", "Player 2 is connecting...",
      "Player 2 is joining... %s", "Connecting to %s...", "Joining the game... %s", "Port %s is in use",
      "Could not connect (%s)", "The other player has another version of the game",
      "The other player has different game files", "That room does not exist", "Could not use the room server",
      "A code needs the server in online.cfg", "The connection with the other player was lost",
      "The two games stopped matching: disconnected"},
     {"Waiting for player 2...", "Join a game", "The other player's IP:", "Enter - Join     Esc - Back",
      "Esc - Back"}},
    {"catala",
     {"La teva IP: %s", "Codi de la sala: %s", "Connectant amb el servidor de sales...",
      "El jugador 2 s'està connectant...", "El jugador 2 s'està unint... %s", "Connectant amb %s...",
      "Unint-se a la partida... %s", "El port %s està ocupat", "No s'ha pogut connectar (%s)",
      "L'altre jugador té una altra versió del joc", "L'altre jugador té altres fitxers del joc",
      "Aquesta sala no existeix", "No s'ha pogut fer servir el servidor de sales",
      "Per fer servir un codi cal el servidor a online.cfg", "S'ha perdut la connexió amb l'altre jugador",
      "Les partides han deixat de coincidir: desconnectat"},
     {"Esperant el jugador 2...", "Unir-se a una partida", "IP de l'altre jugador:", "Intro - Unir-se     Esc - Tornar",
      "Esc - Tornar"}},
    {"galego",
     {"A túa IP: %s", "Código da sala: %s", "Conectando co servidor de salas...", "O xogador 2 estase conectando...",
      "O xogador 2 estase unindo... %s", "Conectando con %s...", "Uníndose á partida... %s",
      "O porto %s está ocupado", "Non se puido conectar (%s)", "O outro xogador ten outra versión do xogo",
      "O outro xogador ten outros ficheiros do xogo", "Esa sala non existe", "Non se puido usar o servidor de salas",
      "Para usar un código falta o servidor en online.cfg", "Perdeuse a conexión co outro xogador",
      "As partidas deixaron de coincidir: desconectado"},
     {"Agardando polo xogador 2...", "Unirse a unha partida", "IP do outro xogador:", "Intro - Unirse     Esc - Volver",
      "Esc - Volver"}},
    {"portuguese",
     {"O seu IP: %s", "Código da sala: %s", "Conectando com o servidor de salas...", "O jogador 2 está conectando...",
      "O jogador 2 está entrando... %s", "Conectando com %s...", "Entrando na partida... %s",
      "A porta %s está ocupada", "Não foi possível conectar (%s)", "O outro jogador tem outra versão do jogo",
      "O outro jogador tem outros arquivos do jogo", "Essa sala não existe",
      "Não foi possível usar o servidor de salas", "Para usar um código falta o servidor em online.cfg",
      "A conexão com o outro jogador caiu", "As partidas deixaram de coincidir: desconectado"},
     {"Esperando o jogador 2...", "Entrar numa partida", "IP do outro jogador:", "Enter - Entrar     Esc - Voltar",
      "Esc - Voltar"}},
    {"italiano",
     {"Il tuo IP: %s", "Codice della stanza: %s", "Connessione al server delle stanze...",
      "Il giocatore 2 si sta connettendo...", "Il giocatore 2 sta entrando... %s", "Connessione a %s...",
      "Ingresso nella partita... %s", "La porta %s è occupata", "Impossibile connettersi (%s)",
      "L'altro giocatore ha un'altra versione del gioco", "L'altro giocatore ha altri file del gioco",
      "Questa stanza non esiste", "Impossibile usare il server delle stanze",
      "Per usare un codice serve il server in online.cfg", "Connessione con l'altro giocatore persa",
      "Le partite non coincidono più: disconnesso"},
     {"In attesa del giocatore 2...", "Entra in una partita", "IP dell'altro giocatore:",
      "Invio - Entra     Esc - Indietro", "Esc - Indietro"}},
    {"france",
     {"Ton IP : %s", "Code du salon : %s", "Connexion au serveur de salons...", "Le joueur 2 se connecte...",
      "Le joueur 2 rejoint la partie... %s", "Connexion à %s...", "Connexion à la partie... %s",
      "Le port %s est occupé", "Connexion impossible (%s)", "L'autre joueur a une autre version du jeu",
      "L'autre joueur a d'autres fichiers du jeu", "Ce salon n'existe pas", "Impossible d'utiliser le serveur de salons",
      "Un code demande le serveur dans online.cfg", "Connexion perdue avec l'autre joueur",
      "Les parties ne correspondent plus : déconnecté"},
     {"En attente du joueur 2...", "Rejoindre une partie", "IP de l'autre joueur :",
      "Entrée - Rejoindre     Esc - Retour", "Esc - Retour"}},
};

const Language& language(const std::string& name) {
    for (const Language& l : kLanguages)
        if (name == l.name) return l;
    return kLanguages[1];  // english
}

// The language the game is shown in (lng file name).
std::string current_language() {
    if (const std::string& own = fx::net::own_language(); !own.empty()) return own;
    if (ops.op_lang >= 0 && ops.op_lang < 31 && !fichero_lng[ops.op_lang].empty()) return fichero_lng[ops.op_lang];
    return "english";
}

std::string word(W w) { return language(current_language()).menu[static_cast<int>(w)]; }

std::string net_text(fx::net::Text id, const std::string& lang) {
    return language(lang.empty() ? current_language() : lang).net[static_cast<int>(id)];
}

// --- Saved addresses (online.cfg, next to opciones.dat) ----------------------------------------
// ip=      the last address typed to join
// servidor= a relay server (address[:port]) for room codes; empty: direct only

struct Config {
    std::string ip, server;
};

constexpr const char* kConfigFile = "./online.cfg";

Config read_config() {
    Config c;
    const auto data = fx::read_file(fx::resolve(kConfigFile));
    if (!data) return c;
    const std::string text(data->begin(), data->end());
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(pos, end - pos);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.starts_with("ip=")) c.ip = line.substr(3);
        if (line.starts_with("servidor=")) c.server = line.substr(9);
        pos = end + 1;
    }
    return c;
}

void write_config(const Config& c) {
    const std::string text = "ip=" + c.ip + "\nservidor=" + c.server + "\n";
    fx::write_file(fx::resolve(kConfigFile), text.data(), text.size());
}

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

// --- Pictures ----------------------------------------------------------------------------------

// Copies `src` scaled by `scale` (nearest pixel) with its top-left corner at (x, y).
void paste(fx::Map& dst, const fx::Map& src, int x, int y, float scale, bool mirror) {
    const int w = static_cast<int>(src.width() * scale + 0.5f), h = static_cast<int>(src.height() * scale + 0.5f);
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            int sx = static_cast<int>(i / scale), sy = static_cast<int>(j / scale);
            sx = std::min(sx, src.width() - 1), sy = std::min(sy, src.height() - 1);
            if (mirror) sx = src.width() - 1 - sx;
            const uint32_t p = src.pixel(sx, sy);
            if ((p >> 24) && x + i >= 0 && x + i < dst.width() && y + j >= 0 && y + j < dst.height())
                dst.set_pixel(x + i, y + j, p);
        }
}

// The main menu's "Online" button: the exit button's frame (108) with the
// helper's computer (453) and the pointer's arrows (517) inside.
int online_button() {
    constexpr int kCode = 455;  // free in pixpang.fpg
    fx::Library* lib = fx::graphics().library(0);
    if (!lib) return 108;
    if (lib->get(kCode)) return kCode;
    const fx::Map* frame = lib->get(108);
    const fx::Map* computer = lib->get(453);
    const fx::Map* arrow = lib->get(517);
    if (!frame || !computer || !arrow) return 108;
    const int w = frame->width(), h = frame->height();
    auto button = std::make_unique<fx::Map>(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            // The door goes: the frame's shading across, taken from above it.
            const bool inside = x >= 5 && x < w - 5 && y >= 6 && y < h - 6;
            button->set_pixel(x, y, frame->pixel(x, inside ? 5 : y));
        }
    const int pc = static_cast<int>(computer->width() * 0.7f + 0.5f);
    paste(*button, *computer, w / 2 - pc / 2 - 3, h / 2 - pc / 2, 0.7f, false);
    const int ar = static_cast<int>(arrow->width() * 0.38f + 0.5f);
    paste(*button, *arrow, w - ar - 7, 25, 0.38f, false);  // one arrow each way
    paste(*button, *arrow, w - ar - 12, 33, 0.38f, true);
    button->mark_dirty();
    lib->put(kCode, std::move(button));
    return kCode;
}

// The main menu's other buttons check `elegido` against their own number.
constexpr int kOnlineButton = 50;

}  // namespace

// --- Shared with the translated code -----------------------------------------------------------

int online_graph() {
    constexpr int kCode = 454;  // free in pixpang.fpg, after the other controls (450-453)
    fx::Library* lib = fx::graphics().library(0);
    if (!lib) return 453;
    if (lib->get(kCode)) return kCode;
    const fx::Map* computer = lib->get(453);
    const fx::Map* arrow = lib->get(517);
    if (!computer || !arrow) return 453;
    auto icon = std::make_unique<fx::Map>(48, 47);
    paste(*icon, *computer, 0, 0, 0.75f, false);
    paste(*icon, *arrow, 29, 18, 0.45f, false);  // one arrow each way
    paste(*icon, *arrow, 23, 28, 0.45f, true);
    icon->mark_dirty();
    lib->put(kCode, std::move(icon));
    return kCode;
}

bool key_p2(int code) {
    if (!p2_online || !fx::net::active()) return false;
    fx::input::SecondPlayer remote;
    return key(code);
}

void setup_online() {
    fx::net::Look look;
    look.font = "./fnt/textos.fnt";
    look.palette_font = "./fnt/creditos.fnt";  // the first font Main loads gives the palette
    look.background = "./cosas/pixpang2.png";
    look.text = net_text;
    fx::net::set_look(std::move(look));
}

// --- The screens -------------------------------------------------------------------------------

fx::Task Int3online::run() {
    co_await frame(retraso);
    let_me_alone();
    delete_text(all_text);
    mouse.graph = 0;
    set_text_color(color_texto[0]);
    write(fnt1, 400, 130, 4, "Online");
    write(fnt1, 400, 220, 4, word(W::Waiting));
    write(fnt1, 400, 520, 4, word(W::BackKey));
    // The addresses and how it goes are drawn by the engine (net.cpp): a
    // joining machine replays this screen, so it only acts on active(), which
    // turns true on the same frame on both machines.
    fx::net::host(fx::net::kDefaultPort, read_config().server);
    for (;;) {
        if (fx::net::active()) {
            delete_text(all_text);
            empieza_partida(*this);
            co_return;
        }
        if (key(_esc)) {
            while (key(_esc)) co_await frame();
            fx::net::cancel();
            let_me_alone();
            delete_text(all_text);
            spawn<Titulo>();
            co_return;
        }
        co_await frame();
    }
}

fx::Task Int3_cuadroonline::run() {  // like Int3_cuadrosalir, on the other side
    x = 58;
    y = 93;
    graph = online_button();
    size_y = 100;
    size_x = 0;
    alpha = 150;
    z = -1;
    if (odd(ops.op_sombras)) {
        for (size_x = 0; size_x <= 100; size_x += 3) {
            co_await frame();
        }
    } else {
        size_x = 100;
    }
    while (elegido == 0) {
        if (collision<Ratonera>()) {
            if (eligiendo != kOnlineButton) {
                texto_menu = "Online";
                spawn<Suena>(s9);
            }
            eligiendo = kOnlineButton;
            alpha = 255;
            size_x = 110;
            size_y = 110;
        }
        if (!collision<Ratonera>() && alpha > 200) {
            if (odd(ops.op_sombras)) {
                alpha -= 2;
            } else {
                alpha = 255;
                size_x = 100;
                size_y = 100;
            }
            if (size_x > 100) size_x--;
            if (size_y > 100) size_y--;
        }
        co_await frame();
    }
    if (odd(ops.op_sombras)) {
        for (alpha = 255; alpha >= 0; alpha -= 5) {
            co_await frame();
        }
    }
    if (elegido != kOnlineButton) co_return;
    spawn<Int3unirse>();
}

fx::Task Int3unirse::run() {
    Config config = read_config();
    int entry_text = 0;

    co_await frame(retraso);
    let_me_alone();
    delete_text(all_text);
    mouse.graph = 0;
    set_text_color(color_texto[0]);
    write(fnt1, 400, 130, 4, "Online");
    write(fnt1, 400, 200, 4, word(W::JoinTitle));
    write(fnt1, 400, 240, 4, word(W::AskAddress));
    write(fnt1, 400, 520, 4, word(W::JoinKeys));
    entry = config.ip;
    while (key(_enter)) co_await frame();
    for (;;) {
        // Typing, like the game's own input() process. How the connection goes
        // is drawn below by the engine; once connected, this machine starts
        // the game over in place and this screen is gone.
        if (entry_text) delete_text(entry_text);
        entry_text = write(fnt1, 400, 275, 4, entry + prompt);
        if (scan_code == _backspace) entry = substr(entry, 0, -2);
        scan_code = 0;
        if (ascii >= 32 && ascii < 127 && entry.size() < 40) {
            entry += chr(ascii);
            ascii = 0;
        }
        if (key(_esc)) {
            while (key(_esc)) co_await frame();
            fx::net::cancel();
            let_me_alone();
            delete_text(all_text);
            spawn<Titulo>();
            co_return;
        }
        if (key(_enter)) {
            while (key(_enter)) co_await frame();
            const std::string typed = trim(entry);
            if (!typed.empty()) {
                config.ip = typed;
                write_config(config);
                fx::net::Me me;
                me.language = current_language();
                me.control = ops.p1_control == 2 ? 2 : 0;
                me.window = !full_screen;
                fx::net::join(typed, config.server, me);
            }
        }
        co_await frame();
    }
}
