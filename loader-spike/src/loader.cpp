// G2 minimal loader spike: maps the Android x86-64 liborigingame.so into a
// Windows process, applies its relocations, resolves its imports to System V
// shims, rewrites the stack-canary reads in memory, and runs the startup
// steps one at a time, logging the furthest point reached.
//
// The library file is only read. All changes happen in this process's copy.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <timeapi.h>
#include <cstdio>
#include <cstring>
#include <vector>
#include <string>
#include <algorithm>
#include <unordered_map>
#include "shims.hpp"
#include "mods.hpp"   // G8.2
#ifdef G132A
#include "g132a_apk_so.hpp"
#endif

// G3: platform.cpp (window, ANGLE, ASTC, input) and the APK-range OBB files in shims.cpp
bool platform_init(const std::string& angle_dir, int w, int h, std::unordered_map<std::string, void*>& m);
void platform_stats();
void platform_set_lighting_system(const int* p);   // G7.11
void platform_request_shot();
void* platform_window();
void* platform_queue();
HWND platform_hwnd();
void vobb_register(const char* vpath, const char* apk, uint64_t off, uint64_t len);
long long vobb_bytes_read();
void platform_tick();
bool platform_bind(const std::string& action, const std::string& key);
void platform_set_direct_look_enabled(bool on);
int32_t platform_take_direct_look_dx();
int32_t platform_take_direct_look_dy();
bool platform_pc_mode();
void platform_record_direct_look(int32_t dx, int32_t dy, float yaw, float pitch, bool camera_only);
void platform_set_direct_look_context(bool valid);
void platform_release_cursor();
int platform_take_game_cmd();
const char* platform_game_cmd_name(int c);
void platform_set_battle_state(bool env_alive, bool command_mode);
void platform_set_focus_fix(bool on);
void platform_set_engine_keyboard(void* down, void* up, void* avail);
void platform_set_move_touch(bool on);
void platform_apply_default_pc_mode();
#ifdef G101
void platform_set_window_ini(const std::string& p);
int platform_take_life_request();
bool platform_minimized();
void platform_save_window_state();
void platform_test_window(const std::string& c, int a, int b);
void platform_g101_stats();
extern void (*g_fatal_notice)(const char* what, unsigned code);   // shims.cpp: abort / stack check before ExitProcess
// G10.1: after a crash the log is written, then a short message tells the player what happened and where the log is.
// Only the first failing thread shows it; any other thread that fails meanwhile waits for the exit.
static std::atomic<int> g_fatal_shown{0};
static std::string g_log_path = "logs/run.log";
static void fatal_notice(const char* what, unsigned code) {
    if (g_fatal_shown.exchange(1)) { Sleep(INFINITE); }
    ClipCursor(nullptr);
    wchar_t full[MAX_PATH] = L"", rel[MAX_PATH] = L"", wwhat[200] = L"";
    MultiByteToWideChar(CP_ACP, 0, g_log_path.c_str(), -1, rel, MAX_PATH); GetFullPathNameW(rel, MAX_PATH, full, nullptr);
    MultiByteToWideChar(CP_UTF8, 0, what, -1, wwhat, 200);
    wchar_t msg[1400];
    swprintf(msg, 1400, L"O jogo parou por um erro (%ls, código 0x%08X).\n\nOs detalhes estão no log:\n%ls\n\n"
                        L"Na próxima abertura este log é guardado com o final .prev.log.\nO progresso salvo automaticamente pelo jogo não é apagado.",
             wwhat, code, full[0] ? full : rel);
    slog("G10.1 crash message shown (%s, 0x%08X)", what, code); fflush(nullptr);
    MessageBoxW(platform_hwnd(), msg, L"Noble Port", MB_OK | MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
    slog("G10.1 crash message closed"); fflush(nullptr);
}
#endif
bool platform_engine_keyboard_active();
bool platform_fire_held();
static int vk_from_name(std::string n) {   // for the test channel only; same names as controls.ini
    for (auto& c : n) c = (char)toupper((unsigned char)c);
    if (n.size() == 1 && ((n[0] >= 'A' && n[0] <= 'Z') || (n[0] >= '0' && n[0] <= '9'))) return n[0];
    if (n.size() >= 2 && n[0] == 'F' && atoi(n.c_str() + 1) >= 1 && atoi(n.c_str() + 1) <= 12) return VK_F1 + atoi(n.c_str() + 1) - 1;
    if (n == "SPACE") return VK_SPACE; if (n == "SHIFT") return VK_SHIFT; if (n == "CTRL") return VK_CONTROL; if (n == "TAB") return VK_TAB;
    if (n == "ALT") return VK_MENU; if (n == "ESC") return VK_ESCAPE; if (n == "ENTER") return VK_RETURN; if (n == "APOSTROPHE") return VK_OEM_3; if (n == "SCROLLLOCK") return VK_SCROLL;
    if (n == "UP") return VK_UP; if (n == "DOWN") return VK_DOWN; if (n == "LEFT") return VK_LEFT; if (n == "RIGHT") return VK_RIGHT;
#ifdef G95B
    if (n == "PAGEUP") return VK_PRIOR; if (n == "PAGEDOWN") return VK_NEXT;   // G9.5 test channel only
#endif
#ifdef G96D3B
    if (n == "BACKSPACE" || n == "BACK") return VK_BACK;   // G9.6d 3b test channel only
#endif
#ifdef G111
    if (n == "COMMA") return VK_OEM_COMMA; if (n == "PERIOD") return VK_OEM_PERIOD;   // G11.1 test channel only
#endif
    if (n == "MOUSE1") return 0x10001; if (n == "MOUSE2") return 0x10002; if (n == "MOUSE3") return 0x10003;
    return 0;
}
static void post_input(HWND hw, int vk, bool down) {   // exactly the window messages a real keyboard/mouse produces
    if (vk == 0x10001) PostMessageA(hw, down ? WM_LBUTTONDOWN : WM_LBUTTONUP, down ? MK_LBUTTON : 0, MAKELPARAM(640, 360));
    else if (vk == 0x10002) PostMessageA(hw, down ? WM_RBUTTONDOWN : WM_RBUTTONUP, down ? MK_RBUTTON : 0, MAKELPARAM(640, 360));
    else if (vk == 0x10003) PostMessageA(hw, down ? WM_MBUTTONDOWN : WM_MBUTTONUP, down ? MK_MBUTTON : 0, MAKELPARAM(640, 360));
    else PostMessageA(hw, down ? WM_KEYDOWN : WM_KEYUP, (WPARAM)vk, down ? 1 : 0xC0000001);
}
extern "C" SYSV int sh_ALooper_pollAll(int timeout, int* outFd, int* outEv, void** outData);

void* make_thunk(uint32_t idx, void* handler);
extern std::string g_run_dir;

struct Ehdr { uint8_t ident[16]; uint16_t type, machine; uint32_t version; uint64_t entry, phoff, shoff; uint32_t flags; uint16_t ehsize, phentsize, phnum, shentsize, shnum, shstrndx; };
struct Phdr { uint32_t type, flags; uint64_t offset, vaddr, paddr, filesz, memsz, align; };
struct Shdr { uint32_t name, type; uint64_t flags, addr, offset, size; uint32_t link, info; uint64_t addralign, entsize; };
struct Dyn { int64_t tag; uint64_t val; };
struct Sym { uint32_t name; uint8_t info, other; uint16_t shndx; uint64_t value, size; };
struct Rela { uint64_t offset, info; int64_t addend; };

static std::vector<uint8_t> g_file;
static uint8_t* B = nullptr;
static Sym* g_syms = nullptr;
static const char* g_str = nullptr;
static uint32_t g_nsyms = 0;
struct FuncSym { uint64_t start, size; const char* name; };
static std::vector<FuncSym> g_funcs;
static std::vector<std::string> g_missing;          // missing import names by thunk index
static std::vector<std::atomic<long long>*> g_missing_calls;
static uint64_t g_text_lo = 0, g_text_hi = 0;

static const char* sym_at(uint64_t off, uint64_t* delta) {
    auto it = std::upper_bound(g_funcs.begin(), g_funcs.end(), off, [](uint64_t v, const FuncSym& f) { return v < f.start; });
    if (it == g_funcs.begin()) return nullptr;
    --it;
    if (off >= it->start && off < it->start + (it->size ? it->size : 1)) { *delta = off - it->start; return it->name; }
    return nullptr;
}
static std::string where(uint64_t addr) {
    char b[512];
    if (addr >= (uint64_t)B && addr < (uint64_t)B + g_image.size) {
        uint64_t off = addr - (uint64_t)B, d = 0;
        const char* n = sym_at(off, &d);
        snprintf(b, sizeof b, "lib+0x%llx %s+0x%llx", (unsigned long long)off, n ? n : "?", (unsigned long long)d);
    } else snprintf(b, sizeof b, "0x%llx (outside the library)", (unsigned long long)addr);
    return b;
}

extern "C" SYSV uint64_t missing_import(uint32_t idx) {
    long long c = g_missing_calls[idx]->fetch_add(1);
    if (c < 3 || (c & (c - 1)) == 0)
        slog("UNIMPLEMENTED import called: %s (call #%lld), returns 0", g_missing[idx].c_str(), c + 1);
    return 0;
}

// Heuristic backtrace: values on the stack that point into the library text.
static void stack_scan(const void* from) {
    uint64_t* sp = (uint64_t*)((uintptr_t)from & ~(uintptr_t)7); int shown = 0;
    for (int i = 0; i < 4096 && shown < 24; ++i) {
        MEMORY_BASIC_INFORMATION mbi;
        if (!VirtualQuery(sp + i, &mbi, sizeof mbi) || mbi.State != MEM_COMMIT) break;
        uint64_t v = sp[i];
        if (v >= (uint64_t)B + g_text_lo && v < (uint64_t)B + g_text_hi) { slog("  stack[%d] %s", i, where(v).c_str()); ++shown; }
    }
}
extern void (*g_stack_dump)(const void*);
extern uint64_t (*g_find_sym)(const char*);

static LONG WINAPI veh(EXCEPTION_POINTERS* ep) {
    DWORD code = ep->ExceptionRecord->ExceptionCode;
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_PRIV_INSTRUCTION &&
        code != EXCEPTION_INT_DIVIDE_BY_ZERO && code != EXCEPTION_STACK_OVERFLOW && code != EXCEPTION_BREAKPOINT)
        return EXCEPTION_CONTINUE_SEARCH;
    CONTEXT* c = ep->ContextRecord;
    mods_crash(c->Rip);   // G8.2: names the mod and turns it off at the next start
    slog("CRASH code=0x%08lx at %s", code, where(c->Rip).c_str());
    if (code == EXCEPTION_ACCESS_VIOLATION)
        slog("  access %s address 0x%llx", ep->ExceptionRecord->ExceptionInformation[0] ? "write" : "read",
             (unsigned long long)ep->ExceptionRecord->ExceptionInformation[1]);
    slog("  rax=%llx rbx=%llx rcx=%llx rdx=%llx rsi=%llx rdi=%llx", c->Rax, c->Rbx, c->Rcx, c->Rdx, c->Rsi, c->Rdi);
    slog("  rbp=%llx rsp=%llx r8=%llx r9=%llx r12=%llx r13=%llx", c->Rbp, c->Rsp, c->R8, c->R9, c->R12, c->R13);
    // Heuristic backtrace: values on the stack that point into the library text.
    uint64_t* sp = (uint64_t*)c->Rsp; int shown = 0;
    for (int i = 0; i < 2048 && shown < 24; ++i) {
        MEMORY_BASIC_INFORMATION mbi;
        if (!VirtualQuery(sp + i, &mbi, sizeof mbi) || mbi.State != MEM_COMMIT) break;
        uint64_t v = sp[i];
        if (v >= (uint64_t)B + g_text_lo && v < (uint64_t)B + g_text_hi) { slog("  stack[%d] %s", i, where(v).c_str()); ++shown; }
    }
    fflush(nullptr);
#ifdef G101
    fatal_notice("falha de acesso ou instrução", (unsigned)code);
#endif
    ExitProcess(0xC0);
    return EXCEPTION_CONTINUE_SEARCH;
}

static uint64_t find_symbol(const char* name) {
    for (uint32_t i = 1; i < g_nsyms; ++i)
        if (g_syms[i].shndx && !strcmp(g_str + g_syms[i].name, name)) return (uint64_t)B + g_syms[i].value;
    return 0;
}

// G6.2: direct mouse look hook on Environment::update (the battle class, derived from TPSEnvironment).
// The original touch look path (Environment::onInput 0xf53d30) only accumulates degrees into env+0x75c (pitch) and
// env+0x760 (yaw), or env+0x9a4/0x9a8 when inputOnlyRotatesCamera() (vtable slot 0xc00) is true. Environment::update
// clamps 0x760 to the cover limits, packs both into GameAction 0x65 and zeroes them; Environment::processAction then
// applies pitch via rotateCharacterX and yaw to the character. The hook only adds the mouse deltas to those same
// accumulators before the original update runs; nothing is written to the character.
typedef void (SYSV *PFN_tps_update)(void* env);
typedef bool (SYSV *PFN_only_camera)(void* env);
static void** g_game_env_ptr = nullptr;
static uint8_t* g_game_paused_ptr = nullptr;
static int32_t* g_inverse_look_x = nullptr;   // Game3DEnvironment::inverseLookX / inverseLookY (same flips as touch)
static int32_t* g_inverse_look_y = nullptr;
// G6.2 native settings: Game3DEnvironment::sensitivity, the float behind CONTROLS > SENSITIVITY in the game's own Options
// (slider 0.25..4, default 1, saved in the player profile). Mouse direct look = kMouseLookBase * sensitivity (rad/px).
static float* g_native_sens = nullptr;
static const float kMouseLookBase = 0.005f;
static PFN_tps_update g_orig_tps_update = nullptr;

// G6.4: PC game commands, dispatched here on the game thread (inside the Environment::update hook) to the original
// Controls handlers. No HUD coordinates. Instance: Game::controls; hero model: Controls+0x930 (CWModel: +0x1370 aiming,
// +0x1374 cover state); tactical command mode: env+0xa98 (toggled by Controls::onCommand).
typedef void (SYSV *PFN_handler)(void* self, void* ev);
typedef bool (SYSV *PFN_bool_this)(void* self);
static void** g_controls_ptr = nullptr;                // Game::controls
static PFN_handler h_reload = nullptr, h_fast_reload = nullptr, h_run = nullptr, h_take_cover = nullptr, h_aim = nullptr,
                   h_aim_press = nullptr, h_aim_release = nullptr, h_command = nullptr, h_pause_tap = nullptr, h_auto_play = nullptr, h_squad_melee_btn = nullptr, h_game_speed = nullptr;
static bool g_profile_is_new = false;
void platform_set_autobattle_active(bool on);
static PFN_bool_this h_is_reloading = nullptr;
typedef bool (SYSV* PFN_is_win_open)(void*, bool);
static PFN_is_win_open h_is_win_open = nullptr;
static void** g_app_ptr = nullptr;
static bool g_aim_hold = false;                         // slot 0xc60 of the Controls vtable is Controls::onAim (checked)
typedef void (SYSV *PFN_turn_around)(void* env, void* ev);
static PFN_turn_around g_orig_turn_around = nullptr;    // set by install_quick_turn_guard
// G6.5 ---------------------------------------------------------------------------------------------------------------
// Game::ammoData is a libc++ std::map<int, AmmoData*>: +0 begin node, +8 end node (its left = root), +0x10 size;
// node: +0 left, +8 right, +0x10 parent, key +0x20, value +0x28. AmmoData: +0x2c max, +0x30 count; vtable slot 0x280 =
// AmmoData::canUse (count > 0, or max <= 0 = unlimited), the check Controls::onAmmoSelect makes before writing.
static uint8_t* g_ammo_map = nullptr;
static int32_t* g_sel_ammo = nullptr;
static int32_t* g_start_sel_count = nullptr;
static PFN_handler h_melee_crit = nullptr, h_melee_block = nullptr;
#ifdef G161
static PFN_handler h_shield = nullptr, h_drop_shield = nullptr;   // G16.1: original handlers of the two shield buttons
#endif
static uint8_t* map_next(uint8_t* n) {
    uint8_t* r = *(uint8_t**)(n + 8);
    if (r) { while (*(uint8_t**)r) r = *(uint8_t**)r; return r; }
    for (;;) { uint8_t* par = *(uint8_t**)(n + 0x10); if (*(uint8_t**)par == n) return par; n = par; }
}
struct AmmoEntry { int key; uint8_t* data; };
static std::vector<AmmoEntry> ammo_entries() {   // the map in key order, restricted to 500..503 like AmmoWindow's buttons
    std::vector<AmmoEntry> v;
    if (!g_ammo_map) return v;
    uint8_t* end = g_ammo_map + 8; size_t size = *(size_t*)(g_ammo_map + 0x10);
    uint8_t* n = *(uint8_t**)g_ammo_map;
    for (size_t i = 0; n && n != end && i < size + 1; ++i, n = map_next(n)) {
        int key = *(int32_t*)(n + 0x20);
        if (key >= 500 && key <= 503) v.push_back({key, *(uint8_t**)(n + 0x28)});
    }
    return v;
}
static bool ammo_can_use(uint8_t* a) { return a && ((bool (SYSV *)(void*))((*(void***)a)[0x280 / 8]))(a); }
static void log_ammo_map(const char* why) {
    size_t size = g_ammo_map ? *(size_t*)(g_ammo_map + 0x10) : 0;
    std::string t;
    auto v = ammo_entries();
    for (size_t i = 0; i < v.size(); ++i) {
        char b[160]; uint8_t* a = v[i].data;
        snprintf(b, sizeof b, "%s[key %zu] type %d count=%d max=%d canUse=%d", i ? "; " : "", i + 1, v[i].key, a ? *(int32_t*)(a + 0x30) : -1,
                 a ? *(int32_t*)(a + 0x2c) : -1, (int)ammo_can_use(a));
        t += b;
    }
    slog("G6.5 ammo map (%s): %zu entries in Game::ammoData, %zu of type 500..503: %s; selected=%d startingSelectCount=%d", why, size, v.size(),
         t.c_str(), g_sel_ammo ? *g_sel_ammo : -1, g_start_sel_count ? *g_start_sel_count : -1);
}
static std::string lstr(const uint8_t* p);   // G6.6 (defined with the input actions)
#ifdef G1011
// G10.1.1: HUD pointers kept by the loader across frames (hidden touch controls, ammo icon Controls, G9.3f label state)
// belong to one Controls object, i.e. one battle. The game's Controls::~Controls (image+0xeeb8f0) is hooked in memory and
// only bumps a generation counter; the game thread compares generations before every use and drops the old pointers
// without touching them. Second barrier: the remaining reads go through ReadProcessMemory, which returns an error instead
// of raising an access violation (mingw has no __try); a failed read is logged and the frame goes on.
#include <atomic>
static std::atomic<unsigned> g_ctl_gen{1};      // +1 when the game destroys the battle Controls
static std::atomic<unsigned> g_ctl_dtors{0};
#ifdef G94B
unsigned g94_battle_generation() { return g_ctl_gen.load(); }   // G9.4b: tech points video, one per battle
#endif
static unsigned g_icon_gen = 0;                 // generation g_ctl_for_icon belongs to
static long long g_hud_stale = 0, g_hud_faults = 0, g_hud_drops = 0;
static bool safe_read(const void* p, void* out, size_t n) {
    SIZE_T got = 0;
    return p && ReadProcessMemory(GetCurrentProcess(), p, out, n, &got) && got == n;
}
static void hud_fault(const char* where, const void* p) {   // the second barrier caught a bad read: log and go on
    if (g_hud_faults++ < 20) slog("G10.1.1 HUD guard: unreadable memory in %s at %p -> skipped, game goes on (#%lld)", where, p, g_hud_faults);
}
#endif
static void* g_ctl_for_icon = nullptr;
static int g_icon_type = -1;
static float g_icon_ref = 0;   // size of the original HUD icon ("icon_ammo", scale 1.0): new icons are fitted to it
static float icon_size(void* btn, float* w = nullptr, float* h = nullptr) {
    uint8_t* sp = *(uint8_t**)((uint8_t*)btn + 0x740); if (!sp) return 0;
    float ww = *(float*)(sp + 0x2bc), hh = *(float*)(sp + 0x2c0); if (w) *w = ww; if (h) *h = hh;
    return ww > hh ? ww : hh;
}
static void update_ammo_icon(int type, const char* why) {
    uint8_t* c = (uint8_t*)g_ctl_for_icon; if (!c) return;
#ifdef G1011
    if (g_icon_gen != g_ctl_gen.load() || !g_controls_ptr || *g_controls_ptr != c) return;   // Controls of an older battle
#endif
    void* btn = *(void**)(c + 0xa28); if (!btn) return;
    uint8_t* data = nullptr; for (auto& e : ammo_entries()) if (e.key == type) data = e.data;
    if (!data) { slog("G6.6 ammo icon: type %d not in Game::ammoData", type); return; }
    std::string name = lstr(data + 0x98);
    if (name.empty()) { slog("G6.6 ammo icon: type %d has no icon name (AmmoData+0x98)", type); return; }
    auto set_icon = (void (SYSV *)(void*, const void*, float))((*(void***)btn)[0xaf0 / 8]);   // Button::setIcon(name, scale)
    set_icon(btn, data + 0x98, 1.0f);
    float w = 0, h = 0, m = icon_size(btn, &w, &h), sc = 1.0f;
    if (g_icon_ref > 0 && m > g_icon_ref) { sc = g_icon_ref / m; set_icon(btn, data + 0x98, sc); }
    g_icon_type = type;
    slog("G6.6 ammo icon: HUD ammo button (Controls+0xa28) -> '%s' (type %d, %s); icon %.0fx%.0f, scale %.3f (fits the original %.0f)",
         name.c_str(), type, why, w, h, sc, g_icon_ref);
}
static void watch_ammo_counts() {   // proof of the type used by a shot: which count changes
    static int s_prev[4] = {-999, -999, -999, -999}; static int s_sel_prev = -999;
    auto v = ammo_entries();
    for (auto& e : v) {
        int i = e.key - 500, n = e.data ? *(int32_t*)(e.data + 0x30) : -1;
        if (s_prev[i] != -999 && n != s_prev[i]) slog("G6.5 ammo count: type %d %d -> %d (selected=%d)", e.key, s_prev[i], n, *g_sel_ammo);
        s_prev[i] = n;
    }
    if (*g_sel_ammo != s_sel_prev) { slog("G6.5 Player::selectedAmmoType %d -> %d", s_sel_prev, *g_sel_ammo); s_sel_prev = *g_sel_ammo; }
    if (*g_sel_ammo != g_icon_type) update_ammo_icon(*g_sel_ammo, "selected type changed");
}
// sabre QTE prompts: Controls+0xb28 (critical, shown by Controls::showMeleeCritical) and +0xb40 (block, showMeleeBlock);
// visible = alpha (+0x2b8) > 0. The original handlers queue action 0xd0 / 0xd1 even with no prompt, so the gate is here.
static uint8_t* g_qte_answered[2] = {nullptr, nullptr};
static void watch_qte(uint8_t* c) {
    static uint8_t* s_prompt[2] = {nullptr, nullptr}; static bool s_vis[2] = {false, false};
    static const char* nm[2] = {"critical", "block"};
    for (int i = 0; i < 2; ++i) {
        uint8_t* p = *(uint8_t**)(c + (i ? 0xb40 : 0xb28));
        bool vis = p && *(float*)(p + 0x2b8) > 0.001f;
        if (p != s_prompt[i] || vis != s_vis[i])
            slog("G6.5 sabre QTE %s prompt: %p -> %p, visible %d -> %d (alpha %.3f)", nm[i], (void*)s_prompt[i], (void*)p, (int)s_vis[i], (int)vis,
                 p ? *(float*)(p + 0x2b8) : -1.f);
        if (p != s_prompt[i]) g_qte_answered[i] = nullptr;
        s_prompt[i] = p; s_vis[i] = vis;
    }
}

// G6.6 ------------------------------------------------------------------------------------------------------------------
// Profile::inputActions: libc++ std::map<std::string, InputAction*> (node: key string +0x20, value +0x38). InputAction:
// +0 label, +0x18/+0x1c ints, +0x20 keyboard hot key, +0x24 game pad button, +0x60..+0x6c directional keys (up, down,
// left, right), +0x70..+0x73 flags (+0x73 = directional). AnalogStick::inputActionUpdated binds +0x20/+0x24 (event 0x765).
struct LStr { uint8_t b[24]; explicit LStr(const char* t) { memset(b, 0, sizeof b); size_t n = strlen(t); b[0] = (uint8_t)(n << 1); memcpy(b + 1, t, n); } };
static std::string lstr(const uint8_t* p) {
    if (!(p[0] & 1)) return std::string((const char*)p + 1, p[0] >> 1);
    return std::string(*(char* const*)(p + 0x10), *(const size_t*)(p + 8));
}
static uint8_t* g_input_actions = nullptr;
static void** g_profile_singleton = nullptr;
typedef void (SYSV *PFN_set_dir)(void*, const LStr*, int, int, int, int);
static PFN_set_dir h_set_dir = nullptr;
// G6.6 fire: the attack stick (TPSControls+0x948, GameAttackStick) driven on the game thread like its own key branch in
// AnalogStick::onInput: press = +0x935 pressed, +0x930 pointer 0, +0x938 1.0, +0x670 0, event 0x791; release = its
// releasePress (vtable slot 0xbd0, AnalogStick::releasePress) + event 0x792. The engine key event path is not used for
// fire: the stick only accepts a key press/release in the frame it was recorded, which a second thread cannot hit.
typedef void (SYSV *PFN_dispatch)(void*, int, void*);
static PFN_dispatch h_dispatch = nullptr;
static void* g_attack_stick_vt = nullptr;   // _ZTV15GameAttackStick + 0x10
static void* h_release_press = nullptr;
static uint8_t* input_action(const char* name) {
    if (!g_input_actions) return nullptr;
    uint8_t* end = g_input_actions + 8; size_t size = *(size_t*)(g_input_actions + 0x10);
    uint8_t* n = *(uint8_t**)g_input_actions;
    for (size_t i = 0; n && n != end && i < size + 1; ++i, n = map_next(n)) if (lstr(n + 0x20) == name) return *(uint8_t**)(n + 0x38);
    return nullptr;
}
static void dump_input_actions(const char* why) {
    if (!g_input_actions) return;
    uint8_t* end = g_input_actions + 8; size_t size = *(size_t*)(g_input_actions + 0x10);
    slog("G6.6 Profile::inputActions (%s): %zu actions", why, size);
    uint8_t* n = *(uint8_t**)g_input_actions;
    for (size_t i = 0; n && n != end && i < size + 1; ++i, n = map_next(n)) {
        uint8_t* a = *(uint8_t**)(n + 0x38);
        if (!a) { slog("  '%s' -> null", lstr(n + 0x20).c_str()); continue; }
        int32_t* v = (int32_t*)a;
        slog("  '%s' label='%s' i18=%d i1c=%d hotkey(+0x20)=%d pad(+0x24)=%d dir(+0x60..)=%d,%d,%d,%d flags=%d,%d,%d,%d,%d", lstr(n + 0x20).c_str(),
             lstr(a).c_str(), v[0x18 / 4], v[0x1c / 4], v[0x20 / 4], v[0x24 / 4], v[0x60 / 4], v[0x64 / 4], v[0x68 / 4], v[0x6c / 4],
             a[0x70], a[0x71], a[0x72], a[0x73], a[0x74]);
    }
}
static void engine_input_setup(void* env) {   // game thread, once per battle while the engine keyboard is on
    static void* s_done = nullptr;
    if (!platform_engine_keyboard_active() || s_done == env) return;
    s_done = env;
    uint8_t* mv = input_action("Move");
    if (mv && h_set_dir && g_profile_singleton && *g_profile_singleton) {
        int32_t* v = (int32_t*)mv;
        if (v[0x60 / 4] != 27 || v[0x64 / 4] != 23 || v[0x68 / 4] != 5 || v[0x6c / 4] != 8) {
            slog("G6.6 Move: Profile::setInputActionToDirectionalInput(\"Move\", W=27, S=23, A=5, D=8) (was %d,%d,%d,%d)", v[0x60 / 4], v[0x64 / 4], v[0x68 / 4], v[0x6c / 4]);
            LStr nm("Move"); h_set_dir(*g_profile_singleton, &nm, 27, 23, 5, 8);
        } else slog("G6.6 Move: already W,S,A,D");
    } else slog("G6.6 Move: input action %s (profile=%p) -> movement keys not bound", mv ? "found" : "NOT FOUND", g_profile_singleton ? *g_profile_singleton : nullptr);
    uint8_t* at = input_action("Attack");
    int hk = at ? *(int32_t*)(at + 0x20) : -1;
    slog("G6.6 Attack: input action %s, hot key %d", at ? "found" : "NOT FOUND", hk);
    (void)hk;
    dump_input_actions("after setup");
}

static void run_fire(uint8_t* c, bool hero_ctx) {   // game thread, every battle frame
    static bool s_ours = false; static void* s_stick_logged = nullptr; static long long s_n = 0;
    uint8_t* st = *(uint8_t**)(c + 0x948);
    if (!st || !h_dispatch || *(void**)st != g_attack_stick_vt) {
        if (st != s_stick_logged) { s_stick_logged = st; slog("G6.6 fire: TPSControls+0x948=%p is not a GameAttackStick (vptr %p) -> fire not driven", (void*)st, st ? *(void**)st : nullptr); }
        s_ours = false; return;
    }
    if (st != s_stick_logged) {
        s_stick_logged = st; s_ours = false;
        void* slot = (*(void***)st)[0xbd0 / 8];
        slog("G6.6 fire: attack stick %p (GameAttackStick), vtable slot 0xbd0=%p (%s)", (void*)st, slot, slot == h_release_press ? "AnalogStick::releasePress" : "UNEXPECTED");
    }
    const bool want = platform_fire_held() && hero_ctx && platform_engine_keyboard_active();
    const bool pressed = st[0x935] != 0;
    if (want && !pressed) {
        st[0x935] = 1; *(int32_t*)(st + 0x930) = 0; *(float*)(st + 0x938) = 1.0f; *(int32_t*)(st + 0x670) = 0;
        h_dispatch(st, 0x791, nullptr); s_ours = true;
        if (s_n++ < 200) slog("G6.6 fire: attack stick pressed (event 0x791)");
    } else if (!want && pressed && s_ours) {
        ((void (SYSV *)(void*))((*(void***)st)[0xbd0 / 8]))(st);
        h_dispatch(st, 0x792, nullptr); s_ours = false;
        if (s_n++ < 200) slog("G6.6 fire: attack stick released (releasePress + event 0x792); still pressed=%d", (int)st[0x935]);
    } else if (!pressed) s_ours = false;
}

// G6.7 HUD cleanup: in the PC mode (engine keyboard active) the touch-only controls are hidden with the game's own
// visibility counter (DisplayObject::decVisibility once on entering, incVisibility once on leaving), as
// Button::updateGamePadStatus does for a game pad. Health, ammo/reload, cover, reticle, top cluster and prompts stay.
typedef void (SYSV *PFN_vis)(void*);
static PFN_vis h_dec_vis = nullptr, h_inc_vis = nullptr;
struct HudItem { int off; const char* what; };
static const HudItem kHudHide[] = {
    {0x940, "move stick"}, {0x948, "fire stick"}, {0x9c8, "run button"}, {0x9f0, "run button 2"},
#ifndef G161   // G16.1: the armour shield button stays; the game itself shows it only for an armour with a shield
    {0x9d0, "shield button"},
#endif
    {0x9d8, "aim button"}, {0xa90, "command button"}, {0x980, "pause button"},   // icon_options.png, "pauseButton" in Controls::init
    {0xa98, "left target arrow"}, {0xaa0, "right target arrow"},   // G6.9: icon_next_target, "leftTargetBtn" and its mirror
};
static bool readable(const void* p, size_t n) {
    if (!p || ((uintptr_t)p & 7) || (uintptr_t)p < 0x10000) return false;
    MEMORY_BASIC_INFORMATION mi; if (!VirtualQuery(p, &mi, sizeof mi)) return false;
    if (mi.State != MEM_COMMIT || (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    return (uint8_t*)p + n <= (uint8_t*)mi.BaseAddress + mi.RegionSize;
}
static bool in_image(const void* p) { return p >= (void*)g_image.base && p < (void*)(g_image.base + g_image.size); }
static std::string class_of(void* p) {   // vtable[-1] = typeinfo, typeinfo+8 = mangled name
    if (!readable(p, 8)) return "?";
    uint8_t* vt = *(uint8_t**)p; if (!in_image(vt)) return "?";
    uint8_t* ti = *(uint8_t**)(vt - 8); if (!in_image(ti)) return "?";
    const char* nm = *(const char**)(ti + 8); if (!in_image(nm)) return "?";
    return nm;
}
static void hud_dump(uint8_t* c) {
    slog("G6.7 HUD dump: Controls %p fields 0x900..0xc80 (class, visibility counter +0x570, position +0x98/+0x9c)", (void*)c);
    for (int off = 0x900; off <= 0xc80; off += 8) {
        void* p = *(void**)(c + off); std::string cl = class_of(p);
        if (cl == "?") continue;
        uint8_t* o = (uint8_t*)p;
        slog("  +0x%03x %-24s vis=%d pos=(%.0f, %.0f)", off, cl.c_str(), *(int32_t*)(o + 0x570), *(float*)(o + 0x98), *(float*)(o + 0x9c));
    }
}
#ifdef G1011
struct HudHidden { void* p; const char* what; int off; void* vt; };   // + Controls field and vtable seen when hidden
#else
struct HudHidden { void* p; const char* what; };   // each one carries exactly one decVisibility of this loader
#endif
static std::vector<HudHidden> g_hud_hidden;
static bool g_hud_applied = false;
static bool g_ab_arrows_shown = false;
static void* g_hud_ctl = nullptr;
#ifdef G1011
static unsigned g_hud_gen = 0;   // generation of the Controls the hidden list belongs to
// the whole list belongs to the Controls the game uses now and that Controls was not destroyed since it was filled
static bool hud_list_live() {
    return g_hud_applied && g_controls_ptr && *g_controls_ptr == g_hud_ctl && g_hud_gen == g_ctl_gen.load();
}
// this entry is still the object the current Controls holds at the same field, with the same vtable
static bool hud_entry_live(const HudHidden& h) {
    void* cur = nullptr; void* vt = nullptr;
    if (!safe_read((uint8_t*)g_hud_ctl + h.off, &cur, 8)) { hud_fault("Controls field", (uint8_t*)g_hud_ctl + h.off); return false; }
    if (cur != h.p) return false;
    if (!safe_read(h.p, &vt, 8)) { hud_fault("hidden control", h.p); return false; }
    return vt == h.vt;
}
// drop the list WITHOUT touching the objects (they belong to a destroyed or replaced Controls)
static void hud_drop(const char* why) {
    if (g_hud_hidden.empty() && !g_hud_applied) return;
    ++g_hud_drops;
    slog("G10.1.1 HUD: hidden list dropped without touching the objects (%s): %zu entries of Controls %p (generation %u, now %u)",
         why, g_hud_hidden.size(), g_hud_ctl, g_hud_gen, g_ctl_gen.load());
    g_hud_hidden.clear(); g_hud_applied = false; g_ab_arrows_shown = false;
}
#endif
#ifdef G93E
// G9.3e: is a touch control hidden by G6.7 at this HUD position (a tutorial cue's Vec2) or is this object one of them?
// Game thread only; only while the hidden set belongs to the current Controls (the objects are alive).
const char* g93e_hidden_hud_at(float x, float y, const void* obj) {
#ifdef G1011
    if (!hud_list_live()) return nullptr;
#else
    if (!g_hud_applied || !g_controls_ptr || *g_controls_ptr != g_hud_ctl) return nullptr;
#endif
    for (auto& h : g_hud_hidden) {
        if (obj && h.p == obj) return h.what;
#ifdef G1011
        float hx = 0, hy = 0;
        if (obj || !hud_entry_live(h) || !safe_read((uint8_t*)h.p + 0x98, &hx, 4) || !safe_read((uint8_t*)h.p + 0x9c, &hy, 4)) continue;
#else
        if (obj || !readable(h.p, 0xa0)) continue;
        float hx = *(float*)((uint8_t*)h.p + 0x98), hy = *(float*)((uint8_t*)h.p + 0x9c);
#endif
        if (hx == 0 && hy == 0) continue;   // move stick: no fixed position
        if (hx - x < 3.f && x - hx < 3.f && hy - y < 3.f && y - hy < 3.f) return h.what;
    }
    return nullptr;
}
#endif
// Controls::update writes the visibility of run/shield/aim/fire with an absolute DisplayObject::setVisibility every frame
// (return addresses +0xef7833 and +0xef7976 seen at run time), which wiped the decrement. Only for calls that come from
// inside Controls::update and only for the hidden objects, the value the game asks for is stored minus our decrement.
typedef void (SYSV *PFN_set_vis)(void*, int);
static PFN_set_vis o_set_vis = nullptr;
static uint64_t g_cu_begin = 0, g_cu_end = 0;
static long long g_vis_adjusted = 0, g_vis_shown = 0, g_vis_frames = 0;
static void SYSV hook_set_vis(void* p, int v) {
    const uint64_t ret = (uint64_t)__builtin_return_address(0);
#ifdef G1011
    if (ret >= g_cu_begin && ret < g_cu_end && hud_list_live())   // pointer comparison only, never a read
#else
    if (g_hud_applied && ret >= g_cu_begin && ret < g_cu_end && g_controls_ptr && *g_controls_ptr == g_hud_ctl)
#endif
        for (auto& h : g_hud_hidden) if (h.p == p) { --v; ++g_vis_adjusted; break; }
    o_set_vis(p, v);
}
static void install_set_vis_hook() {   // import slot of DisplayObject::setVisibility (memory only)
    uint8_t* st = (uint8_t*)g_image.base + 0x151aa10; void* f = (void*)find_symbol("_ZN13DisplayObject13setVisibilityEi");
    uint64_t cu = find_symbol("_ZN8Controls6updateEv");
    void** slot = (st[0] == 0xFF && st[1] == 0x25) ? (void**)(st + 6 + *(int32_t*)(st + 2)) : nullptr;
    if (!slot || !f || !cu || *slot != f) { slog("G6.7 HUD: setVisibility import slot not matched -> HUD not hidden"); return; }
    g_cu_begin = cu; g_cu_end = cu + 0x721f; o_set_vis = (PFN_set_vis)f;
    DWORD old; VirtualProtect(slot, 8, PAGE_READWRITE, &old); *slot = (void*)&hook_set_vis; VirtualProtect(slot, 8, old, &old);
    slog("G6.7 HUD: setVisibility import slot hooked (calls from Controls::update only)");
}
#ifdef G1011
// G10.1.1: Controls::~Controls (base destructor D2, image+0xeeb8f0; every subclass destructor and Controls::D0 reach it
// through its PLT entry). The hook only counts and bumps the generation; the game thread drops the old pointers.
// Prologue (18 bytes, verified): push r15; push r14; push r12; push rbx; push rax; mov r14,rdi (11 bytes) then
// mov rax,[rip+GOT 0x16e2598] (7 bytes, RIP-relative): the bridge replays it as movabs rax,[absolute GOT address].
typedef void (SYSV *PFN_ctl_dtor)(void*);
static PFN_ctl_dtor o_ctl_dtor = nullptr;
static SYSV void h_ctl_dtor(void* self) {
    const unsigned n = ++g_ctl_dtors;
    const bool battle = self == g_hud_ctl || self == g_ctl_for_icon;
    unsigned gen = g_ctl_gen.load();
    if (battle) gen = ++g_ctl_gen;
    if (battle || n <= 20) slog("G10.1.1 Controls::~Controls %p (%s) #%u -> %s, generation %u", self, class_of(self).c_str(), n,
                                battle ? "battle HUD pointers invalidated" : "not the battle Controls", gen);
    o_ctl_dtor(self);
}
static void install_ctl_dtor_hook() {
    static const uint8_t expect[18] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x53, 0x50, 0x49, 0x89, 0xFE, 0x48, 0x8B, 0x05, 0x96, 0x6C, 0x7F, 0x00};
    uint8_t* t = (uint8_t*)g_image.base + 0xeeb8f0;
    if ((uint64_t)find_symbol("_ZN8ControlsD2Ev") != (uint64_t)t || memcmp(t, expect, sizeof expect) != 0) {
        slog("G10.1.1 Controls::~Controls: prologue/symbol mismatch -> NOT hooked (the per-entry checks and the guarded reads remain)"); return;
    }
    uint8_t* br = (uint8_t*)VirtualAlloc(nullptr, 64, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!br) { slog("G10.1.1 Controls::~Controls: no bridge memory -> NOT hooked"); return; }
    size_t k = 0;
    memcpy(br, t, 11); k = 11;                                            // the five pushes and mov r14,rdi
    uint64_t got = (uint64_t)t + 18 + 0x7f6c96;                           // RIP after the mov + displacement = image+0x16e2598
    br[k++] = 0x48; br[k++] = 0xA1; memcpy(br + k, &got, 8); k += 8;      // movabs rax,[got]
    br[k++] = 0xFF; br[k++] = 0x25; memset(br + k, 0, 4); k += 4;         // jmp [rip+0] -> image+0xeeb902
    uint64_t back = (uint64_t)t + 18; memcpy(br + k, &back, 8); k += 8;
    FlushInstructionCache(GetCurrentProcess(), br, 64);
    uint8_t j[18]; j[0] = 0xFF; j[1] = 0x25; memset(j + 2, 0, 4);
    uint64_t h = (uint64_t)&h_ctl_dtor; memcpy(j + 6, &h, 8); memset(j + 14, 0x90, 4);
    DWORD old; VirtualProtect(t, 18, PAGE_EXECUTE_READWRITE, &old); memcpy(t, j, 18); VirtualProtect(t, 18, old, &old);
    FlushInstructionCache(GetCurrentProcess(), t, 18);
    o_ctl_dtor = (PFN_ctl_dtor)br;
    slog("G10.1.1 Controls::~Controls hooked at image+0xeeb8f0 (memory only; GOT 0x%llx replayed absolute)", (unsigned long long)(got - (uint64_t)g_image.base));
}
static void run_hud(uint8_t* c, void* env) {   // game thread, every battle frame (G10.1.1 version)
    static void* s_env = nullptr; static unsigned s_gen = 0;
    const unsigned gen = g_ctl_gen.load();
    // start of a battle (or end of the previous one not yet seen): the list of another Controls is dropped untouched
    if (!g_hud_hidden.empty() || g_hud_applied) {
        if (g_hud_gen != gen) hud_drop("the battle Controls was destroyed (end of battle)");
        else if (c != g_hud_ctl) hud_drop("another Controls object is in use");
    }
    if (env != s_env || gen != s_gen) {   // new battle (address reuse included: the generation changes)
        s_env = env; s_gen = gen; hud_dump(c);
        slog("G6.9 target arrows: Controls vtable slot 0xca0 (their tap handler) = %s+0x%llx", in_image((*(void***)c)[0xca0 / 8]) ? "game" : "other",
             (unsigned long long)((uint64_t)(*(void***)c)[0xca0 / 8] - (uint64_t)g_image.base));
        slog("G10.1.1 HUD: battle start: Controls %p env %p generation %u", (void*)c, env, gen);
        g_hud_ctl = c; g_hud_gen = gen;
    }
    if (!h_dec_vis || !h_inc_vis || !o_set_vis) return;
    const bool want = platform_engine_keyboard_active();
    if (want == g_hud_applied) {
        if (g_hud_applied && hud_list_live()) {
            uint8_t* h0 = *(uint8_t**)(c + 0x930);
            uint8_t* mv = (h0 && readable(h0 + 0x13e8, 8)) ? *(uint8_t**)(h0 + 0x13e8) : nullptr;
            bool ab_on = (mv && readable(mv, 0x6ae)) ? (*(uint8_t*)(mv + 0x6ad) != 0) : false;
            if (ab_on != g_ab_arrows_shown) {
                for (auto& h : g_hud_hidden) {
                    if ((h.off == 0xa98 || h.off == 0xaa0) && hud_entry_live(h)) {
                        if (ab_on) h_inc_vis(h.p); else h_dec_vis(h.p);
                    }
                }
                g_ab_arrows_shown = ab_on;
                slog("G13.6d auto_battle %s: view arrows 0xa98/0xaa0 %s", ab_on ? "ON" : "OFF", ab_on ? "restored" : "hidden again");
            }
        }
        return;
    }
    std::string list;
    if (want) {
        g_hud_ctl = c; g_hud_gen = gen;
        for (auto& it : kHudHide) {
            void* p = *(void**)(c + it.off); std::string cl = class_of(p);
            if (cl == "?") { list += std::string(" ") + it.what + "=absent"; continue; }
            h_dec_vis(p); g_hud_hidden.push_back({p, it.what, it.off, *(void**)p});
            int32_t v = 0; if (!safe_read((uint8_t*)p + 0x570, &v, 4)) hud_fault("hide", p);
            char b[96]; snprintf(b, sizeof b, " %s(%s)->%d", it.what, cl.c_str(), v); list += b;
        }
        g_hud_applied = true;
    } else {
        g_hud_applied = false;
        for (auto& h : g_hud_hidden) {
            if (!hud_entry_live(h)) { list += std::string(" ") + h.what + "=gone(not touched)"; continue; }
            if (g_ab_arrows_shown && (h.off == 0xa98 || h.off == 0xaa0)) {
                char b[80]; snprintf(b, sizeof b, " %s(already shown)", h.what); list += b; continue;
            }
            h_inc_vis(h.p);
            int32_t v = 0; if (!safe_read((uint8_t*)h.p + 0x570, &v, 4)) hud_fault("show", h.p);
            char b[80]; snprintf(b, sizeof b, " %s->%d", h.what, v); list += b;
        }
        g_hud_hidden.clear();
        g_ab_arrows_shown = false;
    }
    slog("G6.7 HUD: PC mode %s (one %s each):%s", want ? "-> touch controls hidden" : "off -> touch controls back", want ? "decVisibility" : "incVisibility", list.c_str());
}
#else
static void run_hud(uint8_t* c, void* env) {   // game thread, every battle frame
    static void* s_env = nullptr;
    if (env != s_env) {   // new battle: dump; objects of a different Controls instance are gone
        s_env = env; hud_dump(c);
        slog("G6.9 target arrows: Controls vtable slot 0xca0 (their tap handler) = %s+0x%llx", in_image((*(void***)c)[0xca0 / 8]) ? "game" : "other",
             (unsigned long long)((uint64_t)(*(void***)c)[0xca0 / 8] - (uint64_t)g_image.base));
        if (c != g_hud_ctl) {
            if (!g_hud_hidden.empty()) slog("G6.7 HUD: new Controls %p, %zu hidden objects of the old one dropped", (void*)c, g_hud_hidden.size());
            g_hud_hidden.clear(); g_hud_applied = false; g_ab_arrows_shown = false;
        }
        g_hud_ctl = c;
    }
    if (!h_dec_vis || !h_inc_vis || !o_set_vis) return;
    const bool want = platform_engine_keyboard_active();
    if (want == g_hud_applied) {
        if (g_hud_applied && hud_list_live()) {
            uint8_t* h0 = *(uint8_t**)(c + 0x930);
            uint8_t* mv = (h0 && readable(h0 + 0x13e8, 8)) ? *(uint8_t**)(h0 + 0x13e8) : nullptr;
            bool ab_on = (mv && readable(mv, 0x6ae)) ? (*(uint8_t*)(mv + 0x6ad) != 0) : false;
            if (ab_on != g_ab_arrows_shown) {
                for (auto& h : g_hud_hidden) {
                    if ((h.off == 0xa98 || h.off == 0xaa0) && hud_entry_live(h)) {
                        if (ab_on) h_inc_vis(h.p); else h_dec_vis(h.p);
                    }
                }
                g_ab_arrows_shown = ab_on;
                slog("G13.6d auto_battle %s: view arrows 0xa98/0xaa0 %s", ab_on ? "ON" : "OFF", ab_on ? "restored" : "hidden again");
            }
        }
        return;
    }
    std::string list;
    if (want) {
        for (auto& it : kHudHide) {
            void* p = *(void**)(c + it.off); std::string cl = class_of(p);
            if (cl == "?") { list += std::string(" ") + it.what + "=absent"; continue; }
            h_dec_vis(p); g_hud_hidden.push_back({p, it.what});
            char b[96]; snprintf(b, sizeof b, " %s(%s)->%d", it.what, cl.c_str(), *(int32_t*)((uint8_t*)p + 0x570)); list += b;
        }
        g_hud_applied = true;
    } else {
        g_hud_applied = false;
        for (auto& h : g_hud_hidden) {
            h_inc_vis(h.p);
            char b[80]; snprintf(b, sizeof b, " %s->%d", h.what, *(int32_t*)((uint8_t*)h.p + 0x570)); list += b;
        }
        g_hud_hidden.clear();
    }
    slog("G6.7 HUD: PC mode %s (one %s each):%s", want ? "-> touch controls hidden" : "off -> touch controls back", want ? "decVisibility" : "incVisibility", list.c_str());
}
#endif
static void yaw_check() {   // read only: hero heading (env+0x8d0 -> +0xc4, degrees) when it moves more than 1 degree, at most 10 a second
    uint8_t* e = g_game_env_ptr ? (uint8_t*)*g_game_env_ptr : nullptr; uint8_t* h = e ? *(uint8_t**)(e + 0x8d0) : nullptr;
    if (!h) return;
    static float s_yaw = -9999; static ULONGLONG s_t = 0; float y = *(float*)(h + 0xc4); ULONGLONG now = GetTickCount64();
    if (now - s_t < 100 || (y - s_yaw < 1 && s_yaw - y < 1)) return;
    s_t = now; s_yaw = y; slog("G6.9 hero heading %.1f", y);
}
#ifdef G1011
static void hud_check() {   // measurement only, G10.1.1: never reads an object of a destroyed or replaced Controls
    if (g_hud_applied && g_hud_gen != g_ctl_gen.load()) { hud_drop("the battle Controls was destroyed (end of battle)"); return; }
    if (!hud_list_live()) return;
    ++g_vis_frames;
    for (auto& h : g_hud_hidden) {
        if (!hud_entry_live(h)) {
            if (g_hud_stale++ < 20) slog("G10.1.1 HUD check: %s %p is no longer held by Controls %p at +0x%x", h.what, h.p, g_hud_ctl, h.off);
            hud_drop("a hidden control is no longer held by the Controls"); return;
        }
        int32_t v = 0;
        if (!safe_read((uint8_t*)h.p + 0x570, &v, 4)) { hud_fault("check", h.p); continue; }
        if (v > 64 || v < -64) { if (g_hud_stale++ < 20) slog("G10.1.1 HUD check: %s implausible counter %d -> not used", h.what, v); continue; }
        if (v > 0 && g_vis_shown++ < 20) slog("G6.7 HUD check: %s visible again (counter %d)", h.what, v);
    }
    static ULONGLONG s_t = GetTickCount64(); ULONGLONG now = GetTickCount64();
    if (now - s_t >= 5000) { s_t = now; slog("G6.7 HUD check: %lld frames hidden, %lld visible-again events, %lld setVisibility calls adjusted; G10.1.1: %lld stale, %lld guarded faults, %lld drops, %u Controls destroyed",
                                              g_vis_frames, g_vis_shown, g_vis_adjusted, g_hud_stale, g_hud_faults, g_hud_drops, g_ctl_dtors.load()); }
}
#else
static void hud_check() {   // measurement only: right after Environment::update, is any hidden control visible?
    if (!g_hud_applied || !g_controls_ptr || *g_controls_ptr != g_hud_ctl) return;
    ++g_vis_frames;
    for (auto& h : g_hud_hidden) if (*(int32_t*)((uint8_t*)h.p + 0x570) > 0 && g_vis_shown++ < 20)
        slog("G6.7 HUD check: %s visible again (counter %d)", h.what, *(int32_t*)((uint8_t*)h.p + 0x570));
    static ULONGLONG s_t = GetTickCount64(); ULONGLONG now = GetTickCount64();
    if (now - s_t >= 5000) { s_t = now; slog("G6.7 HUD check: %lld frames hidden, %lld visible-again events, %lld setVisibility calls adjusted", g_vis_frames, g_vis_shown, g_vis_adjusted); }
}
#endif

static bool resolve_pc_commands() {
    g_controls_ptr = (void**)find_symbol("_ZN4Game8controlsE");
    h_reload = (PFN_handler)find_symbol("_ZN8Controls14onReloadWeaponEP5Event");
    h_fast_reload = (PFN_handler)find_symbol("_ZN8Controls12onFastReloadEP5Event");
    h_is_reloading = (PFN_bool_this)find_symbol("_ZN8Controls26playerCharacterIsReloadingEv");
    h_is_win_open = (PFN_is_win_open)find_symbol("_ZN17OriginApplication12isWindowOpenEb");
    g_app_ptr = *(void***)(g_image.base + 0x16d7ad0);
    h_run = (PFN_handler)find_symbol("_ZN8Controls5onRunEP5Event");
    h_take_cover = (PFN_handler)find_symbol("_ZN8Controls11onTakeCoverEP5Event");
    h_aim = (PFN_handler)find_symbol("_ZN8Controls5onAimEP5Event");
    h_aim_press = (PFN_handler)find_symbol("_ZN8Controls10onAimPressEP5Event");
    h_aim_release = (PFN_handler)find_symbol("_ZN8Controls12onAimReleaseEP5Event");
    h_command = (PFN_handler)find_symbol("_ZN8Controls9onCommandEP5Event");
    h_pause_tap = (PFN_handler)find_symbol("_ZN14Game3DControls16onPauseButtonTapEP5Event");
    h_auto_play = (PFN_handler)find_symbol("_ZN8Controls10onAutoPlayEP5Event");
    h_game_speed = (PFN_handler)find_symbol("_ZN8Controls11onGameSpeedEP5Event");
    h_squad_melee_btn = (PFN_handler)find_symbol("_ZN5Squad13onMeleeButtonEP5Event");
    // G6.5: direct ammo (Game::ammoData, the two globals AmmoWindow::onAmmoSelect writes) and the sabre QTE handlers
    g_ammo_map = (uint8_t*)find_symbol("_ZN4Game8ammoDataE");
    g_sel_ammo = (int32_t*)find_symbol("_ZN6Player16selectedAmmoTypeE");
    g_start_sel_count = (int32_t*)find_symbol("_ZN8AmmoData19startingSelectCountE");
    h_melee_crit = (PFN_handler)find_symbol("_ZN8Controls15onMeleeCriticalEP5Event");
    h_melee_block = (PFN_handler)find_symbol("_ZN8Controls12onMeleeBlockEP5Event");
#ifdef G161
    h_shield = (PFN_handler)find_symbol("_ZN8Controls8onShieldEP5Event");
    h_drop_shield = (PFN_handler)find_symbol("_ZN8Controls12onDropShieldEP5Event");
    slog("G16.1 shields: Controls::onShield=%p Controls::onDropShield=%p", (void*)h_shield, (void*)h_drop_shield);
#endif
    slog("G6.5 PC commands: Game::ammoData=%p Player::selectedAmmoType=%p AmmoData::startingSelectCount=%p onMeleeCritical=%p onMeleeBlock=%p",
         (void*)g_ammo_map, (void*)g_sel_ammo, (void*)g_start_sel_count, (void*)h_melee_crit, (void*)h_melee_block);
    // G6.6: the engine keyboard (via B)
    void* kb_avail = (void*)find_symbol("_ZN8Keyboard11isAvailableE");
    void* kb_down = (void*)find_symbol("_ZN8Keyboard9onKeyDownEi");
    void* kb_up = (void*)find_symbol("_ZN8Keyboard7onKeyUpEi");
    g_input_actions = (uint8_t*)find_symbol("_ZN7Profile12inputActionsE");
    g_profile_singleton = (void**)find_symbol("_ZN7Profile9singletonE");
    h_dec_vis = (PFN_vis)find_symbol("_ZN13DisplayObject13decVisibilityEv");
    h_inc_vis = (PFN_vis)find_symbol("_ZN13DisplayObject13incVisibilityEv");
    h_dispatch = (PFN_dispatch)find_symbol("_ZN15EventDispatcher13dispatchEventEiPS_");
    h_release_press = (void*)find_symbol("_ZN11AnalogStick12releasePressEv");
    { uint8_t* vt = (uint8_t*)find_symbol("_ZTV15GameAttackStick"); g_attack_stick_vt = vt ? vt + 0x10 : nullptr; }
    slog("G6.6 fire: EventDispatcher::dispatchEvent=%p AnalogStick::releasePress=%p GameAttackStick vtable=%p", (void*)h_dispatch, h_release_press, g_attack_stick_vt);
    h_set_dir = (PFN_set_dir)find_symbol("_ZN7Profile32setInputActionToDirectionalInputERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEiiii");
    slog("G6.6 Profile::inputActions=%p Profile::singleton=%p setInputActionToDirectionalInput=%p", (void*)g_input_actions, (void*)g_profile_singleton, (void*)h_set_dir);
    if (kb_avail && kb_down && kb_up) platform_set_engine_keyboard(kb_down, kb_up, kb_avail);
    bool ok = g_controls_ptr && h_reload && h_fast_reload && h_is_reloading && h_run && h_take_cover && h_aim && h_aim_press &&
              h_aim_release && h_command && h_pause_tap && g_ammo_map && g_sel_ammo && g_start_sel_count && h_melee_crit && h_melee_block;
    slog("G6.4 PC commands: handlers %s (controls=%p reload=%p fast=%p reloading?=%p run=%p cover=%p aim=%p/%p/%p command=%p pause=%p)",
         ok ? "resolved" : "MISSING", (void*)g_controls_ptr, (void*)h_reload, (void*)h_fast_reload, (void*)h_is_reloading, (void*)h_run,
         (void*)h_take_cover, (void*)h_aim, (void*)h_aim_press, (void*)h_aim_release, (void*)h_command, (void*)h_pause_tap);
    return ok;
}
static void run_pc_commands(void* env, bool hero_ctx, bool env_alive) {
    static bool s_checked = false;
    void* ctl = g_controls_ptr ? *g_controls_ptr : nullptr;
    if (!ctl || !h_command) { while (platform_take_game_cmd() >= 0) {} return; }
    uint8_t* c = (uint8_t*)ctl;
    if (!s_checked) {
        s_checked = true;
        void* slot = (*(void***)ctl)[0xc60 / 8];
        g_aim_hold = slot == (void*)h_aim;
        slog("G6.4 PC commands: Controls=%p hero(Controls+0x930)=%p env+0x8d0=%p; vtable slot 0xc60=%p (%s) -> MOUSE2 %s",
             ctl, *(void**)(c + 0x930), *(void**)((uint8_t*)env + 0x8d0), slot, g_aim_hold ? "Controls::onAim" : "unknown",
             g_aim_hold ? "held: onAimPress on press, onAimRelease on release" : "toggles: onAim on press");
    }
    if (env_alive) {   // G6.5: ammo map once per battle, ammo counts and QTE prompts as they change
        static void* s_env_logged = nullptr;
#ifdef G1011
        static unsigned s_gen_logged = 0;   // address reuse: a new battle may get the same env and Controls addresses
        if (env != s_env_logged || g_ctl_gen.load() != s_gen_logged || c != g_ctl_for_icon) {
            s_gen_logged = g_ctl_gen.load(); g_icon_gen = s_gen_logged;
            { extern void g93f_forget(); g93f_forget(); }   // G9.3f label state of the old buttons: compare-only, but stale
#else
        if (env != s_env_logged) {
#endif
            s_env_logged = env; log_ammo_map("battle start"); dump_input_actions("battle start");
            g_ctl_for_icon = c; g_icon_type = -1;   // new battle: new HUD button, set its icon again
            { void* b = *(void**)(c + 0xa28); float w = 0, h = 0; g_icon_ref = b ? icon_size(b, &w, &h) : 0;
              slog("G6.6 ammo icon: original HUD icon %.0fx%.0f (reference size %.0f)", w, h, g_icon_ref); }
            std::string names; for (auto& e : ammo_entries()) names += std::to_string(e.key) + "='" + lstr(e.data + 0x98) + "' ";
            slog("G6.6 ammo icons (AmmoData+0x98): %s; HUD ammo button %p", names.c_str(), *(void**)(c + 0xa28));
        }
        engine_input_setup(env);
        run_fire(c, hero_ctx);
        hud_check(); yaw_check(); run_hud(c, env);   // G6.7
        watch_ammo_counts();
#ifdef G93F
        { extern void g93f_tick(uint8_t*); g93f_tick(c); }   // G9.3f: key label on the HUD ammo button
#endif
#ifdef G93F
        { extern void g93f_tick(uint8_t*); g93f_tick(c); }   // G9.3f: key label on the HUD ammo button
#endif
        watch_qte(c);
    }
    if (env_alive) {   // diagnostic: the hero's current cover object (automatic cover) as it changes
        static void* s_cover_prev = nullptr;
        uint8_t* h0 = *(uint8_t**)(c + 0x930);
        uint8_t* mv = h0 ? *(uint8_t**)(h0 + 0x13e8) : nullptr;
        void* co = mv ? *(void**)(mv + 0x7e0) : nullptr;
        if (co != s_cover_prev) { slog("G6.4 hero cover object %p -> %p", s_cover_prev, co); s_cover_prev = co; }
        bool ab_now = (mv && readable(mv, 0x6ae)) ? (*(uint8_t*)(mv + 0x6ad) != 0) : false;
        platform_set_autobattle_active(ab_now);
    } else {
        platform_set_autobattle_active(false);
    }
    int cmd;
    while ((cmd = platform_take_game_cmd()) >= 0) {
        const char* name = platform_game_cmd_name(cmd);
        uint8_t* hero = *(uint8_t**)(c + 0x930);
        bool is_cmd = cmd == 6, is_pause = cmd == 7, is_release = cmd == 5, is_qte = cmd == 12 || cmd == 13;
        bool win_open_now = (h_is_win_open && g_app_ptr && *g_app_ptr) ? h_is_win_open(*g_app_ptr, true) : false;
        uint8_t* mv_ab = (hero && readable(hero + 0x13e8, 8)) ? *(uint8_t**)(hero + 0x13e8) : nullptr;
        bool ab_on_now = (mv_ab && readable(mv_ab, 0x6ae)) ? (*(uint8_t*)(mv_ab + 0x6ad) != 0) : false;
        bool is_auto_battle = (cmd == 14 && *((uint8_t*)env + 0xa98) == 0 && !win_open_now);
        bool is_ab_ctrl = (cmd >= 16 && cmd <= 19 && ab_on_now && *((uint8_t*)env + 0xa98) == 0 && !win_open_now);
        if (!env_alive || !hero) { slog("G6.4 %s: ignored (no battle hero)", name); continue; }
        bool tut_fast_reload = false;
#ifdef G93E
        if (!hero_ctx && cmd == 0 && *((uint8_t*)env + 0xa98) == 0 && h_is_reloading(ctl)) {
            extern bool g93e_tut60_active();
            uint8_t* pr = *(uint8_t**)(c + 0xb58);
            if (!win_open_now && g93e_tut60_active() && pr && *(float*)(pr + 0x2b8) > 0.001f) tut_fast_reload = true;
        }
#endif
        if (!hero_ctx && !is_cmd && !is_release && !is_qte && !tut_fast_reload && !is_auto_battle && !is_ab_ctrl) { slog("G6.4 %s: ignored (hero not under control: paused or tactical mode)", name); continue; }
        int cover = *(int32_t*)(hero + 0x1374), aiming = *(int32_t*)(hero + 0x1370);
        uint8_t* mover = *(uint8_t**)(hero + 0x13e8);
        void* cover_obj = mover ? *(void**)(mover + 0x7e0) : nullptr;   // current cover (tryToJumpOverCurrentCover requires it)
        switch (cmd) {
        case 0: {   // reload: Controls::onReloadWeapon; during a reload with the timing prompt visible, Controls::onFastReload
            bool reloading = h_is_reloading(ctl);
            uint8_t* prompt = *(uint8_t**)(c + 0xb58);
            float alpha = prompt ? *(float*)(prompt + 0x2b8) : -1.f;
            if (!reloading) { slog("G6.4 reload: Controls::onReloadWeapon (not reloading)"); h_reload(ctl, nullptr); }
            else if (prompt && alpha > 0.001f) {
                slog("G6.4 reload: Controls::onFastReload (reloading, prompt alpha=%.3f%s)", alpha, tut_fast_reload ? ", tut60" : "");
                h_fast_reload(ctl, nullptr);
#ifdef G93E
                if (tut_fast_reload) { extern void g93e_clear_tut60(); g93e_clear_tut60(); }
#endif
            }
            else slog("G6.4 reload: ignored (reloading, fast-reload prompt not visible, alpha=%.3f)", alpha);
            break; }
        case 1: slog("G6.4 run: Controls::onRun"); h_run(ctl, nullptr); break;
        case 2: {   // Controls::onTakeCover only acts when the hero has the item/ability of data 23000 (CWModel slot 0x1468)
            void* item = ((void* (SYSV *)(void*, int))((*(void***)hero)[0x1468 / 8]))(hero, 23000);
            slog("G6.4 take_cover: Controls::onTakeCover (cover object=%p mode+0x1374=%d; data 23000 on the hero: %s)", cover_obj, cover,
                 item ? "present" : "ABSENT -> the original handler does nothing for this hero");
            h_take_cover(ctl, nullptr);
            break; }
        case 3:   // jump over cover: the original turnAround path (action 0x6e -> CWModel::tryToJumpOverCurrentCover(true),
                  // slot 0x15d0) with no event, only while the hero has a current cover object (its +0x13e8 controller, +0x7e0)
            if (cover_obj && g_orig_turn_around) { slog("G6.4 jump_cover: in cover (object=%p) -> original turnAround(env, null) -> action 0x6e", cover_obj); g_orig_turn_around(env, nullptr); }
            else slog("G6.4 jump_cover: ignored (no current cover object); the quick turn stays off in PC mode");
            break;
        case 4:
#ifdef G111D
            if (g_aim_hold) {
                if (!aiming) { slog("G6.4 aim_press (G11.1d force-aim): Controls::onAim (aiming before=%d)", aiming); h_aim(ctl, nullptr); }
                else { slog("G6.4 aim_press (G11.1d): already aiming"); }
            } else { slog("G6.4 aim_press: Controls::onAim toggle (aiming before=%d)", aiming); h_aim(ctl, nullptr); }
#else
            if (g_aim_hold) { slog("G6.4 aim_press: Controls::onAimPress (aiming before=%d)", aiming); h_aim_press(ctl, nullptr); }
            else { slog("G6.4 aim_press: Controls::onAim toggle (aiming before=%d)", aiming); h_aim(ctl, nullptr); }
#endif
            break;
        case 5:
            if (g_aim_hold) { slog("G6.4 aim_release: Controls::onAimRelease (aiming before=%d)", aiming); h_aim_release(ctl, nullptr); }
            break;
        case 6: slog("G6.4 command: Controls::onCommand (tactical mode before=%d)", (int)*((uint8_t*)env + 0xa98)); h_command(ctl, nullptr); break;
        case 7:
            if (is_pause) { slog("G6.4 pause: Game3DControls::onPauseButtonTap (action 0x70)"); h_pause_tap(ctl, nullptr); }
            break;
        case 8: case 9: case 10: case 11: {   // G6.5 ammo_1..4: n-th type of Game::ammoData, same writes as AmmoWindow::onAmmoSelect
            int n = cmd - 8 + 1;
            auto v = ammo_entries();
            if ((size_t)n > v.size()) { slog("G6.5 %s: refused (Game::ammoData has %zu types 500..503)", name, v.size()); log_ammo_map("refused"); break; }
            AmmoEntry e = v[n - 1];
            int count = e.data ? *(int32_t*)(e.data + 0x30) : -1, max = e.data ? *(int32_t*)(e.data + 0x2c) : -1;
            if (!ammo_can_use(e.data)) { slog("G6.5 %s: type %d refused (AmmoData::canUse false: count=%d max=%d); selection stays %d", name, e.key, count, max, *g_sel_ammo); break; }
            int before = *g_sel_ammo;
            *g_sel_ammo = e.key;
            *g_start_sel_count = count;
            slog("G6.5 %s: Player::selectedAmmoType %d -> %d, AmmoData::startingSelectCount = %d (count=%d max=%d; hero CWModel+0x1388=%d)",
                 name, before, e.key, count, count, max, *(int32_t*)(hero + 0x1388));
            break; }
        case 12: case 13: {   // G6.5 sabre QTE: the original handler, only while its prompt is visible, once per prompt
            int i = cmd - 12;
            uint8_t* p = *(uint8_t**)(c + (i ? 0xb40 : 0xb28));
            float alpha = p ? *(float*)(p + 0x2b8) : -1.f;
            if (!p || alpha <= 0.001f) { slog("G6.5 %s: ignored (no %s prompt visible, prompt=%p alpha=%.3f)", name, i ? "block" : "critical", (void*)p, alpha); break; }
            if (g_qte_answered[i] == p) { slog("G6.5 %s: ignored (this prompt was already answered)", name); break; }
            g_qte_answered[i] = p;
            slog("G6.5 %s: Controls::%s (prompt %p alpha=%.3f) -> action 0x%x", name, i ? "onMeleeBlock" : "onMeleeCritical", (void*)p, alpha, i ? 0xd1 : 0xd0);
            (i ? h_melee_block : h_melee_crit)(ctl, nullptr);
            break; }
        case 14: {
            void* ab_btn = *(void**)(c + 0xa08);
            if (!ab_btn || !readable(ab_btn, 8)) ab_btn = *(void**)(c + 0xa10);
            if (h_dispatch && ab_btn && readable(ab_btn, 8)) {
                slog("G13.6d auto_battle: dispatchEvent(btn=%p [0xa08], 0x793, btn) [ab_before=%d]", ab_btn, (int)ab_on_now);
                h_dispatch(ab_btn, 0x793, ab_btn);
            } else {
                slog("G6.4 auto_battle: Controls::onAutoPlay (fallback)");
                if (h_auto_play) h_auto_play(ctl, nullptr);
            }
            break; }
        case 15: {
#ifdef G93F
            extern void* g93f_melee_squad();
            void* sq = g93f_melee_squad();
            void* mbtn = (sq && readable(sq, 0x748)) ? *(void**)((uint8_t*)sq + 0x740) : nullptr;
            int32_t mvis = (mbtn && readable(mbtn, 0x574)) ? *(int32_t*)((uint8_t*)mbtn + 0x570) : 0;
            float malpha = (mbtn && readable(mbtn, 0x2bc)) ? *(float*)((uint8_t*)mbtn + 0x2b8) : -1.f;
            if (sq && mbtn && (mvis > 0 || malpha > 0.01f) && h_squad_melee_btn) {
                slog("G6.4 melee_engage: Squad::onMeleeButton(squad=%p, btn=%p, vis=%d, alpha=%.2f)", sq, mbtn, mvis, malpha);
                h_squad_melee_btn(sq, nullptr);
            } else {
                slog("G6.4 melee_engage: ignored (sq=%p btn=%p vis=%d alpha=%.2f)", sq, mbtn, mvis, malpha);
            }
#endif
            break; }
        case 16: case 17: case 18: {
            static const int kAbOff[3] = {0xa98, 0xaa0, 0xaa8};
            int off = kAbOff[cmd - 16];
            void* vb = *(void**)(c + off);
            if (h_dispatch && vb && readable(vb, 8)) {
                slog("G13.6d %s: dispatchEvent(btn=%p [Controls+0x%x], 0x793, btn)", name, vb, off);
                h_dispatch(vb, 0x793, vb);
            } else {
                slog("G13.6d %s: ignored (btn=%p at Controls+0x%x)", name, vb, off);
            }
            break; }
        case 19: {
            void* sb = *(void**)(c + 0xa30);
            if (h_dispatch && sb && readable(sb, 8)) {
                slog("G13.6d ab_speed: dispatchEvent(btn=%p [Controls+0xa30], 0x793, btn)", sb);
                h_dispatch(sb, 0x793, sb);
            } else if (h_game_speed) {
                slog("G13.6d ab_speed: Controls::onGameSpeed (fallback)");
                h_game_speed(ctl, nullptr);
            }
            break; }
#ifdef G161
        case 20:   // armour shield: the game toggles it, or shows its own message (no shield, broken)
            slog("G16.1 shield: Controls::onShield (raised before=%d, shield %.0f)", *(int32_t*)(hero + 0x136c), *(float*)(hero + 0x13a0));
            if (h_shield) h_shield(ctl, nullptr);
            break;
        case 21:   // Tesla Shield: the game does nothing without the item or during its cooldown
            slog("G16.1 tesla_shield: Controls::onDropShield");
            if (h_drop_shield) h_drop_shield(ctl, nullptr);
            break;
#endif
        }
    }
}

static void SYSV hook_tps_update(void* env) {
    static bool s_ctx_prev = false;
    static int s_why_prev = -1;
    static long long s_calls = 0;
    int32_t dx = platform_take_direct_look_dx();   // always taken: discarded when the context is not valid
    int32_t dy = platform_take_direct_look_dy();
    int why = 0;   // diagnostic bits: which condition failed (0 = valid)
    if (!env) why |= 1;
    if (!g_game_env_ptr || *g_game_env_ptr != env) why |= 2;
    if (g_game_paused_ptr && *g_game_paused_ptr != 0) why |= 4;
    if (!platform_pc_mode()) why |= 8;
    if (!g_inverse_look_x || !g_inverse_look_y || !g_native_sens) why |= 16;
    if (env && *(void**)((uint8_t*)env + 0x8d0) == nullptr) why |= 32;
    const bool env_alive = (why & (1 | 2 | 32)) == 0;
    const bool command_mode = env_alive && *((uint8_t*)env + 0xa98) != 0;   // G6.4: tactical mode (Controls::onCommand)
    if (command_mode) why |= 64;
    bool ctx = (why == 0);
    platform_set_direct_look_context(ctx);
    platform_set_battle_state(env_alive, command_mode);
    if (++s_calls == 1 || why != s_why_prev)
        slog("G6.2 direct look: update call #%lld env=%p Game::environment=%p paused=%d pc=%d player=%p why=0x%x",
             s_calls, env, g_game_env_ptr ? *g_game_env_ptr : nullptr, g_game_paused_ptr ? (int)*g_game_paused_ptr : -1,
             (int)platform_pc_mode(), env ? *(void**)((uint8_t*)env + 0x8d0) : nullptr, why);
    s_why_prev = why;
    if (ctx != s_ctx_prev) { slog("G6.2 direct look: battle context %s", ctx ? "ON" : "OFF"); s_ctx_prev = ctx; }
    if (ctx && (dx != 0 || dy != 0)) {
#ifdef G99F
        extern bool g99f_active();
        if (g99f_active()) { dx = 0; dy = 0; }
#endif
    }
    if (ctx && (dx != 0 || dy != 0)) {
        // G6.2 native settings (Options > CONTROLS): the only sources are the game's own globals, read every frame.
        // Sensitivity: kMouseLookBase rad/px times the native slider, both axes; the accumulators are in degrees.
        const float sens = *g_native_sens;
#ifdef G99D
        float aim_mul = 1.0f;
        int32_t aiming_now = 0;
        {
            void* hero = *(void**)((uint8_t*)env + 0x8d0);
            if (hero) aiming_now = *(int32_t*)((uint8_t*)hero + 0x1370);
            if (aiming_now != 0) { extern float g99d_aim_sens(); aim_mul = g99d_aim_sens(); }
        }
        const float k = kMouseLookBase * sens * aim_mul * 57.2957795f;
        static int s_aim_prev = -1; static float s_amul_prev = -1.f;
        if ((int)(aiming_now != 0) != s_aim_prev || aim_mul != s_amul_prev) {
            slog("G9.9d direct_look ADS: aiming=%d aim_mul=%.2fx effective_sens=%.3f", (int)(aiming_now != 0), aim_mul, sens * aim_mul);
            s_aim_prev = (int)(aiming_now != 0); s_amul_prev = aim_mul;
        }
#else
        const float k = kMouseLookBase * sens * 57.2957795f;
#endif
        // Yaw: same sign rule as the touch drag (+dx, flipped by the game's inverseLookX); unchanged.
        // Pitch: a positive pitch accumulator tilts the camera down. "Look: Inverse Y" OFF -> mouse up (dy < 0)
        // raises the camera (PC convention); ON -> mouse up lowers it. Applied once, here only.
        const bool inv_y = *g_inverse_look_y != 0;
        float yaw = (float)dx * k * (*g_inverse_look_x != 0 ? -1.f : 1.f);
        float pitch = (float)dy * k * (inv_y ? -1.f : 1.f);
        static float s_sens_prev = -1.f; static int s_inv_prev = -1;
        if (sens != s_sens_prev || (int)inv_y != s_inv_prev) {
            slog("G6.2 native settings in use: SENSITIVITY=%.3f (%.5f rad/px) LOOK: INVERSE Y=%s", sens, kMouseLookBase * sens, inv_y ? "ON" : "OFF");
            s_sens_prev = sens; s_inv_prev = (int)inv_y;
        }
        uint8_t* e = (uint8_t*)env;
        PFN_only_camera only_camera = (PFN_only_camera)((*(void***)env)[0xc00 / 8]);
        bool cam = only_camera(env);
        if (cam) { *(float*)(e + 0x9a4) += pitch; *(float*)(e + 0x9a8) += yaw; }
        else { *(float*)(e + 0x75c) += pitch; *(float*)(e + 0x760) += yaw; }
        platform_record_direct_look(dx, dy, yaw, pitch, cam);
    }
#ifdef G99F
    { extern bool g99f_active(); if (!g99f_active()) run_pc_commands(env, ctx, env_alive); }
#else
    run_pc_commands(env, ctx, env_alive);   // G6.4: PC commands on the game thread
#endif
    g_orig_tps_update(env);
#ifdef G171
    { extern void g171_tick(void*, bool); g171_tick(env, env_alive); }   // G17.1: machinima probe, trailer build only
#endif
#ifdef G111
    {
        extern void g111_tick(void* env, void* ctl, bool tac);
        void* ctl111 = g_controls_ptr ? *g_controls_ptr : nullptr;
        const bool tac_now = env_alive && *((uint8_t*)env + 0xa98) != 0;
        g111_tick(env, ctl111, tac_now);
#ifdef G111C_DIAG
        extern void g111c_on_frame(bool env_alive, bool tac_now);
        g111c_on_frame(env_alive, tac_now);
#endif
    }
#endif
    if (env_alive) hud_check();   // G6.7: measurement only
}

// G7.1c: the wait between frames. The only caller of Threads::sleepUSeconds is OSPlugin::gameThreadAndRenderThread
// (+0xcc6844); its import slot is redirected in memory to a wait that ends on time: Sleep for the bulk, a short spin for
// the last ~2 ms (Sleep alone rounds up to whole milliseconds and ends late: 34.4 ms instead of 33.3).
#ifdef G101
// G10.1: while the window is minimized and the game has already been told it is in the background (onStop delivered),
// the frame loop of the game thread waits here: no drawing to a minimized window. It goes on as soon as the window is
// restored (the restore lifecycle follows) or a quit is requested. The fixed 1/30 s logic step means no catch-up afterwards.
static std::atomic<bool> g_frame_hold{false};
static volatile LONG g_quit_req_g101 = 0;
static void frame_hold() {
    if (!g_frame_hold.load(std::memory_order_relaxed) || !platform_minimized() || g_quit_req_g101) return;
    ULONGLONG t0 = GetTickCount64(); slog("G10.1 frame loop HELD (window minimized, game in the background)");
    while (g_frame_hold.load(std::memory_order_relaxed) && platform_minimized() && !g_quit_req_g101) Sleep(50);
    slog("G10.1 frame loop released after %.1f s (%s)", (GetTickCount64() - t0) / 1000.0, g_quit_req_g101 ? "quit requested" : "window restored");
}
#endif
static void SYSV g71c_frame_wait(float us) {
#ifdef G101
    frame_hold();
#endif
    if (!(us > 0.0f)) return;
    if (us > 1000000.0f) us = 1000000.0f;
    LARGE_INTEGER f, t; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t);
    const long long end = t.QuadPart + (long long)((double)us * 1e-6 * (double)f.QuadPart);
    for (;;) {
        QueryPerformanceCounter(&t);
        const double left_ms = (double)(end - t.QuadPart) * 1000.0 / (double)f.QuadPart;
        if (left_ms <= 0.0) return;
        if (left_ms > 3.0) Sleep((DWORD)(left_ms - 2.0)); else YieldProcessor();
    }
}
static void install_frame_wait() {
    uint8_t* st = (uint8_t*)g_image.base + 0x1519380; void* fn = (void*)find_symbol("_ZN7Threads13sleepUSecondsEf");
    void** slot = (st[0] == 0xFF && st[1] == 0x25) ? (void**)(st + 6 + *(int32_t*)(st + 2)) : nullptr;
    if (!slot || !fn || *slot != fn) { slog("G7.1c frame wait: import slot not matched; the original sleep stays"); return; }
    DWORD old; VirtualProtect(slot, 8, PAGE_READWRITE, &old); *slot = (void*)&g71c_frame_wait; VirtualProtect(slot, 8, old, &old);
    slog("G7.1c frame wait: Threads::sleepUSeconds import slot redirected");
}

// G7.3: 60 fps through the game's own path. Player::load (+0xf3a033) asks setFps(60) when Player::highFpsSetting is not 0.
// The call returns to +0xf3a04f: there the setting is turned on and 60 is asked. Other callers are passed through unchanged.
typedef void (SYSV *PFN_set_fps)(int);
static PFN_set_fps o_set_fps = nullptr;
static int* g_high_fps = nullptr;
// G7.7: run/graphics.ini (--graphics-ini), read once at start: every key needs a restart.
static bool g_mem_real = false;   // device_memory: zero (the game sees 0 MB, as before) or real
static bool g_start_ultra = true; // start_quality: ultra or saved (G7.11; only with device_memory = real)
static int g_fps = 60;            // fps: 30 or 60
static int g_ini_w = 1280, g_ini_h = 720;
static void load_graphics_ini(const std::string& path) {
    FILE* f = fopen(path.c_str(), "r");
    if (!f) {
        f = fopen(path.c_str(), "w"); if (!f) { slog("G7.7 graphics: cannot write %s; defaults in use", path.c_str()); return; }
        fputs("# Noblemen loader - graphics. Every key is read at start: restart the game to apply a change.\n[graphics]\n"
              "# zero = simple lighting (the game is told 0 MB); real = the memory of this PC, deferred lighting\ndevice_memory = zero\n"
              "# only with device_memory = real. ultra = every start at LIGHTING High, RESOLUTION High, SHADOWS Ultra (the menu changes the session);\n"
              "# saved = the choices of the profile\nstart_quality = ultra\n"
              "# 30 or 60\nfps = 60\n# client area, WIDTHxHEIGHT (640x360 to 7680x4320)\nwindow_size = 1280x720\n", f);
        fclose(f); slog("G7.7 graphics: %s created with the defaults", path.c_str()); return;
    }
    char line[256];
    while (fgets(line, sizeof line, f)) {
        if (char* c = strpbrk(line, "#;")) *c = 0;
        char k[64], v[64], extra[2]; int got = sscanf(line, " %63[a-zA-Z_] = %63s %1s", k, v, extra);
        if (got < 2) continue;
        for (char* c = k; *c; ++c) *c = (char)tolower((unsigned char)*c);
        for (char* c = v; *c; ++c) *c = (char)tolower((unsigned char)*c);
        int w, h, n = 0; bool ok = got == 2;
        if (!strcmp(k, "device_memory")) { if (ok && !strcmp(v, "real")) g_mem_real = true; else if (ok && !strcmp(v, "zero")) g_mem_real = false; else ok = false; }
        else if (!strcmp(k, "start_quality")) { if (ok && !strcmp(v, "ultra")) g_start_ultra = true; else if (ok && !strcmp(v, "saved")) g_start_ultra = false; else ok = false; }
        else if (!strcmp(k, "fps")) { if (ok && !strcmp(v, "30")) g_fps = 30; else if (ok && !strcmp(v, "60")) g_fps = 60; else ok = false; }
        else if (!strcmp(k, "window_size")) { if (ok && sscanf(v, "%dx%d%n", &w, &h, &n) == 2 && !v[n] && w >= 640 && h >= 360 && w <= 7680 && h <= 4320) { g_ini_w = w; g_ini_h = h; } else ok = false; }
        else { slog("G7.7 graphics: unknown key '%s' ignored", k); continue; }
        if (!ok) slog("G7.7 graphics: invalid value '%s' for %s; the default stays", v, k);
    }
    fclose(f);
}

static void SYSV g73_set_fps(int fps) {
    const uint64_t ret = (uint64_t)__builtin_return_address(0) - (uint64_t)g_image.base; const int asked = fps;
    if (ret == 0xf3a04f && g_high_fps) { *g_high_fps = g_fps == 60; fps = g_fps; }
    o_set_fps(fps);
    slog("G7.3 setFps: asked %d by lib+0x%llx, set %d (highFpsSetting %d)", asked, (unsigned long long)ret, fps, g_high_fps ? *g_high_fps : -1);
}
// G7.3 RAM (G7.7: only with device_memory = real): OriginNativeActivity.getRAM() is MemoryInfo.totalMem / 1048576 (base.apk); only the call of AndroidOSPluginDevice
// (returns to +0xcf489e) is answered with the real RAM of the PC.
typedef int (SYSV *PFN_call_int)(void*);
static PFN_call_int o_call_int = nullptr;
static int SYSV g73_call_int(void* m) {
    int v = o_call_int(m);
    if ((uint64_t)__builtin_return_address(0) - (uint64_t)g_image.base == 0xcf489e) {
        MEMORYSTATUSEX ms{}; ms.dwLength = sizeof ms; GlobalMemoryStatusEx(&ms);
        const int mb = (int)(ms.ullTotalPhys / 1048576); slog("G7.3 RAM: getRAM %d -> %d MB", v, mb); v = mb;
    }
    return v;
}
// G7.12: closing the game with a changed OPTIONS list still open. ~GameOptionsList (run by ~OriginApplication) saves the profile when the objects
// that own cardExperience.* are already deleted: Object::getSaveString reads freed memory. Only that call (returns to +0x10e0650), only while exiting.
typedef bool (SYSV *PFN_save_profile)();
static PFN_save_profile o_save_profile = nullptr;
static const uint8_t* g_engine_exiting = nullptr;
static bool SYSV g712_save_profile() {
    if (*g_engine_exiting && (uint64_t)__builtin_return_address(0) - (uint64_t)g_image.base == 0x10e0650) { slog("G7.12 close: profile save of the open OPTIONS list skipped (the game is being destroyed)"); return false; }
    return o_save_profile();
}
static bool g73_slot(uint64_t stub, const char* sym, void* hook, void** orig) {   // import slot, memory only
    uint8_t* st = (uint8_t*)g_image.base + stub; void* f = (void*)find_symbol(sym);
    void** slot = (st[0] == 0xFF && st[1] == 0x25) ? (void**)(st + 6 + *(int32_t*)(st + 2)) : nullptr;
    if (!slot || !f || *slot != f) { slog("G7.3: import slot of %s not matched; unchanged", sym); return false; }
    *orig = f; DWORD old; VirtualProtect(slot, 8, PAGE_READWRITE, &old); *slot = hook; VirtualProtect(slot, 8, old, &old);
    slog("G7.3: import slot of %s redirected", sym); return true;
}
static void install_g73() {
    g_high_fps = (int*)find_symbol("_ZN6Player14highFpsSettingE");
    g_engine_exiting = (const uint8_t*)find_symbol("_ZN17OriginApplication13engineExitingE");
    if (g_engine_exiting) g73_slot(0x1520bd0, "_ZN7Profile11saveProfileEv", (void*)&g712_save_profile, (void**)&o_save_profile);   // G7.12
    g73_slot(0x1513cc0, "_ZN6Global6setFpsEi", (void*)&g73_set_fps, (void**)&o_set_fps);
    if (g_mem_real) g73_slot(0x151a720, "_ZN9JNIHelper13call_int_voidEP10_jmethodID", (void*)&g73_call_int, (void**)&o_call_int);
}

// G7.7 and G7.11 graphics options. SHADOWS: the RAM tests of the game decide (0 MB: only Off; real memory: every choice).
// SOFT SHADOWS is the "ssao" option: its On choice is disabled. start_quality = ultra: the start of each run is at the maximum.
// device_memory = zero: LIGHTING starts at Low each run (High has wrong colours there); the menu can raise it for the session.
typedef void (SYSV *PFN_gl_void)(void*);
typedef void (SYSV *PFN_opt_int)(void*, int);
static PFN_gl_void o_apply_options = nullptr;
static PFN_opt_int g_opt_set = nullptr, g_opt_disable = nullptr;
static void* find_option(void* gl, const char* name) {   // IGraphics: map<string, GraphicsOption*>, root at +0x7c8; read-only walk, no insertion
    uint8_t* n = *(uint8_t**)((uint8_t*)gl + 0x7c8);
    while (n) {
        const uint8_t* s = n + 0x20; const bool lng = s[0] & 1;
        const std::string k(lng ? *(const char* const*)(s + 16) : (const char*)s + 1, lng ? *(const size_t*)(s + 8) : s[0] >> 1);
        const int c = k.compare(name); if (!c) return *(void**)(n + 0x38);
        n = *(uint8_t**)(n + (c > 0 ? 0 : 8));
    }
    return nullptr;
}
// G7.11 surface only: _onChangeResolution (event 4 of IGraphics, only sent when RESOLUTION changes) destroys the GL context and reloads
// everything (2 to 6 s; models reloaded in Low show wrong materials in High). With AndroidOSPlugin+0x3a4 set, the same function replaces
// only the window surface. It also runs after LIGHTING alone changes the scale (the game sends nothing there: blurred image). Game thread.
typedef void (SYSV *PFN_change_res)(void*, void*);
typedef uint64_t (SYSV *PFN_make_surface)(void*);
static void ground_props_tick();   // G7.13
static PFN_change_res o_change_res = nullptr;
static PFN_make_surface o_make_surface = nullptr;
static uint8_t* g_os_plugin = nullptr;
static const int* g_lighting_system = nullptr;
static float wanted_surface_scale() {   // as in _onChangeResolution: 1 in deferred, else the step of the RESOLUTION choice
    if (*g_lighting_system == 1) return 1.0f;
    uint8_t* gl = *(uint8_t**)find_symbol("_ZN8Graphics2glE"); void** vt = *(void***)gl;
    uint8_t* choice = ((uint8_t* (SYSV*)(void*))vt[0x460 / 8])(gl);
    return ((float (SYSV*)(void*, int))vt[0x2f8 / 8])(gl, *(int*)(choice + 0xc));
}
static void SYSV g711_change_res(void* plugin, void* ev) {
    uint8_t* p = (uint8_t*)plugin; const float have = *(float*)(p + 0x3a0), want = wanted_surface_scale();
    if (fabsf(want - have) < 0.01f) return;   // the early exit of the original, skipped when the mark is set
    const ULONGLONG t0 = GetTickCount64();
    p[0x3a4] = 1; o_change_res(plugin, ev); p[0x3a4] = 0;
    slog("G7.11 surface only: scale %.2f -> %.2f in %llu ms", have, *(float*)(p + 0x3a0), GetTickCount64() - t0);
}
static uint64_t SYSV g711_make_surface(void* plugin) { g_os_plugin = (uint8_t*)plugin; ground_props_tick(); return o_make_surface(plugin); }   // every turn of the game loop
static void install_surface_only(uint64_t img) {
    g_lighting_system = (const int*)find_symbol("_ZN8Graphics15_lightingSystemE");
    o_change_res = (PFN_change_res)find_symbol("_ZN15AndroidOSPlugin19_onChangeResolutionEP5Event");
    o_make_surface = (PFN_make_surface)find_symbol("_ZN15AndroidOSPlugin32createGraphicsSurfaceIfNecessaryEv");
    void** got = (void**)((uint8_t*)g_image.base + 0x16e0ca8);   // read when the game registers the listener
    if (!g_lighting_system || !o_change_res || !o_make_surface || *got != (void*)o_change_res) { o_make_surface = nullptr; slog("G7.11 surface only: code not matched; the context is recreated as before"); return; }
    *got = (void*)&g711_change_res; int n = 0;
    for (uint64_t o = 0x1533a80; o + 8 <= 0x16d7130 && o + 8 <= img; o += 8) { uint64_t* q = (uint64_t*)(B + o); if (*q == (uint64_t)o_make_surface) { *q = (uint64_t)&g711_make_surface; ++n; } }
    slog("G7.11 surface only: listener redirected, %d vtable slot(s)", n);
}
// G7.13 the textures of the Gardner gun are unloaded when it is put away and loaded again at every burst (file, ASTC decode, upload: 80 ms).
// TextureData+0xc8 is the mark of TextureManager::cache: release() then keeps the texture. The game never asks for it for this weapon.
typedef uint64_t (SYSV *PFN_texture_load)(void*);
static PFN_texture_load o_texture_load = nullptr;
static uint64_t SYSV g713_texture_load(void* t) {
    const uint64_t ok = o_texture_load(t);
    const uint8_t* s = (const uint8_t*)t + 0x70; const bool lng = s[0] & 1;   // std::string (libc++)
    const char* name = lng ? *(const char* const*)(s + 16) : (const char*)s + 1; const size_t n = lng ? *(const size_t*)(s + 8) : s[0] >> 1;
    uint8_t& keep = ((uint8_t*)t)[0xc8];
    if ((ok & 1) && !keep && n > 13 && !memcmp(name, "pvrc_gardner_", 13)) { keep = 1; slog("G7.13 texture kept loaded: %.*s", (int)n, name); }
    return ok;
}
static void install_texture_keep(uint64_t img) {
    void* f = (void*)find_symbol("_ZN11TextureData4loadEv"); int n = 0;
    if (f) for (uint64_t o = 0x1533a80; o + 8 <= 0x16d7130 && o + 8 <= img; o += 8) { uint64_t* q = (uint64_t*)(B + o); if (*q == (uint64_t)f) { o_texture_load = (PFN_texture_load)f; *q = (uint64_t)&g713_texture_load; ++n; } }
    slog("G7.13 texture keep: TextureData::load, %d vtable slot(s) redirected", n);
}
// G7.13 LEVEL DETAIL (Game3DEnvironment::groundPropLevel: 0 off, 1 half density, 2 full) in start_quality = ultra. The game saves this variable
// with the profile, so while the menu has not changed it, a save writes the value of the profile.
typedef void (SYSV *PFN_player_save)(void*);
static PFN_player_save o_player_save = nullptr;
static int* g_ground_props = nullptr;
static int g_ground_saved = -1;   // value of the profile while the start value replaces it; -1 = nothing replaced
static void SYSV g713_player_save(void* player) {
    const bool swap = g_ground_saved >= 0 && *g_ground_props == 2;
    if (swap) *g_ground_props = g_ground_saved;
    o_player_save(player);
    if (swap) *g_ground_props = 2;
}
static void ground_props_tick() { if (g_ground_saved >= 0 && *g_ground_props != 2) { slog("G7.13 level detail: changed to %d, the profile keeps the choice", *g_ground_props); g_ground_saved = -1; } }
static void ground_props_start() {
    if (!g_ground_props || !o_player_save) return;
    g_ground_saved = *g_ground_props == 2 ? -1 : *g_ground_props;
    slog("G7.13 start_quality: level detail %d -> 2", *g_ground_props); *g_ground_props = 2;
}
static void install_level_detail(uint64_t img) {
    g_ground_props = (int*)find_symbol("_ZN17Game3DEnvironment15groundPropLevelE"); void* f = (void*)find_symbol("_ZN10GamePlayer4saveEv"); int n = 0;
    // G8.2 (D11): Player::save calls GamePlayer::save through its PLT stub, so the hook is the GOT slot 0x16ee650 (the vtable slot was never used)
    uint64_t* got = (uint64_t*)(B + 0x16ee650);
    if (g_ground_props && f && 0x16ee658 <= img && *got == (uint64_t)f) { o_player_save = (PFN_player_save)f; DWORD old; VirtualProtect(got, 8, PAGE_READWRITE, &old); *got = (uint64_t)&g713_player_save; VirtualProtect(got, 8, old, &old); ++n; }
    slog("G7.13 level detail: GamePlayer::save GOT slot %s", n ? "redirected" : "not matched; unchanged");
}
static bool in_lib(uint64_t ra, const char* sym, uint64_t size) { const uint64_t f = find_symbol(sym); return f && ra >= f && ra < f + size; }
static void SYSV g77_apply_options(void* gl) {
    const uint64_t ra = (uint64_t)__builtin_return_address(0);
    // the two applies of the start: the preferences file and the profile (the menu applies from GameOptionsWindow::onClose)
    const bool at_start = in_lib(ra, "_ZN9IGraphics30initializeAfterBasicInitializeEv", 0x149c) || ra - (uint64_t)g_image.base == 0xf37fcd;
    static bool s_disabled = false;
    void *ssao = find_option(gl, "ssao"), *light = find_option(gl, "lighting");
#ifdef G136D_SSAO_TEST
    const bool ssao_want = (getenv("NM_SSAO_ON") && getenv("NM_SSAO_ON")[0] == '1');
    if (ssao) { g_opt_set(ssao, ssao_want ? 1 : 0); slog("G13.6d SSAO TEST: ssao set to %d", ssao_want ? 1 : 0); }
#else
    if (ssao) { if (!s_disabled) { g_opt_disable(ssao, 1); s_disabled = true; slog("G7.7 graphics: SOFT SHADOWS (ssao) On choice disabled"); } g_opt_set(ssao, 0); }
#endif
    const bool low = light && !g_mem_real && at_start; if (low) g_opt_set(light, 0);
    if (g_mem_real && g_start_ultra && at_start) {   // G7.11 + G13.6d: apply max ONLY for new profiles
        if (g_profile_is_new) {
            static const struct { const char* name; int choice; } kMax[3] = {{"lighting", 1}, {"resolution", 2}, {"n_shadows", 4}};
            for (auto& m : kMax) { void* o = find_option(gl, m.name); if (o) g_opt_set(o, m.choice); slog("G13.6d start_quality (new profile): %s choice %d%s", m.name, m.choice, o ? "" : " (absent)"); }
            if (ra - (uint64_t)g_image.base == 0xf37fcd) ground_props_start();   // G7.13: the profile is loaded
        } else {
            slog("G13.6d graphics: existing profile -> keeping saved choices (not overwritten)");
        }
    }
    slog("G7.7 applyOptions from lib+0x%llx%s: ssao %s, lighting %s", (unsigned long long)(ra - (uint64_t)g_image.base), at_start ? " (start)" : "",
         ssao ? "Off" : "absent", !light ? "absent" : low ? "start at Low" : "unchanged");
    const int system = g_lighting_system ? *g_lighting_system : 0;
    o_apply_options(gl);
    if (g_os_plugin && system != *g_lighting_system) g711_change_res(g_os_plugin, nullptr);   // G7.11
}
static void install_g77(uint64_t img) {
    install_surface_only(img);   // G7.11
    install_texture_keep(img);   // G7.13
    if (g_mem_real && g_start_ultra) install_level_detail(img);   // G7.13
    platform_set_lighting_system(g_lighting_system);
    o_apply_options = (PFN_gl_void)find_symbol("_ZN9IGraphics12applyOptionsEv");
    g_opt_set = (PFN_opt_int)find_symbol("_ZN14GraphicsOption23setCurrentChoiceByIndexEi"); g_opt_disable = (PFN_opt_int)find_symbol("_ZN14GraphicsOption13disableChoiceEi");
    int n = 0;
    if (o_apply_options && g_opt_set && g_opt_disable)
        for (uint64_t o = 0x1533a80; o + 8 <= 0x16d7130 && o + 8 <= img; o += 8) { uint64_t* q = (uint64_t*)(B + o); if (*q == (uint64_t)o_apply_options) { *q = (uint64_t)&g77_apply_options; ++n; } }
    slog("G7.7 graphics: IGraphics::applyOptions, %d vtable slot(s) redirected", n);
}

static bool install_direct_look_hook() {
    // The battle object is an Environment (single inheritance from TPSEnvironment); its vtable update slot points to
    // Environment::update (0xf54e40), which replaces TPSEnvironment::update (0x11853b0, never called in battle).
    uint64_t upd = find_symbol("_ZN11Environment6updateEv");
    uint64_t env = find_symbol("_ZN4Game11environmentE");
    uint64_t paused = find_symbol("_ZN11GameObjects6pausedE");
    uint64_t invx = find_symbol("_ZN17Game3DEnvironment12inverseLookXE");
    uint64_t invy = find_symbol("_ZN17Game3DEnvironment12inverseLookYE");
    uint64_t nsens = find_symbol("_ZN17Game3DEnvironment11sensitivityE");
    if (!upd || !env || !paused || !invx || !invy || !nsens) {
        slog("G6.2 direct look: missing symbol (upd=%llx env=%llx paused=%llx invx=%llx invy=%llx sens=%llx); keeping F_LOOK fallback",
             (unsigned long long)upd, (unsigned long long)env, (unsigned long long)paused,
             (unsigned long long)invx, (unsigned long long)invy, (unsigned long long)nsens);
        return false;
    }
    // Verify the 17-byte prologue of Environment::update (no RIP-relative operands):
    // push rbp; push r15; push r14; push r13; push r12; push rbx; sub rsp,0xb8
    static const uint8_t kExpected[17] = {0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x53,
                                          0x48, 0x81, 0xEC, 0xB8, 0x00, 0x00, 0x00};
    const size_t kLen = sizeof kExpected;
    uint8_t* target = (uint8_t*)upd;
    if (memcmp(target, kExpected, kLen) != 0) {
        slog("G6.2 direct look: Environment::update prologue mismatch; keeping F_LOOK fallback");
        return false;
    }
    uint8_t* bridge = (uint8_t*)VirtualAlloc(nullptr, 64, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!bridge) return false;
    memcpy(bridge, target, kLen);                       // original prologue, then jmp [rip+0] -> upd+17
    bridge[kLen] = 0xFF; bridge[kLen + 1] = 0x25; memset(bridge + kLen + 2, 0, 4);
    uint64_t resume = upd + kLen;
    memcpy(bridge + kLen + 6, &resume, 8);

    target[0] = 0xFF; target[1] = 0x25; memset(target + 2, 0, 4);   // jmp [rip+0] -> hook (14 bytes)
    uint64_t hook_addr = (uint64_t)&hook_tps_update;
    memcpy(target + 6, &hook_addr, 8);
    memset(target + 14, 0x90, kLen - 14);               // rest of the cut sub rsp: never executed

    g_game_env_ptr = (void**)env;
    g_game_paused_ptr = (uint8_t*)paused;
    g_inverse_look_x = (int32_t*)invx;
    g_inverse_look_y = (int32_t*)invy;
    g_native_sens = (float*)nsens;
    g_orig_tps_update = (PFN_tps_update)bridge;
    FlushInstructionCache(GetCurrentProcess(), bridge, 32);
    FlushInstructionCache(GetCurrentProcess(), target, kLen);
    platform_set_direct_look_enabled(true);
    slog("G6.2 direct look: hooked Environment::update (%p, %zu-byte prologue) -> look accumulators env+0x75c/0x760 (0x9a4/0x9a8 camera-only)", target, kLen);
    return true;
}

// G6.2 quick turn: TPSEnvironment::turnAround (0x1185340) queues GameAction 0x6e (180-degree turn). The original fires it
// from a double tap on the screen (Environment::onInput, when Player::quickTurnEnabled), a swipe down
// (swipeDownToTurnAround) and a double tap on the move stick (GameMoveStick::onTap -> event 0x16a80, when
// doubleTapMoveStickToTurnAround). The loader's PC controls emit taps (run button, jump, joystick re-press), and two of
// them inside the double-tap window turn the hero around. Every caller goes through the vtable slot 0xa60 (the event
// functor holds member pointer 0xa61), so the slots pointing to it are redirected, in memory only: in PC mode the
// command is ignored; outside PC mode (touch) the original runs unchanged. The profile options are not touched.
static std::atomic<long long> g_turn_blocked{0}, g_turn_passed{0};
static void SYSV hook_turn_around(void* env, void* ev) {
    int type = ev ? *(int*)((uint8_t*)ev + 8) : 0;
    if (platform_pc_mode()) {
        long long n = g_turn_blocked.fetch_add(1);
        slog("G6.2 quick turn: ignored in PC mode (#%lld, source=%s)", n + 1, type == 0x16a80 ? "move-stick double tap (event 0x16a80)" : ev ? "event" : "screen double tap / swipe down");
        return;
    }
    long long n = g_turn_passed.fetch_add(1);
    slog("G6.2 quick turn: touch mode, original turnAround runs (#%lld, event=0x%x)", n + 1, type);
    g_orig_turn_around(env, ev);
}
static int install_quick_turn_guard(uint64_t img) {
    uint64_t fn = find_symbol("_ZN14TPSEnvironment10turnAroundEP5Event");
    if (!fn) { slog("G6.2 quick turn: TPSEnvironment::turnAround not found; guard not installed"); return 0; }
    g_orig_turn_around = (PFN_turn_around)fn;
    int n = 0;
    // .data.rel.ro of the verified x86-64 library (vtables): 0x1533a80..0x16d7130
    for (uint64_t o = 0x1533a80; o + 8 <= 0x16d7130 && o + 8 <= img; o += 8) {
        uint64_t* q = (uint64_t*)(B + o);
        if (*q == fn) { *q = (uint64_t)&hook_turn_around; ++n; slog("G6.2 quick turn: vtable slot at image+0x%llx redirected", (unsigned long long)o); }
    }
    slog("G6.2 quick turn: %d slot(s) redirected (expected 2: image+0x15c1480 Environment, image+0x1692bb0)", n);
    return n;
}

struct RunArgs { uint64_t init_array, init_count; int seconds; bool java_entries; };
static volatile LONG g_stage = 0;

// ANativeActivity (NDK layout, x86-64)
struct ANativeActivityCallbacks { void* f[16]; };
struct ANativeActivity { ANativeActivityCallbacks* callbacks; void* vm; void* env; void* clazz; const char* internalDataPath;
                         const char* externalDataPath; int32_t sdkVersion; void* instance; void* assetManager; const char* obbPath; };
static ANativeActivityCallbacks g_cb;
static ANativeActivity g_act;
static char g_asset_mgr[64];
static std::string g_internal, g_external, g_obb;

// G5: orderly shutdown, as Android delivers it when the user leaves the app (lifecycle callbacks on the UI thread)
static volatile LONG g_quit_req = 0, g_quit_done = 0;
static DWORD WINAPI run_thread(LPVOID p) {
    RunArgs a = *(RunArgs*)p;
    // Step 2: constructors
    slog("STEP 2: running %llu INIT_ARRAY constructors", (unsigned long long)a.init_count);
    char* argv0[2] = {(char*)"liborigingame", nullptr};
    char* envp[1] = {nullptr};
    uint64_t* arr = (uint64_t*)(B + a.init_array);
    for (uint64_t i = 0; i < a.init_count; ++i) {
        uint64_t f = arr[i];
        if (!f || f == ~0ull) continue;
        InterlockedExchange(&g_stage, (LONG)(1000 + i));
        ((SYSV void (*)(int, char**, char**))f)(1, argv0, envp);
    }
    slog("POINT REACHED: all %llu constructors returned", (unsigned long long)a.init_count);
    mods_init();   // G8.2: before any game thread exists
    // Step 3: JNI_OnLoad
    uint64_t onload = find_symbol("JNI_OnLoad");
    InterlockedExchange(&g_stage, 3);
    slog("STEP 3: JNI_OnLoad at %s", where(onload).c_str());
    int ver = ((SYSV int (*)(void*, void*))onload)(jni_make_vm(), nullptr);
    slog("POINT REACHED: JNI_OnLoad returned 0x%x", ver);
    // Step 4: ANativeActivity_onCreate
    g_internal = g_run_dir + "/internal"; g_external = g_run_dir + "/external"; g_obb = g_run_dir + "/obb";
#ifdef G132B
    g132b_ensure_dir_tree(g_internal); g132b_ensure_dir_tree(g_external); g132b_ensure_dir_tree(g_obb);
#endif
    g_act.callbacks = &g_cb; g_act.vm = jni_make_vm(); g_act.env = jni_env(); g_act.clazz = jni_activity_object();
    g_act.internalDataPath = g_internal.c_str(); g_act.externalDataPath = g_external.c_str(); g_act.sdkVersion = 28;
    g_act.assetManager = g_asset_mgr; g_act.obbPath = g_obb.c_str();
    uint64_t oncreate = find_symbol("ANativeActivity_onCreate");
    InterlockedExchange(&g_stage, 4);
    slog("STEP 4: ANativeActivity_onCreate at %s", where(oncreate).c_str());
    ((SYSV void (*)(ANativeActivity*, void*, size_t))oncreate)(&g_act, nullptr, 0);
    slog("POINT REACHED: ANativeActivity_onCreate returned");
    int filled = 0; for (void* f : g_cb.f) if (f) ++filled;
    slog("  activity callbacks filled by the library: %d of 16", filled);
    // Step 5: lifecycle callbacks the Android framework would deliver next
    InterlockedExchange(&g_stage, 5);
    if (g_cb.f[0]) { slog("STEP 5a: callbacks->onStart"); ((SYSV void (*)(ANativeActivity*))g_cb.f[0])(&g_act); }
    if (g_cb.f[1]) { slog("STEP 5b: callbacks->onResume"); ((SYSV void (*)(ANativeActivity*))g_cb.f[1])(&g_act); }
    slog("POINT REACHED: onStart/onResume returned");
    // Step 6: Java -> native entry points the Java activity calls
    if (a.java_entries) {
        InterlockedExchange(&g_stage, 6);
        const char* names[2] = {"Java_com_foursakenmedia_OriginJNIFunctions_originAppEntry", "Java_com_foursakenmedia_OriginJNIFunctions_originStart"};
        for (const char* n : names) {
            uint64_t f = find_symbol(n);
            slog("STEP 6: %s", n);
            if (f) ((SYSV void (*)(void*, void*))f)(jni_env(), jni_activity_object());
            slog("POINT REACHED: %s returned", n);
        }
    }
    // Step 7 (G3): the framework hands over the input queue, the window and focus
    InterlockedExchange(&g_stage, 7);
    if (g_cb.f[11]) { slog("STEP 7a: callbacks->onInputQueueCreated"); ((SYSV void (*)(ANativeActivity*, void*))g_cb.f[11])(&g_act, platform_queue()); }
    if (g_cb.f[7]) { slog("STEP 7b: callbacks->onNativeWindowCreated"); ((SYSV void (*)(ANativeActivity*, void*))g_cb.f[7])(&g_act, platform_window()); }
    if (g_cb.f[6]) { slog("STEP 7c: callbacks->onWindowFocusChanged(1)"); ((SYSV void (*)(ANativeActivity*, int))g_cb.f[6])(&g_act, 1); }
    InterlockedExchange(&g_stage, 8);
    slog("STEP 8: startup calls done; this thread now services its looper like the Android UI thread (%d s)", a.seconds);
#ifdef G101
    // G10.1: minimize / restore of the window reach the game as the Android activity going to the background and back
    // (focus lost, onPause, onStop / onStart, onResume, focus gained), on this thread, like the Android UI thread.
    bool backgrounded = false;
    while (!g_quit_req) {
        sh_ALooper_pollAll(100, nullptr, nullptr, nullptr);
        const int req = platform_take_life_request();
        if (req == 1 && !backgrounded) {
            slog("G10.1 lifecycle: background (window minimized)");
            if (g_cb.f[6]) { slog("G10.1 lifecycle: onWindowFocusChanged(0)"); ((SYSV void (*)(ANativeActivity*, int))g_cb.f[6])(&g_act, 0); }
            if (g_cb.f[3]) { slog("G10.1 lifecycle: onPause"); ((SYSV void (*)(ANativeActivity*))g_cb.f[3])(&g_act); }
            if (g_cb.f[4]) { slog("G10.1 lifecycle: onStop"); ((SYSV void (*)(ANativeActivity*))g_cb.f[4])(&g_act); }
            backgrounded = true;
            sh_ALooper_pollAll(200, nullptr, nullptr, nullptr);   // let the game thread take the commands first
            if (platform_minimized()) g_frame_hold.store(true);
        } else if (req == 2 && backgrounded) {
            slog("G10.1 lifecycle: foreground (window restored)");
            if (g_cb.f[0]) { slog("G10.1 lifecycle: onStart"); ((SYSV void (*)(ANativeActivity*))g_cb.f[0])(&g_act); }
            if (g_cb.f[1]) { slog("G10.1 lifecycle: onResume"); ((SYSV void (*)(ANativeActivity*))g_cb.f[1])(&g_act); }
            if (g_cb.f[6]) { slog("G10.1 lifecycle: onWindowFocusChanged(1)"); ((SYSV void (*)(ANativeActivity*, int))g_cb.f[6])(&g_act, 1); }
            backgrounded = false;
            g_frame_hold.store(false);
        }
    }
#else
    const bool backgrounded = false;
    while (!g_quit_req) sh_ALooper_pollAll(100, nullptr, nullptr, nullptr);
#endif
    slog("SHUTDOWN: delivering the Android exit lifecycle on the UI thread%s", backgrounded ? " (already in the background: focus, onPause and onStop not repeated)" : "");
    auto pump = [](int ms) { ULONGLONG e = GetTickCount64() + ms; while (GetTickCount64() < e) sh_ALooper_pollAll(50, nullptr, nullptr, nullptr); };
    if (g_cb.f[6] && !backgrounded) { slog("SHUTDOWN 1: onWindowFocusChanged(0)"); ((SYSV void (*)(ANativeActivity*, int))g_cb.f[6])(&g_act, 0); pump(300); }
    if (g_cb.f[3] && !backgrounded) { slog("SHUTDOWN 2: onPause"); ((SYSV void (*)(ANativeActivity*))g_cb.f[3])(&g_act); pump(500); }
    if (g_cb.f[2]) { size_t sz = 0; slog("SHUTDOWN 3: onSaveInstanceState");
                     void* st = ((SYSV void* (*)(ANativeActivity*, size_t*))g_cb.f[2])(&g_act, &sz); slog("  saved instance state: %p, %zu bytes", st, sz); pump(300); }
    if (g_cb.f[4] && !backgrounded) { slog("SHUTDOWN 4: onStop"); ((SYSV void (*)(ANativeActivity*))g_cb.f[4])(&g_act); pump(500); }
    if (g_cb.f[10]) { slog("SHUTDOWN 5: onNativeWindowDestroyed"); ((SYSV void (*)(ANativeActivity*, void*))g_cb.f[10])(&g_act, platform_window()); pump(500); }
    if (g_cb.f[12]) { slog("SHUTDOWN 6: onInputQueueDestroyed"); ((SYSV void (*)(ANativeActivity*, void*))g_cb.f[12])(&g_act, platform_queue()); pump(300); }
    if (g_cb.f[5]) { slog("SHUTDOWN 7: onDestroy"); ((SYSV void (*)(ANativeActivity*))g_cb.f[5])(&g_act); }
    slog("SHUTDOWN: lifecycle delivered");
    InterlockedExchange(&g_quit_done, 1);
    return 0;
}

static bool slog_pending_no_focus_fix = false;   // G6.5: logged once the log is open
static HANDLE g_blur_proc = nullptr;              // G6.5: Notepad started by the "blur" script command
int main(int argc, char** argv) {
    const MMRESULT g71c_timer = timeBeginPeriod(1);   // G7.1c: the default 15.6 ms timer turns the frame sleep (33.3 ms) into 47 ms
    auto file_exists = [](const std::string& p) { return GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES; };
#ifdef G132B
    (void)file_exists;
    std::string lib;
#else
    std::string lib = file_exists("assets/liborigingame.so") ? "assets/liborigingame.so" : "E:/Project noble/analysys/x86_64/liborigingame.so";
#endif
    std::string logp = "logs/run.log";
#ifdef G101
    int seconds = 0; bool java_entries = true;   // G10.1: no time limit unless --seconds (test scripts)
#else
    int seconds = 20; bool java_entries = true;
#endif
#ifdef G132B
    std::string angle_dir;
    bool g132b_cli_log = false, g132b_cli_run = false, g132b_cli_gfx = false, g132b_cli_mods = false;
    bool g132b_cli_win = false, g132b_cli_ctrl = false, g132b_cli_start = false;
#else
    std::string angle_dir = file_exists("angle/libEGL.dll") ? "angle" : "C:/Program Files (x86)/Steam/bin/cef/cef.win64";
#endif
    int win_w = 0, win_h = 0;   // --size wins over run/graphics.ini
    std::string graphics_ini = "run/graphics.ini";
    std::string mods_ini = "run/mods.ini";   // G8.2
    struct Act { double t; int kind; int x, y; };   // kind 7 = input down/up (x = vk, y = 1/0), 8 = mouse delta, 9 = bind (index into binds)  // kind 0 = click, 1 = shot, 2 = Esc, 3 = Enter, 4 = release, 5 = drag move
    std::vector<Act> acts;
    std::vector<std::pair<std::string, std::string>> binds;
#ifdef G101
    struct WinCmd { std::string c; int a, b; }; std::vector<WinCmd> wcmds;   // G10.1 test window commands
#endif
    std::string cmd_file;   // optional: commands appended at run time (click/drag/shot/esc/enter), consumed by renaming
    g_run_dir = "run/data";
#ifdef G132A
    G132aInput g132a_in{};
#endif
#ifdef G15_TRAILER   // G15.2: the trailer build never opens run/; tests may point to copies elsewhere
    extern void platform_set_controls_ini(const std::string&); extern void g91_set_startup_ini(const std::string&); extern void g152_set_file(const std::string&);
    extern std::string g152_check_paths(const std::string&, const std::string&, const std::string&, const std::string&);
    g_run_dir = "profiles/trailer"; graphics_ini = "profiles/trailer/graphics.ini"; mods_ini = "profiles/trailer/mods.ini";
    std::string g152_controls = "profiles/trailer/controls.ini", g152_startup = "profiles/trailer/startup.ini", g152_window = "profiles/trailer/window.ini";
#endif
    for (int i = 1; i < argc; ++i) {
        std::string s = argv[i];
#ifdef G15_TRAILER
        if (i + 1 < argc) {
            if (s == "--controls-ini") { g152_controls = argv[++i]; continue; }
            if (s == "--startup-ini") { g152_startup = argv[++i]; continue; }
            if (s == "--window-ini") { g152_window = argv[++i]; continue; }
            if (s == "--trailer-battle") { g152_set_file(argv[++i]); continue; }
        }
#endif
#ifdef G132B
        if (s == "--game-dir" && i + 1 < argc) { g132a_in.game_dir_cli = argv[++i]; continue; }
        if (s == "--no-dialog") { g132a_in.suppress_msgbox = true; extern void shims_set_suppress_input_dialog(bool); shims_set_suppress_input_dialog(true); continue; }
        if (s == "--show-dialog") { g132a_in.force_show_dialog = true; continue; }
        if (s == "--angle-dir" && i + 1 < argc) { angle_dir = argv[++i]; g132a_in.angle_dir_cli = angle_dir; continue; }
        if (s == "--log" && i + 1 < argc) { logp = argv[++i]; g132b_cli_log = true; continue; }
        if (s == "--run-dir" && i + 1 < argc) { g_run_dir = argv[++i]; g132b_cli_run = true; continue; }
        if (s == "--graphics-ini" && i + 1 < argc) { graphics_ini = argv[++i]; g132b_cli_gfx = true; continue; }
        if (s == "--mods-ini" && i + 1 < argc) { mods_ini = argv[++i]; g132b_cli_mods = true; continue; }
        if (s == "--window-ini" && i + 1 < argc) { platform_set_window_ini(argv[++i]); g132b_cli_win = true; continue; }
        if (s == "--controls-ini" && i + 1 < argc) { extern void platform_set_controls_ini(const std::string&); platform_set_controls_ini(argv[++i]); g132b_cli_ctrl = true; continue; }
        if (s == "--startup-ini" && i + 1 < argc) { extern void g91_set_startup_ini(const std::string&); g91_set_startup_ini(argv[++i]); g132b_cli_start = true; continue; }
        if (s == "--audio-null") { extern void g103a_set_force_null(bool); g103a_set_force_null(true); g132a_in.suppress_msgbox = true; extern void shims_set_suppress_input_dialog(bool); shims_set_suppress_input_dialog(true); continue; }
#endif
#ifdef G132A
        if (s == "--lib" && i + 1 < argc) { lib = argv[++i]; g132a_in.lib_cli = lib; }
        else if (s == "--config-apk" && i + 1 < argc) g132a_in.config_apk_cli = argv[++i];
        else if (s == "--main-apk" && i + 1 < argc) g132a_in.main_apk_cli = argv[++i];
        else if (s == "--patch-apk" && i + 1 < argc) g132a_in.patch_apk_cli = argv[++i];
        else if (s == "--skip-version-check") g132a_in.skip_version_check = true;
        else if (s == "--no-msgbox") g132a_in.suppress_msgbox = true;
        else
#endif
        if (s == "--lib" && i + 1 < argc) lib = argv[++i];
        else if (s == "--log" && i + 1 < argc) logp = argv[++i];
        else if (s == "--seconds" && i + 1 < argc) seconds = atoi(argv[++i]);
        else if (s == "--run-dir" && i + 1 < argc) g_run_dir = argv[++i];
        else if (s == "--no-java-entries") java_entries = false;
        else if (s == "--move-touch") platform_set_move_touch(true);
        else if (s == "--no-focus-fix") { platform_set_focus_fix(false); slog_pending_no_focus_fix = true; }
        else if (s == "--angle-dir" && i + 1 < argc) angle_dir = argv[++i];
        else if (s == "--size" && i + 1 < argc) {
            sscanf(argv[++i], "%dx%d", &win_w, &win_h);
#ifdef G104B
            { extern void platform_set_cli_size_override(bool); platform_set_cli_size_override(true); }
#endif
        }
        else if (s == "--graphics-ini" && i + 1 < argc) graphics_ini = argv[++i];
        else if (s == "--mods-ini" && i + 1 < argc) mods_ini = argv[++i];   // G8.2: tests
#ifdef G101
        else if (s == "--window-ini" && i + 1 < argc) platform_set_window_ini(argv[++i]);   // G10.1: tests (default run/window.ini)
#ifdef G91
#ifdef G96
        else if (s == "--controls-ini" && i + 1 < argc) { extern void platform_set_controls_ini(const std::string&); platform_set_controls_ini(argv[++i]); }   // G9.6: tests (default run/controls.ini)
#endif
        else if (s == "--startup-ini" && i + 1 < argc) { extern void g91_set_startup_ini(const std::string&); g91_set_startup_ini(argv[++i]); }   // G9.1: tests (default run/startup.ini)
#ifdef G103A
        else if (s == "--audio-wav" && i + 1 < argc) { extern void g103a_set_wav_path(const std::string&); g103a_set_wav_path(argv[++i]); }
        else if (s == "--audio-null") { extern void g103a_set_force_null(bool); g103a_set_force_null(true); }
#ifdef G103B
        else if (s == "--audio-stems" && i + 1 < argc) { extern void g103b_set_stems_dir(const std::string&); g103b_set_stems_dir(argv[++i]); }
#endif
#endif
#ifdef G121
        else if (s == "--g121-sim-remove-tmp") { extern void g121_set_sim_remove_tmp(int); g121_set_sim_remove_tmp(1); }
        else if (s == "--g121-stress-saves" && i + 1 < argc) { extern void g121_set_stress_saves(int); g121_set_stress_saves(atoi(argv[++i])); }
#endif
#endif
#endif
#ifdef G104D_DEV
        else if (s == "--monitor" && i + 1 < argc) { extern void platform_set_dev_monitor(int); platform_set_dev_monitor(atoi(argv[++i])); }   // G10.4d: internal test tool
#endif
        else if (s == "--shot" && i + 1 < argc) acts.push_back({atof(argv[++i]), 1, 0, 0});
        else if (s == "--esc" && i + 1 < argc) acts.push_back({atof(argv[++i]), 2, 0, 0});
        else if (s == "--drag" && i + 1 < argc) {   // t:x1,y1:x2,y2:seconds  (touch down, move, up)
            double t, d; int x1, y1, x2, y2;
            if (sscanf(argv[++i], "%lf:%d,%d:%d,%d:%lf", &t, &x1, &y1, &x2, &y2, &d) == 6) {
                acts.push_back({t, 0, x1, y1}); int n = std::max(2, (int)(d * 30));
                for (int k = 1; k <= n; ++k) acts.push_back({t + d * k / n, 5, x1 + (x2 - x1) * k / n, y1 + (y2 - y1) * k / n});
                acts.push_back({t + d + 0.05, 4, x2, y2});
            }
        }
        else if (s == "--cmd-file" && i + 1 < argc) cmd_file = argv[++i];
        else if (s == "--enter" && i + 1 < argc) acts.push_back({atof(argv[++i]), 3, 0, 0});
        else if (s == "--click" && i + 1 < argc) { double t; int x, y; if (sscanf(argv[++i], "%lf:%d,%d", &t, &x, &y) == 3) { acts.push_back({t, 0, x, y}); acts.push_back({t + 0.15, 4, x, y}); } }
    }
#ifdef G15_TRAILER
    {
        const std::string why = g152_check_paths(g_run_dir, g152_controls, g152_startup, g152_window);
        if (!why.empty()) { fprintf(stderr, "TRAILER BUILD REFUSED: %s\n", why.c_str()); return 15; }
        platform_set_controls_ini(g152_controls); g91_set_startup_ini(g152_startup); platform_set_window_ini(g152_window);
        if (logp == "logs/run.log") logp = "logs/trailer.log";
    }
#endif
#ifdef G132B
#ifndef G15_TRAILER
    {
        const std::string ex = g132b_exe_dir();
        auto is_dir = [](const std::string& p) { DWORD a = GetFileAttributesA(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); };
        if (is_dir(ex + "\\PUT GAME FILES HERE") || is_dir(ex + "\\assets")) {
            if (!g132b_cli_log)   logp = ex + "\\logs\\run.log";
            if (!g132b_cli_run)   g_run_dir = ex + "\\run\\data";
            if (!g132b_cli_gfx)   graphics_ini = ex + "\\run\\graphics.ini";
            if (!g132b_cli_mods)  mods_ini = ex + "\\run\\mods.ini";
            if (!g132b_cli_win)   platform_set_window_ini(ex + "\\run\\window.ini");
            if (!g132b_cli_ctrl)  { extern void platform_set_controls_ini(const std::string&); platform_set_controls_ini(ex + "\\run\\controls.ini"); }
            if (!g132b_cli_start) { extern void g91_set_startup_ini(const std::string&); g91_set_startup_ini(ex + "\\run\\startup.ini"); }
        }
    }
#endif
    g132b_ensure_parent_dirs(logp);
#endif
    {
        std::string save_fm = g_run_dir + "\\internal\\data.fm";
        g_profile_is_new = (GetFileAttributesA(save_fm.c_str()) == INVALID_FILE_ATTRIBUTES);
    }
#ifdef G101
    g_log_path = logp;
    {   // G10.1: the previous log is kept as <name>.prev.log (a crash log survives the next start)
        std::string prev = logp; size_t dot = prev.rfind('.'); prev = (dot == std::string::npos ? prev : prev.substr(0, dot)) + ".prev.log";
        if (GetFileAttributesA(logp.c_str()) != INVALID_FILE_ATTRIBUTES) MoveFileExA(logp.c_str(), prev.c_str(), MOVEFILE_REPLACE_EXISTING);
    }
    g_fatal_notice = fatal_notice;
#endif
    slog_open(logp.c_str());
#ifdef G132A
    G132aResolved g132a_res{};
    g132a_in.suppress_msgbox = g132a_in.suppress_msgbox || seconds > 0 || !cmd_file.empty();
    if (int rc = g132a_load_and_verify(g132a_in, g_file, g132a_res)) return rc;
#ifdef G132B
    angle_dir = g132a_res.angle_dir;
#endif
    slog("G3 loader spike start; library %s", g132a_res.so_source_desc.c_str());
    load_graphics_ini(graphics_ini);
    if (win_w <= 0 || win_h <= 0) { win_w = g_ini_w; win_h = g_ini_h; }
    slog("G7.7 graphics: %s: device_memory=%s start_quality=%s fps=%d window_size=%dx%d (window in use %dx%d)", graphics_ini.c_str(), g_mem_real ? "real" : "zero", g_start_ultra ? "ultra" : "saved", g_fps, g_ini_w, g_ini_h, win_w, win_h);
    slog("G6.5 focus handling: %s", slog_pending_no_focus_fix ? "G6.4 behaviour (--no-focus-fix, A/B test)" : "G6.5 fix (focus release/reset, DefWindowProc on activation)");
    if (g_file.size() < sizeof(Ehdr)) { slog("not an ELF64 x86-64 file"); return 2; }
    long n = (long)g_file.size();
#else
    slog("G3 loader spike start; library %s", lib.c_str());
    load_graphics_ini(graphics_ini);
    if (win_w <= 0 || win_h <= 0) { win_w = g_ini_w; win_h = g_ini_h; }
    slog("G7.7 graphics: %s: device_memory=%s start_quality=%s fps=%d window_size=%dx%d (window in use %dx%d)", graphics_ini.c_str(), g_mem_real ? "real" : "zero", g_start_ultra ? "ultra" : "saved", g_fps, g_ini_w, g_ini_h, win_w, win_h);
    slog("G6.5 focus handling: %s", slog_pending_no_focus_fix ? "G6.4 behaviour (--no-focus-fix, A/B test)" : "G6.5 fix (focus release/reset, DefWindowProc on activation)");

    FILE* f = fopen(lib.c_str(), "rb");
    if (!f) { slog("cannot open library"); return 2; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    g_file.resize(n); fread(g_file.data(), 1, n, f); fclose(f);
#endif
    Ehdr* eh = (Ehdr*)g_file.data();
    if (memcmp(eh->ident, "\x7f" "ELF", 4) || eh->ident[4] != 2 || eh->machine != 62) { slog("not an ELF64 x86-64 file"); return 2; }
    slog("file: %ld bytes, ELF64, machine %u, %u program headers", n, eh->machine, eh->phnum);
    mods_setup(mods_ini, g_file, g_run_dir);   // G8.2: with a mod on, the profile in use becomes <run dir>-mods

    // Step 1a: map segments
    Phdr* ph = (Phdr*)(g_file.data() + eh->phoff);
    uint64_t hi = 0; uint64_t dyn_vaddr = 0;
    for (int i = 0; i < eh->phnum; ++i) {
        if (ph[i].type == 1) hi = std::max(hi, ph[i].vaddr + ph[i].memsz);
        if (ph[i].type == 2) dyn_vaddr = ph[i].vaddr;
        if (ph[i].type == 7) { slog("PT_TLS present: not supported"); return 3; }
    }
    uint64_t img = (hi + 0xFFF) & ~0xFFFull;
    uint64_t total = img + 0x1000;                      // + one page for the canary guard
    B = (uint8_t*)VirtualAlloc(nullptr, total, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!B) { slog("VirtualAlloc failed"); return 3; }
    for (int i = 0; i < eh->phnum; ++i)
        if (ph[i].type == 1) memcpy(B + ph[i].vaddr, g_file.data() + ph[i].offset, ph[i].filesz);
    g_image.base = B; g_image.size = img; g_image.phdr = B + eh->phoff; g_image.phnum = eh->phnum;
    slog("STEP 1a: mapped %llu bytes at %p (RWX for the spike)", (unsigned long long)img, B);

    // sections: .text range for the canary rewrite and the crash backtrace
    Shdr* sh = (Shdr*)(g_file.data() + eh->shoff);
    const char* shstr = (const char*)g_file.data() + sh[eh->shstrndx].offset;
    for (int i = 0; i < eh->shnum; ++i)
        if (!strcmp(shstr + sh[i].name, ".text")) { g_text_lo = sh[i].addr; g_text_hi = sh[i].addr + sh[i].size; }

    // dynamic section
    uint64_t strtab = 0, symtab = 0, rela = 0, relasz = 0, jmprel = 0, pltsz = 0, hash = 0, init_array = 0, init_arraysz = 0, init = 0;
    for (Dyn* d = (Dyn*)(B + dyn_vaddr); d->tag; ++d) {
        switch (d->tag) {
        case 5: strtab = d->val; break; case 6: symtab = d->val; break; case 7: rela = d->val; break; case 8: relasz = d->val; break;
        case 23: jmprel = d->val; break; case 2: pltsz = d->val; break; case 4: hash = d->val; break;
        case 25: init_array = d->val; break; case 27: init_arraysz = d->val; break; case 12: init = d->val; break;
        }
    }
    if (init) slog("DT_INIT present at 0x%llx (not expected)", (unsigned long long)init);
    g_syms = (Sym*)(B + symtab); g_str = (const char*)(B + strtab); g_nsyms = ((uint32_t*)(B + hash))[1];
    for (uint32_t i = 1; i < g_nsyms; ++i)
        if (g_syms[i].shndx && (g_syms[i].info & 0xf) == 2) g_funcs.push_back({g_syms[i].value, g_syms[i].size, g_str + g_syms[i].name});
    std::sort(g_funcs.begin(), g_funcs.end(), [](const FuncSym& a, const FuncSym& b) { return a.start < b.start; });
    slog("dynamic: %u symbols, %zu defined functions, RELA %llu bytes, JMPREL %llu bytes", g_nsyms, g_funcs.size(),
         (unsigned long long)relasz, (unsigned long long)pltsz);

    // Step 1b: resolve symbols
    std::unordered_map<std::string, void*> shims;
    register_shims(shims);
    // OBBs: read directly from local portable assets/ if present, otherwise the dev split APKs
#ifdef G132A
    const std::string& main_apk  = g132a_res.main_apk;
    const std::string& patch_apk = g132a_res.patch_apk;
    vobb_register("/vobb/main.obb", main_apk.c_str(), g132a_res.main_obb_off, g132a_res.main_obb_len);
    vobb_register("/vobb/patch.obb", patch_apk.c_str(), g132a_res.patch_obb_off, g132a_res.patch_obb_len);
#ifdef G141
    { extern void g141_build(const char*, uint64_t, uint64_t, const char*, uint64_t, uint64_t); g141_build(main_apk.c_str(), g132a_res.main_obb_off, g132a_res.main_obb_len, patch_apk.c_str(), g132a_res.patch_obb_off, g132a_res.patch_obb_len); }   // G14.1: files of the mods
#endif
#else
    std::string main_apk  = file_exists("assets/split_assets_main.config.astc.apk")  ? "assets/split_assets_main.config.astc.apk"  : "E:/Project noble/split_assets_main.config.astc.apk";
    std::string patch_apk = file_exists("assets/split_assets_patch.config.astc.apk") ? "assets/split_assets_patch.config.astc.apk" : "E:/Project noble/split_assets_patch.config.astc.apk";
    vobb_register("/vobb/main.obb", main_apk.c_str(), 444, 567171878ull);
    vobb_register("/vobb/patch.obb", patch_apk.c_str(), 444, 35378ull);
#ifdef G141
    { extern void g141_build(const char*, uint64_t, uint64_t, const char*, uint64_t, uint64_t); g141_build(main_apk.c_str(), 444, 567171878ull, patch_apk.c_str(), 444, 35378ull); }   // G14.1: files of the mods
#endif
#endif
    if (!platform_init(angle_dir, win_w, win_h, shims)) { slog("platform init failed"); return 6; }
    std::vector<uint64_t> resolved(g_nsyms, 0);
    int implemented = 0, stubbed = 0;
    for (uint32_t i = 1; i < g_nsyms; ++i) {
        Sym& s = g_syms[i];
        const char* name = g_str + s.name;
        if (s.shndx) { resolved[i] = (uint64_t)B + s.value; continue; }
        auto it = shims.find(name);
        if (it != shims.end()) { resolved[i] = (uint64_t)it->second; ++implemented; continue; }
        if ((s.info & 0xf) == 1) {  // OBJECT import without a shim: zeroed storage
            resolved[i] = (uint64_t)calloc(1, 4096); slog("data import without shim: %s (zeroed 4 KB)", name); ++stubbed; continue;
        }
        uint32_t idx = (uint32_t)g_missing.size();
        g_missing.push_back(name); g_missing_calls.push_back(new std::atomic<long long>(0));
        resolved[i] = (uint64_t)make_thunk(idx, (void*)&missing_import); ++stubbed;
    }
    slog("STEP 1b: imports: %d resolved to implemented shims, %d to logging stubs", implemented, stubbed);
    {
        std::string list;
        for (auto& m : g_missing) { list += m; list += ' '; }
        slog("  logging stubs: %s", list.c_str());
    }

    // Step 1c: relocations
    long counts[64] = {0}; long unknown = 0;
    auto apply = [&](uint64_t start, uint64_t size) {
        for (Rela* r = (Rela*)(B + start); (uint8_t*)r < B + start + size; ++r) {
            uint32_t type = (uint32_t)r->info, si = (uint32_t)(r->info >> 32);
            uint64_t* where_ = (uint64_t*)(B + r->offset);
            switch (type) {
            case 8: *where_ = (uint64_t)B + r->addend; break;              // RELATIVE
            case 1: *where_ = resolved[si] + r->addend; break;             // 64
            case 6: case 7: *where_ = resolved[si]; break;                 // GLOB_DAT, JUMP_SLOT
            default: ++unknown; break;
            }
            if (type < 64) ++counts[type];
        }
    };
    apply(rela, relasz); apply(jmprel, pltsz);
    slog("STEP 1c: relocations RELATIVE=%ld 64=%ld GLOB_DAT=%ld JUMP_SLOT=%ld unknown=%ld", counts[8], counts[1], counts[6], counts[7], unknown);
    if (unknown) { slog("unsupported relocation types present; stopping"); return 4; }

    // Step 1d: canary reads  mov/xor reg, fs:[0x28]  (9 bytes) -> reg, [rip+guard] + 2-byte nop
    uint64_t* guard = (uint64_t*)(B + img);
    *guard = 0x5EED0B1E5ADC0D00ull;
    long patched = 0;
    for (uint64_t o = g_text_lo; o + 9 <= g_text_hi; ++o) {
        uint8_t* p = B + o;
        if (p[0] == 0x64 && (p[1] & 0xF0) == 0x40 && (p[2] == 0x8B || p[2] == 0x33) && (p[3] & 0xC7) == 0x04 && p[4] == 0x25 &&
            p[5] == 0x28 && p[6] == 0 && p[7] == 0 && p[8] == 0) {
            uint8_t rex = p[1], op = p[2], modrm = (uint8_t)((p[3] & 0x38) | 0x05);
            int32_t disp = (int32_t)((int64_t)(uint8_t*)guard - (int64_t)(p + 7));
            p[0] = rex; p[1] = op; p[2] = modrm; memcpy(p + 3, &disp, 4); p[7] = 0x66; p[8] = 0x90;
            ++patched; o += 8;
        }
    }
    slog("STEP 1d: stack-canary reads rewritten in memory: %ld (G1 static count: 12618)", patched);
    if (patched != 12618) { slog("canary count differs from G1; stopping to avoid rewriting wrong bytes"); return 5; }
    FlushInstructionCache(GetCurrentProcess(), B, img);
    AddVectoredExceptionHandler(1, veh);
    g_stack_dump = stack_scan;
    g_find_sym = find_symbol;
    install_direct_look_hook();
    install_set_vis_hook();
#ifdef G1011
    install_ctl_dtor_hook();   // G10.1.1
#ifdef G104B
    {
        extern void platform_set_queue_resize_fn(void*);
        uint64_t a_qr = find_symbol("_ZN8Graphics17queueScreenResizeEii");
        if (a_qr) { platform_set_queue_resize_fn((void*)a_qr); slog("G10.4b Graphics::queueScreenResize resolved at %p", (void*)a_qr); }
        else slog("G10.4b WARNING: Graphics::queueScreenResize NOT found");
    }
#endif
#endif
    install_frame_wait();   // G7.1c
    install_g73();   // G7.3
    install_g77(img);   // G7.7
    resolve_pc_commands();
    platform_apply_default_pc_mode();   // G6.6c: after the engine keyboard is known
    install_quick_turn_guard(img);
    mods_install(B, img, find_symbol);   // G8.2: after G7.13, so on_save runs before its hook
#ifdef G9DIAG
    { extern void g9diag_install(uint8_t*, uint64_t (*)(const char*)); g9diag_install(B, find_symbol); }   // G9.3a: tutorial darkening diagnostic (g9diag.exe only)
#endif
#ifdef G9TEXT
    { extern void g9text_install(uint8_t*); g9text_install(B); }   // G9.3d: PC wording for the tutorial texts (g9text.exe only)
#endif
#ifdef G93E
    { extern void g93e_install(uint8_t*, uint64_t (*)(const char*)); g93e_install(B, find_symbol); }   // G9.3e (g93e.exe only)
#endif
#ifdef G93F
    { extern void g93f_install(uint8_t*, uint64_t (*)(const char*)); g93f_install(B, find_symbol); }   // G9.3f (g93f.exe only)
#endif
#ifdef G94
    { extern void g94_install(uint8_t*, uint64_t (*)(const char*)); g94_install(B, find_symbol); }   // G9.4a: video ads removed (g94.exe only)
#endif
#ifdef G91
    { extern void g91_install(uint8_t*); g91_install(B); }   // G9.1: fast open (g91.exe only)
#endif
#ifdef G92B
    { extern void g92b_install(uint8_t*, uint64_t (*)(const char*)); g92b_install(B, find_symbol); }   // G9.2b: GOLD tab and gold "+" removed
#ifdef G95
    { extern void g95_install(uint8_t*, uint64_t (*)(const char*)); g95_install(B, find_symbol); }   // G9.5 probe: mouse wheel
#endif
#ifdef G96D
    { extern void g96d_install(uint8_t*, uint64_t (*)(const char*)); g96d_install(B, find_symbol); }   // G9.6d: PC controls row in Options > CONTROLS
#endif
#ifdef G98
    { extern void g98_install(uint8_t*, uint64_t (*)(const char*)); g98_install(B, find_symbol); }     // G9.8: Pause -> Options directly + battle RETREAT
#endif
#ifdef G99
    { extern void g99_install(uint8_t*, uint64_t (*)(const char*)); g99_install(B, find_symbol); }     // G9.9: OptionsWindow Kroma Studio reskin
#endif
#ifdef G111
    { extern void g111_install(uint8_t*, uint64_t (*)(const char*)); g111_install(B, find_symbol); }   // G11.1
#ifdef G111D
#ifdef G132A
    { extern void g111d_apply_groundprops_patch_mem(uint8_t*, const uint8_t*, size_t); g111d_apply_groundprops_patch_mem(B, g_file.data(), g_file.size()); }   // G11.1d + G13.2a (in-memory .so)
#else
    { extern void g111d_apply_groundprops_patch(uint8_t*, const char*); g111d_apply_groundprops_patch(B, lib.c_str()); }   // G11.1d
#endif
#endif
#ifdef G121
    {
        extern void g121_install(uint8_t*, uint64_t (*)(const char*));
        extern void g121_preflight_recover(const std::string&);
        g121_install(B, find_symbol);
        g121_preflight_recover(g_run_dir + "/internal");
    }
#endif
#ifdef G122
    { extern void g122_install(uint8_t*, uint64_t (*)(const char*)); g122_install(B, find_symbol); }
#endif
#ifdef G111C_DIAG
    { extern void g111c_set_game_base(uint8_t*, size_t); g111c_set_game_base(B, 0x1900000); }
#endif
#endif
#ifdef G99F
    { extern void g99f_install(uint8_t*, uint64_t (*)(const char*)); g99f_install(B, find_symbol); }   // G9.9f: Director Mode Part 1
#endif
#ifdef G96C
    { extern void g96c_install(uint8_t*, uint64_t (*)(const char*)); g96c_install(B, find_symbol); }   // G9.6c probe: row in Options > CONTROLS
#endif
#endif
#ifdef G15_TRAILER
    { extern void g152_install(uint8_t*, uint64_t (*)(const char*)); g152_install(B, find_symbol); }   // G15.2: trailer build only
#ifdef G171
    { extern void g171_install(uint8_t*, uint64_t (*)(const char*)); g171_install(B, find_symbol); }   // G17.1: machinima probe
#endif
#endif
    slog("POINT REACHED: image loaded, relocated and imports resolved");

    // Steps 2+: run on a thread with an 8 MB committed stack (the library has no Windows stack probes)
    RunArgs ra{init_array, init_arraysz / 8, seconds, java_entries};
    HANDLE h = CreateThread(nullptr, 8u << 20, run_thread, &ra, 0, nullptr);
    (void)h;
    slog("G7.1c timer: timeBeginPeriod(1) -> %u (0 = ok)", (unsigned)g71c_timer);
    // main thread: pump window messages until the deadline; run scripted clicks/shots
    std::sort(acts.begin(), acts.end(), [](const Act& x, const Act& y) { return x.t < y.t; });
    size_t ai = 0; ULONGLONG t0 = GetTickCount64(); bool quit = false;
    while (!quit) {
        double now = (GetTickCount64() - t0) / 1000.0;
        if (seconds > 0 && now >= seconds) break;
        if (!cmd_file.empty() && GetFileAttributesA(cmd_file.c_str()) != INVALID_FILE_ATTRIBUTES) {
            std::string taken = cmd_file + ".taken";
            DeleteFileA(taken.c_str());
            if (MoveFileA(cmd_file.c_str(), taken.c_str())) {
                FILE* cf = fopen(taken.c_str(), "r"); char line[256]; double at = now;
                while (cf && fgets(line, sizeof line, cf)) {
                    int x1, y1, x2, y2; double d; char w[32] = {0};
                    if (sscanf(line, "%31s", w) != 1) continue;
                    slog("cmd: %s", line);
                    std::string c = w;
                    if (c == "wait" && sscanf(line, "%*s %lf", &d) == 1) at += d;
                    else if (c == "shot") acts.push_back({at, 1, 0, 0});
                    else if (c == "esc") acts.push_back({at, 2, 0, 0});
                    else if (c == "enter") acts.push_back({at, 3, 0, 0});
                    else if (c == "quit") acts.push_back({at, 6, 0, 0});
                    else if (c == "key") { char k[32], st[16]; if (sscanf(line, "%*s %31s %15s", k, st) == 2 && vk_from_name(k)) acts.push_back({at, 7, vk_from_name(k), !strcmp(st, "down")}); }
                    else if (c == "press") { char k[32]; double hold = 0.1; if (sscanf(line, "%*s %31s %lf", k, &hold) >= 1 && vk_from_name(k)) {
                        acts.push_back({at, 7, vk_from_name(k), 1}); acts.push_back({at + hold, 7, vk_from_name(k), 0}); at += hold + 0.05; } }
                    else if (c == "hold") { char k[32]; if (sscanf(line, "%*s %31s %lf", k, &d) == 2 && vk_from_name(k)) {
                        acts.push_back({at, 7, vk_from_name(k), 1}); acts.push_back({at + d, 7, vk_from_name(k), 0}); } }
                    else if (c == "look" && sscanf(line, "%*s %d %d %lf", &x1, &y1, &d) == 3) {
                        int n = std::max(2, (int)(d * 60)); for (int k = 0; k < n; ++k) acts.push_back({at + d * k / n, 8, x1 / n, y1 / n}); at += d + 0.05; }
                    // G6.2 settings test: real OS input through SendInput (raw input / focus / panel see it like a device)
                    else if (c == "focus") acts.push_back({at, 10, 0, 0});
                    // G6.5 focus test: another program takes the foreground (Notepad); "unblur" closes it
                    else if (c == "blur") acts.push_back({at, 15, 0, 0});
                    else if (c == "unblur") acts.push_back({at, 16, 0, 0});
                    else if (c == "osdown" || c == "osup") { char k[32]; if (sscanf(line, "%*s %31s", k) == 1 && vk_from_name(k)) acts.push_back({at, 12, vk_from_name(k), c == "osdown"}); }
                    else if (c == "alttab") acts.push_back({at, 17, 0, 0});
#ifdef G95
                    else if (c == "oswheel" && sscanf(line, "%*s %d %d %d", &x1, &y1, &x2) == 3) { acts.push_back({at, 13, x1, y1}); acts.push_back({at + 0.05, 22, x2, 0}); at += 0.15; }   // G9.5 test only
#endif
#ifdef G101
                    // G10.1 test-only window commands (only reachable through --cmd-file)
                    else if (c == "winsize" || c == "winmove") { if (sscanf(line, "%*s %d %d", &x1, &y1) == 2) { wcmds.push_back({c, x1, y1}); acts.push_back({at, 18, (int)wcmds.size() - 1, 0}); } }
                    else if (c == "maximize" || c == "minimize" || c == "restore" || c == "altenter") { wcmds.push_back({c, 0, 0}); acts.push_back({at, 18, (int)wcmds.size() - 1, 0}); }
                    else if (c == "crash") acts.push_back({at, 19, 0, 0});
#endif
                    else if (c == "osmove" && sscanf(line, "%*s %d %d %lf", &x1, &y1, &d) == 3) {
                        int n = std::max(2, (int)(d * 100)); int sx = 0, sy = 0;
                        for (int k = 1; k <= n; ++k) { int ex = x1 * k / n, ey = y1 * k / n; acts.push_back({at + d * k / n, 11, ex - sx, ey - sy}); sx = ex; sy = ey; }
                        at += d + 0.05; }
                    else if (c == "oskey") { char k[32]; if (sscanf(line, "%*s %31s", k) == 1 && vk_from_name(k)) { acts.push_back({at, 12, vk_from_name(k), 1}); acts.push_back({at + 0.08, 12, vk_from_name(k), 0}); at += 0.15; } }
                    else if (c == "osclick" && sscanf(line, "%*s %d %d", &x1, &y1) == 2) { acts.push_back({at, 13, x1, y1}); acts.push_back({at + 0.05, 14, 1, 0}); acts.push_back({at + 0.15, 14, 0, 0}); at += 0.25; }
                    else if (c == "osdrag" && sscanf(line, "%*s %d %d %d %d %lf", &x1, &y1, &x2, &y2, &d) == 5) {
                        acts.push_back({at, 13, x1, y1}); acts.push_back({at + 0.05, 14, 1, 0}); int n = std::max(2, (int)(d * 30));
                        for (int k = 1; k <= n; ++k) acts.push_back({at + 0.05 + d * k / n, 13, x1 + (x2 - x1) * k / n, y1 + (y2 - y1) * k / n});
                        acts.push_back({at + d + 0.15, 14, 0, 0}); at += d + 0.25; }
                    else if (c == "bind") { char a2[64], k[32]; if (sscanf(line, "%*s %63s %31s", a2, k) == 2) { binds.push_back({a2, k}); acts.push_back({at, 9, (int)binds.size() - 1, 0}); } }
                    else if (c == "click" && sscanf(line, "%*s %d %d", &x1, &y1) == 2) { acts.push_back({at, 0, x1, y1}); acts.push_back({at + 0.15, 4, x1, y1}); at += 0.2; }
#ifdef G96D3B
                    else if (c == "rclick" && sscanf(line, "%*s %d %d", &x1, &y1) == 2) { acts.push_back({at, 23, x1, y1}); acts.push_back({at + 0.12, 24, x1, y1}); at += 0.2; }
                    else if (c == "mclick" && sscanf(line, "%*s %d %d", &x1, &y1) == 2) { acts.push_back({at, 25, x1, y1}); acts.push_back({at + 0.12, 26, x1, y1}); at += 0.2; }
#endif
#ifdef G111
                    else if (c == "pwheel" && sscanf(line, "%*s %d", &x1) == 1) { acts.push_back({at, 27, x1, 0}); at += 0.15; }
#endif
                    else if (c == "drag" && sscanf(line, "%*s %d %d %d %d %lf", &x1, &y1, &x2, &y2, &d) == 5) {
                        acts.push_back({at, 0, x1, y1}); int n = std::max(2, (int)(d * 30));
                        for (int k = 1; k <= n; ++k) acts.push_back({at + d * k / n, 5, x1 + (x2 - x1) * k / n, y1 + (y2 - y1) * k / n});
                        acts.push_back({at + d + 0.05, 4, x2, y2}); at += d + 0.1;
                    }
                }
                if (cf) fclose(cf);
                std::stable_sort(acts.begin() + ai, acts.end(), [](const Act& x, const Act& y) { return x.t < y.t; });
            }
        }
        MSG msg; while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) { if (msg.message == WM_QUIT) quit = true; TranslateMessage(&msg); DispatchMessageA(&msg); }
        while (ai < acts.size() && acts[ai].t <= now) {
            Act& a = acts[ai++]; HWND hw = platform_hwnd();
            if (a.kind == 1) { slog("script t=%.1f: screenshot request", now); platform_request_shot(); }
            else if (a.kind == 3) { slog("script t=%.1f: Enter", now); PostMessageA(hw, WM_KEYDOWN, VK_RETURN, 0); PostMessageA(hw, WM_KEYUP, VK_RETURN, 0xC0000001); }
            else if (a.kind == 2) { slog("script t=%.1f: Esc", now); PostMessageA(hw, WM_KEYDOWN, VK_ESCAPE, 0); PostMessageA(hw, WM_KEYUP, VK_ESCAPE, 0xC0000001); }
            else if (a.kind == 7) { post_input(hw, a.x, a.y != 0); }
#ifdef G96D3B
            else if (a.kind == 23) { PostMessageA(hw, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(a.x, a.y)); }
            else if (a.kind == 24) { PostMessageA(hw, WM_RBUTTONUP, 0, MAKELPARAM(a.x, a.y)); }
            else if (a.kind == 25) { PostMessageA(hw, WM_MBUTTONDOWN, MK_MBUTTON, MAKELPARAM(a.x, a.y)); }
            else if (a.kind == 26) { PostMessageA(hw, WM_MBUTTONUP, 0, MAKELPARAM(a.x, a.y)); }
#endif
#ifdef G111
            else if (a.kind == 27) { PostMessageA(hw, WM_MOUSEWHEEL, MAKEWPARAM(0, (short)a.x), MAKELPARAM(640, 360)); }
#endif
            else if (a.kind == 8) { PostMessageA(hw, WM_APP + 2, (WPARAM)(int)a.x, (LPARAM)(int)a.y); }
            else if (a.kind == 9) { platform_bind(binds[a.x].first, binds[a.x].second); }
            else if (a.kind == 10) { keybd_event(VK_MENU, 0, 0, 0); keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0); SetForegroundWindow(hw);
                                     slog("script t=%.1f: focus -> foreground is game window: %d", now, (int)(GetForegroundWindow() == hw)); }
            else if (a.kind == 11) { INPUT in{}; in.type = INPUT_MOUSE; in.mi.dx = a.x; in.mi.dy = a.y; in.mi.dwFlags = MOUSEEVENTF_MOVE; SendInput(1, &in, sizeof in); }
            else if (a.kind == 12) { INPUT in{}; in.type = INPUT_KEYBOARD; in.ki.wVk = (WORD)a.x; in.ki.dwFlags = a.y ? 0 : KEYEVENTF_KEYUP; SendInput(1, &in, sizeof in);
                                     if (a.y) slog("script t=%.1f: OS key %d (foreground game=%d)", now, a.x, (int)(GetForegroundWindow() == hw)); }
            else if (a.kind == 13) { POINT p{a.x, a.y}; ClientToScreen(hw, &p); SetCursorPos(p.x, p.y);
                                     HWND under = WindowFromPoint(p); char cls[64] = ""; if (under) GetClassNameA(GetAncestor(under, GA_ROOT), cls, sizeof cls);
                                     static double s_last = -1; if (now - s_last > 0.5) slog("script t=%.2f: cursor at screen (%ld,%ld), window under it: %s ('%s')", now, p.x, p.y, GetAncestor(under, GA_ROOT) == hw ? "GAME" : "other", cls);
                                     s_last = now; }
            else if (a.kind == 14) { INPUT in{}; in.type = INPUT_MOUSE; in.mi.dwFlags = a.x ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP; SendInput(1, &in, sizeof in);
                                     POINT p; GetCursorPos(&p); ScreenToClient(hw, &p); slog("script t=%.2f: OS left %s at client (%ld,%ld)", now, a.x ? "down" : "up", p.x, p.y); }
            else if (a.kind == 15) {
                STARTUPINFOA si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{}; char cl[] = "notepad.exe";
                if (CreateProcessA(nullptr, cl, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
                    WaitForInputIdle(pi.hProcess, 5000); g_blur_proc = pi.hProcess; CloseHandle(pi.hThread);
                    for (int k = 0; k < 100 && GetForegroundWindow() == hw; ++k) Sleep(20);
                    HWND np = GetForegroundWindow(); DWORD pid = 0; GetWindowThreadProcessId(np, &pid);
                    if (np != hw && pid == pi.dwProcessId) SetWindowPos(np, nullptr, 0, 0, 60, 60, SWP_NOZORDER | SWP_NOACTIVATE);   // off the game window
                }
                slog("script t=%.1f: blur (Notepad started) -> foreground is game window: %d", now, (int)(GetForegroundWindow() == hw));
            }
            else if (a.kind == 16) { if (g_blur_proc) { TerminateProcess(g_blur_proc, 0); CloseHandle(g_blur_proc); g_blur_proc = nullptr; }
                                     slog("script t=%.1f: unblur (Notepad closed) -> foreground is game window: %d", now, (int)(GetForegroundWindow() == hw)); }
#ifdef G101
            else if (a.kind == 18) { slog("script t=%.1f: window %s %d %d", now, wcmds[a.x].c.c_str(), wcmds[a.x].a, wcmds[a.x].b); platform_test_window(wcmds[a.x].c, wcmds[a.x].a, wcmds[a.x].b); }
#ifdef G95
            else if (a.kind == 22) { INPUT in{}; in.type = INPUT_MOUSE; in.mi.dwFlags = MOUSEEVENTF_WHEEL; in.mi.mouseData = (DWORD)a.x; SendInput(1, &in, sizeof in);
                                     slog("script t=%.2f: OS wheel %d", now, a.x); }
#endif
            else if (a.kind == 19) { slog("script t=%.1f: TEST CRASH (null write on the window thread, test command only)", now); fflush(nullptr); *(volatile int*)(uintptr_t)8 = 1; }
#endif
            else if (a.kind == 17) {   // Alt+Tab as a user does it: Alt down, Tab, Alt up (OS input)
                INPUT in[4] = {}; for (auto& i : in) i.type = INPUT_KEYBOARD;
                in[0].ki.wVk = VK_MENU; in[1].ki.wVk = VK_TAB; in[2].ki.wVk = VK_TAB; in[2].ki.dwFlags = KEYEVENTF_KEYUP;
                in[3].ki.wVk = VK_MENU; in[3].ki.dwFlags = KEYEVENTF_KEYUP;
                for (int k = 0; k < 4; ++k) { SendInput(1, &in[k], sizeof(INPUT)); Sleep(k == 2 ? 250 : 80); }
                Sleep(300); slog("script t=%.1f: Alt+Tab -> foreground is game window: %d", now, (int)(GetForegroundWindow() == hw));
            }
            else if (a.kind == 6) { slog("script t=%.1f: quit requested", now); quit = true; }
            else if (a.kind == 5) { PostMessageA(hw, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(a.x, a.y)); }
            else if (a.kind == 0) { slog("script t=%.2f: press at (%d,%d)", now, a.x, a.y); PostMessageA(hw, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(a.x, a.y)); }
            else { slog("script t=%.2f: release at (%d,%d)", now, a.x, a.y); PostMessageA(hw, WM_LBUTTONUP, 0, MAKELPARAM(a.x, a.y)); }
        }
        platform_tick();
        Sleep(5);
    }
    slog("END after %s; last stage=%ld", quit ? "quit (window closed or quit command)" : "observation window", g_stage);
    if (quit) {
        InterlockedExchange(&g_quit_req, 1);
#ifdef G101
        InterlockedExchange(&g_quit_req_g101, 1);   // releases a held frame loop so the game can take the exit lifecycle
#endif
        ULONGLONG until = GetTickCount64() + 20000;   // the UI thread delivers the lifecycle; keep the window messages flowing
        while (!g_quit_done && GetTickCount64() < until) { MSG msg; while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageA(&msg); Sleep(10); }
        slog("shutdown %s; waiting 3 s for writer threads", g_quit_done ? "completed" : "TIMED OUT (lifecycle not finished in 20 s)");
        Sleep(3000);
    }
#ifdef G101
    platform_save_window_state();   // G10.1: only if something changed
    platform_g101_stats();
#endif
    timeEndPeriod(1);   // G7.1c
    platform_release_cursor();
    platform_stats();
#ifdef G103A
    { extern void g103a_shutdown(); g103a_shutdown(); }
#endif
    slog("APK-range OBB bytes read: %lld", vobb_bytes_read());
    std::string summary;
    for (size_t i = 0; i < g_missing.size(); ++i)
        if (g_missing_calls[i]->load()) summary += g_missing[i] + "x" + std::to_string(g_missing_calls[i]->load()) + " ";
    slog("unimplemented imports actually called: %s", summary.empty() ? "(none)" : summary.c_str());
    fflush(nullptr);
    ExitProcess(0);
}
