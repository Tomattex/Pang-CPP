// Online play: the online screens, the pictures they use and their words (see
// online.hpp). Port addition.
#include "game/online.hpp"

#include <algorithm>
#include <memory>
#include <vector>

#include "engine/net.hpp"
#include "engine/overlay.hpp"
#include "engine/ranking.hpp"
#include "engine/replay.hpp"
#include "game/game.hpp"

#ifndef PIXPANG_DEFAULT_SERVER
#define PIXPANG_DEFAULT_SERVER ""
#endif

namespace {

// --- Words -----------------------------------------------------------------------------------

enum class W {
    Waiting, BackKey, Nick, Games, Searching, NoGames, ServerDown, JoinIp, ChooseKeys,
    TabReplays, NoReplays, ReplayKeys, DeleteAgain, TabRanking, LoadingRanking, NoScores, Watch, Count
};
constexpr int kNetWords = static_cast<int>(fx::net::Text::Desync) + 1;
constexpr int kReplayWords = static_cast<int>(fx::replay::Text::LiveEnded) + 1;
constexpr int kRankingWords = static_cast<int>(fx::ranking::Text::DownloadFailed) + 1;
constexpr int kMenuWords = static_cast<int>(W::Count);

struct Language {
    const char* name;                  // lng file name
    const char* net[kNetWords];        // in fx::net::Text order
    const char* replay[kReplayWords];  // in fx::replay::Text order
    const char* menu[kMenuWords];      // in W order
    const char* ranking[kRankingWords];  // in fx::ranking::Text order
};

// One entry per lng/*.lng file of the game.
const Language kLanguages[] = {
    {"espanol",
     {"Tu IP: %s", "En la lista como %s (código %s)", "Conectando con el servidor de partidas...",
      "El jugador 2 se está conectando...", "%s se está uniendo... %s", "Conectando con %s...",
      "Entrando en la partida de %s... %s", "El puerto %s está ocupado", "No se pudo conectar (%s)",
      "El otro jugador tiene otra versión del juego", "El otro jugador tiene otros archivos del juego",
      "Esa partida ya no está abierta", "No se pudo usar el servidor de partidas",
      "Para usar un código falta el servidor en online.cfg", "Se cortó la conexión con el otro jugador",
      "Las partidas dejaron de coincidir: conexión cortada"},
     {"¿Guardar la repetición?",
      "(S) Sí     (N) No",
      "Repetición guardada",
      "No se pudo guardar la repetición",
      "Cargando la repetición... %s",
      "Repetición  -  Esc: salir  -  Derecha: más rápido",
      "La repetición dejó de coincidir con esta versión del juego",
      "No se pudo abrir la repetición",
      "En vivo  -  Esc: salir", "Entrando a mirar la partida... %s", "La partida que mirabas terminó"},
     {"Esperando al jugador 2...", "Esc - Volver", "Apodo: ", "Partidas", "Buscando partidas...",
      "No hay partidas abiertas", "No se pudo conectar con el servidor de partidas", "Unirse por IP: ",
      "Intro - Elegir     Esc - Volver",
      "Repeticiones", "No hay repeticiones guardadas", "Intro - Ver    Supr - Borrar    Esc - Volver", "Supr otra vez para borrarla", "Ranking", "Cargando el ranking...", "Todavía no hay puntajes", "mirar"},
     {"¡Entraste al ranking online! Puesto %s", "Descargando la repetición...", "No se pudo descargar la repetición"}},
    {"english",
     {"Your IP: %s", "Listed as %s (code %s)", "Connecting to the game server...", "Player 2 is connecting...",
      "%s is joining... %s", "Connecting to %s...", "Joining %s's game... %s", "Port %s is in use",
      "Could not connect (%s)", "The other player has another version of the game",
      "The other player has different game files", "That game is no longer open", "Could not use the game server",
      "A code needs the server in online.cfg", "The connection with the other player was lost",
      "The two games stopped matching: disconnected"},
     {"Keep the replay?",
      "(Y) Yes     (N) No",
      "Replay saved",
      "Could not save the replay",
      "Loading the replay... %s",
      "Replay  -  Esc: leave  -  Right: faster",
      "The replay stopped matching this version of the game",
      "Could not open the replay",
      "Live  -  Esc: leave", "Joining to watch the game... %s", "The game you were watching is over"},
     {"Waiting for player 2...", "Esc - Back", "Nickname: ", "Games", "Looking for games...", "No open games",
      "Could not reach the game server", "Join by IP: ", "Enter - Choose     Esc - Back",
      "Replays", "No replays saved", "Enter - Watch    Del - Delete    Esc - Back", "Del again to delete it", "Ranking", "Loading the ranking...", "No scores yet", "watch"},
     {"You made the online ranking! Place %s", "Downloading the replay...", "Could not download the replay"}},
    {"catala",
     {"La teva IP: %s", "A la llista com a %s (codi %s)", "Connectant amb el servidor de partides...",
      "El jugador 2 s'està connectant...", "%s s'està unint... %s", "Connectant amb %s...",
      "Entrant a la partida de %s... %s", "El port %s està ocupat", "No s'ha pogut connectar (%s)",
      "L'altre jugador té una altra versió del joc", "L'altre jugador té altres fitxers del joc",
      "Aquesta partida ja no està oberta", "No s'ha pogut fer servir el servidor de partides",
      "Per fer servir un codi cal el servidor a online.cfg", "S'ha perdut la connexió amb l'altre jugador",
      "Les partides han deixat de coincidir: desconnectat"},
     {"Desar la repetició?",
      "(S) Sí     (N) No",
      "Repetició desada",
      "No s'ha pogut desar la repetició",
      "Carregant la repetició... %s",
      "Repetició  -  Esc: sortir  -  Dreta: més ràpid",
      "La repetició ha deixat de coincidir amb aquesta versió del joc",
      "No s'ha pogut obrir la repetició",
      "En directe  -  Esc: sortir", "Entrant a mirar la partida... %s", "La partida que miraves s'ha acabat"},
     {"Esperant el jugador 2...", "Esc - Tornar", "Àlies: ", "Partides", "Buscant partides...",
      "No hi ha partides obertes", "No s'ha pogut connectar amb el servidor de partides", "Unir-se per IP: ",
      "Intro - Triar     Esc - Tornar",
      "Repeticions", "No hi ha repeticions desades", "Intro - Veure    Supr - Esborrar    Esc - Tornar", "Supr un altre cop per esborrar-la", "Rànquing", "Carregant el rànquing...", "Encara no hi ha puntuacions", "mirar"},
     {"Has entrat al rànquing en línia! Lloc %s", "Baixant la repetició...", "No s'ha pogut baixar la repetició"}},
    {"galego",
     {"A túa IP: %s", "Na lista como %s (código %s)", "Conectando co servidor de partidas...",
      "O xogador 2 estase conectando...", "%s estase unindo... %s", "Conectando con %s...",
      "Entrando na partida de %s... %s", "O porto %s está ocupado", "Non se puido conectar (%s)",
      "O outro xogador ten outra versión do xogo", "O outro xogador ten outros ficheiros do xogo",
      "Esa partida xa non está aberta", "Non se puido usar o servidor de partidas",
      "Para usar un código falta o servidor en online.cfg", "Perdeuse a conexión co outro xogador",
      "As partidas deixaron de coincidir: desconectado"},
     {"Gardar a repetición?",
      "(S) Si     (N) Non",
      "Repetición gardada",
      "Non se puido gardar a repetición",
      "Cargando a repetición... %s",
      "Repetición  -  Esc: saír  -  Dereita: máis rápido",
      "A repetición deixou de coincidir con esta versión do xogo",
      "Non se puido abrir a repetición",
      "En directo  -  Esc: saír", "Entrando a mirar a partida... %s", "A partida que mirabas rematou"},
     {"Agardando polo xogador 2...", "Esc - Volver", "Alcume: ", "Partidas", "Buscando partidas...",
      "Non hai partidas abertas", "Non se puido conectar co servidor de partidas", "Unirse por IP: ",
      "Intro - Escoller     Esc - Volver",
      "Repeticións", "Non hai repeticións gardadas", "Intro - Ver    Supr - Borrar    Esc - Volver", "Supr outra vez para borrala", "Ranking", "Cargando o ranking...", "Aínda non hai puntuacións", "mirar"},
     {"Entraches no ranking en liña! Posto %s", "Descargando a repetición...", "Non se puido descargar a repetición"}},
    {"portuguese",
     {"O seu IP: %s", "Na lista como %s (código %s)", "Conectando com o servidor de partidas...",
      "O jogador 2 está conectando...", "%s está entrando... %s", "Conectando com %s...",
      "Entrando na partida de %s... %s", "A porta %s está ocupada", "Não foi possível conectar (%s)",
      "O outro jogador tem outra versão do jogo", "O outro jogador tem outros arquivos do jogo",
      "Essa partida já não está aberta", "Não foi possível usar o servidor de partidas",
      "Para usar um código falta o servidor em online.cfg", "A conexão com o outro jogador caiu",
      "As partidas deixaram de coincidir: desconectado"},
     {"Salvar a repetição?",
      "(S) Sim     (N) Não",
      "Repetição salva",
      "Não foi possível salvar a repetição",
      "Carregando a repetição... %s",
      "Repetição  -  Esc: sair  -  Direita: mais rápido",
      "A repetição deixou de coincidir com esta versão do jogo",
      "Não foi possível abrir a repetição",
      "Ao vivo  -  Esc: sair", "Entrando para assistir a partida... %s", "A partida que você assistia terminou"},
     {"Esperando o jogador 2...", "Esc - Voltar", "Apelido: ", "Partidas", "Procurando partidas...",
      "Não há partidas abertas", "Não foi possível conectar com o servidor de partidas", "Entrar por IP: ",
      "Enter - Escolher     Esc - Voltar",
      "Repetições", "Não há repetições salvas", "Enter - Ver    Del - Apagar    Esc - Voltar", "Del de novo para apagar", "Ranking", "Carregando o ranking...", "Ainda não há pontuações", "assistir"},
     {"Você entrou no ranking online! Posição %s", "Baixando a repetição...", "Não foi possível baixar a repetição"}},
    {"italiano",
     {"Il tuo IP: %s", "In lista come %s (codice %s)", "Connessione al server delle partite...",
      "Il giocatore 2 si sta connettendo...", "%s sta entrando... %s", "Connessione a %s...",
      "Ingresso nella partita di %s... %s", "La porta %s è occupata", "Impossibile connettersi (%s)",
      "L'altro giocatore ha un'altra versione del gioco", "L'altro giocatore ha altri file del gioco",
      "Questa partita non è più aperta", "Impossibile usare il server delle partite",
      "Per usare un codice serve il server in online.cfg", "Connessione con l'altro giocatore persa",
      "Le partite non coincidono più: disconnesso"},
     {"Salvare il replay?",
      "(S) Sì     (N) No",
      "Replay salvato",
      "Impossibile salvare il replay",
      "Caricamento del replay... %s",
      "Replay  -  Esc: esci  -  Destra: più veloce",
      "Il replay non coincide più con questa versione del gioco",
      "Impossibile aprire il replay",
      "In diretta  -  Esc: esci", "Entrando a guardare la partita... %s", "La partita che guardavi è finita"},
     {"In attesa del giocatore 2...", "Esc - Indietro", "Soprannome: ", "Partite", "Ricerca partite...",
      "Nessuna partita aperta", "Impossibile raggiungere il server delle partite", "Entra per IP: ",
      "Invio - Scegli     Esc - Indietro",
      "Replay", "Nessun replay salvato", "Invio - Guarda    Canc - Elimina    Esc - Indietro", "Canc di nuovo per eliminarlo", "Classifica", "Caricamento della classifica...", "Ancora nessun punteggio", "guarda"},
     {"Sei entrato nella classifica online! Posizione %s", "Download del replay...", "Impossibile scaricare il replay"}},
    {"france",
     {"Ton IP : %s", "Dans la liste comme %s (code %s)", "Connexion au serveur de parties...",
      "Le joueur 2 se connecte...", "%s rejoint la partie... %s", "Connexion à %s...",
      "Connexion à la partie de %s... %s", "Le port %s est occupé", "Connexion impossible (%s)",
      "L'autre joueur a une autre version du jeu", "L'autre joueur a d'autres fichiers du jeu",
      "Cette partie n'est plus ouverte", "Impossible d'utiliser le serveur de parties",
      "Un code demande le serveur dans online.cfg", "Connexion perdue avec l'autre joueur",
      "Les parties ne correspondent plus : déconnecté"},
     {"Garder le replay ?",
      "(O) Oui     (N) Non",
      "Replay enregistré",
      "Impossible d'enregistrer le replay",
      "Chargement du replay... %s",
      "Replay  -  Échap : quitter  -  Droite : plus vite",
      "Le replay ne correspond plus à cette version du jeu",
      "Impossible d'ouvrir le replay",
      "En direct  -  Échap : quitter", "Connexion pour regarder la partie... %s", "La partie que tu regardais est terminée"},
     {"En attente du joueur 2...", "Esc - Retour", "Pseudo : ", "Parties", "Recherche de parties...",
      "Aucune partie ouverte", "Impossible de joindre le serveur de parties", "Rejoindre par IP : ",
      "Entrée - Choisir     Esc - Retour",
      "Replays", "Aucun replay enregistré", "Entrée - Voir    Suppr - Effacer    Esc - Retour", "Suppr encore pour l'effacer", "Classement", "Chargement du classement...", "Pas encore de scores", "regarder"},
     {"Tu es entré dans le classement en ligne ! Place %s", "Téléchargement du replay...", "Impossible de télécharger le replay"}},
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

std::string replay_text(fx::replay::Text id) { return language(current_language()).replay[static_cast<int>(id)]; }
std::string ranking_text(fx::ranking::Text id) { return language(current_language()).ranking[static_cast<int>(id)]; }

// What is being played, in the game's own words (its lng files).
std::string mode_name(int mode, int level) {
    switch (mode) {
        case 0: return textos[11];  // personalizado
        case 1: return textos[7];   // locura
        case 2: return level > 0 ? textos[8] + " - " + textos[53] + " " + itoa(level) : textos[8];  // aventura
        case 3: return textos[10];  // safari
        default: return "?";
    }
}

// --- online.cfg (next to opciones.dat) -----------------------------------------------------------
// apodo=    this player's nickname
// ip=       the last address typed to join
// servidor= the game server (address[:port]); empty: the one the game was built with

struct Config {
    std::string nick, ip, server;
};

constexpr const char* kConfigFile = "./online.cfg";
constexpr size_t kNickChars = 16;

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
        if (line.starts_with("apodo=")) c.nick = line.substr(6);
        if (line.starts_with("ip=")) c.ip = line.substr(3);
        if (line.starts_with("servidor=")) c.server = line.substr(9);
        pos = end + 1;
    }
    return c;
}

// online.cfg is this machine's own: not written while replaying a host's
// journal (the host's typing would end up in it).
void write_config(const Config& c) {
    if (fx::net::replaying()) return;
    const std::string text = "apodo=" + c.nick + "\nip=" + c.ip + "\nservidor=" + c.server + "\n";
    fx::write_file(fx::resolve(kConfigFile), text.data(), text.size());
}

std::string server_of(const Config& c) { return c.server.empty() ? std::string(PIXPANG_DEFAULT_SERVER) : c.server; }

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

// Somebody who never chose a nickname still needs one.
std::string nick_of(const Config& c) {
    return c.nick.empty() ? "PiX" + itoa(time() % 1000) : c.nick;
}

fx::net::Me me(const Config& c) {
    fx::net::Me m;
    m.nick = nick_of(c);
    m.language = current_language();
    m.control = ops.p1_control == 2 ? 2 : 0;
    m.window = !full_screen;
    return m;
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

// --- Replays ---------------------------------------------------------------------------------

// "Tomás", or "Tomás / Ana" when both played.
std::string players_of(const fx::replay::Info& r) {
    if (r.players == 3) return r.names[0] + " / " + r.names[1];
    return r.players == 2 ? r.names[1] : r.names[0];
}

std::string points_of(const fx::replay::Info& r) {
    if (r.players == 3) return itoa(r.points[0]) + " / " + itoa(r.points[1]);
    return itoa(r.players == 2 ? r.points[1] : r.points[0]);
}

// A line of the list as wide as fits (`font`, up to `width` pixels).
std::string fit(int font, std::string text, int width) {
    if (text_width(font, text) <= width) return text;
    while (!text.empty() && text_width(font, text + "...") > width) text = substr(text, 0, -2);
    return text + "...";
}

std::string ranking_line(int place, const fx::ranking::Entry& e) {
    return itoa(place) + ".  " + e.nick + "  -  " + itoa(e.points) +
           (modo_ranking == 2 && e.level > 0 ? "  -  " + textos[53] + " " + itoa(e.level) : std::string());
}

std::string replay_line(const fx::replay::Info& r) {
    return players_of(r) + "  -  " + mode_name(r.mode, r.level) + "  -  " + points_of(r);
}

// When it was played and how long it lasted.
std::string when_detail(int64_t date, int seconds) {
    const int secs = std::max(0, seconds);
    const std::string mins = itoa(secs / 60) + ":" + (secs % 60 < 10 ? "0" : "") + itoa(secs % 60);
    return ftime("%d/%m/%Y %H:%M", static_cast<int>(date)) + "   (" + mins + ")";
}

// --- The second player's view of the HUD ----------------------------------------------------
// On the guest's screen the two players' corners of the HUD (marcadores())
// swap places, so each player sees themselves on the left. Only the drawing
// changes: the game is the same one on both machines.

bool guest_view() { return fx::net::active() && !fx::net::is_host() && players == 3; }

int hud_mirror_process(const fx::Process& p) {
    if (!guest_view()) return 0;
    const fx::TypeId t = p.type();
    if (t == fx::type_of<Vidap1>() || t == fx::type_of<Vidap2>()) return 2;  // the faces still look inwards
    if (t == fx::type_of<Armap1>() || t == fx::type_of<Armap2>()) return 1;
    if (t == fx::type_of<Grafico>() && p.y == 560 && (p.x == 234 || p.x == 566)) return 1;  // the weapons' frames
    return 0;
}

// The players' names, points and lives along the bottom (the level number, in
// the middle, stays).
bool hud_mirror_text(int x, int y, int align) {
    return guest_view() && y >= 515 && (align == 0 || align == 2) && (x < 300 || x > 500);
}

}  // namespace

// --- Shared with the translated code -----------------------------------------------------------

std::string shown_language() { return current_language(); }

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

std::string online_name(int player, const std::string& otherwise) {
    if (!p2_online || !fx::net::active()) return otherwise;
    return fx::net::player_name(player);
}

void setup_online() {
    fx::overlay::Look look;
    look.font = "./fnt/textos.fnt";
    look.palette_font = "./fnt/creditos.fnt";  // the first font Main loads gives the palette
    look.background = "./cosas/pixpang2.png";
    fx::overlay::set_look(std::move(look));
    fx::net::set_words(net_text);
    fx::replay::set_words(replay_text);
    fx::ranking::set_words(ranking_text);
    fx::render::set_mirror({400, hud_mirror_process, hud_mirror_text, guest_view});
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
    Config config = read_config();
    if (config.nick.empty()) {  // keeps the nickname it is listed with from now on
        config.nick = nick_of(config);
        write_config(config);
    }
    fx::net::set_status_place(300);
    fx::net::host(fx::net::kDefaultPort, server_of(config), {nick_of(config), modo_juego, modo_juego == 2 ? mundo + 1 : 0});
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
    extra = true;  // the rest of the menu is drawn as in the original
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

// Back from watching a replay the run starts with --online=<section>.
void lee_args_online() {
    for (const std::string& a : fx::argv) {
        if (!a.starts_with("--online=")) continue;
        volver_online = 1;
        seccion_online = std::clamp(atoi(a.substr(9)), 0, kSecciones - 1);
        if (const size_t comma = a.find(','); comma != std::string::npos)
            modo_ranking = std::clamp(atoi(a.substr(comma + 1)), 1, 3);
    }
}

void partida_empieza() {
    fx::replay::Info info;
    info.mode = modo_juego;
    info.players = players;
    info.points[0] = p1_puntos;  // a saved game's, or none
    info.points[1] = p2_puntos;
    if (fx::net::active()) {
        info.names[0] = fx::net::player_name(0);
        info.names[1] = fx::net::player_name(1);
    } else {
        const Config config = read_config();
        info.names[0] = config.nick.empty() ? textos[0] : config.nick;
        info.names[1] = textos[1];
    }
    fx::replay::game_started(info);
}

// The ranking takes this machine's player (online, the host is player 1 and
// the guest player 2) when they chose a nickname and played without cheats
// (the helper is an option of the menus, not one). The server only keeps the
// modes everybody plays the same way.
void partida_termina() {
    const bool cheats = pixel_mola || cheto_diox || cheto_epilepsia || cheto_borracho || cheto_salto ||
                        cheto_viejuno || cheto_choca;
    const Config config = read_config();
    int ranked = -1;
    if (fx::net::active()) ranked = fx::net::is_host() ? 0 : 1;
    else if (!config.nick.empty()) ranked = players == 2 ? 1 : 0;
    if (cheats) ranked = -1;
    fx::replay::game_ended(p1_puntos, p2_puntos, mundo + 1, server_of(config), ranked);
}

fx::Task Int3pestana::run() {
    graph = write_in_map(fnt1, nombre, 4);
    y = 225;
    z = -1;
    while (exists(pantalla)) {
        const bool shown = seccion_online == seccion;
        alpha = shown ? 255 : 120;
        size = shown ? 100 : 80;
        co_await frame();
    }
    unload_map(0, graph);
}

// The Online screen. Its sections (left and right switch them):
//  - Partidas: the games open on the game server (to join) and the ones under
//    way (to watch), and joining by address. The game sees the list through
//    the journal (net.cpp), so this screen replays the same way on another
//    machine if this one hosts later.
//  - Ranking: the game server's best scores of a mode (Enter on the mode
//    changes it), and each one's replay.
//  - Repeticiones: the replays kept in rec/, to watch or delete.
// The nickname, on top, is the same for all.
fx::Task Int3unirse::run() {
    constexpr int kShown = 5;  // rows of a list at once
    constexpr int kNickY = 180, kTabsY = 225, kRowsY = 262, kRowStep = 34, kLastY = 440, kKeysY = 520;
    constexpr int kListWidth = 730;
    Config config = read_config();
    std::string nick = nick_of(config);
    enum { kNone, kEditNick, kEditIp };
    int seccion = std::clamp(seccion_online, 0, kSecciones - 1);
    int row = 2;  // 0 the nickname, 1 the sections, then the section's rows
    int editing = kNone;
    std::string typing;  // not the game's `entry`: this screen is not part of the game
    int frames = 0;
    int first = 0;            // the first replay shown (the list scrolls)
    bool delete_asked = false;  // Del once: the next one deletes
    std::vector<int> texts;

    co_await frame(retraso);
    let_me_alone();
    delete_text(all_text);
    mouse.graph = 0;
    set_text_color(color_texto[0]);
    write(fnt1, 400, 130, 4, "Online");
    fx::net::set_status_place(475);
    graph = 702;  // the menus' marker
    x = 25;
    spawn<Int3pestana>(160, kSeccionPartidas, word(W::Games), id());
    spawn<Int3pestana>(400, kSeccionRanking, word(W::TabRanking), id());
    spawn<Int3pestana>(640, kSeccionRepeticiones, word(W::TabReplays), id());
    while (key(_enter)) co_await frame();
    if (seccion == kSeccionRepeticiones) fx::replay::refresh_list();
    if (seccion == kSeccionRanking) fx::ranking::refresh(server_of(config), modo_ranking);
    for (;;) {
        seccion_online = seccion;  // the section names follow it, and a replay comes back to it
        if (seccion == kSeccionPartidas && frames++ % 300 == 0) fx::net::refresh_games(server_of(config));  // every 5 s
        // The ranking too: a list that did not come is asked for again.
        if (seccion == kSeccionRanking && frames++ % 300 == 0) fx::ranking::refresh(server_of(config), modo_ranking);

        // The section's rows: `head` fixed ones (the ranking's mode), then a
        // list that scrolls, then the address to join (Partidas).
        std::vector<std::string> rows;
        std::string empty, detail;
        std::vector<fx::net::Game> games;
        const std::vector<fx::replay::Info>& replays = fx::replay::list();
        const bool ranking_shown = fx::ranking::mode() == modo_ranking;  // not the last mode's still
        const std::vector<fx::ranking::Entry> no_scores;
        const std::vector<fx::ranking::Entry>& scores = ranking_shown ? fx::ranking::entries() : no_scores;
        const int head = seccion == kSeccionRanking ? 1 : 0;
        if (seccion == kSeccionPartidas) {
            // The newest games first.
            games.assign(fx::net::games().rbegin(), fx::net::games().rend());
            if (games.size() > kShown) games.resize(kShown);
            for (const fx::net::Game& game : games) {
                if (game.playing)  // a game under way, to watch
                    rows.push_back(game.nick + " vs " + game.nick2 + "  -  " + mode_name(game.mode, game.level) + "  (" +
                                   word(W::Watch) + ")");
                else
                    rows.push_back(game.nick + "  -  " + mode_name(game.mode, game.level));
            }
            if (games.empty()) {
                const fx::net::ListStatus st = fx::net::games_status();
                empty = st == fx::net::ListStatus::Failed ? word(W::ServerDown)
                        : st == fx::net::ListStatus::Ready ? word(W::NoGames)
                                                           : word(W::Searching);
            }
        } else if (seccion == kSeccionRanking) {
            for (size_t i = 0; i < scores.size(); ++i) rows.push_back(ranking_line(static_cast<int>(i) + 1, scores[i]));
            const fx::ranking::Status st = fx::ranking::status();
            if (scores.empty())
                empty = !ranking_shown || st == fx::ranking::Status::Loading ? word(W::LoadingRanking)
                        : st == fx::ranking::Status::Failed                  ? word(W::ServerDown)
                                                                             : word(W::NoScores);
        } else {
            for (const fx::replay::Info& r : replays) rows.push_back(replay_line(r));
            if (replays.empty()) empty = word(W::NoReplays);
        }
        const int count = static_cast<int>(rows.size());
        const int shown = kShown - head;  // list rows at once
        // Partidas ends with the address to join; the others with their list
        // (an empty list still has one row, its message: the cursor stays down
        // there while the list is on its way).
        const int ip_row = seccion == kSeccionPartidas ? 2 + count : -1;
        const int last_row = seccion == kSeccionPartidas ? ip_row : std::max(2, 1 + head + count);
        if (editing == kNone) row = std::clamp(row, 0, last_row);
        if (editing == kEditNick) row = 0;
        if (editing == kEditIp) row = ip_row;
        const int item = row - 2 - head;  // the row's game, score or replay, if it is one
        const bool on_item = item >= 0 && item < count;
        const bool on_mode = seccion == kSeccionRanking && row == 2;
        if (on_item) first = std::clamp(first, item - shown + 1, item);
        first = std::clamp(first, 0, std::max(0, count - shown));
        if (seccion == kSeccionRepeticiones && on_item)
            detail = delete_asked ? word(W::DeleteAgain) : when_detail(replays[item].date, replays[item].seconds);
        if (seccion == kSeccionRanking && on_item) detail = when_detail(scores[item].date, scores[item].seconds);

        for (int t : texts) delete_text(t);
        texts.clear();
        const std::string typed = typing + prompt;
        texts.push_back(write(fnt1, 50, kNickY, 3, word(W::Nick) + (editing == kEditNick ? typed : nick)));
        const int list_y = kRowsY + kRowStep * head;
        if (seccion == kSeccionRanking) texts.push_back(write(fnt1, 50, kRowsY, 3, "< " + mode_name(modo_ranking, 0) + " >"));
        for (int i = first; i < count && i < first + shown; ++i)
            texts.push_back(write(fnt1, 50, list_y + kRowStep * (i - first), 3, fit(fnt1, rows[i], kListWidth)));
        if (!empty.empty()) texts.push_back(write(fnt1, 400, list_y, 4, empty));
        if (seccion == kSeccionPartidas)
            texts.push_back(write(fnt1, 50, kLastY, 3, word(W::JoinIp) + (editing == kEditIp ? typed : config.ip)));
        if (!detail.empty()) texts.push_back(write(fnt1, 400, kLastY, 4, detail));
        texts.push_back(write(fnt1, 400, kKeysY, 4, word(seccion == kSeccionRepeticiones ? W::ReplayKeys : W::ChooseKeys)));
        y = row == 0 ? kNickY : row == 1 ? kTabsY : row == ip_row ? kLastY : on_mode ? kRowsY
          : list_y + kRowStep * (item - first);

        if (editing != kNone) {
            // Typing, like the game's own input() process.
            if (scan_code == _backspace) typing = substr(typing, 0, -2);
            scan_code = 0;
            const size_t limit = editing == kEditNick ? kNickChars : 40;
            if (ascii >= 32 && ascii != 127 && static_cast<size_t>(len(typing)) < limit) {
                typing += chr(ascii);
                ascii = 0;
            }
            if (key(_esc)) {
                while (key(_esc)) co_await frame();
                editing = kNone;
            } else if (key(_enter)) {
                while (key(_enter)) co_await frame();
                const std::string value = trim(typing);
                if (editing == kEditNick) {
                    if (!value.empty()) nick = config.nick = value;
                    write_config(config);
                } else if (!value.empty()) {
                    config.ip = value;
                    config.nick = nick;
                    write_config(config);
                    fx::net::join(value, server_of(config), me(config));
                }
                editing = kNone;
            }
            co_await frame();
            continue;
        }

        if (key(_up) && row > 0) {
            while (key(_up)) co_await frame();
            row--;
            delete_asked = false;
        }
        if (key(_down) && row < last_row) {
            while (key(_down)) co_await frame();
            row++;
            delete_asked = false;
        }
        if (key(_left) || key(_right)) {
            const int step = key(_right) ? 1 : -1;
            while (key(_left) || key(_right)) co_await frame();
            seccion = (seccion + step + kSecciones) % kSecciones;
            first = 0;
            delete_asked = false;
            if (row > 1) row = 2;
            if (seccion == kSeccionPartidas) frames = 0;  // asks for the list again
            if (seccion == kSeccionRepeticiones) fx::replay::refresh_list();
            if (seccion == kSeccionRanking) fx::ranking::refresh(server_of(config), modo_ranking);
        }
        if (key(_esc)) {
            while (key(_esc)) co_await frame();
            fx::net::cancel();
            let_me_alone();
            delete_text(all_text);
            spawn<Titulo>();
            co_return;
        }
        if (key(_del) && seccion == kSeccionRepeticiones && on_item) {
            while (key(_del)) co_await frame();
            if (delete_asked) {
                fx::replay::remove(replays[item].file);
                fx::replay::refresh_list();
            }
            delete_asked = !delete_asked;
        }
        if (key(_enter)) {
            while (key(_enter)) co_await frame();
            if (row == 0) {
                editing = kEditNick;
                typing = nick;
            } else if (row == ip_row) {
                editing = kEditIp;
                typing = config.ip;
            } else if (on_item && seccion == kSeccionPartidas) {
                // Once connected this machine starts the game over in place
                // and this screen is gone.
                const fx::net::Game& game = games[item];
                config.nick = nick;
                write_config(config);
                if (game.playing)  // watching it starts the run over, and then again to come back here
                    fx::net::spectate(game.code, server_of(config), me(config), game.nick, "--online=" + itoa(kSeccionPartidas));
                else
                    fx::net::join(game.code, server_of(config), me(config), game.nick);
            } else if (on_item && seccion == kSeccionRepeticiones) {
                // The run starts over to show it, and then again to come back here.
                fx::replay::watch(replays[item].file, "--online=" + itoa(kSeccionRepeticiones));
            } else if (on_mode) {
                modo_ranking = modo_ranking % 3 + 1;
                first = 0;
                fx::ranking::refresh(server_of(config), modo_ranking);
            } else if (on_item && seccion == kSeccionRanking) {
                // Downloaded first (the engine says so meanwhile), then like a replay of rec/.
                fx::ranking::watch(server_of(config), scores[item].id,
                                   "--online=" + itoa(kSeccionRanking) + "," + itoa(modo_ranking));
            }
        }
        co_await frame();
    }
}
