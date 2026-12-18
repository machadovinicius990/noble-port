// G9.8: Pause menu removed -> open OptionsWindow directly (built only into build/g98.exe, -DG98 on top of g96d3c).
// Memory only. All game calls happen on the game thread.
//  - Hub / strategic map / battle: PauseWindow::onOpen (and Game3DPauseWindow::onOpen) runs its original pause logic
//    (GamePauseWindow::pause() in battle) and immediately opens OptionsWindow via GamePauseWindow::openOptions(self, nullptr).
//  - Closing OptionsWindow (via Esc or CONTINUE) runs GameOptionsWindow::onClose, which closes the underlying
//    GamePauseWindow::current via Window::close(cur, true) -> PauseWindow::onClose -> GamePauseWindow::unpause().
//  - Battle only: adds a "RETREAT" button in OptionsWindow's footer to the left of CONTINUE (name "g98:retreat", routed
//    through LabelButton::onRelease route B in g96d.cpp) that invokes GamePauseWindow::quit(cur, nullptr) (native confirm
//    dialog; cancel returns to OptionsWindow with battle still paused; confirm retreats to the map). Outside battle,
//    RETREAT is hidden off-screen.
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>

#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
bool platform_in_battle();

static uint8_t* GB = nullptr;
static unsigned long long off_of(const void* p) { uint64_t v = (uint64_t)p, b = (uint64_t)GB; return v >= b ? v - b : 0; }
static bool rd(const void* p, void* out, size_t n) { SIZE_T got = 0; return ReadProcessMemory(GetCurrentProcess(), p, out, n, &got) && got == n; }
static bool valid_obj(void* o) {
    void* vt = nullptr; if (!o || !rd(o, &vt, 8)) return false;
    const uint64_t v = (uint64_t)vt, b = (uint64_t)GB; return v > b + 0x1500000 && v < b + 0x1800000;
}
template <class F> static F vfn(void* obj, unsigned slot) { void** vt = *(void***)obj; return (F)vt[slot / 8]; }
static bool swap_at(uint64_t at_off, uint64_t expect_off, void* repl, void** orig, const char* what) {
    void** at = (void**)(GB + at_off); void* expect = GB + expect_off;
    if (*at != expect) { slog("G9.8 %s NOT installed: image+0x%llx holds image+0x%llx, expected 0x%llx", what, (unsigned long long)at_off, off_of(*at), (unsigned long long)expect_off); return false; }
    DWORD old; if (!VirtualProtect(at, 8, PAGE_READWRITE, &old)) return false;
    *at = repl; VirtualProtect(at, 8, old, &old); if (orig) *orig = expect; return true;
}
struct ShortStr98 { uint8_t b[24]; };
static ShortStr98 sso98(const char* s) { ShortStr98 r{}; size_t n = strlen(s); if (n > 22) n = 22; r.b[0] = (uint8_t)(n * 2); memcpy(r.b + 1, s, n); return r; }
static bool set_name98(void* btn, const char* nm) {
    uint8_t b[24]; if (!btn || !rd((uint8_t*)btn + 0x50, b, 24) || (b[0] & 1) || strlen(nm) > 22) return false;
    ShortStr98 s = sso98(nm); memcpy((uint8_t*)btn + 0x50, s.b, 24); return true;
}
static bool in_battle_now98() {
    void* env = nullptr; void* vt = nullptr;
    rd(GB + 0x183c8d0, &env, 8); if (env) rd(env, &vt, 8);
    return platform_in_battle() || vt == (void*)(GB + 0x15c0a10 + 0x10);
}
static void* current_pause_open() {
    void* cur = nullptr;
    if (!rd(GB + 0x1833b58, &cur, 8) || !cur) return nullptr;
    void* vt = nullptr; uint8_t open = 0;
    if (!rd(cur, &vt, 8) || !rd((uint8_t*)cur + 0x670, &open, 1) || !open) return nullptr;
    if (vt != GB + 0x16b4588 && vt != GB + 0x16694d0 && vt != GB + 0x167d5f0) return nullptr;
    return cur;
}

typedef void (SYSV* PFN_void)(void*);
typedef void (SYSV* PFN_ev)(void*, void*);
typedef void (SYSV* PFN_close)(void*, bool);
typedef void* (SYSV* PFN_getbtn)(void*, const void*);
typedef void (SYSV* PFN_moveto)(void*, float, float, float);
typedef void (SYSV* PFN_uisize)(void*, float, float);

static PFN_void o_pw_open = nullptr, o_pw_close = nullptr, o_g3d_open = nullptr;
static PFN_void o_opt_open = nullptr, o_opt_close = nullptr;
static PFN_void o_opt_d2 = nullptr, o_opt_d0 = nullptr;
static PFN_ev f_gpw_open_options = nullptr, f_gpw_quit = nullptr;
static PFN_close f_winclose = nullptr;
static PFN_getbtn f_ol_getbtn = nullptr;
static PFN_moveto f_moveto = nullptr;
static PFN_uisize f_uisize = nullptr;

static void* g_retreat_win = nullptr;
static void* g_retreat_btn = nullptr;
static void* g_opt_open_win = nullptr;
#ifdef G99B
void* g98_open_options_win() {
    if (!g_opt_open_win || !valid_obj(g_opt_open_win)) return nullptr;
    uint8_t open = 0;
    if (!rd((uint8_t*)g_opt_open_win + 0x670, &open, 1) || !open) return nullptr;
    return g_opt_open_win;
}
#endif
static void* g_pending_pw = nullptr;
static bool g_closing_pause = false;
static bool g_closing_opt = false;

static SYSV void h_pw_open(void* self) {
    o_pw_open(self);
    g_pending_pw = self;
    slog("G9.8: PauseWindow::onOpen (%p, battle=%d) -> queued OptionsWindow open for next frame", self, (int)in_battle_now98());
}
static SYSV void h_pw_close(void* self) {
    o_pw_close(self);
    if (g_closing_opt || !g_opt_open_win) return;
    void* ow = g_opt_open_win;
    uint8_t open = 0;
    if (valid_obj(ow) && rd((uint8_t*)ow + 0x670, &open, 1) && open && f_winclose) {
        g_closing_opt = true;
        slog("G9.8: PauseWindow::onClose (%p) -> closing open OptionsWindow %p cleanly", self, ow);
        f_winclose(ow, true);
        g_closing_opt = false;
    }
}
static SYSV void h_g3d_open(void* self) {
    o_g3d_open(self);
    g_pending_pw = self;
    slog("G9.8: Game3DPauseWindow::onOpen (%p, battle=%d) -> queued OptionsWindow open for next frame", self, (int)in_battle_now98());
}
void g98_frame() {
    if (!g_pending_pw) return;
    void* pw = g_pending_pw;
    g_pending_pw = nullptr;
    if (pw == current_pause_open() && f_gpw_open_options) {
        slog("G9.8: opening OptionsWindow on top of PauseWindow %p (battle=%d)", pw, (int)in_battle_now98());
        f_gpw_open_options(pw, nullptr);
    }
}
static SYSV void h_opt_open(void* self) {
    o_opt_open(self);
    g_opt_open_win = self;
    const bool battle = in_battle_now98();
    float SW = 0; rd(GB + 0x16f83f4, &SW, 4);
    if (battle && g_retreat_win != self && f_ol_getbtn && f_moveto && f_uisize) {
        void* ol = nullptr; rd(GB + 0x1832990, &ol, 8);   // OptionsList::current
        if (ol && valid_obj(ol)) {
            ShortStr98 txt = sso98("RETREAT");
            void* btn = f_ol_getbtn(ol, &txt);
            if (btn && valid_obj(btn)) {
                set_name98(btn, "g98:retreat");
#ifdef G99
                extern void g96d_style_key_btn(void*, float, float, int, int, float);
                g96d_style_key_btn(btn, 76.f, 22.f, 0xCBB482, 0x1E1813, 0.80f);
#else
                f_uisize(btn, 76.f, 24.f);
#endif
                vfn<void (SYSV*)(void*, void*)>(self, 0x598)(self, btn);
                g_retreat_win = self; g_retreat_btn = btn;
                slog("G9.8: created battle RETREAT button %p on OptionsWindow %p", btn, self);
            }
        }
    }
    if (g_retreat_win == self && g_retreat_btn && valid_obj(g_retreat_btn) && f_moveto) {
        if (battle && SW > 200.f) {
#ifdef G99
            const float rx = SW - 218.f, ry = 6.f;
#else
            const float rx = SW - 175.f, ry = 4.f;
#endif
            f_moveto(g_retreat_btn, rx, ry, 0.f);
            slog("G9.8: OptionsWindow::onOpen (%p, battle=1): RETREAT visible at (%.1f, %.1f)", self, rx, ry);
        } else {
            f_moveto(g_retreat_btn, -9999.f, -9999.f, 0.f);
            slog("G9.8: OptionsWindow::onOpen (%p, battle=0): RETREAT hidden", self);
        }
    } else {
        slog("G9.8: OptionsWindow::onOpen (%p, battle=%d): no RETREAT button", self, (int)battle);
    }
}
static SYSV void h_opt_close(void* self) {
    o_opt_close(self);
    if (g_opt_open_win == self) g_opt_open_win = nullptr;
    if (g_closing_pause) return;
    void* cur = current_pause_open();
    if (cur && f_winclose) {
        g_closing_pause = true;
        slog("G9.8: OptionsWindow::onClose (%p) -> closing underlying PauseWindow %p to resume game", self, cur);
        f_winclose(cur, true);
        g_closing_pause = false;
    }
}
static SYSV void h_opt_d2(void* self) {
    if (self && self == g_retreat_win) { g_retreat_win = nullptr; g_retreat_btn = nullptr; }
    if (self && self == g_opt_open_win) g_opt_open_win = nullptr;
    o_opt_d2(self);
}
static SYSV void h_opt_d0(void* self) {
    if (self && self == g_retreat_win) { g_retreat_win = nullptr; g_retreat_btn = nullptr; }
    if (self && self == g_opt_open_win) g_opt_open_win = nullptr;
    o_opt_d0(self);
}
void g98_on_button_release(const char* nm) {
    if (!nm || strcmp(nm, "g98:retreat") != 0) return;
    void* cur = current_pause_open();
    if (!cur || !f_gpw_quit) {
        slog("G9.8: RETREAT tapped but PauseWindow not open (%p)", cur);
        return;
    }
    slog("G9.8: RETREAT tapped in OptionsWindow -> calling GamePauseWindow::quit(%p) (native confirm dialog)", cur);
    f_gpw_quit(cur, nullptr);
}
void g98_install(uint8_t* base, uint64_t (*find)(const char*)) {
    GB = base;
    struct Need { const char* sym; uint64_t off; void** out; } need[] = {
        {"_ZN15GamePauseWindow11openOptionsEP5Event", 0x1128fd0, (void**)&f_gpw_open_options},
        {"_ZN15GamePauseWindow4quitEP5Event", 0x1128e40, (void**)&f_gpw_quit},
        {"_ZN6Window5closeEb", 0xd7dee0, (void**)&f_winclose},
        {"_ZN11OptionsList9getButtonERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE", 0x105b4d0, (void**)&f_ol_getbtn},
        {"_ZN8Object3D6moveToEfff", 0xb08210, (void**)&f_moveto},
        {"_ZN11UIComponent7setSizeEff", 0xd6bdc0, (void**)&f_uisize}};
    for (auto& n : need) {
        uint64_t a = find(n.sym);
        if (!a || a - (uint64_t)base != n.off) {
            slog("G9.8: %s not at image+0x%llx (%p): not installed", n.sym, (unsigned long long)n.off, (void*)a);
            return;
        }
        *n.out = (void*)a;
    }
    int ok = 0;
    ok += swap_at(0x16b4fb0, 0x126bfe0, (void*)h_pw_open, (void**)&o_pw_open, "PauseWindow::onOpen");
    ok += swap_at(0x16b4fd8, 0x126c000, (void*)h_pw_close, (void**)&o_pw_close, "PauseWindow::onClose");
    ok += swap_at(0x1669ef8, 0x1128990, (void*)h_g3d_open, (void**)&o_g3d_open, "Game3DPauseWindow::onOpen");
    ok += swap_at(0x16b0fe0, 0x113b020, (void*)h_opt_open, (void**)&o_opt_open, "OptionsWindow::onOpen");
    ok += swap_at(0x16b1008, 0x113b240, (void*)h_opt_close, (void**)&o_opt_close, "OptionsWindow::onClose");
    ok += swap_at(0x1683438, 0x113b020, (void*)h_opt_open, nullptr, "GameOptionsWindow::onOpen");
    ok += swap_at(0x1683460, 0x113b240, (void*)h_opt_close, nullptr, "GameOptionsWindow::onClose");
    ok += swap_at(0x16b05b8, 0x1256900, (void*)h_opt_d2, (void**)&o_opt_d2, "OptionsWindow D2");
    ok += swap_at(0x16b05c0, 0x1256930, (void*)h_opt_d0, (void**)&o_opt_d0, "OptionsWindow D0");
    slog("G9.8 installed %d of 8 hooks: Pause -> OptionsWindow directly + battle RETREAT button", ok);
}
