// G15.2: scene of the Skirmish battle chosen in a file. Trailer build only (-DG15_TRAILER, build/g152.exe); never part of a normal build.
// Memory only; every GOT slot is checked before the swap. What the game draws at random in Game::setUpSkirmishBattle (0x130f8a0)
// and in Game::setUpEnvironment (0x1321970) is replaced by profiles/trailer/trailer_battle.ini:
//   mapa    -> GameLevel::select(id)            right after setUpSkirmishBattle, which keeps drawing the armies
//   periodo -> Player::map + 0xcc (15000..15003) same place
//   chao    -> Player::map + 0xf0 (0, 1, 2)      on entry of setUpEnvironment: MapSelectScreen::updateMapTextureSet rewrites it in between
//   chuva   -> the sky draw inside setUpEnvironment (MathUtility::getProbability): 4 is the rain sky of every period, 0..3 are dry
// The file is read again each time Skirmish is pressed. A key that is missing or invalid leaves that draw to the game, with a warning.
#ifdef G15_TRAILER
#include <windows.h>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
void* platform_window();
extern std::string g_run_dir;

static uint8_t* GB = nullptr;
static std::string g_file = "profiles/trailer/trailer_battle.ini";
void g152_set_file(const std::string& p) { g_file = p; }
#ifdef G171
std::string g171_script_path() { const size_t i = g_file.find_last_of("/\\"); return (i == std::string::npos ? std::string() : g_file.substr(0, i + 1)) + "cena_sonda.ini"; }
#endif

// ---- only the trailer profile is accepted
static std::string full(const std::string& p) {
    char b[1024]; DWORD n = GetFullPathNameA(p.c_str(), sizeof b, b, nullptr);
    std::string s(b, n < sizeof b ? n : 0);
    HANDLE h = CreateFileA(s.c_str(), 0, 7, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);   // follows links
    if (h != INVALID_HANDLE_VALUE) { n = GetFinalPathNameByHandleA(h, b, sizeof b, 0); CloseHandle(h); if (n && n < sizeof b) s.assign(b, n); }
    if (s.rfind("\\\\?\\", 0) == 0) s.erase(0, 4);
    for (char& c : s) c = c == '/' ? '\\' : (char)tolower((unsigned char)c);
    while (!s.empty() && s.back() == '\\') s.pop_back();
    return s;
}
// returns an empty string when everything the session can write is outside of run/, otherwise the reason
std::string g152_check_paths(const std::string& run_dir, const std::string& controls, const std::string& startup, const std::string& window) {
    const std::string real = full("run");
    for (const std::string& p : {run_dir, controls, startup, window}) {
        const std::string f = full(p);
        if (f == real || f.rfind(real + "\\", 0) == 0) return "'" + p + "' belongs to the normal game; the trailer build only uses profiles/trailer";
    }
    if (GetFileAttributesA((run_dir + "/internal/data.fm").c_str()) == INVALID_FILE_ATTRIBUTES)
        return "there is no profile in '" + run_dir + "'; run: py -I tools/make_trailer_profile.py create";
    return "";
}

// ---- the file
struct Opt { const char* name; int id; };
static const Opt kMaps[] = {{"planicie", 8000}, {"plains", 8000}, {"cemiterio", 8001}, {"cemetery", 8001}, {"campo_aberto", 8002}, {"open", 8002},
    {"floresta", 8003}, {"forest", 8003}, {"porto", 8005}, {"harbor", 8005}, {"praia", 8006}, {"beach", 8006}, {"vila", 8007}, {"town", 8007},
    {"vila_praia", 8008}, {"beach_town", 8008}, {"cidade", 8009}, {"city", 8009}, {"ponte", 8010}, {"bridge", 8010},
    {"fazenda", 8011}, {"farm", 8011}, {"pantano", 8015}, {"swamp", 8015}, {nullptr, 0}};
static const Opt kTimes[] = {{"manha", 15000}, {"morning", 15000}, {"dia", 15001}, {"day", 15001}, {"entardecer", 15002}, {"sunset", 15002},
    {"noite", 15003}, {"night", 15003}, {nullptr, 0}};
static const Opt kRain[] = {{"sim", 1}, {"yes", 1}, {"nao", 0}, {"no", 0}, {nullptr, 0}};
static const Opt kGround[] = {{"normal", 0}, {"neve", 1}, {"snow", 1}, {"deserto", 2}, {"desert", 2}, {nullptr, 0}};
struct Key { const char* name; const Opt* opts; int value; } ;
static Key g_keys[] = {{"mapa", kMaps, -1}, {"periodo", kTimes, -1}, {"chuva", kRain, -1}, {"chao", kGround, -1}};
enum { K_MAP, K_TIME, K_RAIN, K_GROUND, K_N };

static std::string trim(std::string s) {
    while (!s.empty() && isspace((unsigned char)s.back())) s.pop_back();
    size_t i = 0; while (i < s.size() && isspace((unsigned char)s[i])) ++i;
    return s.substr(i);
}
static const char* name_of(int k) {
    for (const Opt* o = g_keys[k].opts; o->name; ++o) if (o->id == g_keys[k].value) return o->name;
    return "sorteio do jogo";
}
#ifdef G156A
static const int kRandom = -2;   // G15.6a: "RANDOM" in the file; drawn by draw_random() when SKIRMISH runs, never written back
#endif
#ifdef G158
#include <vector>
static int troop_key(const std::string& k);
static void troop_raw(int side, const std::string& v);
#endif
static bool read_file() {
#ifdef G158
    troop_raw(0, "random"); troop_raw(1, "random");
#endif
    for (Key& k : g_keys) k.value = -1;
    FILE* f = fopen(g_file.c_str(), "rb");
    if (!f) { slog("G15.2 WARNING: %s not found -> every draw left to the game", g_file.c_str()); return false; }
    char line[512]; int n = 0; bool seen[K_N] = {};
    while (fgets(line, sizeof line, f)) {
        ++n;
        std::string s = line;
        if (n == 1 && s.rfind("\xEF\xBB\xBF", 0) == 0) s.erase(0, 3);
        s = trim(s.substr(0, s.find_first_of("#;")));
        if (s.empty() || s[0] == '[') continue;
        const size_t e = s.find('=');
        std::string k = trim(s.substr(0, e)), v = e == std::string::npos ? "" : trim(s.substr(e + 1));
        for (std::string* t : {&k, &v}) for (char& c : *t) c = (char)tolower((unsigned char)c);
#ifdef G158
        if (const int ts = troop_key(k); ts >= 0) { troop_raw(ts, v); continue; }
#endif
        int ki = 0; while (ki < K_N && k != g_keys[ki].name) ++ki;
        if (ki == K_N) { slog("G15.2 WARNING: %s line %d: unknown key '%s', ignored", g_file.c_str(), n, k.c_str()); continue; }
        seen[ki] = true; g_keys[ki].value = -1;
        for (const Opt* o = g_keys[ki].opts; o->name; ++o) if (v == o->name) g_keys[ki].value = o->id;
#ifdef G156A
        if (v == "random") { g_keys[ki].value = kRandom; continue; }
#endif
        if (g_keys[ki].value < 0) slog("G15.2 WARNING: %s line %d: '%s' is not a value of '%s' -> left to the game", g_file.c_str(), n, v.c_str(), k.c_str());
    }
    fclose(f);
    for (int i = 0; i < K_N; ++i) if (!seen[i]) slog("G15.2 WARNING: %s has no '%s' -> left to the game", g_file.c_str(), g_keys[i].name);
    return true;
}

#ifdef G156A
// ---- G15.6a: the scene picker (g156_picker.inc) reads and writes the same file
#include <random>
#include <vector>
// values in the order of the picker's buttons; the word RANDOM comes after them
static const char* const kWrite[K_N][13] = {
    {"planicie", "cemiterio", "campo_aberto", "floresta", "porto", "praia", "vila", "vila_praia", "cidade", "ponte", "fazenda", "pantano", "RANDOM"},
    {"manha", "dia", "entardecer", "noite", "RANDOM"}, {"nao", "sim", "RANDOM"}, {"normal", "neve", "deserto", "RANDOM"}};
static const int kCount[K_N] = {12, 4, 2, 3};   // without RANDOM
static const int kDefault[K_N] = {0, 1, 0, 0};  // plains, day, no rain, normal
static int id_of(int k, const char* name) { for (const Opt* o = g_keys[k].opts; o->name; ++o) if (!strcmp(o->name, name)) return o->id; return -1; }
static void draw_random() {
    static std::mt19937 rng{std::random_device{}()};
    for (int k = 0; k < K_N; ++k) if (g_keys[k].value == kRandom) {
        g_keys[k].value = id_of(k, kWrite[k][std::uniform_int_distribution<int>(0, kCount[k] - 1)(rng)]);
        slog("G15.6a RANDOM %s -> %s", g_keys[k].name, name_of(k));
    }
}
bool g156_read(int sel[4], std::string* warn) {
    static const char* const label[K_N] = {"MAP", "TIME", "RAIN", "GROUND"};
    const bool found = read_file(); std::string bad;
    for (int k = 0; k < K_N; ++k) {
        sel[k] = g_keys[k].value == kRandom ? kCount[k] : -1;
        for (int i = 0; i < kCount[k]; ++i) if (g_keys[k].value >= 0 && id_of(k, kWrite[k][i]) == g_keys[k].value) sel[k] = i;
        if (sel[k] < 0) { sel[k] = kDefault[k]; bad += (bad.empty() ? "" : ", ") + std::string(label[k]); }
    }
    *warn = !found ? "FILE NOT FOUND: DEFAULTS SHOWN. START CREATES IT" : bad.empty() ? "" : "NO VALID VALUE IN THE FILE FOR " + bad + ": DEFAULT SHOWN";
    return found;
}
#ifdef G158B
static std::string g_tout[2];   // G15.8b: text of aliados / inimigos to write, set by the TROOPS page just before START
#endif
bool g156_write(const int sel[4], std::string* err) {   // the four values only; comments and unknown lines stay; temporary file, then replace
    const std::string real = full("run"), me = full(g_file);
    if (me.rfind(real + "\\", 0) == 0) { *err = "THE FILE BELONGS TO THE NORMAL GAME: NOT SAVED"; return false; }
    std::string s;
    if (FILE* f = fopen(g_file.c_str(), "rb")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n); fclose(f); }
    else if (GetFileAttributesA(g_file.c_str()) != INVALID_FILE_ATTRIBUTES) { *err = "CANNOT READ THE SCENE FILE: BATTLE NOT STARTED"; return false; }
    else s = "# Cena do SKIRMISH na build de trailer. RANDOM = sorteio a cada START.\r\n";
    const std::string nl = s.find("\r\n") != std::string::npos ? "\r\n" : "\n", before = s;
    std::string out; bool seen[K_N] = {};
#ifdef G158B
    bool tseen[2] = {};
#endif
    for (size_t p = 0; p < s.size();) {
        size_t e = s.find('\n', p); e = e == std::string::npos ? s.size() : e + 1;
        std::string line = s.substr(p, e - p); p = e;
        const size_t body = line.find_first_of("#;\r\n"), eq = line.find('=');
        if (eq != std::string::npos && (body == std::string::npos || eq < body)) {
            std::string k = line.substr(0, eq); if (k.rfind("\xEF\xBB\xBF", 0) == 0) k.erase(0, 3);
            k = trim(k); for (char& c : k) c = (char)tolower((unsigned char)c);
            for (int i = 0; i < K_N; ++i) if (k == g_keys[i].name) {
                const std::string rest = body == std::string::npos ? "" : line.substr(body);
                line = line.substr(0, eq + 1) + " " + kWrite[i][sel[i]] + (!rest.empty() && (rest[0] == '#' || rest[0] == ';') ? "   " : "") + rest;
                seen[i] = true; break;
            }
#ifdef G158B
            if (const int t = troop_key(k); t >= 0) {
                const std::string rest = body == std::string::npos ? "" : line.substr(body), was = trim(line.substr(eq + 1, body == std::string::npos ? body : body - eq - 1));
                if (was != g_tout[t]) slog("G15.8b %s: '%s' -> '%s'", k.c_str(), was.c_str(), g_tout[t].c_str());
                line = line.substr(0, eq + 1) + " " + g_tout[t] + (!rest.empty() && (rest[0] == '#' || rest[0] == ';') ? "   " : "") + rest; tseen[t] = true;
            }
#endif
        }
        out += line;
    }
    for (int i = 0; i < K_N; ++i) if (!seen[i]) { if (!out.empty() && out.back() != '\n') out += nl; out += std::string(g_keys[i].name) + " = " + kWrite[i][sel[i]] + nl; }
#ifdef G158B
    for (int t = 0; t < 2; ++t) if (!tseen[t] && g_tout[t] != "RANDOM") {   // an old file without the key already means RANDOM
        if (!out.empty() && out.back() != '\n') out += nl;
        out += std::string(t ? "inimigos" : "aliados") + " = " + g_tout[t] + nl; slog("G15.8b %s: new key '%s'", t ? "inimigos" : "aliados", g_tout[t].c_str());
    }
#endif
    const std::string tmp = g_file + ".tmp"; FILE* f = fopen(tmp.c_str(), "wb");
    bool ok = f && fwrite(out.data(), 1, out.size(), f) == out.size();
    if (f && fclose(f) != 0) ok = false;
    if (ok) ok = MoveFileExA(tmp.c_str(), g_file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) { const DWORD e = GetLastError(); DeleteFileA(tmp.c_str()); slog("G15.6a: %s not written (error %lu)", g_file.c_str(), e); *err = "CANNOT SAVE THE SCENE FILE: BATTLE NOT STARTED"; return false; }
    slog("G15.6a: %s written: mapa=%s periodo=%s chuva=%s chao=%s", g_file.c_str(), kWrite[0][sel[0]], kWrite[1][sel[1]], kWrite[2][sel[2]], kWrite[3][sel[3]]);
    return true;
}
#endif

// ---- hooks
typedef void (SYSV* PFN_i)(int);
typedef void (SYSV* PFN_env)(void*, void*, void*);
typedef int (SYSV* PFN_prob)(const void*);
static PFN_i o_setup = nullptr, f_select = nullptr;
static PFN_env o_env = nullptr;
static PFN_prob o_prob = nullptr;
static uint8_t** p_map = nullptr;
static uint8_t *p_skirmish = nullptr, *p_river = nullptr;
static int* p_type = nullptr;
static bool g_armed = false, g_inside = false;
static int g_sky = -1;

static uint64_t off(const void* p) { return (uint64_t)p - (uint64_t)GB; }
#ifdef G158
#include "g158_troops.inc"
static void troop_raw(int side, const std::string& v) { g_side[side].raw = v; }
#endif

#ifdef G171
int g171_troop_id(const std::string& n) { for (const Troop& k : kTroops) if (n == k.pt || n == k.en) return k.id; return 0; }
#ifdef G173
#ifdef G175
static std::string g175_read() { std::string s; if (FILE* f = fopen(g_file.c_str(), "rb")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n); fclose(f); } return s; }
bool g175_machinima_file() {   // G17.5: 'machinima = sim' in trailer_battle.ini (the SCENE button writes it)
    const std::string s = g175_read();
    for (size_t p = 0; p < s.size();) { size_t e = s.find('\n', p); if (e == std::string::npos) e = s.size(); std::string l = s.substr(p, e - p); p = e + 1;
        const size_t c = l.find_first_of("#;"); if (c != std::string::npos) l = l.substr(0, c); const size_t eq = l.find('='); if (eq == std::string::npos) continue;
        std::string k = trim(l.substr(0, eq)), v = trim(l.substr(eq + 1)); for (char& ch : k) ch = (char)tolower((unsigned char)ch); for (char& ch : v) ch = (char)tolower((unsigned char)ch);
        if (k == "machinima") return v == "sim" || v == "yes"; }
    return false;
}
bool g175_machinima_write(bool on) {   // one line, the rest of the file as it was
    std::string s = g175_read(); const std::string nl = s.find("\r\n") != std::string::npos ? "\r\n" : "\n"; std::string out; bool done = false;
    for (size_t p = 0; p < s.size();) { size_t e = s.find('\n', p); e = e == std::string::npos ? s.size() : e + 1; std::string l = s.substr(p, e - p); p = e;
        std::string k = l.substr(0, l.find('=')); k = trim(k); for (char& ch : k) ch = (char)tolower((unsigned char)ch);
        if (!done && k == "machinima" && l.find('=') != std::string::npos) { out += std::string("machinima = ") + (on ? "sim" : "nao") + nl; done = true; } else out += l; }
    if (!done) { if (!out.empty() && out.back() != '\n') out += nl; out += std::string("machinima = ") + (on ? "sim" : "nao") + "   # G17.5: sem IA para ninguem, so atores" + nl; }
    const std::string tmp = g_file + ".tmp"; FILE* f = fopen(tmp.c_str(), "wb"); if (!f) return false; fwrite(out.data(), 1, out.size(), f); if (fclose(f)) return false;
    return MoveFileExA(tmp.c_str(), g_file.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}
#endif
std::string g173_troop_name(int id) { for (const Troop& k : kTroops) if (k.id == id) return k.pt; return std::string(); }   // G17.3: the TROOPS name of a type
#endif
#endif
static SYSV void h_setup(int tutorial) {
#ifdef G158
    static int depth = 0;   // the game calls this function again from inside when the drawn difficulty does not fit: only the outer call counts
    ++depth; o_setup(tutorial); --depth;
    if (depth) return;
#else
    o_setup(tutorial);
#endif
    g_armed = false;
    if (tutorial != 0 || !*p_skirmish || !*p_map) return;
    slog("G15.2 game drew: map %d, period %d, river %d", *p_type, *(int*)(*p_map + 0xcc), *p_river);
    read_file();
#ifdef G156A
    draw_random();
#endif
    g_armed = true;
    if (g_keys[K_TIME].value >= 0) *(int*)(*p_map + 0xcc) = g_keys[K_TIME].value;
    if (g_keys[K_MAP].value >= 0) {
        f_select(g_keys[K_MAP].value);
        if (*p_type == 8009 || *p_type == 8010) *p_river = 0;   // the game's own rule: no river draw in the city and on the bridge
    }
    slog("G15.2 scene: mapa=%s periodo=%s chuva=%s chao=%s (map %d, period %d, river %d)", name_of(K_MAP), name_of(K_TIME), name_of(K_RAIN),
         name_of(K_GROUND), *p_type, *(int*)(*p_map + 0xcc), *p_river);
#ifdef G158
    apply_troops();
#endif
}
static SYSV void h_env(void* env, void* light, void* sky) {
    const uint64_t from = off(__builtin_return_address(0));
    const bool battle = g_armed && env && *p_skirmish && *p_map && from >= 0xf45260 && from < 0xf4bfd0;   // Environment::Environment only
    if (battle && g_keys[K_GROUND].value >= 0) *(int*)(*p_map + 0xf0) = g_keys[K_GROUND].value;
    g_inside = battle; g_sky = -1;
    o_env(env, light, sky);
    g_inside = false;
    if (battle) slog("G15.2 battle built: map %d, period %d, ground %d, sky %d%s, river %d", *p_type, *(int*)(*p_map + 0xcc), *(int*)(*p_map + 0xf0),
                     g_sky, g_sky == 4 ? (*(int*)(*p_map + 0xf0) == 1 ? " (rain sky, falls as snow)" : " (rain)") : "", *p_river);
}
static SYSV int h_prob(const void* name) {
    int r = o_prob(name);
    const uint64_t from = off(__builtin_return_address(0));
    if (g_inside && from >= 0x1321970 && from < 0x1326550) {
        if (g_keys[K_RAIN].value == 1) r = 4;
        for (int i = 0; g_keys[K_RAIN].value == 0 && r == 4; ++i) r = i < 64 ? o_prob(name) : 0;
        g_sky = r;
    }
    return r;
}
static bool got(uint64_t slot, uint64_t expect, void* repl, void** orig, const char* what) {
    void** s = (void**)(GB + slot);
    if (*s != GB + expect) { slog("G15.2: GOT slot 0x%llx of %s holds image+0x%llx, expected 0x%llx", (unsigned long long)slot, what, (unsigned long long)off(*s), (unsigned long long)expect); return false; }
    *orig = *s;
    DWORD old; if (!VirtualProtect(s, 8, PAGE_READWRITE, &old)) return false;
    *s = repl; VirtualProtect(s, 8, old, &old);
    return true;
}
void g152_install(uint8_t* base, uint64_t (*find)(const char*)) {
    GB = base;
    f_select = (PFN_i)find("_ZN9GameLevel6selectEi");
    p_map = (uint8_t**)find("_ZN6Player3mapE");
    p_skirmish = (uint8_t*)find("_ZN4Game14skirmishBattleE");
    p_river = (uint8_t*)find("_ZN4Game13riverSkirmishE");
    p_type = (int*)find("_ZN9GameLevel12selectedTypeE");
    if (off((void*)f_select) != 0x1135ae0 || off(p_map) != 0x18323a8 || off(p_skirmish) != 0x183ca10 || off(p_river) != 0x183ca12 || off(p_type) != 0x16f9ff0) {
        slog("G15.2: symbols are not at the expected addresses -> nothing installed"); return;
    }
    if (!got(0x16ee790, 0x1321970, (void*)h_env, (void**)&o_env, "Game::setUpEnvironment")) return;
    if (!got(0x16ede40, 0xc27bd0, (void*)h_prob, (void**)&o_prob, "MathUtility::getProbability")) return;
    if (!got(0x16eebb0, 0x130f8a0, (void*)h_setup, (void**)&o_setup, "Game::setUpSkirmishBattle")) return;
#ifdef G158
    g158_install(find);
#endif
    if (HWND w = (HWND)platform_window()) SetWindowTextA(w, "Noblemen: 1896 [TRAILER]");
    slog("G15.2 TRAILER BUILD installed: 3 GOT slots; scene file %s; profile %s", g_file.c_str(), g_run_dir.c_str());
}
#endif
