// G17.1 (build/g171.exe, -DG171 on top of g158b, trailer build only): machinima probe. One soldier of the battle becomes an actor:
// its squad does not see it while Squad::gameUpdate runs, so nobody but the script commands it; the rest of the squad goes on.
//   F6         starts / stops the scene        BACKSPACE  goes back to time zero
// The script is cena_sonda.ini next to trailer_battle.ini, read at every F6. Memory only; every slot is checked before the swap.
#if defined(G171) && defined(G15_TRAILER)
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
#include <vector>

#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
void* platform_window();
int g171_troop_id(const std::string& name);       // g152_trailer.cpp: names of the TROOPS page
std::string g171_script_path();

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
typedef void* (SYSV* F_pv)(void*);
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
typedef int (SYSV* F_dmg)(void*, float, int, float);
typedef void (SYSV* F_vi)(void*, int);
typedef void (SYSV* F_srand)(int);
typedef void* (SYSV* F_play)(const void*, float, float, float, bool, float, float);
typedef void* (SYSV* F_playd)(float, const void*, float, float, float, bool, float, float);
typedef bool (SYSV* F_isp)(const void*, bool);
typedef void* (SYSV* F_stop)(const void*);
typedef V3 (SYSV* F_w2s)(void*, float, float, float, bool);
typedef float (SYSV* F_hit)(void*, float, float, V3*, void*, bool, bool);
static F_w2s f_w2s;
static F_fwd f_fwd; static F_at f_moveto; static F_srand f_srand; static F_isp f_isplaying; static F_stop f_stop; static F_v f_del, f_clearp;
static uint8_t *p_squads, *p_models, *p_proj, *p_all, *p_objs[4], *p_paused, *p_finished, *p_csrand;
static void **p_fx, **p_nav; static float *p_ft, *p_spd, *p_lim, *p_sud; static int *p_seed, *p_ncalls;
static F_v o_squad, o_reinf, o_model; static F_annih o_annih; static F_b o_can; static int (SYSV* o_use)(void*); static F_ai o_ai; static F_dmg o_dmg; static F_vi o_blood; static F_vp o_proj; static F_play o_play; static F_playd o_playd;

static int type_of(void* o) { return at<int>(o, *(int64_t*)(*(uint8_t**)o - 0x18) + 8); }
static uint8_t* vital(void* o) { return (uint8_t*)o + *(int64_t*)(*(uint8_t**)o - 0x28); }   // +0xc invincible, +0x14 health, +0x18 health that means dead, +0x1c maximum, +0x24 dead
static int& invinc(void* o) { return at<int>(vital(o), 0xc); }
static float& hp(void* o) { return at<float>(vital(o), 0x14); }
static float& hpmax(void* o) { return at<float>(vital(o), 0x1c); }
static int dead(void* o) { return at<int>(vital(o), 0x24); }
static V3 pos(void* o) { return at<V3>(o, 0x98); }
static float dist(V3 a, V3 b) { return hypotf(a.x - b.x, a.z - b.z); }
static void* move_of(void* m) { return at<void*>(m, 0xfb0); }
static void* target_of(void* m) { return vf<F_pv>(m, 0xed0)(m); }
static V3 facing(void* m) { const V3 f = f_fwd(m); const float n = hypotf(f.x, f.z); return n > 1e-4f ? V3{f.x / n, 0, f.z / n} : V3{0, 0, 1}; }

// ---- script
enum { S_WALK, S_RUN, S_LOOK, S_WAIT, S_DIE, S_FOE };   // S_FOE: test of question a, runs to a given distance of the nearest enemy
static const char* const kAct[] = {"anda", "corre", "olha", "espera", "morre", "procura"};
struct Step { int act; float a, b; std::string s; };
struct Script {
    int team = 1, type = 1005, nth = 2, reps = 1, load = 0, armour = 0;
    bool hero = true, cam = false, keep_fx = false; float gap = 1.f; std::vector<Step> steps;
};
static Script g_s;
static std::string low(std::string s) {
    for (char& c : s) c = (char)tolower((unsigned char)c);
    while (!s.empty() && isspace((unsigned char)s.back())) s.pop_back();
    size_t i = 0; while (i < s.size() && isspace((unsigned char)s[i])) ++i;
    return s.substr(i);
}
static bool load_script(std::string* err) {
    g_s = Script(); FILE* f = fopen(g171_script_path().c_str(), "rb"); char line[256]; int n = 0;
    if (!f) slog("G17.1 %s not found: built-in script used", g171_script_path().c_str());
    while (f && fgets(line, sizeof line, f)) {
        ++n; std::string s = line; if (s.rfind("\xEF\xBB\xBF", 0) == 0) s.erase(0, 3);
        s = low(s.substr(0, s.find_first_of("#;"))); if (s.empty() || s[0] == '[') continue;
        const size_t e = s.find('=');
        if (e != std::string::npos) {
            const std::string k = low(s.substr(0, e)), v = low(s.substr(e + 1)); const bool yes = v == "sim";
            if (k == "ator") {
                char side[32] = "", unit[48] = ""; int nth = 2;
                if (sscanf(v.c_str(), "%31s %47s %d", side, unit, &nth) < 2) { *err = "bad ator"; break; }
                g_s.team = !strcmp(side, "inimigos") ? 2 : 1; g_s.type = g171_troop_id(unit); g_s.nth = nth;
                if (!g_s.type) { *err = std::string("unknown unit ") + unit; break; }
            } else if (k == "protecao") g_s.armour = v == "invencivel" ? 1 : v == "blindado" ? 2 : 0;
            else if (k == "nobleman_invencivel") g_s.hero = yes;
            else if (k == "repeticoes") g_s.reps = atoi(v.c_str());
            else if (k == "intervalo") g_s.gap = (float)atof(v.c_str());
            else if (k == "carga") g_s.load = atoi(v.c_str());
            else if (k == "camera_teste") g_s.cam = yes;
            else if (k == "manter_efeitos") g_s.keep_fx = yes;
            else { *err = "unknown key " + k; break; }
            continue;
        }
        char w[32] = "", x[40] = "", y[40] = ""; sscanf(s.c_str(), "%31s %39s %39s", w, x, y); int a = -1;
        for (int i = 0; i < 6; ++i) if (!strcmp(w, kAct[i])) a = i;
        if (a < 0) { *err = std::string("unknown action ") + w; break; }
        g_s.steps.push_back({a, (float)atof(x), (float)atof(y), a == S_DIE ? x : ""});
    }
    if (f) fclose(f);
    if (!err->empty()) { *err += " (line " + std::to_string(n) + ")"; return false; }
    if (g_s.steps.empty()) g_s.steps = {{S_WALK, 250, 0, ""}, {S_LOOK, 90, 0, ""}, {S_WAIT, 1, 0, ""}, {S_DIE, 0, 0, "death1"}, {S_WAIT, 3, 0, ""}};
    return true;
}

// ---- scene state (game thread only)
static bool g_on = false, g_run = false, g_dying = false, g_begun = false;
static void *g_env = nullptr, *g_squad = nullptr, *g_actor = nullptr;
static int g_id = 0, g_regiment = 0, g_step = 0, g_take = 0, g_frames = 0, g_nproj = 0, g_ndmg = 0, g_nblood = 0;
static V3 g_start, g_dir, g_goal;
static double g_t = 0, g_t_step = 0, g_r0 = 0, g_pause = 0, g_reset_ms = 0, g_ended = 0;
static float g_limits[2], g_dmgsum = 0, g_dev_worst = 0;
static std::vector<std::string> g_sounds, g_evref, g_ev;   // sounds: names played by the actor in this take
static std::map<std::string, int> g_names;                // every sound the game played while the scene was on
static std::vector<V3> g_ref, g_tr; static std::vector<double> g_resets; static size_t g_mem0 = 0;

static void title(const std::string& s) { if (HWND w = (HWND)platform_window()) SetWindowTextA(w, ("Noblemen: 1896 [TRAILER]" + (s.empty() ? s : " - " + s)).c_str()); }
static bool in_list(uint8_t* head, void* o) { for (uint8_t* n = at<uint8_t*>(head, 8); n && n != head; n = at<uint8_t*>(n, 8)) if (at<void*>(n, 0x10) == o) return true; return false; }
static int count_list(uint8_t* head) { int n = 0; for (uint8_t* p = at<uint8_t*>(head, 8); p && p != head && n < 100000; p = at<uint8_t*>(p, 8)) ++n; return n; }
static bool actor_exists() { return g_actor && in_list(p_models + 0x128, g_actor) && at<int>(g_actor, 0x9ac) == g_id; }   // dead or not
static void event(const char* fmt, ...) {
    char b[200]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); g_ev.push_back(b);
    slog("G17.1 take %d t=%.3f real=%.3f %s", g_take, g_t, now_s() - g_r0 - g_pause, b);
}

// ---- hooks
static SYSV void h_squad(void* s) {
    if (!g_on || s != g_squad) { o_squad(s); return; }
    uint8_t *head = (uint8_t*)s + 0x8b8, *node = nullptr;
    for (uint8_t* n = at<uint8_t*>(head, 8); n != head; n = at<uint8_t*>(n, 8)) if (g_actor && at<void*>(n, 0x10) == g_actor) { node = n; break; }
    if (node) at<void*>(node, 0x10) = nullptr;         // the game itself skips empty entries of this list
    o_squad(s);
    if (node) at<void*>(node, 0x10) = g_actor;
}
// the soldier's own update reads the orders of its squad (target, range, way points, melee): the actor finds none
static SYSV void h_model(void* m) {
    if (!g_on || m != g_actor || !g_squad) { o_model(m); return; }
    uint8_t* q = (uint8_t*)g_squad; void* tgt = at<void*>(q, 0x858); const uint8_t b[3] = {q[0x6a4], q[0x6a5], q[0x6aa]}; const int64_t way = at<int64_t>(q, 0x8f8);
    at<void*>(q, 0x858) = nullptr; q[0x6a4] = q[0x6a5] = q[0x6aa] = 0; at<int64_t>(q, 0x8f8) = 0;
    o_model(m);
    at<void*>(q, 0x858) = tgt && in_list(p_squads, tgt) ? tgt : nullptr; q[0x6a4] = b[0]; q[0x6a5] = b[1]; q[0x6aa] = b[2]; at<int64_t>(q, 0x8f8) = way;
}
static SYSV bool h_can(void* m) { return g_on && m == g_actor ? false : o_can(m); }   // without this the soldier fires by itself, even with no target
static SYSV int h_use(void* m) { return g_on && m == g_actor ? 0 : o_use(m); }
static SYSV void h_reinf(void* s) { if (g_on && s == g_squad) return; o_reinf(s); }
static SYSV int h_annih(void* e, bool b) { return g_on ? 0 : o_annih(e, b); }
static SYSV int h_ai(void* m, void* ai) { return g_on && m == g_actor ? 0 : o_ai(m, ai); }
static SYSV int h_dmg(void* m, float d, int k, float p) {
    const int r = o_dmg(m, d, k, p);
    if (g_on && m == g_actor) {
        ++g_ndmg; if (r & 1) g_dmgsum += d;
        if (g_ndmg <= 12 || dead(m)) slog("G17.1 actor damage %.1f accepted=%d health %.1f/%.1f dead=%d", d, r & 1, hp(m), hpmax(m), dead(m));
    }
    return r;
}
static SYSV void h_blood(void* m, int k) { if (g_on && m == g_actor) ++g_nblood; o_blood(m, k); }
static SYSV void h_proj(void* m, void* p) { if (g_on && m == g_actor) ++g_nproj; o_proj(m, p); }
static void note_sound(const void* name, float x, float z, bool loop, float delay) {
    if (!g_on) return;
    ++g_names[rs(name)];
    const bool near_actor = actor_exists() && fabsf(pos(g_actor).x - x) < 25 && fabsf(pos(g_actor).z - z) < 25;
    if (!g_dying && !near_actor) return;
    const std::string n = rs(name); bool seen = false; for (auto& s : g_sounds) if (s == n) seen = true;
    if (!seen) g_sounds.push_back(n);
    if (g_take <= 5 || g_dying) slog("G17.1 sound t=%.3f step=%s '%s'%s loop=%d delay=%.2f", g_t, g_step < (int)g_s.steps.size() ? kAct[g_s.steps[g_step].act] : "end", n.c_str(),
                          g_dying ? " (inside die)" : "", loop, delay);
}
static SYSV void* h_play(const void* n, float x, float y, float z, bool l, float a, float b) { note_sound(n, x, z, l, 0); return o_play(n, x, y, z, l, a, b); }
static SYSV void* h_playd(float d, const void* n, float x, float y, float z, bool l, float a, float b) { note_sound(n, x, z, l, d); return o_playd(d, n, x, y, z, l, a, b); }

// the game's "synchronised" random numbers: a fixed seed inside our own calls, the battle's sequence untouched outside
struct Seed {
    int s, n; uint8_t c[24];
    Seed() { s = *p_seed; n = *p_ncalls; memcpy(c, p_csrand, 24); f_srand(1896); }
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
    std::map<uint64_t, int> k;
    for (uint8_t* e = (uint8_t*)*p_fx; e; e = at<uint8_t*>(e, 0x770)) { ++fx; ++k[(uint64_t)(*(uint8_t**)e - GB)]; }
    std::string d; if (g_take <= 2) for (auto& q : k) { char b[40]; snprintf(b, sizeof b, " %llx:%d", (unsigned long long)q.first, q.second); d += b; }
    slog("G17.1 objects %s take %d: models %d other %d sprites %d display %d all %lld effects %d projectiles %d squad entries %lld private %.1f MB (%+.1f)%s", what, g_take, o[1], o[0], o[2], o[3],
         (long long)at<int64_t>(p_all, 0x10), fx, count_list(p_proj + 0x128), g_squad ? (long long)at<int64_t>(g_squad, 0x8c8) : -1, m.PrivateUsage / 1048576.0,
         ((double)m.PrivateUsage - (double)g_mem0) / 1048576.0, d.c_str());
}
static bool passing_effect(uint8_t* e) {   // blood, smoke, sparks, explosions, muzzle flashes; never weather, fire or the sun
    const uint64_t v = (uint64_t)(*(uint8_t**)e - GB);
    static const uint64_t k[][2] = {{0x157d318, 0x157f5b0}, {0x1583068, 0x158dc70}, {0x158e860, 0x1590ab8}, {0x1593bb0, 0x1594758}, {0x1598110, 0x1598cb8}, {0x159a390, 0x159af48}, {0x162eb10, 0x162f678}};
    for (auto& r : k) if (v >= r[0] && v < r[1]) return true;
    return false;
}
static void clear_field() {
    int np = 0, nf = 0, ns = 0; std::string left, after; std::vector<void*> pr;
    for (uint8_t* n = at<uint8_t*>(p_proj + 0x128, 8); n && n != p_proj + 0x128; n = at<uint8_t*>(n, 8)) if (void* o = at<void*>(n, 0x10)) pr.push_back(o);
    for (void* o : pr) if (in_list(p_proj + 0x128, o)) { vf<F_vb>(o, 0x10)(o, true); ++np; }
    if (!g_s.keep_fx) for (uint8_t* e = (uint8_t*)*p_fx; e; e = at<uint8_t*>(e, 0x770)) if (passing_effect(e)) { f_clearp(e); ++nf; }
    for (auto& s : g_sounds) {
        const Str n = mk(s); if (!f_isplaying(&n, false)) continue;
        left += " " + s; f_stop(&n); ++ns; if (f_isplaying(&n, false)) after += " " + s;
    }
    if (g_take <= 5 || !left.empty()) slog("G17.1 cleared: projectiles %d, effects %d, sounds still playing at the restart %d:%s%s%s", np, nf, ns, left.empty() ? " none" : left.c_str(),
                                           after.empty() ? "" : " | NOT STOPPED:", after.c_str());
    g_sounds.clear();
}
static void end_scene(const char* why, bool touch) {
    if (!g_on) return;
    g_on = g_run = false; *p_lim = g_limits[0]; *p_sud = g_limits[1];
    if (touch) {
        if (g_s.armour == 1 && actor_exists() && !dead(g_actor)) vf<F_inv>(g_actor, 0xd58)(g_actor, false, 0.f, false);
        if (g_s.hero) if (void* hero = at<void*>(g_env, 0x8d0)) vf<F_inv>(hero, 0xd58)(hero, false, 0.f, false);
    }
    slog("G17.1 SCENE OFF (%s) after %d takes: the soldier goes back to its squad", why, g_take); g_actor = g_squad = nullptr; title("");
    std::string d; for (auto& q : g_names) { d += " [" + q.first + " x" + std::to_string(q.second) + "]"; if (d.size() > 900) { slog("G17.1 all sounds of the battle:%s", d.c_str()); d.clear(); } }
    if (!d.empty()) slog("G17.1 all sounds of the battle:%s", d.c_str());
    g_names.clear();
}
static bool restart(const char* why) {
    const double t0 = now_s();
    if (!in_list(p_squads, g_squad)) { end_scene("the squad of the actor no longer exists", false); return false; }
    clear_field();
    if (actor_exists()) { void* m = g_actor; g_actor = nullptr; vf<F_vb>(m, 0x10)(m, true); }
    g_actor = nullptr; squad_prune(g_squad); at<int>(g_squad, 0x6d0) = g_regiment;
    { Seed s; vf<F_vb>(g_squad, 0x958)(g_squad, false); }                    // Squad::addUnit, as the game does for a respawn
    g_actor = at<void*>(at<uint8_t*>((uint8_t*)g_squad + 0x8b8, 0), 0x10);   // the new one is the last entry
    if (!g_actor) { end_scene("the game did not create the soldier", true); return false; }
    g_id = at<int>(g_actor, 0x9ac);
    f_moveto(g_actor, g_start.x, g_start.y, g_start.z); vf<F_along>(g_actor, 0x280)(g_actor, g_dir);
    if (g_dir.x * facing(g_actor).x + g_dir.z * facing(g_actor).z < 0) vf<F_along>(g_actor, 0x280)(g_actor, V3{-g_dir.x, 0, -g_dir.z});
    vf<F_vp>(g_actor, 0xef8)(g_actor, nullptr); vf<F_vb>(g_actor, 0xe88)(g_actor, false); vf<F_vb>(g_actor, 0x1598)(g_actor, false);   // no target, no shot under way, rifle down
    if (g_s.armour == 1) vf<F_inv>(g_actor, 0xd58)(g_actor, true, 0.f, false);
    g_reset_ms = (now_s() - t0) * 1000; g_resets.push_back(g_reset_ms); ++g_take; g_step = 0; g_begun = false; g_t = g_t_step = 0; g_pause = 0; g_run = true;
    g_frames = g_nproj = g_ndmg = g_nblood = 0; g_dmgsum = 0; g_tr.clear(); g_ev.clear(); g_r0 = now_s();
    const V3 p = pos(g_actor), d = facing(g_actor);
    slog("G17.1 take %d (%s): new soldier %p id %d at (%.2f, %.2f) facing (%.3f, %.3f), restart took %.2f ms", g_take, why, g_actor, g_id, p.x, p.z, d.x, d.z, g_reset_ms);
    title("SCENE PLAYING, TAKE " + std::to_string(g_take)); return true;
}
static void add_load(int n) {   // artificial load: more soldiers with AI in the squads that exist
    std::vector<void*> sq;
    for (uint8_t* q = at<uint8_t*>(p_squads, 8); q != p_squads; q = at<uint8_t*>(q, 8)) { void* s = at<void*>(q, 0x10); if (s && s != g_squad && at<int>(s, 0x6d8) > 1) sq.push_back(s); }
    if (sq.empty()) { slog("G17.1 load: no squad with more than one soldier"); return; }
    for (int i = 0; i < n; ++i) { void* s = sq[i % sq.size()]; vf<F_vb>(s, 0x958)(s, true); }
    slog("G17.1 load: %d soldiers added to %d squads", n, (int)sq.size());
}
static void begin(void* env) {
    std::string err;
    if (!load_script(&err)) { slog("G17.1 ERROR in %s: %s", g171_script_path().c_str(), err.c_str()); title("SCENE ERROR: " + err); return; }
    if (*p_finished) { slog("G17.1 refused: the battle has ended"); return; }
    void *sel = nullptr, *sq = nullptr; int n = 0;
    for (uint8_t* q = at<uint8_t*>(p_squads, 8); q != p_squads && !sel; q = at<uint8_t*>(q, 8)) {
        void* s = at<void*>(q, 0x10); if (!s || at<int>(s, 0x6cc) != g_s.team || type_of(s) != g_s.type) continue;
        uint8_t* h = (uint8_t*)s + 0x8b8;
        for (uint8_t* e = at<uint8_t*>(h, 8); e != h && !sel; e = at<uint8_t*>(e, 8)) {
            void* m = at<void*>(e, 0x10); if (m && !dead(m) && type_of(m) == g_s.type && ++n == g_s.nth) { sel = m; sq = s; }
        }
    }
    if (!sel) { slog("G17.1 refused: soldier %d of type %d of side %d is not in the field (%d found)", g_s.nth, g_s.type, g_s.team, n); title("SCENE: ACTOR NOT FOUND"); return; }
    g_env = env; g_squad = sq; g_actor = sel; g_id = at<int>(sel, 0x9ac); g_start = pos(sel); g_dir = facing(sel); g_regiment = at<int>(sq, 0x6d0);
    g_limits[0] = *p_lim; g_limits[1] = *p_sud; *p_lim = *p_sud = 0;
    g_take = 0; g_mem0 = 0; g_resets.clear(); g_ref.clear(); g_evref.clear(); g_dev_worst = 0; g_sounds.clear(); g_on = true;
    if (g_s.hero) if (void* hero = at<void*>(env, 0x8d0)) vf<F_inv>(hero, 0xd58)(hero, true, 0.f, false);
    slog("G17.1 SCENE ON: actor %p id %d, soldier %d of type %d side %d, squad %p with %lld entries; start (%.2f, %.2f) facing (%.3f, %.3f); protection %s; time limits %.0f+%.0f s off; %d steps, %d takes",
         sel, g_id, g_s.nth, g_s.type, g_s.team, sq, (long long)at<int64_t>(sq, 0x8c8), g_start.x, g_start.z, g_dir.x, g_dir.z,
         g_s.armour == 1 ? "invincible" : g_s.armour == 2 ? "health refilled" : "none", g_limits[0], g_limits[1], (int)g_s.steps.size(), g_s.reps);
    if (g_s.load > 0) add_load(g_s.load);
    if (restart("F6")) stats("start");
}
static void finish_take() {
    g_run = false; const double real = now_s() - g_r0 - g_pause; float dev = 0; int bad = 0;
    if (g_take == 1) { g_ref = g_tr; g_evref = g_ev; }
    for (size_t i = 0; i < g_tr.size() && i < g_ref.size(); ++i) dev = fmaxf(dev, dist(g_tr[i], g_ref[i]));
    for (size_t i = 0; i < g_ev.size() || i < g_evref.size(); ++i) if (i >= g_ev.size() || i >= g_evref.size() || g_ev[i] != g_evref[i]) ++bad;
    g_dev_worst = fmaxf(g_dev_worst, dev);
    slog("G17.1 TAKE %d END: scene %.3f s, real %.3f s (x%.3f), %d updates; versus take 1: path %.3f units, samples %d/%d, events different %d; hits %d damage calls %d (%.0f) blood %d; restart %.2f ms",
         g_take, g_t, real, real / (g_t > 0 ? g_t : 1), g_frames, dev, (int)g_tr.size(), (int)g_ref.size(), bad, g_nproj, g_ndmg, g_dmgsum, g_nblood, g_reset_ms);
    stats("end"); title("SCENE ENDED: BACKSPACE RESTARTS, F6 LEAVES"); g_ended = now_s();
    if (g_take == g_s.reps && g_s.reps > 1) {
        double s = 0, mx = 0; for (double r : g_resets) { s += r; if (r > mx) mx = r; }
        slog("G17.1 ALL %d TAKES DONE: restart mean %.2f ms, worst %.2f ms; worst path difference %.3f units", g_s.reps, s / g_resets.size(), mx, g_dev_worst);
    }
}
static void do_die(const Step& s, V3 p) {
    const Str n = mk(s.s);
    if (!s.s.empty() && vf<F_has>(g_actor, 0x9d8)(g_actor, &n) && !(at<uint8_t>(g_actor, 0xd20) & 1) && s.s.size() <= 22) at<Str>(g_actor, 0xd20) = n;
    else if (!s.s.empty()) slog("G17.1 animation '%s' not used", s.s.c_str());
    const V3 d = facing(g_actor); void* by = at<void*>(g_actor, 0xf90); at<void*>(g_actor, 0xf90) = nullptr;   // no killer; pushed back from the front
    at<V3>(g_actor, 0xaa8) = {p.x + d.x * 50, p.y, p.z + d.z * 50}; invinc(g_actor) = 0;
    Seed sd; g_dying = true; vf<F_v>(g_actor, 0xad0)(g_actor); g_dying = false; at<void*>(g_actor, 0xf90) = by;
}
static void run_step() {
    const Step& s = g_s.steps[g_step]; void* mv = move_of(g_actor); const V3 p = pos(g_actor); const double el = g_t - g_t_step; bool done = false;
    if (!g_begun) {
        g_begun = true; event("begins %s %g %g %s at (%.2f, %.2f)", kAct[s.act], s.a, s.b, s.s.c_str(), p.x, p.z);
        if (dead(g_actor)) {}
        else if (s.act == S_WALK || s.act == S_RUN) {                        // forward, right: from the start point and the start direction
            g_goal = {g_start.x + g_dir.x * s.a - g_dir.z * s.b, 0, g_start.z + g_dir.z * s.a + g_dir.x * s.b};
            vf<F_vb>(g_actor, 0x1568)(g_actor, s.act == S_RUN); vf<F_move>(mv, 0x440)(mv, g_goal, 0.f, true);
        } else if (s.act == S_FOE) {
            float best = 1e9f; V3 e{};
            for (uint8_t* n = at<uint8_t*>(p_models + 0x128, 8); n != p_models + 0x128; n = at<uint8_t*>(n, 8)) {
                void* m = at<void*>(n, 0x10); if (!m || !at<void*>(m, 0x13e8) || dead(m) || at<int>(m, 0x9c0) != 3 - g_s.team || m == at<void*>(g_env, 0x8d0)) continue;
                const float d = dist(pos(m), p); if (d < best) { best = d; e = pos(m); }
            }
            if (best > s.a && best < 1e8f) { const float k = 1 - s.a / best; g_goal = {p.x + (e.x - p.x) * k, 0, p.z + (e.z - p.z) * k}; } else g_goal = p;
            vf<F_vb>(g_actor, 0x1568)(g_actor, true); vf<F_move>(mv, 0x440)(mv, g_goal, 0.f, true);
        } else if (s.act == S_LOOK) {
            const float a = s.a * 0.01745329f, c = cosf(a), q = sinf(a); g_goal = {g_dir.x * c - g_dir.z * q, 0, g_dir.z * c + g_dir.x * q};
        } else if (s.act == S_DIE) do_die(s, p);
    }
    if (s.act == S_DIE) done = true;
    else if (s.act == S_WAIT) done = el >= s.a - 1e-4;
    else if (dead(g_actor)) { event("actor died before '%s' finished", kAct[s.act]); g_step = (int)g_s.steps.size(); finish_take(); return; }
    else if (s.act == S_LOOK) {
        vf<F_rot>(mv, 0x3e8)(mv, V3{p.x + g_goal.x * 300, p.y, p.z + g_goal.z * 300}, 1.f, false);
        const V3 f = facing(g_actor); const float c = f.x * g_goal.x + f.z * g_goal.z;
        if (c > 0.9995f || el > 4) { event("%s, facing (%.3f, %.3f), %.3f s", c > 0.9995f ? "turned" : "TURN TIME OUT", f.x, f.z, el); done = true; }
    } else {
        const float d = dist(p, g_goal); const bool still = el > 0.5 && !vf<F_b>(mv, 0x3f8)(mv) && !vf<F_b>(g_actor, 0x10c0)(g_actor);
        if (d < 8 || still) { event("%s (%.2f, %.2f), %.1f from the point, %.3f s", d < 8 ? "arrived" : "STOPPED SHORT", p.x, p.z, d, el); done = true; }
        else if (el > 40) { event("TIME OUT %.1f from the point", d); done = true; }
        if (done) vf<F_vb>(mv, 0x400)(mv, false);
    }
    if (!done) return;
    ++g_step; g_t_step = g_t; g_begun = false;
    if (g_step >= (int)g_s.steps.size()) { const V3 q = pos(g_actor); event("end at (%.2f, %.2f)", q.x, q.z); finish_take(); }
}
static void mates() {   // once a second: is the rest of the actor's squad alive, moving, shooting?
    static int n = 0; if (++n % 60 || g_take > 3) return;
    int c = 0, mv = 0, tg = 0, sh = 0; uint8_t* h = (uint8_t*)g_squad + 0x8b8; V3 s{};
    for (uint8_t* e = at<uint8_t*>(h, 8); e != h; e = at<uint8_t*>(e, 8)) {
        void* m = at<void*>(e, 0x10); if (!m || m == g_actor || dead(m)) continue;
        ++c; s.x += pos(m).x; s.z += pos(m).z; mv += vf<F_b>(m, 0x10c0)(m); tg += target_of(m) != nullptr; sh += vf<F_b>(m, 0x10d0)(m);
    }
    const V3 a = pos(g_actor); slog("G17.1 squad: mates %d moving %d with target %d attacking %d centre (%.0f, %.0f) | actor (%.0f, %.0f) target %p moving %d attacking %d aim %d cover %d crouch %d can move %d path %d", c, mv, tg, sh, c ? s.x / c : 0, c ? s.z / c : 0, a.x, a.z, target_of(g_actor), vf<F_b>(g_actor, 0x10c0)(g_actor), vf<F_b>(g_actor, 0x10d0)(g_actor), at<int>(g_actor, 0x1370), at<int>(g_actor, 0x1374), at<int>(g_actor, 0x1368), vf<F_b>(g_actor, 0x1230)(g_actor), vf<F_b>(move_of(g_actor), 0x3f8)(move_of(g_actor)));
}
void g171_tick(void* env, bool alive) {   // after Environment::update, on the game thread
    if (!g_ok) return;
    const int k = g_key.exchange(0);
    if (g_on && (!alive || env != g_env || *p_finished)) end_scene(*p_finished ? "battle finished" : "left the battle", false);
    if (!alive) return;
    if (k == 1) { if (g_on) end_scene("F6", true); else begin(env); return; }
    if (k == 2) { if (g_on) restart("BACKSPACE"); else slog("G17.1 BACKSPACE ignored: no scene"); return; }
    if (!g_on) return;
    static double last = 0; const double n = now_s(), step = n - last; last = n;
    if (*p_paused) { if (g_run) g_pause += step; return; }
    if (!g_run) { if (g_take < g_s.reps && n - g_ended > g_s.gap) restart("repeat"); return; }
    if (!actor_exists()) { event("the game removed the soldier"); g_actor = nullptr; finish_take(); return; }
    g_t += *p_ft * *p_spd; ++g_frames;
    void* mv = move_of(g_actor); at<void*>(mv, 0x240) = *p_nav; at<void*>(mv, 0x248) = nullptr; at<uint8_t>(mv, 0x19a) = 0;   // what the squad writes for its soldiers
    if (!dead(g_actor)) {
        if (target_of(g_actor)) vf<F_vp>(g_actor, 0xef8)(g_actor, nullptr);
        if (g_s.armour == 2) hp(g_actor) = hpmax(g_actor) = 1e6f;
    }
    if (g_frames % 6 == 0) g_tr.push_back(pos(g_actor));
    mates(); run_step();
}
// camera point by code (question e): straight line beside the actor's start, 60 units/s, always looking the same way
bool g171_camera(float p[3], float r[3]) {
    if (!g_on || !g_s.cam) return false;
    const float s = (float)g_t * 60.f; const V3 q{-g_dir.z, 0, g_dir.x};
    p[0] = g_start.x + q.x * 220 + g_dir.x * s; p[1] = g_start.y + 70; p[2] = g_start.z + q.z * 220 + g_dir.z * s;
    r[0] = 8; r[1] = atan2f(-q.x, q.z) * 57.29578f; if (r[1] < 0) r[1] += 360;
    r[2] = 0; return true;
}
// question f, check only: does the game's own test tell which soldier is under a point of the screen, and which point of the ground?
static void pick_check() {
    void *l3d = at<void*>(GB, 0x18290b8), *cam = l3d ? at<void*>(l3d, 0x5b8) : nullptr, *ground = g_env ? at<void*>(g_env, 0x8b0) : nullptr; if (!cam || !f_w2s || !actor_exists()) return;
    const V3 p = pos(g_actor), s = f_w2s(cam, p.x, p.y + 28, p.z, false); V3 q{}, g{}; std::string hit; int n = 0; double t = now_s();
    for (uint8_t* e = at<uint8_t*>(p_models + 0x128, 8); e != p_models + 0x128; e = at<uint8_t*>(e, 8)) {
        void* m = at<void*>(e, 0x10); if (!m || type_of(m) != g_s.type) continue;
        ++n; V3 o{}; const float d = vf<F_hit>(m, 0x698)(m, s.x, s.y, &o, nullptr, false, false); if (d >= 0) { char b[60]; snprintf(b, sizeof b, " %d%s at %.0f", at<int>(m, 0x9ac), m == g_actor ? "=ACTOR" : "", d); hit += b; }
    }
    t = (now_s() - t) * 1000; const float away = vf<F_hit>(g_actor, 0x698)(g_actor, s.x + 80, s.y, &q, nullptr, false, false);
    const V3 foot = f_w2s(cam, p.x, p.y, p.z, false); const float gd = ground ? vf<F_hit>(ground, 0x698)(ground, foot.x, foot.y, &g, nullptr, false, false) : -9;
    slog("G17.1 pick check: actor %d on screen at (%.1f, %.1f); %d soldiers tested in %.2f ms, under that point:%s; 80 units aside: %.1f; ground at the feet: distance %.1f point (%.1f, %.1f), actor (%.1f, %.1f)", g_id, s.x, s.y, n, t,
         hit.empty() ? " nobody" : hit.c_str(), away, gd, g.x, g.z, p.x, p.z);
}
void g171_camera_seen(const float w[3], const float wr[3], const float g[3], const float gr[3]) {   // written before the drawing, read after it
    static int n = 0; static float dp = 0, dr = 0, lo = 1e9f, hi = 0, prev[3]; static double t = -1;
    if (!g_run) { t = -1; return; }
    for (int i = 0; i < 3; ++i) { dp = fmaxf(dp, fabsf(w[i] - g[i])); dr = fmaxf(dr, fabsf(wr[i] - gr[i])); }
    if (t >= 0 && g_t > t) { const float d = hypotf(w[0] - prev[0], w[2] - prev[2]); lo = fminf(lo, d); hi = fmaxf(hi, d); }
    memcpy(prev, w, 12); t = g_t;
    if (++n % 120 == 0) { pick_check(); slog("G17.1 camera by code, 120 drawn frames: game changed position %.5f rotation %.5f; step per frame %.4f to %.4f units", dp, dr, lo, hi); dp = dr = hi = 0; lo = 1e9f; }
}

static bool swap_slot(uint64_t slot, uint64_t expect, void* repl, void** orig, const char* what) {
    void** s = (void**)(GB + slot);
    if (*s != GB + expect) { slog("G17.1: slot 0x%llx of %s is not the expected one", (unsigned long long)slot, what); return false; }
    *orig = *s; DWORD old; if (!VirtualProtect(s, 8, PAGE_READWRITE, &old)) return false;
    *s = repl; VirtualProtect(s, 8, old, &old); return true;
}
#define STR_T "NSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE"
void g171_install(uint8_t* base, uint64_t (*find)(const char*)) {
    GB = base; bool ok = true;
    struct { const char* n; uint64_t at; void** p; } k[] = {
        {"_ZN13DisplayObject16getForwardVectorEv", 0, (void**)&f_fwd}, {"_ZN8Object3D6moveToEfff", 0, (void**)&f_moveto}, {"_ZN11MathUtility14setSRandomSeedEi", 0xc272e0, (void**)&f_srand},
        {"_ZN12SoundManager9isPlayingERK" STR_T "b", 0xc3dce0, (void**)&f_isplaying}, {"_ZN12SoundManager4stopERK" STR_T, 0xc3d260, (void**)&f_stop},
        {"_ZN6Camera13worldToScreenEfffb", 0xaf6610, (void**)&f_w2s}, {"_ZdlPv", 0, (void**)&f_del}, {"_ZN14ParticleSystem14clearParticlesEv", 0xd11880, (void**)&f_clearp}, {"_ZN5Squad12activeSquadsE", 0x18322d0, (void**)&p_squads},
        {"_ZN11GameObjects10gameModelsE", 0x1833478, (void**)&p_models}, {"_ZN14GameProjectile11projectilesE", 0x1832e18, (void**)&p_proj}, {"_ZN13DisplayObject17allDisplayObjectsE", 0x1821c50, (void**)&p_all},
        {"_ZN11GameObjects11gameObjectsE", 0x1833270, (void**)&p_objs[0]}, {"_ZN11GameObjects10gameModelsE", 0x1833478, (void**)&p_objs[1]}, {"_ZN11GameObjects11gameSpritesE", 0x1833680, (void**)&p_objs[2]},
        {"_ZN11GameObjects18gameDisplayObjectsE", 0x1833888, (void**)&p_objs[3]}, {"_ZN6Effect11_globalListE", 0x1822018, (void**)&p_fx}, {"_ZN9GameLevel7navMeshE", 0x1833c50, (void**)&p_nav},
        {"_ZN6Global9frameTimeE", 0x16f83dc, (void**)&p_ft}, {"_ZN11GameObjects15globalGameSpeedE", 0x16f9fdc, (void**)&p_spd}, {"_ZN4Game15battleTimeLimitE", 0x183ca38, (void**)&p_lim},
        {"_ZN4Game26battleSuddenDeathTimeLimitE", 0x183ca3c, (void**)&p_sud}, {"_ZN11GameObjects6pausedE", 0x1833a90, (void**)&p_paused}, {"_ZN11Environment14battleFinishedE", 0x18326b1, (void**)&p_finished},
        {"_ZN11MathUtility6csRandE", 0x18180e0, (void**)&p_csrand}, {"_ZN11MathUtility11sRandomSeedE", 0x16f8570, (void**)&p_seed}, {"_ZN11MathUtility13numSRandCallsE", 0x18180bc, (void**)&p_ncalls}};
    for (auto& e : k) { *e.p = (void*)find(e.n); if (!*e.p || (e.at && (uint64_t)((uint8_t*)*e.p - GB) != e.at)) { ok = false; slog("G17.1: %s is not at the expected address (image+0x%llx)", e.n, *e.p ? (unsigned long long)((uint8_t*)*e.p - GB) : 0ULL); } }
    ok = ok && swap_slot(0x16ee350, 0xf07b50, (void*)h_squad, (void**)&o_squad, "Squad::gameUpdate")
        && swap_slot(0x16f1358, 0x12010d0, (void*)h_model, (void**)&o_model, "CWModel::gameUpdate")
        && swap_slot(0x16a68c0, 0x120a1b0, (void*)h_can, (void**)&o_can, "CWModel::canAttack")
        && swap_slot(0x16a68c8, 0x120aca0, (void*)h_use, (void**)&o_use, "CWModel::tryToUseWeapon")
        && swap_slot(0x15bc490, 0xf07830, (void*)h_reinf, (void**)&o_reinf, "Squad::updateReinforce")
        && swap_slot(0x15c1698, 0xf60ab0, (void*)h_annih, (void**)&o_annih, "Environment::getAnnihilatedTeam")
        && swap_slot(0x16a6c08, 0x12007f0, (void*)h_ai, (void**)&o_ai, "CWModel::updateAI")
        && swap_slot(0x16a6508, 0x1211ae0, (void*)h_dmg, (void**)&o_dmg, "CWModel::takeDamage")
        && swap_slot(0x16a6da8, 0x1214ae0, (void*)h_blood, (void**)&o_blood, "CWModel::showBlood")
        && swap_slot(0x16a6d28, 0x120f2c0, (void*)h_proj, (void**)&o_proj, "CWModel::hitByProjectile")
        && swap_slot(0x16e9cc8, 0xc3ad30, (void*)h_play, (void**)&o_play, "SoundManager::play")
        && swap_slot(0x16e9cd8, 0xc3a400, (void*)h_playd, (void**)&o_playd, "SoundManager::playDelayed");
    g_ok = ok; slog("G17.1 machinima probe %s; script %s", ok ? "ready (F6 starts/stops, BACKSPACE restarts, battle only)" : "NOT installed", g171_script_path().c_str());
}
#endif
