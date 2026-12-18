// G17.2 (build/g172.exe, -DG171 -DG172 on top of g158b, trailer build only): several squads as actors, script in a file. Takes the place of
// g171_scene.cpp (same entry points, so no other source changes). Every soldier of an actor squad is ours: Squad::gameUpdate is skipped
// for that squad and each soldier gets the same order, shifted by his place in the formation.
//   F6  starts / stops the scene        BACKSPACE  puts every actor back at time zero
// Script: cena_g172.ini next to trailer_battle.ini, read again at every F6. Memory only; every slot is checked before the swap.
#if defined(G172) && defined(G171) && defined(G15_TRAILER)
#include <windows.h>
#include <psapi.h>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
void* platform_window();
int g171_troop_id(const std::string& name);       // g152_trailer.cpp: names of the TROOPS page
std::string g171_script_path();
static std::string script_path() { std::string p = g171_script_path(); const size_t i = p.rfind("cena_sonda.ini"); return i == std::string::npos ? p : p.substr(0, i) + "cena_g172.ini"; }

static uint8_t* GB = nullptr;
static bool g_ok = false;
static std::atomic<int> g_key{0};                 // 1 = F6, 2 = BACKSPACE
void g171_key(int vk) { g_key.store(vk == VK_F6 ? 1 : 2); }

struct V3 { float x, y, z; };
struct Str { uint8_t b[24]; };                    // NDK std::string; the long form only points to our own text, never freed by the game
static Str mk(const std::string& s) {
    Str r{}; const size_t L = s.size();
    if (L <= 22) { r.b[0] = (uint8_t)(L * 2); memcpy(r.b + 1, s.data(), L); }
    else { const uint64_t cap = ((L + 16) & ~15ULL) | 1, n = L; const char* p = s.c_str(); memcpy(r.b, &cap, 8); memcpy(r.b + 8, &n, 8); memcpy(r.b + 16, &p, 8); }
    return r;
}
static std::string rs(const void* p) {
    const uint8_t* b = (const uint8_t*)p;
    return b[0] & 1 ? std::string(*(const char* const*)(b + 16), *(const size_t*)(b + 8)) : std::string((const char*)b + 1, b[0] >> 1);
}
template <class T> static T& at(void* p, int64_t o) { return *(T*)((uint8_t*)p + o); }
template <class F> static F vf(void* o, int slot) { return *(F*)(*(uint8_t**)o + slot); }
static double now_s() {
    static LARGE_INTEGER f{}; if (!f.QuadPart) QueryPerformanceFrequency(&f);
    LARGE_INTEGER q; QueryPerformanceCounter(&q); return (double)q.QuadPart / (double)f.QuadPart;
}

// ---- engine
typedef void (SYSV* F_v)(void*);
typedef void (SYSV* F_vb)(void*, bool);
typedef void (SYSV* F_vp)(void*, void*);
typedef bool (SYSV* F_b)(void*);
typedef void (SYSV* F_move)(void*, V3, float, bool);
typedef bool (SYSV* F_rot)(void*, V3, float, bool);
typedef void (SYSV* F_inv)(void*, bool, float, bool);
typedef void (SYSV* F_along)(void*, V3);
typedef V3 (SYSV* F_fwd)(void*);
typedef void (SYSV* F_at)(void*, float, float, float);
typedef bool (SYSV* F_has)(void*, const void*);
typedef int (SYSV* F_annih)(void*, bool);
typedef int (SYSV* F_ai)(void*, void*);
typedef int (SYSV* F_use)(void*);
typedef int (SYSV* F_dmg)(void*, float, int, float);
typedef void (SYSV* F_srand)(int);
typedef void* (SYSV* F_play)(const void*, float, float, float, bool, float, float);
typedef int (SYSV* F_playd)(float, const void*, float, float, float, bool, float, float);
typedef bool (SYSV* F_isp)(const void*, bool);
typedef void* (SYSV* F_stop)(const void*);
typedef void (SYSV* F_kill)(int);
typedef V3 (SYSV* F_w2s)(void*, float, float, float, bool);
static F_fwd f_fwd; static F_at f_moveto; static F_srand f_srand; static F_isp f_isplaying; static F_stop f_stop; static F_kill f_killd; static F_v f_del, f_clearp; static F_w2s f_w2s;
static uint8_t *p_squads, *p_models, *p_proj, *p_all, *p_objs[4], *p_paused, *p_finished, *p_csrand;
static void **p_fx, **p_nav; static float *p_ft, *p_spd, *p_lim, *p_sud; static int *p_seed, *p_ncalls;
static F_v o_squad, o_model, o_push; static F_annih o_annih; static F_ai o_ai; static F_b o_can; static F_use o_use; static F_dmg o_dmg; static F_play o_play; static F_playd o_playd;

static int type_of(void* o) { return at<int>(o, *(int64_t*)(*(uint8_t**)o - 0x18) + 8); }
static uint8_t* vital(void* o) { return (uint8_t*)o + *(int64_t*)(*(uint8_t**)o - 0x28); }   // +0xc invincible, +0x14 health, +0x18 health that means dead, +0x1c maximum, +0x24 dead
static int& invinc(void* o) { return at<int>(vital(o), 0xc); }
static float& hp(void* o) { return at<float>(vital(o), 0x14); }
static float& hpmax(void* o) { return at<float>(vital(o), 0x1c); }
static int dead(void* o) { return at<int>(vital(o), 0x24); }
static V3 pos(void* o) { return at<V3>(o, 0x98); }
static float radius(void* o) { return at<float>(o, 0xa20); }
static float dist(V3 a, V3 b) { return hypotf(a.x - b.x, a.z - b.z); }
static void* move_of(void* m) { return at<void*>(m, 0xfb0); }
static void* squad_of(void* m) { return at<void*>(m, 0x13e8); }
static V3 facing(void* m) { const V3 f = f_fwd(m); const float n = hypotf(f.x, f.z); return n > 1e-4f ? V3{f.x / n, 0, f.z / n} : V3{0, 0, 1}; }
static V3 turned(V3 d, float deg) { const float a = deg * 0.01745329f, c = cosf(a), q = sinf(a); return {d.x * c - d.z * q, 0, d.z * c + d.x * q}; }   // to the right
static V3 local(V3 o, V3 d, float fwd, float right) { return {o.x + d.x * fwd - d.z * right, o.y, o.z + d.z * fwd + d.x * right}; }

// ---- script
enum { S_WALK, S_RUN, S_LOOK, S_WAIT, S_DIE };
enum { T_NONE, T_TIME, T_AFTER, T_REACH };
enum { F_GAME, F_LINE, F_COLUMN, F_BLOCK };
static const char* const kAct[] = {"anda", "corre", "olha", "espera", "morre"};
static const char* const kForm[] = {"jogo", "linha", "coluna", "bloco"};
struct Step {
    int act = 0, trig = T_NONE, line = 0; float a = 0, b = 0, t = 0, over = 0, tf = 0, tr = 0, rad = 40; std::string anim, label, ref; int refactor = -1;
    bool begun = false, ended = false, fired = false;
};
struct Man { void* m = nullptr; int id = 0; V3 home{}, goal{}, rest{}; bool resting = false; float off_f = 0, off_r = 0, hp0 = 0, from = 0; int st = 0; bool gone = false; };   // st: 0 still, 1 walking, 2 turning
struct Actor {
    std::string name; int line = 0, team = 1, type = 0, nth = 1, form = -1, count = 0, armour = -1; bool placed = false, turned_set = false; float pf = 0, pr = 0, pdeg = 0, space = 0;
    std::vector<Step> steps; void* squad = nullptr; V3 start{}, dir{}; int regiment = 0; std::vector<Man> men; std::vector<int> order;
    int next = 0, body = -1; double body_t = 0; std::vector<std::pair<double, std::pair<int, int>>> deaths; bool over = false, wiped = false;
};
struct Script {
    int reps = 1, load = 0, armour = 2, limit = 80; bool hero = true, freeze = false, push = false, corpses = true, has_origin = false, cam = false;
    float gap = 1, maxt = 120, ox = 0, oz = 0, odeg = 0, camv[5] = {}; std::vector<Actor> actors;
};
static Script g_s;
static std::string low(std::string s) {
    for (char& c : s) c = (char)tolower((unsigned char)c);
    while (!s.empty() && isspace((unsigned char)s.back())) s.pop_back();
    size_t i = 0; while (i < s.size() && isspace((unsigned char)s[i])) ++i;
    return s.substr(i);
}
static std::vector<std::string> words(const std::string& s) { std::vector<std::string> v; std::string w; for (char c : s + " ") if (isspace((unsigned char)c) || c == ',') { if (!w.empty()) v.push_back(w); w.clear(); } else w += c; return v; }
static bool num(const std::string& s, float* f) { if (s.empty()) return false; char* e; *f = strtof(s.c_str(), &e); return !*e && std::isfinite(*f); }
static int armour_of(const std::string& v) { return v == "nao" ? 0 : v == "invencivel" ? 1 : v == "blindado" ? 2 : -1; }
static std::string parse_step(const std::string& s, int line, Step* o) {
    std::vector<std::string> w = words(s); size_t i = 0; o->line = line;
    if (w.size() > 2 && w[w.size() - 2] == "como") { o->label = w.back(); w.resize(w.size() - 2); }
    if (w[0].rfind("t=", 0) == 0) { o->trig = T_TIME; if (!num(w[0].substr(2), &o->t) || o->t < 0) return "hora invalida '" + w[0] + "'"; i = 1; }
    else if (w[0] == "apos") { if (w.size() < 3) return "apos precisa de um nome e de uma acao"; o->trig = T_AFTER; o->ref = w[1]; i = 2; }
    else if (w[0] == "chega") {
        if (w.size() < 5 || !num(w[2], &o->tf) || !num(w[3], &o->tr)) return "uso: chega ATOR frente direita [raio R] acao";
        o->trig = T_REACH; o->ref = w[1]; i = 4; if (w[i] == "raio") { if (w.size() < 7 || !num(w[5], &o->rad) || o->rad <= 0) return "raio invalido"; i = 6; }
    }
    if (i >= w.size()) return "falta a acao";
    o->act = -1; for (int a = 0; a < 5; ++a) if (w[i] == kAct[a]) o->act = a;
    if (o->act < 0) return "acao desconhecida '" + w[i] + "'";
    const std::vector<std::string> p(w.begin() + i + 1, w.end());
    if (o->act == S_WALK || o->act == S_RUN) { if (p.empty() || p.size() > 2 || !num(p[0], &o->a) || (p.size() == 2 && !num(p[1], &o->b))) return std::string("uso: ") + kAct[o->act] + " frente [direita]"; }
    else if (o->act == S_LOOK || o->act == S_WAIT) { if (p.size() != 1 || !num(p[0], &o->a) || (o->act == S_WAIT && o->a < 0)) return std::string("uso: ") + kAct[o->act] + " numero"; }
    else {
        o->a = -1;   // all of them
        for (size_t k = 0; k < p.size(); ++k) {
            float f; if (p[k] == "todos") o->a = -1;
            else if (p[k] == "em") { if (++k >= p.size() || !num(p[k], &o->over) || o->over < 0) return "uso: morre N em segundos"; }
            else if (num(p[k], &f)) { if (f < 1 || f != floorf(f)) return "quantidade invalida em morre"; o->a = f; }
            else if (p[k].find("death") != std::string::npos && p[k].size() <= 22) o->anim = p[k]; else return "'" + p[k] + "' nao serve em morre";
        }
    }
    return "";
}
static int actor_index(const std::string& n) { for (size_t i = 0; i < g_s.actors.size(); ++i) if (g_s.actors[i].name == n) return (int)i; return -1; }
static std::string check_links() {   // unknown names and circles, before anything moves
    std::map<std::string, std::pair<int, int>> lab;
    for (size_t a = 0; a < g_s.actors.size(); ++a) for (size_t i = 0; i < g_s.actors[a].steps.size(); ++i) {
        const Step& s = g_s.actors[a].steps[i]; if (s.label.empty()) continue;
        if (lab.count(s.label)) return "linha " + std::to_string(s.line) + ": o nome '" + s.label + "' ja foi usado"; lab[s.label] = {(int)a, (int)i};
    }
    for (Actor& a : g_s.actors) for (Step& s : a.steps) {
        if (s.trig == T_AFTER && !lab.count(s.ref)) return "linha " + std::to_string(s.line) + ": apos '" + s.ref + "': nenhuma instrucao tem esse nome";
        if (s.trig == T_REACH && (s.refactor = actor_index(s.ref)) < 0) return "linha " + std::to_string(s.line) + ": chega '" + s.ref + "': ator desconhecido";
    }
    for (size_t a = 0; a < g_s.actors.size(); ++a) for (size_t i = 0; i < g_s.actors[a].steps.size(); ++i) {   // does (a, i) wait, in the end, for itself?
        std::vector<std::pair<int, int>> st{{(int)a, (int)i}}; std::unordered_set<int> seen;
        while (!st.empty()) {
            const auto c = st.back(); st.pop_back(); const Step& s = g_s.actors[c.first].steps[c.second]; std::vector<std::pair<int, int>> dep;
            if (c.second > 0) dep.push_back({c.first, c.second - 1});
            if (s.trig == T_AFTER) dep.push_back(lab[s.ref]);
            for (auto& d : dep) {
                if (d == std::make_pair((int)a, (int)i)) return "linha " + std::to_string(g_s.actors[a].steps[i].line) + ": os gatilhos 'apos' esperam um pelo outro";
                if (seen.insert(d.first * 10000 + d.second).second) st.push_back(d);
            }
        }
    }
    return "";
}
static bool load_script(std::string* err) {
    g_s = Script(); FILE* f = fopen(script_path().c_str(), "rb"); char line[512]; int n = 0, cur = -1;   // cur: -1 [cena], >= 0 actor
    if (!f) { *err = "cena_g172.ini nao encontrada"; return false; }
    while (err->empty() && fgets(line, sizeof line, f)) {
        ++n; std::string s = line; if (s.rfind("\xEF\xBB\xBF", 0) == 0) s.erase(0, 3);
        s = low(s.substr(0, s.find_first_of("#;"))); if (s.empty()) continue;
        if (s[0] == '[') {
            const std::vector<std::string> w = words(s.substr(1, s.find(']') == std::string::npos ? std::string::npos : s.find(']') - 1));
            if (w.size() == 1 && w[0] == "cena") cur = -1;
            else if (w.size() == 2 && w[0] == "ator") { if (actor_index(w[1]) >= 0) { *err = "ator repetido " + w[1]; break; } g_s.actors.emplace_back(); g_s.actors.back().name = w[1]; g_s.actors.back().line = n; cur = (int)g_s.actors.size() - 1; }
            else *err = "secao desconhecida";
            continue;
        }
        const size_t e = s.find('='); const bool timed = s.rfind("t=", 0) == 0; float x[5] = {};
        if (e == std::string::npos || timed) { if (cur < 0) { *err = "instrucao fora de um [ator]"; break; } Step st; *err = parse_step(s, n, &st); if (err->empty()) g_s.actors[cur].steps.push_back(st); continue; }
        const std::string k = low(s.substr(0, e)), v = low(s.substr(e + 1)); const std::vector<std::string> w = words(v); const bool yes = v == "sim"; int nn = 0;
        while (nn < (int)w.size() && nn < 5 && num(w[nn], &x[nn])) ++nn;
        const bool all = nn == (int)w.size(), yn = v == "sim" || v == "nao"; bool good = true;
        if (cur < 0) {
            if (k == "protecao") good = (g_s.armour = armour_of(v)) >= 0;
            else if (k == "nobleman_invencivel") { good = yn; g_s.hero = yes; }
            else if (k == "fora_do_roteiro") { good = v == "ia" || v == "parado"; g_s.freeze = v == "parado"; }
            else if (k == "empurrao") { good = yn; g_s.push = yes; }
            else if (k == "corpos") { good = v == "ficam" || v == "somem"; g_s.corpses = v == "ficam"; }
            else if (k == "limite_atores") { good = all && nn == 1 && x[0] >= 1; g_s.limit = (int)x[0]; }
            else if (k == "origem") { if (v != "nobleman") { good = all && nn == 3; g_s.has_origin = true; g_s.ox = x[0]; g_s.oz = x[1]; g_s.odeg = x[2]; } }
            else if (k == "duracao_max") { good = all && nn == 1 && x[0] > 0; g_s.maxt = x[0]; }
            else if (k == "repeticoes") { good = all && nn == 1; g_s.reps = (int)x[0]; }
            else if (k == "intervalo") { good = all && nn == 1; g_s.gap = x[0]; }
            else if (k == "carga") { good = all && nn == 1; g_s.load = (int)x[0]; }
            else if (k == "camera_teste") { good = all && nn == 5; g_s.cam = good; memcpy(g_s.camv, x, sizeof x); }   // measurement only: forward, right, height, turn, tilt
            else { *err = "chave desconhecida " + k; break; }
        } else {
            Actor& a = g_s.actors[cur];
            if (k == "tropa") {
                good = w.size() >= 2 && w.size() <= 3 && (w[0] == "aliados" || w[0] == "inimigos"); if (good) { a.team = w[0] == "inimigos" ? 2 : 1; a.type = g171_troop_id(w[1]); if (!a.type) { *err = "tropa desconhecida " + w[1]; break; } }
                if (good && w.size() == 3) { good = num(w[2], &x[0]) && x[0] >= 1; a.nth = (int)x[0]; }
            }
            else if (k == "posicao") { good = all && nn == 2; a.placed = good; a.pf = x[0]; a.pr = x[1]; }
            else if (k == "direcao") { good = all && nn == 1; a.turned_set = good; a.pdeg = x[0]; }
            else if (k == "formacao") { good = false; for (int i = 0; i < 4; ++i) if (v == kForm[i]) { a.form = i; good = true; } }
            else if (k == "espaco") { good = all && nn == 1 && x[0] > 0; a.space = x[0]; }
            else if (k == "soldados") { good = all && nn == 1 && x[0] >= 1 && x[0] <= 200; a.count = (int)x[0]; }
            else if (k == "protecao") good = (a.armour = armour_of(v)) >= 0;
            else { *err = "chave desconhecida " + k; break; }
        }
        if (!good) *err = "valor invalido em " + k;
    }
    fclose(f);
    if (!err->empty()) { *err = "linha " + std::to_string(n) + ": " + *err; return false; }
    if (g_s.actors.empty()) { *err = "nenhum [ator]"; return false; }
    for (Actor& a : g_s.actors) { if (!a.type) { *err = "o ator " + a.name + " nao tem 'tropa'"; return false; } if (a.armour < 0) a.armour = g_s.armour; }
    *err = check_links(); return err->empty();
}

// ---- scene state (game thread only)
static bool g_on = false, g_run = false, g_dying = false;
static void *g_env = nullptr, *g_hero = nullptr, *g_player = nullptr;   // g_player: the squad of the Nobleman, never frozen
static int g_take = 0, g_frames = 0, g_ndmg = 0, g_nacc = 0, g_total = 0, g_squadups = 0;
static V3 g_org, g_odir; static double g_t = 0, g_r0 = 0, g_pause = 0, g_reset_ms = 0, g_ended = 0;
static float g_limits[2], g_dev_worst = 0, g_drift = 0; static std::string g_drifter;
static std::unordered_map<void*, std::pair<int, int>> g_who;             // soldier -> actor, place
static std::unordered_map<void*, int> g_asq;                              // squad -> actor
static std::vector<std::string> g_sounds, g_ev, g_evref; static std::vector<int> g_delayed;
static std::vector<std::vector<V3>> g_tr, g_ref; static std::vector<double> g_resets; static size_t g_mem0 = 0;

static void title(const std::string& s) { if (HWND w = (HWND)platform_window()) SetWindowTextA(w, ("Noblemen: 1896 [TRAILER]" + (s.empty() ? s : " - " + s)).c_str()); }
static int count_list(uint8_t* head) { int n = 0; for (uint8_t* p = at<uint8_t*>(head, 8); p && p != head && n < 100000; p = at<uint8_t*>(p, 8)) ++n; return n; }
static bool in_list(uint8_t* head, void* o) { for (uint8_t* n = at<uint8_t*>(head, 8); n && n != head; n = at<uint8_t*>(n, 8)) if (at<void*>(n, 0x10) == o) return true; return false; }
static void event(const char* fmt, ...) {
    char b[260]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); char c[300]; snprintf(c, sizeof c, "t=%.3f %s", g_t, b); g_ev.push_back(c);
    if (g_take <= 3) slog("G17.2 take %d %s", g_take, c);
}
static bool alive(const Man& k) { return k.m && !k.gone && !dead(k.m); }
static int living(const Actor& a) { int n = 0; for (auto& k : a.men) n += alive(k); return n; }
static V3 centre(const Actor& a) { V3 s{}; int n = 0; for (auto& k : a.men) if (alive(k)) { const V3 p = pos(k.m); s.x += p.x; s.z += p.z; ++n; } return n ? V3{s.x / n, 0, s.z / n} : V3{1e9f, 0, 1e9f}; }
static V3 anchor(const Actor& a) { V3 s{}; int n = 0; for (auto& k : a.men) if (alive(k)) { const V3 p = local(pos(k.m), a.dir, -k.off_f, -k.off_r); s.x += p.x; s.z += p.z; ++n; } return n ? V3{s.x / n, 0, s.z / n} : V3{1e9f, 0, 1e9f}; }   // where the centre would be with nobody missing
static bool ours(void* m) { return g_on && g_who.count(m); }
static bool frozen(void* m) { if (!g_on || !g_s.freeze) return false; void* s = squad_of(m); return s && s != g_player && !g_asq.count(s); }

// ---- hooks
static SYSV void h_squad(void* s) {
    if (g_on && (g_asq.count(s) || (g_s.freeze && s != g_player))) return;   // nobody but the script commands these squads; no replacements either
    if (g_on) ++g_squadups;
    o_squad(s);
}
static SYSV void h_model(void* m) {   // the soldier's own update reads the orders of its squad (target, range, way points, melee): an actor finds none
    void* sq; if (!g_on || !(sq = squad_of(m)) || !(ours(m) || frozen(m))) { o_model(m); return; }
    uint8_t* q = (uint8_t*)sq; void* tgt = at<void*>(q, 0x858); const uint8_t b[3] = {q[0x6a4], q[0x6a5], q[0x6aa]}; const int64_t way = at<int64_t>(q, 0x8f8);
    at<void*>(q, 0x858) = nullptr; q[0x6a4] = q[0x6a5] = q[0x6aa] = 0; at<int64_t>(q, 0x8f8) = 0;
    o_model(m);
    at<void*>(q, 0x858) = tgt && in_list(p_squads, tgt) ? tgt : nullptr; q[0x6a4] = b[0]; q[0x6a5] = b[1]; q[0x6aa] = b[2]; at<int64_t>(q, 0x8f8) = way;
}
static SYSV void h_push(void* m) { if (!(g_on && !g_s.push && ours(m))) o_push(m); }   // where the soldier steps aside for others; its switch (+0x997) is written again by every update
static SYSV bool h_can(void* m) { return g_on && (ours(m) || frozen(m)) ? false : o_can(m); }
static SYSV int h_use(void* m) { return g_on && (ours(m) || frozen(m)) ? 0 : o_use(m); }
static SYSV int h_ai(void* m, void* ai) { return g_on && (ours(m) || frozen(m)) ? 0 : o_ai(m, ai); }
static SYSV int h_annih(void* e, bool b) { return g_on ? 0 : o_annih(e, b); }
static SYSV int h_dmg(void* m, float d, int k, float p) { const int r = o_dmg(m, d, k, p); if (ours(m)) { ++g_ndmg; g_nacc += r & 1; } return r; }
static bool note_sound(const void* name, float x, float z, float delay) {
    if (!g_on) return false;
    bool mine = g_dying; if (!mine) for (auto& q : g_who) { const V3 p = pos(q.first); if (fabsf(p.x - x) < 25 && fabsf(p.z - z) < 25) { mine = true; break; } }
    if (!mine) return false;
    const std::string n = rs(name); if (n.empty()) return false;
    bool seen = false; for (auto& s : g_sounds) if (s == n) seen = true;
    if (!seen) { g_sounds.push_back(n); if (g_take <= 3) slog("G17.2 sound t=%.3f '%s'%s delay=%.2f", g_t, n.c_str(), g_dying ? " (inside die)" : "", delay); }
    return true;
}
static SYSV void* h_play(const void* n, float x, float y, float z, bool l, float a, float b) { note_sound(n, x, z, 0); return o_play(n, x, y, z, l, a, b); }
static SYSV int h_playd(float d, const void* n, float x, float y, float z, bool l, float a, float b) { const bool mine = note_sound(n, x, z, d); const int id = o_playd(d, n, x, y, z, l, a, b); if (mine && id >= 0) g_delayed.push_back(id); return id; }

struct Seed {   // the game's "synchronised" random numbers: a fixed seed inside our own calls, the battle's sequence untouched outside
    int s, n; uint8_t c[24];
    Seed(int k) { s = *p_seed; n = *p_ncalls; memcpy(c, p_csrand, 24); f_srand(1896 + k); }
    ~Seed() { memcpy(p_csrand, c, 24); *p_seed = s; *p_ncalls = n; }
};
static void squad_prune(void* s) {   // entries left empty by deleted soldiers
    uint8_t* head = (uint8_t*)s + 0x8b8;
    for (uint8_t* n = at<uint8_t*>(head, 8); n != head;) {
        uint8_t* nx = at<uint8_t*>(n, 8);
        if (!at<void*>(n, 0x10)) { uint8_t* pv = at<uint8_t*>(n, 0); at<uint8_t*>(pv, 8) = nx; at<uint8_t*>(nx, 0) = pv; --at<int64_t>(head, 0x10); f_del(n); }
        n = nx;
    }
}
static void stats(const char* what) {
    PROCESS_MEMORY_COUNTERS_EX m{}; GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&m, sizeof m); if (!g_mem0) g_mem0 = m.PrivateUsage;
    int o[4], fx = 0; for (int i = 0; i < 4; ++i) o[i] = at<int>(p_objs[i], 0x138);
    for (uint8_t* e = (uint8_t*)*p_fx; e; e = at<uint8_t*>(e, 0x770)) ++fx;
    long long ent = 0; for (auto& a : g_s.actors) if (a.squad) ent += at<int64_t>(a.squad, 0x8c8);
    slog("G17.2 objects %s take %d: models %d other %d display %d all %lld effects %d projectiles %d squad entries %lld private %.1f MB (%+.1f)", what, g_take, o[1], o[0], o[3],
         (long long)at<int64_t>(p_all, 0x10), fx, count_list(p_proj + 0x128), ent, m.PrivateUsage / 1048576.0, ((double)m.PrivateUsage - (double)g_mem0) / 1048576.0);
}
struct Probe { uint8_t go, walk, reload, path; int st, act, lock1, lock2; float stun, slow, near_, speed; int nid, nteam; };   // why a soldier is not where he was in take 1
static std::vector<std::vector<Probe>> g_pr, g_prref;
static Probe probe(const Man& k) {
    Probe p{}; if (!k.m || k.gone) return p; void* m = k.m; void* mv = move_of(m); void* w = at<void*>(m, 0xfb8);
    p.go = vf<F_b>(mv, 0x2e0)(mv); p.walk = vf<F_b>(m, 0x10c0)(m); p.path = vf<F_b>(mv, 0x3f8)(mv); p.reload = w && vf<F_b>(w, 0x4c0)(w);
    p.st = at<int>(m, 0x9bc); p.act = at<int>(m, 0x950); p.lock1 = at<int>(m, 0x838); p.lock2 = at<int>(m, 0x9f8); p.stun = at<float>(m, 0xba4); p.slow = at<float>(m, 0xba8); p.speed = at<float>(m, 0xbac); p.near_ = 1e9f;
    for (uint8_t* e = at<uint8_t*>(p_models + 0x128, 8); e != p_models + 0x128; e = at<uint8_t*>(e, 8)) { void* o = at<void*>(e, 0x10); if (!o || o == m || dead(o)) continue; const float d = dist(pos(o), pos(m)) - radius(o) - radius(m); if (d < p.near_) p.near_ = d, p.nid = at<int>(o, 0x9ac), p.nteam = ours(o) ? 9 : at<int>(o, 0x9c0); }
    return p;
}
static std::string say(const Probe& p) { char b[300]; snprintf(b, sizeof b, "canmove %d walking %d path %d reload %d state %d act %d lock %d/%d stun %.2f slow %.2f/%.2f nearest #%d side %d gap %.1f", p.go, p.walk, p.path, p.reload, p.st, p.act, p.lock1, p.lock2, p.stun, p.slow, p.speed, p.nid, p.nteam, p.near_); return b; }
static bool passing_effect(uint8_t* e) {   // blood, smoke, sparks, explosions, muzzle flashes; never weather, fire or the sun
    const uint64_t v = (uint64_t)(*(uint8_t**)e - GB);
    static const uint64_t k[][2] = {{0x157d318, 0x157f5b0}, {0x1583068, 0x158dc70}, {0x158e860, 0x1590ab8}, {0x1593bb0, 0x1594758}, {0x1598110, 0x1598cb8}, {0x159a390, 0x159af48}, {0x162eb10, 0x162f678}};
    for (auto& r : k) if (v >= r[0] && v < r[1]) return true;
    return false;
}
static void clear_field() {
    int np = 0, nf = 0; std::string left, after; std::vector<void*> pr;
    for (uint8_t* n = at<uint8_t*>(p_proj + 0x128, 8); n && n != p_proj + 0x128; n = at<uint8_t*>(n, 8)) if (void* o = at<void*>(n, 0x10)) pr.push_back(o);
    for (void* o : pr) if (in_list(p_proj + 0x128, o)) { vf<F_vb>(o, 0x10)(o, true); ++np; }
    for (uint8_t* e = (uint8_t*)*p_fx; e; e = at<uint8_t*>(e, 0x770)) if (passing_effect(e)) { f_clearp(e); ++nf; }
    for (int id : g_delayed) f_killd(id);                                    // explosions and narrator still waiting for their moment
    for (auto& s : g_sounds) { const Str n = mk(s); if (!f_isplaying(&n, false)) continue; left += " " + s; f_stop(&n); if (f_isplaying(&n, false)) after += " " + s; }
    if (g_take <= 3 || !after.empty()) slog("G17.2 cleared: projectiles %d, effects %d, waiting sounds cancelled %d, sounds cut:%s%s%s", np, nf, (int)g_delayed.size(), left.empty() ? " none" : left.c_str(), after.empty() ? "" : " | NOT STOPPED:", after.c_str());
    g_sounds.clear(); g_delayed.clear();
}
static void calm(void* m) { vf<F_vp>(m, 0xef8)(m, nullptr); vf<F_vb>(m, 0xe88)(m, false); vf<F_vb>(m, 0x1598)(m, false); void* mv = move_of(m); vf<F_vb>(mv, 0x400)(mv, false); }   // no target, no shot, rifle down, no path
static void refresh() {   // which of our soldiers still exist: one walk of the game's list; an address used again has another number
    std::unordered_map<void*, int> live; for (uint8_t* n = at<uint8_t*>(p_models + 0x128, 8); n && n != p_models + 0x128; n = at<uint8_t*>(n, 8)) if (void* o = at<void*>(n, 0x10)) if (g_who.count(o)) live[o] = at<int>(o, 0x9ac);
    for (auto& a : g_s.actors) for (auto& k : a.men) if (k.m && !k.gone) { auto it = live.find(k.m); if (it == live.end() || it->second != k.id) { k.gone = true; g_who.erase(k.m); } }
}
static void drop_men(Actor& a) { for (auto& k : a.men) { if (k.m && !k.gone) { g_who.erase(k.m); vf<F_vb>(k.m, 0x10)(k.m, true); } k.m = nullptr; k.gone = false; } }
static void end_scene(const char* why, bool touch) {
    if (!g_on) return;
    if (touch) {
        refresh();
        for (auto& a : g_s.actors) for (auto& k : a.men) if (k.m && !k.gone) {
            if (dead(k.m)) { if (g_s.corpses) { g_who.erase(k.m); vf<F_vb>(k.m, 0x10)(k.m, true); k.m = nullptr; } continue; }   // the game would never remove a body we asked it to keep
            if (a.armour == 1) vf<F_inv>(k.m, 0xd58)(k.m, false, 0.f, false);
            if (a.armour == 2) { hpmax(k.m) = k.hp0; hp(k.m) = k.hp0; }
            at<uint8_t>(k.m, 0x997) = 1; at<uint8_t>(k.m, 0x985) = 1;
        }
        for (auto& a : g_s.actors) if (a.squad) squad_prune(a.squad);
        if (g_s.hero && g_hero) vf<F_inv>(g_hero, 0xd58)(g_hero, false, 0.f, false);
    }
    g_on = g_run = false; *p_lim = g_limits[0]; *p_sud = g_limits[1]; g_who.clear(); g_asq.clear(); for (auto& a : g_s.actors) a.men.clear();
    slog("G17.2 SCENE OFF (%s) after %d takes: the squads go back to the game", why, g_take); title("");
}
static void shape(Actor& a, int n, float r) {   // places in the formation, centred on the start point
    const float s = a.space > 0 ? a.space : fmaxf(26.f, r * 2.4f); a.space = s; const int cols = a.form == F_LINE ? (n < 10 ? n : 10) : a.form == F_COLUMN ? 2 : (int)ceilf(sqrtf(n * 1.5f)), rows = (n + cols - 1) / cols;
    for (int i = 0; i < n; ++i) { const int row = i / cols, in = row == rows - 1 ? n - row * cols : cols; a.men[i].off_r = (i % cols - (in - 1) * 0.5f) * s; a.men[i].off_f = ((rows - 1) * 0.5f - row) * s; }
}
static bool restart(const char* why) {
    const double t0 = now_s(); refresh(); clear_field(); int k0 = 0;
    for (auto& a : g_s.actors) {
        if (!in_list(p_squads, a.squad)) { end_scene("a squad no longer exists", false); return false; }
        drop_men(a); squad_prune(a.squad); at<int>(a.squad, 0x6d0) = a.regiment;
    }
    const double t1 = now_s();
    for (size_t ai = 0; ai < g_s.actors.size(); ++ai) {
        Actor& a = g_s.actors[ai]; float moved = 0; int nmoved = 0;
        for (size_t i = 0; i < a.men.size(); ++i, ++k0) {
            Man& k = a.men[i]; { Seed s(k0); vf<F_vb>(a.squad, 0x958)(a.squad, false); }      // Squad::addUnit, as the game does for a respawn
            void* m = at<void*>(at<uint8_t*>((uint8_t*)a.squad + 0x8b8, 0), 0x10);               // the new one is the last entry
            if (!m) { end_scene("the game did not create a soldier", true); return false; }
            k.m = m; k.id = at<int>(m, 0x9ac); k.gone = false; k.st = 0; g_who[m] = {(int)ai, (int)i}; void* mv = move_of(m); at<void*>(mv, 0x240) = *p_nav;
            const V3 h = local(a.start, a.dir, k.off_f, k.off_r); f_moveto(m, h.x, h.y, h.z); vf<F_v>(m, 0x1348)(m);                        // off a rock or the edge of the map: the game's own correction
            k.home = pos(m); const float d = dist(k.home, h); if (d > 2) { ++nmoved; moved = fmaxf(moved, d); }
            vf<F_along>(m, 0x280)(m, a.dir); if (a.dir.x * facing(m).x + a.dir.z * facing(m).z < 0) vf<F_along>(m, 0x280)(m, V3{-a.dir.x, 0, -a.dir.z});
            calm(m); if (a.armour == 1) vf<F_inv>(m, 0xd58)(m, true, 0.f, false);
            k.hp0 = hpmax(m);
            if (g_s.corpses) at<uint8_t>(m, 0x985) = 0, at<uint8_t>(m, 0x987) = 0;               // the game's own switches: the body is not removed after the death
        }
        for (Step& s : a.steps) s.begun = s.ended = s.fired = false;
        a.next = 0; a.body = -1; a.deaths.clear(); a.over = a.wiped = false;
        if (nmoved && g_take < 1) slog("G17.2 WARNING %s: %d of %d places are not free ground; moved up to %.0f units", a.name.c_str(), nmoved, (int)a.men.size(), moved);
    }
    const double t2 = now_s(); g_reset_ms = (t2 - t0) * 1000; g_resets.push_back(g_reset_ms); ++g_take; g_t = g_pause = 0; g_frames = g_ndmg = g_nacc = g_squadups = 0; g_drift = 0; g_drifter = "-"; for (auto& a : g_s.actors) for (auto& k : a.men) k.resting = false; g_tr.clear(); g_pr.clear(); g_ev.clear(); g_run = true; g_r0 = now_s();
    slog("G17.2 take %d (%s): %d actors in %d squads, restart took %.2f ms (cleaning %.2f, creating %.2f)", g_take, why, g_total, (int)g_s.actors.size(), g_reset_ms, (t1 - t0) * 1000, (t2 - t1) * 1000);
    title("SCENE PLAYING, TAKE " + std::to_string(g_take)); return true;
}
static void add_load(int n) {   // artificial load: more soldiers with AI in the squads outside of the script
    std::vector<void*> sq;
    for (uint8_t* q = at<uint8_t*>(p_squads, 8); q != p_squads; q = at<uint8_t*>(q, 8)) { void* s = at<void*>(q, 0x10); if (s && !g_asq.count(s) && at<int>(s, 0x6d8) > 1) sq.push_back(s); }
    if (sq.empty()) { slog("G17.2 load: no squad with more than one soldier outside of the script"); return; }
    for (int i = 0; i < n; ++i) vf<F_vb>(sq[i % sq.size()], 0x958)(sq[i % sq.size()], true);
    slog("G17.2 load: %d soldiers added to %d squads", n, (int)sq.size());
}
static void begin(void* env) {
    std::string err;
    if (!load_script(&err)) { slog("G17.2 ERROR in %s: %s", script_path().c_str(), err.c_str()); title("SCENE ERROR: " + err); return; }
    if (*p_finished) { slog("G17.2 refused: the battle has ended"); return; }
    g_hero = at<void*>(env, 0x8d0); g_player = g_hero ? squad_of(g_hero) : nullptr; if (!g_hero) { slog("G17.2 refused: no Nobleman"); return; }
    g_org = pos(g_hero); g_odir = facing(g_hero); if (g_s.has_origin) { g_org.x = g_s.ox; g_org.z = g_s.oz; g_odir = turned({0, 0, 1}, g_s.odeg); }
    g_who.clear(); g_asq.clear(); g_total = 0;
    for (size_t ai = 0; ai < g_s.actors.size() && err.empty(); ++ai) {
        Actor& a = g_s.actors[ai]; int n = 0, have = 0;
        for (uint8_t* q = at<uint8_t*>(p_squads, 8); q != p_squads && !a.squad; q = at<uint8_t*>(q, 8)) {
            void* s = at<void*>(q, 0x10); if (s && s != g_player && at<int>(s, 0x6cc) == a.team && type_of(s) == a.type && ++n == a.nth) a.squad = s;
        }
        if (!a.squad) { err = "o ator " + a.name + " pede o esquadrao " + std::to_string(a.nth) + " desse tipo, e ha " + std::to_string(n) + " em campo"; break; }
        if (g_asq.count(a.squad)) { err = "dois atores usam o mesmo esquadrao (" + a.name + ")"; break; }
        g_asq[a.squad] = (int)ai; a.regiment = at<int>(a.squad, 0x6d0); V3 c{}; float r = 10; std::vector<V3> was; void* lead = nullptr;
        uint8_t* h = (uint8_t*)a.squad + 0x8b8;
        for (uint8_t* e = at<uint8_t*>(h, 8); e != h; e = at<uint8_t*>(e, 8)) { void* m = at<void*>(e, 0x10); if (!m) continue; Man k; k.m = m; k.id = at<int>(m, 0x9ac); a.men.push_back(k); if (dead(m)) continue; if (!lead) lead = m; ++have; const V3 p = pos(m); was.push_back(p); c.x += p.x; c.z += p.z; r = radius(m); }
        if (!have && !a.placed) { err = "o esquadrao do ator " + a.name + " ja morreu; de a ele uma 'posicao'"; break; }
        a.start = have ? V3{c.x / have, pos(lead).y, c.z / have} : g_org; a.dir = have ? facing(lead) : g_odir;
        if (a.placed) { const V3 q = local(g_org, g_odir, a.pf, a.pr); a.start.x = q.x; a.start.z = q.z; a.dir = g_odir; if (!have) a.start.y = g_org.y; }
        if (a.turned_set) a.dir = turned(g_odir, a.pdeg);
        const int want = a.count ? a.count : have ? have : 1; if (a.form < 0) a.form = a.placed || a.count ? F_BLOCK : F_GAME;
        for (auto& k : a.men) { g_who[k.m] = {(int)ai, 0}; }
        std::vector<Man> old; old.swap(a.men); for (auto& k : old) { g_who.erase(k.m); vf<F_vb>(k.m, 0x10)(k.m, true); }                     // the first take is made like all the others
        a.men.resize(want);
        if (a.form == F_GAME && want == (int)was.size()) for (int i = 0; i < want; ++i) { const float x = was[i].x - a.start.x, z = was[i].z - a.start.z; a.men[i].off_f = x * a.dir.x + z * a.dir.z; a.men[i].off_r = -x * a.dir.z + z * a.dir.x; }
        else { if (a.form == F_GAME) a.form = F_BLOCK; shape(a, want, r); }
        a.order.clear(); int st = want > 3 ? want / 2 + 1 : 1; std::vector<bool> used(want); for (int i = 0, j = 0; i < want; ++i, j = (j + st) % want) { while (used[j]) j = (j + 1) % want; used[j] = true; a.order.push_back(j); }   // who dies first: spread over the formation, always the same
        g_total += want;
        slog("G17.2 actor %s: squad %d of type %d side %d, %d soldiers (%d in the field), formation %s space %.0f radius %.0f, start (%.1f, %.1f) direction (%.3f, %.3f), protection %s, %d instructions", a.name.c_str(), a.nth, a.type, a.team, want, have, kForm[a.form], a.space, r,
             a.start.x, a.start.z, a.dir.x, a.dir.z, a.armour == 1 ? "invincible" : a.armour == 2 ? "health refilled" : "none", (int)a.steps.size());
        if (a.form != F_GAME && a.space < r * 2) slog("G17.2 WARNING %s: %.0f units between soldiers of radius %.0f: bodies overlap", a.name.c_str(), a.space, r);
    }
    if (!err.empty()) { slog("G17.2 ERROR: %s", err.c_str()); title("SCENE ERROR: " + err); g_who.clear(); g_asq.clear(); return; }
    g_limits[0] = *p_lim; g_limits[1] = *p_sud; *p_lim = *p_sud = 0; g_take = 0; g_mem0 = 0; g_resets.clear(); g_ref.clear(); g_evref.clear(); g_dev_worst = 0; g_sounds.clear(); g_delayed.clear(); g_on = true;
    if (g_s.hero) vf<F_inv>(g_hero, 0xd58)(g_hero, true, 0.f, false);
    float deg = atan2f(-g_odir.x, g_odir.z) * 57.29578f;
    slog("G17.2 SCENE ON: %d actors in %d squads; origin = %.1f %.1f %.1f (put this in 'origem' to fix the place); outside of the script: %s; pushing %s; bodies %s; time limits %.0f+%.0f s off; %d takes", g_total, (int)g_s.actors.size(), g_org.x, g_org.z, deg,
         g_s.freeze ? "still" : "AI", g_s.push ? "as in the game" : "off", g_s.corpses ? "stay" : "as in the game", g_limits[0], g_limits[1], g_s.reps);
    if (g_total > g_s.limit) slog("G17.2 WARNING: %d actors, above limite_atores = %d: the drawing may become slow; nothing is refused", g_total, g_s.limit);
    for (size_t a = 0; a < g_s.actors.size(); ++a) for (size_t b = a + 1; b < g_s.actors.size(); ++b) {   // squads that begin on top of each other
        float best = 1e9f; for (auto& x : g_s.actors[a].men) for (auto& y : g_s.actors[b].men) best = fminf(best, dist(local(g_s.actors[a].start, g_s.actors[a].dir, x.off_f, x.off_r), local(g_s.actors[b].start, g_s.actors[b].dir, y.off_f, y.off_r)));
        if (best < 20) slog("G17.2 WARNING: %s and %s begin %.0f units from each other: bodies overlap", g_s.actors[a].name.c_str(), g_s.actors[b].name.c_str(), best);
    }
    if (g_s.load > 0) add_load(g_s.load);
    if (g_s.freeze) { int n = 0; for (uint8_t* e = at<uint8_t*>(p_models + 0x128, 8); e != p_models + 0x128; e = at<uint8_t*>(e, 8)) { void* m = at<void*>(e, 0x10); const uint64_t v = m ? (uint64_t)(*(uint8_t**)m - GB) : 0; if (v == 0x16a5a48 && !dead(m) && frozen(m)) { calm(m); ++n; } } slog("G17.2 %d soldiers outside of the script stand still", n); }
    if (restart("F6")) stats("start");
}
static void finish_take(const char* why) {
    g_run = false; const double real = now_s() - g_r0 - g_pause; float dev = 0; int bad = 0, left = 0;
    if (g_take == 1) { g_ref = g_tr; g_evref = g_ev; g_prref = g_pr; }
    { int said = 0; const size_t nm = g_tr.empty() ? 0 : g_tr[0].size(); for (size_t j = 0; j < nm && said < 4; ++j) for (size_t i = 0; i < g_tr.size() && i < g_ref.size(); ++i) if (dist(g_tr[i][j], g_ref[i][j]) > 0.5f) {
        ++said; std::string who; size_t c = j; for (auto& a : g_s.actors) { if (c < a.men.size()) { who = a.name + " soldier " + std::to_string(c + 1); break; } c -= a.men.size(); }
        for (size_t q = i ? i - 1 : 0; q < i + 3 && q < g_tr.size() && q < g_ref.size(); ++q) slog("G17.2 DIFF take %d t=%.1f %s: (%.1f, %.1f) here, (%.1f, %.1f) in take 1 | here %s | take 1 %s", g_take, (q + 1) * 0.1, who.c_str(), g_tr[q][j].x, g_tr[q][j].z, g_ref[q][j].x, g_ref[q][j].z, say(g_pr[q][j]).c_str(), say(g_prref[q][j]).c_str());
        break; } }
    for (size_t i = 0; i < g_tr.size() && i < g_ref.size(); ++i) for (size_t j = 0; j < g_tr[i].size() && j < g_ref[i].size(); ++j) dev = fmaxf(dev, dist(g_tr[i][j], g_ref[i][j]));
    for (size_t i = 0; i < g_ev.size() || i < g_evref.size(); ++i) if (i >= g_ev.size() || i >= g_evref.size() || g_ev[i] != g_evref[i]) ++bad;
    g_dev_worst = fmaxf(g_dev_worst, dev); for (auto& a : g_s.actors) left += living(a);
    slog("G17.2 TAKE %d END (%s): scene %.3f s, real %.3f s (x%.3f), %d updates; versus take 1: position %.3f units, samples %d/%d, events different %d of %d; living %d of %d; standing actors pushed up to %.2f units (%s); damage calls %d accepted %d; restart %.2f ms",
         g_take, why, g_t, real, real / (g_t > 0 ? g_t : 1), g_frames, dev, (int)g_tr.size(), (int)g_ref.size(), bad, (int)g_ev.size(), left, g_total, g_drift, g_drifter.c_str(), g_ndmg, g_nacc, g_reset_ms);
    stats("end"); title("SCENE ENDED: BACKSPACE RESTARTS, F6 LEAVES"); g_ended = now_s();
    if (g_take == g_s.reps && g_s.reps > 1) {
        double s = 0, mx = 0; for (double r : g_resets) { s += r; if (r > mx) mx = r; }
        slog("G17.2 ALL %d TAKES DONE: restart mean %.2f ms, worst %.2f ms; worst position difference %.3f units", g_s.reps, s / g_resets.size(), mx, g_dev_worst);
    }
}
static void kill_man(Actor& a, int i, const std::string& anim) {
    void* m = a.men[i].m; if (!alive(a.men[i])) return;
    std::string want = anim; if (want.empty()) want = i % 2 ? "death2" : "death1";
    const Str n = mk(want); if (vf<F_has>(m, 0x9d8)(m, &n)) { if (!(at<uint8_t>(m, 0xd20) & 1)) at<Str>(m, 0xd20) = n; } else if (!anim.empty() && g_take <= 1) slog("G17.2 %s: this soldier has no animation '%s'", a.name.c_str(), anim.c_str());
    const V3 d = facing(m), p = pos(m); void* by = at<void*>(m, 0xf90); at<void*>(m, 0xf90) = nullptr;                               // no killer; pushed back from the front
    at<V3>(m, 0xaa8) = {p.x + d.x * 50, p.y, p.z + d.z * 50}; invinc(m) = 0; a.men[i].st = 0;
    Seed sd(5000 + g_who[m].first * 300 + i); g_dying = true; vf<F_v>(m, 0xad0)(m); g_dying = false; at<void*>(m, 0xf90) = by;
}
static void end_step(Actor& a, int i, const char* how) { Step& s = a.steps[i]; if (s.ended) return; s.ended = true; const V3 c = centre(a); if (living(a)) event("%s %s %s at (%.1f, %.1f)", a.name.c_str(), kAct[s.act], how, c.x, c.z); else event("%s %s %s", a.name.c_str(), kAct[s.act], how); }
static void start_step(Actor& a, int i) {
    Step& s = a.steps[i]; s.begun = true; const char* trig = s.trig == T_TIME ? " [t=]" : s.trig == T_AFTER ? " [apos]" : s.trig == T_REACH ? " [chega]" : "";
    event("%s line %d begins %s %g %g%s", a.name.c_str(), s.line, kAct[s.act], s.a, s.b, trig);
    if (s.act == S_DIE) {   // goes on beside the movement: the others keep walking
        std::vector<int> who; for (int j : a.order) if (alive(a.men[j])) { bool q = false; for (auto& d : a.deaths) if (d.second.second == j) q = true; if (!q) who.push_back(j); }
        const int n = s.a < 0 ? (int)who.size() : (int)fminf(s.a, (float)who.size()); if (s.a > who.size()) slog("G17.2 WARNING %s line %d: asks for %g deaths, %d living", a.name.c_str(), s.line, s.a, (int)who.size());
        for (int j = 0; j < n; ++j) a.deaths.push_back({g_t + (n > 1 ? s.over * j / (n - 1) : 0), {i, who[j]}});
        if (!n) end_step(a, i, "ended"); return;
    }
    if (a.body >= 0) { end_step(a, a.body, "interrupted"); }
    a.body = i; a.body_t = g_t;
    for (Man& k : a.men) {
        if (!alive(k)) continue; void* mv = move_of(k.m);
        if (s.act == S_WALK || s.act == S_RUN) { k.goal = local(a.start, a.dir, s.a + k.off_f, s.b + k.off_r); k.goal.y = 0; k.from = dist(pos(k.m), k.goal); k.st = k.from > 4; if (k.st) { vf<F_vb>(k.m, 0x1568)(k.m, s.act == S_RUN); vf<F_move>(mv, 0x440)(mv, k.goal, 0.f, true); } }
        else { if (k.st == 1) vf<F_vb>(mv, 0x400)(mv, false); k.st = s.act == S_LOOK ? 2 : 0; k.goal = turned(a.dir, s.a); }
    }
}
static void run_body(Actor& a) {
    if (a.body < 0) return;
    Step& s = a.steps[a.body]; const double el = g_t - a.body_t; int busy = 0;
    if (s.act == S_WAIT) { if (el >= s.a - 1e-4) { end_step(a, a.body, "ended"); a.body = -1; } return; }
    for (size_t i = 0; i < a.men.size(); ++i) {
        Man& k = a.men[i]; if (!k.st || !alive(k)) continue; void* mv = move_of(k.m); const V3 p = pos(k.m);
        if (k.st == 2) {
            vf<F_rot>(mv, 0x3e8)(mv, V3{p.x + k.goal.x * 300, p.y, p.z + k.goal.z * 300}, 1.f, false);
            const V3 f = facing(k.m); if (f.x * k.goal.x + f.z * k.goal.z > 0.9995f || el > 4) k.st = 0;
        } else {
            const float d = dist(p, k.goal);
            const bool still = el > 0.5 && !vf<F_b>(mv, 0x3f8)(mv) && !vf<F_b>(k.m, 0x10c0)(k.m);
            const bool passed = d < 60 && d > k.from + 0.5f;                                                     // riders do not turn on the spot: the nearest point is behind them
            k.from = fminf(k.from, d);
            if (d < 8 || passed || still || el > 60) { vf<F_vb>(mv, 0x400)(mv, false); k.st = 0; }
        }
        busy += k.st != 0;
    }
    if (busy) return;
    if (s.act != S_LOOK) {
        float worst = 0; int bad = 0, n = 0; for (Man& k : a.men) if (alive(k)) { const float d = dist(pos(k.m), k.goal); ++n; if (d > 12) ++bad; worst = fmaxf(worst, d); }
        if (bad) { char b[120]; snprintf(b, sizeof b, "STOPPED SHORT: %d of %d soldiers not at their place, the worst %.1f units away, %.2f s,", bad, n, worst, el); if (g_take <= 3) slog("G17.2 WARNING %s line %d: %d of %d soldiers stopped up to %.1f units from the point; the script goes on", a.name.c_str(), s.line, bad, n, worst); end_step(a, a.body, b); }
        else { char b[80]; snprintf(b, sizeof b, "arrived (worst %.1f units off, %.2f s)", worst, el); end_step(a, a.body, b); }
    } else end_step(a, a.body, "turned");
    a.body = -1;
}
static bool label_ended(const std::string& n) { for (auto& a : g_s.actors) for (auto& s : a.steps) if (s.label == n) return s.ended; return false; }
static void run_actor(Actor& a) {
    if (a.over) return;
    for (size_t i = 0; i < a.deaths.size();) if (g_t >= a.deaths[i].first - 1e-6) {
        const auto d = a.deaths[i].second; a.deaths.erase(a.deaths.begin() + i); kill_man(a, d.second, a.steps[d.first].anim);
        bool more = false; for (auto& q : a.deaths) if (q.second.first == d.first) more = true;
        if (!more) end_step(a, d.first, "ended");
    } else ++i;
    if (!living(a)) {   // killed by the script or by others: the rest of the scene goes on
        int skipped = 0; for (size_t i = 0; i < a.steps.size(); ++i) if (!a.steps[i].ended) { ++skipped; a.steps[i].ended = true; }
        a.deaths.clear(); a.body = -1; a.over = a.wiped = true; event("%s: nobody left; %d instructions skipped; who waits for them goes on", a.name.c_str(), skipped); return;
    }
    run_body(a);
    for (int guard = 0; guard < 64 && a.next < (int)a.steps.size(); ++guard) {
        Step& s = a.steps[a.next]; bool go;
        if (s.trig == T_NONE) go = a.body < 0 && a.deaths.empty(); else if (s.trig == T_TIME) go = g_t >= s.t - 1e-6; else if (s.trig == T_AFTER) go = label_ended(s.ref); else go = s.fired;
        if (!go) break;
        start_step(a, a.next++);
        if (a.body >= 0 && a.steps[a.body].act == S_WAIT && a.steps[a.body].a <= 0) { end_step(a, a.body, "ended"); a.body = -1; }
    }
    if (a.next >= (int)a.steps.size() && a.body < 0 && a.deaths.empty()) { a.over = true; event("%s: script done, %d living", a.name.c_str(), living(a)); }
}
static void once_a_second() {
    if (g_frames % 60 || g_take > 2) return;
    int others = 0, mv = 0, at_ = 0; for (uint8_t* e = at<uint8_t*>(p_models + 0x128, 8); e != p_models + 0x128; e = at<uint8_t*>(e, 8)) { void* m = at<void*>(e, 0x10); if (!m || (uint64_t)(*(uint8_t**)m - GB) != 0x16a5a48 || ours(m) || m == g_hero || dead(m)) continue; ++others; mv += vf<F_b>(m, 0x10c0)(m); at_ += vf<F_b>(m, 0x10d0)(m); }
    std::string d; for (auto& a : g_s.actors) { const V3 c = centre(a); char b[80]; if (living(a)) snprintf(b, sizeof b, " %s %d (%.0f, %.0f)", a.name.c_str(), living(a), c.x, c.z); else snprintf(b, sizeof b, " %s 0", a.name.c_str()); d += b; if (d.size() > 400) break; }
    slog("G17.2 second %d: outside of the script %d soldiers, %d moving, %d shooting; squad updates %d |%s", g_frames / 60, others, mv, at_, g_squadups, d.c_str()); g_squadups = 0;
}
void g171_tick(void* env, bool alive_env) {   // after Environment::update, on the game thread
    if (!g_ok) return;
    const int k = g_key.exchange(0);
    if (g_on && (!alive_env || env != g_env || *p_finished)) end_scene(*p_finished ? "battle finished" : "left the battle", false);
    if (!alive_env) return;
    if (k == 1) { if (g_on) end_scene("F6", true); else { g_env = env; begin(env); } return; }
    if (k == 2) { if (g_on) restart("BACKSPACE"); else slog("G17.2 BACKSPACE ignored: no scene"); return; }
    if (!g_on) return;
    static double last = 0; const double n = now_s(), step = n - last; last = n;
    if (*p_paused) { if (g_run) g_pause += step; return; }
    refresh();
    for (auto& q : g_who) {   // kept up after the last instruction too, until BACKSPACE or F6
        void* m = q.first; void* mv = move_of(m); at<void*>(mv, 0x240) = *p_nav; at<void*>(mv, 0x248) = nullptr; at<uint8_t>(mv, 0x19a) = 0;   // what a squad writes for its soldiers
        if (dead(m)) continue;
        if (at<void*>(m, 0x8a0)) vf<F_vp>(m, 0xef8)(m, nullptr);
        if (g_s.actors[q.second.first].armour == 2) hp(m) = hpmax(m) = 1e6f;
    }
    for (auto& a : g_s.actors) if (living(a)) { const V3 c = centre(a); f_moveto(a.squad, c.x, a.start.y, c.z); }   // the squad's label and its place for the enemies
    if (!g_run) { if (g_take < g_s.reps && n - g_ended > g_s.gap) restart("repeat"); return; }
    g_t += *p_ft * *p_spd; ++g_frames;
    for (auto& a : g_s.actors) for (auto& k : a.men) {   // how far somebody else moved a soldier who should stand still
        if (!alive(k) || k.st) { k.resting = false; continue; }
        const V3 p = pos(k.m); if (!k.resting) { k.resting = true; k.rest = p; } const float d = dist(p, k.rest); if (d > g_drift) { g_drift = d; g_drifter = a.name; }
    }
    for (auto& a : g_s.actors) for (Step& s : a.steps) if (s.trig == T_REACH && !s.fired) { const Actor& b = g_s.actors[s.refactor]; if (dist(anchor(b), local(b.start, b.dir, s.tf, s.tr)) <= s.rad) s.fired = true; }
    for (auto& a : g_s.actors) run_actor(a);
    if (g_frames % 6 == 0) { std::vector<Probe> pv; for (auto& a : g_s.actors) for (auto& k : a.men) pv.push_back(probe(k)); g_pr.push_back(pv); std::vector<V3> v; for (auto& a : g_s.actors) for (auto& k : a.men) v.push_back(k.m && !k.gone ? pos(k.m) : V3{0, 0, 0}); g_tr.push_back(v); }
    once_a_second();
    bool over = true; for (auto& a : g_s.actors) over = over && a.over;
    if (over) finish_take("script done"); else if (g_t >= g_s.maxt) { std::string w; for (auto& a : g_s.actors) if (!a.over) w += " " + a.name; slog("G17.2 WARNING: duracao_max reached; still waiting:%s", w.c_str()); finish_take("duracao_max"); }
}
// measurement only (camera_teste): a still camera at a point of the scene, through the Director
bool g171_camera(float p[3], float r[3]) {
    if (!g_on || !g_s.cam) return false;
    const V3 q = local(g_org, g_odir, g_s.camv[0], g_s.camv[1]), d = turned(g_odir, g_s.camv[3]); p[0] = q.x; p[1] = g_org.y + g_s.camv[2]; p[2] = q.z;
    r[0] = g_s.camv[4]; r[1] = atan2f(d.x, -d.z) * 57.29578f; if (r[1] < 0) r[1] += 360;
    r[2] = 0; return true;
}
void g171_camera_seen(const float w[3], const float*, const float*, const float*) {   // how many actors are really in the picture
    static int n = 0; if (!g_on || !g_run || ++n % 150) return;
    void *l3d = at<void*>(GB, 0x18290b8), *cam = l3d ? at<void*>(l3d, 0x5b8) : nullptr; if (!cam) return;
    const float SW = at<float>(GB, 0x16f83f4), SH = at<float>(GB, 0x16f83f8); const V3 d = turned(g_odir, g_s.camv[3]); int in = 0, all = 0; float lo = 1e9f, hi = 0;
    for (auto& q : g_who) { const V3 p = pos(q.first); ++all; if ((p.x - w[0]) * d.x + (p.z - w[2]) * d.z <= 0) continue; const V3 s = f_w2s(cam, p.x, p.y + 28, p.z, false); if (s.x < 0 || s.y < 0 || s.x > SW || s.y > SH) continue; ++in; const float e = dist(p, {w[0], 0, w[2]}); lo = fminf(lo, e); hi = fmaxf(hi, e); }
    slog("G17.2 in the picture: %d of %d actors, %.0f to %.0f units from the camera", in, all, in ? lo : 0, hi);
}

static bool swap_slot(uint64_t slot, uint64_t expect, void* repl, void** orig, const char* what) {
    void** s = (void**)(GB + slot);
    if (*s != GB + expect) { slog("G17.2: slot 0x%llx of %s is not the expected one", (unsigned long long)slot, what); return false; }
    *orig = *s; DWORD old; if (!VirtualProtect(s, 8, PAGE_READWRITE, &old)) return false;
    *s = repl; VirtualProtect(s, 8, old, &old); return true;
}
#define STR_T "NSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE"
void g171_install(uint8_t* base, uint64_t (*find)(const char*)) {
    GB = base; bool ok = true;
    struct { const char* n; uint64_t at; void** p; } k[] = {
        {"_ZN13DisplayObject16getForwardVectorEv", 0, (void**)&f_fwd}, {"_ZN8Object3D6moveToEfff", 0, (void**)&f_moveto}, {"_ZN11MathUtility14setSRandomSeedEi", 0xc272e0, (void**)&f_srand},
        {"_ZN12SoundManager9isPlayingERK" STR_T "b", 0xc3dce0, (void**)&f_isplaying}, {"_ZN12SoundManager4stopERK" STR_T, 0xc3d260, (void**)&f_stop}, {"_ZN12SoundManager16killDelayedSoundEi", 0xc3c990, (void**)&f_killd},
        {"_ZN6Camera13worldToScreenEfffb", 0xaf6610, (void**)&f_w2s}, {"_ZdlPv", 0, (void**)&f_del}, {"_ZN14ParticleSystem14clearParticlesEv", 0xd11880, (void**)&f_clearp}, {"_ZN5Squad12activeSquadsE", 0x18322d0, (void**)&p_squads},
        {"_ZN11GameObjects10gameModelsE", 0x1833478, (void**)&p_models}, {"_ZN14GameProjectile11projectilesE", 0x1832e18, (void**)&p_proj}, {"_ZN13DisplayObject17allDisplayObjectsE", 0x1821c50, (void**)&p_all},
        {"_ZN11GameObjects11gameObjectsE", 0x1833270, (void**)&p_objs[0]}, {"_ZN11GameObjects10gameModelsE", 0x1833478, (void**)&p_objs[1]}, {"_ZN11GameObjects11gameSpritesE", 0x1833680, (void**)&p_objs[2]},
        {"_ZN11GameObjects18gameDisplayObjectsE", 0x1833888, (void**)&p_objs[3]}, {"_ZN6Effect11_globalListE", 0x1822018, (void**)&p_fx}, {"_ZN9GameLevel7navMeshE", 0x1833c50, (void**)&p_nav},
        {"_ZN6Global9frameTimeE", 0x16f83dc, (void**)&p_ft}, {"_ZN11GameObjects15globalGameSpeedE", 0x16f9fdc, (void**)&p_spd}, {"_ZN4Game15battleTimeLimitE", 0x183ca38, (void**)&p_lim},
        {"_ZN4Game26battleSuddenDeathTimeLimitE", 0x183ca3c, (void**)&p_sud}, {"_ZN11GameObjects6pausedE", 0x1833a90, (void**)&p_paused}, {"_ZN11Environment14battleFinishedE", 0x18326b1, (void**)&p_finished},
        {"_ZN11MathUtility6csRandE", 0x18180e0, (void**)&p_csrand}, {"_ZN11MathUtility11sRandomSeedE", 0x16f8570, (void**)&p_seed}, {"_ZN11MathUtility13numSRandCallsE", 0x18180bc, (void**)&p_ncalls}};
    for (auto& e : k) { *e.p = (void*)find(e.n); if (!*e.p || (e.at && (uint64_t)((uint8_t*)*e.p - GB) != e.at)) { ok = false; slog("G17.2: %s is not at the expected address (image+0x%llx)", e.n, *e.p ? (unsigned long long)((uint8_t*)*e.p - GB) : 0ULL); } }
    ok = ok && swap_slot(0x16ee350, 0xf07b50, (void*)h_squad, (void**)&o_squad, "Squad::gameUpdate")
        && swap_slot(0x16f1358, 0x12010d0, (void*)h_model, (void**)&o_model, "CWModel::gameUpdate")
        && swap_slot(0x16a6bc8, 0x10a7510, (void*)h_push, (void**)&o_push, "CWModel::updatePushBounding")
        && swap_slot(0x16a68c0, 0x120a1b0, (void*)h_can, (void**)&o_can, "CWModel::canAttack")
        && swap_slot(0x16a68c8, 0x120aca0, (void*)h_use, (void**)&o_use, "CWModel::tryToUseWeapon")
        && swap_slot(0x15c1698, 0xf60ab0, (void*)h_annih, (void**)&o_annih, "Environment::getAnnihilatedTeam")
        && swap_slot(0x16a6c08, 0x12007f0, (void*)h_ai, (void**)&o_ai, "CWModel::updateAI")
        && swap_slot(0x16a6508, 0x1211ae0, (void*)h_dmg, (void**)&o_dmg, "CWModel::takeDamage")
        && swap_slot(0x16e9cc8, 0xc3ad30, (void*)h_play, (void**)&o_play, "SoundManager::play")
        && swap_slot(0x16e9cd8, 0xc3a400, (void*)h_playd, (void**)&o_playd, "SoundManager::playDelayed");
    g_ok = ok; slog("G17.2 machinima squads %s; script %s", ok ? "ready (F6 starts/stops, BACKSPACE restarts, battle only)" : "NOT installed", script_path().c_str());
}
#endif
