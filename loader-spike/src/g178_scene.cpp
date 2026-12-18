// G17.8b (build/g178.exe, -DG178 on top of -DG176): built from g176_scene.cpp (left untouched). In MACHINIMA the Nobleman is FREE by default:
// his squad is no longer frozen, so he shoots, takes cover and makes sound as outside MACHINIMA; F5 or the HEROI button switches him to ACTOR
// (frozen, as in g176). The state is kept in the scene file as "#@ heroi = livre|ator". Sound probe (NOBLEMEN_G178_SND=1): every sound request
// is logged with the shooter it comes from; the staged volley counts what Game3DModel::playAttackSound asks for.
// G17.6 (build/g176.exe, -DG176 on top of -DG175B): built from g175b_scene.cpp (left untouched). CORRE plays the game's run clip (CWModel::setRunTo, then
// CWModel::updateAnimations, as the game does only for the hero); while a scene runs nobody takes damage (CWModel::takeDamage refused): death comes only from
// MORRE; staged fire (dispara / atira) by the game's own attack, with interval, burst and a fixed seed per shot; an ATIRAR button.
// G17.5b (build/g175b.exe, -DG175B on top of -DG175, trailer build only): built from g175_scene.cpp (left untouched). In MACHINIMA nobody has AI from the
// first frame, with or without a scene; the script never refuses the scene: unknown lines, actors with no squad in the field and bad targets are
// warnings, shown in a band of the bar, and are skipped; an old script can be cleaned (with a .bak) or ignored from the band.
// G17.3 (build/g173.exe, -DG171 -DG172 -DG173, trailer build only): machinima without AI. Built from g172_scene.cpp (left untouched), which it
// replaces in the g173 target. Every squad of the field is an actor (the script's, plus one with no orders for each other squad); orders come from
// the file or from buttons in the Director Mode, and the buttons write them into the same file. Also: morale back at every restart, one random
// sequence for the whole take, and probe instructions for B (cria, atira, dispara, golpe).
// From G17.2 (g171_scene.cpp's place, same entry points). Every soldier of an actor squad is ours: Squad::gameUpdate is skipped
// for that squad and each soldier gets the same order, shifted by his place in the formation.
//   F6  starts / stops the scene        BACKSPACE  puts every actor back at time zero
// Script: cena_g172.ini next to trailer_battle.ini, read again at every F6. Memory only; every slot is checked before the swap.
#if defined(G178) && defined(G176) && defined(G175B) && defined(G175) && defined(G174) && defined(G173C) && defined(G173) && defined(G172) && defined(G171) && defined(G15_TRAILER)
#include <windows.h>
#include <psapi.h>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
void* platform_window(); HWND platform_hwnd();
int g171_troop_id(const std::string& name);       // g152_trailer.cpp: names of the TROOPS page
static int troop_id(const std::string& n) {   // G17.3: a TROOPS name, or the number of a type the page does not name (written by the buttons)
    if (!n.empty() && n.size() <= 5 && n.find_first_not_of("0123456789") == std::string::npos) { const int v = atoi(n.c_str()); return v >= 1000 && v <= 1099 ? v : 0; }
    return g171_troop_id(n);
}
std::string g171_script_path();
static std::string script_path() { std::string p = g171_script_path(); const size_t i = p.rfind("cena_sonda.ini"); return i == std::string::npos ? p : p.substr(0, i) + "cena_g172.ini"; }

static uint8_t* GB = nullptr;
static bool g_ok = false;
static std::atomic<int> g_key{0};                 // 1 = F6, 2 = BACKSPACE
static void ui_msg(const std::string& m);
static void tl_reset_on_begin();   // G17.4: the folded tracks from the file, no block chosen, markers from scratch
void g171_key(int vk) { g_key.store(vk == VK_F5 ? 6 : vk == VK_F6 ? 1 : vk == VK_F7 ? 3 : vk == VK_F9 ? 4 : vk == VK_DELETE ? 5 : 2); }   // G17.4: F7 timeline, F9 = H, DELETE removes the chosen block   // G17.3c: F7 bar and markers, F9 clean picture

struct V3 { float x, y, z; };
struct Str { uint8_t b[24]; };                    // NDK std::string; the long form only points to our own text, never freed by the game
static std::string rd(const uint8_t* p) { if (!(p[0] & 1)) return std::string((const char*)p + 1, p[0] >> 1); const size_t n = *(const size_t*)(p + 8); const char* d = *(const char* const*)(p + 16); return n < 200 && d ? std::string(d, n) : std::string(); }   // G17.6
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
typedef void* (SYSV* F_thr4)(const void*, const void*, float, float, float, float); typedef void* (SYSV* F_thr1)(const void*, const void*, float);   // G17.8b probe: SoundManager::playThrottled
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
enum { S_WALK, S_RUN, S_LOOK, S_WAIT, S_DIE, S_GONE, S_FORM, S_SHOOT, S_FIRE, S_MELEE, S_MAKE, S_COUNT };
enum { T_NONE, T_TIME, T_AFTER, T_REACH };
enum { F_GAME, F_LINE, F_COLUMN, F_BLOCK };
static const char* const kAct[] = {"anda", "corre", "olha", "espera", "morre", "some", "forma", "atira", "dispara", "golpe", "cria"};
static const char* const kForm[] = {"jogo", "linha", "coluna", "bloco"};
struct Step {
    int act = 0, trig = T_NONE, line = 0; float a = 0, b = 0, t = 0, over = 0, tf = 0, tr = 0, rad = 40; std::string anim, label, ref, tgt, text; int refactor = -1, tgti = -1, ctype = 0, cteam = 0;
    bool begun = false, ended = false, fired = false, deleted = false; float iv = 1.f; int burst = 1;   // G17.6: interval between volleys, shots in a burst
    float ts = -1, te = -1, lts = -1, lte = -1;   // G17.4: start and end seen in this take and in the last one, for the timeline
};
struct Man { void* m = nullptr; int id = 0; V3 home{}, goal{}, rest{}; bool resting = false; float off_f = 0, off_r = 0, hp0 = 0, from = 0; int st = 0; bool gone = false; float ysign = 1; };   // st: 0 still, 1 walking, 2 turning, 3 flown by the scene (G17.6)
struct Actor {
    std::string name; int line = 0, team = 1, type = 0, nth = 1, form = -1, count = 0, armour = -1; bool placed = false, turned_set = false; float pf = 0, pr = 0, pdeg = 0, space = 0;
    std::vector<Step> steps; void* squad = nullptr; V3 start{}, dir{}; int regiment = 0; std::vector<Man> men; std::vector<int> order;
    int next = 0, body = -1, form0 = -1; double body_t = 0; bool implicit = false; float lf = 0, ld = 0; std::vector<std::pair<float, float>> goff; int fire_left = 0, fire_n = 0, burst_left = 0; double burst_next = 0, fire_next = 0, melee_until = 0; int melee_with = -1; std::vector<std::pair<double, std::pair<int, int>>> deaths; bool over = false, wiped = false;
};
struct Script {
    int reps = 1, load = 0, armour = 2, limit = 80, probe_cycles = 0; float jump = 0; bool old_mk = false, jump_anim = false; bool fim_auto = false, test_ui = false; std::string probe_types; bool hero = true, freeze = true, push = false, corpses = true, has_origin = false, cam = false;
    float gap = 1, maxt = 600, ox = 0, oz = 0, odeg = 0, camv[5] = {}; std::vector<Actor> actors;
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
    std::vector<std::string> w = words(s); size_t i = 0; o->line = line; o->text = s;
    if (w.size() > 2 && w[w.size() - 2] == "como") { o->label = w.back(); w.resize(w.size() - 2); }
    if (w[0].rfind("t=", 0) == 0) { o->trig = T_TIME; if (!num(w[0].substr(2), &o->t) || o->t < 0) return "hora invalida '" + w[0] + "'"; i = 1; }
    else if (w[0] == "apos") { if (w.size() < 3) return "apos precisa de um nome e de uma acao"; o->trig = T_AFTER; o->ref = w[1]; i = 2; }
    else if (w[0] == "chega") {
        if (w.size() < 5 || !num(w[2], &o->tf) || !num(w[3], &o->tr)) return "uso: chega ATOR frente direita [raio R] acao";
        o->trig = T_REACH; o->ref = w[1]; i = 4; if (w[i] == "raio") { if (w.size() < 7 || !num(w[5], &o->rad) || o->rad <= 0) return "raio invalido"; i = 6; }
    }
    if (i >= w.size()) return "falta a acao";
    o->act = -1; for (int a = 0; a < S_COUNT; ++a) if (w[i] == kAct[a]) o->act = a;
    if (o->act < 0) return "acao desconhecida '" + w[i] + "'";
    const std::vector<std::string> p(w.begin() + i + 1, w.end());
    if (o->act == S_WALK || o->act == S_RUN) { if (p.empty() || p.size() > 2 || !num(p[0], &o->a) || (p.size() == 2 && !num(p[1], &o->b))) return std::string("uso: ") + kAct[o->act] + " frente [direita]"; }
    else if (o->act == S_LOOK || o->act == S_WAIT) { if (p.size() != 1 || !num(p[0], &o->a) || (o->act == S_WAIT && o->a < 0)) return std::string("uso: ") + kAct[o->act] + " numero"; }
    else if (o->act == S_GONE) { if (!p.empty()) return "uso: some"; }
    else if (o->act == S_FORM) { o->a = -1; for (int f = 0; f < 4; ++f) if (p.size() == 1 && p[0] == kForm[f]) o->a = (float)f; if (o->a < 0) return "uso: forma linha|coluna|bloco|jogo"; }
    else if (o->act == S_SHOOT || o->act == S_MELEE) {
        o->a = o->act == S_SHOOT ? 3.f : 6.f; float bu = 1;
        if (o->act == S_SHOOT) { if (p.empty() || p.size() > 4 || (p.size() >= 2 && (!num(p[1], &o->a) || o->a <= 0)) || (p.size() >= 3 && (!num(p[2], &o->iv) || o->iv < 0.1f || o->iv > 30)) || (p.size() == 4 && (!num(p[3], &bu) || bu < 1 || bu > 10))) return "uso: atira ATOR [segundos] [intervalo] [rajada]"; o->burst = (int)bu; }
        else if (p.empty() || p.size() > 2 || (p.size() == 2 && (!num(p[1], &o->a) || o->a <= 0))) return std::string("uso: ") + kAct[o->act] + " ATOR [segundos]";
        o->tgt = p[0];
    }
    else if (o->act == S_FIRE) { o->b = 1; float bu = 1; if (p.empty() || p.size() > 4 || !num(p[0], &o->a) || (p.size() >= 2 && (!num(p[1], &o->b) || o->b < 1 || o->b > 50)) || (p.size() >= 3 && (!num(p[2], &o->iv) || o->iv < 0.1f || o->iv > 30)) || (p.size() == 4 && (!num(p[3], &bu) || bu < 1 || bu > 10))) return "uso: dispara graus [vezes] [intervalo] [rajada]"; o->burst = (int)bu; }
    else if (o->act == S_MAKE) {
        if (p.size() != 4 || (p[1] != "aliados" && p[1] != "inimigos") || !num(p[2], &o->a) || !num(p[3], &o->b)) return "uso: cria UNIDADE aliados|inimigos frente direita";
        o->ctype = troop_id(p[0]); if (!o->ctype) return "tropa desconhecida " + p[0]; o->cteam = p[1] == "inimigos" ? 2 : 1;
    }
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
// G17.5b: problems of the script are warnings: the line is skipped and the scene runs with the rest; shown on screen in the bar
static std::vector<std::string> g_warns; static int g_w_missing = 0; static bool g_w_ignored = false; static double g_w_clear_t = 0;
static void msg(const std::string& m);
static void warn(const std::string& w) { g_warns.push_back(w); slog("G17.5b WARNING: %s", w.c_str()); }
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
static void sanitize_links() {   // G17.5b: an order whose link is broken (unknown name, unknown actor, circle) is dropped, with a warning
    for (int guard = 0; guard < 500; ++guard) {
        const std::string e = check_links(); if (e.empty()) return;
        int ln = 0; sscanf(e.c_str(), "linha %d", &ln); bool rm = false;
        for (Actor& a : g_s.actors) for (size_t i = 0; i < a.steps.size() && !rm; ++i) if (a.steps[i].line == ln) { a.steps.erase(a.steps.begin() + i); rm = true; }
        warn(e + (rm ? " (instrucao ignorada)" : ""));
        if (!rm) { for (Actor& a : g_s.actors) a.steps.clear(); warn("todas as ordens do roteiro ignoradas: o erro acima nao tem linha de ordem"); return; }
    }
}
static bool load_script(std::string* err) {
    g_s = Script(); FILE* f = fopen(script_path().c_str(), "rb"); char line[512]; int n = 0, cur = -1;   // cur: -1 [cena], >= 0 actor
    if (!f) { slog("G17.3: %s does not exist yet: every squad of the field is an actor with no orders", script_path().c_str()); return true; }   // the buttons will write it
    while (err->empty() && fgets(line, sizeof line, f)) {
        ++n; std::string s = line; if (s.rfind("\xEF\xBB\xBF", 0) == 0) s.erase(0, 3);
        s = low(s.substr(0, s.find_first_of("#;"))); if (s.empty()) continue;
        if (s[0] == '[') {
            const std::vector<std::string> w = words(s.substr(1, s.find(']') == std::string::npos ? std::string::npos : s.find(']') - 1));
            if (w.size() == 1 && w[0] == "cena") cur = -1;
            else if (w.size() == 2 && w[0] == "ator") { if (actor_index(w[1]) >= 0) { warn("linha " + std::to_string(n) + ": ator repetido " + w[1] + " (secao ignorada)"); cur = -2; continue; } g_s.actors.emplace_back(); g_s.actors.back().name = w[1]; g_s.actors.back().line = n; cur = (int)g_s.actors.size() - 1; }
            else { warn("linha " + std::to_string(n) + ": secao desconhecida (ignorada)"); cur = -2; }
            continue;
        }
        if (cur == -2) continue;   // G17.5b: a section that was ignored
        const size_t e = s.find('='); const bool timed = s.rfind("t=", 0) == 0; float x[5] = {};
        if (e == std::string::npos || timed) { if (cur < 0) { warn("linha " + std::to_string(n) + ": instrucao fora de um [ator] (ignorada)"); continue; } Step st; const std::string pe = parse_step(s, n, &st); if (pe.empty()) g_s.actors[cur].steps.push_back(st); else warn("linha " + std::to_string(n) + ": " + pe + " (instrucao ignorada)"); continue; }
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
            else if (k == "fim") { good = v == "auto" || v == "manual"; g_s.fim_auto = v == "auto"; }
            else if (k == "teste_ui") { good = yn; g_s.test_ui = yes; }
            else if (k == "sonda_criar") { good = !w.empty(); g_s.probe_types = v; }
            else if (k == "salto_anima") { good = v == "sim" || v == "nao"; g_s.jump_anim = v == "sim"; }   // G17.5 probe: the jump also moves the animation
            else if (k == "marcador_antigo") { good = v == "sim" || v == "nao"; g_s.old_mk = v == "sim"; }   // G17.4 test only: the markers of the g173c, to measure before and after
            else if (k == "sonda_salto") { good = all && nn == 1 && x[0] >= 0 && x[0] <= 120; g_s.jump = x[0]; }   // G17.3c probe B3: from take 2 on, every take jumps to this time without drawing
            else if (k == "sonda_ciclos") { good = all && nn == 1 && x[0] >= 0 && x[0] <= 500; g_s.probe_cycles = (int)x[0]; }
            else if (k == "camera_teste") { good = all && nn == 5; g_s.cam = good; memcpy(g_s.camv, x, sizeof x); }   // measurement only: forward, right, height, turn, tilt
            else { warn("linha " + std::to_string(n) + ": chave desconhecida " + k + " (ignorada)"); continue; }
        } else {
            Actor& a = g_s.actors[cur];
            if (k == "tropa") {
                good = w.size() >= 2 && w.size() <= 3 && (w[0] == "aliados" || w[0] == "inimigos"); if (good) { a.team = w[0] == "inimigos" ? 2 : 1; a.type = troop_id(w[1]); if (!a.type) { warn("linha " + std::to_string(n) + ": tropa desconhecida " + w[1]); continue; } }
                if (good && w.size() == 3) { good = num(w[2], &x[0]) && x[0] >= 1; a.nth = (int)x[0]; }
            }
            else if (k == "posicao") { good = all && nn == 2; a.placed = good; a.pf = x[0]; a.pr = x[1]; }
            else if (k == "direcao") { good = all && nn == 1; a.turned_set = good; a.pdeg = x[0]; }
            else if (k == "formacao") { good = false; for (int i = 0; i < 4; ++i) if (v == kForm[i]) { a.form = i; good = true; } }
            else if (k == "espaco") { good = all && nn == 1 && x[0] > 0; a.space = x[0]; }
            else if (k == "soldados") { good = all && nn == 1 && x[0] >= 1 && x[0] <= 200; a.count = (int)x[0]; }
            else if (k == "protecao") good = (a.armour = armour_of(v)) >= 0;
            else { warn("linha " + std::to_string(n) + ": chave desconhecida " + k + " (ignorada)"); continue; }
        }
        if (!good) warn("linha " + std::to_string(n) + ": valor invalido em " + k + " (ignorado)");
    }
    fclose(f);
    if (!err->empty()) { *err = "linha " + std::to_string(n) + ": " + *err; return false; }
    if (g_s.actors.empty() && !g_s.freeze) { *err = "nenhum [ator]"; return false; }
    for (size_t i = 0; i < g_s.actors.size();) { Actor& a = g_s.actors[i]; if (!a.type) { warn("linha " + std::to_string(a.line) + ": o ator " + a.name + " nao tem 'tropa' valida: ignorado com suas " + std::to_string(a.steps.size()) + " ordens"); g_s.actors.erase(g_s.actors.begin() + i); continue; } if (a.armour < 0) a.armour = g_s.armour; ++i; }
    if (g_s.reps > 1) g_s.fim_auto = true;   // the measurement runs: a take ends when every script is done
    sanitize_links(); return true;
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
static std::vector<void*> g_made;                                         // squads made by the probe instruction 'cria'; gone at every restart
static std::vector<std::vector<V3>> g_tr, g_ref; static std::vector<double> g_resets; static size_t g_mem0 = 0;

static void title(const std::string& s) { if (HWND w = platform_hwnd()) SetWindowTextA(w, ("Noblemen: 1896 [TRAILER]" + (s.empty() ? s : " - " + s)).c_str()); }
static int count_list(uint8_t* head) { int n = 0; for (uint8_t* p = at<uint8_t*>(head, 8); p && p != head && n < 100000; p = at<uint8_t*>(p, 8)) ++n; return n; }
static bool in_list(uint8_t* head, void* o) { for (uint8_t* n = at<uint8_t*>(head, 8); n && n != head; n = at<uint8_t*>(n, 8)) if (at<void*>(n, 0x10) == o) return true; return false; }
static void event(const char* fmt, ...) {
    char b[260]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); char c[300]; snprintf(c, sizeof c, "t=%.3f %s", g_t, b); g_ev.push_back(c);
    if (g_take <= 3) slog("G17.3 take %d %s", g_take, c);
}
static bool alive(const Man& k) { return k.m && !k.gone && !dead(k.m); }
static int living(const Actor& a) { int n = 0; for (auto& k : a.men) n += alive(k); return n; }
static V3 centre(const Actor& a) { V3 s{}; int n = 0; for (auto& k : a.men) if (alive(k)) { const V3 p = pos(k.m); s.x += p.x; s.z += p.z; ++n; } return n ? V3{s.x / n, 0, s.z / n} : V3{1e9f, 0, 1e9f}; }
static V3 anchor(const Actor& a) { V3 s{}; int n = 0; for (auto& k : a.men) if (alive(k)) { const V3 p = local(pos(k.m), a.dir, -k.off_f, -k.off_r); s.x += p.x; s.z += p.z; ++n; } return n ? V3{s.x / n, 0, s.z / n} : V3{1e9f, 0, 1e9f}; }   // where the centre would be with nobody missing
static bool ours(void* m) { return g_on && g_who.count(m); }
static int body_act(const Actor& a) { return a.body >= 0 && a.body < (int)a.steps.size() ? a.steps[a.body].act : -1; }
static bool in_melee(const Actor& a) { return a.melee_with >= 0 && g_t < a.melee_until; }
static Actor* actor_of(void* m) { auto it = g_who.find(m); return it == g_who.end() ? nullptr : &g_s.actors[it->second.first]; }
static bool g_force_arm = false; static long g_used = 0, g_started = 0;
static bool armed(void* m) { if (g_force_arm) return true; const Actor* a = actor_of(m); return a && in_melee(*a); }   // G17.6: ATIRA is staged by the scene, the soldier's own fire stays off   // probe B2: allowed to use the weapon
static bool melee_squad(void* s) { auto it = g_asq.find(s); return it != g_asq.end() && in_melee(g_s.actors[it->second]); }
static bool g_hero_free = true; static void *g_free_hero = nullptr, *g_free_sq = nullptr;   // G17.8b: the Nobleman in MACHINIMA: FREE (player) or ACTOR (frozen)
static bool hero_spared(void* s) { return g_hero_free && s && s == g_free_sq; }
static bool g_probe = false; static long g_snd_req = 0, g_snd_hero = 0, g_snd_act = 0, g_snd_other = 0, g_probe_lines = 0, g_hero_fired = 0, g_thr_req = 0, g_thr_null = 0;   // G17.8b sound probe
static bool g_mach_on = false;   // G17.5: MACHINIMA mode of this battle (trailer_battle.ini, SCENE button): the Nobleman's squad has no AI either
struct PoseRec { float frame = 0, speed = 0; int16_t a = 0, b = 0; void* from = nullptr; void* to = nullptr; float bd = 0, bt = 0, cur = 0, end = 0; uint8_t done = 0, bones = 0; };
struct Snap { V3 p{}, r{}; PoseRec ps; uint8_t ok = 0; };
static std::vector<float> g_rt; static std::vector<Snap> g_rs; static int g_rn = 0; static bool g_rec_stale = false;
static std::vector<float> g_ref_t; static std::vector<Snap> g_ref_s; static int g_ref_n = 0;   // G17.5 measurement: take 1's recording kept to compare the jump (approach a) against
static bool g_pb = false, g_pb_drag = false; static int g_pb_dir = 0; static double g_pb_t = 0, g_pb_last = 0; static long g_pb_applied = 0; static double g_pb_cost = 0, g_pb_worst = 0;
static void rec_clear(); static void pb_enter(double t, const char* why); static double rec_end();
static long g_c_hero_sq = 0, g_c_hero_ai = 0; static long g_c_sq_pass = 0, g_c_sq_block = 0, g_c_ai_pass = 0, g_c_ai_block = 0, g_c_ord = 0, g_c_rein = 0, g_c_res = 0;
static bool frozen(void* m) { if (g_mach_on && !g_on) { void* s = squad_of(m); return s && !hero_spared(s); }   // G17.5b: MACHINIMA, before or without a scene; G17.8b: not the free Nobleman
    if (!g_on || !g_s.freeze) return false; void* s = squad_of(m); return s && (s != g_player || g_mach_on) && !hero_spared(s) && !g_asq.count(s); }

// ---- hooks
static SYSV void h_squad(void* s) {
    if (g_mach_on && !g_on && !hero_spared(s)) { ++g_c_sq_block; return; }   // G17.5b; G17.8b: the free Nobleman's squad runs
    if (g_on && (g_asq.count(s) || (g_s.freeze && (s != g_player || g_mach_on) && !hero_spared(s))) && !melee_squad(s)) { ++g_c_sq_block; return; }
    if (hero_spared(s) && g_mach_on) { ++g_c_hero_sq; o_squad(s); return; }   // G17.8b: counted apart, not as AI of the field
    ++g_c_sq_pass;   // nobody but the script commands these squads; no replacements either
    if (g_on) ++g_squadups;
    o_squad(s);
}
static SYSV void h_model(void* m) {   // the soldier's own update reads the orders of its squad (target, range, way points, melee): an actor finds none
    void* sq; if (!(g_on || g_mach_on) || !(sq = squad_of(m)) || !(ours(m) || frozen(m)) || melee_squad(sq)) { o_model(m); return; }
    uint8_t* q = (uint8_t*)sq; void* tgt = at<void*>(q, 0x858); const uint8_t b[3] = {q[0x6a4], q[0x6a5], q[0x6aa]}; const int64_t way = at<int64_t>(q, 0x8f8);
    at<void*>(q, 0x858) = nullptr; q[0x6a4] = q[0x6a5] = q[0x6aa] = 0; at<int64_t>(q, 0x8f8) = 0;
    o_model(m);
    at<void*>(q, 0x858) = tgt && in_list(p_squads, tgt) ? tgt : nullptr; q[0x6a4] = b[0]; q[0x6a5] = b[1]; q[0x6aa] = b[2]; at<int64_t>(q, 0x8f8) = way;
}
static SYSV void h_push(void* m) { if (!(g_on && !g_s.push && ours(m))) o_push(m); }   // where the soldier steps aside for others; its switch (+0x997) is written again by every update
static SYSV bool h_can(void* m) { return (g_on || g_mach_on) && ((ours(m) && !armed(m)) || frozen(m)) ? false : o_can(m); }
static double g_hero_shot_t = -1;
static SYSV int h_use(void* m) { if ((g_on || g_mach_on) && ((ours(m) && !armed(m)) || frozen(m))) return 0;
    const long before = g_snd_req; const int r = o_use(m);
    if (m == g_free_hero && g_free_hero && r) { ++g_hero_fired; g_hero_shot_t = now_s(); if (g_probe && g_hero_fired <= 60) slog("G17.8b hero shot %ld (tryToUseWeapon %d): %ld sound requests inside the call", g_hero_fired, r, g_snd_req - before); }
    return r; }
static SYSV int h_ai(void* m, void* ai) { const Actor* a = g_on ? actor_of(m) : nullptr; if ((g_on || g_mach_on) && ((ours(m) && !(a && in_melee(*a))) || frozen(m))) { ++g_c_ai_block; return 0; } if (g_mach_on && m == g_free_hero && hero_spared(squad_of(m))) { ++g_c_hero_ai; return o_ai(m, ai); } ++g_c_ai_pass; return o_ai(m, ai); }   // G17.8b: the free Nobleman counted apart
typedef void (SYSV* F_v1)(void*); static F_v1 o_orders, o_rein, o_reserve;
static uint8_t g_mp_save[2]; static bool g_mp_on = false;
static void morale_patch(bool on) {   // Game::adjustTeamMorale and adjustTeamMaxMorale return at once: no morale change for anybody
    uint8_t* f[2] = {(uint8_t*)GB + 0x1319230, (uint8_t*)GB + 0x131e360}; if (on == g_mp_on) return;
    for (int i = 0; i < 2; ++i) { if (on) { g_mp_save[i] = *f[i]; if (g_mp_save[i] != 0x55) { slog("G17.5 morale switch refused: unexpected code"); return; } *f[i] = 0xC3; } else *f[i] = g_mp_save[i]; FlushInstructionCache(GetCurrentProcess(), f[i], 1); }
    g_mp_on = on; slog("G17.5 morale changes %s", on ? "OFF at the origin (Game::adjustTeamMorale, adjustTeamMaxMorale)" : "back on");
}
static SYSV void h_orders(void* s) { ++g_c_ord; o_orders(s); }   // G17.5: counted, to prove that nothing calls it in MACHINIMA (Squad::gameUpdate is its only caller)
static SYSV void h_rein(void* s) { ++g_c_rein; if (g_mach_on) return; o_rein(s); }
static SYSV void h_reserve(void* e) { if (g_mach_on) { ++g_c_res; return; } o_reserve(e); }   // Environment::checkReserveArmies: no reserve army comes in
static SYSV int h_annih(void* e, bool b) { return (g_on || g_mach_on) ? 0 : o_annih(e, b); }
static long g_dmg_off = 0;
static SYSV int h_dmg(void* m, float d, int k, float p) { if (g_on && !g_dying) { ++g_dmg_off; return 0; }   // G17.6: no damage while a scene runs; MORRE kills by itself
    const int r = o_dmg(m, d, k, p); if (ours(m)) { ++g_ndmg; g_nacc += r & 1; } return r; }
static bool note_sound(const void* name, float x, float z, float delay) {
    if (!g_on) return false;
    bool mine = g_dying; if (!mine) for (auto& q : g_who) { const V3 p = pos(q.first); if (fabsf(p.x - x) < 25 && fabsf(p.z - z) < 25) { mine = true; break; } }
    if (!mine) return false;
    const std::string n = rs(name); if (n.empty()) return false;
    bool seen = false; for (auto& s : g_sounds) if (s == n) seen = true;
    if (!seen) { g_sounds.push_back(n); if (g_take <= 3) slog("G17.3 sound t=%.3f '%s'%s delay=%.2f", g_t, n.c_str(), g_dying ? " (inside die)" : "", delay); }
    return true;
}
static void probe_note(const char* via, const void* n, float x, float y, float z, const void* ra = nullptr) {   // G17.8b: who each sound request comes from
    ++g_snd_req; if (!g_probe) return;
    std::string who = "other"; float best = 1e9f;
    if (g_free_hero) { const V3 p = pos(g_free_hero); const float d = fabsf(p.x - x) + fabsf(p.z - z); if (d < 40) { who = "hero"; best = d; } }
    for (auto& a : g_s.actors) for (auto& k : a.men) if (alive(k)) { const V3 p = pos(k.m); const float d = fabsf(p.x - x) + fabsf(p.z - z); if (d < 40 && d < best) { who = "actor:" + a.name; best = d; } }
    if (who == "hero") ++g_snd_hero; else if (who == "other") ++g_snd_other; else ++g_snd_act;
    const double since = g_hero_shot_t < 0 ? -1 : now_s() - g_hero_shot_t;
    if (g_probe_lines++ < 5000) slog("G17.8b snd t=%.3f via=%s name='%s' pos=%.0f,%.0f,%.0f who=%s caller=image+0x%llx%s", g_on ? g_t : -1.0, via, rs(n).c_str(), x, y, z, who.c_str(), ra ? (unsigned long long)((const uint8_t*)ra - GB) : 0ULL, since >= 0 && since < 0.3 ? " (0.3 s after a hero shot)" : "");
}
static F_thr4 o_thr4; static F_thr1 o_thr1;
static SYSV void* h_thr4(const void* n, const void* g, float a, float b, float c, float d) { ++g_thr_req; void* r = o_thr4(n, g, a, b, c, d); if (!r) ++g_thr_null; if (g_probe && g_probe_lines++ < 5000) slog("G17.8b throttled name='%s' key='%s' %.0f %.0f %.0f %.2f -> %s", rs(n).c_str(), rs(g).c_str(), a, b, c, d, r ? "played" : "REFUSED"); return r; }
static SYSV void* h_thr1(const void* n, const void* g, float a) { ++g_thr_req; void* r = o_thr1(n, g, a); if (!r) ++g_thr_null; if (g_probe && g_probe_lines++ < 5000) slog("G17.8b throttled name='%s' key='%s' %.2f -> %s", rs(n).c_str(), rs(g).c_str(), a, r ? "played" : "REFUSED"); return r; }
static SYSV void* h_play(const void* n, float x, float y, float z, bool l, float a, float b) { probe_note("play", n, x, y, z, __builtin_return_address(0)); note_sound(n, x, z, 0); return o_play(n, x, y, z, l, a, b); }
static SYSV int h_playd(float d, const void* n, float x, float y, float z, bool l, float a, float b) { probe_note("playDelayed", n, x, y, z, __builtin_return_address(0)); const bool mine = note_sound(n, x, z, d); const int id = o_playd(d, n, x, y, z, l, a, b); if (mine && id >= 0) g_delayed.push_back(id); return id; }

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
    slog("G17.3 objects %s take %d: models %d other %d display %d all %lld effects %d projectiles %d squad entries %lld private %.1f MB (%+.1f)", what, g_take, o[1], o[0], o[3],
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
    if (g_take <= 3 || !after.empty()) slog("G17.3 cleared: projectiles %d, effects %d, waiting sounds cancelled %d, sounds cut:%s%s%s", np, nf, (int)g_delayed.size(), left.empty() ? " none" : left.c_str(), after.empty() ? "" : " | NOT STOPPED:", after.c_str());
    g_sounds.clear(); g_delayed.clear();
}
// ---- G17.3 probes and morale
typedef void (SYSV* F_sqnew)(void*, int, int);
typedef void (SYSV* F_addsq)(void*, int, bool, bool);
typedef void (SYSV* F_rmsq)(void*, bool);
typedef void* (SYSV* F_new)(size_t);
typedef bool (SYSV* F_cls)(int, int);
typedef int (SYSV* F_cap)(int);
typedef float (SYSV* F_pct)(int);
typedef void* (SYSV* F_wpn)(void*);
typedef void (SYSV* F_atk)(void*, void*);
typedef void (SYSV* F_melee)(void*, void*);
static F_sqnew f_sqnew; static F_addsq f_addsq; static F_rmsq f_rmsq; static F_new f_new; static F_cls f_cls; static F_cap f_cap; static F_pct f_pct; static F_wpn f_ranged; static F_atk f_startatk; static F_melee f_forcemelee;
static uint8_t* p_morale[3];
std::string g173_troop_name(int id);
struct MoraleSave { std::vector<std::pair<int, float>> v[3]; } g_morale;
static void *g_morale_env = nullptr, *g_morale_hero = nullptr;   // the battle (environment and Nobleman) whose morale is kept: saved at its first F6, given back at every take; forgotten when the battle is left
static void mwalk(uint8_t* n, std::vector<std::pair<int, float>>& v, int d) { if (!n || d > 40) return; mwalk(at<uint8_t*>(n, 0), v, d + 1); v.push_back({at<int>(n, 0x1c), at<float>(n, 0x20)}); mwalk(at<uint8_t*>(n, 8), v, d + 1); }
static int mput(uint8_t* n, const std::vector<std::pair<int, float>>& v, int d) { if (!n || d > 40) return 0; int k = 0; for (auto& q : v) if (q.first == at<int>(n, 0x1c)) { at<float>(n, 0x20) = q.second; ++k; } return k + mput(at<uint8_t*>(n, 0), v, d + 1) + mput(at<uint8_t*>(n, 8), v, d + 1); }
static void morale_save() { for (int i = 0; i < 3; ++i) { g_morale.v[i].clear(); mwalk(at<uint8_t*>(p_morale[i], 8), g_morale.v[i], 0); } }
static int morale_restore() { int k = 0; for (int i = 0; i < 3; ++i) k += mput(at<uint8_t*>(p_morale[i], 8), g_morale.v[i], 0); return k; }
static std::string morale_text() { char b[80]; snprintf(b, sizeof b, "morale %.3f / %.3f", f_pct(1), f_pct(2)); return b; }
static int soldiers_of(void* s) { int n = 0; uint8_t* h = (uint8_t*)s + 0x8b8; for (uint8_t* e = at<uint8_t*>(h, 8); e != h; e = at<uint8_t*>(e, 8)) if (at<void*>(e, 0x10)) ++n; return n; }
static void calm(void* m);
static void* make_one(int type, int team, V3 p, int seed, std::string* info) {   // probe B1: a new squad, the way the game builds the army before the battle
    int army = -1; for (uint8_t* q = at<uint8_t*>(p_squads, 8); q != p_squads && army < 0; q = at<uint8_t*>(q, 8)) { void* s = at<void*>(q, 0x10); if (!s || at<int>(s, 0x6cc) != team) continue; const int t = type_of(s); if (!f_cls(t, 0x2715) && !f_cls(t, 0x2712) && !f_cls(t, 0x2713)) army = at<int>(s, 0x73c); }
    const bool land = !f_cls(type, 0x2712) && !f_cls(type, 0x2713);
    void* s = f_new(0x9a8); { Seed sd(seed); f_sqnew(s, type, team); f_addsq(s, land ? army : -1, false, false); f_moveto(s, p.x, p.y, p.z); vf<F_vp>(s, 0x938)(s, nullptr); }   // as Environment::Environment does: new Squad, moveTo, Squad::initUnits(nullptr)
    const int n0 = soldiers_of(s), reg = at<int>(s, 0x6d0);
    if (!n0) { Seed sd(seed + 1); for (int i = 0; i < reg && i < 40; ++i) vf<F_vb>(s, 0x958)(s, false); }
    int i = 0; const int n = soldiers_of(s), cols = (int)ceilf(sqrtf(n * 1.5f)); uint8_t* h = (uint8_t*)s + 0x8b8;
    for (uint8_t* e = at<uint8_t*>(h, 8); e != h; e = at<uint8_t*>(e, 8), ++i) { void* m = at<void*>(e, 0x10); if (!m) continue; const V3 q = local(p, g_odir, -(i / cols) * 43.f, (i % cols - (cols - 1) * 0.5f) * 43.f); f_moveto(m, q.x, p.y, q.z); vf<F_v>(m, 0x1348)(m); calm(m); if (g_s.corpses) at<uint8_t>(m, 0x985) = 0, at<uint8_t>(m, 0x987) = 0; }
    char b[200]; snprintf(b, sizeof b, "type %d side %d army %d: %d soldiers made by the game, %d after addUnit (regiment %d)", type, team, land ? army : -1, n0, n, reg); *info = b;
    g_made.push_back(s); return s;
}
static void squad_prune(void* s);
static void unmake_one(void* s) {   // as Player::cleanUpSquads does: the soldiers and the squad destroyed, the squad out of the player's list
    std::vector<void*> men; uint8_t* h = (uint8_t*)s + 0x8b8; for (uint8_t* e = at<uint8_t*>(h, 8); e != h; e = at<uint8_t*>(e, 8)) if (void* m = at<void*>(e, 0x10)) men.push_back(m);
    for (void* m : men) { g_who.erase(m); vf<F_vb>(m, 0x10)(m, true); }
    squad_prune(s); f_rmsq(s, false); vf<F_vb>(s, 0x10)(s, true);
}
static void unmake() { int n = 0; for (void* s : g_made) if (in_list(p_squads, s)) { unmake_one(s); ++n; } g_made.clear(); if (n && g_take <= 3) slog("G17.3 restart: %d squads made by 'cria' removed", n); }
static size_t private_mb() { PROCESS_MEMORY_COUNTERS_EX m{}; GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&m, sizeof m); return m.PrivateUsage; }
static void probe_make() {   // B1: which types can be made in the middle of a battle, the game's caps, and the cost of making and removing them
    int sq[3] = {}; for (uint8_t* q = at<uint8_t*>(p_squads, 8); q != p_squads; q = at<uint8_t*>(q, 8)) { void* s = at<void*>(q, 0x10); if (s) { const int t = at<int>(s, 0x6cc); if (t >= 0 && t < 3) ++sq[t]; } }
    slog("G17.3 B1 before: squads side 1 %d side 2 %d; Game::getMaxArmyCap(1) = %d, (2) = %d", sq[1], sq[2], f_cap(1), f_cap(2));
    std::vector<std::string> types = words(g_s.probe_types); int k = 0;
    for (auto& nm : types) for (int team = 1; team <= 2; ++team) {
        const int id = troop_id(nm); if (!id) { slog("G17.3 B1 '%s': unknown unit", nm.c_str()); break; }
        const double t0 = now_s(); std::string info; void* s = make_one(id, team, local(g_org, g_odir, 500.f + 80.f * (k % 6), team == 1 ? -300.f : 300.f), 7000 + k, &info); const double t1 = now_s();
        int alive_ = 0, sumhp = 0; uint8_t* h = (uint8_t*)s + 0x8b8; for (uint8_t* e = at<uint8_t*>(h, 8); e != h; e = at<uint8_t*>(e, 8)) if (void* m = at<void*>(e, 0x10)) { if (!dead(m)) ++alive_; sumhp += (int)hp(m); }
        unmake_one(s); g_made.pop_back(); const double t2 = now_s();
        slog("G17.3 B1 '%s' %s: %s; alive %d, health %d; made in %.2f ms, removed in %.2f ms; still in the squad list: %d", nm.c_str(), team == 1 ? "allies" : "enemies", info.c_str(), alive_, sumhp, (t1 - t0) * 1000, (t2 - t1) * 1000, (int)in_list(p_squads, s)); ++k;
    }
    if (g_s.probe_cycles > 0) {
        const size_t m0 = private_mb(); const int o0 = at<int>(p_objs[1], 0x138); double worst = 0, sum = 0;
        for (int c = 0; c < g_s.probe_cycles; ++c) {
            const double t0 = now_s(); std::string i1, i2; void* a = make_one(1005, 1, local(g_org, g_odir, 500, -300), 9000 + c, &i1); void* b = make_one(1005, 2, local(g_org, g_odir, 500, 300), 9500 + c, &i2);
            unmake_one(a); unmake_one(b); g_made.clear(); const double d = (now_s() - t0) * 1000; sum += d; worst = fmax(worst, d);
            if (c % 10 == 9 || c == 0) slog("G17.3 B1 cycle %d: make 2 squads + remove them %.2f ms; models %d; private %.1f MB (%+.1f)", c + 1, d, at<int>(p_objs[1], 0x138), private_mb() / 1048576.0, ((double)private_mb() - (double)m0) / 1048576.0);
        }
        slog("G17.3 B1 %d cycles: mean %.2f ms, worst %.2f ms; models %d -> %d; private %+.1f MB", g_s.probe_cycles, sum / g_s.probe_cycles, worst, o0, at<int>(p_objs[1], 0x138), ((double)private_mb() - (double)m0) / 1048576.0);
    }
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
    slog("G17.3 SCENE OFF (%s) after %d takes: the squads go back to the game", why, g_take); title("");
}
static void shape(Actor& a, int n, float r) {   // places in the formation, centred on the start point
    const float s = a.space > 0 ? a.space : fmaxf(26.f, r * 2.4f); a.space = s; const int cols = a.form == F_LINE ? (n < 10 ? n : 10) : a.form == F_COLUMN ? 2 : (int)ceilf(sqrtf(n * 1.5f)), rows = (n + cols - 1) / cols;
    for (int i = 0; i < n; ++i) { const int row = i / cols, in = row == rows - 1 ? n - row * cols : cols; a.men[i].off_r = (i % cols - (in - 1) * 0.5f) * s; a.men[i].off_f = ((rows - 1) * 0.5f - row) * s; }
}
static bool restart(const char* why) {
    const double t0 = now_s(); refresh(); clear_field(); unmake(); int k0 = 0;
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
        for (size_t j = 0; j < a.steps.size();) if (a.steps[j].deleted) a.steps.erase(a.steps.begin() + j); else ++j;   // orders deleted by a button: gone from the next take on
        if (a.goff.size() == a.men.size()) for (size_t j = 0; j < a.men.size(); ++j) { a.men[j].off_f = a.goff[j].first; a.men[j].off_r = a.goff[j].second; }
        if (a.form0 >= 0) a.form = a.form0; a.lf = a.ld = 0; a.fire_left = 0; a.melee_with = -1; a.melee_until = 0;
        for (Step& s : a.steps) { if (s.ts >= 0) { s.lts = s.ts; s.lte = s.te; } s.ts = s.te = -1; s.begun = s.ended = s.fired = false; }
        a.next = 0; a.body = -1; a.deaths.clear(); a.over = a.wiped = false;
        if (nmoved && g_take < 1) slog("G17.3 WARNING %s: %d of %d places are not free ground; moved up to %.0f units", a.name.c_str(), nmoved, (int)a.men.size(), moved);
    }
    const int mk_ = morale_restore(); f_srand(1896);                          // morale of F6 back; one random sequence for the whole take, every take
    g_pb = false; g_pb_dir = 0; rec_clear();   // G17.5
    const double t2 = now_s(); g_reset_ms = (t2 - t0) * 1000; g_resets.push_back(g_reset_ms); ++g_take; g_t = g_pause = 0; g_frames = g_ndmg = g_nacc = g_squadups = 0; g_drift = 0; g_drifter = "-"; for (auto& a : g_s.actors) for (auto& k : a.men) k.resting = false; g_tr.clear(); g_pr.clear(); g_ev.clear(); g_run = true; g_r0 = now_s();
    slog("G17.3 take %d (%s): %d actors in %d squads, restart took %.2f ms (cleaning %.2f, creating %.2f); %s (%d values restored)", g_take, why, g_total, (int)g_s.actors.size(), g_reset_ms, (t1 - t0) * 1000, (t2 - t1) * 1000, morale_text().c_str(), mk_);
    title("SCENE PLAYING, TAKE " + std::to_string(g_take)); return true;
}
static void add_load(int n) {   // artificial load: more soldiers with AI in the squads outside of the script
    std::vector<void*> sq;
    for (uint8_t* q = at<uint8_t*>(p_squads, 8); q != p_squads; q = at<uint8_t*>(q, 8)) { void* s = at<void*>(q, 0x10); if (s && !g_asq.count(s) && at<int>(s, 0x6d8) > 1) sq.push_back(s); }
    if (sq.empty()) { slog("G17.3 load: no squad with more than one soldier outside of the script"); return; }
    for (int i = 0; i < n; ++i) vf<F_vb>(sq[i % sq.size()], 0x958)(sq[i % sq.size()], true);
    slog("G17.3 load: %d soldiers added to %d squads", n, (int)sq.size());
}
static void begin(void* env) {
    std::string err;
    g_warns.clear(); g_w_missing = 0; g_w_ignored = false;
    if (!load_script(&err)) { slog("G17.3 ERROR in %s: %s", script_path().c_str(), err.c_str()); warn(err); g_s = Script(); }   // G17.5b: never refused
    if (*p_finished) { slog("G17.3 refused: the battle has ended"); return; }
    g_hero = at<void*>(env, 0x8d0); g_player = g_hero ? squad_of(g_hero) : nullptr; if (!g_hero) { slog("G17.3 refused: no Nobleman"); msg("A CENA NAO COMECOU: NENHUM NOBLEMAN EM CAMPO"); return; }
    g_org = pos(g_hero); g_odir = facing(g_hero); if (g_s.has_origin) { g_org.x = g_s.ox; g_org.z = g_s.oz; g_odir = turned({0, 0, 1}, g_s.odeg); }
    g_who.clear(); g_asq.clear(); g_total = 0; tl_reset_on_begin();
    {   // G17.5b: script actors whose squad is not in the field (an old file, other troops) are skipped with a warning, never a refusal
        std::map<std::pair<int, int>, std::vector<void*>> field; std::unordered_set<long long> used;
        for (uint8_t* q = at<uint8_t*>(p_squads, 8); q != p_squads; q = at<uint8_t*>(q, 8)) { void* sq = at<void*>(q, 0x10); if (sq && sq != g_player) field[{at<int>(sq, 0x6cc), type_of(sq)}].push_back(sq); }
        for (size_t i = 0; i < g_s.actors.size();) {
            Actor& a = g_s.actors[i]; const auto& v = field[{a.team, a.type}]; std::string why;
            if (a.nth > (int)v.size()) why = "pede o esquadrao " + std::to_string(a.nth) + " desse tipo e ha " + std::to_string(v.size()) + " em campo";
            else if (!used.insert(a.team * 100000000LL + a.type * 1000LL + a.nth).second) why = "usa o mesmo esquadrao de outro ator";
            else if (!a.placed) { bool any = false; uint8_t* h = (uint8_t*)v[a.nth - 1] + 0x8b8; for (uint8_t* e = at<uint8_t*>(h, 8); e != h; e = at<uint8_t*>(e, 8)) { void* m = at<void*>(e, 0x10); if (m && !dead(m)) any = true; } if (!any) why = "tem o esquadrao ja morto e nao tem posicao"; }
            if (why.empty()) { ++i; continue; }
            warn("linha " + std::to_string(a.line) + ": ator " + a.name + " " + why + ": ignorado com suas " + std::to_string(a.steps.size()) + " ordens"); ++g_w_missing; g_s.actors.erase(g_s.actors.begin() + i);
        }
        if (g_w_missing) { sanitize_links(); slog("G17.5b: %d actors of the script are not in the field; the scene runs with the others", g_w_missing); }
    }
    if (g_s.freeze) {   // G17.3: every other squad of the field becomes an actor with no orders: nobody has AI
        std::unordered_set<void*> taken;
        for (Actor& a : g_s.actors) { int n = 0; for (uint8_t* q = at<uint8_t*>(p_squads, 8); q != p_squads; q = at<uint8_t*>(q, 8)) { void* sq = at<void*>(q, 0x10); if (sq && sq != g_player && at<int>(sq, 0x6cc) == a.team && type_of(sq) == a.type && ++n == a.nth) { taken.insert(sq); break; } } }
        std::map<std::pair<int, int>, int> cnt; int added = 0;
        for (uint8_t* q = at<uint8_t*>(p_squads, 8); q != p_squads; q = at<uint8_t*>(q, 8)) {
            void* sq = at<void*>(q, 0x10); if (!sq || sq == g_player) continue; const int tm = at<int>(sq, 0x6cc), ty = type_of(sq); if (tm != 1 && tm != 2) continue;
            const int nth = ++cnt[{tm, ty}]; if (taken.count(sq)) continue;
            bool any = false; uint8_t* h = (uint8_t*)sq + 0x8b8; for (uint8_t* e = at<uint8_t*>(h, 8); e != h; e = at<uint8_t*>(e, 8)) { void* m = at<void*>(e, 0x10); if (m && !dead(m)) any = true; }
            if (!any) continue;
            Actor x; const std::string nm = g173_troop_name(ty); x.name = std::string(tm == 1 ? "a_" : "i_") + (nm.empty() ? std::to_string(ty) : nm) + "_" + std::to_string(nth);
            while (actor_index(x.name) >= 0) x.name += "b";
            x.team = tm; x.type = ty; x.nth = nth; x.implicit = true; x.armour = g_s.armour; g_s.actors.push_back(x); ++added;
        }
        slog("G17.3 machinima: %d squads of the field join as actors with no orders; nobody has AI", added);
    }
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
        if (a.form == F_GAME && want == (int)was.size()) for (int i = 0; i < want; ++i) { const float x = was[i].x - c.x / have, z = was[i].z - c.z / have; a.men[i].off_f = x * a.dir.x + z * a.dir.z; a.men[i].off_r = -x * a.dir.z + z * a.dir.x; }
        else { if (a.form == F_GAME) a.form = F_BLOCK; shape(a, want, r); }
        a.goff.clear(); for (auto& k : a.men) a.goff.push_back({k.off_f, k.off_r}); a.form0 = a.form;
        a.order.clear(); int st = want > 3 ? want / 2 + 1 : 1; std::vector<bool> used(want); for (int i = 0, j = 0; i < want; ++i, j = (j + st) % want) { while (used[j]) j = (j + 1) % want; used[j] = true; a.order.push_back(j); }   // who dies first: spread over the formation, always the same
        g_total += want;
        slog("G17.3 actor %s: squad %d of type %d side %d, %d soldiers (%d in the field), formation %s space %.0f radius %.0f, start (%.1f, %.1f) direction (%.3f, %.3f), protection %s, %d instructions", a.name.c_str(), a.nth, a.type, a.team, want, have, kForm[a.form], a.space, r,
             a.start.x, a.start.z, a.dir.x, a.dir.z, a.armour == 1 ? "invincible" : a.armour == 2 ? "health refilled" : "none", (int)a.steps.size());
        if (a.form != F_GAME && a.space < r * 2) slog("G17.3 WARNING %s: %.0f units between soldiers of radius %.0f: bodies overlap", a.name.c_str(), a.space, r);
    }
    { bool cut = false; for (Actor& a : g_s.actors) for (size_t i = 0; i < a.steps.size();) { Step& st = a.steps[i]; if (!st.tgt.empty() && ((st.tgti = actor_index(st.tgt)) < 0 || &g_s.actors[st.tgti] == &a)) { warn("linha " + std::to_string(st.line) + ": alvo invalido '" + st.tgt + "' (instrucao ignorada)"); a.steps.erase(a.steps.begin() + i); cut = true; } else ++i; }
      if (cut) sanitize_links(); }   // G17.5b
    if (!err.empty()) { slog("G17.3 ERROR: %s", err.c_str()); warn(err); msg("A CENA NAO COMECOU: " + err); g_who.clear(); g_asq.clear(); return; }
    g_limits[0] = *p_lim; g_limits[1] = *p_sud; *p_lim = *p_sud = 0; g_take = 0; g_mem0 = 0; g_resets.clear(); g_ref.clear(); g_evref.clear(); g_dev_worst = 0; g_sounds.clear(); g_delayed.clear(); g_on = true;
    if (g_s.hero) vf<F_inv>(g_hero, 0xd58)(g_hero, true, 0.f, false);
    float deg = atan2f(-g_odir.x, g_odir.z) * 57.29578f;
    slog("G17.3 SCENE ON: %d actors in %d squads; origin = %.1f %.1f %.1f (put this in 'origem' to fix the place); outside of the script: %s; pushing %s; bodies %s; time limits %.0f+%.0f s off; %d takes", g_total, (int)g_s.actors.size(), g_org.x, g_org.z, deg,
         g_s.freeze ? "still" : "AI", g_s.push ? "as in the game" : "off", g_s.corpses ? "stay" : "as in the game", g_limits[0], g_limits[1], g_s.reps);
    if (g_total > g_s.limit) slog("G17.3 WARNING: %d actors, above limite_atores = %d: the drawing may become slow; nothing is refused", g_total, g_s.limit);
    for (size_t a = 0; a < g_s.actors.size(); ++a) for (size_t b = a + 1; b < g_s.actors.size(); ++b) {   // squads that begin on top of each other
        float best = 1e9f; for (auto& x : g_s.actors[a].men) for (auto& y : g_s.actors[b].men) best = fminf(best, dist(local(g_s.actors[a].start, g_s.actors[a].dir, x.off_f, x.off_r), local(g_s.actors[b].start, g_s.actors[b].dir, y.off_f, y.off_r)));
        if (best < 20) slog("G17.3 WARNING: %s and %s begin %.0f units from each other: bodies overlap", g_s.actors[a].name.c_str(), g_s.actors[b].name.c_str(), best);
    }
    if (g_s.load > 0) add_load(g_s.load);
    if (g_morale_env != env || g_morale_hero != g_hero) { morale_save(); g_morale_env = env; g_morale_hero = g_hero; slog("G17.3 morale at the first F6 of this battle: %s (%d + %d + %d values kept)", morale_text().c_str(), (int)g_morale.v[0].size(), (int)g_morale.v[1].size(), (int)g_morale.v[2].size()); }
    else slog("G17.3 morale now %s; every take starts from the first F6 of this battle", morale_text().c_str());
    if (g_s.probe_cycles || !g_s.probe_types.empty()) probe_make();
    if (g_s.freeze) { int n = 0; for (uint8_t* e = at<uint8_t*>(p_models + 0x128, 8); e != p_models + 0x128; e = at<uint8_t*>(e, 8)) { void* m = at<void*>(e, 0x10); const uint64_t v = m ? (uint64_t)(*(uint8_t**)m - GB) : 0; if (v == 0x16a5a48 && !dead(m) && frozen(m)) { calm(m); ++n; } } slog("G17.3 %d soldiers outside of the script stand still", n); }
    if (restart("F6")) stats("start");
}
static void finish_take(const char* why) {
    g_run = false; const double real = now_s() - g_r0 - g_pause; float dev = 0; int bad = 0, left = 0;
    if (g_take == 1) { g_ref = g_tr; g_evref = g_ev; g_prref = g_pr; }
    { int said = 0; const size_t nm = g_tr.empty() ? 0 : g_tr[0].size(); for (size_t j = 0; j < nm && said < 4; ++j) for (size_t i = 0; i < g_tr.size() && i < g_ref.size(); ++i) if (dist(g_tr[i][j], g_ref[i][j]) > 0.5f) {
        ++said; std::string who; size_t c = j; for (auto& a : g_s.actors) { if (c < a.men.size()) { who = a.name + " soldier " + std::to_string(c + 1); break; } c -= a.men.size(); }
        for (size_t q = i ? i - 1 : 0; q < i + 3 && q < g_tr.size() && q < g_ref.size(); ++q) slog("G17.3 DIFF take %d t=%.1f %s: (%.1f, %.1f) here, (%.1f, %.1f) in take 1 | here %s | take 1 %s", g_take, (q + 1) * 0.1, who.c_str(), g_tr[q][j].x, g_tr[q][j].z, g_ref[q][j].x, g_ref[q][j].z, say(g_pr[q][j]).c_str(), say(g_prref[q][j]).c_str());
        break; } }
    for (size_t i = 0; i < g_tr.size() && i < g_ref.size(); ++i) for (size_t j = 0; j < g_tr[i].size() && j < g_ref[i].size(); ++j) dev = fmaxf(dev, dist(g_tr[i][j], g_ref[i][j]));
    for (size_t i = 0; i < g_ev.size() || i < g_evref.size(); ++i) if (i >= g_ev.size() || i >= g_evref.size() || g_ev[i] != g_evref[i]) ++bad;
    g_dev_worst = fmaxf(g_dev_worst, dev); for (auto& a : g_s.actors) left += living(a);
    slog("G17.3 TAKE %d END (%s): scene %.3f s, real %.3f s (x%.3f), %d updates; versus take 1: position %.3f units, samples %d/%d, events different %d of %d; living %d of %d; standing actors pushed up to %.2f units (%s); damage calls %d accepted %d; restart %.2f ms; %s",
         g_take, why, g_t, real, real / (g_t > 0 ? g_t : 1), g_frames, dev, (int)g_tr.size(), (int)g_ref.size(), bad, (int)g_ev.size(), left, g_total, g_drift, g_drifter.c_str(), g_ndmg, g_nacc, g_reset_ms, morale_text().c_str());
    stats("end"); title("SCENE ENDED: BACKSPACE RESTARTS, F6 LEAVES"); g_ended = now_s();
    if (g_take == g_s.reps && g_s.reps > 1) {
        double s = 0, mx = 0; for (double r : g_resets) { s += r; if (r > mx) mx = r; }
        slog("G17.3 ALL %d TAKES DONE: restart mean %.2f ms, worst %.2f ms; worst position difference %.3f units", g_s.reps, s / g_resets.size(), mx, g_dev_worst);
    }
}
static bool flown(int type) { return type == 1061 || type == 1034 || type == 1035; }   // G17.6: plane, airship, frigate: moved by the scene, not by the navigation
typedef void (SYSV* F_setrot6)(void*, float, float, float);
static float wrapd(float d) { while (d > 180) d -= 360; while (d < -180) d += 360; return d; }
static void face_dir(Man& k, V3 dir) {   // turns the model itself; the sign of the yaw is learned on the first turn
    static F_setrot6 setrot = (F_setrot6)(GB + 0xb08710); void* m = k.m; const V3 r = at<V3>(m, 0xc0), f = facing(m);
    const float a0 = atan2f(f.x, f.z) * 57.29578f, a1 = atan2f(dir.x, dir.z) * 57.29578f, dl = wrapd(a1 - a0); if (fabsf(dl) < 0.3f) return;
    setrot(m, r.x, r.y + k.ysign * dl, r.z); const V3 f2 = facing(m); const float a2 = atan2f(f2.x, f2.z) * 57.29578f;
    if (fabsf(wrapd(a2 - a1)) > fabsf(dl) * 0.5f) { k.ysign = -k.ysign; setrot(m, r.x, r.y + k.ysign * dl, r.z); slog("G17.6 flyer: yaw sign learned %+.0f", k.ysign); }
}
static void kill_man(Actor& a, int i, const std::string& anim) {
    void* m = a.men[i].m; if (!alive(a.men[i])) return;
    std::string want = anim; if (want.empty()) want = i % 2 ? "death2" : "death1";
    const Str n = mk(want); if (vf<F_has>(m, 0x9d8)(m, &n)) { if (!(at<uint8_t>(m, 0xd20) & 1)) at<Str>(m, 0xd20) = n; } else if (!anim.empty() && g_take <= 1) slog("G17.3 %s: this soldier has no animation '%s'", a.name.c_str(), anim.c_str());
    const V3 d = facing(m), p = pos(m); void* by = at<void*>(m, 0xf90); at<void*>(m, 0xf90) = nullptr;                               // no killer; pushed back from the front
    at<V3>(m, 0xaa8) = {p.x + d.x * 50, p.y, p.z + d.z * 50}; invinc(m) = 0; a.men[i].st = 0;
    Seed sd(5000 + g_who[m].first * 300 + i); g_dying = true; vf<F_v>(m, 0xad0)(m); g_dying = false; at<void*>(m, 0xf90) = by;
}
static void end_step(Actor& a, int i, const char* how) { Step& s = a.steps[i]; if (s.ended) return; s.ended = true; s.te = (float)g_t; const V3 c = centre(a); if (living(a)) event("%s %s %s at (%.1f, %.1f)", a.name.c_str(), kAct[s.act], how, c.x, c.z); else event("%s %s %s", a.name.c_str(), kAct[s.act], how); }
static void start_step(Actor& a, int i) {
    Step& s = a.steps[i]; s.begun = true; s.ts = (float)g_t; const char* trig = s.trig == T_TIME ? " [t=]" : s.trig == T_AFTER ? " [apos]" : s.trig == T_REACH ? " [chega]" : "";
    event("%s line %d begins %s %g %g%s", a.name.c_str(), s.line, kAct[s.act], s.a, s.b, trig);
    if (s.act == S_MAKE) { std::string info; const double t0 = now_s(); make_one(s.ctype, s.cteam, local(g_org, g_odir, s.a, s.b), 8000 + i, &info); slog("G17.3 B1 take %d t=%.3f %s: cria %s, %.2f ms", g_take, g_t, a.name.c_str(), info.c_str(), (now_s() - t0) * 1000); end_step(a, i, "made"); return; }
    if (s.act == S_GONE) { for (Man& k : a.men) if (alive(k)) { g_who.erase(k.m); vf<F_vb>(k.m, 0x10)(k.m, true); k.gone = true; } squad_prune(a.squad); end_step(a, i, "removed"); return; }
    if (s.act == S_MELEE) {
        Actor& b = g_s.actors[s.tgti]; const int me = (int)(&a - &g_s.actors[0]);
        f_forcemelee(a.squad, b.squad); a.melee_with = s.tgti; b.melee_with = me; a.melee_until = b.melee_until = g_t + s.a;
        slog("G17.3 B2 take %d t=%.3f melee %s -> %s for %.1f s: squad target %p (wanted %p), engage %d", g_take, g_t, a.name.c_str(), b.name.c_str(), s.a, at<void*>(a.squad, 0x858), b.squad, (int)at<uint8_t>(a.squad, 0x6ac));
    }
    if (s.act == S_FORM) {
        a.form = (int)s.a;
        if (a.form == F_GAME && a.goff.size() == a.men.size()) for (size_t j = 0; j < a.men.size(); ++j) { a.men[j].off_f = a.goff[j].first; a.men[j].off_r = a.goff[j].second; }
        else { float rr = 18; for (auto& k : a.men) if (alive(k)) { rr = radius(k.m); break; } shape(a, (int)a.men.size(), rr); }
    }
    if (s.act == S_FIRE) { a.fire_left = (int)s.b; a.fire_next = 0; a.burst_left = 0; }
    if (s.act == S_SHOOT) { a.fire_next = g_t; a.burst_left = 0; }   // G17.6: staged ATIRA
    if (s.act == S_DIE) {   // goes on beside the movement: the others keep walking
        std::vector<int> who; for (int j : a.order) if (alive(a.men[j])) { bool q = false; for (auto& d : a.deaths) if (d.second.second == j) q = true; if (!q) who.push_back(j); }
        const int n = s.a < 0 ? (int)who.size() : (int)fminf(s.a, (float)who.size()); if (s.a > who.size()) slog("G17.3 WARNING %s line %d: asks for %g deaths, %d living", a.name.c_str(), s.line, s.a, (int)who.size());
        for (int j = 0; j < n; ++j) a.deaths.push_back({g_t + (n > 1 ? s.over * j / (n - 1) : 0), {i, who[j]}});
        if (!n) end_step(a, i, "ended"); return;
    }
    if (a.body >= 0) { end_step(a, a.body, "interrupted"); }
    a.body = i; a.body_t = g_t;
    float fw = s.a, rt = s.b; if (s.act == S_FORM) { fw = a.lf; rt = a.ld; } else if (s.act == S_WALK || s.act == S_RUN) { a.lf = s.a; a.ld = s.b; }
    for (Man& k : a.men) {
        if (!alive(k)) continue; void* mv = move_of(k.m);
        if (s.act == S_WALK || s.act == S_RUN || s.act == S_FORM) { k.goal = local(a.start, a.dir, fw + k.off_f, rt + k.off_r); k.goal.y = 0; k.from = dist(pos(k.m), k.goal); k.st = k.from > 4; if (k.st && flown(a.type)) { k.goal.y = pos(k.m).y; k.st = 3; } else if (k.st) { vf<F_vb>(k.m, 0x1568)(k.m, s.act == S_RUN); vf<F_v>(k.m, 0x15f0)(k.m); vf<F_move>(mv, 0x440)(mv, k.goal, 0.f, true); } }
        else { if (k.st == 1) vf<F_vb>(mv, 0x400)(mv, false); k.st = s.act == S_LOOK || s.act == S_FIRE ? 2 : 0; k.goal = turned(a.dir, s.a); }
    }
}
static int g_proj_before = -1; static double g_proj_check = 0; static std::string g_proj_who;
static long g_shots = 0, g_shots_noweapon = 0; static long g_vs_calls = 0, g_vs_req = 0, g_vs_empty = 0;   // G17.8b
static void volley(Actor& a, const Actor* tgt = nullptr) {   // one shot of every living soldier by the game's own attack (G17.6: aimed at the target actor if there is one; fixed seed per shot)
    int n = 0, w = 0; const int before = count_list(p_proj + 0x128); const int ai = (int)(&a - &g_s.actors[0]);
    std::vector<void*> tg; if (tgt) for (auto& t : tgt->men) if (alive(t)) tg.push_back(t.m);
    int j = 0; for (Man& k : a.men) if (alive(k)) { ++n; void* wp = f_ranged(k.m); if (!wp) { ++g_shots_noweapon; continue; } ++w; ++g_shots;
        if (!tg.empty()) vf<F_vp>(k.m, 0xef8)(k.m, tg[j++ % tg.size()]);
        Seed sd(9000 + ai * 977 + a.fire_n * 31 + j); typedef void (SYSV* F_wp)(void*, void*); typedef void (SYSV* F_snd)(void*, bool);
        static F_wp eff = (F_wp)(GB + 0x109cb70), shoot = (F_wp)(GB + 0x120b740); static F_snd snd = (F_snd)(GB + 0x109a470);   // Game3DModel::attackEffect, CWModel::shootProjectile, Game3DModel::playAttackSound
        g_force_arm = true; const int pj = count_list(p_proj + 0x128); f_startatk(k.m, wp); eff(k.m, wp); shoot(k.m, wp);
        { const long s0 = g_snd_req, t0 = g_thr_req; snd(k.m, false); const long ns = (long)((at<uint64_t>(k.m, 0xf38) - at<uint64_t>(k.m, 0xf30)) / 24);   // G17.8b probe
          ++g_vs_calls; g_vs_req += g_snd_req - s0; if (ns == 0) ++g_vs_empty;
          if (g_probe && g_take <= 3 && j <= 1) slog("G17.8b staged shot t=%.3f %s: playAttackSound list of the soldier = %ld names, sound requests made = %ld, throttled = %ld; weapon %p", g_t, a.name.c_str(), ns, g_snd_req - s0, g_thr_req - t0, wp); }
        g_force_arm = false;
        if (count_list(p_proj + 0x128) > pj) ++g_used; else ++g_started; }
    ++a.fire_n;
    if (g_take <= 3) slog("G17.6 take %d t=%.3f %s volley %d: %d soldiers, %d with a ranged weapon; projectiles before %d, right after %d; anim %s", g_take, g_t, a.name.c_str(), a.fire_n, n, w, before, count_list(p_proj + 0x128), [&]{ for (auto& k : a.men) if (alive(k)) return rd((uint8_t*)k.m + 0x4f8); return std::string("-"); }().c_str());
    g_proj_before = before; g_proj_check = g_t + 0.5; g_proj_who = a.name;
}
static void drive_probes() {   // B2: aimed fire and the end of a melee
    for (Actor& a : g_s.actors) {
        if (false && body_act(a) == S_SHOOT && living(a)) {   // G17.6: the real fire of the G17.3 probe is replaced by the staged fire
            const Step& s = a.steps[a.body]; Actor& b = g_s.actors[s.tgti]; std::vector<void*> tg; for (auto& k : b.men) if (alive(k)) tg.push_back(k.m);
            int i = 0; for (auto& k : a.men) if (alive(k)) { if (!tg.empty()) { vf<F_vp>(k.m, 0xef8)(k.m, tg[i++ % tg.size()]); o_use(k.m); } }
        }
        if (a.melee_with >= 0 && g_t >= a.melee_until) {
            vf<F_vp>(a.squad, 0x9d0)(a.squad, nullptr); vf<F_vb>(a.squad, 0xbf8)(a.squad, false); for (auto& k : a.men) if (alive(k)) calm(k.m);
            if (g_take <= 3) slog("G17.3 B2 take %d t=%.3f melee over for %s: %d of %d alive", g_take, g_t, a.name.c_str(), living(a), (int)a.men.size());
            a.melee_with = -1;
        }
    }
    if (g_proj_check > 0 && g_t >= g_proj_check) { if (g_take <= 3) slog("G17.3 B2 take %d t=%.3f %s: projectiles in the field 0.5 s after the volley %d (before %d)", g_take, g_t, g_proj_who.c_str(), count_list(p_proj + 0x128), g_proj_before); g_proj_check = 0; }
}
static void run_body(Actor& a) {
    if (a.body < 0) return;
    Step& s = a.steps[a.body]; const double el = g_t - a.body_t; int busy = 0;
    if (s.act == S_SHOOT && s.tgti >= 0) {   // G17.6: staged fire at an actor: turn to him, the game's attack at the interval, no damage
        const Actor& b = g_s.actors[s.tgti]; std::vector<V3> tp; for (auto& t : b.men) if (alive(t)) tp.push_back(pos(t.m));
        int j = 0; for (Man& k : a.men) if (alive(k) && !tp.empty()) { const V3 q = tp[j++ % tp.size()]; void* mv = move_of(k.m); vf<F_rot>(mv, 0x3e8)(mv, q, 1.f, false); }
        if (el < s.a - 1e-4) {
            if (a.burst_left > 0 && g_t >= a.burst_next) { volley(a, &b); --a.burst_left; a.burst_next = g_t + 0.15; }
            if (g_t >= a.fire_next && el > 0.35) { volley(a, &b); a.burst_left = s.burst - 1; a.burst_next = g_t + 0.15; a.fire_next = g_t + s.iv; }
        }
    }
    if (s.act == S_WAIT || s.act == S_SHOOT || s.act == S_MELEE) {
        if (el >= s.a - 1e-4) {
            if (s.act != S_WAIT && s.tgti >= 0 && g_take <= 5) { const Actor& b = g_s.actors[s.tgti]; float h = 0, h0 = 0; for (const Man& k : b.men) { h0 += k.hp0; if (alive(k)) h += hp(k.m); } slog("G17.3 B2 take %d t=%.3f %s %s %s over: target %d of %d living, health %.0f of %.0f", g_take, g_t, a.name.c_str(), kAct[s.act], b.name.c_str(), living(b), (int)b.men.size(), h, h0); }
            end_step(a, a.body, "ended"); a.body = -1;
        }
        return;
    }
    for (size_t i = 0; i < a.men.size(); ++i) {
        Man& k = a.men[i]; if (!k.st || !alive(k)) continue; void* mv = move_of(k.m); const V3 p = pos(k.m);
        if (k.st == 3) {   // G17.6: flown by the scene: straight line, same height, faster when running
            const float v = (s.act == S_RUN ? 500.f : 250.f) * *p_ft * *p_spd; const float dx = k.goal.x - p.x, dz = k.goal.z - p.z, L = hypotf(dx, dz);
            if (L > 1) face_dir(k, V3{dx / L, 0, dz / L});
            if (L <= v) { f_moveto(k.m, k.goal.x, p.y, k.goal.z); k.st = 0; } else f_moveto(k.m, p.x + dx / L * v, p.y, p.z + dz / L * v);
            busy += k.st != 0; continue;
        }
        if (k.st == 2 && flown(a.type)) { face_dir(k, k.goal); k.st = 0; continue; }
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
    if (s.act == S_FIRE) {
        if (a.burst_left > 0 && g_t >= a.burst_next) { volley(a); --a.burst_left; a.burst_next = g_t + 0.15; }
        if (a.fire_left > 0) { if (g_t >= a.fire_next) { volley(a); --a.fire_left; a.burst_left = s.burst - 1; a.burst_next = g_t + 0.15; a.fire_next = g_t + s.iv; } return; }
        if (a.burst_left > 0) return;
        if (g_t < a.fire_next) return;
        end_step(a, a.body, "fired"); a.body = -1; return;
    }
    if (s.act != S_LOOK) {
        float worst = 0; int bad = 0, n = 0; for (Man& k : a.men) if (alive(k)) { const float d = dist(pos(k.m), k.goal); ++n; if (d > 12) ++bad; worst = fmaxf(worst, d); }
        if (bad) { char b[120]; snprintf(b, sizeof b, "STOPPED SHORT: %d of %d soldiers not at their place, the worst %.1f units away, %.2f s,", bad, n, worst, el); if (g_take <= 3) slog("G17.3 WARNING %s line %d: %d of %d soldiers stopped up to %.1f units from the point; the script goes on", a.name.c_str(), s.line, bad, n, worst); end_step(a, a.body, b); { char m[120]; snprintf(m, sizeof m, ": PONTO INALCANCAVEL, %d DE %d PARARAM A %.0f DO DESTINO", bad, n, worst); std::string u = a.name; for (char& c : u) c = (char)toupper((unsigned char)c); ui_msg(u + m); } }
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
        if (s.deleted) { s.ended = true; ++a.next; continue; }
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
    slog("G17.3 second %d: outside of the script %d soldiers, %d moving, %d shooting; squad updates %d |%s", g_frames / 60, others, mv, at_, g_squadups, d.c_str()); g_squadups = 0;
}

// ---- G17.3 buttons (Director Mode). The window thread only queues clicks (g173_mouse) and the right button (g173_look); the rest runs here.
bool g99f_active(); bool g99f_dir_hud_shown(); bool g99f_dir_paused(); void g99f_dir_set_paused(void*, bool); void g99f_dir_hud_force(bool);
// G17.4: F7 and F9 no longer keep their own state (F7 timeline, F9 = H)
static std::atomic<int> g_look{0}; static std::mutex g_uimx; struct UiClick { float fx, fy; int kind = 1; }; static std::vector<UiClick> g_clicks;
bool g173_look() { return g_look.load(std::memory_order_relaxed) != 0; }
void g173_mouse(int kind, float fx, float fy) {   // 1 left click, 2 right down, 3 right up; fx, fy in 0..1 of the game picture, from the top left
    if (kind == 2) g_look.store(1); else if (kind == 3) g_look.store(0);
    else if (kind == 1 || kind == 4 || kind == 5) { std::lock_guard<std::mutex> l(g_uimx); if (kind == 4 && !g_clicks.empty() && g_clicks.back().kind == 4) g_clicks.back() = {fx, fy, 4}; else if (g_clicks.size() < 32) g_clicks.push_back({fx, fy, kind}); }   // G17.5: 4 drag, 5 release
}
typedef void (SYSV* F_fill)(void*, float, float, int, float, float, float); typedef void (SYSV* F_tf)(void*, const void*, int, int, int);
typedef void (SYSV* F_text)(void*, const void*); typedef void (SYSV* F_scale)(void*, float, float, float); typedef void (SYSV* F_col)(void*, int); typedef void (SYSV* F_vis)(void*, int);
typedef float (SYSV* F_hit)(void*, float, float, V3*, void*, bool, bool);
static F_v f_spr; static F_fill f_fill; static F_tf f_tf; static F_text f_text; static F_scale f_scale; static F_col f_col; static F_vis f_vis;
struct Box { void *f = nullptr, *t = nullptr; float x = 0, y = 0, w = 0, h = 0, ts = 0.42f; std::string shown; int col = -1, vis = -1; };
enum { B_WALK, B_RUN, B_LOOK, B_WAIT, B_DIE, B_GONE, B_FIRE, B_LINE, B_COL, B_BLOCK, B_GAME, B_PLAY, B_START, B_RESET, B_DEL, B_N };
static const char* const kBtn[B_N] = {"ANDAR", "CORRER", "OLHAR", "ESPERAR", "MORRER", "REMOVER", "ATIRAR", "LINHA", "COLUNA", "BLOCO", "JOGO", "RODAR", "START", "RESET", "APAGAR"};
enum { SUB_NONE, SUB_WAIT, SUB_DIE };
static const char* const kSubWait[3] = {"1 S", "2 S", "5 S"}; static const char* const kSubWaitV[3] = {"1", "2", "5"};
static const char* const kSubDie[5] = {"UM", "2", "3", "5", "TODOS"}; static const char* const kSubDieV[5] = {"1", "2", "3", "5", "todos"};
static const int kSubN = 5, kQueue = 10, kMarks = 64, kDots = 48;
static void *g_root = nullptr, *g_top = nullptr; static Box g_bar, g_btn[B_N], g_sub[kSubN], g_qb[kQueue], g_status; static Box g_mark[kMarks], g_dot[kDots];
static int g_sel = -1, g_mode = -1, g_subm = SUB_NONE; static std::string g_msg; static double g_msg_t = 0;
static std::vector<int> g_qmap;
static const int kMk = 48, kLn = 900, kEnd = 96;
static Box g_mk[kMk], g_ln[kLn], g_end[kEnd]; static int g_mk_actor[kMk], g_mk_n = 0, g_ln_n = 0, g_end_n = 0;
struct Order { int actor; std::string text; }; static std::vector<Order> g_orders;
static double g_ui_cost = 0, g_ui_worst = 0, g_pick_cost = 0, g_pick_worst = 0, g_ui_log = 0; static int g_ui_n = 0, g_pick_n = 0, g_pick_seen = 0;
static bool g_yup = true, g_backed = false; static float SWu = 569, SHu = 320;
static void msg(const std::string& m) { g_msg = m; g_msg_t = now_s(); slog("G17.3 buttons: %s", m.c_str()); }
static void ui_msg(const std::string& m) { msg(m); }

// ---- the script file, edited in place: the hand-written lines and comments stay
static std::string norm(std::string l) { if (l.rfind("\xEF\xBB\xBF", 0) == 0) l.erase(0, 3); return low(l.substr(0, l.find_first_of("#;"))); }
static bool read_lines(std::vector<std::string>* L, bool* crlf) {
    L->clear(); *crlf = true; FILE* f = fopen(script_path().c_str(), "rb"); if (!f) return true;
    std::string all; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) all.append(b, n); fclose(f);
    *crlf = all.empty() || all.find("\r\n") != std::string::npos;
    size_t p = 0; while (p < all.size()) { size_t e = all.find('\n', p); if (e == std::string::npos) e = all.size(); std::string l = all.substr(p, e - p); if (!l.empty() && l.back() == '\r') l.pop_back(); L->push_back(l); p = e + 1; }
    return true;
}
static bool write_lines(const std::vector<std::string>& L, bool crlf) {
    const std::string path = script_path(), tmp = path + ".tmp";
    if (!g_backed) { CopyFileA(path.c_str(), (path + ".bak").c_str(), FALSE); g_backed = true; }
    FILE* f = fopen(tmp.c_str(), "wb"); if (!f) return false;
    for (auto& l : L) { fputs(l.c_str(), f); fputs(crlf ? "\r\n" : "\n", f); }
    if (fclose(f) != 0) return false;
    return MoveFileExA(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}
static int block_of(const std::vector<std::string>& L, const std::string& name, int* end) {
    int st = -1;
    for (int i = 0; i < (int)L.size(); ++i) {
        const std::string n = norm(L[i]); if (n.empty() || n[0] != '[') continue;
        if (st >= 0) { *end = i; return st; }
        const std::vector<std::string> w = words(n.substr(1, n.find(']') == std::string::npos ? std::string::npos : n.find(']') - 1));
        if (w.size() == 2 && w[0] == "ator" && w[1] == name) st = i;
    }
    *end = (int)L.size(); return st;
}
static float deg_of(V3 from, V3 to) { return atan2f(from.x * to.z - from.z * to.x, from.x * to.x + from.z * to.z) * 57.29578f; }
static bool file_add(Actor& a, const std::string& line, std::string* err) {
    std::vector<std::string> L; bool crlf; read_lines(&L, &crlf); char b[160];
    int cs = -1; bool org = false;
    for (int i = 0; i < (int)L.size(); ++i) { const std::string n = norm(L[i]); if (n.empty()) continue; if (n[0] == '[') { if (cs >= 0) break; if (n.rfind("[cena", 0) == 0) cs = i; continue; } if (cs >= 0 && n.rfind("origem", 0) == 0) org = true; }
    if (!org) {   // the place of the scene is fixed in the file, so that every F6 puts the squads in the same spots
        snprintf(b, sizeof b, "origem = %.1f %.1f %.1f", g_org.x, g_org.z, atan2f(-g_odir.x, g_odir.z) * 57.29578f);
        if (cs >= 0) L.insert(L.begin() + cs + 1, b); else { L.insert(L.begin(), ""); L.insert(L.begin(), b); L.insert(L.begin(), "[cena]"); }
        g_s.has_origin = true; g_s.ox = g_org.x; g_s.oz = g_org.z; g_s.odeg = atan2f(-g_odir.x, g_odir.z) * 57.29578f;
    }
    int end; const int st = block_of(L, a.name, &end);
    if (st < 0) {
        std::string nm = g173_troop_name(a.type); if (nm.empty()) nm = std::to_string(a.type);
        const V3 v{a.start.x - g_org.x, 0, a.start.z - g_org.z};
        L.push_back(""); L.push_back("[ator " + a.name + "]");
        snprintf(b, sizeof b, "tropa = %s %s %d", a.team == 1 ? "aliados" : "inimigos", nm.c_str(), a.nth); L.push_back(b);
        snprintf(b, sizeof b, "posicao = %.1f %.1f", v.x * g_odir.x + v.z * g_odir.z, -v.x * g_odir.z + v.z * g_odir.x); L.push_back(b);
        snprintf(b, sizeof b, "direcao = %.1f", deg_of(g_odir, a.dir)); L.push_back(b);
        snprintf(b, sizeof b, "formacao = %s", kForm[a.form0 >= 0 ? a.form0 : F_GAME]); L.push_back(b);
        snprintf(b, sizeof b, "soldados = %d", (int)a.men.size()); L.push_back(b);
        L.push_back(line);
    } else {
        int e = end; while (e > st + 1 && norm(L[e - 1]).empty() && L[e - 1].find('#') == std::string::npos) --e;
        L.insert(L.begin() + e, line);
    }
    if (!write_lines(L, crlf)) { *err = "NAO CONSEGUI GRAVAR O ARQUIVO"; return false; }
    return true;
}
static bool file_del(const Actor& a, const std::string& text, int nth, std::string* err) {
    std::vector<std::string> L; bool crlf; read_lines(&L, &crlf); int end; const int st = block_of(L, a.name, &end);
    if (st < 0) { *err = "O ATOR NAO ESTA NO ARQUIVO"; return false; }
    for (int i = st + 1; i < end; ++i) if (norm(L[i]) == text && nth-- == 0) { L.erase(L.begin() + i); if (!write_lines(L, crlf)) { *err = "NAO CONSEGUI GRAVAR O ARQUIVO"; return false; } return true; }
    *err = "A ORDEM NAO ESTA MAIS NO ARQUIVO"; return false;
}
static void apply_orders();
static void apply_orders_pb() {   // G17.5: an order given while watching the recording goes into the file at that time; RESET records again
    if (g_orders.empty()) return; for (const Order& o : g_orders) { Actor& a = g_s.actors[o.actor]; char b[48]; snprintf(b, sizeof b, "t=%.3f ", floor(g_t * 1000) / 1000); const std::string line = b + o.text; Step st; std::string err = parse_step(line, 0, &st); if (err.empty()) file_add(a, line, &err); if (!err.empty()) { msg(err); continue; } a.steps.push_back(st); g_rec_stale = true; msg("ORDEM GRAVADA EM t=" + std::string(b + 2) + "A GRAVACAO FICOU VELHA: AO VIVO OU RESET GRAVA DE NOVO"); slog("G17.5 order while watching: %s <- %s", a.name.c_str(), line.c_str()); }
    g_orders.clear();
}
static void apply_orders() {   // after the clock moved: the order starts in this update, and its t= is this update's time
    for (const Order& o : g_orders) {
        Actor& a = g_s.actors[o.actor]; if (!living(a)) { msg(a.name + " NAO TEM NINGUEM VIVO"); continue; }
        char b[48]; snprintf(b, sizeof b, "t=%.3f ", floor(g_t * 1000) / 1000); const std::string line = b + o.text;
        Step st; std::string err = parse_step(line, 0, &st); if (err.empty()) file_add(a, line, &err);
        if (!err.empty()) { msg(err); continue; }
        a.steps.push_back(st); a.over = false; event("%s order from a button: %s", a.name.c_str(), line.c_str());
        if (g_take <= 3 || g_s.test_ui) slog("G17.3 buttons: %s <- %s (written to the file)", a.name.c_str(), line.c_str());
    }
    g_orders.clear();
}


// ---- G17.4 timeline: G17.4a a ruler with the playhead, G17.4b a track per squad with a block per line of the script; to see, pick and remove
static bool g_tl_on = true; static int g_tl_scroll = 0, g_blk_ai = -1, g_blk_st = -1; static std::vector<std::string> g_tl_folded; static unsigned long g_tick_thread = 0;
static const int kTlBlk = 240, kTlTick = 160, kTlLab = 14, kTlRows = 6;
static Box g_tl_bg, g_tl_ruler, g_tl_time, g_tl_head, g_tl_up, g_tl_dn, g_tl_blk[kTlBlk], g_tl_tick[kTlTick], g_tl_lab[kTlLab], g_tl_row[kTlRows], g_tl_name[kTlRows], g_tl_fold[kTlRows];
struct TlHit { float x, y, w, h; int ai, st, kind; };   // kind 0 block, 1 track, 2 fold, 4 up, 5 down, 6 the panel itself
static std::vector<TlHit> g_tl_hits; static float g_status_y = 70; static double g_tl_D = 10; static float g_tl_ax0 = 90, g_tl_sc = 1;
static double g_tl_t_at(float ux) { return (ux - g_tl_ax0) / g_tl_sc; }
static const char* const kTr[6] = {"|<", "<", "||", ">", ">|", "AO VIVO"}; static Box g_tl_tr[6]; static Box g_wband, g_wclr, g_wign;   // G17.5b
static void box_at(Box& b, float x, float y, float w, int col, const std::string& label);
static std::string step_label(const Step& s);
static void mkbox(Box& b, float x, float y, float w, float h, int col, float alpha, bool text, float ts);
static void show(Box& b, bool vis, int col = -1, const std::string& label = std::string());
static void place(Box& b, float x, float y);
static bool folded(const std::string& n) { for (auto& f : g_tl_folded) if (f == n) return true; return false; }
static void tl_build() {
    mkbox(g_tl_bg, 0, 0, 100.f, 1.f, 0x0B0E12, 0.80f, false, 0); g_tl_bg.w = 100.f;
    mkbox(g_tl_ruler, 0, 0, 100.f, 1.f, 0x161B22, 0.95f, false, 0);
    mkbox(g_tl_time, 0, 0, 100.f, 11.f, 0x161B22, 0.0f, true, 0.34f); g_tl_time.w = 100.f;
    mkbox(g_tl_head, 0, 0, 100.f, 1.f, 0xF2C14E, 0.95f, false, 0);
    mkbox(g_tl_up, 0, 0, 100.f, 10.f, 0x2A323C, 0.95f, true, 0.34f); g_tl_up.w = 100.f;
    mkbox(g_tl_dn, 0, 0, 100.f, 10.f, 0x2A323C, 0.95f, true, 0.34f); g_tl_dn.w = 100.f;
    for (auto& b : g_tl_blk) { mkbox(b, 0, 0, 100.f, 7.f, 0x3E7D4A, 0.95f, true, 0.26f); b.w = 100.f; }
    for (auto& b : g_tl_tick) mkbox(b, 0, 0, 0.8f, 3.f, 0xC9D1D9, 0.9f, false, 0);
    for (auto& b : g_tl_lab) { mkbox(b, 0, 0, 100.f, 8.f, 0x161B22, 0.0f, true, 0.28f); b.w = 100.f; }
    for (auto& b : g_tl_row) mkbox(b, 0, 0, 100.f, 1.f, 0x1C2E4A, 0.80f, false, 0);
    for (auto& b : g_tl_name) { mkbox(b, 0, 0, 100.f, 8.f, 0x24508A, 0.90f, true, 0.30f); b.w = 100.f; }
    for (auto& b : g_tl_fold) { mkbox(b, 0, 0, 100.f, 8.f, 0x2A323C, 0.95f, true, 0.30f); b.w = 100.f; }
    for (auto& b : g_tl_tr) { mkbox(b, 0, 0, 100.f, 10.f, 0x2A323C, 0.95f, true, 0.36f); b.w = 100.f; }
    for (Box* b : {&g_wband, &g_wclr, &g_wign}) { mkbox(*b, 0, 0, 100.f, 10.f, 0x6B4A12, 0.95f, true, 0.34f); b->w = 100.f; }   // G17.5b
}
static void tl_hide() {
    show(g_tl_bg, false); show(g_tl_ruler, false); show(g_tl_time, false); show(g_tl_head, false); show(g_tl_up, false); show(g_tl_dn, false);
    for (auto& b : g_tl_blk) show(b, false); for (auto& b : g_tl_tick) show(b, false); for (auto& b : g_tl_lab) show(b, false);
    for (auto& b : g_tl_row) show(b, false); for (auto& b : g_tl_name) show(b, false); for (auto& b : g_tl_fold) show(b, false); for (auto& b : g_tl_tr) show(b, false);
    g_tl_hits.clear();
}
static void hbox(Box& b, float x, float y, float w, float h, int col) {   // a plain box of any height (made 100 x 1 or 100 x h)
    if (!b.f) return; if (b.vis != 1) { f_vis(b.f, 1); b.vis = 1; }
    if (fabsf(w - b.w) > 0.01f || fabsf(h - b.h) > 0.01f) { f_scale(b.f, w / 100.f, h, 1); b.w = w; b.h = h; }
    if (col != b.col) { f_col(b.f, col); b.col = col; } b.x = x; b.y = y; f_moveto(b.f, x, y, 0);
}
static int act_col(int act) {
    switch (act) { case S_FIRE: case S_SHOOT: return 0xD8B41E; case S_WALK: return 0x3E7D4A; case S_RUN: return 0xC07A2C; case S_LOOK: return 0x3A8DA8; case S_WAIT: return 0x5A5F66; case S_DIE: return 0x9E2B2B; case S_GONE: return 0x6B4E9E; case S_FORM: return 0xB8A23A; default: return 0x8A8A8A; }
}
struct TlBlock { int st; float t0, t1; };
static std::vector<TlBlock> blocks_of(const Actor& a) {   // when each line of the script runs: seen in this take, else in the last, else estimated
    std::vector<TlBlock> v; float cur_t = 0; V3 cur = a.start;
    for (int j = 0; j < (int)a.steps.size(); ++j) {
        const Step& s = a.steps[j]; if (s.deleted) continue;
        float t0 = s.ts >= 0 ? s.ts : s.trig == T_TIME ? s.t : cur_t;
        float d = 0.5f;
        if (s.act == S_WALK || s.act == S_RUN) { const V3 to = local(a.start, a.dir, s.a, s.b); d = dist(cur, to) / (s.act == S_RUN ? 150.f : 75.f); cur = to; }
        else if (s.act == S_WAIT || s.act == S_SHOOT || s.act == S_MELEE) d = s.a;
        else if (s.act == S_DIE) d = s.over > 0 ? s.over : 0.3f;
        else if (s.act == S_LOOK) d = 1.f; else if (s.act == S_FORM) d = 1.5f; else if (s.act == S_FIRE) d = s.b * s.iv + 0.5f;
        if (!s.begun && s.lts >= 0 && s.lte > s.lts) d = s.lte - s.lts;
        float t1 = s.te >= 0 ? s.te : s.begun ? fmaxf((float)g_t, t0 + d) : t0 + d; if (t1 < t0 + 0.1f) t1 = t0 + 0.1f;
        v.push_back({j, t0, t1}); if (s.act != S_DIE) cur_t = t1;
    }
    return v;
}
static double rec_end();
static void tl_draw(const Actor* sel) {
    g_tl_hits.clear(); g_status_y = 42;
    if (!g_on || !g_tl_on) { tl_hide(); return; }
    const float x0 = 6, nameW = 80, ax0 = x0 + nameW + 4, ax1 = SWu - 8, aw = ax1 - ax0, base = 42;
    const int na = (int)g_s.actors.size(); if (g_tl_scroll > na - 1) g_tl_scroll = na > 0 ? na - 1 : 0; if (g_tl_scroll < 0) g_tl_scroll = 0;
    std::vector<std::vector<TlBlock>> all(na); double D = 10;
    for (int ai = 0; ai < na; ++ai) { all[ai] = blocks_of(g_s.actors[ai]); for (auto& b : all[ai]) D = fmax(D, b.t1 + 1); }
    D = fmax(D, g_t + 1); D = fmax(D, rec_end() + 1); D = ceil(D / 5) * 5; g_tl_D = D;   // G17.5: the recording's end too, so the scale does not change when playback starts
    const float sc = aw / (float)D; g_tl_ax0 = ax0; g_tl_sc = sc;
    // rows: from the scroll on, up to kTlRows
    std::vector<int> rows; float th = 0; for (int ai = g_tl_scroll; ai < na && (int)rows.size() < kTlRows; ++ai) { rows.push_back(ai); th += folded(g_s.actors[ai].name) ? 5.f : 9.f; }
    const float ytop = base + th;   // the top of the tracks, the bottom of the ruler
    hbox(g_tl_bg, x0, base - 1, SWu - 12, th + 25, 0x0B0E12); g_tl_hits.push_back({x0, base - 1, SWu - 12, th + 25, -1, -1, 6});
    g_tl_hits.push_back({ax0 - 2, ytop, aw + 4, 11, -1, -1, 7});   // G17.5: the ruler: click and drag to go in time
    { float tx = ax0; for (int i = 0; i < 6; ++i) { const float w = i == 5 ? 40.f : 18.f; int col = 0x2A323C;
        if (i == 2 && g_pb && !g_pb_dir) col = 0x9C7A3A; if (i == 3 && g_pb && g_pb_dir > 0) col = 0x2E6B3A; if (i == 1 && g_pb && g_pb_dir < 0) col = 0x2E6B3A; if (i == 5 && !g_pb) col = 0x7A2E2E;
        box_at(g_tl_tr[i], tx, ytop + 12.5f, w, col, kTr[i]); g_tl_hits.push_back({tx, ytop + 12.5f, w, 10, -1, i, 8}); tx += w + 2; } }
    hbox(g_tl_ruler, ax0, ytop, aw, 11, 0x161B22);
    { char b[64]; snprintf(b, sizeof b, "%s %.1f / %.0f S", g_pb ? "VENDO" : g99f_dir_paused() ? "PAUSA" : "AO VIVO", g_t, D); box_at(g_tl_time, x0, ytop + 1, nameW - 24, g_pb ? 0x24508A : 0x161B22, b); }
    // ruler labels
    const double steps_[] = {1, 2, 5, 10, 15, 30, 60, 120, 300}; double L = 300; for (double q : steps_) if (D / q <= 8) { L = q; break; }
    int nl = 0; for (double t = 0; t <= D + 1e-6 && nl < kTlLab; t += L) { char b[16]; snprintf(b, sizeof b, "%.0f", t); box_at(g_tl_lab[nl], ax0 + (float)t * sc - 4, ytop + 3, 12, 0x161B22, b); ++nl; }
    for (int i = nl; i < kTlLab; ++i) show(g_tl_lab[i], false);
    // ticks of every order on the ruler
    int nt = 0; for (int ai = 0; ai < na; ++ai) for (auto& b : all[ai]) if (nt < kTlTick) { place(g_tl_tick[nt], ax0 + b.t0 * sc, ytop + 0.5f); show(g_tl_tick[nt++], true, 0xC9D1D9); }
    for (int i = nt; i < kTlTick; ++i) show(g_tl_tick[i], false);
    // scroll
    if (na > kTlRows) {
        box_at(g_tl_up, x0 + nameW - 22, ytop + 0.5f, 10, g_tl_scroll > 0 ? 0x34404D : 0x1B2026, "^"); g_tl_hits.push_back({x0 + nameW - 22, ytop + 0.5f, 10, 10, -1, -1, 4});
        box_at(g_tl_dn, x0 + nameW - 11, ytop + 0.5f, 10, g_tl_scroll + kTlRows < na ? 0x34404D : 0x1B2026, "V"); g_tl_hits.push_back({x0 + nameW - 11, ytop + 0.5f, 10, 10, -1, -1, 5});
    } else { show(g_tl_up, false); show(g_tl_dn, false); }
    // tracks
    int nb = 0; float y = ytop;
    for (int r = 0; r < kTlRows; ++r) {
        if (r >= (int)rows.size()) { show(g_tl_row[r], false); show(g_tl_name[r], false); show(g_tl_fold[r], false); continue; }
        const int ai = rows[r]; const Actor& a = g_s.actors[ai]; const bool fo = folded(a.name), is_sel = ai == g_sel; const float h = fo ? 4.f : 8.f; y -= h + 1;
        const int bg = a.team == 1 ? (is_sel ? 0x34506E : 0x1C2E4A) : (is_sel ? 0x6E3434 : 0x4A1C1C);
        hbox(g_tl_row[r], ax0, y, aw, h, bg); g_tl_hits.push_back({ax0, y, aw, h, ai, -1, 1});
        std::string n = a.name; for (char& c : n) c = (char)toupper((unsigned char)c); if (n.size() > 22) n = n.substr(0, 21) + "~";
        if (!fo) { box_at(g_tl_name[r], x0 + 9, y, nameW - 9, is_sel ? 0xB8892E : a.team == 1 ? 0x24508A : 0x8A2424, n); g_tl_hits.push_back({x0 + 9, y, nameW - 9, h, ai, -1, 1}); }
        else show(g_tl_name[r], false);
        box_at(g_tl_fold[r], x0, y, 8, 0x2A323C, fo ? "+" : "-"); g_tl_hits.push_back({x0, y, 8, h > 7 ? h : 7, ai, -1, 2});
        if (fo) continue;
        for (auto& b : all[ai]) {
            if (nb >= kTlBlk) break; const Step& s = a.steps[b.st];
            const float bx = ax0 + b.t0 * sc, bw = fmaxf(1.5f, (b.t1 - b.t0) * sc);
            const bool chosen = ai == g_blk_ai && b.st == g_blk_st; int col = chosen ? 0xF2C14E : act_col(s.act); if (s.ended && !chosen) col = (col >> 1) & 0x7F7F7F;
            std::string lab = step_label(s); if (lab.size() * 8.2f * 0.26f + 2 > bw) lab.clear();
            box_at(g_tl_blk[nb++], bx, y + 0.5f, bw, col, lab); g_tl_hits.push_back({bx, y + 0.5f, fmaxf(bw, 3.f), 7, ai, b.st, 0});
        }
    }
    for (int i = nb; i < kTlBlk; ++i) show(g_tl_blk[i], false);
    // the playhead over the ruler and the tracks
    const float hh = ytop + 11 - y; hbox(g_tl_head, ax0 + (float)g_t * sc, y, 1.f, hh, 0xF2C14E);
    g_status_y = ytop + 25;
    (void)sel;
}
static void tl_save_folds() {   // UI only: a comment line the old builds ignore
    std::vector<std::string> L; bool crlf; read_lines(&L, &crlf);
    for (int i = (int)L.size() - 1; i >= 0; --i) if (L[i].rfind("#@ trilhas_recolhidas", 0) == 0) L.erase(L.begin() + i);
    std::string line = "#@ trilhas_recolhidas ="; for (auto& f : g_tl_folded) line += " " + f;
    int cs = -1; for (int i = 0; i < (int)L.size(); ++i) if (norm(L[i]).rfind("[cena", 0) == 0) { cs = i; break; }
    if (cs >= 0) L.insert(L.begin() + cs + 1, line); else { L.insert(L.begin(), ""); L.insert(L.begin(), line); L.insert(L.begin(), "[cena]"); }
    if (!write_lines(L, crlf)) msg("NAO CONSEGUI GRAVAR O ARQUIVO");
}
static void tl_load_folds() {
    g_tl_folded.clear(); std::vector<std::string> L; bool crlf; read_lines(&L, &crlf);
    for (auto& l : L) if (l.rfind("#@ trilhas_recolhidas", 0) == 0) { const size_t e = l.find('='); if (e != std::string::npos) for (auto& w : words(l.substr(e + 1))) g_tl_folded.push_back(w); }
}
static void add_to(void* parent, void* child);
static Box g_hero_btn, g_note; static void* g_note_root = nullptr; static void* g_note_top = nullptr; static double g_note_t = -10; static std::string g_note_s;   // G17.8b
static void note_show(const std::string& s) { g_note_s = s; g_note_t = now_s(); }
static void note_draw() {   // G17.8b: a notice of its own, seen with or without the Director bar
    void* top = at<void*>(GB, 0x18290a8); if (!top) return;
    const bool want = now_s() - g_note_t < 2.5;
    if (g_note_top != top) { if (!want) return; float sw = at<float>(GB, 0x16f83f4); if (sw < 100) return; void* keep = g_root; g_note_root = f_new(0x648); f_spr(g_note_root); add_to(top, g_note_root); g_root = g_note_root; mkbox(g_note, sw * 0.5f - 90, 100, 180, 18, 0x0E1217, 0.88f, true, 0.55f); g_root = keep; g_note_top = top; }
    show(g_note, want, g_hero_free ? 0x2E6B3A : 0x34404D, g_note_s);
}
static bool script_exists() { return GetFileAttributesA(script_path().c_str()) != INVALID_FILE_ATTRIBUTES; }
static void hero_save() {   // "#@ heroi = livre|ator" under [cena]; old builds ignore #@ lines
    if (!script_exists()) { slog("G17.8b hero %s: no scene file, kept in memory only", g_hero_free ? "FREE" : "ACTOR"); return; }
    std::vector<std::string> L; bool crlf; read_lines(&L, &crlf);
    for (int i = (int)L.size() - 1; i >= 0; --i) if (L[i].rfind("#@ heroi", 0) == 0) L.erase(L.begin() + i);
    const std::string line = std::string("#@ heroi = ") + (g_hero_free ? "livre" : "ator");
    int cs = -1; for (int i = 0; i < (int)L.size(); ++i) if (norm(L[i]).rfind("[cena", 0) == 0) { cs = i; break; }
    if (cs >= 0) L.insert(L.begin() + cs + 1, line); else { L.insert(L.begin(), ""); L.insert(L.begin(), line); L.insert(L.begin(), "[cena]"); }
    if (!write_lines(L, crlf)) msg("NAO CONSEGUI GRAVAR O ARQUIVO");
}
static void hero_load() {
    g_hero_free = true; std::vector<std::string> L; bool crlf; read_lines(&L, &crlf);
    for (auto& l : L) if (l.rfind("#@ heroi", 0) == 0) { const size_t e = l.find('='); if (e != std::string::npos) { const std::string v = norm(l.substr(e + 1)); if (v.find("ator") != std::string::npos) g_hero_free = false; } }
    slog("G17.8b hero read from the scene file: %s", g_hero_free ? "FREE (livre)" : "ACTOR (ator)");
}
static void hero_toggle(const char* how) {
    g_hero_free = !g_hero_free; hero_save();
    const std::string s = g_hero_free ? "HEROI: LIVRE (VOCE CONTROLA)" : "HEROI: ATOR (CONGELADO)"; msg(s); note_show(s);
    slog("G17.8b %s: hero %s", how, g_hero_free ? "FREE: the player controls him, his squad and AI run" : "ACTOR: frozen like the rest");
}
static void delete_block() {
    if (g_blk_ai < 0 || g_blk_ai >= (int)g_s.actors.size() || g_blk_st < 0 || g_blk_st >= (int)g_s.actors[g_blk_ai].steps.size()) { msg("RECUSADA: ESCOLHA UM BLOCO NA LINHA DO TEMPO"); return; }
    Actor& a = g_s.actors[g_blk_ai]; Step& s = a.steps[g_blk_st];
    if (s.deleted) { g_blk_ai = g_blk_st = -1; return; }
    if (!s.label.empty()) for (auto& b : g_s.actors) for (auto& t : b.steps) if (t.trig == T_AFTER && t.ref == s.label && !t.deleted) { msg("RECUSADA: OUTRA ORDEM ESPERA POR ESTA ('apos " + s.label + "')"); return; }
    int nth = 0; for (int j = 0; j < g_blk_st; ++j) if (!a.steps[j].deleted && a.steps[j].text == s.text) ++nth;
    std::string err; if (!file_del(a, s.text, nth, &err)) { msg("RECUSADA: " + err); return; }
    s.deleted = true; slog("G17.4 timeline: %s line %d deleted (%s)", a.name.c_str(), s.line, s.text.c_str());
    msg(s.begun ? "BLOCO APAGADO DO ARQUIVO; SAI DA CENA NO PROXIMO RESET" : "BLOCO APAGADO"); g_blk_ai = g_blk_st = -1;
}
static void script_clear() {   // G17.5b: first click arms, second click (within 5 s) keeps a .bak and leaves only the [cena] part of the file
    if (now_s() - g_w_clear_t >= 5) { g_w_clear_t = now_s(); msg("CLIQUE EM CONFIRMAR PARA LIMPAR: O ARQUIVO VAI PARA .BAK E FICA SO A [CENA]"); return; }
    g_w_clear_t = 0; const std::string p = script_path(); std::string bak = p + ".bak";
    for (int i = 1; GetFileAttributesA(bak.c_str()) != INVALID_FILE_ATTRIBUTES && i < 1000; ++i) bak = p + ".bak." + std::to_string(i);
    if (!CopyFileA(p.c_str(), bak.c_str(), TRUE)) { msg("LIMPAR RECUSADO: NAO CONSEGUI GUARDAR O .BAK"); slog("G17.5b clean refused: copy to %s failed", bak.c_str()); return; }
    FILE* f = fopen(p.c_str(), "rb"); std::string keep; char line[512]; int dropped = 0; bool actor = false;
    if (f) { while (fgets(line, sizeof line, f)) { std::string l = low(line); size_t b = l.find_first_not_of(" \t"); if (b != std::string::npos && l[b] == '[') actor = l.compare(b, 5, "[ator") == 0; if (actor) ++dropped; else keep += line; } fclose(f); }
    const std::string tmp = p + ".tmp"; FILE* o = fopen(tmp.c_str(), "wb"); if (!o) { msg("LIMPAR RECUSADO: NAO CONSEGUI ESCREVER"); return; }
    fwrite(keep.data(), 1, keep.size(), o); fclose(o); if (!MoveFileExA(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING)) { msg("LIMPAR RECUSADO: NAO CONSEGUI TROCAR O ARQUIVO"); return; }
    slog("G17.5b script cleaned: %s kept as %s; %d lines of [ator] removed; the scene is read again", p.c_str(), bak.c_str(), dropped);
    msg("ROTEIRO LIMPO (COPIA EM .BAK); A CENA RECOMECA"); g_key.store(1);
}
static bool tl_click(float ux, float uy) {
    for (int i = (int)g_tl_hits.size() - 1; i >= 0; --i) {
        const TlHit& h = g_tl_hits[i]; if (ux < h.x || ux > h.x + h.w || uy < h.y || uy > h.y + h.h) continue;
        if (h.kind == 6) continue;
        if (h.kind == 7) { g_pb_drag = true; pb_enter(g_tl_t_at(ux), "ruler"); slog("G17.5 ruler clicked at t=%.2f", g_pb_t); return true; }
        if (h.kind == 8) { const int i = h.st; slog("G17.5 transport %s", kTr[i]);
            if (i == 5) { g_key.store(2); g_pb = false; return true; }   // live again: RESET records the scene anew
            if (!g_pb) pb_enter(g_t, "transport"); if (!g_pb) return true;
            if (i == 0) { g_pb_t = 0; g_pb_dir = 0; } else if (i == 4) { g_pb_t = rec_end(); g_pb_dir = 0; } else if (i == 2) g_pb_dir = 0; else g_pb_dir = i == 3 ? 1 : -1;
            return true; }
        if (h.kind == 11) { script_clear(); return true; }   // G17.5b
        if (h.kind == 12) { g_w_ignored = true; slog("G17.5b: warnings ignored (%d); the file is left as it is", (int)g_warns.size()); msg("AVISOS ESCONDIDOS; O ARQUIVO FICOU COMO ESTAVA"); return true; }
        if (h.kind == 4) { if (g_tl_scroll > 0) --g_tl_scroll; return true; }
        if (h.kind == 5) { if (g_tl_scroll + kTlRows < (int)g_s.actors.size()) ++g_tl_scroll; return true; }
        const std::string& n = g_s.actors[h.ai].name; std::string u = n; for (char& c : u) c = (char)toupper((unsigned char)c);
        if (h.kind == 2) { bool was = false; for (size_t k = 0; k < g_tl_folded.size(); ++k) if (g_tl_folded[k] == n) { g_tl_folded.erase(g_tl_folded.begin() + k); was = true; break; } if (!was) g_tl_folded.push_back(n); tl_save_folds(); slog("G17.4 timeline: %s %s", n.c_str(), was ? "opened" : "folded"); return true; }
        g_sel = h.ai; g_mode = -1; g_subm = SUB_NONE;
        if (h.kind == 0) { g_blk_ai = h.ai; g_blk_st = h.st; msg(u + ": BLOCO " + step_label(g_s.actors[h.ai].steps[h.st]) + " ESCOLHIDO. APAGAR OU DELETE PARA APAGAR"); slog("G17.4 timeline: block %s line %d chosen", n.c_str(), g_s.actors[h.ai].steps[h.st].line); }
        else { g_blk_ai = g_blk_st = -1; msg(u + " ESCOLHIDO (TRILHA)"); slog("G17.4 timeline: track %s chosen", n.c_str()); }
        return true;
    }
    for (auto& h : g_tl_hits) if (h.kind == 6 && ux >= h.x && ux <= h.x + h.w && uy >= h.y && uy <= h.y + h.h) return true;   // the panel eats the clicks between the tracks
    return false;
}
// ---- drawing: the game's own Fill and TextField, in a Sprite of the top layer, above the Director's own HUD
static void add_to(void* parent, void* child) { vf<F_vp>(parent, 0x598)(parent, child); }
static void mkbox(Box& b, float x, float y, float w, float h, int col, float alpha, bool text, float ts) {
    b = Box(); b.x = x; b.y = y; b.w = w; b.h = h; b.ts = ts; b.col = col;
    b.f = f_new(0x680); f_fill(b.f, w, h, col, alpha, 0, 0); f_moveto(b.f, x, y, 0); add_to(g_root, b.f); f_vis(b.f, 0); b.vis = 0;
    if (text) { void* font = at<void*>(GB, 0x16e11c0); b.t = f_new(0x808); f_tf(b.t, font, 8, 8, 9); f_scale(b.t, ts, ts, 1); f_col(b.t, 0xF5F7FA); add_to(g_root, b.t); f_vis(b.t, 0); }
}
static void show(Box& b, bool vis, int col, const std::string& label) {
    if (!b.f) return;
    if ((int)vis != b.vis) { f_vis(b.f, vis); if (b.t) f_vis(b.t, vis); b.vis = vis; }
    if (!vis) return;
    if (col >= 0 && col != b.col) { f_col(b.f, col); b.col = col; }
    if (b.t && label != b.shown) { const Str s = mk(label); f_text(b.t, &s); b.shown = label; f_moveto(b.t, b.x + fmaxf(2.f, (b.w - label.size() * 8.2f * b.ts) * 0.5f), b.y + (b.h - 15.f * b.ts) * 0.5f, 0); }
}
static void place(Box& b, float x, float y) { if (b.f && (x != b.x || y != b.y)) { b.x = x; b.y = y; f_moveto(b.f, x, y, 0); } }
static bool ui_build() {
    void* top = at<void*>(GB, 0x18290a8); if (!top) return false;
    if (g_root && g_top == top) return true;
    g_root = nullptr; g_top = top; SWu = at<float>(GB, 0x16f83f4); SHu = at<float>(GB, 0x16f83f8); if (SWu < 100 || SHu < 100) return false;
    g_root = f_new(0x648); f_spr(g_root); add_to(top, g_root);
    mkbox(g_bar, 0, 21, SWu, 18, 0x0E1217, 0.85f, false, 0);
    float x = 6; for (int i = 0; i < B_N; ++i) { const float w = i <= B_FIRE ? 34.f : i <= B_GAME ? 31.f : 33.f; if (i == B_LINE || i == B_PLAY) x += 8; mkbox(g_btn[i], x, 23, w, 14, 0x2A323C, 0.95f, true, 0.40f); x += w + 2; }
    for (int i = 0; i < kSubN; ++i) mkbox(g_sub[i], 0, 40, 30, 13, 0x3A4552, 0.95f, true, 0.40f);
    for (int i = 0; i < kQueue; ++i) mkbox(g_qb[i], 6 + i * 50.f, 56, 48, 12, 0x2A323C, 0.92f, true, 0.36f);
    mkbox(g_status, 6, 70, 100.f, 12, 0x0E1217, 0.70f, true, 0.40f); g_status.w = 100.f;
    mkbox(g_hero_btn, SWu - 76, 40, 70, 13, 0x2E6B3A, 0.95f, true, 0.40f);   // G17.8b   // G17.4: moved above the timeline every update
    tl_build();
    for (auto& m : g_mark) mkbox(m, 0, 0, 4, 4, 0x76B4FF, 0.95f, false, 0);
    for (auto& d : g_dot) mkbox(d, 0, 0, 2.5f, 2.5f, 0xE2CFA2, 0.95f, false, 0);
    for (auto& d : g_ln) mkbox(d, 0, 0, 2.f, 2.f, 0x7FB2FF, 0.90f, false, 0);
    for (auto& d : g_end) mkbox(d, 0, 0, 5.f, 5.f, 0x7FB2FF, 0.95f, false, 0);
    for (auto& m : g_mk) { mkbox(m, 0, 0, 100.f, 11.f, 0x24508A, 0.88f, true, 0.36f); m.w = 100.f; }
    slog("G17.3 buttons built in the top layer: screen %.0f x %.0f", SWu, SHu);
    return true;
}
static void* the_cam() { void* l3d = at<void*>(GB, 0x18290b8); return l3d ? at<void*>(l3d, 0x5b8) : nullptr; }
static bool to_ui(void* cam, V3 p, float* x, float* y) {   // a point of the world on the buttons' layer; false when it is behind the camera
    const V3 c = at<V3>(cam, 0x630), f{-at<float>(cam, 0x554), -at<float>(cam, 0x560), -at<float>(cam, 0x56c)};
    if ((p.x - c.x) * f.x + (p.y - c.y) * f.y + (p.z - c.z) * f.z <= 1) return false;
    const V3 s = f_w2s(cam, p.x, p.y, p.z, false); *x = s.x; *y = g_yup ? s.y : SHu - s.y; return *x > -50 && *x < SWu + 50 && *y > -50 && *y < SHu + 50;
}
static std::string step_label(const Step& s) {
    char b[32];
    switch (s.act) {
    case S_WAIT: snprintf(b, sizeof b, "ESPERA %g", s.a); break;
    case S_DIE: if (s.a < 0) snprintf(b, sizeof b, "MORRE"); else snprintf(b, sizeof b, "MORRE %g", s.a); break;
    case S_FORM: snprintf(b, sizeof b, "FORMA %c", toupper(kForm[(int)s.a][0])); break;
    default: { std::string u = kAct[s.act]; for (char& c : u) c = (char)toupper((unsigned char)c); snprintf(b, sizeof b, "%s", u.c_str()); }
    }
    return b;
}

// ---- G17.3c: one marker per squad (a big target at any distance) and the lines of the orders, the tactical mode's idea (a trail of points to the destination)
static void run_if_paused(void* env, const char* why) { if (g_on && g99f_active() && g99f_dir_paused()) { g99f_dir_set_paused(env, false); slog("G17.3c %s: the Director was paused; the scene runs now", why); } }
static std::string mk_label(const Actor& a) {
    std::string t = g173_troop_name(a.type); if (t.empty()) t = std::to_string(a.type);
    std::string l = a.name; if (a.name.find(t) == std::string::npos) l += " (" + t + ")";
    for (char& c : l) c = (char)toupper((unsigned char)c); return l;
}
static void box_at(Box& b, float x, float y, float w, int col, const std::string& label) {   // a marker: moved, sized and written every update
    if (!b.f) return;
    if (b.vis != 1) { f_vis(b.f, 1); if (b.t) f_vis(b.t, 1); b.vis = 1; }
    if (fabsf(w - b.w) > 0.01f) { f_scale(b.f, w / 100.f, 1, 1); b.w = w; }
    if (col != b.col) { f_col(b.f, col); b.col = col; }
    b.x = x; b.y = y; f_moveto(b.f, x, y, 0);
    if (b.t) { if (label != b.shown) { const Str s = mk(label); f_text(b.t, &s); b.shown = label; } f_moveto(b.t, x + fmaxf(2.f, (w - label.size() * 8.2f * b.ts) * 0.5f), y + (b.h - 15.f * b.ts) * 0.5f, 0); }
}
static void hide_overlay() { for (auto& b : g_mk) show(b, false); for (auto& b : g_ln) show(b, false); for (auto& b : g_end) show(b, false); g_mk_n = g_ln_n = g_end_n = 0; }
static void dots(void* cam, V3 a, V3 b, int col, int* n) {   // a trail of points from a to b, about 7 screen units apart
    float ax, ay, bx, by; const bool va = to_ui(cam, {a.x, a.y + 4, a.z}, &ax, &ay), vb = to_ui(cam, {b.x, b.y + 4, b.z}, &bx, &by);
    int steps = va && vb ? (int)(hypotf(bx - ax, by - ay) / 7.f) : (int)(dist(a, b) / 40.f); steps = steps < 1 ? 1 : steps > 70 ? 70 : steps;
    for (int j = 1; j <= steps && *n < kLn; ++j) { const float t = (float)j / steps; float x, y; if (to_ui(cam, {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t + 4, a.z + (b.z - a.z) * t}, &x, &y)) { place(g_ln[*n], x - 1.f, y - 1.f); show(g_ln[(*n)++], true, col); } }
}
static void end_mark(void* cam, V3 p, int col) { float x, y; if (g_end_n < kEnd && to_ui(cam, {p.x, p.y + 4, p.z}, &x, &y)) { place(g_end[g_end_n], x - 2.5f, y - 2.5f); show(g_end[g_end_n++], true, col); } }
static void draw_overlay(void* cam, bool markers = true) {
    if (markers) {   // the g173c markers: kept only for the measurement (marcador_antigo = sim)
    struct M { int ai; float x, y, w; std::string l; }; std::vector<M> ms;
    for (int ai = 0; ai < (int)g_s.actors.size(); ++ai) {
        const Actor& a = g_s.actors[ai]; if (!living(a)) continue;
        V3 c = centre(a); float top = -1e9f; for (auto& k : a.men) if (alive(k)) top = fmaxf(top, pos(k.m).y); c.y = top + 22;
        float x, y; if (!to_ui(cam, c, &x, &y)) continue;   // the head of the tallest soldier; the marker a fixed step above it on the screen
        M m; m.ai = ai; m.l = mk_label(a); m.w = fmaxf(30.f, m.l.size() * 8.2f * 0.36f + 8.f); m.x = x - m.w / 2; m.y = y + 8; ms.push_back(m);
    }
    std::sort(ms.begin(), ms.end(), [](const M& p, const M& q) { return p.y < q.y; });
    std::vector<M> put;
    for (M m : ms) {
        m.x = fminf(fmaxf(m.x, 2.f), SWu - m.w - 2.f);
        for (int it = 0; it < 12; ++it) { bool hit = false; for (const M& p : put) if (m.x < p.x + p.w + 1 && p.x < m.x + m.w + 1 && m.y < p.y + 12 && p.y < m.y + 12) { m.y = p.y + 12; hit = true; } if (!hit) break; }
        m.y = fminf(m.y, SHu - 12.f); put.push_back(m);
    }
    int n = 0;
    for (const M& m : put) { if (n >= kMk) break; const Actor& a = g_s.actors[m.ai]; const int col = m.ai == g_sel ? 0xB8892E : a.team == 1 ? 0x24508A : 0x8A2424; box_at(g_mk[n], m.x, m.y, m.w, col, m.l); g_mk_actor[n++] = m.ai; }
    for (int i = n; i < kMk; ++i) show(g_mk[i], false); g_mk_n = n;
    }
    // lines: the way of the order running now, then the orders still waiting, by squad
    int nd = 0; g_end_n = 0;
    for (int ai = 0; ai < (int)g_s.actors.size(); ++ai) {
        const Actor& a = g_s.actors[ai]; if (!living(a)) continue;
        const bool sel = ai == g_sel; const int now_c = sel ? 0xFFD36A : a.team == 1 ? 0x7FB2FF : 0xFF8A8A, next_c = sel ? 0xB8963F : a.team == 1 ? 0x4A6E9E : 0x9E4A4A;
        float gy = 0; for (auto& k : a.men) if (alive(k)) { gy = pos(k.m).y; break; }
        V3 from = centre(a); from.y = gy;
        if (a.body >= 0 && (a.steps[a.body].act == S_WALK || a.steps[a.body].act == S_RUN || a.steps[a.body].act == S_FORM)) {
            void* lead = nullptr; for (auto& k : a.men) if (alive(k) && k.st == 1) { lead = k.m; break; }
            if (lead) {
                uint8_t* mv = (uint8_t*)move_of(lead); const V3* b = at<V3*>(mv, 0x2e8); const V3* e = at<V3*>(mv, 0x2f0); const int np = b && e > b ? (int)(e - b) : 0;
                V3 prev = pos(lead); for (int i = 0; i < np && i < 64; ++i) { dots(cam, prev, b[i], now_c, &nd); prev = b[i]; }
                from = local(a.start, a.dir, a.lf, a.ld); from.y = gy;
                if (dist(prev, from) > 30) dots(cam, prev, from, now_c, &nd);   // no path yet, or it stops short: a straight line to the destination
                end_mark(cam, from, now_c);
            }
        }
        int shown = 0;
        for (int j = a.next; j < (int)a.steps.size() && shown < 8; ++j) {
            const Step& s = a.steps[j]; if (s.deleted || s.begun || (s.act != S_WALK && s.act != S_RUN)) continue;
            V3 to = local(a.start, a.dir, s.a, s.b); to.y = gy; dots(cam, from, to, next_c, &nd); end_mark(cam, to, next_c); from = to; ++shown;
        }
    }
    for (int i = nd; i < kLn; ++i) show(g_ln[i], false); g_ln_n = nd;
    for (int i = g_end_n; i < kEnd; ++i) show(g_end[i], false);
}


// ---- G17.5: the take is recorded (place, turn, animation step of each soldier, every update); the timeline plays the recording forward and back
typedef void* (SYSV* F_bc)(void*); typedef void (SYSV* F_setrot)(void*, float, float, float);
// C (Model::getAnimationTimeRemaining 0xd59540, manuallyUpdateAnimationFrame 0xd59e40): vertex animation = frame float Model+0x4ac, range shorts +0x524/+0x526, speed +0x344;
// bones (rare) = BoneControllerCollection at Model+0x338, last of the +0xa8 chain, first BoneController = **(coll+0x90), head pose at +0x40 when +0x50 != 0. (Vtable slot 0x8a8 is Model::getModel, not the bones.)
static void* bone_of(void* m) {
    uint8_t* c = at<uint8_t*>(m, 0x338); if (!c) return nullptr;
    for (int g = 0; g < 16 && at<uint8_t*>(c, 0xa8); ++g) c = at<uint8_t*>(c, 0xa8);
    uint8_t** v = at<uint8_t**>(c, 0x90); if (!v || !*v) return nullptr; uint8_t* bc = *v;
    return at<int>(bc, 0x50) ? at<void*>(bc, 0x40) : nullptr; }
static void rec_clear() { if (g_s.jump > 0 && !g_rt.empty() && g_ref_t.empty()) { g_ref_t = g_rt; g_ref_s = g_rs; g_ref_n = g_rn; } g_rt.clear(); g_rs.clear(); g_rn = 0; for (auto& a : g_s.actors) g_rn += (int)a.men.size(); g_rec_stale = false; }
static void rec_frame() {   // after the actors moved, once per update of the live take
    if ((int)g_rt.size() >= 60 * 600 || !g_rn) return;
    g_rt.push_back((float)g_t); const size_t base = g_rs.size(); g_rs.resize(base + g_rn); int i = 0;
    for (auto& a : g_s.actors) for (auto& k : a.men) {
        Snap& sn = g_rs[base + i++]; if (!k.m || k.gone) continue;
        sn.ok = 1; sn.p = pos(k.m); sn.r = at<V3>(k.m, 0xc0);
        sn.ps.frame = at<float>(k.m, 0x4ac); sn.ps.speed = at<float>(k.m, 0x344); sn.ps.a = at<int16_t>(k.m, 0x524); sn.ps.b = at<int16_t>(k.m, 0x526);
        if (uint8_t* hp = (uint8_t*)bone_of(k.m)) { sn.ps.bones = 1; sn.ps.from = at<void*>(hp, 0); sn.ps.to = at<void*>(hp, 8); sn.ps.bd = at<float>(hp, 0x10); sn.ps.bt = at<float>(hp, 0x14); sn.ps.cur = at<float>(hp, 0x38); sn.ps.end = at<float>(hp, 0x3c); sn.ps.done = at<uint8_t>(hp, 0x44); }
    }
}
static double rec_end() { return g_rt.empty() ? 0 : g_rt.back(); }
static void pb_apply(double t) {   // the soldiers as they were at t
    if (g_rt.empty()) return; const double c0 = now_s();
    int lo = 0, hi = (int)g_rt.size() - 1; while (lo < hi) { const int mid = (lo + hi + 1) / 2; if (g_rt[mid] <= t) lo = mid; else hi = mid - 1; }
    static F_setrot setrot = (F_setrot)(GB + 0xb08710); int i = 0;
    for (auto& a : g_s.actors) for (auto& k : a.men) {
        const Snap& sn = g_rs[(size_t)lo * g_rn + i++]; if (!k.m || k.gone) continue;
        if (!sn.ok) { f_vis(k.m, 0); continue; }
        f_vis(k.m, 1); f_moveto(k.m, sn.p.x, sn.p.y, sn.p.z); setrot(k.m, sn.r.x, sn.r.y, sn.r.z);
        at<int16_t>(k.m, 0x524) = sn.ps.a; at<int16_t>(k.m, 0x526) = sn.ps.b; at<float>(k.m, 0x4ac) = sn.ps.frame;
        if (uint8_t* hp = (uint8_t*)bone_of(k.m)) if (sn.ps.bones && sn.ps.to) { at<void*>(hp, 0) = sn.ps.from; at<void*>(hp, 8) = sn.ps.to; at<float>(hp, 0x10) = sn.ps.bd; at<float>(hp, 0x14) = sn.ps.bt; at<float>(hp, 0x38) = sn.ps.cur; at<float>(hp, 0x3c) = sn.ps.end; at<uint8_t>(hp, 0x44) = sn.ps.done; }
    }
    g_t = g_rt[lo]; ++g_pb_applied; const double c = (now_s() - c0) * 1000; g_pb_cost += c; g_pb_worst = fmax(g_pb_worst, c);
}
static void pb_enter(double t, const char* why) {
    if (g_rt.empty()) { msg("NADA GRAVADO AINDA: START OU RESET GRAVA A CENA"); return; }
    if (!g_pb) { g99f_dir_set_paused(g_env, true); g_pb = true; g_pb_dir = 0; slog("G17.5 playback ON (%s): recording %.2f s, %d frames, %d soldiers, %.1f MB", why, rec_end(), (int)g_rt.size(), g_rn, g_rs.size() * sizeof(Snap) / 1048576.0); }
    g_pb_t = fmin(fmax(t, 0.0), rec_end()); g_pb_last = now_s();
}
void g175_before_3d() {   // from the Director's hook of Layer3D::render, before the 3D picture is drawn
    if (!g_pb || !g_on) return;
    const double n = now_s(), dt = fmin(n - g_pb_last, 0.1); g_pb_last = n;
    if (g_pb_dir) { g_pb_t += g_pb_dir * dt; if (g_pb_t >= rec_end()) { g_pb_t = rec_end(); g_pb_dir = 0; } if (g_pb_t <= 0) { g_pb_t = 0; g_pb_dir = 0; } }
    pb_apply(g_pb_t);
}
static void pb_log() {
    static double last = 0; const double n = now_s(); if (n - last < 1 || !g_pb_applied) return; last = n;
    slog("G17.5 playback: t=%.2f of %.2f s, direction %d, %ld frames applied, %.3f ms each (worst %.3f)", g_pb_t, rec_end(), g_pb_dir, g_pb_applied, g_pb_cost / g_pb_applied, g_pb_worst);
    g_pb_applied = 0; g_pb_cost = g_pb_worst = 0;
}
// ---- G17.4: markers placed with the camera of the frame being drawn (the Director moves the camera inside Layer3D::render, after the update)
struct MkState { float off = 0; bool vis = false, have = false; float pdx = 0, pdy = 0; int box_vis = 0; };
static std::vector<MkState> g_mks; static bool g_logged_thread = false;
static double g_mm_t0 = 0; static long g_mm_frames = 0, g_mm_n = 0, g_mm_jumps = 0, g_mm_toggles = 0; static double g_mm_err = 0, g_mm_errmax = 0;
static bool proj(void* cam, V3 p, float* x, float* y) {   // like to_ui, without the bounds: the hysteresis needs the raw place
    const V3 c = at<V3>(cam, 0x630), f{-at<float>(cam, 0x554), -at<float>(cam, 0x560), -at<float>(cam, 0x56c)};
    if ((p.x - c.x) * f.x + (p.y - c.y) * f.y + (p.z - c.z) * f.z <= 1) return false;
    const V3 s = f_w2s(cam, p.x, p.y, p.z, false); *x = s.x; *y = g_yup ? s.y : SHu - s.y; return true;
}
static bool anchor_of(void* cam, const Actor& a, float* x, float* y) {   // the middle of the squad at the height of a head: the mean of the living, smooth when one turns or dies
    V3 c{0, 0, 0}; int n = 0; for (auto& k : a.men) if (alive(k)) { const V3 p = pos(k.m); c.x += p.x; c.y += p.y; c.z += p.z; ++n; }
    if (!n) return false; c.x /= n; c.y = c.y / n + 45; c.z /= n; return proj(cam, c, x, y);
}
static void draw_markers_new(void* cam) {
    const int na = (int)g_s.actors.size(); if ((int)g_mks.size() != na) g_mks.assign(na, MkState());
    struct P { float x, y, w; }; std::vector<P> put;
    for (int ai = 0; ai < na && ai < kMk; ++ai) {
        const Actor& a = g_s.actors[ai]; MkState& st = g_mks[ai]; float ax, ay; const bool front = living(a) && anchor_of(cam, a, &ax, &ay);
        const float m = st.vis ? 60.f : 20.f;   // hysteresis at the edges of the screen
        const bool vis = front && ax > -m && ax < SWu + m && ay > -m && ay < SHu + m;
        st.vis = vis; if (!vis) { show(g_mk[ai], false); continue; }
        const std::string l = mk_label(a); const float w = fmaxf(30.f, l.size() * 8.2f * 0.36f + 8.f);
        const float bx = ax - w / 2, by0 = ay + 6;   // no clamp at the edges: the marker leaves the screen with its squad
        float want = 0;   // the lowest free place above the anchor, against the markers already put (the order is the squads', not the screen's: it does not flip)
        for (int it = 0; it < 12; ++it) { bool hit = false; for (const P& p : put) if (bx < p.x + p.w + 1 && p.x < bx + w + 1 && by0 + want < p.y + 12 && p.y < by0 + want + 12) { want = p.y + 12 - by0; hit = true; } if (!hit) break; }
        if (want > st.off + 0.5f) st.off += (want - st.off) * 0.35f;            // rises soon
        else if (want < st.off - 6.f) st.off += (want - st.off) * 0.15f;        // comes down slowly, and only when clearly free
        if (st.off > want + 30.f) st.off = want + 30.f;
        const float by = fminf(by0 + st.off, SHu - 12.f); put.push_back({bx, by, w});
        const int col = ai == g_sel ? 0xB8892E : a.team == 1 ? 0x24508A : 0x8A2424;
        box_at(g_mk[ai], bx, by, w, col, l); g_mk_actor[ai] = ai;
    }
    for (int i = na; i < kMk; ++i) show(g_mk[i], false);
    g_mk_n = na < kMk ? na : kMk;   // box i is squad i: the clicks test only the visible ones
}
static void measure_markers(void* cam) {   // test and measurement: where the marker is against the squad, in this frame
    RECT r{}; GetClientRect(platform_hwnd(), &r); const float px = r.right / SWu;
    const int na = (int)g_s.actors.size(); if ((int)g_mks.size() != na) g_mks.assign(na, MkState());
    std::vector<int> box_of(na, -1); for (int i = 0; i < g_mk_n; ++i) if (g_mk[i].vis == 1 && g_mk_actor[i] >= 0 && g_mk_actor[i] < na) box_of[g_mk_actor[i]] = i;
    for (int ai = 0; ai < na; ++ai) {
        MkState& st = g_mks[ai]; const int bi = box_of[ai]; const int bv = bi >= 0;
        if (bv != st.box_vis) { ++g_mm_toggles; st.box_vis = bv; st.have = false; }
        float ax, ay; if (bi < 0 || !living(g_s.actors[ai]) || !anchor_of(cam, g_s.actors[ai], &ax, &ay)) continue;
        const Box& b = g_mk[bi]; const float e = fabsf(b.x + b.w / 2 - ax) * px; g_mm_err += e; g_mm_errmax = fmax(g_mm_errmax, e); ++g_mm_n;
        const float dx = b.x - ax, dy = b.y - ay;
        if (st.have && (fabsf(dx - st.pdx) > 1.5f || fabsf(dy - st.pdy) > 1.5f)) ++g_mm_jumps;
        st.pdx = dx; st.pdy = dy; st.have = true;
    }
    ++g_mm_frames; const double now = now_s(); if (g_mm_t0 == 0) g_mm_t0 = now;
    static const bool test_env = getenv("NOBLEMEN_G173C_TEST") != nullptr;
    if (now - g_mm_t0 >= ((g_s.test_ui || test_env) ? 1.0 : 5.0)) {
        const double sec = now - g_mm_t0;
        slog("G17.4 markers (%s): %ld frames, marker centre vs squad %.1f px mean, %.1f px worst; jumps %.1f/s, on-off %.1f/s", g_s.old_mk ? "g173c way, in the update" : "new, in the frame drawn",
             g_mm_frames, g_mm_n ? g_mm_err / g_mm_n : 0, g_mm_errmax, g_mm_jumps / sec, g_mm_toggles / sec);
        g_mm_t0 = now; g_mm_frames = g_mm_n = g_mm_jumps = g_mm_toggles = 0; g_mm_err = g_mm_errmax = 0;
    }
}
static void tl_reset_on_begin() { tl_load_folds(); g_blk_ai = g_blk_st = -1; g_mks.clear(); }
void g174_before_top_render() {   // from the Director's hook of Layer2D::render, for the top layer, after Layer3D::render moved the camera
    if (!g_ok || !g_root || !g_on || !g99f_active() || !g99f_dir_hud_shown() || g_top != at<void*>(GB, 0x18290a8)) return;
    void* cam = the_cam(); if (!cam) return;
    if (!g_logged_thread) { g_logged_thread = true; slog("G17.4 markers drawn in the frame: thread %lu (the update runs on thread %lu)", GetCurrentThreadId(), g_tick_thread); }
    if (!g_s.old_mk) { draw_markers_new(cam); if (!g_pb) draw_overlay(cam, false); else { for (auto& b : g_ln) show(b, false); for (auto& b : g_end) show(b, false); } }   // G17.5: in playback the order lines of the live take are hidden
    measure_markers(cam);
}
static void ui_draw(void* env) {
    const bool want = g99f_active() && g99f_dir_hud_shown();   // G17.4: H hides the bar, the markers, the lines, the timeline and the Director HUD
    if (!want) { if (g_root && g_top == at<void*>(GB, 0x18290a8)) f_vis(g_root, 0); return; }   // the root hides the markers and the lines too
    const double c0 = now_s(); if (!ui_build()) return; f_vis(g_root, 1);
    void* cam = the_cam(); Actor* sel = g_on && g_sel >= 0 && g_sel < (int)g_s.actors.size() ? &g_s.actors[g_sel] : nullptr;
    if (cam) for (auto& a : g_s.actors) { bool done = false; for (auto& k : a.men) if (alive(k)) { const V3 p = pos(k.m); g_yup = f_w2s(cam, p.x, p.y + 100, p.z, false).y > f_w2s(cam, p.x, p.y, p.z, false).y; done = true; break; } if (done) break; }
    show(g_bar, true);
    for (int i = 0; i < B_N; ++i) {
        int col = 0x2A323C; std::string lab = kBtn[i];
        if (i == B_START) { lab = g_mach_on ? "RELER" : g_on ? "STOP" : "START"; col = g_mach_on ? 0x34404D : g_on ? 0x7A2E2E : 0x2E6B3A; }
        else if (i == B_DEL) { lab = "APAGAR"; col = g_blk_ai >= 0 ? 0x7A2E2E : 0x1B2026; }
        else if (i == B_PLAY) { const bool p = g99f_dir_paused(); lab = p ? "RODAR" : "PAUSAR"; col = !g_on ? 0x1B2026 : p ? 0x2E6B3A : 0x34404D; }
        else if (i == B_RESET) col = g_on ? 0x34404D : 0x1B2026;
        else if (!sel) col = 0x1B2026;
        else if ((i == g_mode) || (i == B_WAIT && g_subm == SUB_WAIT) || (i == B_DIE && g_subm == SUB_DIE) || (i >= B_LINE && i <= B_GAME && sel->form == i - B_LINE + F_LINE - (i == B_GAME ? 4 : 0))) col = 0x9C7A3A;
        show(g_btn[i], true, col, lab);
    }
    show(g_hero_btn, g_mach_on, g_hero_free ? 0x2E6B3A : 0x34404D, g_hero_free ? "HEROI: LIVRE" : "HEROI: ATOR");   // G17.8b
    const int nsub = g_subm == SUB_WAIT ? 3 : g_subm == SUB_DIE ? 5 : 0; const Box& at_ = g_btn[g_subm == SUB_WAIT ? B_WAIT : B_DIE];
    for (int i = 0; i < kSubN; ++i) { if (i < nsub) place(g_sub[i], at_.x + i * 32.f, 40); show(g_sub[i], i < nsub, 0x3A4552, i < nsub ? (g_subm == SUB_WAIT ? kSubWait[i] : kSubDie[i]) : ""); }
    g_qmap.clear(); if (sel) for (int j = 0; j < (int)sel->steps.size(); ++j) if (!sel->steps[j].deleted) g_qmap.push_back(j);
    if (g_qmap.size() > (size_t)kQueue) g_qmap.erase(g_qmap.begin(), g_qmap.end() - kQueue);
    for (int i = 0; i < kQueue; ++i) {
        if (true) { show(g_qb[i], false); continue; }   // G17.4: the timeline shows the orders
        const Step& s = sel->steps[g_qmap[i]]; const bool now_ = sel->body == g_qmap[i];
        show(g_qb[i], true, s.ended ? 0x252B32 : now_ ? 0x9C7A3A : 0x2A323C, step_label(s));
    }
    std::string st;
    if (!g_on) st = "START (F6) LIGA A CENA E TIRA A PAUSA. DEPOIS CLIQUE NUM MARCADOR. F7 BARRA, F9 IMAGEM LIMPA";
    else if (!sel) st = g_pb ? "VENDO A GRAVACAO: CLIQUE OU ARRASTE NA REGUA. AO VIVO GRAVA DE NOVO" : "1) CLIQUE NUM MARCADOR   2) ESCOLHA A ORDEM   3) CLIQUE NO CHAO";
    else {
        std::string u = sel->name; for (char& c : u) c = (char)toupper((unsigned char)c);
        st = u + (sel->team == 1 ? " (ALIADO), " : " (INIMIGO), ") + std::to_string(living(*sel)) + " VIVOS";
        if (g_mode == B_WALK || g_mode == B_RUN) st += ". CLIQUE NO CHAO: DESTINO";
        else if (g_mode == B_LOOK) st += ". CLIQUE NO CHAO: PARA ONDE OLHAR";
        else if (g_mode == B_FIRE) st += ". ATIRAR: CLIQUE NO CHAO (DIRECAO) OU NUM MARCADOR (ALVO)";
        else st += ". CLIQUE NUMA ORDEM DA FILA PARA APAGAR";
    }
    if (!g_msg.empty() && now_s() - g_msg_t < 4) st = g_msg;
    if (g_on && g99f_dir_paused() && st != "PAUSADO") st = "PAUSADO | " + st;
    tl_draw(sel); box_at(g_status, 6, g_status_y, SWu - 12, 0x0E1217, st);
    if (!g_warns.empty() && !g_w_ignored) {   // G17.5b: the warnings of the script, on screen
        std::string t = "AVISO: " + g_warns[0]; if (g_warns.size() > 1) t += "  (+" + std::to_string(g_warns.size() - 1) + " AVISOS NO LOG)";
        if (t.size() > 150) t = t.substr(0, 147) + "..."; for (char& c : t) c = (char)toupper((unsigned char)c);
        const float wy = g_status_y + 12, bw = SWu - 12 - (g_w_missing ? 124.f : 62.f), clear_armed = now_s() - g_w_clear_t < 5;
        box_at(g_wband, 6, wy, bw, 0x6B4A12, t);
        if (g_w_missing) { box_at(g_wclr, 6 + bw + 2, wy, 60, clear_armed ? 0xA03A3A : 0x5A2A2A, clear_armed ? "CONFIRMAR" : "LIMPAR ROTEIRO"); g_tl_hits.push_back({6 + bw + 2, wy, 60, 10, -1, -1, 11}); } else show(g_wclr, false);
        box_at(g_wign, SWu - 6 - 60, wy, 60, 0x34404D, "IGNORAR"); g_tl_hits.push_back({SWu - 6 - 60, wy, 60, 10, -1, -1, 12});
    } else { show(g_wband, false); show(g_wclr, false); show(g_wign, false); }
    int nm = 0, nd = 0; float x, y;
    if (sel && cam) {
        const int col = sel->team == 1 ? 0x76B4FF : 0xFF7070;
        for (auto& k : sel->men) if (alive(k) && nm < kMarks) { const V3 p = pos(k.m); if (to_ui(cam, {p.x, p.y + 70, p.z}, &x, &y)) { place(g_mark[nm], x - 2, y - 2); show(g_mark[nm++], true, col); } }
        void* lead = nullptr; for (auto& k : sel->men) if (alive(k) && k.st == 1) { lead = k.m; break; }
        if (false && lead) {   // G17.3c: replaced by draw_overlay; the way the game will walk (the lead soldier's own path), and every soldier's place at the end
            uint8_t* mv = (uint8_t*)move_of(lead); const V3* b = at<V3*>(mv, 0x2e8); const V3* e = at<V3*>(mv, 0x2f0); const int np = b && e > b ? (int)(e - b) : 0;
            V3 prev = pos(lead);
            for (int i = 0; i < np && nd < kDots - 16; ++i) { const V3 q = b[i]; const float L = dist(prev, q); const int steps = (int)fminf(12.f, L / 40.f) + 1; for (int j = 1; j <= steps && nd < kDots - 16; ++j) { const V3 m{prev.x + (q.x - prev.x) * j / steps, q.y, prev.z + (q.z - prev.z) * j / steps}; if (to_ui(cam, {m.x, m.y + 4, m.z}, &x, &y)) { place(g_dot[nd], x - 1.25f, y - 1.25f); show(g_dot[nd++], true, 0xE2CFA2); } } prev = q; }
            for (auto& k : sel->men) if (alive(k) && k.st == 1 && nd < kDots) { V3 gp = k.goal; gp.y = pos(k.m).y; if (to_ui(cam, {gp.x, gp.y + 4, gp.z}, &x, &y)) { place(g_dot[nd], x - 1.25f, y - 1.25f); show(g_dot[nd++], true, 0x9CE29C); } }
        }
    }
    for (int i = nm; i < kMarks; ++i) show(g_mark[i], false);
    for (int i = nd; i < kDots; ++i) show(g_dot[i], false);
    if (g_s.old_mk) { if (cam) draw_overlay(cam); else hide_overlay(); } else if (!g_on || !cam) hide_overlay();   // G17.4: placed in g174_before_top_render
    const double c = (now_s() - c0) * 1000; g_ui_cost += c; g_ui_worst = fmax(g_ui_worst, c); ++g_ui_n;
    if (now_s() - g_ui_log > (g_s.test_ui ? 1 : 5)) {
        if (g_ui_n) slog("G17.3 buttons cost: drawing %.3f ms per update (worst %.3f) over %d updates; clicks %d, picking %.3f ms each (worst %.3f), soldiers looked at %d", g_ui_cost / g_ui_n, g_ui_worst, g_ui_n, g_pick_n, g_pick_n ? g_pick_cost / g_pick_n : 0, g_pick_worst, g_pick_seen);
        static const bool test_env = getenv("NOBLEMEN_G173C_TEST") != nullptr;   // G17.3c, tests only: the buttons are reported before START too
        if ((g_s.test_ui || test_env) && cam) {   // test only: where the squads and the buttons are, in pixels of the window
            RECT r{}; GetClientRect(platform_hwnd(), &r); const float cw = (float)r.right, ch = (float)r.bottom; std::string d;
            std::vector<std::string> it; char b[128]; auto px = [&](const Box& q) { char c[40]; snprintf(c, sizeof c, "%.0f,%.0f", (q.x + q.w / 2) / SWu * cw, (1 - (q.y + q.h / 2) / SHu) * ch); return std::string(c); };
            auto flush = [&](const char* tag) { std::string d2; for (auto& e : it) { if (d2.size() + e.size() > 170) { slog("%s%s", tag, d2.c_str()); d2.clear(); } d2 += e; } if (!d2.empty()) slog("%s%s", tag, d2.c_str()); it.clear(); };   // G17.4: short lines, the log cuts the long ones
            for (int i = 0; i < B_N; ++i) it.push_back(std::string(" ") + kBtn[i] + "=" + px(g_btn[i]));
            for (int i = 0; i < kSubN; ++i) if (g_sub[i].vis == 1) { snprintf(b, sizeof b, " S%d=", i); it.push_back(b + px(g_sub[i])); }
            flush("G17.3 test buttons:");
            if (g_on) for (auto& a : g_s.actors) if (living(a)) { V3 c3 = centre(a); for (auto& k : a.men) if (alive(k)) { c3.y = pos(k.m).y; break; } if (to_ui(cam, {c3.x, c3.y + 30, c3.z}, &x, &y)) { snprintf(b, sizeof b, " %s=%.0f,%.0f", a.name.c_str(), x / SWu * cw, (1 - y / SHu) * ch); it.push_back(b); } }
            flush("G17.3 test squads on screen:");
            for (int i = 0; i < g_mk_n; ++i) if (g_mk[i].vis == 1) it.push_back(" M_" + g_s.actors[g_mk_actor[i]].name + "=" + px(g_mk[i]));
            flush("G17.3c test markers:");
            for (auto& h : g_tl_hits) if (h.kind == 7) { Box q; q.x = h.x + 2; q.y = h.y; q.w = 0; q.h = h.h; it.push_back(" RULERL=" + px(q)); q.x = h.x + h.w - 2; it.push_back(" RULERR=" + px(q)); }   // G17.5 test: the ends of the ruler
            for (auto& h : g_tl_hits) { if (h.kind == 6 || h.kind == 7) continue; std::string n = h.kind == 11 ? "WCLR" : h.kind == 12 ? "WIGN" : h.kind == 8 ? "TR" + std::to_string(h.st) : h.kind == 4 ? "TLUP" : h.kind == 5 ? "TLDN" : h.kind == 2 ? "FOLD_" + g_s.actors[h.ai].name : h.kind == 0 ? "K_" + g_s.actors[h.ai].name + "_" + std::to_string(h.st) : "TR_" + g_s.actors[h.ai].name;
                if (h.kind == 1 && h.x > 50) continue; Box q; q.x = h.x; q.y = h.y; q.w = h.w; q.h = h.h; it.push_back(" " + n + "=" + px(q)); }
            flush("G17.4 test timeline:");
        }
        g_ui_cost = g_ui_worst = g_pick_cost = g_pick_worst = 0; g_ui_n = g_pick_n = g_pick_seen = 0; g_ui_log = now_s();
    }
}
static bool inside(const Box& b, float x, float y) { return b.vis == 1 && x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h; }
static void order(const std::string& text) {
    if (!g_on) { msg("RECUSADA: APERTE START (F6) PRIMEIRO"); return; } if (g_sel < 0) { msg("RECUSADA: ESCOLHA UM ESQUADRAO"); return; }
    if (!living(g_s.actors[g_sel])) { msg("RECUSADA: O ESQUADRAO NAO TEM NINGUEM VIVO"); return; }
    g_orders.push_back({g_sel, text}); std::string u = g_s.actors[g_sel].name + ": " + text; for (char& c : u) c = (char)toupper((unsigned char)c);
    msg(g99f_dir_paused() ? "NA FILA, CENA PAUSADA (ESPACO OU RODAR): " + u : "ACEITA: " + u);
}
static void ui_click(void* env, float ux, float uy) {
    Actor* sel = g_on && g_sel >= 0 ? &g_s.actors[g_sel] : nullptr;
    for (int i = 0; i < B_N; ++i) if (inside(g_btn[i], ux, uy)) {
        if (i == B_START) { g_key.store(1); return; }
        if (i == B_DEL) { delete_block(); return; }
        if (i == B_PLAY) { if (!g_on) { msg("APERTE START (F6) PRIMEIRO"); return; } const bool p = !g99f_dir_paused(); g99f_dir_set_paused(env, p); msg(p ? "PAUSADO" : "RODANDO"); return; }
        if (i == B_RESET) { if (g_on) g_key.store(2); return; }
        if (!sel) { msg(g_on ? "ESCOLHA UM ESQUADRAO" : "APERTE START (F6) PRIMEIRO"); return; }
        if (i == B_WALK || i == B_RUN || i == B_LOOK || i == B_FIRE) { g_mode = g_mode == i ? -1 : i; g_subm = SUB_NONE; return; }
        if (i == B_WAIT || i == B_DIE) { const int sm = i == B_WAIT ? SUB_WAIT : SUB_DIE; g_subm = g_subm == sm ? SUB_NONE : sm; g_mode = -1; return; }
        if (i == B_GONE) { order("some"); g_mode = -1; g_subm = SUB_NONE; return; }
        order(std::string("forma ") + kForm[i == B_GAME ? F_GAME : i - B_LINE + F_LINE]); return;
    }
    if (g_mach_on && inside(g_hero_btn, ux, uy)) { hero_toggle("button"); return; }   // G17.8b
    for (int i = 0; i < kSubN; ++i) if (inside(g_sub[i], ux, uy)) { order(g_subm == SUB_WAIT ? std::string("espera ") + kSubWaitV[i] : std::string("morre ") + kSubDieV[i]); g_subm = SUB_NONE; return; }
    for (int i = 0; i < kQueue && sel; ++i) if (inside(g_qb[i], ux, uy) && i < (int)g_qmap.size()) {
        Step& s = sel->steps[g_qmap[i]];
        if (!s.label.empty()) for (auto& a : g_s.actors) for (auto& t : a.steps) if (t.trig == T_AFTER && t.ref == s.label && !t.deleted) { msg("OUTRA ORDEM ESPERA POR ESTA ('apos " + s.label + "')"); return; }
        int nth = 0; for (int j = 0; j < g_qmap[i]; ++j) if (!sel->steps[j].deleted && sel->steps[j].text == s.text) ++nth;
        std::string err; if (!file_del(*sel, s.text, nth, &err)) { msg(err); return; }
        s.deleted = true; msg(s.begun ? "ORDEM APAGADA DO ARQUIVO; SAI DA CENA NO PROXIMO RESET" : "ORDEM APAGADA"); return;
    }
    if (inside(g_bar, ux, uy) || inside(g_status, ux, uy)) return;
    if (tl_click(ux, uy)) return;
    if (!g_on) { msg("APERTE START (F6) PRIMEIRO"); return; }
    void* cam = the_cam(); if (!cam) return;
    const float sx = ux, sy = g_yup ? uy : SHu - uy; const double t0 = now_s();
    if (sel && g_mode == B_FIRE) {   // G17.6: a marker of another squad = ATIRA at it; the ground = DISPARA towards that point
        for (int i = g_mk_n - 1; i >= 0; --i) if (inside(g_mk[i], ux, uy) && g_mk_actor[i] != g_sel) { order("atira " + g_s.actors[g_mk_actor[i]].name + " 3 1"); g_mode = -1; return; }
        void* ground = at<void*>(env, 0x8b0); V3 o{}; const float d = ground ? vf<F_hit>(ground, 0x698)(ground, sx, sy, &o, nullptr, false, false) : -1;
        if (d < 0) { msg("RECUSADA: CLIQUE NO CHAO (DIRECAO) OU NUM MARCADOR (ALVO)"); return; }
        const V3 c = centre(*sel); char b[64]; snprintf(b, sizeof b, "dispara %.0f 3 1", deg_of(sel->dir, {o.x - c.x, 0, o.z - c.z})); order(b); g_mode = -1; return;
    }
    if (sel && (g_mode == B_WALK || g_mode == B_RUN || g_mode == B_LOOK)) {
        void* ground = at<void*>(env, 0x8b0); V3 o{}; const float d = ground ? vf<F_hit>(ground, 0x698)(ground, sx, sy, &o, nullptr, false, false) : -1;
        if (d < 0) { msg("RECUSADA: SEM DESTINO, ESSE PONTO NAO E CHAO"); return; }
        char b[64];
        if (g_mode == B_LOOK) { const V3 c = centre(*sel); snprintf(b, sizeof b, "olha %.0f", deg_of(sel->dir, {o.x - c.x, 0, o.z - c.z})); }
        else { const V3 v{o.x - sel->start.x, 0, o.z - sel->start.z}; snprintf(b, sizeof b, "%s %.0f %.0f", g_mode == B_RUN ? "corre" : "anda", v.x * sel->dir.x + v.z * sel->dir.z, -v.x * sel->dir.z + v.z * sel->dir.x); }
        if (g_s.test_ui) slog("G17.3 buttons: ground click at (%.1f, %.1f) -> world (%.1f, %.1f)", ux, uy, o.x, o.z);
        order(b); g_mode = -1; return;
    }
    for (int i = g_mk_n - 1; i >= 0; --i) if (inside(g_mk[i], ux, uy)) {   // G17.3c: the markers first: a big target, the same size at any distance
        g_sel = g_mk_actor[i]; g_mode = -1; g_subm = SUB_NONE; std::string u = g_s.actors[g_sel].name; for (char& c : u) c = (char)toupper((unsigned char)c); msg(u + " ESCOLHIDO");
        slog("G17.3 buttons: %s selected (marker %d)", g_s.actors[g_sel].name.c_str(), i); return;
    }
    // picking: the game's own test on the body, then the nearest soldier within 12 units of the screen, for the gaps between the arms and legs
    int best = -1; float bd = 1e9f; bool exact = false; int seen = 0;
    for (int ai = 0; ai < (int)g_s.actors.size(); ++ai) for (auto& k : g_s.actors[ai].men) {
        if (!alive(k)) continue; const V3 p = pos(k.m); float x, y; if (!to_ui(cam, {p.x, p.y + 28, p.z}, &x, &y)) continue;
        const float dd = hypotf(x - ux, y - uy); if (dd > 60) continue; ++seen;
        V3 o{}; const float h = vf<F_hit>(k.m, 0x698)(k.m, sx, sy, &o, nullptr, false, false);
        if (h >= 0) { if (!exact || h < bd) { best = ai; bd = h; exact = true; } }
        else if (!exact && dd <= 12 && dd < bd) { best = ai; bd = dd; }
    }
    const double c = (now_s() - t0) * 1000; g_pick_cost += c; g_pick_worst = fmax(g_pick_worst, c); ++g_pick_n; g_pick_seen += seen;
    g_mode = -1; g_subm = SUB_NONE;
    if (best < 0) { g_sel = -1; if (g_s.test_ui) slog("G17.3 buttons: click at (%.1f, %.1f): nobody (%d soldiers near, %.3f ms)", ux, uy, seen, c); return; }
    g_sel = best; slog("G17.3 buttons: %s selected (%s, %.1f, %d soldiers near, %.3f ms)", g_s.actors[best].name.c_str(), exact ? "on the body" : "near the body", bd, seen, c);
}
static void ui_input(void* env) {
    std::vector<UiClick> cl; { std::lock_guard<std::mutex> l(g_uimx); cl.swap(g_clicks); }
    if (!g_on) g_sel = -1;
    if (g_sel >= (int)g_s.actors.size()) g_sel = -1;
    if (!(g99f_active() && g99f_dir_hud_shown())) return;   // G17.4: nothing drawn, nothing clicked: the orders already given go on
    for (auto& c : cl) { const float ux = c.fx * SWu, uy = (1 - c.fy) * SHu;
        if (c.kind == 4) { if (g_pb_drag) pb_enter(g_tl_t_at(ux), "drag"); continue; }
        if (c.kind == 5) { if (g_pb_drag) { g_pb_drag = false; slog("G17.5 playhead dragged to t=%.2f", g_pb_t); } continue; }
        ui_click(env, ux, uy); }
}
void g171_tick(void* env, bool alive_env) {   // after Environment::update, on the game thread
    g_tick_thread = GetCurrentThreadId();
    if (!g_ok) return;
    static bool ff = false; static int ff_due = 0;   // G17.3c probe B3: a whole update of the game run from here, to go to a time without drawing
    const int k = ff ? 0 : g_key.exchange(0);
    if (alive_env) { void* h = at<void*>(env, 0x8d0); g_free_hero = h; g_free_sq = h ? squad_of(h) : nullptr; }   // G17.8b: the Nobleman of this battle, every update
    if (alive_env && !ff) { ui_input(env); ui_draw(env); note_draw(); }
    if (g_on && (!alive_env || env != g_env || *p_finished)) end_scene(*p_finished ? "battle finished" : "left the battle", false);
    static void* mach_env = nullptr; static int mach_frames = 0; static double mach_log = 0; extern bool g175_machinima_file();
    if (!alive_env) { g_morale_env = nullptr; if (mach_env) { morale_patch(false); g_mach_on = false; mach_env = nullptr; g_pb = false; } return; }
    if (env != mach_env) { mach_env = env; mach_frames = 0; g_mach_on = g175_machinima_file(); hero_load(); g_pb = false; rec_clear(); if (g_mach_on) { g_c_sq_pass = g_c_sq_block = g_c_ai_pass = g_c_ai_block = g_c_ord = g_c_rein = g_c_res = 0; slog("G17.5b MACHINIMA battle: no AI from the first frame; the scene starts by itself"); } }
    if (g_mach_on && !g_on && ++mach_frames >= 20 && (mach_frames - 20) % 120 == 0 && !*p_finished) { g_env = env; begin(env); }   // G17.5b: tried again every 2 s if it could not start
    if (g_mach_on) morale_patch(true);
    { static double sl = 0; static std::map<std::string, V3> last; if (g_on && g_s.test_ui && g_t - sl >= 1) { sl = g_t;   // G17.6 measurement: what each actor plays and how fast it goes
        for (auto& a : g_s.actors) for (auto& k : a.men) if (alive(k)) { const V3 p = pos(k.m); auto it = last.find(a.name); const float sp = it == last.end() ? 0 : dist(p, it->second); last[a.name] = p;
            slog("G17.6 sample t=%.1f %s type %d act %s anim %s speed %.1f/s y %.1f moving %d running %d", g_t, a.name.c_str(), a.type, body_act(a) >= 0 ? kAct[body_act(a)] : "-", rd((uint8_t*)k.m + 0x4f8).c_str(), sp, p.y, (int)vf<F_b>(k.m, 0x10c0)(k.m), at<int>(k.m, 0x1364)); break; }
        slog("G17.6 damage refused %ld, shots %ld (no weapon %ld; shots that made a projectile %ld, without %ld), projectiles in the field %d, deaths by MORRE only", g_dmg_off, g_shots, g_shots_noweapon, g_used, g_started, count_list(p_proj + 0x128)); } }
    if (g_mach_on && now_s() - mach_log >= 1) { mach_log = now_s();
        slog("G17.5 no-AI check (1 s): squad AI ran %ld (blocked %ld), soldier AI ran %ld (blocked %ld), orders %ld, reinforcements %ld, reserve armies blocked %ld, morale %s, scene %s",
             g_c_sq_pass, g_c_sq_block, g_c_ai_pass, g_c_ai_block, g_c_ord, g_c_rein, g_c_res, morale_text().c_str(), g_on ? (g_pb ? "playback" : "live") : "off");
        { void* h = g_free_hero; slog("G17.8b hero (1 s): %s; his squad ran %ld, his AI ran %ld; in cover %d; shots %ld; sound requests %ld (hero %ld, actors %ld, other %ld); staged playAttackSound calls %ld, requests %ld, empty lists %ld; throttled %ld (refused %ld)",
              g_hero_free ? "FREE" : "ACTOR", g_c_hero_sq, g_c_hero_ai, h ? at<int>(h, 0x1374) : -1, g_hero_fired, g_snd_req, g_snd_hero, g_snd_act, g_snd_other, g_vs_calls, g_vs_req, g_vs_empty, g_thr_req, g_thr_null); g_c_hero_sq = g_c_hero_ai = 0; }
        g_c_sq_pass = g_c_sq_block = g_c_ai_pass = g_c_ai_block = g_c_ord = g_c_rein = g_c_res = 0; }
    if (g_pb) { pb_log(); apply_orders_pb(); if (!*p_paused) { g99f_dir_set_paused(env, true); g_pb_dir = g_pb_dir ? 0 : 1; slog("G17.5 playback: SPACE -> %s", g_pb_dir ? "play" : "pause"); } }
    if (k == 6) { if (!g_mach_on) { msg("F5: SO NO MODO MACHINIMA"); note_show("HEROI: SO NO MODO MACHINIMA"); return; } hero_toggle("F5"); return; }   // G17.8b
    if (k == 3) { g_tl_on = !g_tl_on; slog("G17.4 F7: timeline %s", g_tl_on ? "shown" : "hidden"); return; }
    if (k == 5) { delete_block(); return; }
    if (k == 4) { g99f_dir_hud_force(!g99f_dir_hud_shown()); slog("G17.4 F9 (same as H): everything %s", g99f_dir_hud_shown() ? "shown" : "hidden"); return; }
    if (k == 1) { if (g_on) { end_scene("F6", true); if (g_mach_on) { g_env = env; begin(env); run_if_paused(env, "RELER"); } } else { g_env = env; begin(env); run_if_paused(env, "START"); } return; }   // G17.5: in MACHINIMA F6 reads the file again, AI never comes back
    if (k == 2) { if (g_on) { restart("BACKSPACE"); run_if_paused(env, "RESET"); } else slog("G17.3 BACKSPACE ignored: no scene"); return; }
    if (!g_on) return;
    static double last = 0; const double n = now_s(), step = n - last; last = n;
    if (!ff && ff_due != g_take && g_s.jump > 0 && g_take >= 2 && g_run && g_t < 0.05 && !*p_paused) {
        typedef void (SYSV* F_upd)(void*); static F_upd upd = (F_upd)(GB + 0xf54e40);   // Environment::update, through the loader's own hook (the tick runs again inside)
        ff_due = g_take; ff = true; const double t0 = now_s(); const size_t m0 = private_mb(); int nu = 0;
        typedef void (SYSV* F_manim)(void*, float, bool); static F_manim manim = (F_manim)(GB + 0xd59e40);   // Model::manuallyUpdateAnimationFrame
        while (g_on && g_run && g_t < g_s.jump && nu < 20000) { upd(env); ++nu; if (g_s.jump_anim) for (auto& a : g_s.actors) for (auto& k2 : a.men) if (alive(k2)) { h_model(k2.m); manim(k2.m, *p_ft, false); } }   // G17.5: the soldier's own update (CWModel::gameUpdate, the walking) runs from GameObjects::update, not from Environment::update
        ff = false; const double ms = (now_s() - t0) * 1000;
        slog("G17.3c B3 take %d: jumped to t=%.3f in %d updates, %.1f ms (%.3f ms each, x%.1f faster than real time); private %+.1f MB", g_take, g_t, nu, ms, nu ? ms / nu : 0, nu ? (nu / 60.0 * 1000) / ms : 0, ((double)private_mb() - (double)m0) / 1048576.0);
        if (!g_ref_t.empty() && g_ref_n == g_rn) {   // G17.5: the jumped state against take 1's recording at the same time
            int lo = 0, hi = (int)g_ref_t.size() - 1; while (lo < hi) { const int mid = (lo + hi + 1) / 2; if (g_ref_t[mid] <= g_t) lo = mid; else hi = mid - 1; }
            int i = 0, n = 0, live_bad = 0, fbad = 0; double dsum = 0, dmax = 0, fsum = 0, fmx = 0;
            for (auto& a2 : g_s.actors) for (auto& k2 : a2.men) { const Snap& r = g_ref_s[(size_t)lo * g_ref_n + i++]; const bool here = k2.m && !k2.gone && !dead(k2.m);
                if (here != (bool)r.ok) { ++live_bad; continue; } if (!here) continue;
                const V3 p = pos(k2.m); const double d = sqrt((p.x - r.p.x) * (p.x - r.p.x) + (p.z - r.p.z) * (p.z - r.p.z)); dsum += d; dmax = fmax(dmax, d);
                const double df = fabs(at<float>(k2.m, 0x4ac) - r.ps.frame); fsum += df; fmx = fmax(fmx, df); if (df > 1.0) ++fbad; ++n; }
            slog("G17.5 jump vs recording at t=%.3f (recorded frame t=%.3f): %d soldiers, position error mean %.2f max %.2f units, animation frame error mean %.2f max %.2f (%d over 1 frame), alive/dead mismatch %d (salto_anima %s)",
                 g_t, g_ref_t[lo], n, n ? dsum / n : 0, dmax, n ? fsum / n : 0, fmx, fbad, live_bad, g_s.jump_anim ? "sim" : "nao");
        }
        last = now_s(); return;
    }
    if (*p_paused) { if (g_run) g_pause += step; return; }
    refresh();
    for (auto& q : g_who) {   // kept up after the last instruction too, until BACKSPACE or F6
        void* m = q.first; void* mv = move_of(m); at<void*>(mv, 0x240) = *p_nav; at<void*>(mv, 0x248) = nullptr; at<uint8_t>(mv, 0x19a) = 0;   // what a squad writes for its soldiers
        if (dead(m)) continue;
        if (at<void*>(m, 0x8a0) && !armed(m)) vf<F_vp>(m, 0xef8)(m, nullptr);
        if (g_s.actors[q.second.first].armour == 2) hp(m) = hpmax(m) = 1e6f;
    }
    for (auto& a : g_s.actors) if (living(a)) { const V3 c = centre(a); f_moveto(a.squad, c.x, a.start.y, c.z); }   // the squad's label and its place for the enemies
    if (!g_run && !g_orders.empty() && g_take > 0) { g_run = true; g_pause += n - g_ended; slog("G17.3 take %d goes on at t=%.3f: an order from the buttons", g_take, g_t); title("SCENE PLAYING, TAKE " + std::to_string(g_take)); }
    if (!g_run) { if (g_take < g_s.reps && n - g_ended > g_s.gap) restart("repeat"); return; }
    g_t += *p_ft * *p_spd; ++g_frames;
    apply_orders(); drive_probes();
    for (auto& a : g_s.actors) for (auto& k : a.men) {   // how far somebody else moved a soldier who should stand still
        if (!alive(k) || k.st) { k.resting = false; continue; }
        const V3 p = pos(k.m); if (!k.resting) { k.resting = true; k.rest = p; } const float d = dist(p, k.rest); if (d > g_drift) { g_drift = d; g_drifter = a.name; }
    }
    for (auto& a : g_s.actors) for (Step& s : a.steps) if (s.trig == T_REACH && !s.fired) { const Actor& b = g_s.actors[s.refactor]; if (dist(anchor(b), local(b.start, b.dir, s.tf, s.tr)) <= s.rad) s.fired = true; }
    for (auto& a : g_s.actors) run_actor(a);
    if (g_frames % 6 == 0) { std::vector<Probe> pv; for (auto& a : g_s.actors) for (auto& k : a.men) pv.push_back(probe(k)); g_pr.push_back(pv); std::vector<V3> v; for (auto& a : g_s.actors) for (auto& k : a.men) v.push_back(k.m && !k.gone ? pos(k.m) : V3{0, 0, 0}); g_tr.push_back(v); }
    rec_frame();   // G17.5
    once_a_second();
    bool over = true; for (auto& a : g_s.actors) over = over && a.over;
    if (over && g_s.fim_auto) finish_take("script done"); else if (g_t >= g_s.maxt) { std::string w; for (auto& a : g_s.actors) if (!a.over) w += " " + a.name; slog("G17.3 WARNING: duracao_max reached; still waiting:%s", w.c_str()); finish_take("duracao_max"); }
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
    slog("G17.3 in the picture: %d of %d actors, %.0f to %.0f units from the camera", in, all, in ? lo : 0, hi);
}

static bool swap_slot(uint64_t slot, uint64_t expect, void* repl, void** orig, const char* what) {
    void** s = (void**)(GB + slot);
    if (*s != GB + expect) { slog("G17.3: slot 0x%llx of %s is not the expected one", (unsigned long long)slot, what); return false; }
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
        {"_ZN5SquadC1Eii", 0xf044c0, (void**)&f_sqnew}, {"_ZN6Player8addSquadEP5Squadibb", 0xf28eb0, (void**)&f_addsq}, {"_ZN6Player11removeSquadEP5Squadb", 0xf2ab30, (void**)&f_rmsq},
        {"_Znwm", 0x14d9eb0, (void**)&f_new}, {"_ZN4Game18unitIsClassifiedAsEii", 0x1314460, (void**)&f_cls}, {"_ZN4Game13getMaxArmyCapEi", 0x13145a0, (void**)&f_cap},
        {"_ZN4Game20getTeamMoralePercentEi", 0x131e160, (void**)&f_pct}, {"_ZN7CWModel15getRangedWeaponEv", 0x11ff970, (void**)&f_ranged}, {"_ZN11Game3DModel11startAttackEP10GameWeapon", 0x109ca70, (void**)&f_startatk},
        {"_ZN5Squad14forceIntoMeleeEPS_", 0xf11470, (void**)&f_forcemelee}, {"_ZN4Game16battleTeamMoraleE", 0x183ca58, (void**)&p_morale[0]}, {"_ZN4Game19battleTeamMoraleMaxE", 0x183ca70, (void**)&p_morale[1]},
        {"_ZN4Game21battleTeamMoraleBonusE", 0x183ca88, (void**)&p_morale[2]},
        {"_ZN6Sprite" "C1Ev", 0, (void**)&f_spr}, {"_ZN4FillC1Effifff", 0, (void**)&f_fill}, {"_ZN9TextFieldC1ERK" STR_T "iii", 0, (void**)&f_tf}, {"_ZN9TextField7setTextERK" STR_T, 0, (void**)&f_text},
        {"_ZN8Object3D8setScaleEfff", 0, (void**)&f_scale}, {"_ZN13DisplayObject17setColorRecursiveEi", 0, (void**)&f_col}, {"_ZN13DisplayObject13setVisibilityEi", 0, (void**)&f_vis},
        {"_ZN11MathUtility6csRandE", 0x18180e0, (void**)&p_csrand}, {"_ZN11MathUtility11sRandomSeedE", 0x16f8570, (void**)&p_seed}, {"_ZN11MathUtility13numSRandCallsE", 0x18180bc, (void**)&p_ncalls}};
    for (auto& e : k) { *e.p = (void*)find(e.n); if (!*e.p || (e.at && (uint64_t)((uint8_t*)*e.p - GB) != e.at)) { ok = false; slog("G17.3: %s is not at the expected address (image+0x%llx)", e.n, *e.p ? (unsigned long long)((uint8_t*)*e.p - GB) : 0ULL); } }
    ok = ok && swap_slot(0x16ee350, 0xf07b50, (void*)h_squad, (void**)&o_squad, "Squad::gameUpdate")
        && swap_slot(0x16f1358, 0x12010d0, (void*)h_model, (void**)&o_model, "CWModel::gameUpdate")
        && swap_slot(0x16a6bc8, 0x10a7510, (void*)h_push, (void**)&o_push, "CWModel::updatePushBounding")
        && swap_slot(0x16a68c0, 0x120a1b0, (void*)h_can, (void**)&o_can, "CWModel::canAttack")
        && swap_slot(0x16a68c8, 0x120aca0, (void*)h_use, (void**)&o_use, "CWModel::tryToUseWeapon")
        && swap_slot(0x15c1698, 0xf60ab0, (void*)h_annih, (void**)&o_annih, "Environment::getAnnihilatedTeam")
        && swap_slot(0x16a6c08, 0x12007f0, (void*)h_ai, (void**)&o_ai, "CWModel::updateAI")
        && swap_slot(0x16a6508, 0x1211ae0, (void*)h_dmg, (void**)&o_dmg, "CWModel::takeDamage")
        && swap_slot(0x16e9cc8, 0xc3ad30, (void*)h_play, (void**)&o_play, "SoundManager::play")
        && swap_slot(0x16e9cd8, 0xc3a400, (void*)h_playd, (void**)&o_playd, "SoundManager::playDelayed")
        && swap_slot(0x15bc638, 0xf12520, (void*)h_orders, (void**)&o_orders, "Squad::updateOrders")
        && swap_slot(0x15bc490, 0xf07830, (void*)h_rein, (void**)&o_rein, "Squad::updateReinforce")
        && swap_slot(0x15c1638, 0xf4d020, (void*)h_reserve, (void**)&o_reserve, "Environment::checkReserveArmies");
    g_probe = getenv("NOBLEMEN_G178_SND") != nullptr;
    if (ok && g_probe) { const bool a = swap_slot(0x16e9cd0, 0xc3abb0, (void*)h_thr4, (void**)&o_thr4, "SoundManager::playThrottled (4 floats)"), b = swap_slot(0x16f13b0, 0xc3b3e0, (void*)h_thr1, (void**)&o_thr1, "SoundManager::playThrottled (1 float)");
        slog("G17.8b sound probe ON: every request logged; playThrottled hooks %d %d", (int)a, (int)b); }
    g_ok = ok; slog("G17.8b build: in MACHINIMA the Nobleman is FREE by default (F5 / HEROI button: FREE or ACTOR, kept as #@ heroi)"); slog("G17.6 build: CORRE with the run clip, staged fire (dispara/atira, interval, burst, no damage), ATIRAR button; G17.5b: MACHINIMA with any army (no AI from the first frame, the script never refuses the scene, warnings on screen); G17.5: MACHINIMA mode with no AI, recording and free navigation in time, ruler click and drag, transport"); slog("G17.3 machinima squads %s; script %s", ok ? "ready (F6 starts/stops, BACKSPACE restarts, battle only)" : "NOT installed", script_path().c_str());
}
#endif
