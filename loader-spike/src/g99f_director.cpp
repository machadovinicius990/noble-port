// G9.9f: Director Mode Part 1 (free camera + pause + HUD hide + FOV + native slow-motion), battle only.
// Built only into build/g99f.exe (-DG99F on top of -DG99D). Memory only; never modifies data.fm or existing controls.
#include <windows.h>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
bool platform_pc_mode();
bool platform_in_battle();
#ifdef G96D3B
bool g96d_panel_open();
#endif
#ifdef G99B
bool g99b_options_open();
#endif
#ifdef G99G
void g99g_vclock_set_frozen(bool frozen);
void g99g_vclock_step_ns(int64_t delta_ns);
#endif
#ifdef G99J
std::string platform_dir_hud_help();
#endif
#ifdef G111
bool g111_hud_hidden();
#endif

static uint8_t* GB = nullptr;
static bool rd(const void* p, void* out, size_t n) {
    SIZE_T got = 0;
    return p && ReadProcessMemory(GetCurrentProcess(), p, out, n, &got) && got == n;
}
static bool valid_obj(void* o) {
    void* vt = nullptr;
    if (!o || !rd(o, &vt, 8)) return false;
    const uint64_t v = (uint64_t)vt, b = (uint64_t)GB;
    return v > b + 0x1500000 && v < b + 0x1800000;
}
static bool swap_at(uint64_t at_off, uint64_t expect_off, void* repl, void** orig, const char* what) {
    void** at = (void**)(GB + at_off);
    void* expect = GB + expect_off;
    if (*at != expect) {
        slog("G9.9f %s NOT installed: image+0x%llx holds %p, expected %p", what, (unsigned long long)at_off, *at, expect);
        return false;
    }
    DWORD old;
    if (!VirtualProtect(at, 8, PAGE_READWRITE, &old)) return false;
    *at = repl;
    VirtualProtect(at, 8, old, &old);
    if (orig) *orig = expect;
    return true;
}

typedef void (SYSV* PFN_void)(void*);
typedef void (SYSV* PFN_void0)();
typedef void (SYSV* PFN_onpause)(void*, int);
typedef void (SYSV* PFN_setspeed)(void*, float, float, float);
typedef void (SYSV* PFN_setvis)(void*, int);
typedef float (SYSV* PFN_skel_adv)(void*, float);

static PFN_void f_cam_rotmat = nullptr;
static PFN_void f_cam_xfmat = nullptr;
static PFN_void f_cam_fov = nullptr;
static PFN_onpause f_env_onpause = nullptr;
static PFN_setspeed f_env_setspeed = nullptr;
static PFN_void f_env_applyspeed = nullptr;
static PFN_void f_env_resetspeed = nullptr;
static PFN_void0 f_gpw_pause = nullptr;
static PFN_void0 f_gpw_unpause = nullptr;
static PFN_setvis f_setvis = nullptr;
static PFN_void o_l3d_render = nullptr;
static PFN_void o_l2d_render = nullptr;
static PFN_void o_app_update = nullptr;
static PFN_skel_adv o_skel_advance = nullptr;

#ifdef G99G
typedef void* (SYSV* PFN_new99f)(size_t);
typedef void (SYSV* PFN_sprite0_99f)(void*);
typedef void (SYSV* PFN_fillctor_99f)(void*, float, float, int, float, float, float);
typedef void (SYSV* PFN_tfctor_99f)(void*, const void*, int, int, int);
typedef void (SYSV* PFN_settext_99f)(void*, const void*);
typedef void (SYSV* PFN_moveto_99f)(void*, float, float, float);
typedef void (SYSV* PFN_scale_99f)(void*, float, float, float);
typedef void (SYSV* PFN_colorrec_99f)(void*, int);
static PFN_new99f f_new99f = nullptr;
static PFN_sprite0_99f f_sprite0_99f = nullptr;
static PFN_fillctor_99f f_fillctor_99f = nullptr;
static PFN_tfctor_99f f_tfctor_99f = nullptr;
static PFN_settext_99f f_settext_99f = nullptr;
static PFN_moveto_99f f_moveto_99f = nullptr;
static PFN_scale_99f f_scale_99f = nullptr;
static PFN_colorrec_99f f_colorrec_99f = nullptr;

struct NdkStr99f { uint8_t b[24]; };
static NdkStr99f mk_ndk_str(const std::string& s) {
    NdkStr99f r{};
    if (s.size() <= 22) { r.b[0] = (uint8_t)(s.size() * 2); memcpy(r.b + 1, s.data(), s.size()); return r; }
    uint64_t cap = ((s.size() + 16) & ~15ULL) | 1ULL;
    uint64_t sz = s.size();
    const char* ptr = s.c_str();
    memcpy(r.b + 0, &cap, 8); memcpy(r.b + 8, &sz, 8); memcpy(r.b + 16, &ptr, 8);
    return r;
}

static bool g_dir_hud_shown = false;
static void* g_dir_hud_root = nullptr;
static void* g_dir_hud_l1 = nullptr;
static void* g_dir_hud_l2 = nullptr;
#ifdef G99K
static void* g_dir_hud_team_bar = nullptr;
static void* g_dir_hud_team_txt = nullptr;
static void* g_dir_hud_sub = nullptr;
using PFN_get_data = void* (SYSV *)(int, int);
static PFN_get_data f_game_getdata = nullptr;
#endif
static void* g_dir_hud_parent = nullptr;
#endif

static uint8_t* p_paused = nullptr;
static int* p_inv_x = nullptr;
static int* p_inv_y = nullptr;

struct CamState {
    float pos[3] = {0, 0, 0};
    float rot[3] = {0, 0, 0};
    float fov = 1.f;
    uint8_t rot_b[3] = {0, 0, 0};
    uint8_t pos_b[3] = {0, 0, 0};
};

// Director Mode actions (match platform.cpp enum)
enum DirAct {
    DA_TOGGLE = 0, DA_PAUSE, DA_SLOWMO, DA_UP, DA_DOWN, DA_SPEED, DA_FOV_IN, DA_FOV_OUT, DA_HUD,
    DA_FWD, DA_BACK, DA_LEFT, DA_RIGHT, DA_EXIT_ESC,
#ifdef G99K
    DA_TGT_NEXT, DA_TGT_PREV, DA_CAM_MODE, DA_AUTOORB, DA_RELEASE,
#endif
    DA_COUNT
};

static std::atomic<bool> g_active{false};
static std::atomic<int32_t> g_mdx{0}, g_mdy{0}, g_mwheel{0};
static std::mutex g_qmx;
struct DirEv { int act; bool down; };
static std::vector<DirEv> g_q;

// Game-thread state
static bool g_held[DA_COUNT] = {};
static bool g_dir_paused = true;
static bool g_we_paused = false;
static bool g_hud_hidden = true;
static int g_speed_idx = 0;         // 0=1.0, 1=0.5, 2=0.25, 3=0.1
static float g_slow_accum = 0.0f;   // fractional tick accumulator for synchronized slow-motion
static int g_camspeed_idx = 1;      // 0=SLOW(0.35), 1=NORMAL(1.0), 2=FAST(3.0)
static const float kSlowSteps[4] = {1.0f, 0.5f, 0.25f, 0.1f};
static const float kCamSpeeds[3] = {0.35f, 1.0f, 3.0f};
static const char* kCamSpeedNames[3] = {"SLOW", "NORMAL", "FAST"};
static CamState g_saved_cam{};
static CamState g_dir_cam{};
#ifdef G99K
enum DirCamMode { DCM_FREE = 0, DCM_ORBIT = 1, DCM_FOLLOW = 2 };
static const char* kCamModeNames[3] = {"FREE", "ORBIT", "FOLLOW"};
static const float kAutoOrbSpeeds[4] = {0.f, 12.f, 28.f, 55.f};   // deg/s
static const char* kAutoOrbNames[4] = {"OFF", "SLOW", "NORMAL", "FAST"};
static DirCamMode g_cam_mode = DCM_FREE;
static int g_auto_orb_idx = 0;
static void* g_target_ptr = nullptr;
static int g_target_idx = -1;
static int g_target_total = 0;
static char g_target_label[48] = "NONE";
static float g_orbit_yaw = 0.f;      // deg around target
static float g_orbit_pitch = 18.f;   // deg elevation above horizontal
static float g_orbit_dist = 140.f;   // world units
static const float kOrbitDistMin = 35.f, kOrbitDistMax = 1800.f;
static const float kMinHeightRel = 5.0f;   // min camera Y above target Y (ground safety)
static bool g_orbit_dot_logged = false;
static float g_smooth_fy = 0.f;
static bool g_smooth_fy_init = false;
// Frame time telemetry (FREE vs LOCKED)
static LARGE_INTEGER g_qpc_freq{};
static LARGE_INTEGER g_qpc_prev{};
static double g_ft_free_sum = 0.0, g_ft_lock_sum = 0.0;
static int g_ft_free_cnt = 0, g_ft_lock_cnt = 0;

struct DirTargetInfo {
    void* ptr;          // group key: hero ptr, Squad* (for squads), or model ptr (for solo/aircraft)
    float pos[3];       // live position or squad centroid
    int count;          // number of living models in this target (1 for solo, >1 for squad)
    int team;           // 0 = ally (blue), 1 = enemy (red), -1 = unknown
    bool is_hero;
    bool is_aircraft;
    char name[40];      // real unit name from UnitData+0x48 (e.g. INFANTRY, MILITIA, WRIGHT PLANE)
};

static bool read_ndk_str(const void* addr, char* out, size_t out_sz) {
    if (!addr || !out || out_sz < 2) return false;
    uint8_t b[24];
    if (!rd(addr, b, 24)) return false;
    if ((b[0] & 1) == 0) {
        size_t n = (size_t)(b[0] >> 1);
        if (n > 22) return false;
        if (n >= out_sz) n = out_sz - 1;
        memcpy(out, b + 1, n);
        out[n] = '\0';
        return n > 0;
    } else {
        uint64_t len = 0; const char* ptr = nullptr;
        memcpy(&len, b + 8, 8);
        memcpy(&ptr, b + 16, 8);
        if (!ptr || len == 0 || len > 128) return false;
        size_t n = (size_t)len;
        if (n >= out_sz) n = out_sz - 1;
        if (!rd(ptr, out, n)) return false;
        out[n] = '\0';
        return true;
    }
}

static bool is_hq_or_structure_name(const char* s) {
    if (!s || !*s) return false;
    char up[64]; size_t i = 0;
    for (; s[i] && i + 1 < sizeof up; ++i) up[i] = (char)toupper((unsigned char)s[i]);
    up[i] = '\0';
    static const char* kBan[] = {
        "HEADQUARTERS", "HQ", "FORT", "BUNKER", "TOWER", "WALL", "GATE",
        "BARRACKS", "DEPOT", "SUPPLY", "TURRET", "PILLBOX", "SANDBAG", "WIRE", "BASE"
    };
    for (const char* b : kBan) if (strstr(up, b)) return true;
    return false;
}

static void resolve_unit_name(void* obj, int32_t data_type, int32_t team, bool is_hero, bool is_air, char out[40]) {
    if (is_hero) { snprintf(out, 40, "HERO"); return; }
    if (f_game_getdata && data_type > 0) {
        void* ud = f_game_getdata(data_type, team >= 0 ? team : 0);
        if (ud && valid_obj(ud)) {
            char tmp[48] = {};
            if (read_ndk_str((uint8_t*)ud + 0x48, tmp, sizeof tmp) && tmp[0]) {
                size_t j = 0;
                for (size_t i = 0; tmp[i] && j + 1 < 40; ++i) {
                    unsigned char c = (unsigned char)tmp[i];
                    if (c >= 32 && c < 127) out[j++] = (char)toupper(c);
                }
                out[j] = '\0';
                if (j > 0) return;
            }
        }
    }
    snprintf(out, 40, "%s", is_air ? "AIRCRAFT" : "UNIT");
}

static int g_target_team = -1;      // 0=ally(blue), 1=enemy(red), -1=none/free

static bool check_combat_model(void* obj, void* hero, float hero_y, int hero_team,
                               float out_pos[3], void** out_squad, bool* out_aircraft,
                               int* out_rel_team, char out_name[40]) {
    if (!obj || !valid_obj(obj)) return false;
    void* vt = nullptr;
    if (!rd(obj, &vt, 8) || !vt) return false;
    // Filter strictly to CWModel (vtable 0x16a5a10..0x16adcd0) and CWSpecialCharacterModel (0x16974b8..0x1699238):
    // excludes chests/crates (Game3DInteractiveModel @ 0x1649460) and static props (Game3DModel @ 0x1641108).
    const uint64_t voff = (uint64_t)vt - (uint64_t)GB;
    const bool is_cw = (voff >= 0x16a5a10 && voff < 0x16adcd0) || (voff >= 0x16974b8 && voff < 0x1699238);
    if (!is_cw && obj != hero) return false;
    int32_t vis = 0;
    if (!rd((uint8_t*)obj + 0x570, &vis, 4) || vis <= 0) return false;
    int32_t data_type = 0;
    int64_t vb1 = 0;
    if (rd((uint8_t*)vt - 0x18, &vb1, 8) && vb1 > -0x4000 && vb1 < 0x4000) {
        int32_t active = 0;
        if (rd((uint8_t*)obj + vb1 + 0x1c, &active, 4) && active == 0) return false;
        rd((uint8_t*)obj + vb1 + 0x08, &data_type, 4);
    }
    int64_t vb2 = 0;
    if (rd((uint8_t*)vt - 0x28, &vb2, 8) && vb2 > -0x4000 && vb2 < 0x4000) {
        int32_t dead = 0;
        if (rd((uint8_t*)obj + vb2 + 0x24, &dead, 4) && dead != 0) return false;
    }
    float pos[3] = {0, 0, 0};
    if (!rd((uint8_t*)obj + 0x98, pos, 12)) return false;
    if (!isfinite(pos[0]) || !isfinite(pos[1]) || !isfinite(pos[2])) return false;
    if (fabsf(pos[0]) > 1e5f || fabsf(pos[1]) > 1e5f || fabsf(pos[2]) > 1e5f) return false;
    if (fabsf(pos[0]) < 0.01f && fabsf(pos[1]) < 0.01f && fabsf(pos[2]) < 0.01f) return false;
    int32_t raw_team = -1;
    rd((uint8_t*)obj + 0x9c0, &raw_team, 4);
    const bool is_air = (obj != hero && (pos[1] > hero_y + 70.f));
    char nm[40] = {};
    resolve_unit_name(obj, data_type, raw_team, obj == hero, is_air, nm);
    // Exclude HQ (QG) and static fort/base structures
#ifdef G158
    if (obj != hero && data_type != 1035 && is_hq_or_structure_name(nm)) return false;   // "FRIGATE" contains "GATE"
#else
    if (obj != hero && is_hq_or_structure_name(nm)) return false;
#endif
    void* sq = nullptr;
    rd((uint8_t*)obj + 0x13e8, &sq, 8);
    if (sq && !valid_obj(sq)) sq = nullptr;
    if (out_pos) { out_pos[0] = pos[0]; out_pos[1] = pos[1]; out_pos[2] = pos[2]; }
    if (out_squad) *out_squad = sq;
    if (out_aircraft) *out_aircraft = is_air;
    if (out_rel_team) *out_rel_team = (hero_team >= 0 && raw_team >= 0) ? ((raw_team == hero_team) ? 0 : 1) : (obj == hero ? 0 : -1);
    if (out_name) memcpy(out_name, nm, 40);
    return true;
}

static void enumerate_targets(void* env, std::vector<DirTargetInfo>& out) {
    out.clear();
    void* hero = nullptr;
    if (env && valid_obj(env)) rd((uint8_t*)env + 0x8d0, &hero, 8);
    float hero_y = 0.f;
    int hero_team = 0;
    if (hero && valid_obj(hero)) {
        float hp[3] = {0, 0, 0};
        if (rd((uint8_t*)hero + 0x98, hp, 12) && isfinite(hp[1])) hero_y = hp[1];
        int32_t ht = -1;
        if (rd((uint8_t*)hero + 0x9c0, &ht, 4) && ht >= 0) hero_team = ht;
    }
    // 1. Put Hero first if valid
    float hpos[3] = {0, 0, 0}; void* hsq = nullptr; bool hair = false; int hrel = 0; char hnm[40] = "HERO";
    if (hero && check_combat_model(hero, hero, hero_y, hero_team, hpos, &hsq, &hair, &hrel, hnm)) {
        DirTargetInfo ti{};
        ti.ptr = hero; ti.pos[0] = hpos[0]; ti.pos[1] = hpos[1]; ti.pos[2] = hpos[2];
        ti.count = 1; ti.team = 0; ti.is_hero = true; ti.is_aircraft = false;
        memcpy(ti.name, hnm, 40);
        out.push_back(ti);
    }

    // 2. Walk GameObjects::gameModels and group soldiers by Squad* (CWModel+0x13e8)
    void* dc = nullptr;
    if (!rd(GB + 0x16e3d48, &dc, 8) || !dc) return;
    void* end_node = (uint8_t*)dc + 0x128;
    void* cur = nullptr;
    if (!rd((uint8_t*)dc + 0x130, &cur, 8) || !cur || cur == end_node) return;

    struct SquadAcc { void* key; double sx, sy, sz; int cnt; int team; bool any_air; char name[40]; };
    std::vector<SquadAcc> groups;
    for (int i = 0; i < 256 && cur && cur != end_node; ++i) {
        void* obj = nullptr;
        if (rd((uint8_t*)cur + 0x10, &obj, 8) && obj && obj != hero) {
            float pos[3] = {0, 0, 0}; void* sq = nullptr; bool is_air = false; int rteam = -1; char nm[40] = {};
            if (check_combat_model(obj, hero, hero_y, hero_team, pos, &sq, &is_air, &rteam, nm)) {
                void* key = (sq && !is_air) ? sq : obj;
                int gi = -1;
                if (sq && !is_air) {
                    for (int g = 0; g < (int)groups.size(); ++g) if (groups[g].key == key) { gi = g; break; }
                }
                if (gi < 0) {
                    SquadAcc acc{key, pos[0], pos[1], pos[2], 1, rteam, is_air, {}};
                    memcpy(acc.name, nm, 40);
                    groups.push_back(acc);
                } else {
                    groups[gi].sx += pos[0]; groups[gi].sy += pos[1]; groups[gi].sz += pos[2];
                    groups[gi].cnt++;
                    if (is_air) groups[gi].any_air = true;
                }
            }
        }
        void* nxt = nullptr;
        if (!rd((uint8_t*)cur + 0x08, &nxt, 8)) break;
        cur = nxt;
    }
    for (const auto& g : groups) {
        float inv = 1.0f / (float)g.cnt;
        DirTargetInfo ti{};
        ti.ptr = g.key;
        ti.pos[0] = (float)(g.sx * inv); ti.pos[1] = (float)(g.sy * inv); ti.pos[2] = (float)(g.sz * inv);
        ti.count = g.cnt; ti.team = g.team; ti.is_hero = false; ti.is_aircraft = g.any_air;
        memcpy(ti.name, g.name, 40);
        out.push_back(ti);
    }
}

static void format_target_label(const DirTargetInfo& t, int idx, int total) {
    g_target_idx = idx;
    g_target_total = total;
    g_target_team = t.team;
    if (t.count > 1) snprintf(g_target_label, sizeof g_target_label, "%s (%d) [%d/%d]", t.name, t.count, idx + 1, total);
    else snprintf(g_target_label, sizeof g_target_label, "%s [%d/%d]", t.name, idx + 1, total);
}

static void init_orbit_from_current_cam(const DirTargetInfo& t) {
    float fy = t.pos[1] + (t.is_aircraft ? 0.f : 28.f);
    g_smooth_fy = fy;
    g_smooth_fy_init = true;
    float dx = g_dir_cam.pos[0] - t.pos[0];
    float dy = g_dir_cam.pos[1] - fy;
    float dz = g_dir_cam.pos[2] - t.pos[2];
    float d = sqrtf(dx * dx + dy * dy + dz * dz);
    if (d < kOrbitDistMin || d > 500.f) d = t.is_aircraft ? 220.f : (t.count > 1 ? 220.f : 140.f);
    g_orbit_dist = d;
    float hz = sqrtf(dx * dx + dz * dz);
    if (hz > 1.f) {
        g_orbit_yaw = atan2f(dx, dz) * 57.29578f;
        g_orbit_pitch = atan2f(dy, hz) * 57.29578f;
    } else {
        g_orbit_yaw = 0.f;
        g_orbit_pitch = 18.f;
    }
    if (g_orbit_pitch < -10.f) g_orbit_pitch = 15.f;
    if (g_orbit_pitch > 75.f) g_orbit_pitch = 75.f;
    g_orbit_dot_logged = false;
}

static void release_target(const char* why) {
    if (g_cam_mode == DCM_FREE && !g_target_ptr) return;
    slog("G9.9k target released (%s): was %s (%p) -> FREE at (%.1f,%.1f,%.1f)",
         why, g_target_label, g_target_ptr, g_dir_cam.pos[0], g_dir_cam.pos[1], g_dir_cam.pos[2]);
    g_cam_mode = DCM_FREE;
    g_target_ptr = nullptr;
    g_target_idx = -1;
    g_target_team = -1;
    snprintf(g_target_label, sizeof g_target_label, "NONE");
}

static void select_target_step(void* env, int step) {
    std::vector<DirTargetInfo> list;
    enumerate_targets(env, list);
    g_target_total = (int)list.size();
    if (list.empty()) {
        release_target("no valid targets");
        slog("G9.9k target select: 0 valid targets in GameObjects::gameModels");
        return;
    }
    int cur_i = -1;
    for (int i = 0; i < (int)list.size(); ++i) if (list[i].ptr == g_target_ptr) { cur_i = i; break; }
    int next_i = 0;
    if (cur_i < 0) next_i = (step >= 0) ? 0 : (int)list.size() - 1;
    else next_i = (cur_i + step + (int)list.size()) % (int)list.size();
    const DirTargetInfo& t = list[next_i];
    g_target_ptr = t.ptr;
    g_smooth_fy_init = false;
    format_target_label(t, next_i, (int)list.size());
    if (g_cam_mode == DCM_FREE) {
        g_cam_mode = DCM_ORBIT;
        init_orbit_from_current_cam(t);
    } else if (t.count > 1 && g_orbit_dist < 160.f) {
        g_orbit_dist = 200.f;
    }
    slog("G9.9k target locked: %s ptr=%p pos=(%.1f,%.1f,%.1f) mode=%s dist=%.1f",
         g_target_label, t.ptr, t.pos[0], t.pos[1], t.pos[2], kCamModeNames[g_cam_mode], g_orbit_dist);
}
#endif
static const float kBaseMoveSpeed = 240.0f;  // world units/sec at NORMAL (~8000-unit battlefields)
static const float kMouseDegPerPx = 0.14f;
static const float kFovMin = 0.35f, kFovMax = 4.00f;
static const float kPosSpanXZ = 6000.0f, kPosMinY = -100.0f, kPosMaxY = 3000.0f;

static uint8_t g_prev_paused = 0;
static void* g_dir_env = nullptr;
static ULONGLONG g_last_ms = 0;
static bool g_clamped_logged = false;

bool g99f_active() { return g_active.load(std::memory_order_acquire); }
#ifdef G173
bool g99f_dir_hud_shown() { return g_dir_hud_shown; }   // G17.3: the machinima buttons follow the Director HUD (H)
#endif

void g99f_add_mouse(int dx, int dy) {
    if (!g_active.load(std::memory_order_relaxed)) return;
    g_mdx.fetch_add(dx, std::memory_order_relaxed);
    g_mdy.fetch_add(dy, std::memory_order_relaxed);
}

void g99f_add_wheel(int delta) {
    if (!g_active.load(std::memory_order_relaxed)) return;
    g_mwheel.fetch_add(delta, std::memory_order_relaxed);
}

void g99f_event(int act, bool down) {
    std::lock_guard<std::mutex> lk(g_qmx);
    g_q.push_back({act, down});
}

static void read_cam(void* cam, CamState* s) {
    rd((uint8_t*)cam + 0x630, s->pos, 12);
    rd((uint8_t*)cam + 0x63c, s->rot, 12);
    rd((uint8_t*)cam + 0x648, &s->fov, 4);
    rd((uint8_t*)cam + 0x71c, s->rot_b, 3);
    rd((uint8_t*)cam + 0x738, s->pos_b, 3);
}

static void write_cam(void* cam, const CamState& s, bool clear_bounds) {
    memcpy((uint8_t*)cam + 0x630, s.pos, 12);
    memcpy((uint8_t*)cam + 0x63c, s.rot, 12);
    memcpy((uint8_t*)cam + 0x648, &s.fov, 4);
    if (clear_bounds) {
        uint8_t z[3] = {0, 0, 0};
        memcpy((uint8_t*)cam + 0x71c, z, 3);
        memcpy((uint8_t*)cam + 0x738, z, 3);
    } else {
        memcpy((uint8_t*)cam + 0x71c, s.rot_b, 3);
        memcpy((uint8_t*)cam + 0x738, s.pos_b, 3);
    }
    *((uint8_t*)cam + 0x793) = 1;   // force rotation matrix recompute
    if (f_cam_rotmat) f_cam_rotmat(cam);
    if (f_cam_xfmat) f_cam_xfmat(cam);
    if (f_cam_fov) f_cam_fov(cam);
}

static void set_hud_visible(bool vis) {
    g_hud_hidden = !vis;
    void* l2d = nullptr; void* ctl = nullptr;
    rd(GB + 0x18290b0, &l2d, 8);
    rd(GB + 0x183c8d8, &ctl, 8);
    slog("G9.9f HUD: %s (layer2D=%p controls=%p via Layer2D::render hook)", vis ? "VISIBLE" : "HIDDEN", l2d, ctl);
}

#ifdef G99G
static void dir_hud_update_text() {
    if (!g_dir_hud_l1 || !valid_obj(g_dir_hud_l1) || !f_settext_99f) return;
    char buf[160];
#ifdef G99K
    // Battle-UI styled top target card + status line
    const int kBlueBar = 0x2E74DA, kRedBar = 0xD13636, kFreeBar = 0xC8A96A;
    const int kBlueTxt = 0x76B4FF, kRedTxt = 0xFF7070, kFreeTxt = 0xE2CFA2;
    int bar_col = kFreeBar, badge_col = kFreeTxt;
    const char* badge = "FREE";
    if (g_cam_mode != DCM_FREE) {
        if (g_target_team == 0) { bar_col = kBlueBar; badge_col = kBlueTxt; badge = "ALLY"; }
        else if (g_target_team == 1) { bar_col = kRedBar; badge_col = kRedTxt; badge = "ENEMY"; }
        else { bar_col = kFreeBar; badge_col = kFreeTxt; badge = "UNIT"; }
    }
    if (g_dir_hud_team_bar && valid_obj(g_dir_hud_team_bar) && f_colorrec_99f) f_colorrec_99f(g_dir_hud_team_bar, bar_col);
    if (g_dir_hud_team_txt && valid_obj(g_dir_hud_team_txt)) {
        std::string bs(badge); NdkStr99f bns = mk_ndk_str(bs);
        f_settext_99f(g_dir_hud_team_txt, &bns);
        if (f_colorrec_99f) f_colorrec_99f(g_dir_hud_team_txt, badge_col);
    }
    if (g_cam_mode == DCM_FREE) snprintf(buf, sizeof buf, "FREE CAMERA");
    else snprintf(buf, sizeof buf, "%s", g_target_label);
    std::string s(buf);
    NdkStr99f ns = mk_ndk_str(s);
    f_settext_99f(g_dir_hud_l1, &ns);
    if (g_dir_hud_sub && valid_obj(g_dir_hud_sub)) {
        char sbuf[160];
        if (g_cam_mode == DCM_FREE) {
            snprintf(sbuf, sizeof sbuf, "%s  |  SPEED: %s  |  FOV: %.2fX",
                     g_dir_paused ? "PAUSED" : "RUNNING", kCamSpeedNames[g_camspeed_idx], g_dir_cam.fov);
        } else {
            snprintf(sbuf, sizeof sbuf, "%s  |  %s  |  AUTO: %s  |  DIST: %.0f  |  FOV: %.2fX",
                     g_dir_paused ? "PAUSED" : "RUNNING", kCamModeNames[g_cam_mode],
                     kAutoOrbNames[g_auto_orb_idx], g_orbit_dist, g_dir_cam.fov);
        }
        std::string ss(sbuf); NdkStr99f sns = mk_ndk_str(ss);
        f_settext_99f(g_dir_hud_sub, &sns);
    }
#elif defined(G99I)
    snprintf(buf, sizeof buf, "DIRECTOR MODE  |  %s  |  CAM SPEED: %s  |  FOV: %.2fX",
             g_dir_paused ? "PAUSED" : "RUNNING",
             kCamSpeedNames[g_camspeed_idx], g_dir_cam.fov);
    std::string s(buf);
    NdkStr99f ns = mk_ndk_str(s);
    f_settext_99f(g_dir_hud_l1, &ns);
#else
    snprintf(buf, sizeof buf, "DIRECTOR MODE  |  %s  |  SLOW-MO: %.2fX  |  CAM SPEED: %s  |  FOV: %.2fX",
             g_dir_paused ? "PAUSED" : "RUNNING", kSlowSteps[g_speed_idx],
             kCamSpeedNames[g_camspeed_idx], g_dir_cam.fov);
    std::string s(buf);
    NdkStr99f ns = mk_ndk_str(s);
    f_settext_99f(g_dir_hud_l1, &ns);
#endif
#ifdef G99J
    if (g_dir_hud_l2 && valid_obj(g_dir_hud_l2)) {
        std::string help = platform_dir_hud_help();
        NdkStr99f hs = mk_ndk_str(help);
        f_settext_99f(g_dir_hud_l2, &hs);
    }
#endif
}

static void dir_hud_set_shown(bool show) {
    g_dir_hud_shown = show;
    void* top = nullptr; rd(GB + 0x18290a8, &top, 8);
    if (!show) {
        if (g_dir_hud_root && valid_obj(g_dir_hud_root) && f_setvis) f_setvis(g_dir_hud_root, 0);
        slog("G9.9g Director HUD: HIDDEN (H to show)");
        return;
    }
    if (!top || !valid_obj(top) || !f_new99f || !f_sprite0_99f || !f_fillctor_99f || !f_tfctor_99f || !f_settext_99f || !f_moveto_99f || !f_scale_99f || !f_colorrec_99f || !f_setvis) return;
    if (!g_dir_hud_root || !valid_obj(g_dir_hud_root) || g_dir_hud_parent != top) {
        float SW = 0, SH = 0; rd(GB + 0x16f83f4, &SW, 4); rd(GB + 0x16f83f8, &SH, 4);
        if (SW < 100.f || SH < 100.f) return;
        void* font_str = nullptr; rd(GB + 0x16e11c0, &font_str, 8);
        if (!font_str) return;
        void* root = f_new99f(0x648);
        f_sprite0_99f(root);
        void** rvt = *(void***)root;
        auto add_child = [&](void* ch) { ((void (SYSV*)(void*, void*))rvt[0x598 / 8])(root, ch); };

#ifdef G99K
        // Battle-UI styled Director Mode HUD:
        // 1) Top-center target & mode card with BLUE/RED team marker bar (matching Battle UI top bar)
        const float cw = 260.f, ch = 30.f;
        const float cx = (SW - cw) * 0.5f, cy = SH - ch - 6.f;
        void* card = f_new99f(0x680);
        f_fillctor_99f(card, cw, ch, 0x0E1217, 0.86f, 0.f, 0.f);
        f_moveto_99f(card, cx, cy, 0.f);
        add_child(card);

        void* ctop = f_new99f(0x680);
        f_fillctor_99f(ctop, cw, 1.2f, 0x6A7684, 0.85f, 0.f, 0.f);
        f_moveto_99f(ctop, cx, cy + ch - 1.2f, 0.f);
        add_child(ctop);

        void* cbot = f_new99f(0x680);
        f_fillctor_99f(cbot, cw, 1.0f, 0x424B56, 0.85f, 0.f, 0.f);
        f_moveto_99f(cbot, cx, cy, 0.f);
        add_child(cbot);

        // Team marker bar on left edge of top card (recolored dynamically: BLUE ally / RED enemy / GOLD free)
        void* tbar = f_new99f(0x680);
        f_fillctor_99f(tbar, 6.f, ch, 0xFFFFFF, 0.95f, 0.f, 0.f);
        f_moveto_99f(tbar, cx, cy, 0.f);
        add_child(tbar);

        void* ttxt = f_new99f(0x808);
        f_tfctor_99f(ttxt, font_str, 8, 8, 9);
        f_scale_99f(ttxt, 0.66f, 0.66f, 1.f);
        f_moveto_99f(ttxt, cx + 12.f, cy + 16.5f, 0.f);
        add_child(ttxt);

        void* l1 = f_new99f(0x808);
        f_tfctor_99f(l1, font_str, 8, 8, 9);
        f_colorrec_99f(l1, 0xF5F7FA);
        f_scale_99f(l1, 0.72f, 0.72f, 1.f);
        f_moveto_99f(l1, cx + 48.f, cy + 16.0f, 0.f);
        add_child(l1);

        void* sub = f_new99f(0x808);
        f_tfctor_99f(sub, font_str, 8, 8, 9);
        f_colorrec_99f(sub, 0xB8C4D2);
        f_scale_99f(sub, 0.56f, 0.56f, 1.f);
        f_moveto_99f(sub, cx + 12.f, cy + 4.5f, 0.f);
        add_child(sub);

        // 2) Bottom compact key legend bar (Battle-UI dark slate + subtle top steel trim)
        void* bg = f_new99f(0x680);
        f_fillctor_99f(bg, SW, 19.f, 0x0E1217, 0.80f, 0.f, 0.f);
        f_moveto_99f(bg, 0.f, 0.f, 0.f);
        add_child(bg);

        void* btrim = f_new99f(0x680);
        f_fillctor_99f(btrim, SW, 1.0f, 0x566270, 0.80f, 0.f, 0.f);
        f_moveto_99f(btrim, 0.f, 18.f, 0.f);
        add_child(btrim);

        void* l2 = f_new99f(0x808);
        f_tfctor_99f(l2, font_str, 8, 8, 9);
        std::string help = platform_dir_hud_help();
        NdkStr99f hs = mk_ndk_str(help);
        f_settext_99f(l2, &hs);
        f_colorrec_99f(l2, 0xDCD3BE);
        f_scale_99f(l2, 0.54f, 0.54f, 1.f);
        f_moveto_99f(l2, 10.f, 4.5f, 0.f);
        add_child(l2);

        g_dir_hud_team_bar = tbar;
        g_dir_hud_team_txt = ttxt;
        g_dir_hud_sub = sub;
#else
        void* bg = f_new99f(0x680);
        f_fillctor_99f(bg, SW, 34.f, 0x12100E, 0.82f, 0.f, 0.f);
        f_moveto_99f(bg, 0.f, 0.f, 0.f);
        add_child(bg);

        void* l1 = f_new99f(0x808);
        f_tfctor_99f(l1, font_str, 8, 8, 9);
        f_colorrec_99f(l1, 0xF4EDE0);
        f_scale_99f(l1, 0.68f, 0.68f, 1.f);
        f_moveto_99f(l1, 14.f, 18.f, 0.f);
        add_child(l1);

        void* l2 = f_new99f(0x808);
        f_tfctor_99f(l2, font_str, 8, 8, 9);
#ifdef G99J
        std::string help = platform_dir_hud_help();
#elif defined(G99I)
        std::string help = "F8: EXIT   P: PAUSE/RUN   WASD+T/G: MOVE   B: CAM SPEED   7/8/WHEEL: FOV   H: HIDE HUD";
#else
        std::string help = "F8: EXIT   P: PAUSE/RUN   V: SLOW-MO   WASD+T/G: MOVE   B: CAM SPEED   7/8/WHEEL: FOV   H: HIDE HUD";
#endif
        NdkStr99f hs = mk_ndk_str(help);
        f_settext_99f(l2, &hs);
        f_colorrec_99f(l2, 0xCBB482);
        f_scale_99f(l2, 0.60f, 0.60f, 1.f);
        f_moveto_99f(l2, 14.f, 5.f, 0.f);
        add_child(l2);
#endif

        void** tvt = *(void***)top;
        ((void (SYSV*)(void*, void*))tvt[0x598 / 8])(top, root);
        g_dir_hud_root = root;
        g_dir_hud_l1 = l1;
        g_dir_hud_l2 = l2;
        g_dir_hud_parent = top;
    }
    dir_hud_update_text();
    f_setvis(g_dir_hud_root, 1);
    slog("G9.9g Director HUD: SHOWN (H to hide)");
}
#endif

static SYSV void h_l2d_render(void* self) {
    if ((g_active.load(std::memory_order_acquire) && g_hud_hidden)
#ifdef G111
        || g111_hud_hidden()
#endif
    ) {
        void* l2d = nullptr; rd(GB + 0x18290b0, &l2d, 8);
        if (self == l2d) return;
    }
#ifdef G174
    { void* top = nullptr; rd(GB + 0x18290a8, &top, 8); if (self == top) { extern void g174_before_top_render(); g174_before_top_render(); } }   // G17.4: markers and lines placed with the camera of this very frame
#endif
    o_l2d_render(self);
}

static SYSV void h_app_update(void* self) {
#ifndef G99I
    if (g_active.load(std::memory_order_acquire) && !g_dir_paused && g_speed_idx > 0) {
        g_slow_accum += kSlowSteps[g_speed_idx];
        if (g_slow_accum < 1.0f) return;   // skip simulation tick; vclock stays frozen, Layer3D::render runs at 60 FPS
        g_slow_accum -= 1.0f;
#ifdef G99G
        g99g_vclock_step_ns(16666667LL);   // advance virtual clock by exactly 1 native 60-Hz frame
#endif
    }
#endif
    o_app_update(self);
}

static SYSV float h_skel_advance(void* self, float dt) {
    if (g_active.load(std::memory_order_acquire) && g_dir_paused) return dt;
    return o_skel_advance(self, dt);
}

static float battle_timer_now() {
    float t = -1.f;
    rd(GB + 0x1832c30, &t, 4);
    return t;
}

static bool is_battle_env(void* env) {
    if (!env || !valid_obj(env)) return false;
    void* vt = nullptr; rd(env, &vt, 8);
    return vt == (void*)(GB + 0x15c0a10 + 0x10);
}

static void apply_speed_now(void* env, float spd) {
    if (!env || !valid_obj(env)) return;
    *(float*)((uint8_t*)env + 0x6f8) = spd;
    if (f_env_applyspeed) f_env_applyspeed(env);
}

static void apply_pause_state(void* env, bool pause) {
    g_dir_paused = pause;
    g_slow_accum = 0.0f;
    if (pause) {
        if (!g_we_paused) {
            if (f_gpw_pause) f_gpw_pause();
            else {
                if (p_paused) *p_paused = 1;
                if (f_env_onpause && env && valid_obj(env)) f_env_onpause(env, 1);
            }
            g_we_paused = true;
        }
#if defined(G99G) && !defined(G99I)
        g99g_vclock_set_frozen(true);
#endif
    } else {
        if (g_we_paused) {
            if (f_gpw_unpause) f_gpw_unpause();
            else {
                if (p_paused) *p_paused = 0;
                if (f_env_onpause && env && valid_obj(env)) f_env_onpause(env, 0);
            }
            g_we_paused = false;
        }
        if (env && valid_obj(env)) apply_speed_now(env, 1.0f);
#if defined(G99G) && !defined(G99I)
        g99g_vclock_set_frozen(g_speed_idx > 0);
#endif
    }
    slog("G9.9f state: %s (slowmo=%s, we_paused=%d, timer=%.2f)",
         pause ? "PAUSED" : "RUNNING",
#ifdef G99I
         "disabled/post-prod",
#else
         "time-slice",
#endif
         (int)g_we_paused, battle_timer_now());
}

static void enter_director(void* env, void* cam) {
    read_cam(cam, &g_saved_cam);
    g_dir_cam = g_saved_cam;
    g_dir_cam.rot[2] = 0.f;   // level roll
    if (g_dir_cam.fov < kFovMin || g_dir_cam.fov > kFovMax) g_dir_cam.fov = 1.0f;
    g_prev_paused = p_paused ? *p_paused : 0;
    g_dir_env = env;
    g_speed_idx = 0;
    g_camspeed_idx = 1;
    g_clamped_logged = false;
    memset(g_held, 0, sizeof g_held);
    g_mdx.store(0); g_mdy.store(0); g_mwheel.store(0);
    g_last_ms = GetTickCount64();

#ifdef G99K
    g_cam_mode = DCM_FREE;
    g_auto_orb_idx = 0;
    g_target_ptr = nullptr;
    g_target_idx = -1;
    g_target_total = 0;
    snprintf(g_target_label, sizeof g_target_label, "NONE");
    QueryPerformanceFrequency(&g_qpc_freq);
    QueryPerformanceCounter(&g_qpc_prev);
    g_ft_free_sum = g_ft_lock_sum = 0.0;
    g_ft_free_cnt = g_ft_lock_cnt = 0;
#endif
    apply_pause_state(env, true);
    set_hud_visible(false);
#ifdef G99K
    dir_hud_set_shown(true);    // G9.9k Part 1: Director HUD starts VISIBLE by default; H toggles
#elif defined(G99G)
    dir_hud_set_shown(false);   // starts clean; press H to show Director HUD
#endif
    g_active.store(true, std::memory_order_release);
    slog("G9.9f DIRECTOR ON: env=%p cam=%p pos=(%.2f,%.2f,%.2f) rot=(%.1f,%.1f,%.1f) fovFactor=%.3f timer=%.2f",
         env, cam, g_dir_cam.pos[0], g_dir_cam.pos[1], g_dir_cam.pos[2],
         g_dir_cam.rot[0], g_dir_cam.rot[1], g_dir_cam.rot[2], g_dir_cam.fov, battle_timer_now());
}

static void exit_director(void* env, void* cam, const char* why) {
    if (!g_active.load(std::memory_order_acquire)) return;
    g_active.store(false, std::memory_order_release);
    memset(g_held, 0, sizeof g_held);
    g_mdx.store(0); g_mdy.store(0); g_mwheel.store(0);

    if (cam && valid_obj(cam)) write_cam(cam, g_saved_cam, false);
    if (g_we_paused) {
        if (f_gpw_unpause) f_gpw_unpause();
        else {
            if (p_paused) *p_paused = g_prev_paused;
            if (f_env_onpause && env && valid_obj(env)) f_env_onpause(env, g_prev_paused ? 1 : 0);
        }
        g_we_paused = false;
    }
    if (env && valid_obj(env)) {
        apply_speed_now(env, 1.0f);
        if (f_env_resetspeed) f_env_resetspeed(env);
    }
#ifdef G99G
    g99g_vclock_set_frozen(false);
#endif
    set_hud_visible(true);
#ifdef G99G
    dir_hud_set_shown(false);
#endif
#ifdef G99K
    if (g_ft_free_cnt > 0 || g_ft_lock_cnt > 0) {
        slog("G9.9k frame time: FREE avg=%.2f ms (%d frames), LOCKED avg=%.2f ms (%d frames)",
             g_ft_free_cnt ? g_ft_free_sum / g_ft_free_cnt : 0.0, g_ft_free_cnt,
             g_ft_lock_cnt ? g_ft_lock_sum / g_ft_lock_cnt : 0.0, g_ft_lock_cnt);
    }
    g_cam_mode = DCM_FREE;
    g_target_ptr = nullptr;
    g_auto_orb_idx = 0;
#endif
    g_dir_env = nullptr;
    slog("G9.9f DIRECTOR OFF (%s): restored pos=(%.2f,%.2f,%.2f) rot=(%.1f,%.1f,%.1f) fovFactor=%.3f speed=1.00x paused=%d timer=%.2f",
         why, g_saved_cam.pos[0], g_saved_cam.pos[1], g_saved_cam.pos[2],
         g_saved_cam.rot[0], g_saved_cam.rot[1], g_saved_cam.rot[2], g_saved_cam.fov,
         (int)g_prev_paused, battle_timer_now());
}

static void process_events(void* env, void* cam) {
    std::vector<DirEv> evs;
    {
        std::lock_guard<std::mutex> lk(g_qmx);
        if (!g_q.empty()) evs.swap(g_q);
    }
    const bool opt_open =
#ifdef G99B
        g99b_options_open()
#else
        false
#endif
        ;
    const bool pc_open =
#ifdef G96D3B
        g96d_panel_open()
#else
        false
#endif
        ;
    const bool tac = env && valid_obj(env) && (*((uint8_t*)env + 0xa98) != 0);

    for (const auto& e : evs) {
        if (e.act >= 0 && e.act < DA_COUNT) g_held[e.act] = e.down;
        if (!e.down) continue;
        if (e.act == DA_TOGGLE) {
            if (g_active.load(std::memory_order_acquire)) {
                exit_director(env, cam, "toggle key");
            } else {
                if (!platform_pc_mode() || !is_battle_env(env) || !cam || !valid_obj(cam) || opt_open || pc_open || tac) {
                    slog("G9.9f toggle ignored (pc=%d battle=%d cam=%p opt=%d pcpanel=%d tac=%d)",
                         (int)platform_pc_mode(), (int)is_battle_env(env), cam, (int)opt_open, (int)pc_open, (int)tac);
                } else {
                    enter_director(env, cam);
                }
            }
        } else if (e.act == DA_EXIT_ESC && g_active.load(std::memory_order_acquire)) {
            exit_director(env, cam, "Esc");
        } else if (g_active.load(std::memory_order_acquire)) {
            if (e.act == DA_PAUSE) {
                apply_pause_state(env, !g_dir_paused);
#ifdef G99G
                if (g_dir_hud_shown) dir_hud_update_text();
#endif
            } else if (e.act == DA_SLOWMO) {
#ifdef G99I
                slog("G9.9i slow-mo (V) disabled by default (post-production only; timer=%.2f)", battle_timer_now());
#else
                g_speed_idx = (g_speed_idx + 1) % 4;
                g_slow_accum = 0.0f;
#ifdef G99G
                if (!g_dir_paused) g99g_vclock_set_frozen(g_speed_idx > 0);
#endif
                slog("G9.9f time-slice slowmo step: %.2fx (%s, timer=%.2f)",
                     kSlowSteps[g_speed_idx], g_dir_paused ? "paused - press P to run" : "active", battle_timer_now());
#ifdef G99G
                if (g_dir_hud_shown) dir_hud_update_text();
#endif
#endif
            } else if (e.act == DA_SPEED) {
                g_camspeed_idx = (g_camspeed_idx + 1) % 3;
                slog("G9.9f camera speed: %s (%.2fx)", kCamSpeedNames[g_camspeed_idx], kCamSpeeds[g_camspeed_idx]);
#ifdef G99G
                if (g_dir_hud_shown) dir_hud_update_text();
#endif
            } else if (e.act == DA_HUD) {
#ifdef G99G
                dir_hud_set_shown(!g_dir_hud_shown);
#else
                set_hud_visible(g_hud_hidden);
#endif
            } else if (e.act == DA_FOV_IN) {
                g_dir_cam.fov = fminf(kFovMax, g_dir_cam.fov * 1.15f);
                slog("G9.9f FOV zoom IN: fovFactor=%.3f", g_dir_cam.fov);
#ifdef G99G
                if (g_dir_hud_shown) dir_hud_update_text();
#endif
            } else if (e.act == DA_FOV_OUT) {
                g_dir_cam.fov = fmaxf(kFovMin, g_dir_cam.fov / 1.15f);
                slog("G9.9f FOV zoom OUT: fovFactor=%.3f", g_dir_cam.fov);
#ifdef G99G
                if (g_dir_hud_shown) dir_hud_update_text();
#endif
            }
#ifdef G99K
            else if (e.act == DA_TGT_NEXT || e.act == DA_TGT_PREV) {
                select_target_step(env, e.act == DA_TGT_NEXT ? 1 : -1);
                if (g_dir_hud_shown) dir_hud_update_text();
            } else if (e.act == DA_CAM_MODE) {
                if (g_cam_mode == DCM_FREE) {
                    select_target_step(env, 1);
                } else if (g_cam_mode == DCM_ORBIT) {
                    g_cam_mode = DCM_FOLLOW;
                    slog("G9.9k cam mode -> FOLLOW (%s, dist=%.1f)", g_target_label, g_orbit_dist);
                } else {
                    g_cam_mode = DCM_ORBIT;
                    slog("G9.9k cam mode -> ORBIT (%s, dist=%.1f)", g_target_label, g_orbit_dist);
                }
                if (g_dir_hud_shown) dir_hud_update_text();
            } else if (e.act == DA_AUTOORB) {
                g_auto_orb_idx = (g_auto_orb_idx + 1) % 4;
                slog("G9.9k auto-orbit: %s (%.1f deg/s)", kAutoOrbNames[g_auto_orb_idx], kAutoOrbSpeeds[g_auto_orb_idx]);
                if (g_dir_hud_shown) dir_hud_update_text();
            } else if (e.act == DA_RELEASE) {
                release_target("release key");
                if (g_dir_hud_shown) dir_hud_update_text();
            }
#endif
        }
    }
}

#if defined(G158) && defined(G15_TRAILER)
// G15.8a measurement: one line every 5 s of battle with the soldiers alive in the field, the drawn frames (this hook runs once per
// drawn frame) and the CPU time of this thread, in % of one core. Reads only.
static void g158_count(void* env) {
    static void* s_env = nullptr; static double t0 = 0; static int frames = 0; static uint64_t c0 = 0; static double last = 0;
    LARGE_INTEGER q, f; QueryPerformanceCounter(&q); QueryPerformanceFrequency(&f); const double now = (double)q.QuadPart / (double)f.QuadPart;
    auto cpu = [] { FILETIME a, b, k, u; GetThreadTimes(GetCurrentThread(), &a, &b, &k, &u);
        return (((uint64_t)k.dwHighDateTime << 32) | k.dwLowDateTime) + (((uint64_t)u.dwHighDateTime << 32) | u.dwLowDateTime); };
    const bool gap = now - last > 1.0; last = now;   // a new battle may get the address of the old one
    if (env != s_env || gap) { s_env = env; t0 = now; frames = 0; c0 = cpu(); return; }
    ++frames; if (now - t0 < 5.0) return;
    const double dt = now - t0, fps = frames / dt; const uint64_t c = cpu(); const double use = (double)(c - c0) / 1e5 / dt;
    t0 = now; frames = 0; c0 = c;
    void* hero = nullptr; rd((uint8_t*)env + 0x8d0, &hero, 8); if (!hero || !valid_obj(hero)) return;
    int hteam = 1; float hy = 0; rd((uint8_t*)hero + 0x9c0, &hteam, 4); rd((uint8_t*)hero + 0x9c, &hy, 4);
    void *dc = nullptr, *cur = nullptr; if (!rd(GB + 0x16e3d48, &dc, 8) || !dc || !rd((uint8_t*)dc + 0x130, &cur, 8)) return;
    int n[2] = {}; std::vector<void*> sq[2]; std::vector<std::pair<int, int>> ty[2];
    for (int i = 0; i < 2000 && cur && cur != (uint8_t*)dc + 0x128; ++i) {
        void* o = nullptr; float pos[3]; void* s = nullptr; bool air; int rel = -1; char nm[40];
        if (rd((uint8_t*)cur + 0x10, &o, 8) && o && check_combat_model(o, hero, hy, hteam, pos, &s, &air, &rel, nm) && rel >= 0) {
            void* vt = nullptr; int64_t vb = 0; int t = 0; rd(o, &vt, 8); rd((uint8_t*)vt - 0x18, &vb, 8); rd((uint8_t*)o + vb + 8, &t, 4);
            ++n[rel]; bool seen = false; for (void* k : sq[rel]) if (k == s) seen = true; if (!seen) sq[rel].push_back(s);
            seen = false; for (auto& k : ty[rel]) if (k.first == t) { ++k.second; seen = true; } if (!seen) ty[rel].push_back({t, 1});
        }
        void* nx = nullptr; if (!rd((uint8_t*)cur + 8, &nx, 8)) break; cur = nx;
    }
    std::string d; for (int r = 0; r < 2; ++r) { d += r ? " | enemies" : " allies"; for (auto& k : ty[r]) d += " " + std::to_string(k.first) + "x" + std::to_string(k.second); }
    slog("G15.8a field: soldiers %d (allies %d in %d squads, enemies %d in %d squads, heroes included) drawn %.1f/s cpu %.0f%% director %d:%s", n[0] + n[1], n[0], (int)sq[0].size(),
         n[1], (int)sq[1].size(), fps, use, (int)g_active.load(), d.c_str());
}
#endif
static SYSV void h_l3d_render(void* self) {
    void* cur_env = nullptr; rd(GB + 0x183c8d0, &cur_env, 8);
    void* l3d = nullptr; rd(GB + 0x18290b8, &l3d, 8);
    void* cam = nullptr;
    if (self && valid_obj(self)) rd((uint8_t*)self + 0x5b8, &cam, 8);

    if (self == l3d && self == cur_env && is_battle_env(cur_env)) {
#if defined(G158) && defined(G15_TRAILER)
        g158_count(cur_env);
#endif
        process_events(cur_env, cam);
        if (g_active.load(std::memory_order_acquire)) {
            if (!platform_pc_mode() || g_dir_env != cur_env || !cam || !valid_obj(cam)) {
                exit_director(cur_env, cam, "context changed");
            } else {
                // Keep g_saved_cam untouched so exiting always restores the exact pre-Director camera cleanly
                ULONGLONG now = GetTickCount64();
                float dt = (g_last_ms && now > g_last_ms) ? (float)(now - g_last_ms) / 1000.f : (1.f / 60.f);
                if (dt > 0.1f) dt = 0.1f;
                g_last_ms = now;
#ifdef G99K
                if (g_qpc_freq.QuadPart > 0) {
                    LARGE_INTEGER qnow; QueryPerformanceCounter(&qnow);
                    double fms = (double)(qnow.QuadPart - g_qpc_prev.QuadPart) * 1000.0 / (double)g_qpc_freq.QuadPart;
                    g_qpc_prev = qnow;
                    if (fms > 0.1 && fms < 250.0) {
                        if (g_cam_mode == DCM_FREE) { g_ft_free_sum += fms; g_ft_free_cnt++; }
                        else { g_ft_lock_sum += fms; g_ft_lock_cnt++; }
                    }
                }
#endif

                // Mouse look & wheel
                int32_t dx = g_mdx.exchange(0, std::memory_order_relaxed);
                int32_t dy = g_mdy.exchange(0, std::memory_order_relaxed);
                int32_t wh = g_mwheel.exchange(0, std::memory_order_relaxed);
#ifdef G99K
                if (g_cam_mode != DCM_FREE) {
                    // Revalidate target every single frame against live GameObjects::gameModels
                    std::vector<DirTargetInfo> live;
                    enumerate_targets(cur_env, live);
                    int found = -1;
                    for (int i = 0; i < (int)live.size(); ++i) if (live[i].ptr == g_target_ptr) { found = i; break; }
                    if (found < 0) {
                        release_target("target destroyed or left list");
                        if (g_dir_hud_shown) dir_hud_update_text();
                    } else {
                        const DirTargetInfo& tgt = live[found];
                        if (found != g_target_idx || (int)live.size() != g_target_total) {
                            format_target_label(tgt, found, (int)live.size());
                            if (g_dir_hud_shown) dir_hud_update_text();
                        }
                        if (dx != 0 || dy != 0) {
                            float ix = (p_inv_x && *p_inv_x) ? -1.f : 1.f;
                            float iy = (p_inv_y && *p_inv_y) ? -1.f : 1.f;
                            g_orbit_yaw -= (float)dx * kMouseDegPerPx * ix;
                            g_orbit_pitch += (float)dy * kMouseDegPerPx * iy;
                            if (g_orbit_pitch < -15.f) g_orbit_pitch = -15.f;
                            if (g_orbit_pitch > 80.f) g_orbit_pitch = 80.f;
                            while (g_orbit_yaw >= 360.f) g_orbit_yaw -= 360.f;
                            while (g_orbit_yaw < 0.f) g_orbit_yaw += 360.f;
                        }
                        if (g_auto_orb_idx > 0) {
                            g_orbit_yaw += kAutoOrbSpeeds[g_auto_orb_idx] * dt;
                            while (g_orbit_yaw >= 360.f) g_orbit_yaw -= 360.f;
                        }
                        if (wh != 0) {
                            float steps = (float)wh / 120.f;
                            g_orbit_dist *= powf(0.88f, steps);
                            if (g_orbit_dist < kOrbitDistMin) g_orbit_dist = kOrbitDistMin;
                            if (g_orbit_dist > kOrbitDistMax) g_orbit_dist = kOrbitDistMax;
                            slog("G9.9k orbit distance wheel (%+d): dist=%.1f", (int)wh, g_orbit_dist);
                            if (g_dir_hud_shown) dir_hud_update_text();
                        }
                        float raw_fy = tgt.pos[1] + (tgt.is_aircraft ? 0.f : 28.f);
                        if (!g_smooth_fy_init) { g_smooth_fy = raw_fy; g_smooth_fy_init = true; }
                        else if (tgt.is_aircraft) g_smooth_fy += (raw_fy - g_smooth_fy) * (1.f - expf(-1.8f * dt));
                        else g_smooth_fy = raw_fy;
                        float focus[3] = { tgt.pos[0], g_smooth_fy, tgt.pos[2] };
                        float ry = g_orbit_yaw * 0.01745329f, rp = g_orbit_pitch * 0.01745329f;
                        float cp = cosf(rp), sp = sinf(rp);
                        float des_pos[3] = {
                            focus[0] + sinf(ry) * cp * g_orbit_dist,
                            focus[1] + sp * g_orbit_dist,
                            focus[2] + cosf(ry) * cp * g_orbit_dist
                        };
                        // Ground safety clamp relative to target
                        const float min_y = tgt.pos[1] + kMinHeightRel;
                        if (des_pos[1] < min_y) des_pos[1] = min_y;
                        float to[3] = { focus[0] - des_pos[0], focus[1] - des_pos[1], focus[2] - des_pos[2] };
                        float hz = sqrtf(to[0] * to[0] + to[2] * to[2]);
                        float des_yaw = atan2f(to[0], -to[2]) * 57.29578f;
                        while (des_yaw < 0.f) des_yaw += 360.f;
                        while (des_yaw >= 360.f) des_yaw -= 360.f;
                        float des_pitch = -atan2f(to[1], hz > 0.01f ? hz : 0.01f) * 57.29578f;
                        if (des_pitch < -85.f) des_pitch = -85.f;
                        if (des_pitch > 85.f) des_pitch = 85.f;
                        // Smooth ease interpolation (heavier vertical damping for aircraft to eliminate flight bobbing)
                        float alpha = 1.f - expf(-9.0f * dt);
                        float alpha_y = tgt.is_aircraft ? (1.f - expf(-2.2f * dt)) : alpha;
                        g_dir_cam.pos[0] += (des_pos[0] - g_dir_cam.pos[0]) * alpha;
                        g_dir_cam.pos[1] += (des_pos[1] - g_dir_cam.pos[1]) * alpha_y;
                        g_dir_cam.pos[2] += (des_pos[2] - g_dir_cam.pos[2]) * alpha;
                        float dyaw = des_yaw - g_dir_cam.rot[1];
                        while (dyaw > 180.f) dyaw -= 360.f;
                        while (dyaw < -180.f) dyaw += 360.f;
                        g_dir_cam.rot[1] += dyaw * alpha;
                        while (g_dir_cam.rot[1] < 0.f) g_dir_cam.rot[1] += 360.f;
                        while (g_dir_cam.rot[1] >= 360.f) g_dir_cam.rot[1] -= 360.f;
                        g_dir_cam.rot[0] += (des_pitch - g_dir_cam.rot[0]) * alpha_y;
                        g_dir_cam.rot[2] = 0.f;
                        write_cam(cam, g_dir_cam, true);
                        if (!g_orbit_dot_logged) {
                            g_orbit_dot_logged = true;
                            float fx = 0, fy = 0, fz = 0;
                            rd((uint8_t*)cam + 0x554, &fx, 4); rd((uint8_t*)cam + 0x560, &fy, 4); rd((uint8_t*)cam + 0x56c, &fz, 4);
                            fx = -fx; fy = -fy; fz = -fz;
                            float len = sqrtf(to[0]*to[0] + to[1]*to[1] + to[2]*to[2]);
                            float dot = len > 0.1f ? (fx*to[0] + fy*to[1] + fz*to[2]) / len : 0.f;
                            slog("G9.9k orbit aim check: dot=%.3f eye=(%.1f,%.1f,%.1f) focus=(%.1f,%.1f,%.1f) rot=(%.1f,%.1f)",
                                 dot, g_dir_cam.pos[0], g_dir_cam.pos[1], g_dir_cam.pos[2], focus[0], focus[1], focus[2], g_dir_cam.rot[0], g_dir_cam.rot[1]);
                        }
                    }
                }
                if (g_cam_mode == DCM_FREE)
#endif
                {
                if (dx != 0 || dy != 0) {
                    float ix = (p_inv_x && *p_inv_x) ? -1.f : 1.f;
                    float iy = (p_inv_y && *p_inv_y) ? -1.f : 1.f;
                    g_dir_cam.rot[1] += (float)dx * kMouseDegPerPx * ix;
                    g_dir_cam.rot[0] += (float)dy * kMouseDegPerPx * iy;
                    if (g_dir_cam.rot[0] < -85.f) g_dir_cam.rot[0] = -85.f;
                    if (g_dir_cam.rot[0] > 85.f) g_dir_cam.rot[0] = 85.f;
                    while (g_dir_cam.rot[1] >= 360.f) g_dir_cam.rot[1] -= 360.f;
                    while (g_dir_cam.rot[1] < 0.f) g_dir_cam.rot[1] += 360.f;
                    g_dir_cam.rot[2] = 0.f;
                }

                // Mouse wheel FOV (FREE mode)
                if (wh != 0) {
                    float steps = (float)wh / 120.f;
                    g_dir_cam.fov *= powf(1.10f, steps);
                    if (g_dir_cam.fov < kFovMin) g_dir_cam.fov = kFovMin;
                    if (g_dir_cam.fov > kFovMax) g_dir_cam.fov = kFovMax;
                    slog("G9.9f FOV wheel (%+d): fovFactor=%.3f", (int)wh, g_dir_cam.fov);
#ifdef G99G
                    if (g_dir_hud_shown) dir_hud_update_text();
#endif
                }

                // Write rotation first so we can read exact engine forward/right basis vectors
                write_cam(cam, g_dir_cam, true);

                // Read forward = -(m[0x554], m[0x560], m[0x56c]), right = (m[0x54c], m[0x558], m[0x564])
                float fx = 0, fy = 0, fz = 0, rx = 0, ry = 0, rz = 0;
                rd((uint8_t*)cam + 0x554, &fx, 4); rd((uint8_t*)cam + 0x560, &fy, 4); rd((uint8_t*)cam + 0x56c, &fz, 4);
                fx = -fx; fy = -fy; fz = -fz;
                rd((uint8_t*)cam + 0x54c, &rx, 4); rd((uint8_t*)cam + 0x558, &ry, 4); rd((uint8_t*)cam + 0x564, &rz, 4);

                float mf = (g_held[DA_FWD] ? 1.f : 0.f) - (g_held[DA_BACK] ? 1.f : 0.f);
                float mr = (g_held[DA_RIGHT] ? 1.f : 0.f) - (g_held[DA_LEFT] ? 1.f : 0.f);
                float mu = (g_held[DA_UP] ? 1.f : 0.f) - (g_held[DA_DOWN] ? 1.f : 0.f);
                if (mf != 0.f || mr != 0.f || mu != 0.f) {
                    float spd = kBaseMoveSpeed * kCamSpeeds[g_camspeed_idx] * dt;
                    g_dir_cam.pos[0] += (fx * mf + rx * mr) * spd;
                    g_dir_cam.pos[1] += (fy * mf + ry * mr + mu) * spd;
                    g_dir_cam.pos[2] += (fz * mf + rz * mr) * spd;
                    bool cl = false;
                    const float minX = g_saved_cam.pos[0] - kPosSpanXZ, maxX = g_saved_cam.pos[0] + kPosSpanXZ;
                    const float minZ = g_saved_cam.pos[2] - kPosSpanXZ, maxZ = g_saved_cam.pos[2] + kPosSpanXZ;
                    if (g_dir_cam.pos[0] < minX)     { g_dir_cam.pos[0] = minX;     cl = true; }
                    if (g_dir_cam.pos[0] > maxX)     { g_dir_cam.pos[0] = maxX;     cl = true; }
                    if (g_dir_cam.pos[2] < minZ)     { g_dir_cam.pos[2] = minZ;     cl = true; }
                    if (g_dir_cam.pos[2] > maxZ)     { g_dir_cam.pos[2] = maxZ;     cl = true; }
                    if (g_dir_cam.pos[1] < kPosMinY) { g_dir_cam.pos[1] = kPosMinY; cl = true; }
                    if (g_dir_cam.pos[1] > kPosMaxY) { g_dir_cam.pos[1] = kPosMaxY; cl = true; }
                    if (cl && !g_clamped_logged) {
                        g_clamped_logged = true;
                        slog("G9.9f camera clamped at safety bounds (%.1f,%.1f,%.1f)", g_dir_cam.pos[0], g_dir_cam.pos[1], g_dir_cam.pos[2]);
                    }
                    write_cam(cam, g_dir_cam, true);
                }
                }

#ifdef G171
                { extern bool g171_camera(float*, float*); if (g171_camera(g_dir_cam.pos, g_dir_cam.rot)) write_cam(cam, g_dir_cam, true); }   // G17.1: camera point by code
#endif
                // Synchronized slow-mo disabled under G99I (post-production only)
            }
        }
    } else if (g_active.load(std::memory_order_acquire) && g_dir_env && g_dir_env != cur_env) {
        exit_director(nullptr, nullptr, "left battle");
    }

#ifdef G175
    if (self == l3d) { extern void g175_before_3d(); g175_before_3d(); }   // G17.5: the soldiers as they were at the time of the playhead
#endif
    o_l3d_render(self);
#ifdef G171
    if (self == l3d && g_active.load(std::memory_order_acquire) && cam && valid_obj(cam)) {
        extern void g171_camera_seen(const float*, const float*, const float*, const float*); CamState c; read_cam(cam, &c); g171_camera_seen(g_dir_cam.pos, g_dir_cam.rot, c.pos, c.rot);
    }
#endif
}

void g99f_install(uint8_t* base, uint64_t (*find)(const char*)) {
    GB = base;
    struct Need { const char* sym; uint64_t off; void** out; } need[] = {
        {"_ZN6Camera20updateRotationMatrixEv", 0xaf4480, (void**)&f_cam_rotmat},
        {"_ZN6Camera21updateTransformMatrixEv", 0xaf47d0, (void**)&f_cam_xfmat},
        {"_ZN6Camera9updateFovEv", 0xaf5550, (void**)&f_cam_fov},
        {"_ZN17Game3DEnvironment7onPauseEi", 0x10b8790, (void**)&f_env_onpause},
        {"_ZN17Game3DEnvironment12setGameSpeedEfff", 0x10b87c0, (void**)&f_env_setspeed},
        {"_ZN17Game3DEnvironment14applyGameSpeedEv", 0x10b8840, (void**)&f_env_applyspeed},
        {"_ZN17Game3DEnvironment14resetGameSpeedEv", 0x10b88a0, (void**)&f_env_resetspeed}};
    int ok_s = 0;
    for (auto& n : need) {
        uint64_t a = find(n.sym);
        if (!a || a - (uint64_t)base != n.off) {
            slog("G9.9f: %s not at image+0x%llx (%p)", n.sym, (unsigned long long)n.off, (void*)a);
        } else {
            *n.out = (void*)a;
            ++ok_s;
        }
    }
    f_setvis = (PFN_setvis)find("_ZN13DisplayObject13setVisibilityEi");
    f_gpw_pause = (PFN_void0)find("_ZN15GamePauseWindow5pauseEv");
    f_gpw_unpause = (PFN_void0)find("_ZN15GamePauseWindow7unpauseEv");
    p_paused = (uint8_t*)find("_ZN11GameObjects6pausedE");
    p_inv_x = (int*)find("_ZN17Game3DEnvironment12inverseLookXE");
    p_inv_y = (int*)find("_ZN17Game3DEnvironment12inverseLookYE");
    int ok_h = swap_at(0x15c1318, 0xea56d0, (void*)h_l3d_render, (void**)&o_l3d_render, "Environment::Layer3D::render");
    static const uint64_t l2d_slots[] = {
        0x15af3e0, 0x15b0040, 0x15bab00, 0x15bf240, 0x15c4248, 0x15fca30, 0x163fd68,
        0x1651f08, 0x167cc58, 0x16826e8, 0x1693818, 0x16965b8, 0x16bea40
    };
    int ok_l2 = 0;
    for (uint64_t sl : l2d_slots) ok_l2 += swap_at(sl, 0xe55280, (void*)h_l2d_render, (void**)&o_l2d_render, "Layer2D::render");
    static const uint64_t app_upd_slots[] = { 0x15b31b0, 0x167d3b8, 0x16aeaa0 };
    int ok_upd = 0;
    for (uint64_t sl : app_upd_slots) ok_upd += swap_at(sl, 0xea2fa0, (void*)h_app_update, (void**)&o_app_update, "OriginApplication::callUpdateFromOs");
    int ok_sk = swap_at(0x16e6b70, 0xae7230, (void*)h_skel_advance, (void**)&o_skel_advance, "SkeletonBlendPose::advance");
    slog("G9.9f Director Mode ready: %d/7 syms, %d/1 L3D, %d/13 L2D, %d/3 appUpd, %d/1 skelAdv, paused=%p",
         ok_s, ok_h, ok_l2, ok_upd, ok_sk, (void*)p_paused);
#ifdef G99G
    f_new99f = (PFN_new99f)find("_Znwm");
    f_sprite0_99f = (PFN_sprite0_99f)find("_ZN6SpriteC1Ev");
    f_fillctor_99f = (PFN_fillctor_99f)find("_ZN4FillC1Effifff");
    f_tfctor_99f = (PFN_tfctor_99f)find("_ZN9TextFieldC1ERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEiii");
    f_settext_99f = (PFN_settext_99f)find("_ZN9TextField7setTextERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE");
    f_moveto_99f = (PFN_moveto_99f)find("_ZN8Object3D6moveToEfff");
    f_scale_99f = (PFN_scale_99f)find("_ZN8Object3D8setScaleEfff");
    f_colorrec_99f = (PFN_colorrec_99f)find("_ZN13DisplayObject17setColorRecursiveEi");
    slog("G9.9g Director HUD ready: tf=%p setText=%p fill=%p (starts hidden; press H to show/hide)",
         (void*)f_tfctor_99f, (void*)f_settext_99f, (void*)f_fillctor_99f);
#endif
#ifdef G99K
    f_game_getdata = (PFN_get_data)find("_ZN4Game7getDataEii");
    slog("G9.9k unit info ready: Game::getData=%p (real names, team blue/red, HQ filtered, Battle-UI HUD)", (void*)f_game_getdata);
#endif
}
#ifdef G173C
// G17.3c: the machinima buttons read and change the Director pause (the Director starts paused)
bool g99f_dir_paused() { return g_dir_paused; }
void g99f_dir_set_paused(void* env, bool pause) {
    if (!g_active.load(std::memory_order_acquire) || pause == g_dir_paused) return;
    apply_pause_state(env, pause);
#ifdef G99G
    if (g_dir_hud_shown) dir_hud_update_text();
#endif
}
void g99f_dir_hud_force(bool show) {   // G17.3c: F9 hides the Director HUD with the buttons, and gives it back
#ifdef G99G
    if (show != g_dir_hud_shown) dir_hud_set_shown(show);
#endif
}
#endif
