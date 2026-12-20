// Online play: the online screens, the pictures they use and their words (see
// online.hpp). Port addition.
#include "game/online.hpp"

#include <algorithm>
#include <bit>
#include <map>
#include <memory>
#include <random>
#include <vector>

#include "engine/flags.hpp"
#include "engine/graphics.hpp"
#include "engine/journal.hpp"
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
    TabReplays, NoReplays, ReplayKeys, DeleteAgain, TabRanking, LoadingRanking, NoScores, Watch,
    NickTaken, CardWatch, CardJoin, CardSpectate, CardNick, LoadingProfile, NoProfile, GamesPlayed, PlayingSince,
    Place, Achievements, OfCount, Count
};
constexpr int kAchievements = 12;  // as the game server awards them (tools/server.cpp kLogro...)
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
    const char* achievements[kAchievements];  // in the server's order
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
      "Repeticiones", "No hay repeticiones guardadas", "Intro - Ver    Supr - Borrar    Esc - Volver", "Supr otra vez para borrarla", "Ranking", "Cargando el ranking...", "Todavía no hay puntajes", "mirar",
      "Ese apodo ya es de otro jugador", "Intro - Ver la repetición    Esc - Volver", "Intro - Unirse    Esc - Volver",
      "Intro - Mirar    Esc - Volver", "Intro - Cambiar el apodo    Esc - Volver", "Cargando el perfil...",
      "Todavía no jugó online", "Partidas: %s  (%s online)", "Jugando desde el %s", "puesto %s", "Logros", "%s de %s"},
     {"¡Entraste al ranking online! Puesto %s", "Descargando la repetición...", "No se pudo descargar la repetición"},
     {"Primera partida", "50 partidas", "Partida online", "20 online", "Fantasma", "Marcianos", "Gusano", "Ultraball", "Aventura completa", "100.000 puntos", "1.000.000 puntos", "Número 1"}},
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
      "Replays", "No replays saved", "Enter - Watch    Del - Delete    Esc - Back", "Del again to delete it", "Ranking", "Loading the ranking...", "No scores yet", "watch",
      "That nickname belongs to another player", "Enter - Watch the replay    Esc - Back", "Enter - Join    Esc - Back",
      "Enter - Watch    Esc - Back", "Enter - Change the nickname    Esc - Back", "Loading the profile...",
      "Has not played online yet", "Games: %s  (%s online)", "Playing since %s", "place %s", "Achievements", "%s of %s"},
     {"You made the online ranking! Place %s", "Downloading the replay...", "Could not download the replay"},
     {"First game", "50 games", "Online game", "20 online", "Ghost", "Martians", "Worm", "Ultraball", "Tour completed", "100,000 points", "1,000,000 points", "Number one"}},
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
      "Repeticions", "No hi ha repeticions desades", "Intro - Veure    Supr - Esborrar    Esc - Tornar", "Supr un altre cop per esborrar-la", "Rànquing", "Carregant el rànquing...", "Encara no hi ha puntuacions", "mirar",
      "Aquest àlies ja és d'un altre jugador", "Intro - Veure la repetició    Esc - Tornar", "Intro - Unir-se    Esc - Tornar",
      "Intro - Mirar    Esc - Tornar", "Intro - Canviar l'àlies    Esc - Tornar", "Carregant el perfil...",
      "Encara no ha jugat en línia", "Partides: %s  (%s en línia)", "Jugant des del %s", "lloc %s", "Assoliments", "%s de %s"},
     {"Has entrat al rànquing en línia! Lloc %s", "Baixant la repetició...", "No s'ha pogut baixar la repetició"},
     {"Primera partida", "50 partides", "Partida en línia", "20 en línia", "Fantasma", "Marcians", "Cuc", "Ultraball", "Aventura completa", "100.000 punts", "1.000.000 punts", "Número u"}},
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
      "Repeticións", "Non hai repeticións gardadas", "Intro - Ver    Supr - Borrar    Esc - Volver", "Supr outra vez para borrala", "Ranking", "Cargando o ranking...", "Aínda non hai puntuacións", "mirar",
      "Ese alcume xa é doutro xogador", "Intro - Ver a repetición    Esc - Volver", "Intro - Unirse    Esc - Volver",
      "Intro - Mirar    Esc - Volver", "Intro - Cambiar o alcume    Esc - Volver", "Cargando o perfil...",
      "Aínda non xogou en liña", "Partidas: %s  (%s en liña)", "Xogando dende o %s", "posto %s", "Logros", "%s de %s"},
     {"Entraches no ranking en liña! Posto %s", "Descargando a repetición...", "Non se puido descargar a repetición"},
     {"Primeira partida", "50 partidas", "Partida en liña", "20 en liña", "Pantasma", "Marcianos", "Verme", "Ultraball", "Aventura completa", "100.000 puntos", "1.000.000 puntos", "Número un"}},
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
      "Repetições", "Não há repetições salvas", "Enter - Ver    Del - Apagar    Esc - Voltar", "Del de novo para apagar", "Ranking", "Carregando o ranking...", "Ainda não há pontuações", "assistir",
      "Esse apelido já é de outro jogador", "Enter - Ver a repetição    Esc - Voltar", "Enter - Entrar    Esc - Voltar",
      "Enter - Assistir    Esc - Voltar", "Enter - Mudar o apelido    Esc - Voltar", "Carregando o perfil...",
      "Ainda não jogou online", "Partidas: %s  (%s online)", "Jogando desde %s", "posição %s", "Conquistas", "%s de %s"},
     {"Você entrou no ranking online! Posição %s", "Baixando a repetição...", "Não foi possível baixar a repetição"},
     {"Primeira partida", "50 partidas", "Partida online", "20 online", "Fantasma", "Marcianos", "Verme", "Ultraball", "Aventura completa", "100.000 pontos", "1.000.000 pontos", "Número um"}},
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
      "Replay", "Nessun replay salvato", "Invio - Guarda    Canc - Elimina    Esc - Indietro", "Canc di nuovo per eliminarlo", "Classifica", "Caricamento della classifica...", "Ancora nessun punteggio", "guarda",
      "Questo soprannome è già di un altro giocatore", "Invio - Guarda il replay    Esc - Indietro",
      "Invio - Entra    Esc - Indietro", "Invio - Guarda    Esc - Indietro", "Invio - Cambia soprannome    Esc - Indietro",
      "Caricamento del profilo...", "Non ha ancora giocato online", "Partite: %s  (%s online)", "Gioca dal %s",
      "posizione %s", "Obiettivi", "%s su %s"},
     {"Sei entrato nella classifica online! Posizione %s", "Download del replay...", "Impossibile scaricare il replay"},
     {"Prima partita", "50 partite", "Partita online", "20 online", "Fantasma", "Marziani", "Verme", "Ultraball", "Avventura completata", "100.000 punti", "1.000.000 punti", "Numero uno"}},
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
      "Replays", "Aucun replay enregistré", "Entrée - Voir    Suppr - Effacer    Esc - Retour", "Suppr encore pour l'effacer", "Classement", "Chargement du classement...", "Pas encore de scores", "regarder",
      "Ce pseudo est déjà celui d'un autre joueur", "Entrée - Voir le replay    Esc - Retour",
      "Entrée - Rejoindre    Esc - Retour", "Entrée - Regarder    Esc - Retour", "Entrée - Changer de pseudo    Esc - Retour",
      "Chargement du profil...", "N'a pas encore joué en ligne", "Parties : %s  (%s en ligne)", "Joue depuis le %s",
      "place %s", "Succès", "%s sur %s"},
     {"Tu es entré dans le classement en ligne ! Place %s", "Téléchargement du replay...", "Impossible de télécharger le replay"},
     {"Première partie", "50 parties", "Partie en ligne", "20 en ligne", "Fantôme", "Martiens", "Ver", "Ultraball", "Aventure finie", "100 000 points", "1 000 000 points", "Numéro un"}},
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

// A word with its %s filled in, in order.
std::string word(W w, const std::string& a, const std::string& b = {}) {
    std::string out = word(w);
    size_t at = 0;
    for (const std::string* arg : {&a, &b}) {
        at = out.find("%s", at);
        if (at == std::string::npos) break;
        out.replace(at, 2, *arg);
        at += arg->size();
    }
    return out;
}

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
// clave=    this player's secret for the game server (made once): it keeps the nickname theirs
// pais=     their country, two letters (ISO 3166); empty: the system's region

struct Config {
    std::string nick, ip, server, key, country;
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
        if (line.starts_with("clave=")) c.key = line.substr(6);
        if (line.starts_with("pais=")) c.country = line.substr(5);
        pos = end + 1;
    }
    return c;
}

// online.cfg is this machine's own: not written while replaying a host's
// journal (the host's typing would end up in it).
void write_config(const Config& c) {
    if (fx::net::replaying()) return;
    const std::string text = "apodo=" + c.nick + "\nip=" + c.ip + "\nservidor=" + c.server + "\nclave=" + c.key +
                             "\npais=" + c.country + "\n";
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

// The country this player shows: online.cfg's, or the system's.
std::string country_of(const Config& c) {
    std::string country = trim(c.country);
    for (char& ch : country) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    return country.size() == 2 ? country : fx::net::system_country();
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

// --- Countries -------------------------------------------------------------------------------
// Their flags are drawn by the engine over the screen (fx::overlay), not by
// processes: this player's own country is this machine's, and what the game's
// processes do has to be the same on every machine that runs the game.

std::string country_name(const std::string& code) { return fx::flags::name(code, current_language()); }

constexpr int kFlagScale = 2;  // drawn at twice their size, like the game's pixels
constexpr int kFlagGap = 8;    // after a flag in a line

fx::Map* flag(const std::string& code) { return fx::flags::get(code); }

int flag_width(const std::string& code) {
    const fx::Map* f = flag(code);
    return f ? f->width() * kFlagScale + kFlagGap : 0;
}

// The flags the Online screen shows this frame (it says so every frame it runs).
struct ShownFlag {
    std::string code;
    int x, y;  // top left
};
std::vector<ShownFlag> g_flags;
int g_flags_frame = -10;

void show_flag(const std::string& code, int x, int y_centre) {
    if (const fx::Map* f = flag(code)) g_flags.push_back({code, x, y_centre - f->height() * kFlagScale / 2});
}

void draw_flags() {
    if (fx::journal::frames() - g_flags_frame > 1) return;  // the screen is gone
    for (const ShownFlag& f : g_flags)
        if (fx::Map* m = flag(f.code)) fx::overlay::image(*m, f.x, f.y, kFlagScale);
}

// A line of the Online screen: pieces of text and flags, left to right.
struct Piece {
    std::string text, country;  // a flag when `country` is set
};
using Line = std::vector<Piece>;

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

// Writes `line` from (x, y) (its vertical centre) in the game's font, cut to
// `width` pixels in all; its flags go to the engine (show_flag()).
void write_line(std::vector<int>& texts, int x, int y, const Line& line, int width) {
    const int right = x + width;
    for (const Piece& piece : line) {
        if (!piece.country.empty()) {
            const int w = flag_width(piece.country);
            if (w && x + w < right) show_flag(piece.country, x, y), x += w;
            continue;
        }
        if (piece.text.empty() || x >= right) continue;
        const std::string shown = fit(fnt1, piece.text, right - x);
        texts.push_back(write(fnt1, x, y, 3, shown));
        x += text_width(fnt1, shown);
    }
}

Line ranking_line(int place, const fx::ranking::Entry& e) {
    return {{itoa(place) + ".  ", {}},
            {{}, e.country},
            {e.nick + "  -  " + itoa(e.points) +
                 (modo_ranking == 2 && e.level > 0 ? "  -  " + textos[53] + " " + itoa(e.level) : std::string()),
             {}}};
}

Line game_line(const fx::net::Game& game) {
    if (game.playing)  // a game under way, to watch
        return {{{}, game.country}, {game.nick + "  vs  ", {}}, {{}, game.country2},
                {game.nick2 + "  -  " + mode_name(game.mode, game.level) + "  (" + word(W::Watch) + ")", {}}};
    return {{{}, game.country}, {game.nick + "  -  " + mode_name(game.mode, game.level), {}}};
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
    // Who this player is for the game server, from now on.
    Config config = read_config();
    if (config.key.empty() && !fx::net::replaying() && odd(op_guardar)) {  // (not with --nosave)
        static constexpr char kHex[] = "0123456789abcdef";
        std::random_device random;
        for (int i = 0; i < 32; ++i) config.key += kHex[random() % 16];
        write_config(config);
    }
    fx::net::set_identity(config.key, country_of(config));
    static bool layer = false;
    if (!layer) fx::overlay::add_layer(draw_flags);
    layer = true;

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

fx::Task Int3logro::run() {
    graph = write_in_map(fnt1, nombre, 4);
    size = 85;
    z = -3;  // over the card's panel
    alpha = ganado ? 255 : 80;
    while (exists(pantalla) && tarjeta_logros) co_await frame();
    unload_map(0, graph);
}

fx::Task Int3pestana::run() {
    graph = write_in_map(fnt1, nombre, 4);
    y = 225;
    z = -1;
    while (exists(pantalla)) {
        const bool shown = seccion_online == seccion;
        alpha = tarjeta_online ? 0 : shown ? 255 : 120;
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
    constexpr int kCardY = 190, kCardStep = 30;  // the profile card's first line, and the next ones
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
    // A new nickname waiting for the server's answer, and the one to go back
    // to if it is another player's.
    std::string claiming, before_claim;
    // A player's profile card (Enter on them), and what Enter does from it.
    enum { kCardNone, kCardWatch, kCardJoin, kCardSpectate, kCardNick };
    int card = kCardNone;
    std::string card_nick, card_country, card_replay;
    fx::net::Game card_game;
    int card_back = 0;  // the card's panel
    int card_page = 0;  // 0 the profile, 1 the achievements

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
    // The server learns who this is (and keeps the nickname theirs).
    if (!config.nick.empty()) fx::ranking::claim(server_of(config), config.nick);
    for (;;) {
        seccion_online = seccion;  // the section names follow it, and a replay comes back to it
        tarjeta_online = card != kCardNone;
        const bool was_logros = tarjeta_logros;
        tarjeta_logros = card != kCardNone && card_page == 1;
        if (seccion == kSeccionPartidas && frames++ % 300 == 0) fx::net::refresh_games(server_of(config));  // every 5 s
        // The ranking too: a list that did not come is asked for again.
        if (seccion == kSeccionRanking && frames++ % 300 == 0) fx::ranking::refresh(server_of(config), modo_ranking);

        // The server's answer about a new nickname: someone else's goes back.
        if (!claiming.empty() && fx::ranking::claimed_nick() == claiming &&
            fx::ranking::claimed() != fx::ranking::Claim::None) {
            if (fx::ranking::claimed() == fx::ranking::Claim::Taken) {
                nick = config.nick = before_claim;
                write_config(config);
                fx::overlay::notice(word(W::NickTaken));
            }
            claiming.clear();
        }
        const bool nick_taken = claiming.empty() && fx::ranking::claimed_nick() == nick &&
                                fx::ranking::claimed() == fx::ranking::Claim::Taken;

        // The section's rows: `head` fixed ones (the ranking's mode), then a
        // list that scrolls, then the address to join (Partidas).
        std::vector<Line> rows;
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
            for (const fx::net::Game& game : games) rows.push_back(game_line(game));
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
            for (const fx::replay::Info& r : replays) rows.push_back({{replay_line(r), {}}});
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
        if (row == 0 && nick_taken) detail = word(W::NickTaken);

        for (int t : texts) delete_text(t);
        texts.clear();
        g_flags.clear();
        g_flags_frame = fx::journal::frames();
        const std::string typed = typing + prompt;
        if (card == kCardNone) {
            Line nick_line = {{word(W::Nick) + (editing == kEditNick ? typed : nick) + (nick_taken ? "  (!)" : ""), {}}};
            if (editing != kEditNick) nick_line.push_back({"  ", {}}), nick_line.push_back({{}, fx::net::own_country()});
            write_line(texts, 50, kNickY, nick_line, kListWidth);
            const int list_y = kRowsY + kRowStep * head;
            if (seccion == kSeccionRanking) texts.push_back(write(fnt1, 50, kRowsY, 3, "< " + mode_name(modo_ranking, 0) + " >"));
            for (int i = first; i < count && i < first + shown; ++i)
                write_line(texts, 50, list_y + kRowStep * (i - first), rows[i], kListWidth);
            if (!empty.empty()) texts.push_back(write(fnt1, 400, list_y, 4, empty));
            if (seccion == kSeccionPartidas)
                texts.push_back(write(fnt1, 50, kLastY, 3, word(W::JoinIp) + (editing == kEditIp ? typed : config.ip)));
            if (!detail.empty()) texts.push_back(write(fnt1, 400, kLastY, 4, detail));
            texts.push_back(write(fnt1, 400, kKeysY, 4, word(seccion == kSeccionRepeticiones ? W::ReplayKeys : W::ChooseKeys)));
            y = row == 0 ? kNickY : row == 1 ? kTabsY : row == ip_row ? kLastY : on_mode ? kRowsY
              : list_y + kRowStep * (item - first);
        } else {
            // The card: the player, their country, their best score of each
            // mode and how much they play (once the server says).
            const fx::ranking::Profile& pf = fx::ranking::profile();
            const fx::ranking::ProfileStatus st = fx::ranking::profile_status();
            const bool arrived = pf.asked == card_nick && st != fx::ranking::ProfileStatus::Idle &&
                                 st != fx::ranking::ProfileStatus::Loading;
            const bool known = arrived && st == fx::ranking::ProfileStatus::Ready;
            const std::string country = known && !pf.country.empty() ? pf.country : card_country;
            const std::string who = known && !pf.nick.empty() ? pf.nick : card_nick;
            std::vector<std::string> lines;
            lines.push_back(country_name(country));
            lines.push_back({});
            const int earned = std::popcount(pf.achievements & ((1u << kAchievements) - 1));
            const std::string tally = word(W::Achievements) + ":  " + word(W::OfCount, itoa(earned), itoa(kAchievements));
            if (!known) card_page = 0, tarjeta_logros = 0;
            if (card_page == 1) {
                // The achievements, two columns, the ones still to earn see-through.
                lines = {"<  " + tally};
                if (!was_logros)
                    for (int k = 0; k < kAchievements; ++k)
                        spawn<Int3logro>(k < 6 ? 260 : 540, kCardY + 70 + 30 * (k % 6),
                                         language(current_language()).achievements[k], (pf.achievements >> k) & 1, id());
            } else if (!arrived) {
                lines.push_back(word(W::LoadingProfile));
            } else if (st == fx::ranking::ProfileStatus::Failed) {
                lines.push_back(word(W::ServerDown));
            } else if (!known) {
                lines.push_back(word(W::NoProfile));
            } else {
                for (int mode = 1; mode <= 3; ++mode) {
                    std::string line = mode_name(mode, 0) + ":  -";
                    for (const fx::ranking::Best& b : pf.best)
                        if (b.mode == mode)
                            line = mode_name(mode, 0) + ":  " + itoa(b.points) +
                                   (b.place > 0 ? "  (" + word(W::Place, itoa(b.place)) + ")" : std::string());
                    lines.push_back(line);
                }
                if (pf.first > 0) {
                    lines.push_back({});
                    lines.push_back(word(W::GamesPlayed, itoa(pf.games), itoa(pf.online)));
                    lines.push_back(word(W::PlayingSince, ftime("%d/%m/%Y", static_cast<int>(pf.first))));
                    lines.push_back(tally + "  >");
                }
            }
            // The panel takes the widest line, and the name with its flag on top.
            const int title_w = text_width(fnt1, who) + flag_width(country);
            int widest = title_w;
            for (const std::string& line : lines) widest = std::max(widest, text_width(fnt1, line));
            if (card_page == 1) widest = std::max(widest, 520);  // the two columns
            if (card_back) P(card_back).size_x = std::max(100, (widest + 80) * 100 / 400);
            write_line(texts, 400 - title_w / 2, kCardY, {{{}, country}, {who, {}}}, title_w + 1);
            for (size_t i = 0; i < lines.size(); ++i)
                if (!lines[i].empty()) texts.push_back(write(fnt1, 400, kCardY + kCardStep * static_cast<int>(i + 1), 4, lines[i]));
            const W keys = card == kCardWatch ? W::CardWatch : card == kCardJoin ? W::CardJoin
                         : card == kCardSpectate ? W::CardSpectate : W::CardNick;
            texts.push_back(write(fnt1, 400, kKeysY, 4, word(keys)));
            y = -100;  // no marker over the card
        }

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
                    if (!value.empty() && value != nick) {
                        // Kept now; back to the old one if the server says it is someone else's.
                        before_claim = nick;
                        nick = config.nick = value;
                        claiming = value;
                        fx::ranking::claim(server_of(config), value);
                    }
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

        if (card != kCardNone) {
            if (key(_left) || key(_right)) {
                while (key(_left) || key(_right)) co_await frame();
                const fx::ranking::Profile& pf = fx::ranking::profile();
                if (pf.asked == card_nick && fx::ranking::profile_status() == fx::ranking::ProfileStatus::Ready &&
                    pf.first > 0)
                    card_page = 1 - card_page;
            }
            if (key(_esc)) {
                while (key(_esc)) co_await frame();
                card = kCardNone;
                signal(card_back, s_kill);
                card_back = 0;
            } else if (key(_enter)) {
                while (key(_enter)) co_await frame();
                const int action = card;
                card = kCardNone;
                signal(card_back, s_kill);
                card_back = 0;
                if (action == kCardNick) {
                    editing = kEditNick;
                    typing = nick;
                } else if (action == kCardWatch) {
                    // Downloaded first (the engine says so meanwhile), then like a replay of rec/.
                    fx::ranking::watch(server_of(config), card_replay,
                                       "--online=" + itoa(kSeccionRanking) + "," + itoa(modo_ranking));
                } else {
                    // Once connected this machine starts the game over in place
                    // and this screen is gone.
                    config.nick = nick;
                    write_config(config);
                    if (action == kCardSpectate)  // watching it starts the run over, and then again to come back here
                        fx::net::spectate(card_game.code, server_of(config), me(config), card_game.nick,
                                          "--online=" + itoa(kSeccionPartidas));
                    else
                        fx::net::join(card_game.code, server_of(config), me(config), card_game.nick);
                }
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
            // A player's card: theirs (from a game or a score), or this player's own.
            const auto open_card = [&](int what, const std::string& who, const std::string& country) {
                card = what;
                card_page = 0;
                card_nick = who;
                card_country = country;
                card_back = spawn<Grafico>(400, 300, 905, -2, 0, 0);  // over the sections' names
                if (ops.op_sombras == 1) P(card_back).alpha = 180;
                fx::ranking::ask_profile(server_of(config), who);
            };
            if (row == 0) {
                open_card(kCardNick, nick, fx::net::own_country());
            } else if (row == ip_row) {
                editing = kEditIp;
                typing = config.ip;
            } else if (on_item && seccion == kSeccionPartidas) {
                card_game = games[item];
                open_card(card_game.playing ? kCardSpectate : kCardJoin, card_game.nick, card_game.country);
            } else if (on_item && seccion == kSeccionRepeticiones) {
                // The run starts over to show it, and then again to come back here.
                fx::replay::watch(replays[item].file, "--online=" + itoa(kSeccionRepeticiones));
            } else if (on_mode) {
                modo_ranking = modo_ranking % 3 + 1;
                first = 0;
                fx::ranking::refresh(server_of(config), modo_ranking);
            } else if (on_item && seccion == kSeccionRanking) {
                card_replay = scores[item].id;
                open_card(kCardWatch, scores[item].nick, scores[item].country);
            }
        }
        co_await frame();
    }
}
