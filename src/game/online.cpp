// Online play: the connection menu, the "online" control picture and the
// words of the connection screen (see online.hpp). Port addition.
#include "game/online.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <memory>
#include <vector>

#include "engine/net.hpp"
#include "game/game.hpp"

namespace {

// --- Words -----------------------------------------------------------------------------------

enum class W {
    Host, JoinIp, HostRelay, JoinRoom, Server,
    HelpHost, HelpJoinIp, HelpHostRelay, HelpJoinRoom, HelpServer,
    NeedServer, CantStart,
    Count
};
constexpr int kLobbyWords = static_cast<int>(fx::net::Text::Desync) + 1;
constexpr int kMenuWords = static_cast<int>(W::Count);

struct Language {
    const char* name;  // lng file name
    const char* lobby[kLobbyWords];  // in fx::net::Text order
    const char* menu[kMenuWords];    // in W order
};

// One entry per lng/*.lng file of the game.
const Language kLanguages[] = {
    {"espanol",
     {"Esperando al otro jugador (puerto %s)", "Tu IP: %s", "Conectando con %s...", "Código de la sala: %s",
      "Pásale este código al otro jugador", "Preparando la partida...", "Esc - Cancelar",
      "No se pudo conectar (%s)", "El otro jugador tiene otra versión del juego",
      "El otro jugador tiene otros archivos del juego", "Esa sala no existe", "No se pudo usar el servidor",
      "Se cortó la conexión con el otro jugador", "Intro - Seguir",
      "Las partidas dejaron de coincidir: conexión cortada"},
     {"Crear partida", "Unirse por IP", "Crear sala en servidor", "Unirse a una sala", "Servidor",
      "El otro jugador se une con tu IP", "Escribe la IP de quien creó la partida",
      "Sin abrir puertos: el servidor te da un código", "Escribe el código que te han pasado",
      "Dirección del servidor de salas", "Primero escribe la dirección del servidor",
      "No se pudo reiniciar el juego"}},
    {"english",
     {"Waiting for the other player (port %s)", "Your IP: %s", "Connecting to %s...", "Room code: %s",
      "Give this code to the other player", "Getting the game ready...", "Esc - Cancel",
      "Could not connect (%s)", "The other player has another version of the game",
      "The other player has different game files", "That room does not exist", "Could not use the server",
      "The connection with the other player was lost", "Enter - Continue",
      "The two games stopped matching: disconnected"},
     {"Host a game", "Join by IP", "Open a room on a server", "Join a room", "Server",
      "The other player joins with your IP", "Type the IP of the player hosting the game",
      "No ports to open: the server gives you a code", "Type the code you were given",
      "Address of the room server", "Type the server's address first", "Could not restart the game"}},
    {"catala",
     {"Esperant l'altre jugador (port %s)", "La teva IP: %s", "Connectant amb %s...", "Codi de la sala: %s",
      "Passa aquest codi a l'altre jugador", "Preparant la partida...", "Esc - Cancel·lar",
      "No s'ha pogut connectar (%s)", "L'altre jugador té una altra versió del joc",
      "L'altre jugador té altres fitxers del joc", "Aquesta sala no existeix",
      "No s'ha pogut fer servir el servidor", "S'ha perdut la connexió amb l'altre jugador",
      "Intro - Continuar", "Les partides han deixat de coincidir: desconnectat"},
     {"Crear partida", "Unir-se per IP", "Crear sala al servidor", "Unir-se a una sala", "Servidor",
      "L'altre jugador s'uneix amb la teva IP", "Escriu la IP de qui ha creat la partida",
      "Sense obrir ports: el servidor et dóna un codi", "Escriu el codi que t'han passat",
      "Adreça del servidor de sales", "Primer escriu l'adreça del servidor", "No s'ha pogut reiniciar el joc"}},
    {"galego",
     {"Agardando polo outro xogador (porto %s)", "A túa IP: %s", "Conectando con %s...", "Código da sala: %s",
      "Pásalle este código ao outro xogador", "Preparando a partida...", "Esc - Cancelar",
      "Non se puido conectar (%s)", "O outro xogador ten outra versión do xogo",
      "O outro xogador ten outros ficheiros do xogo", "Esa sala non existe", "Non se puido usar o servidor",
      "Perdeuse a conexión co outro xogador", "Intro - Seguir",
      "As partidas deixaron de coincidir: desconectado"},
     {"Crear partida", "Unirse por IP", "Crear sala no servidor", "Unirse a unha sala", "Servidor",
      "O outro xogador únese coa túa IP", "Escribe a IP de quen creou a partida",
      "Sen abrir portos: o servidor dáche un código", "Escribe o código que che pasaron",
      "Enderezo do servidor de salas", "Primeiro escribe o enderezo do servidor",
      "Non se puido reiniciar o xogo"}},
    {"portuguese",
     {"Esperando o outro jogador (porta %s)", "O seu IP: %s", "Conectando com %s...", "Código da sala: %s",
      "Passe este código ao outro jogador", "Preparando a partida...", "Esc - Cancelar",
      "Não foi possível conectar (%s)", "O outro jogador tem outra versão do jogo",
      "O outro jogador tem outros arquivos do jogo", "Essa sala não existe",
      "Não foi possível usar o servidor", "A conexão com o outro jogador caiu", "Enter - Continuar",
      "As partidas deixaram de coincidir: desconectado"},
     {"Criar partida", "Entrar por IP", "Criar sala no servidor", "Entrar numa sala", "Servidor",
      "O outro jogador entra com o seu IP", "Escreva o IP de quem criou a partida",
      "Sem abrir portas: o servidor dá um código", "Escreva o código que recebeu",
      "Endereço do servidor de salas", "Primeiro escreva o endereço do servidor",
      "Não foi possível reiniciar o jogo"}},
    {"italiano",
     {"In attesa dell'altro giocatore (porta %s)", "Il tuo IP: %s", "Connessione a %s...",
      "Codice della stanza: %s", "Passa questo codice all'altro giocatore", "Preparazione della partita...",
      "Esc - Annulla", "Impossibile connettersi (%s)", "L'altro giocatore ha un'altra versione del gioco",
      "L'altro giocatore ha altri file del gioco", "Questa stanza non esiste", "Impossibile usare il server",
      "Connessione con l'altro giocatore persa", "Invio - Continua",
      "Le partite non coincidono più: disconnesso"},
     {"Crea partita", "Unisciti per IP", "Crea stanza sul server", "Entra in una stanza", "Server",
      "L'altro giocatore si unisce con il tuo IP", "Scrivi l'IP di chi ha creato la partita",
      "Senza aprire porte: il server ti dà un codice", "Scrivi il codice che ti hanno dato",
      "Indirizzo del server delle stanze", "Prima scrivi l'indirizzo del server",
      "Impossibile riavviare il gioco"}},
    {"france",
     {"En attente de l'autre joueur (port %s)", "Ton IP : %s", "Connexion à %s...", "Code du salon : %s",
      "Donne ce code à l'autre joueur", "Préparation de la partie...", "Esc - Annuler",
      "Connexion impossible (%s)", "L'autre joueur a une autre version du jeu",
      "L'autre joueur a d'autres fichiers du jeu", "Ce salon n'existe pas", "Impossible d'utiliser le serveur",
      "Connexion perdue avec l'autre joueur", "Entrée - Continuer",
      "Les parties ne correspondent plus : déconnecté"},
     {"Créer une partie", "Rejoindre par IP", "Créer un salon sur le serveur", "Rejoindre un salon", "Serveur",
      "L'autre joueur se connecte avec ton IP", "Écris l'IP de celui qui a créé la partie",
      "Sans ouvrir de ports : le serveur te donne un code", "Écris le code qu'on t'a donné",
      "Adresse du serveur de salons", "Écris d'abord l'adresse du serveur", "Impossible de relancer le jeu"}},
};

const Language& language(const std::string& name) {
    for (const Language& l : kLanguages)
        if (name == l.name) return l;
    return kLanguages[1];  // english
}

// The language the game is shown in (lng file name).
std::string current_language() {
    if (ops.op_lang >= 0 && ops.op_lang < 31 && !fichero_lng[ops.op_lang].empty()) return fichero_lng[ops.op_lang];
    return "english";
}

std::string word(W w) { return language(current_language()).menu[static_cast<int>(w)]; }

std::string lobby_text(fx::net::Text id, const std::string& lang) {
    return language(lang).lobby[static_cast<int>(id)];
}

// --- Saved addresses (online.cfg, next to opciones.dat) ----------------------------------------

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

std::string upper(std::string s) {
    for (char& ch : s) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    return s;
}

// Restarts the game into the session `spec` (see net.hpp). False if it could not.
bool start_session(const std::string& spec) {
    if (odd(op_guardar)) {
        if (odd(pixpangcd)) save("c:/PiXPang/opciones.dat", ops);
        else save("./opciones.dat", ops);
    }
    const std::vector<std::string> args{"--net",         spec,
                                        "--net-lang",    current_language(),
                                        "--net-control", ops.p1_control == 2 ? "2" : "0",
                                        "--net-window",  full_screen ? "0" : "1"};
    return fx::net::relaunch(args);
}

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
    look.text = lobby_text;
    fx::net::set_look(std::move(look));
}

// --- The connection menu -----------------------------------------------------------------------

fx::Task Int3online::run() {
    enum Row { kHost = 1, kJoinIp, kHostRelay, kJoinRoom, kServer, kBack };
    Config config = read_config();
    std::string room;
    int row = kHost;
    int editing = 0;  // row whose value is being typed
    int then = 0;     // what to do once the server address is typed
    std::string message;
    int value_text[kBack + 1] = {};
    int help_text = 0;

    co_await frame(retraso);
    let_me_alone();
    delete_text(all_text);
    mouse.graph = 0;
    set_text_color(color_texto[0]);
    write(fnt1, 400, 130, 4, "Online");
    write(fnt1, 50, 200, 0, word(W::Host));
    write(fnt1, 50, 240, 0, word(W::JoinIp));
    write(fnt1, 50, 280, 0, word(W::HostRelay));
    write(fnt1, 50, 320, 0, word(W::JoinRoom));
    write(fnt1, 50, 360, 0, word(W::Server));
    write(fnt1, 50, 400, 0, textos[56]);  // volver
    graph = 702;
    x = 25;
    for (size = 0; size <= 100; size += 5) {
        y = 180 + 40 * row;
        co_await frame();
    }
    for (;;) {
        // Values and the line that explains the chosen row.
        for (int r : {kJoinIp, kJoinRoom, kServer}) {
            if (value_text[r]) delete_text(value_text[r]);
            std::string v = r == kJoinIp ? config.ip : r == kJoinRoom ? room : config.server;
            if (editing == r) v = entry + prompt;
            value_text[r] = v.empty() ? 0 : write(fnt1, 430, 160 + 40 * r, 0, v);
        }
        if (help_text) delete_text(help_text);
        static constexpr W kHelp[] = {W::HelpHost, W::HelpJoinIp, W::HelpHostRelay, W::HelpJoinRoom, W::HelpServer};
        const std::string help = !message.empty() ? message : row < kBack ? word(kHelp[row - 1]) : std::string();
        help_text = help.empty() ? 0 : write(fnt1, 400, 520, 4, help);
        y = 180 + 40 * row;

        if (editing) {
            // Typing, like the game's own input() process.
            if (scan_code == _backspace) entry = substr(entry, 0, -2);
            scan_code = 0;
            if (ascii >= 32 && ascii < 127 && entry.size() < 40) {
                entry += chr(ascii);
                ascii = 0;
            }
            if (key(_esc)) {
                while (key(_esc)) co_await frame();
                editing = 0;
                then = 0;
                message.clear();
            } else if (key(_enter)) {
                while (key(_enter)) co_await frame();
                const std::string typed = trim(entry);
                const int done = editing;
                editing = 0;
                message.clear();
                std::string spec;
                if (done == kJoinIp) {
                    config.ip = typed;
                    write_config(config);
                    if (!typed.empty()) spec = "join:" + typed;
                } else if (done == kJoinRoom) {
                    room = upper(typed);
                    if (!room.empty()) spec = "relay-join:" + config.server + ":" + room;
                } else if (done == kServer) {
                    config.server = typed;
                    write_config(config);
                    if (!typed.empty() && then == kHostRelay) spec = "relay-host:" + config.server;
                    if (!typed.empty() && then == kJoinRoom) {
                        row = editing = kJoinRoom;
                        entry.clear();
                    }
                    then = 0;
                }
                if (!spec.empty()) {
                    if (start_session(spec)) {
                        fx::exit(0, 0);
                        co_return;
                    }
                    message = word(W::CantStart);
                }
            }
            co_await frame();
            continue;
        }

        if (key(_up) && row > kHost) {
            while (key(_up)) co_await frame();
            row--;
            message.clear();
        }
        if (key(_down) && row < kBack) {
            while (key(_down)) co_await frame();
            row++;
            message.clear();
        }
        if (key(_esc) || (row == kBack && key(_enter))) {
            while (key(_esc) || key(_enter)) co_await frame();
            let_me_alone();
            delete_text(all_text);
            spawn<Titulo>();
            co_return;
        }
        if (key(_enter)) {
            while (key(_enter)) co_await frame();
            message.clear();
            if (row == kHost) {
                if (start_session("host")) {
                    fx::exit(0, 0);
                    co_return;
                }
                message = word(W::CantStart);
            } else if (row == kHostRelay || row == kJoinRoom) {
                if (config.server.empty()) {
                    // Rooms live on a server: ask for its address first.
                    message = word(W::NeedServer);
                    then = row;
                    row = editing = kServer;
                    entry.clear();
                } else if (row == kHostRelay) {
                    if (start_session("relay-host:" + config.server)) {
                        fx::exit(0, 0);
                        co_return;
                    }
                    message = word(W::CantStart);
                } else {
                    editing = kJoinRoom;
                    entry.clear();
                }
            } else {
                editing = row;
                entry = row == kJoinIp ? config.ip : config.server;
            }
        }
        co_await frame();
    }
}
