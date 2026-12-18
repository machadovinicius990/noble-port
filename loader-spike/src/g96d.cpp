// G9.6d step 1 (built only into build/g96d1.exe and later G9.6d builds, -DG96D, on top of g96). Memory only.
// The row "PC CONTROLS | EDIT" in the game's own Options > CONTROLS tab, made by the game itself
// (GameOptionsList::addButtonOption), and its tap recognised; step 1 only logs the tap (no panel yet).
//  - The Options list of this game is OptionsList (subclass of GameOptionsList); its addOptionsFor (vtable entry
//    image+0x162c610 -> 0x1057970) is wrapped: after the original, on the "Controls" tab, outside battle, the row is
//    added. No duplicate: the game clears the list before it rebuilds a tab, and the Hub reuses the built list
//    without calling addOptionsFor again (measured, G9.6c/T1). OptionsList::getButton is NOT a lookup: it builds a
//    new LabelButton (0x105b4d0, used by addButtonOption), so it must not be used to look a row up.
//  - The tap reaches OptionsList::optionChanged (entry image+0x162c578 -> 0x105a210). addButtonOption stores the
//    option name in the tapped button itself (+0x50, std::string, 0x10e2a83); the wrapper compares that name with
//    ours. Nothing is kept between calls: no list or button pointer is stored, so nothing can dangle.
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
bool platform_in_battle();   // platform.cpp (G9.6d): battle environment updated within the last 300 ms
static uint8_t* GB = nullptr;
static unsigned long long off_of(const void* p) { uint64_t v = (uint64_t)p, b = (uint64_t)GB; return v >= b ? v - b : 0; }
static bool rd(const void* p, void* out, size_t n) { SIZE_T got = 0; return ReadProcessMemory(GetCurrentProcess(), p, out, n, &got) && got == n; }
static bool swap_at(uint64_t at_off, uint64_t expect_off, void* repl, void** orig, const char* what) {
    void** at = (void**)(GB + at_off); void* expect = GB + expect_off;
    if (*at != expect) { slog("G9.6d %s NOT installed: image+0x%llx holds image+0x%llx, expected 0x%llx", what, (unsigned long long)at_off, off_of(*at), (unsigned long long)expect_off); return false; }
    DWORD old; if (!VirtualProtect(at, 8, PAGE_READWRITE, &old)) return false;
    *at = repl; VirtualProtect(at, 8, old, &old); if (orig) *orig = expect; return true;
}
// libc++ (NDK) std::string: short form (byte 0 = length * 2, even) or long form (byte 0 odd, size at +8, data at +16)
struct ShortStr { uint8_t b[24]; };
static ShortStr sso(const char* s) { ShortStr r{}; size_t n = strlen(s); if (n > 22) n = 22; r.b[0] = (uint8_t)(n * 2); memcpy(r.b + 1, s, n); return r; }
static bool str_text(const void* str, char* out, size_t cap) {
    out[0] = 0; uint8_t b[24]; if (!str || !rd(str, b, 24)) return false;
    if (!(b[0] & 1)) { size_t n = b[0] >> 1; if (n > 22) return false; if (n >= cap) n = cap - 1; memcpy(out, b + 1, n); out[n] = 0; return true; }
    uint64_t n = 0; const char* p = nullptr; memcpy(&n, b + 8, 8); memcpy(&p, b + 16, 8);
    if (n > 4096 || !p) return false; if (n >= cap) n = cap - 1; if (!rd(p, out, n)) { out[0] = 0; return false; } out[n] = 0; return true;
}
static const char* kRow = "PC controls", *kButton = "Edit";   // the option name; no game option uses it
typedef void (SYSV* PFN_aof)(void*, void*, bool);
typedef void (SYSV* PFN_handler)(void*, void*);
typedef void (SYSV* PFN_addbtn)(void*, const void*, const void*);
static PFN_aof o_aof; static PFN_handler o_changed; static PFN_addbtn f_addbtn;
static SYSV void h_aof(void* self, void* cat, bool flag) {
    o_aof(self, cat, flag);
    char name[64]; if (!str_text(cat, name, sizeof name) || _stricmp(name, "Controls") != 0) return;
    // Battle test: the battle heartbeat (Environment::update within 300 ms) OR Game::environment is an Environment (the
    // battle class). The second covers the pause Options list, which the game builds while the battle loads, before
    // the first Environment::update (measured, T1 run 2). Read with ReadProcessMemory; nothing stored.
    void* env = nullptr; void* vt = nullptr;
    rd(GB + 0x183c8d0, &env, 8); if (env) rd(env, &vt, 8);
    const bool env_battle = vt == (void*)(GB + 0x15c0a10 + 0x10);
    if (platform_in_battle() || env_battle) { slog("G9.6d: Controls tab built in battle (list %p, flag %d, heartbeat %d, env %p vtable image+0x%llx): PC controls row not added", self, (int)flag, (int)platform_in_battle(), env, off_of(vt)); return; }
    ShortStr r = sso(kRow), b = sso(kButton);
    f_addbtn(self, &r, &b);
    slog("G9.6d: Controls tab (list %p, flag %d, env %p vtable image+0x%llx): row 'PC controls | Edit' added", self, (int)flag, env, off_of(vt));
}
static SYSV void h_changed(void* self, void* ev) {
    void* sender = nullptr; char nm[64] = "";
    if (ev && rd((uint8_t*)ev + 0x10, &sender, 8) && sender && str_text((uint8_t*)sender + 0x50, nm, sizeof nm) && !strcmp(nm, kRow)) {
        slog("G9.6d: 'PC controls | Edit' tapped (list %p, button %p): panel not in this build (step 1), tap only logged", self, sender);
        return;   // our option: the game's handler does not know it
    }
    o_changed(self, ev);
}
#ifdef G96D2
#include <string>
#include <vector>
// ---- G9.6d step 2 (build/g96d2.exe, -DG96D2 on top of -DG96D). Memory only. All game calls on the game thread. ----
// (a) New order of the Controls tab (G9_6D_ORDER_READING.md, accepted): after the original builds the tab and our row is
//     added, the game's own List::setItemIndex (slot 0xb78: remove without disposing + addItemAt + draw) moves our row
//     to the first index of the tab and AUTO ATTACK, AUTO AIM to the end, in that order. The two are found by the setting they bind
//     (Game3DEnvironment::autoAttack image+0x1832c18, autoAim image+0x1832c14, 4th argument of addOption int*, slot
//     0xcc0), each one only when that addOption added exactly one list item; if either is missing, neither moves.
//     Nothing is recreated. In battle (pause Options) the original order is kept and no row is added (user decision).
// (b) Read-only panel opened by the row: a plain game Window (0xf00 bytes, as GameOptionsList::getInputActionWindow
//     does) with a background skin and a GameOptionsList inside, one addButtonOption row per action with its current
//     keys; Layer2D::addWindow on OriginApplication::topLayer and Window::open(true, -1). Esc is the game's Back (G9.4d),
//     which closes the top window. The loader keeps only the window and list pointers and clears them in their
//     destructors (vtable slots 0 and 8 of Window and of GameOptionsList, which only exact Window / GameOptionsList
//     objects use: the game's OptionsList has its own vtable). A tap on a panel row is only logged (read only).
template <class F> static F vfn(void* obj, unsigned slot) { void** vt = *(void***)obj; return (F)vt[slot / 8]; }
static int  l_count(void* l) { return vfn<int (SYSV*)(void*)>(l, 0xba8)(l); }
static void* l_at(void* l, int i) { return vfn<void* (SYSV*)(void*, int)>(l, 0xb90)(l, i); }
static int  l_index(void* l, void* o) { return vfn<int (SYSV*)(void*, void*)>(l, 0xb80)(l, o); }
static void l_move(void* l, void* o, int i) { vfn<void (SYSV*)(void*, void*, int)>(l, 0xb78)(l, o, i); }
static bool in_battle_now(void** env_out, void** vt_out) {
    void* env = nullptr; void* vt = nullptr; rd(GB + 0x183c8d0, &env, 8); if (env) rd(env, &vt, 8);
    *env_out = env; *vt_out = vt; return platform_in_battle() || vt == (void*)(GB + 0x15c0a10 + 0x10);
}
// order capture, valid only during our call of the original addOptionsFor of the Controls tab (game thread)
static void* cap_list = nullptr; static void* cap_aa = nullptr; static void* cap_aim = nullptr; static int cap_aa_n = 0, cap_aim_n = 0;
typedef uint64_t (SYSV* PFN_addopt)(void*, const void*, const void*, const void*, int*);
static PFN_addopt o_addopt;
static SYSV uint64_t h_addopt(void* self, const void* a, const void* b, const void* c, int* p) {
    int* aa = (int*)(GB + 0x1832c18); int* aim = (int*)(GB + 0x1832c14);
    const bool watch = self && self == cap_list && (p == aa || p == aim);
    const int n0 = watch ? l_count(self) : 0;
    uint64_t r = o_addopt(self, a, b, c, p);
    if (watch) {
        const int n1 = l_count(self); void* it = n1 == n0 + 1 ? l_at(self, n1 - 1) : nullptr;
        if (p == aa) { cap_aa = it; ++cap_aa_n; } else { cap_aim = it; ++cap_aim_n; }
        slog("G9.6d order: addOption bound to %s added %d item(s) -> %p", p == aa ? "autoAttack" : "autoAim", n1 - n0, it);
    }
    return r;
}
static SYSV void h_aof2(void* self, void* cat, bool flag) {
    char name[64]; const bool ctl = str_text(cat, name, sizeof name) && _stricmp(name, "Controls") == 0;
    void* env; void* vt; const bool battle = ctl && in_battle_now(&env, &vt);
    if (ctl && !battle) { cap_list = self; cap_aa = cap_aim = nullptr; cap_aa_n = cap_aim_n = 0; }
    // flag true: the original clears the list first, so the tab starts at index 0; flag false (OptionsList::addDefaultOptions
    // builds every tab in one list without clearing, measured in T2 attempt 1): the tab starts after the items already there
    const int tab_start = flag ? 0 : l_count(self);
#ifdef G99B
    {
        extern bool g99b_handle_aof(void* self, const char* cat, bool flag, int tab_start, PFN_aof orig_aof, void* cat_str);
        if (g99b_handle_aof(self, name, flag, tab_start, o_aof, cat)) { cap_list = nullptr; return; }
    }
#endif
    o_aof(self, cat, flag);
    cap_list = nullptr;
    if (!ctl) return;
    {   // read-only trace of the 7 settings the tab binds (test evidence that each row changes the right setting)
        int gp = 0, aa = 0, am = 0, qt = 0, ix = 0, iy = 0; float se = 0;
        rd(GB + 0x16f8354, &gp, 4); rd(GB + 0x16f9f7c, &se, 4); rd(GB + 0x1832c18, &aa, 4); rd(GB + 0x1832c14, &am, 4);
        rd(GB + 0x16f905c, &qt, 4); rd(GB + 0x1832c24, &ix, 4); rd(GB + 0x1832c28, &iy, 4);
        slog("G9.6d settings: controller(gamePadEnabled)=%d sensitivity=%.3f autoAttack=%d autoAim=%d quickTurn=%d inverseLookX=%d inverseLookY=%d", gp, se, aa, am, qt, ix, iy);
    }
    if (battle) {
#ifdef G99G
        const int n0b = l_count(self);
        ShortStr rb = sso(kRow), bb = sso(kButton);
        f_addbtn(self, &rb, &bb);
        const int n1b = l_count(self); void* rowb = n1b == n0b + 1 ? l_at(self, n1b - 1) : nullptr;
        if (rowb) l_move(self, rowb, tab_start);
        slog("G9.9g: Controls tab built in battle: added 'PC controls | Edit' at index %d (tab_start=%d, total=%d)",
             rowb ? l_index(self, rowb) : -1, tab_start, l_count(self));
#else
        slog("G9.6d: Controls tab built in battle (list %p, flag %d, heartbeat %d, env %p vtable image+0x%llx): no PC row, original order kept", self, (int)flag, (int)platform_in_battle(), env, off_of(vt));
#endif
#ifdef G99D
        { extern void g99d_add_aim_slider(void*, int, bool); g99d_add_aim_slider(self, tab_start, true); }
#endif
        return;
    }
    const int n0 = l_count(self);
    ShortStr r = sso(kRow), b = sso(kButton);
    f_addbtn(self, &r, &b);
    const int n1 = l_count(self); void* row = n1 == n0 + 1 ? l_at(self, n1 - 1) : nullptr;
    if (row) l_move(self, row, tab_start);
    slog("G9.6d: Controls tab (list %p, flag %d): row 'PC controls | Edit' added (%d item) and moved to index %d (tab starts at %d)", self, (int)flag, n1 - n0, row ? l_index(self, row) : -1, tab_start);
    const bool ok = cap_aa && cap_aim && cap_aa_n == 1 && cap_aim_n == 1 && cap_aa != cap_aim && l_index(self, cap_aa) >= 0 && l_index(self, cap_aim) >= 0;
    if (ok) {
        const int was_aa = l_index(self, cap_aa), was_aim = l_index(self, cap_aim);
        l_move(self, cap_aa, l_count(self) - 1); l_move(self, cap_aim, l_count(self) - 1);
        slog("G9.6d order: AUTO ATTACK %d -> %d, AUTO AIM %d -> %d (of %d items); PC row at %d", was_aa, l_index(self, cap_aa), was_aim, l_index(self, cap_aim), l_count(self), row ? l_index(self, row) : -1);
    } else {
        slog("G9.6d order: AUTO ATTACK/AUTO AIM not both found once (attack %p x%d, aim %p x%d): neither moved", cap_aa, cap_aa_n, cap_aim, cap_aim_n);
    }
#ifdef G99D
    { extern void g99d_add_aim_slider(void*, int, bool); g99d_add_aim_slider(self, tab_start, false); }
#endif
}
// ---- read-only panel ----
typedef void* (SYSV* PFN_new)(size_t);
typedef void (SYSV* PFN_ctor)(void*);
typedef void (SYSV* PFN_golctor)(void*, float, float, int);
typedef void (SYSV* PFN_moveto)(void*, float, float, float);
typedef void (SYSV* PFN_focusadd)(void*, void*, int, int);
typedef void (SYSV* PFN_addwin)(void*, void*);
typedef void (SYSV* PFN_dtor)(void*);
static PFN_new f_new; static PFN_ctor f_winctor; static PFN_golctor f_golctor; static PFN_moveto f_moveto;
static PFN_focusadd f_focusadd; static PFN_addwin f_addwin;
static PFN_dtor o_wd2, o_wd0, o_gd2, o_gd0; static PFN_handler o_gchanged;
#ifdef G96D3B
#include <atomic>
#include <mutex>
#endif
static void* g_win = nullptr; static void* g_plist = nullptr;
#if defined(G15_TRAILER) && defined(G156A)
static void g156_gone(void*);   // G15.6a
static void g156_release(const char*);
static void g156_frame();
bool g156_open();
#endif
#ifdef G96D3B
static void g96d3b_on_win_gone(const char* why);
static void g96d3b_on_list_gone();
#endif
// windows handed back to the game for deletion (Layer2D::removeAndDeleteWindow -> OriginApplication::deleteObject, deferred,
// measured in T2 attempt 2): kept only to log when their destructor runs; never dereferenced
static void* g_retired[16]; static int g_nretired = 0;
static bool retired_hit(void* s, const char* what) {
    for (int i = 0; i < g_nretired; ++i) if (g_retired[i] == s) { slog("G9.6d panel: retired %s %p destroyed (deferred delete)", what, s); g_retired[i] = g_retired[--g_nretired]; return true; }
    return false;
}
static void retire(void* p) { if (p && g_nretired < 16) g_retired[g_nretired++] = p; }
static SYSV void h_wd2(void* s) {
#if defined(G15_TRAILER) && defined(G156A)
    g156_gone(s);
#endif
    if (s && s == g_win) { slog("G9.6d panel: window %p destroyed (Window D2)", s); g_win = nullptr;
#ifdef G96D3B
    g96d3b_on_win_gone("Window D2");
#endif
} else if (s) retired_hit(s, "window"); o_wd2(s); }
static SYSV void h_wd0(void* s) {
#if defined(G15_TRAILER) && defined(G156A)
    g156_gone(s);
#endif
    if (s && s == g_win) { slog("G9.6d panel: window %p destroyed (Window D0)", s); g_win = nullptr;
#ifdef G96D3B
    g96d3b_on_win_gone("Window D0");
#endif
} else if (s) retired_hit(s, "window"); o_wd0(s); }
static SYSV void h_gd2(void* s) { if (s && s == g_plist) { slog("G9.6d panel: list %p destroyed (GameOptionsList D2)", s); g_plist = nullptr;
#ifdef G96D3B
    g96d3b_on_list_gone();
#endif
} else if (s) retired_hit(s, "list"); o_gd2(s); }
static SYSV void h_gd0(void* s) { if (s && s == g_plist) { slog("G9.6d panel: list %p destroyed (GameOptionsList D0)", s); g_plist = nullptr;
#ifdef G96D3B
    g96d3b_on_list_gone();
#endif
} else if (s) retired_hit(s, "list"); o_gd0(s); }
static SYSV void h_gchanged(void* self, void* ev) {
    if (self && self == g_plist) {
        void* sender = nullptr; char nm[64] = "?";
        if (ev && rd((uint8_t*)ev + 0x10, &sender, 8) && sender) str_text((uint8_t*)sender + 0x50, nm, sizeof nm);
        slog("G9.6d panel: row '%s' tapped (read only in step 2): nothing changed", nm);
        return;
    }
    o_gchanged(self, ev);
}
int platform_action_count();
bool platform_action_row(int a, std::string* name, std::vector<std::string>* keys, bool* loader_action);
static const char* label_of(const std::string& a) {
    static const char* map[][2] = {{"move_forward", "MOVE FORWARD"}, {"move_back", "MOVE BACK"}, {"move_left", "MOVE LEFT"},
        {"move_right", "MOVE RIGHT"}, {"fire", "FIRE"}, {"aim", "AIM"}, {"reload", "RELOAD"}, 
#ifdef G161
        {"take_cover", "TELEPORT"}, {"shield", "SHIELD"}, {"tesla_shield", "TESLA SHIELD"},
#else
        {"take_cover", "TAKE COVER"},
#endif

        {"jump_cover", "JUMP COVER"}, {"run", "RUN"}, {"ammo", "AMMO MENU"}, {"command", "COMMAND MODE"}, {"pause", "PAUSE"},
        {"auto_battle", "AUTO BATTLE"}, {"melee_engage", "MELEE ENGAGE"},
        {"ab_view_left", "AUTO: VIEW LEFT"}, {"ab_view_right", "AUTO: VIEW RIGHT"},
        {"ab_view_down", "AUTO: VIEW DOWN"}, {"ab_speed", "AUTO: SPEED"},
        {"ammo_1", "AMMO 1"}, {"ammo_2", "AMMO 2"}, {"ammo_3", "AMMO 3"}, {"ammo_4", "AMMO 4"}, {"melee_critical", "MELEE CRITICAL"},
        {"melee_block", "MELEE BLOCK"}, {"pc_mode", "PC MODE"}, {"screenshot", "SCREENSHOT"}
#ifdef G99J
        , {"dir_toggle", "TOGGLE DIRECTOR"}, {"dir_pause", "PAUSE / RESUME"}, {"dir_hud", "SHOW / HIDE HUD"},
        {"dir_forward", "CAMERA FORWARD"}, {"dir_back", "CAMERA BACK"}, {"dir_left", "CAMERA LEFT"}, {"dir_right", "CAMERA RIGHT"},
        {"dir_up", "CAMERA UP"}, {"dir_down", "CAMERA DOWN"}, {"dir_speed", "CAMERA SPEED"},
        {"dir_fov_in", "FOV ZOOM IN"}, {"dir_fov_out", "FOV ZOOM OUT"}
#ifdef G99K
        , {"dir_tgt_next", "NEXT TARGET"}, {"dir_tgt_prev", "PREV TARGET"}, {"dir_cam_mode", "ORBIT / FOLLOW"},
        {"dir_autoorb", "AUTO ORBIT"}, {"dir_release", "RELEASE TARGET"}
#endif
#endif
    };
    for (auto& m : map) if (a == m[0]) return m[1];
    return nullptr;
}
#ifndef G96D3A
static void open_panel() {
    if (g_win) {
        void* w = g_win; const bool open = vfn<bool (SYSV*)(void*)>(w, 0xa88)(w);
        if (open) { slog("G9.6d panel: already open (%p), tap ignored", w); return; }
        void* layer = nullptr; rd((uint8_t*)w + 0x678, &layer, 8);
        slog("G9.6d panel: previous window %p (list %p) closed: handed to its layer %p to remove and delete (deferred by the game)", w, g_plist, layer);
        retire(w); retire(g_plist); g_win = nullptr; g_plist = nullptr;   // never used again; destructors only logged
        if (layer) vfn<void (SYSV*)(void*, void*)>(layer, 0x9b8)(layer, w);
    }
    void* layer = nullptr; rd(GB + 0x18290a8, &layer, 8);
    if (!layer) { slog("G9.6d panel: OriginApplication::topLayer is null: not opened"); return; }
    // layout of the game's own OptionsWindow::initAssets (0x1256970): full-screen window (Global::screenWidth/Height), list
    // (window width - 20) x (Global::uiBounds +0x14 - 40) at (10, 30). Background opaque dark so the Options below are hidden.
    float SW = 0, SH = 0, UH = 0; rd(GB + 0x16f83f4, &SW, 4); rd(GB + 0x16f83f8, &SH, 4); rd(GB + 0x18058b0 + 0x14, &UH, 4);
    if (SW < 100 || SH < 100 || UH < 100) { slog("G9.6d panel: screen size not readable (%.0f x %.0f, ui %.0f): not opened", SW, SH, UH); return; }
    uint8_t* w = (uint8_t*)f_new(0xf00); f_winctor(w); *(int*)(w + 0xea4) = 1;
    vfn<void (SYSV*)(void*, int, int, float, float, float)>(w, 0x988)(w, 1000, 0x101010, 0.97f, SW, SH);
    float ww0 = 0; rd(w + 0x2bc, &ww0, 4);
    void* L = f_new(0x1160); f_golctor(L, ww0 - 20.f, UH - 40.f, 0);
    f_moveto(L, 10.f, 30.f, 0.f);
    vfn<void (SYSV*)(void*, void*)>(w, 0x598)(w, L);
    int rows = 0; const int n = platform_action_count();
    for (int a = 0; a < n; ++a) {
        std::string an; std::vector<std::string> keys; bool loader_action = false;
        if (!platform_action_row(a, &an, &keys, &loader_action)) continue;
        const char* lab = label_of(an); if (!lab) continue;
        std::string k1 = an == "pause" ? "ESC (FIXED)" : keys.empty() ? "NONE" : keys[0];
        ShortStr s1 = sso(lab), s2 = sso(k1.c_str()); f_addbtn(L, &s1, &s2); ++rows;
        if (an.compare(0, 5, "move_") == 0) {   // decision 1: second key only for the 4 movement actions
            char lab2[32]; snprintf(lab2, sizeof lab2, "%s (2)", lab);
            std::string k2 = keys.size() > 1 ? keys[1] : "NONE";
            ShortStr t1 = sso(lab2), t2 = sso(k2.c_str()); f_addbtn(L, &t1, &t2); ++rows;
        }
    }
    f_focusadd(w + 0x6a8, L, 0, 0);
    f_addwin(layer, w);
    vfn<void (SYSV*)(void*, bool, int)>(w, 0x9f8)(w, true, -1);
    g_win = w; g_plist = L;
    float ww = 0, wh = 0; rd(w + 0x2bc, &ww, 4); rd(w + 0x2c0, &wh, 4);
    slog("G9.6d panel: opened read-only (window %p %.0fx%.0f, screen %.0fx%.0f, ui height %.0f, list %p, %d rows, %d list items, layer %p)", w, ww, wh, SW, SH, UH, L, rows, l_count(L), layer);
}
#else
// ---- G9.6d step 3a (build/g96d3a.exe, -DG96D3A on top of -DG96D2). Memory only. Read only: nothing is written to the
// controls.ini. Window in the new layout (G9.7 level 2, G9_6D_STEP3_PLAN.md): leather frame, 4 brass corners, parchment,
// title, fixed column header, clipped list with group headers and two key columns (KEY 2 only on the 4 movement
// actions), fixed footer DEFAULT ALL / CANCEL / APPLY (taps only logged), help line. Text in the game's own menu font
// (GameOptionsList::getLabel / getButton, vtable slots 0xdd0 / 0xdd8, the same calls addButtonOption makes), recoloured.
//  - Textures: approved provisional art (new art, adaptation), embedded (src/g96d3a_tex.h), handed to
//    TextureManager::cache and registered with TextureManager::addTextureId, like G9.4e. If not valid: game skins only.
//  - KEY 2: a LabelButton made by the list's own getButton, added as a child of the row addButtonOption made, registered
//    in the list's FocusManager at column 1. No pointer kept: it is deleted with the row.
//  - Route B (user decision): LabelButton::onRelease (vtable LabelButton slot 0xa10, image+0x15ab3d8) is wrapped; only
//    buttons whose name (+0x50) starts with "pcmap:" or "pcf:" are logged, every call goes on to the original.
#include "g96d3a_tex.h"
typedef void (SYSV* PFN_cache)(const void*, const void*, int, int, int, int);
typedef bool (SYSV* PFN_hasloaded)(const void*);
typedef void* (SYSV* PFN_gettex)(const void*);
typedef void* (SYSV* PFN_addtexid)(const void*, const void*, float, float, float, float, float);
typedef void (SYSV* PFN_skinws)(void*, int, const void*, float, float);
typedef void* (SYSV* PFN_getel)(void*, int);
typedef void (SYSV* PFN_9s)(void*, float, float, float, float);
typedef void (SYSV* PFN_setcolor)(void*, int, float);
typedef void (SYSV* PFN_colorrec)(void*, int);
typedef void (SYSV* PFN_clip)(void*, bool);
typedef void (SYSV* PFN_tile)(void*, int, int);
typedef void* (SYSV* PFN_getlbl)(void*);
typedef void (SYSV* PFN_addhdr)(void*, const void*, float);
typedef void (SYSV* PFN_scale)(void*, float, float, float);
typedef void (SYSV* PFN_lbrel)(void*, void*, bool);
typedef void (SYSV* PFN_uisize)(void*, float, float);
typedef void (SYSV* PFN_fillctor)(void*, float, float, int, float, float, float);
typedef float (SYSV* PFN_textwidth)(void*, bool);
typedef void (SYSV* PFN_sprite0)(void*);
static PFN_cache f_cache; static PFN_hasloaded f_hasloaded; static PFN_gettex f_gettex; static PFN_addtexid f_addtexid;
static PFN_skinws f_skinws; static PFN_getel f_getel; static PFN_9s f_9s; static PFN_setcolor f_setcolor;
static PFN_colorrec f_colorrec; static PFN_clip f_clip; static PFN_tile f_tile; static PFN_getlbl f_btnlabel;
static PFN_addhdr f_addhdr; static PFN_scale f_scale; static PFN_lbrel o_lbrel;
static PFN_uisize f_uisize; static PFN_fillctor f_fillctor; static PFN_textwidth f_textwidth; static PFN_sprite0 f_sprite0;
static const int kInk = 0x1E1813, kInk2 = 0x4A3D31, kInkRule = 0xB8A688, kParch = 0xF4EDE0, kBrass = 0xCBB482;
#ifdef G96D3B
static const int kCapTint = 0x9B824E, kConflictTint = 0xE8B8B2, kConflictInk = 0x9B2820, kWarnInk = 0x7A4B10;
bool platform_action_row_codes(int a, std::string* name, std::vector<int>* cur, std::vector<int>* def);
std::string platform_key_display(int k);
bool platform_key_accepted(int k);
typedef void (SYSV* PFN_setstr)(void*, const void*);
typedef void (SYSV* PFN_fm_act)(void*, bool, bool);
typedef bool (SYSV* PFN_fm_setat)(void*, int, int);
typedef void (SYSV* PFN_fm_move)(void*, float, float, bool);
static PFN_setstr f_setlabel, f_settext;
static PFN_fm_act f_fm_activate;
static PFN_fm_setat f_fm_setat;
static PFN_fm_move f_fm_move, f_sfm_move;
static int32_t* p3b_viewport = nullptr;
static float* p3b_unrot_w = nullptr;
static float* p3b_unrot_h = nullptr;
static void** p3b_driver = nullptr;
struct NdkStr { uint8_t b[24]; };
static NdkStr make_ndk_str(const std::string& s) {
    NdkStr r{};
    if (s.size() <= 22) { r.b[0] = (uint8_t)(s.size() * 2); memcpy(r.b + 1, s.data(), s.size()); return r; }
    uint64_t cap = ((s.size() + 16) & ~15ULL) | 1ULL;
    uint64_t sz = s.size();
    const char* ptr = s.c_str();
    memcpy(r.b + 0, &cap, 8); memcpy(r.b + 8, &sz, 8); memcpy(r.b + 16, &ptr, 8);
    return r;
}
struct PendingRow {
    int act_idx = -1;
    std::string action, label;
    bool is_move = false, is_pause = false, is_pc_mode = false;
#ifdef G99J
    bool is_dir = false, is_dir_toggle = false, is_ab = false;
#endif
    int orig[2] = {0, 0};
    int cur[2] = {0, 0};
    int def[2] = {0, 0};
    void* btn[2] = {nullptr, nullptr};
};
#ifdef G99J
static bool same_conflict_scope(const PendingRow& a, const PendingRow& b) {
    if (a.is_ab && b.is_ab) return true;
    if (a.is_ab != b.is_ab) return false;
    if (a.is_dir && b.is_dir) return true;
    const bool a_game = !a.is_dir || a.is_dir_toggle;
    const bool b_game = !b.is_dir || b.is_dir_toggle;
    return a_game && b_game;
}
#endif
static std::vector<PendingRow> g_rows;
static void* g_status_lbl = nullptr;
static float g_btn_w = 62.f, g_btn_h = 14.5f;
static float g_status_cx = 275.f, g_status_y = 270.f;
static int g_cap_row = -1, g_cap_col = 0;
static bool g_nav_active = false;
static int g_nav_row = -1, g_nav_col = 0;
#ifdef G96D3C
typedef void (SYSV* PFN_winclose)(void*, bool);
static PFN_winclose f_winclose = nullptr;
static bool g_discard_armed = false;
void platform_send_back_key();
bool platform_apply_bindings(const std::vector<std::pair<std::string, std::vector<int>>>& rows, std::string* err_out, std::string* bak_out);
#endif
static std::atomic<bool> g_panel_open_flag{false};
static std::atomic<bool> g_capturing_flag{false};
struct CapEv { int code; bool is_wheel; bool csfn; };
struct RClickEv { float gx, gy; };
static std::mutex g_ev_mx;
static std::vector<CapEv> g_cap_q;
static std::vector<std::string> g_cancel_q;
static std::vector<RClickEv> g_rclick_q;
static std::vector<int> g_nav_q;
#ifdef G96D3C
static int g_esc_q = 0;
void g96d_esc_key() {
    std::lock_guard<std::mutex> lk(g_ev_mx);
    ++g_esc_q;
}
#endif
bool g96d_panel_open() {
#if defined(G15_TRAILER) && defined(G156A)
    if (g156_open()) return true;   // the scene picker blocks the same keys as the PC CONTROLS panel
#endif
    return g_panel_open_flag.load(std::memory_order_relaxed); }
bool g96d_capturing() { return g_capturing_flag.load(std::memory_order_relaxed); }
void g96d_capture_input(int code, bool is_wheel, bool ctrl_shift_fn) {
    std::lock_guard<std::mutex> lk(g_ev_mx);
    g_cap_q.push_back({code, is_wheel, ctrl_shift_fn});
}
void g96d_cancel_capture(const char* reason) {
    if (!g_capturing_flag.load(std::memory_order_relaxed)) return;
    std::lock_guard<std::mutex> lk(g_ev_mx);
    g_cancel_q.push_back(reason ? reason : "cancelled");
}
void g96d_right_click(float gx, float gy) {
    std::lock_guard<std::mutex> lk(g_ev_mx);
    g_rclick_q.push_back({gx, gy});
}
void g96d_nav_key(int vk) {
    std::lock_guard<std::mutex> lk(g_ev_mx);
    g_nav_q.push_back(vk);
}
static void g96d3b_on_list_gone() {
    for (auto& r : g_rows) { r.btn[0] = nullptr; r.btn[1] = nullptr; }
    g_nav_active = false; g_nav_row = -1; g_nav_col = 0;
}
static void g96d3b_on_win_gone(const char* why) {
    if (g_cap_row >= 0) slog("G9.6d 3b capture: auto-cancelled (%s)", why);
    g_cap_row = -1; g_cap_col = 0; g_capturing_flag.store(false);
    g_panel_open_flag.store(false);
    g_status_lbl = nullptr; g_nav_active = false; g_nav_row = -1; g_nav_col = 0;
#ifdef G96D3C
    g_discard_armed = false;
#endif
    for (auto& r : g_rows) { r.btn[0] = nullptr; r.btn[1] = nullptr; }
}
#endif
static bool g_tex_ok = false;
static bool tex_valid(const char* nm) {
    ShortStr k = sso(nm); if (!f_hasloaded(&k)) return false; return f_gettex(&k) != nullptr;
}
static bool register_textures() {
    if (tex_valid("noble_pc_ui_2x") && tex_valid("noble_pc_parch_2x") && tex_valid("noble_pc_frame_2x")) return true;   // already cached this session
    ShortStr ui = sso("noble_pc_ui_2x"), pa = sso("noble_pc_parch_2x");
    f_cache(&ui, k_g96d3a_ui_png, (int)sizeof k_g96d3a_ui_png, 9, 512, 128);
    f_cache(&pa, k_g96d3a_parch_png, (int)sizeof k_g96d3a_parch_png, 9, 256, 256);
    if (!tex_valid("noble_pc_ui_2x") || !tex_valid("noble_pc_parch_2x")) { slog("G9.6d 3a: textures not valid after TextureManager::cache -> game skins only"); return false; }
    *(float*)((uint8_t*)f_gettex(&ui) + 0xe8) = 2.f; *(float*)((uint8_t*)f_gettex(&pa) + 0xe8) = 2.f;   // 2 px per unit (G9.4e)
    for (auto& p : k_g96d3a_pieces) { ShortStr n = sso(p.name); f_addtexid(&n, &ui, (float)p.w, (float)p.h, (float)p.x, (float)p.y, 2.f); }
    ShortStr pn = sso("noble_pc_parch"); f_addtexid(&pn, &pa, 256.f, 256.f, 0.f, 0.f, 2.f);
    ShortStr fr = sso("noble_pc_frame_2x"); f_cache(&fr, k_g96d3a_frame_png, (int)sizeof k_g96d3a_frame_png, 9, 128, 128);
    if (!tex_valid("noble_pc_frame_2x")) { slog("G9.6d 3a: frame texture not valid -> game skins only"); return false; }
    *(float*)((uint8_t*)f_gettex(&fr) + 0xe8) = 2.f;
    ShortStr fn = sso("noble_pc_frame_t"); f_addtexid(&fn, &fr, 128.f, 128.f, 0.f, 0.f, 2.f);
    slog("G9.6d 3a: textures cached (ui sheet 512x128, parchment 256x256, scale 2) and %d pieces registered", (int)(sizeof k_g96d3a_pieces / sizeof k_g96d3a_pieces[0]) + 1);
    return true;
}
// object pointer sanity before any call through its vtable: the vtable must lie in the game image's data (attempt 1 of
// T3a crashed calling setColorRecursive on a list item whose first word was not a vtable)
static bool valid_obj(void* o) {
    void* vt = nullptr; if (!o || !rd(o, &vt, 8)) return false;
    const uint64_t v = (uint64_t)vt, b = (uint64_t)GB; return v > b + 0x1500000 && v < b + 0x1800000;
}
static void recolor(void* o, int c) { if (valid_obj(o)) f_colorrec(o, c); else if (o) slog("G9.6d 3a: recolor skipped, %p is not a valid object", o); }
// plain Sprite made the way the game makes the row sprite of addButtonOption (operator new 0x648), with the texture name and
// the size in UI units (Sprite::Sprite(name, w, h) -> DisplayObject::setTexture: w, h > 0 are the size), child of the window
typedef void (SYSV* PFN_spritector)(void*, const void*, float, float);
static PFN_spritector f_spritector;
static void* sprite(void* parent, const char* tex, float x, float y, float w, float h) {
    ShortStr t = sso(tex); void* s = f_new(0x648); f_spritector(s, &t, w, h);
    f_moveto(s, x, y, 0.f); vfn<void (SYSV*)(void*, void*)>(parent, 0x598)(parent, s);
    return s;
}
static void* fill_rect(void* parent, float x, float y, float w, float h, int color, float alpha) {
    void* f = f_new(0x648); f_fillctor(f, w, h, color, alpha, 0.f, 0.f);
    f_moveto(f, x, y, 0.f); vfn<void (SYSV*)(void*, void*)>(parent, 0x598)(parent, f);
    return f;
}
// name in the button itself (+0x50, std::string): written only if it is the short form and the new name fits (<= 22)
static bool set_name(void* btn, const char* nm) {
    uint8_t b[24]; if (!rd((uint8_t*)btn + 0x50, b, 24) || (b[0] & 1) || strlen(nm) > 22) return false;
    ShortStr s = sso(nm); memcpy((uint8_t*)btn + 0x50, s.b, 24); return true;
}
static void* make_label(void* L, const char* txt) { ShortStr s = sso(txt); return vfn<void* (SYSV*)(void*, const void*)>(L, 0xdd0)(L, &s); }
static void* make_button(void* L, const char* txt) { ShortStr s = sso(txt); return vfn<void* (SYSV*)(void*, const void*)>(L, 0xdd8)(L, &s); }
static float fx(void* o, int off) { float v = 0; rd((uint8_t*)o + off, &v, 4); return v; }
// key-cell look on a game button: resize, skin 1000 -> approved key texture (9-slice 8 u), tint, label colour & scale
static void key_look(void* btn, float bw, float bh, int tint, int text, float text_scale) {
    f_uisize(btn, bw, bh);
    if (g_tex_ok) {
        ShortStr t = sso("noble_pc_key"); f_skinws(btn, 1000, &t, bw, bh);
        void* s = f_getel(btn, 1000); if (s) { f_9s(s, 8.f, 8.f, 8.f, 8.f); f_setcolor(s, tint, 1.f); }
    }
    void* lb = nullptr;
    if (valid_obj(btn) && rd((uint8_t*)btn + 0x930, &lb, 8) && valid_obj(lb)) {
        recolor(lb, text);
        if (text_scale != 1.f) {
            f_scale(lb, text_scale, text_scale, 1.f);
            const float tw = fx(lb, 0x2bc) * text_scale, th = fx(lb, 0x2c0) * text_scale;
            const float px = fx(lb, 0xb4) * text_scale, py = fx(lb, 0xb8) * text_scale;
            f_moveto(lb, (bw - tw) * 0.5f + px, (bh - th) * 0.5f + py + 1.4f, 0.f);
        }
    }
}
#ifdef G99
bool g96d_ensure_textures() { g_tex_ok = register_textures(); return g_tex_ok; }
void g96d_style_key_btn(void* btn, float bw, float bh, int tint, int text, float text_scale) {
    g_tex_ok = register_textures();
    key_look(btn, bw, bh, tint, text, text_scale);
}
#endif
#ifdef G96D3B
static void set_status(const std::string& msg, int color) {
    if (!g_status_lbl || !valid_obj(g_status_lbl) || !f_settext) return;
    NdkStr ns = make_ndk_str(msg);
    f_settext(g_status_lbl, &ns);
    recolor(g_status_lbl, color);
    const float sc = 0.72f;
    f_scale(g_status_lbl, sc, sc, 1.f);
    const float tw = msg.empty() ? 0.f : f_textwidth(g_status_lbl, false) * sc;
    f_moveto(g_status_lbl, g_status_cx - tw * 0.5f, g_status_y, 0.f);
}
static bool row_has_no_key(const PendingRow& r) {
    if (r.is_pause) return false;
    return r.is_move ? (r.cur[0] == 0 && r.cur[1] == 0) : (r.cur[0] == 0);
}
static int count_empty_actions(std::string* first_label = nullptr) {
    int n = 0;
    for (auto& r : g_rows) if (row_has_no_key(r)) {
        if (n == 0 && first_label) *first_label = r.label;
        ++n;
    }
    return n;
}
static int count_pending_changes() {
    int n = 0;
    for (auto& r : g_rows) {
        if (r.is_pause) continue;
        if (r.cur[0] != r.orig[0] || (r.is_move && r.cur[1] != r.orig[1])) ++n;
    }
    return n;
}
static void refresh_cell(int ri, int col) {
    if (ri < 0 || ri >= (int)g_rows.size() || col < 0 || col > 1) return;
    PendingRow& r = g_rows[ri];
    void* btn = r.btn[col];
    if (!btn || !valid_obj(btn) || !f_setlabel) return;
    std::string txt; int tint = 0xFFFFFF, ink = kInk;
    if (g_cap_row == ri && g_cap_col == col) {
        txt = "PRESS A KEY"; tint = kCapTint; ink = kParch;
    } else if (r.is_pause && col == 0) {
        txt = "ESC (FIXED)"; tint = 0xFFFFFF; ink = kInk2;
    } else {
        int kc = r.cur[col];
        txt = platform_key_display(kc);
        if (kc == 0) {
            if (!r.is_move || row_has_no_key(r)) { tint = kConflictTint; ink = kConflictInk; }
            else { tint = 0xFFFFFF; ink = kInk2; }
        } else if (g_nav_active && g_nav_row == ri && g_nav_col == col) {
            tint = 0xFFE6A8; ink = kInk;
        }
    }
    NdkStr ns = make_ndk_str(txt);
    f_setlabel(btn, &ns);
    key_look(btn, g_btn_w, g_btn_h, tint, ink, 0.72f);
}
static void refresh_all_cells() {
    for (int i = 0; i < (int)g_rows.size(); ++i) {
        refresh_cell(i, 0);
        if (g_rows[i].is_move) refresh_cell(i, 1);
    }
}
static void refresh_banner_idle(const std::string& note = "", int note_color = kInk2) {
    std::string first;
    int empty = count_empty_actions(&first);
    if (empty > 0) {
        char buf[128];
        if (!note.empty()) snprintf(buf, sizeof buf, "%d WITHOUT KEY (%s)", empty, note.c_str());
        else if (empty == 1) snprintf(buf, sizeof buf, "1 ACTION WITHOUT KEY: %s", first.c_str());
        else snprintf(buf, sizeof buf, "%d ACTIONS WITHOUT KEY", empty);
        set_status(buf, kConflictInk);
    } else if (!note.empty()) {
        set_status(note, note_color);
    } else {
        set_status("", kInk2);
    }
}
static void cancel_capture_now(const char* why) {
    if (g_cap_row < 0) return;
    int ri = g_cap_row, col = g_cap_col;
    g_cap_row = -1; g_cap_col = 0; g_capturing_flag.store(false);
    refresh_cell(ri, col);
    refresh_banner_idle();
    slog("G9.6d 3b capture: cancelled (%s) for %s col %d", why, g_rows[ri].action.c_str(), col + 1);
}
static void start_capture(int ri, int col) {
    if (ri < 0 || ri >= (int)g_rows.size() || col < 0 || col > 1) return;
    if (g_rows[ri].is_pause) {
        set_status("PAUSE IS FIXED TO ESC", kWarnInk);
        slog("G9.6d 3b capture: refused for pause (fixed to ESC)");
        return;
    }
    if (col == 1 && !g_rows[ri].is_move) return;
    if (g_cap_row >= 0) {
        int prev_r = g_cap_row, prev_c = g_cap_col;
        g_cap_row = -1; g_cap_col = 0;
        refresh_cell(prev_r, prev_c);
    }
    if (g_nav_active) {
        int pr = g_nav_row, pc = g_nav_col;
        g_nav_active = false; g_nav_row = -1;
        if (pr >= 0) refresh_cell(pr, pc);
    }
#ifdef G96D3C
    g_discard_armed = false;
#endif
    g_cap_row = ri; g_cap_col = col; g_capturing_flag.store(true);
    refresh_cell(ri, col);
    char buf[128];
    snprintf(buf, sizeof buf, "PRESS KEY FOR %s (ESC CANCELS)", g_rows[ri].label.c_str());
    set_status(buf, kWarnInk);
    slog("G9.6d 3b capture: started for %s col %d (current=%s)", g_rows[ri].action.c_str(), col + 1, platform_key_display(g_rows[ri].cur[col]).c_str());
}
static void handle_capture_event(const CapEv& ev) {
    if (g_cap_row < 0 || g_cap_row >= (int)g_rows.size()) return;
    PendingRow& row = g_rows[g_cap_row];
    const int ri = g_cap_row, col = g_cap_col;
    if (ev.is_wheel) {
        set_status("MOUSE WHEEL NOT SUPPORTED", kConflictInk);
        slog("G9.6d 3b capture: refused mouse wheel for %s col %d (capture continues)", row.action.c_str(), col + 1);
        return;
    }
    if (ev.csfn) {
        set_status("CTRL+SHIFT+F9/11/12 RESERVED", kConflictInk);
        slog("G9.6d 3b capture: refused Ctrl+Shift+Fn (code %d) for %s col %d (capture continues)", ev.code, row.action.c_str(), col + 1);
        return;
    }
    int code = ev.code;
    if (code == VK_LSHIFT || code == VK_RSHIFT) code = VK_SHIFT;
    if (code == VK_LCONTROL || code == VK_RCONTROL) code = VK_CONTROL;
    if (code == VK_ESCAPE) { cancel_capture_now("Esc pressed"); return; }
    if (code == VK_BACK) {
        if (row.is_pc_mode) {
            set_status("PC MODE CANNOT BE EMPTY", kConflictInk);
            slog("G9.6d 3b capture: Backspace refused for pc_mode (required)");
            return;
        }
#ifdef G99J
        if (row.is_dir_toggle) {
            set_status("TOGGLE DIRECTOR CANNOT BE EMPTY", kConflictInk);
            slog("G9.9j capture: Backspace refused for dir_toggle (required)");
            return;
        }
#endif
        if (row.is_move && row.cur[1 - col] == 0) {
            char buf[96]; snprintf(buf, sizeof buf, "%s NEEDS AT LEAST ONE KEY", row.label.c_str());
            set_status(buf, kConflictInk);
            slog("G9.6d 3b capture: Backspace refused for %s col %d (other key is already empty)", row.action.c_str(), col + 1);
            return;
        }
        row.cur[col] = 0;
        g_cap_row = -1; g_cap_col = 0; g_capturing_flag.store(false);
        refresh_cell(ri, col);
        refresh_banner_idle(row.label + " CLEARED", kInk2);
        slog("G9.6d 3b: cleared %s col %d -> NO KEY (pending changes=%d, no save)", row.action.c_str(), col + 1, count_pending_changes());
        return;
    }
    const char* refused = nullptr;
    if (code == VK_RETURN) refused = "ENTER IS RESERVED";
    else if (code == VK_MENU || code == VK_LMENU || code == VK_RMENU) refused = "ALT IS RESERVED";
    else if (code == VK_UP || code == VK_DOWN || code == VK_LEFT || code == VK_RIGHT) refused = "ARROW KEYS ARE RESERVED";
    else if (code == VK_PRIOR || code == VK_NEXT) refused = "PAGE UP/DOWN RESERVED";
    else if (!platform_key_accepted(code)) refused = "KEY NOT SUPPORTED";
    if (refused) {
        set_status(refused, kConflictInk);
        slog("G9.6d 3b capture: refused code %d (%s) for %s col %d (capture continues)", code, refused, row.action.c_str(), col + 1);
        return;
    }
    // Check if another cell in the same conflict scope already holds this key
    int hi = -1, hc = -1;
#ifdef G99J
    int wi = -1;   // cross-context share warning (in-director vs gameplay)
#endif
    for (int i = 0; i < (int)g_rows.size(); ++i) {
        if (g_rows[i].is_pause) continue;
        int cols = g_rows[i].is_move ? 2 : 1;
        for (int c = 0; c < cols; ++c) if (g_rows[i].cur[c] == code) {
#ifdef G99J
            if (i == ri || same_conflict_scope(row, g_rows[i])) { hi = i; hc = c; break; }
            else if (wi < 0) wi = i;
#else
            hi = i; hc = c; break;
#endif
        }
        if (hi >= 0) break;
    }
    if (hi == ri && hc == col) {
        g_cap_row = -1; g_cap_col = 0; g_capturing_flag.store(false);
        refresh_cell(ri, col);
        refresh_banner_idle();
        slog("G9.6d 3b: %s col %d kept %s (unchanged)", row.action.c_str(), col + 1, platform_key_display(code).c_str());
        return;
    }
    if (hi == ri && hc != col) {
        std::swap(row.cur[0], row.cur[1]);
        g_cap_row = -1; g_cap_col = 0; g_capturing_flag.store(false);
        refresh_cell(ri, 0); refresh_cell(ri, 1);
        refresh_banner_idle(row.label + " KEYS SWAPPED", kInk2);
        slog("G9.6d 3b: %s swapped KEY 1/KEY 2 -> [%s, %s]", row.action.c_str(), platform_key_display(row.cur[0]).c_str(), platform_key_display(row.cur[1]).c_str());
        return;
    }
    if (hi >= 0) {
        PendingRow& other = g_rows[hi];
        const bool protected_empty = other.is_pc_mode || (other.is_move && other.cur[1 - hc] == 0)
#ifdef G99J
            || other.is_dir_toggle
#endif
            ;
        if (protected_empty) {
            char buf[96]; snprintf(buf, sizeof buf, "USED BY %s (REQUIRED)", other.label.c_str());
            set_status(buf, kConflictInk);
            slog("G9.6d 3b conflict: refused %s for %s col %d (held by required %s)", platform_key_display(code).c_str(), row.action.c_str(), col + 1, other.action.c_str());
            return;
        }
        other.cur[hc] = 0;
        row.cur[col] = code;
        g_cap_row = -1; g_cap_col = 0; g_capturing_flag.store(false);
        refresh_cell(hi, hc);
        refresh_cell(ri, col);
        char note[96]; snprintf(note, sizeof note, "%s TAKEN BY %s", other.label.c_str(), row.label.c_str());
        refresh_banner_idle(note, kWarnInk);
        slog("G9.6d 3b conflict: %s col %d = %s -> displaced %s col %d to NO KEY (empty_actions=%d, pending=%d, no save)",
             row.action.c_str(), col + 1, platform_key_display(code).c_str(), other.action.c_str(), hc + 1, count_empty_actions(), count_pending_changes());
        return;
    }
    row.cur[col] = code;
    g_cap_row = -1; g_cap_col = 0; g_capturing_flag.store(false);
    refresh_cell(ri, col);
#ifdef G99J
    if (wi >= 0) {
        char note[112]; snprintf(note, sizeof note, "SHARES %s WITH %s (DIRECTOR ONLY)", platform_key_display(code).c_str(), g_rows[wi].label.c_str());
        refresh_banner_idle(note, kWarnInk);
        slog("G9.9j cross-context warning: %s col %d = %s shares key with %s (allowed; Director Mode only)",
             row.action.c_str(), col + 1, platform_key_display(code).c_str(), g_rows[wi].action.c_str());
        return;
    }
#endif
    refresh_banner_idle(row.label + " = " + platform_key_display(code), kInk2);
    slog("G9.6d 3b: %s col %d = %s (pending changes=%d, no save)", row.action.c_str(), col + 1, platform_key_display(code).c_str(), count_pending_changes());
}
static void reset_action_default(int ri) {
    if (ri < 0 || ri >= (int)g_rows.size()) return;
    PendingRow& row = g_rows[ri];
    if (row.is_pause) { set_status("PAUSE IS FIXED TO ESC", kWarnInk); return; }
    const int cols = row.is_move ? 2 : 1;
    // Check first whether any default key is held by a protected action in the same scope that cannot lose it
    for (int c = 0; c < cols; ++c) {
        int dk = row.def[c]; if (!dk) continue;
        for (int i = 0; i < (int)g_rows.size(); ++i) {
            if (i == ri || g_rows[i].is_pause) continue;
#ifdef G99J
            if (!same_conflict_scope(row, g_rows[i])) continue;
#endif
            int ocols = g_rows[i].is_move ? 2 : 1;
            for (int oc = 0; oc < ocols; ++oc) {
                const bool prot = g_rows[i].is_pc_mode || (g_rows[i].is_move && g_rows[i].cur[1 - oc] == 0)
#ifdef G99J
                    || g_rows[i].is_dir_toggle
#endif
                    ;
                if (g_rows[i].cur[oc] == dk && prot) {
                    char buf[96]; snprintf(buf, sizeof buf, "DEFAULT USED BY %s", g_rows[i].label.c_str());
                    set_status(buf, kConflictInk);
                    slog("G9.6d 3b rclick: reset %s refused (default %s held by required %s)", row.action.c_str(), platform_key_display(dk).c_str(), g_rows[i].action.c_str());
                    return;
                }
            }
        }
    }
    // Displace any non-protected holders of row's defaults in the same scope
    for (int c = 0; c < cols; ++c) {
        int dk = row.def[c]; if (!dk) continue;
        for (int i = 0; i < (int)g_rows.size(); ++i) {
            if (i == ri || g_rows[i].is_pause) continue;
#ifdef G99J
            if (!same_conflict_scope(row, g_rows[i])) continue;
#endif
            int ocols = g_rows[i].is_move ? 2 : 1;
            for (int oc = 0; oc < ocols; ++oc) if (g_rows[i].cur[oc] == dk) { g_rows[i].cur[oc] = 0; refresh_cell(i, oc); }
        }
    }
    row.cur[0] = row.def[0];
    row.cur[1] = row.is_move ? row.def[1] : 0;
    refresh_cell(ri, 0); if (row.is_move) refresh_cell(ri, 1);
    refresh_banner_idle(row.label + " RESET TO DEFAULT", kInk2);
    slog("G9.6d 3b rclick: %s reset to default [%s%s%s] (pending=%d, no save)", row.action.c_str(),
         platform_key_display(row.cur[0]).c_str(), row.is_move ? ", " : "", row.is_move ? platform_key_display(row.cur[1]).c_str() : "", count_pending_changes());
}
static void handle_right_click(const RClickEv& rc) {
    if (!g_win || !g_plist || !valid_obj(g_plist)) return;
    if (!p3b_viewport || !p3b_unrot_w || !p3b_unrot_h || !p3b_driver || !*p3b_driver) return;
    const float s = *(float*)((uint8_t*)*p3b_driver + 0x3a0);
    const float vx = (float)p3b_viewport[0], vy = (float)p3b_viewport[1], vw = (float)p3b_viewport[2], vh = (float)p3b_viewport[3];
    if (vw <= 0 || vh <= 0) return;
    const float px = (rc.gx * s - vx) / vw * *p3b_unrot_w, py = *p3b_unrot_h - (rc.gy * s - vy) / vh * *p3b_unrot_h;
    if (!vfn<bool (SYSV*)(void*, float, float, void*, bool)>(g_plist, 0x690)(g_plist, px, py, nullptr, false)) {
        slog("G9.6d 3b rclick: surface (%.1f,%.1f) -> ui (%.1f,%.1f) outside list", rc.gx, rc.gy, px, py);
        return;
    }
    for (int i = 0; i < (int)g_rows.size(); ++i) {
        int cols = g_rows[i].is_move ? 2 : 1;
        for (int c = 0; c < cols; ++c) {
            void* b = g_rows[i].btn[c];
            if (b && valid_obj(b) && vfn<bool (SYSV*)(void*, float, float, void*, bool)>(b, 0x690)(b, px, py, nullptr, false)) {
                slog("G9.6d 3b rclick: hit %s col %d at ui (%.1f,%.1f)", g_rows[i].action.c_str(), c + 1, px, py);
                reset_action_default(i);
                return;
            }
        }
    }
    slog("G9.6d 3b rclick: surface (%.1f,%.1f) -> ui (%.1f,%.1f) did not hit any key cell", rc.gx, rc.gy, px, py);
}
static void handle_default_all() {
    if (g_cap_row >= 0) cancel_capture_now("DEFAULT ALL");
#ifdef G96D3C
    g_discard_armed = false;
#endif
    for (auto& r : g_rows) {
        if (r.is_pause) continue;
        r.cur[0] = r.def[0];
        r.cur[1] = r.is_move ? r.def[1] : 0;
    }
    refresh_all_cells();
#ifdef G96D3C
    refresh_banner_idle("DEFAULTS LOADED - CLICK APPLY TO SAVE", kInk2);
    slog("G9.6d 3c: DEFAULT ALL loaded all %zu defaults into pending table (pending changes=%d)", g_rows.size(), count_pending_changes());
#else
    refresh_banner_idle("ALL ACTIONS RESET TO DEFAULTS (NOT SAVED)", kInk2);
    slog("G9.6d 3b: DEFAULT ALL loaded all %zu defaults into pending table (pending changes=%d, no save)", g_rows.size(), count_pending_changes());
#endif
}
#ifdef G96D3C
static void close_panel_now() {
    g_discard_armed = false;
    g_panel_open_flag.store(false);
    if (g_win && valid_obj(g_win) && f_winclose) f_winclose(g_win, true);
    else platform_send_back_key();
}
static void handle_esc_key() {
    int pend = count_pending_changes();
    if (pend == 0) {
        slog("G9.6d 3c: Esc with no pending changes -> closing panel");
        close_panel_now();
        return;
    }
    if (!g_discard_armed) {
        g_discard_armed = true;
        set_status("ESC AGAIN TO DISCARD", kConflictInk);
        slog("G9.6d 3c: Esc with %d pending changes -> showing 'ESC AGAIN TO DISCARD'", pend);
        return;
    }
    slog("G9.6d 3c: second Esc -> discarding %d pending changes and closing panel", pend);
    close_panel_now();
}
static void handle_cancel_btn() {
    if (g_cap_row >= 0) cancel_capture_now("CANCEL");
    int pend = count_pending_changes();
    if (pend == 0) {
        slog("G9.6d 3c: CANCEL with no pending changes -> closing panel");
        close_panel_now();
        return;
    }
    if (!g_discard_armed) {
        g_discard_armed = true;
        set_status("UNSAVED CHANGES - ESC OR CANCEL AGAIN", kConflictInk);
        slog("G9.6d 3c: CANCEL with %d pending changes -> warning shown (unsaved changes)", pend);
        return;
    }
    slog("G9.6d 3c: CANCEL confirmed -> discarding %d pending changes and closing panel", pend);
    close_panel_now();
}
static void handle_apply_btn() {
    if (g_cap_row >= 0) cancel_capture_now("APPLY");
    g_discard_armed = false;
    std::vector<std::pair<std::string, std::vector<int>>> payload;
    for (const auto& r : g_rows) {
        std::vector<int> ks;
        if (r.is_pause) { ks.push_back(VK_ESCAPE); }
        else {
            if (r.cur[0] != 0) ks.push_back(r.cur[0]);
            if (r.is_move && r.cur[1] != 0) ks.push_back(r.cur[1]);
        }
        payload.push_back({r.action, ks});
    }
    // Optional automated test-only fault injection (never active unless env var is explicitly set)
    const char* bad = getenv("NOBLEMEN_G96D3C_TEST_BAD_APPLY");
    if (bad && *bad) {
        if (!strcmp(bad, "dup")) {
            for (auto& kv : payload) if (kv.first == "fire") kv.second = {'R'};
            for (auto& kv : payload) if (kv.first == "reload") kv.second = {'R'};
            slog("G9.6d 3c test: injected duplicate key R on fire/reload for validation test");
        } else if (!strcmp(bad, "empty_move")) {
            for (auto& kv : payload) if (kv.first == "move_forward") kv.second.clear();
            slog("G9.6d 3c test: injected empty move_forward for validation test");
        }
    } else if (count_pending_changes() == 0) {
        slog("G9.6d 3c APPLY: no pending changes -> closing panel without writing controls.ini");
        close_panel_now();
        return;
    }
    std::string err, bak;
    if (!platform_apply_bindings(payload, &err, &bak)) {
        set_status(err.empty() ? "VALIDATION FAILED - NOTHING SAVED" : err, kConflictInk);
        slog("G9.6d 3c APPLY: refused (%s); panel kept open, controls.ini untouched", err.c_str());
        return;
    }
    const int pend = count_pending_changes();
    for (auto& r : g_rows) { r.orig[0] = r.cur[0]; r.orig[1] = r.cur[1]; }
    slog("G9.6d 3c APPLY: success (%d changes saved, backup '%s', reloaded in memory) -> closing panel", pend, bak.empty() ? "(none)" : bak.c_str());
    close_panel_now();
}
#endif
static void handle_nav_key(int vk) {
    if (!g_plist || !valid_obj(g_plist)) return;
    void* fm = vfn<void* (SYSV*)(void*)>(g_plist, 0xc40)(g_plist);
    if (!fm || !valid_obj(fm)) return;
    int prev_r = g_nav_row, prev_c = g_nav_col;
    if (!g_nav_active) {
        g_nav_active = true;
        if (f_fm_activate) f_fm_activate(fm, true, false);
        if (!g_rows.empty() && g_rows[0].btn[0] && valid_obj(g_rows[0].btn[0])) {
            vfn<void (SYSV*)(void*, void*)>(fm, 0x8c8)(fm, g_rows[0].btn[0]);
        }
    }
    float dx = 0.f, dy = 0.f;
    if (vk == VK_LEFT) dx = -1.f; else if (vk == VK_RIGHT) dx = 1.f;
    else if (vk == VK_UP) dy = -1.f; else if (vk == VK_DOWN) dy = 1.f;
    if (f_fm_move) f_fm_move(fm, dx, dy, false);
    void* cur = nullptr; rd((uint8_t*)fm + 0x628, &cur, 8);
    char nm[48] = "(none)"; int fx_i = -1, fy_i = -1;
    g_nav_row = -1; g_nav_col = 0;
    if (cur && valid_obj(cur)) {
        str_text((uint8_t*)cur + 0x50, nm, sizeof nm);
        rd((uint8_t*)cur + 0x320, &fx_i, 4);
        rd((uint8_t*)cur + 0x324, &fy_i, 4);
        for (int i = 0; i < (int)g_rows.size(); ++i) {
            if (g_rows[i].btn[0] == cur) { g_nav_row = i; g_nav_col = 0; break; }
            if (g_rows[i].btn[1] == cur) { g_nav_row = i; g_nav_col = 1; break; }
        }
    }
    if (prev_r >= 0) refresh_cell(prev_r, prev_c);
    if (g_nav_row >= 0) refresh_cell(g_nav_row, g_nav_col);
    slog("G9.6d 3b nav: vk=%d (dx=%.0f,dy=%.0f) -> focus '%s' (col=%d row=%d obj=%p)", vk, dx, dy, nm, fx_i, fy_i, cur);
}
void g96d_frame() {
#if defined(G15_TRAILER) && defined(G156A)
    g156_frame();
#endif
#ifdef G98
    { extern void g98_frame(); g98_frame(); }
#endif
#ifdef G122
    { extern void g122_frame(); g122_frame(); }
#endif
#ifdef G121
    {
        static int s_g121_hub_f = 0;
        if (++s_g121_hub_f == 120) {
            extern void g121_maybe_run_stress_saves();
            g121_maybe_run_stress_saves();
        }
    }
#endif
#ifdef G99B
    { extern void g99b_frame(); g99b_frame(); }
#endif
    bool open = false;
    if (g_win && valid_obj(g_win)) open = vfn<bool (SYSV*)(void*)>(g_win, 0xa88)(g_win);
    g_panel_open_flag.store(open, std::memory_order_relaxed);
    if (!open) {
        if (g_cap_row >= 0) cancel_capture_now("panel closed");
        std::lock_guard<std::mutex> lk(g_ev_mx);
        g_cap_q.clear(); g_cancel_q.clear(); g_rclick_q.clear(); g_nav_q.clear();
#ifdef G96D3C
        g_esc_q = 0; g_discard_armed = false;
#endif
        return;
    }
#ifndef G99G
    if (platform_in_battle() && g_cap_row >= 0) cancel_capture_now("battle started");
#endif
    std::vector<std::string> cancels; std::vector<CapEv> caps; std::vector<RClickEv> rclicks; std::vector<int> navs;
#ifdef G96D3C
    int escs = 0;
#endif
    {
        std::lock_guard<std::mutex> lk(g_ev_mx);
        cancels.swap(g_cancel_q); caps.swap(g_cap_q); rclicks.swap(g_rclick_q); navs.swap(g_nav_q);
#ifdef G96D3C
        escs = g_esc_q; g_esc_q = 0;
#endif
    }
    for (auto& why : cancels) cancel_capture_now(why.c_str());
    for (auto& ev : caps) handle_capture_event(ev);
    for (auto& rc : rclicks) if (g_cap_row < 0) {
#ifdef G96D3C
        g_discard_armed = false;
#endif
        handle_right_click(rc);
    }
    for (int vk : navs) if (g_cap_row < 0) handle_nav_key(vk);
#ifdef G96D3C
    for (int i = 0; i < escs; ++i) if (g_cap_row < 0) handle_esc_key();
#endif
}
#endif
static int g_cap_mode = 0; static void* g_cap_L = nullptr; static void* g_cap_label = nullptr; static void* g_cap_button = nullptr;   // capture during our addButtonOption
static const char* group_of(const std::string& a) {
    if (a.compare(0, 5, "move_") == 0) return "MOVEMENT";
    if (a == "fire" || a == "aim" || a == "reload" || a == "take_cover" || a == "jump_cover" || a == "run") return "COMBAT";
#ifdef G161
    if (a == "shield" || a == "tesla_shield") return "COMBAT";
#endif
    if (a.compare(0, 4, "ammo") == 0) return "AMMO";
    if (a.compare(0, 6, "melee_") == 0) return "MELEE";
    if (a == "pc_mode") return "LOADER";
#ifdef G99J
    if (a.compare(0, 4, "dir_") == 0) return "DIRECTOR MODE";
#endif
    return "INTERFACE";
}
static void open_panel() {
    if (g_win) {
        void* w = g_win; const bool open = vfn<bool (SYSV*)(void*)>(w, 0xa88)(w);
        if (open) { slog("G9.6d 3a panel: already open (%p), tap ignored", w); return; }
        void* layer = nullptr; rd((uint8_t*)w + 0x678, &layer, 8);
        slog("G9.6d 3a panel: previous window %p (list %p) closed: handed to its layer %p to remove and delete (deferred by the game)", w, g_plist, layer);
        retire(w); retire(g_plist); g_win = nullptr; g_plist = nullptr;
#ifdef G96D3B
        g96d3b_on_win_gone("reopen retire");
#endif
        if (layer) vfn<void (SYSV*)(void*, void*)>(layer, 0x9b8)(layer, w);
    }
    void* layer = nullptr; rd(GB + 0x18290a8, &layer, 8);
    if (!layer) { slog("G9.6d 3a panel: OriginApplication::topLayer is null: not opened"); return; }
    float SW = 0, SH = 0, UH = 0; rd(GB + 0x16f83f4, &SW, 4); rd(GB + 0x16f83f8, &SH, 4); rd(GB + 0x18058b0 + 0x14, &UH, 4);
    if (SW < 100 || SH < 100 || UH < 100) { slog("G9.6d 3a panel: screen size not readable (%.0f x %.0f, ui %.0f): not opened", SW, SH, UH); return; }
    g_tex_ok = register_textures();
    uint8_t* w = (uint8_t*)f_new(0xf00); f_winctor(w); *(int*)(w + 0xea4) = 1;
    // layout in UI units (G9_6D_STEP3_PLAN.md §1), scaled from the 569x320 design to the actual screen units. The leather
    // frame is the window's own background skin (element 1000), full screen, 9-slice 24: a standalone 9-slice sprite stayed
    // at its natural size in attempts 2 and 3, while the skin path works for the key cells.
    const float raw_kx = SW / 569.f, raw_ky = SH / 320.f;
#ifdef G104A
    const bool is_16_9 = fabsf((SW / SH) - (569.f / 320.f)) < 0.01f;
    const float uk = is_16_9 ? raw_ky : (raw_kx < raw_ky ? raw_kx : raw_ky);
    const float kx = is_16_9 ? raw_kx : uk;
    const float ky = is_16_9 ? raw_ky : uk;
    const float FX = is_16_9 ? 0.f : (SW - 569.f * uk) * 0.5f;
    const float FY = is_16_9 ? 0.f : (SH - 320.f * uk) * 0.5f;
    const float FW = is_16_9 ? SW : (569.f * uk);
    const float FH = is_16_9 ? SH : (320.f * uk);
#else
    const float kx = raw_kx, ky = raw_ky;
    const float FX = 0, FY = 0, FW = SW, FH = SH;
#endif
    bool frame_ok = false;
    if (g_tex_ok) {
        ShortStr ft = sso("noble_pc_frame_t"); f_skinws(w, 1000, &ft, SW, SH);
        void* fs = f_getel(w, 1000); if (fs) { f_9s(fs, 24.f, 24.f, 24.f, 24.f); frame_ok = true; }
    }
    if (!frame_ok) vfn<void (SYSV*)(void*, int, int, float, float, float)>(w, 0x988)(w, 1000, 0x101010, 0.97f, SW, SH);
    // Reserve left strip (~94 u = ~211 px at 1280x720) for future vertical tabs (GENERAL, PC CONTROLS, GAMEPAD).
    const float PX = FX + 94 * kx, PY = FY + 32 * ky, PW = FW - 116 * kx, PH = FH - 92 * ky;
    auto Y = [&](float top, float h) { return SH - top - h; };   // y grows upwards for the window's children (T3a attempt 2)
    if (g_tex_ok) {   // elements first, so the list and the texts added later draw over them
        const int tx = (int)(PW / 128.f + 0.5f), ty = (int)(PH / 128.f + 0.5f);
        void* pa = sprite(w, "noble_pc_parch", PX, Y(PY, PH), PW, PH); f_tile(pa, tx > 0 ? tx : 1, ty > 0 ? ty : 1);
        sprite(w, "noble_pc_corner_tl", 0.f, Y(0.f, 40.f), 40.f, 40.f);                 sprite(w, "noble_pc_corner_tr", SW - 40.f, Y(0.f, 40.f), 40.f, 40.f);
        sprite(w, "noble_pc_corner_bl", 0.f, Y(SH - 40.f, 40.f), 40.f, 40.f);           sprite(w, "noble_pc_corner_br", SW - 40.f, Y(SH - 40.f, 40.f), 40.f, 40.f);
        slog("G9.6d 3a: frame skin %s (%.0fx%.0f, 9-slice 24), parchment %p at (%.0f,%.0f) (%.0fx%.0f, tiled %dx%d), 4 corners (40x40)", frame_ok ? "ok" : "MISSING", FW, FH, pa, PX, PY, PW, PH, tx, ty);
    }
#ifdef G104A
    const char* scl = getenv("NOBLEMEN_G96D3A_LIST_SCALE"); float ls = scl ? (float)atof(scl) : (is_16_9 ? 1.f : uk); if (ls < 0.3f || ls > 1.5f) ls = 1.f;
#else
    const char* scl = getenv("NOBLEMEN_G96D3A_LIST_SCALE"); float ls = scl ? (float)atof(scl) : 1.f; if (ls < 0.3f || ls > 1.5f) ls = 1.f;
#endif
    const float LX = PX + 4 * kx, LY = PY + 21 * ky, LW = PW - 8 * kx, LH = PH - 25 * ky;
    void* L = f_new(0x1160); f_golctor(L, LW / ls, LH / ls, 0);
    // Compact rows (~16.0 u height + 1.2 u spacing = 17.2 u pitch = ~38.7 px at 1280x720 -> ~9 actions visible per screen)
    const float row_h = 16.0f, row_pad = 1.2f, btn_w = 62.f, btn_h = 14.5f, col_gap = 10.f;
    const float list_w = LW / ls, pad_x = 12.f;
    const float col1_x = list_w - 14.f - btn_w * 2.f - col_gap, col2_x = col1_x + btn_w + col_gap;
    *(float*)((uint8_t*)L + 0xe60) = row_h;
    *(float*)((uint8_t*)L + 0xe64) = col_gap;
    *(float*)((uint8_t*)L + 0xe04) = row_pad;
    f_moveto(L, LX, Y(LY, LH), 0.f); if (ls != 1.f) f_scale(L, ls, ls, 1.f);
    f_clip(L, true);
    vfn<void (SYSV*)(void*, void*)>(w, 0x598)(w, L);
    // Read default left-align byte from a fresh label before addButtonOption overwrites it to right-align (3)
    uint8_t left_align = 1;
    void* hA = make_label(L, "ACTION");
    if (valid_obj(hA)) rd((uint8_t*)hA + 0x5f0, &left_align, 1);
    // rows, grouped (proposal of G9.7 stage 2): MOVEMENT, COMBAT, AMMO, MELEE, INTERFACE, LOADER (+ DIRECTOR MODE in G9.9j)
    static const char* groups[] = {"MOVEMENT", "COMBAT", "AMMO", "MELEE", "INTERFACE", "LOADER"
#ifdef G99J
        , "DIRECTOR MODE"
#endif
    };
    const int n = platform_action_count(); int rows = 0, k2 = 0, named = 0;
#ifdef G96D3B
    g_rows.clear(); g_btn_w = btn_w; g_btn_h = btn_h;
    g_cap_row = -1; g_cap_col = 0; g_capturing_flag.store(false); g_nav_active = false;
#endif
    for (const char* g : groups) {
        bool header_done = false;
        for (int a = 0; a < n; ++a) {
            std::string an; std::vector<std::string> keys; bool loader_action = false;
            if (!platform_action_row(a, &an, &keys, &loader_action) || strcmp(group_of(an), g) != 0) continue;
            const char* lab = label_of(an); if (!lab) continue;
            if (!header_done) {
                const float gh = 13.5f;
                // Plain empty Sprite container (same class addButtonOption uses for rows: invisible, no black bar)
                void* hdr = f_new(0x648); f_sprite0(hdr);
                *(float*)((uint8_t*)hdr + 0x2bc) = list_w - 10.f; *(float*)((uint8_t*)hdr + 0x2c0) = gh;
                void* hl = make_label(L, g);
                if (valid_obj(hl)) {
                    recolor(hl, kInk2); f_scale(hl, 0.80f, 0.80f, 1.f);
                    f_moveto(hl, pad_x, 3.2f, 0.f);
                    vfn<void (SYSV*)(void*, void*)>(hdr, 0x598)(hdr, hl);
                }
                fill_rect(hdr, pad_x, 0.8f, list_w - pad_x * 2.f - 10.f, 0.7f, kInkRule, 1.f);
                vfn<void (SYSV*)(void*, void*, bool)>(L, 0xb68)(L, hdr, true);
                header_done = true;
            }
            const bool pause = an == "pause";
            std::string k1 = pause ? "ESC (FIXED)" : keys.empty() ? "NO KEY" : keys[0];
            const int n0 = l_count(L);
            g_cap_mode = 1; g_cap_L = L; g_cap_label = g_cap_button = nullptr;
            ShortStr s1 = sso(lab), s2 = sso(k1.c_str()); f_addbtn(L, &s1, &s2);
            g_cap_mode = 0; g_cap_L = nullptr; ++rows;
            void* row = l_count(L) == n0 + 1 ? l_at(L, n0) : nullptr; void* b1 = g_cap_button; void* lb = g_cap_label;
            void* b2_out = nullptr;
            if (lb && valid_obj(lb)) {
                recolor(lb, kInk);
                *(uint8_t*)((uint8_t*)lb + 0x5f0) = left_align;
                const float lsc = 0.78f; f_scale(lb, lsc, lsc, 1.f);
                const float ly = (row_h - fx(lb, 0x2c0) * lsc) * 0.5f + fx(lb, 0xb8) * lsc;
                f_moveto(lb, pad_x + fx(lb, 0xb4) * lsc, ly, 0.f);
            }
            if (b1) {
                char nm[24]; snprintf(nm, sizeof nm, "pcmap:%s:1", an.c_str()); if (!pause && set_name(b1, nm)) ++named;
                key_look(b1, btn_w, btn_h, 0xFFFFFF, pause ? kInk2 : kInk, 0.72f);
                const float bx1 = col1_x + fx(b1, 0xb4) * fx(b1, 0xa4);
                const float by1 = (row_h - btn_h) * 0.5f + fx(b1, 0xb8) * fx(b1, 0xa8);
                f_moveto(b1, bx1, by1, 0.f);
            }
            if (row && b1 && an.compare(0, 5, "move_") == 0) {   // KEY 2 column: child of the same row, focus column 1
                std::string kk = keys.size() > 1 ? keys[1] : "NO KEY";
                void* b2 = make_button(L, kk.c_str());
                if (b2) {
                    b2_out = b2;
                    char nm[24]; snprintf(nm, sizeof nm, "pcmap:%s:2", an.c_str()); set_name(b2, nm);
                    key_look(b2, btn_w, btn_h, 0xFFFFFF, kInk, 0.72f);
                    const float bx2 = col2_x + fx(b2, 0xb4) * fx(b2, 0xa4);
                    const float by2 = (row_h - btn_h) * 0.5f + fx(b2, 0xb8) * fx(b2, 0xa8);
                    f_moveto(b2, bx2, by2, 0.f);
                    vfn<void (SYSV*)(void*, void*)>(row, 0x598)(row, b2);
                    int b1x = 0, b1y = 0; rd((uint8_t*)b1 + 0x320, &b1x, 4); rd((uint8_t*)b1 + 0x324, &b1y, 4);
                    void* fm = vfn<void* (SYSV*)(void*)>(L, 0xc40)(L);
                    if (fm) vfn<void (SYSV*)(void*, void*, int, int)>(fm, 0x890)(fm, b2, b1x + 1, b1y);
                    ++k2;
                    slog("G9.6d 3a: KEY 2 '%s' for %s: button %p child of row %p at (%.1f, %.1f), key1 at (%.1f, %.1f) w %.1f, focus (%d,%d)",
                         kk.c_str(), an.c_str(), b2, row, bx2, by2, fx(b1, 0x98), fx(b1, 0x9c), btn_w, b1x + 1, b1y);
                }
            }
#ifdef G99J
            else if (row && b1 && (an == "dir_fov_in" || an == "dir_fov_out")) {   // fixed mouse wheel indicator in KEY 2
                void* bw = make_button(L, "MOUSE WHEEL");
                if (bw) {
                    key_look(bw, btn_w, btn_h, 0xFFFFFF, kInk2, 0.62f);
                    const float bx2 = col2_x + fx(bw, 0xb4) * fx(bw, 0xa4);
                    const float by2 = (row_h - btn_h) * 0.5f + fx(bw, 0xb8) * fx(bw, 0xa8);
                    f_moveto(bw, bx2, by2, 0.f);
                    vfn<void (SYSV*)(void*, void*)>(row, 0x598)(row, bw);
                }
            }
#endif
#ifdef G96D3B
            {
                PendingRow pr;
                pr.act_idx = a; pr.action = an; pr.label = lab;
                pr.is_move = an.compare(0, 5, "move_") == 0;
                pr.is_pause = pause; pr.is_pc_mode = an == "pc_mode";
#ifdef G99J
                pr.is_dir = an.compare(0, 4, "dir_") == 0;
                pr.is_dir_toggle = an == "dir_toggle";
                pr.is_ab = (an == "ab_view_left" || an == "ab_view_right" || an == "ab_view_down" || an == "ab_speed");
#endif
                std::string dummy; std::vector<int> curc, defc;
                if (platform_action_row_codes(a, &dummy, &curc, &defc)) {
                    pr.orig[0] = pr.cur[0] = curc.size() > 0 ? curc[0] : 0;
                    pr.orig[1] = pr.cur[1] = (pr.is_move && curc.size() > 1) ? curc[1] : 0;
                    pr.def[0] = defc.size() > 0 ? defc[0] : 0;
                    pr.def[1] = (pr.is_move && defc.size() > 1) ? defc[1] : 0;
                }
                pr.btn[0] = b1; pr.btn[1] = b2_out;
                g_rows.push_back(pr);
            }
#endif
        }
    }
    // fixed texts and footer, children of the window (outside the clipped list)
    auto place = [&](void* o, float x, float top, float sc) {
        if (!o) return;
        if (sc != 1.f) f_scale(o, sc, sc, 1.f);
        f_moveto(o, x, Y(top, fx(o, 0x2c0) * sc), 0.f);
        vfn<void (SYSV*)(void*, void*)>(w, 0x598)(w, o);
    };
    void* title = make_label(L, "PC CONTROLS");
    if (title) {
#ifdef G104A
        const float tsc = 1.35f * (is_16_9 ? 1.f : uk);
#else
        const float tsc = 1.35f;
#endif
        recolor(title, kParch);
        const float tw = f_textwidth(title, false) * tsc;
        place(title, SW * 0.5f - tw * 0.5f, FY + 7 * ky, tsc);
    }
#ifdef G104A
    const float hsc = 0.82f * (is_16_9 ? 1.f : uk);
#else
    const float hsc = 0.82f;
#endif
    if (hA) { recolor(hA, kInk2); place(hA, LX + pad_x * ls, PY + 4 * ky, hsc); }
    void* h1 = make_label(L, "KEY 1");
    if (h1) { recolor(h1, kInk2); place(h1, LX + (col1_x + btn_w * 0.5f) * ls - f_textwidth(h1, false) * hsc * 0.5f, PY + 4 * ky, hsc); }
    void* h2 = make_label(L, "KEY 2");
    if (h2) { recolor(h2, kInk2); place(h2, LX + (col2_x + btn_w * 0.5f) * ls - f_textwidth(h2, false) * hsc * 0.5f, PY + 4 * ky, hsc); }
#ifdef G96D3B
    g_status_lbl = make_label(L, "");
    if (g_status_lbl) {
#ifdef G104A
        const float stsc = 0.72f * (is_16_9 ? 1.f : uk);
#else
        const float stsc = 0.72f;
#endif
        g_status_cx = LX + (pad_x + 48.f + col1_x) * 0.5f * ls;
        g_status_y = Y(PY + 4.5f * ky, fx(g_status_lbl, 0x2c0) * stsc);
        recolor(g_status_lbl, kInk2); f_scale(g_status_lbl, stsc, stsc, 1.f);
        f_moveto(g_status_lbl, g_status_cx, g_status_y, 0.f);
        vfn<void (SYSV*)(void*, void*)>(w, 0x598)(w, g_status_lbl);
    }
#endif
    fill_rect(w, LX + pad_x * ls, Y(PY + 18 * ky, 0.9f), LW - (pad_x * 2.f + 10.f) * ls, 0.9f, kInk2, 0.65f);
    {   // help line in three short labels with breathing room between parchment (y=260) and footer (y=287)
        const char* hl[] = {"RIGHT-CLICK: DEFAULT", "BACKSPACE: CLEAR", "ESC: CANCEL"};
        const float hx[] = {PX + PW * 0.18f, PX + PW * 0.50f, PX + PW * 0.82f};
#ifdef G104A
        const float hlsc = 0.78f * (is_16_9 ? 1.f : uk);
#else
        const float hlsc = 0.78f;
#endif
        for (int i = 0; i < 3; ++i) {
            void* h = make_label(L, hl[i]);
            if (h) { recolor(h, 0xC8BAA0); place(h, hx[i] - f_textwidth(h, false) * hlsc * 0.5f, PY + PH + 6 * ky, hlsc); }
        }
    }
#ifdef G104A
    const float fbw = 62.f * (is_16_9 ? 1.f : uk), fbh = 19.f * (is_16_9 ? 1.f : uk);
    const float fsc = 0.80f * (is_16_9 ? 1.f : uk);
#else
    const float fbw = 62.f, fbh = 19.f;
    const float fsc = 0.80f;
#endif
    struct Foot { const char* txt; const char* nm; float x; } foot[] = {
        {"DEFAULT ALL", "pcf:default_all", PX + 6 * kx},
        {"CANCEL", "pcf:cancel", PX + PW - fbw * 2.f - 14 * kx},
        {"APPLY", "pcf:apply", PX + PW - fbw - 6 * kx}};
    int fcount = 0;
    for (auto& f : foot) {
        void* b = make_button(L, f.txt); if (!b) continue;
        set_name(b, f.nm); key_look(b, fbw, fbh, kBrass, kInk, fsc);
        f_moveto(b, f.x, Y(FY + FH - 32 * ky, fbh), 0.f);
        vfn<void (SYSV*)(void*, void*)>(w, 0x598)(w, b); ++fcount;
    }
    f_focusadd(w + 0x6a8, L, 0, 0);
    f_addwin(layer, w);
    vfn<void (SYSV*)(void*, bool, int)>(w, 0x9f8)(w, true, -1);
    g_win = w; g_plist = L;
#ifdef G96D3B
    g_panel_open_flag.store(true);
    refresh_banner_idle();
#endif
    slog("G9.6d 3a panel: opened read-only, new layout (window %p, screen %.0fx%.0f, textures %s, list %p at (%.0f,%.0f) %.0fx%.0f scale %.2f clipped, %d rows, %d KEY 2, %d KEY 1 named, %d footer buttons, %d list items, row_h %.1f pad %.1f, col1 %.1f col2 %.1f w %.1f)",
         w, SW, SH, g_tex_ok ? "approved provisional" : "game skins only", L, LX, LY, LW, LH, ls, rows, k2, named, fcount, l_count(L), row_h, row_pad, col1_x, col2_x, btn_w);
}
// capture the label and button addButtonOption makes for our panel rows (only while g_cap_mode is set, game thread)
typedef void* (SYSV* PFN_mk)(void*, const void*);
static PFN_mk o_getlabel, o_getbutton;
static SYSV void* h_getlabel(void* s, const void* t) { void* r = o_getlabel(s, t); if (g_cap_mode && s == g_cap_L) g_cap_label = r; return r; }
static SYSV void* h_getbutton(void* s, const void* t) { void* r = o_getbutton(s, t); if (g_cap_mode && s == g_cap_L) g_cap_button = r; return r; }
// route B: LabelButton::onRelease; only our names are logged; every call goes on to the original
static SYSV void h_lbrel(void* self, void* ev, bool b) {
    char nm[32] = "";
    if (self && str_text((uint8_t*)self + 0x50, nm, sizeof nm)) {
#ifdef G98
        if (b && !strncmp(nm, "g98:", 4)) {
            extern void g98_on_button_release(const char*);
            g98_on_button_release(nm);
        }
#endif
#ifdef G104C
        if (b && !strncmp(nm, "g104c:", 6)) {
            extern void g104c_on_button_release(const char*);
            g104c_on_button_release(nm);
        }
#endif
#if defined(G15_TRAILER) && defined(G156A)
        if (b && !strncmp(nm, "scene:", 6)) g156_release(nm);
#endif
        if (!strncmp(nm, "pcmap:", 6) || !strncmp(nm, "pcf:", 4)) {
#ifdef G96D3B
        slog("G9.6d 3b route B: LabelButton::onRelease '%s' (button %p, flag %d, panel %s)", nm, self, (int)b, g_win ? "open" : "none");
        if (b && g_win) {
            if (!strncmp(nm, "pcmap:", 6)) {
                std::string s(nm + 6);
                size_t sep = s.rfind(':');
                if (sep != std::string::npos) {
                    std::string act = s.substr(0, sep);
                    int col = atoi(s.substr(sep + 1).c_str()) - 1;
                    for (int i = 0; i < (int)g_rows.size(); ++i) if (g_rows[i].action == act) { start_capture(i, col); break; }
                }
            } else if (!strcmp(nm, "pcf:default_all")) {
                handle_default_all();
#ifdef G96D3C
            } else if (!strcmp(nm, "pcf:cancel")) {
                handle_cancel_btn();
            } else if (!strcmp(nm, "pcf:apply")) {
                handle_apply_btn();
#else
            } else if (!strcmp(nm, "pcf:cancel") || !strcmp(nm, "pcf:apply")) {
                set_status("SAVE/CANCEL NOT ACTIVE IN 3B", kInk2);
                slog("G9.6d 3b: '%s' tapped (not active in step 3b; no save)", nm);
#endif
            }
        }
#else
        slog("G9.6d 3a route B: LabelButton::onRelease '%s' (button %p, flag %d, panel %s): read only, nothing changed", nm, self, (int)b, g_win ? "open" : "none");
#endif
        }
    }
    o_lbrel(self, ev, b);
}
#endif
static SYSV void h_changed2(void* self, void* ev) {
    void* sender = nullptr; char nm[64] = "";
    if (ev && rd((uint8_t*)ev + 0x10, &sender, 8) && sender && str_text((uint8_t*)sender + 0x50, nm, sizeof nm)) {
        if (!strcmp(nm, kRow)) {
            slog("G9.6d: 'PC controls | Edit' tapped (list %p, button %p): opening the read-only panel", self, sender);
            open_panel();
            return;   // our option: the game's handler does not know it
        }
#ifdef G104C
        extern bool g104c_handle_option_changed(const char* name);
        if (g104c_handle_option_changed(nm)) return;
#endif
    }
    o_changed(self, ev);
}
#endif
#if defined(G15_TRAILER) && defined(G156A)
#include "g156_picker.inc"   // G15.6a: scene picker (trailer build only)
#endif
void g96d_install(uint8_t* base, uint64_t (*find)(const char*)) {
    GB = base;
#if defined(G15_TRAILER) && defined(G156A)
    g156_install(find);
#endif
    f_addbtn = (PFN_addbtn)find("_ZN15GameOptionsList15addButtonOptionERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEES8_");
    if (!f_addbtn || (uint64_t)f_addbtn - (uint64_t)base != 0x10e2710) {
        slog("G9.6d: GameOptionsList::addButtonOption not at the expected address (%p): PC controls row not installed", (void*)f_addbtn); return; }
    int ok = 0;
#ifndef G96D2
    ok += swap_at(0x162c610, 0x1057970, (void*)h_aof, (void**)&o_aof, "OptionsList::addOptionsFor");
    ok += swap_at(0x162c578, 0x105a210, (void*)h_changed, (void**)&o_changed, "OptionsList::optionChanged");
    slog("G9.6d step 1 installed %d of 2 hooks: 'PC controls | Edit' row in Options > CONTROLS (tap logged only)", ok);
#else
    struct Need { const char* sym; uint64_t off; void** out; } need[] = {
        {"_Znwm", 0x14d9eb0, (void**)&f_new}, {"_ZN6WindowC1Ev", 0xd7ca60, (void**)&f_winctor},
        {"_ZN15GameOptionsListC2Effi", 0x10dfd00, (void**)&f_golctor}, {"_ZN8Object3D6moveToEfff", 0xb08210, (void**)&f_moveto},
        {"_ZN12FocusManager3addEP13DisplayObjectii", 0xe1d580, (void**)&f_focusadd}, {"_ZN7Layer2D9addWindowEP6Window", 0xe51200, (void**)&f_addwin}};
    for (auto& n : need) { uint64_t a = find(n.sym); if (!a || a - (uint64_t)base != n.off) { slog("G9.6d step 2: %s not at image+0x%llx (%p): not installed", n.sym, (unsigned long long)n.off, (void*)a); return; } *n.out = (void*)a; }
    ok += swap_at(0x162c610, 0x1057970, (void*)h_aof2, (void**)&o_aof, "OptionsList::addOptionsFor");
    ok += swap_at(0x162c578, 0x105a210, (void*)h_changed2, (void**)&o_changed, "OptionsList::optionChanged");
    ok += swap_at(0x162c528, 0x10e1da0, (void*)h_addopt, (void**)&o_addopt, "OptionsList::addOption(int*)");
    ok += swap_at(0x166b4f8, 0x10e6060, (void*)h_gchanged, (void**)&o_gchanged, "GameOptionsList::optionChanged");
    ok += swap_at(0x166a7e8, 0x10e0510, (void*)h_gd2, (void**)&o_gd2, "GameOptionsList D2");
    ok += swap_at(0x166a7f0, 0x10e1100, (void*)h_gd0, (void**)&o_gd0, "GameOptionsList D0");
    ok += swap_at(0x156fca0, 0xd7d240, (void*)h_wd2, (void**)&o_wd2, "Window D2");
    ok += swap_at(0x156fca8, 0xd7d4c0, (void*)h_wd0, (void**)&o_wd0, "Window D0");
    slog("G9.6d step 2 installed %d of 8 hooks: PC row on top, AUTO ATTACK/AUTO AIM at the end (not in battle), read-only panel", ok);
#ifdef G96D3A
    struct Need3 { const char* sym; uint64_t off; void** out; } need3[] = {
        {"_ZN14TextureManager5cacheERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEPvi14GpuPixelFormatii", 0xbae980, (void**)&f_cache},
        {"_ZN14TextureManager9hasLoadedERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE", 0xbaee30, (void**)&f_hasloaded},
        {"_ZN14TextureManager14getTextureDataERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE", 0xbae650, (void**)&f_gettex},
        {"_ZN14TextureManager12addTextureIdERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEES8_fffff", 0xbaf670, (void**)&f_addtexid},
        {"_ZN11UIComponent22setElementSkinWithSizeEiRKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEff", 0xd6a6a0, (void**)&f_skinws},
        {"_ZN11UIComponent10getElementEi", 0xd6bd20, (void**)&f_getel},
        {"_ZN6Sprite19enable9SliceScalingEffff", 0xd1a270, (void**)&f_9s},
        {"_ZN13DisplayObject8setColorEif", 0xd36860, (void**)&f_setcolor},
        {"_ZN13DisplayObject17setColorRecursiveEi", 0xd37740, (void**)&f_colorrec},
        {"_ZN4List15useClippingMaskEb", 0xd8e8a0, (void**)&f_clip},
        {"_ZN6Sprite11tileTextureEii", 0xd19a90, (void**)&f_tile},
        {"_ZN11LabelButton8getLabelEv", 0xe2a300, (void**)&f_btnlabel},
        {"_ZN15GameOptionsList9addHeaderERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEf", 0x10e21a0, (void**)&f_addhdr},
        {"_ZN8Object3D8setScaleEfff", 0xb08bd0, (void**)&f_scale},
        {"_ZN6SpriteC1ERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEff", 0xd18f50, (void**)&f_spritector},
        {"_ZN11UIComponent7setSizeEff", 0xd6bdc0, (void**)&f_uisize},
        {"_ZN4FillC1Effifff", 0xd1d910, (void**)&f_fillctor},
        {"_ZN9TextField12getTextWidthEb", 0xd276a0, (void**)&f_textwidth},
        {"_ZN6SpriteC1Ev", 0xd18830, (void**)&f_sprite0}};
    for (auto& n3 : need3) { uint64_t a = find(n3.sym); if (!a || a - (uint64_t)base != n3.off) { slog("G9.6d 3a: %s not at image+0x%llx (%p): 3a layout not installed (step 2 panel would be missing too)", n3.sym, (unsigned long long)n3.off, (void*)a); return; } *n3.out = (void*)a; }
    int ok3 = 0;
    ok3 += swap_at(0x166b5b8, 0x10efd30, (void*)h_getlabel, (void**)&o_getlabel, "GameOptionsList::getLabel slot 0xdd0");
    ok3 += swap_at(0x166b5c0, 0x10efdf0, (void*)h_getbutton, (void**)&o_getbutton, "GameOptionsList::getButton slot 0xdd8");
    ok3 += swap_at(0x15ab3d8, 0xe2a4f0, (void*)h_lbrel, (void**)&o_lbrel, "LabelButton::onRelease slot 0xa10 (route B)");
    slog("G9.6d step 3a installed %d of 3 hooks: new-layout read-only panel, KEY 2 column, route B", ok3);
#ifdef G96D3B
    struct Need3b { const char* sym; uint64_t off; void** out; } need3b[] = {
        {"_ZN11LabelButton8setLabelERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE", 0xe29c90, (void**)&f_setlabel},
        {"_ZN9TextField7setTextERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE", 0xd28370, (void**)&f_settext},
        {"_ZN12FocusManager8activateEbb", 0xe1d280, (void**)&f_fm_activate},
        {"_ZN12FocusManager10setFocusAtEii", 0xe1ddf0, (void**)&f_fm_setat},
        {"_ZN12FocusManager9moveFocusEffb", 0xe1d9b0, (void**)&f_fm_move},
        {"_ZN21ScrollingFocusManager9moveFocusEffb", 0xe1f150, (void**)&f_sfm_move}};
    for (auto& nb : need3b) { uint64_t a = find(nb.sym); if (!a || a - (uint64_t)base != nb.off) { slog("G9.6d 3b: %s not at image+0x%llx (%p)", nb.sym, (unsigned long long)nb.off, (void*)a); } else *nb.out = (void*)a; }
    p3b_viewport = (int32_t*)find("_ZN8Graphics14screenViewPortE");
    p3b_unrot_w = (float*)find("_ZN6Global20unrotatedScreenWidthE");
    p3b_unrot_h = (float*)find("_ZN6Global21unrotatedScreenHeightE");
    p3b_driver = (void**)find("_ZN2fm13androidDriverE");
    slog("G9.6d step 3b ready: setLabel=%p setText=%p fm_move=%p sfm_move=%p viewport=%p driver=%p (pending edits only, no save)",
         (void*)f_setlabel, (void*)f_settext, (void*)f_fm_move, (void*)f_sfm_move, (void*)p3b_viewport, (void*)p3b_driver);
#ifdef G96D3C
    {
        uint64_t a = find("_ZN6Window5closeEb");
        if (a && a - (uint64_t)base == 0xd7dee0) f_winclose = (PFN_winclose)a;
        slog("G9.6d step 3c ready: Window::close=%p (APPLY/validate/.bak/save/reload, CANCEL, ESC AGAIN TO DISCARD)", (void*)f_winclose);
    }
#endif
#endif
#endif
#endif
}
