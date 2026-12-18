// G9.9: Visual reskin of OptionsWindow / OptionsList in Kroma Studio Brass & Parchment style
// (built only into build/g99.exe, -DG99 on top of -DG98). Memory only; reuses the 4 approved provisional
// textures from src/g96d3a_tex.h. Preserves all native tabs (APP, CONTROLS, DATA, OTHER), all handlers,
// profile/controls saving, Esc order, battle RETREAT (G9.8), and PC CONTROLS on top (G9.6d).
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#ifdef G99B
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <string>
#include <vector>
#endif

#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
bool g96d_ensure_textures();
void g96d_style_key_btn(void* btn, float bw, float bh, int tint, int text, float text_scale);

static uint8_t* GB = nullptr;
static unsigned long long off_of(const void* p) { uint64_t v = (uint64_t)p, b = (uint64_t)GB; return v >= b ? v - b : 0; }
static bool rd(const void* p, void* out, size_t n) { SIZE_T got = 0; return ReadProcessMemory(GetCurrentProcess(), p, out, n, &got) && got == n; }
static bool valid_obj(void* o) {
    void* vt = nullptr; if (!o || !rd(o, &vt, 8)) return false;
    const uint64_t v = (uint64_t)vt, b = (uint64_t)GB; return v > b + 0x1500000 && v < b + 0x1800000;
}
static float fx(void* o, int off) { float v = 0; rd((uint8_t*)o + off, &v, 4); return v; }
static bool swap_at(uint64_t at_off, uint64_t expect_off, void* repl, void** orig, const char* what) {
    void** at = (void**)(GB + at_off); void* expect = GB + expect_off;
    if (*at != expect) { slog("G9.9 %s NOT installed: image+0x%llx holds image+0x%llx, expected 0x%llx", what, (unsigned long long)at_off, off_of(*at), (unsigned long long)expect_off); return false; }
    DWORD old; if (!VirtualProtect(at, 8, PAGE_READWRITE, &old)) return false;
    *at = repl; VirtualProtect(at, 8, old, &old); if (orig) *orig = expect; return true;
}
struct ShortStr99 { uint8_t b[24]; };
static ShortStr99 sso99(const char* s) { ShortStr99 r{}; size_t n = strlen(s); if (n > 22) n = 22; r.b[0] = (uint8_t)(n * 2); memcpy(r.b + 1, s, n); return r; }

static const int kInk = 0x1E1813, kBrass = 0xCBB482;

typedef void* (SYSV* PFN_new)(size_t);
typedef void (SYSV* PFN_void)(void*);
typedef void* (SYSV* PFN_mk1)(void*, const void*);
typedef void* (SYSV* PFN_mk2)(void*, const void*, const void*);
typedef void (SYSV* PFN_skinws)(void*, int, const void*, float, float);
typedef void* (SYSV* PFN_getel)(void*, int);
typedef void (SYSV* PFN_9s)(void*, float, float, float, float);
typedef void (SYSV* PFN_setcolor)(void*, int, float);
typedef void (SYSV* PFN_colorrec)(void*, int);
typedef void (SYSV* PFN_tile)(void*, int, int);
typedef void (SYSV* PFN_spritector)(void*, const void*, float, float);
typedef void (SYSV* PFN_moveto)(void*, float, float, float);
typedef void (SYSV* PFN_addchildat)(void*, void*, int);
typedef int (SYSV* PFN_getchildidx)(void*, void*);
typedef void (SYSV* PFN_clip)(void*, bool);
template <class F> static F vfn99(void* obj, unsigned slot) { void** vt = *(void***)obj; return (F)vt[slot / 8]; }

static PFN_new f_new = nullptr;
static PFN_skinws f_skinws = nullptr;
static PFN_getel f_getel = nullptr;
static PFN_9s f_9s = nullptr;
static PFN_setcolor f_setcolor = nullptr;
static PFN_colorrec f_colorrec = nullptr;
static PFN_tile f_tile = nullptr;
static PFN_spritector f_spritector = nullptr;
static PFN_moveto f_moveto = nullptr;
static PFN_addchildat f_addchildat = nullptr;
static PFN_getchildidx f_getchildidx = nullptr;
static PFN_clip f_clip = nullptr;

static PFN_void o_opt_init = nullptr;
static PFN_mk1 o_ol_label = nullptr, o_ol_btn = nullptr;
static PFN_mk2 o_ol_toggle = nullptr, o_ol_slider = nullptr;

#ifdef G99B
extern void* g98_open_options_win();
extern bool g96d_panel_open();

typedef void (SYSV* PFN_tm_step)(void*, bool, bool);
typedef int (SYSV* PFN_tm_idx)(void*);
typedef void (SYSV* PFN_list_rem)(void*, void*, bool);
typedef void (SYSV* PFN_scale)(void*, float, float, float);
typedef void (SYSV* PFN_aof99)(void*, void*, bool);

static PFN_tm_step f_tm_prev = nullptr, f_tm_next = nullptr;
static PFN_tm_idx f_tm_selidx = nullptr;
static PFN_void f_ol_addgfx = nullptr, f_gol_clear = nullptr;
static PFN_list_rem f_list_remove = nullptr;
static PFN_scale f_scale99 = nullptr;
#ifdef G99G
typedef void (SYSV* PFN_uisize99)(void*, float, float);
static PFN_uisize99 f_uisize99 = nullptr;
#endif
#ifdef G104C
struct G104cMode { int w, h; bool is_native; };
struct G104cState { int w, h; bool borderless; int mon_w, mon_h; uint64_t seq; };
extern void platform_g104c_list(std::vector<G104cMode>& out);
extern G104cState platform_g104c_state();
extern void platform_g104c_apply(int w, int h, bool borderless);
extern void platform_g104c_revert();
extern void platform_g104c_commit();

typedef void (SYSV* PFN_addbtn99)(void*, const void*, const void*);
typedef void (SYSV* PFN_setstr99)(void*, const void*);
typedef void (SYSV* PFN_winctor99)(void*);
typedef void (SYSV* PFN_winclose99)(void*, bool);
typedef void (SYSV* PFN_addwin99)(void*, void*);
typedef void (SYSV* PFN_fillctor99)(void*, float, float, int, float, float, float);
typedef float (SYSV* PFN_textwidth99)(void*, bool);
typedef void* (SYSV* PFN_btnlabel99)(void*);

static PFN_addbtn99 f_addbtn99 = nullptr;
static PFN_setstr99 f_setlabel99 = nullptr, f_settext99 = nullptr;
static PFN_winctor99 f_winctor99 = nullptr;
static PFN_winclose99 f_winclose99 = nullptr;
static PFN_addwin99 f_addwin99 = nullptr;
static PFN_fillctor99 f_fillctor99 = nullptr;
static PFN_textwidth99 f_textwidth99 = nullptr;
static PFN_btnlabel99 f_btnlabel99 = nullptr;

static std::vector<G104cMode> g104c_modes;
static int g104c_cur_idx = 0, g104c_pend_idx = 0;
static bool g104c_cur_bl = false, g104c_pend_bl = false;
static uint64_t g104c_last_seq = 0;
static int g104c_cap_slot = -1;
static void* g104c_btns[3] = {nullptr, nullptr, nullptr}; // 0=mode, 1=size, 2=apply
static void* g104c_cwin = nullptr;
static void* g104c_ccount = nullptr;
static ULONGLONG g104c_cdeadline = 0;
static int g104c_clast_sec = -1;
static int g104c_open_delay = 0;
static std::atomic<bool> g104c_copen_flag{false};
static std::atomic<int> g104c_key_req{0}; // 1=keep, 2=revert

bool g104c_confirm_open() { return g104c_copen_flag.load(std::memory_order_acquire); }
void g104c_confirm_key(bool keep) { g104c_key_req.store(keep ? 1 : 2, std::memory_order_release); }

static std::string g104c_mode_label(const G104cMode& m) {
    char buf[48];
    if (m.is_native) snprintf(buf, sizeof buf, "%dx%d*", m.w, m.h);
    else snprintf(buf, sizeof buf, "%dx%d", m.w, m.h);
    return buf;
}

static int g104c_find_idx(int w, int h) {
    for (int i = 0; i < (int)g104c_modes.size(); ++i)
        if (g104c_modes[i].w == w && g104c_modes[i].h == h) return i;
    for (int i = 0; i < (int)g104c_modes.size(); ++i)
        if (g104c_modes[i].is_native) return i;
    return 0;
}

static bool g104c_is_dirty() {
    if (g104c_pend_bl != g104c_cur_bl) return true;
    if (!g104c_pend_bl && g104c_pend_idx != g104c_cur_idx) return true;
    return false;
}

static void g104c_sync_from_platform(bool reset_pending) {
    platform_g104c_list(g104c_modes);
    G104cState st = platform_g104c_state();
    g104c_last_seq = st.seq;
    g104c_cur_bl = st.borderless;
    g104c_cur_idx = g104c_find_idx(st.w, st.h);
    if (reset_pending) {
        g104c_pend_bl = g104c_cur_bl;
        g104c_pend_idx = g104c_cur_idx;
    }
}

static void g104c_set_btn_text(void* btn, const char* txt, int tint) {
    if (!btn || !valid_obj(btn) || !f_setlabel99) return;
    ShortStr99 s = sso99(txt);
    f_setlabel99(btn, &s);
    void* lb = f_btnlabel99 ? f_btnlabel99(btn) : nullptr;
    if (lb && valid_obj(lb) && f_colorrec) f_colorrec(lb, kInk);
    void* sk = f_getel ? f_getel(btn, 1000) : nullptr;
    if (sk && valid_obj(sk) && f_setcolor) f_setcolor(sk, tint, 1.f);
}

static void g104c_refresh_buttons() {
    if (g104c_modes.empty()) return;
    g104c_set_btn_text(g104c_btns[0], g104c_pend_bl ? "BORDERLESS" : "WINDOWED", 0xFFFFFF);
    if (g104c_pend_bl) {
        G104cState st = platform_g104c_state();
        char buf[48]; snprintf(buf, sizeof buf, "%dx%d*", st.mon_w, st.mon_h);
        g104c_set_btn_text(g104c_btns[1], buf, 0xE6DFD0);
    } else {
        int idx = (g104c_pend_idx >= 0 && g104c_pend_idx < (int)g104c_modes.size()) ? g104c_pend_idx : 0;
        g104c_set_btn_text(g104c_btns[1], g104c_mode_label(g104c_modes[idx]).c_str(), 0xFFFFFF);
    }
    const bool dirty = g104c_is_dirty();
    g104c_set_btn_text(g104c_btns[2], dirty ? "APPLY" : "CURRENT", dirty ? kBrass : 0xDDD5C5);
}

static void g104c_close_confirm() {
    g104c_copen_flag.store(false, std::memory_order_release);
    g104c_open_delay = 0;
    g104c_ccount = nullptr;
    g104c_clast_sec = -1;
    if (g104c_cwin && valid_obj(g104c_cwin) && f_winclose99) {
        void* w = g104c_cwin;
        g104c_cwin = nullptr;
        f_winclose99(w, true);
    } else {
        g104c_cwin = nullptr;
    }
}

static void g104c_finish_confirm(bool keep, const char* why) {
    g104c_close_confirm();
    if (keep) {
        platform_g104c_commit();
        slog("G10.4c confirm: KEPT display settings (%s)", why);
    } else {
        platform_g104c_revert();
        slog("G10.4c confirm: REVERTED display settings (%s)", why);
    }
}

static void g104c_open_confirm_modal() {
    if (g104c_cwin) g104c_close_confirm();
    void* ol = nullptr; rd(GB + 0x1832990, &ol, 8);
    void* layer = nullptr; rd(GB + 0x18290a8, &layer, 8);
    if (!layer || !valid_obj(layer) || !ol || !valid_obj(ol) || !f_new || !f_winctor99 || !f_addwin99 || !f_fillctor99 || !o_ol_label || !o_ol_btn) {
        slog("G10.4c confirm modal: missing game objects; auto-keeping");
        platform_g104c_commit();
        return;
    }
    float SW = 0, SH = 0; rd(GB + 0x16f83f4, &SW, 4); rd(GB + 0x16f83f8, &SH, 4);
    if (SW < 100.f || SH < 100.f) { SW = 569.f; SH = 320.f; }
    const float kx = SW / 569.f, ky = SH / 320.f;
    const float uk = kx < ky ? kx : ky;
    auto Y = [&](float top, float h) { return SH - top - h; };

    void* w = f_new(0xf00);
    f_winctor99(w);
    if (f_uisize99) f_uisize99(w, SW, SH);
    f_moveto(w, 0.f, 0.f, 0.f);
    auto add_child = [&](void* ch) { vfn99<void (SYSV*)(void*, void*)>(w, 0x598)(w, ch); };

    // Full-screen translucent dark backdrop
    void* bg = f_new(0x648);
    f_fillctor99(bg, SW, SH, 0x000000, 0.58f, 0.f, 0.f);
    f_moveto(bg, 0.f, 0.f, 0.f);
    add_child(bg);

    // Centered parchment card with leather frame
    const float BW = 260.f * uk, BH = 116.f * uk;
    const float BX = (SW - BW) * 0.5f, BY = (SH - BH) * 0.5f;
    ShortStr99 ft = sso99("noble_pc_frame_t");
    void* fr = f_new(0x648);
    f_spritector(fr, &ft, BW, BH);
    f_9s(fr, 18.f, 18.f, 18.f, 18.f);
    f_moveto(fr, BX, Y(BY, BH), 0.f);
    add_child(fr);

    const float pad = 8.f * uk;
    ShortStr99 pt = sso99("noble_pc_parch");
    void* pa = f_new(0x648);
    f_spritector(pa, &pt, BW - 2.f * pad, BH - 2.f * pad);
    f_tile(pa, 2, 1);
    f_moveto(pa, BX + pad, Y(BY + pad, BH - 2.f * pad), 0.f);
    add_child(pa);

    // Title
    ShortStr99 ts = sso99("KEEP DISPLAY SETTINGS?");
    void* tl = o_ol_label(ol, &ts);
    if (tl && valid_obj(tl)) {
        f_colorrec(tl, kInk);
        const float sc = 1.05f * uk;
        f_scale99(tl, sc, sc, 1.f);
        float tw = f_textwidth99 ? f_textwidth99(tl, false) * sc : 140.f * uk;
        f_moveto(tl, BX + (BW - tw) * 0.5f, Y(BY + 24.f * uk, 16.f * uk), 0.f);
        add_child(tl);
    }

    // Countdown label
    ShortStr99 cs = sso99("REVERTING IN 10 SECONDS");
    void* cl = o_ol_label(ol, &cs);
    if (cl && valid_obj(cl)) {
        f_colorrec(cl, 0x5A3A22);
        const float sc = 0.85f * uk;
        f_scale99(cl, sc, sc, 1.f);
        float cw = f_textwidth99 ? f_textwidth99(cl, false) * sc : 130.f * uk;
        f_moveto(cl, BX + (BW - cw) * 0.5f, Y(BY + 50.f * uk, 14.f * uk), 0.f);
        add_child(cl);
        g104c_ccount = cl;
    }

    // KEEP and REVERT buttons
    const float btnW = 86.f * uk, btnH = 24.f * uk;
    struct CBtn { const char* txt; const char* nm; float x; int tint; } cbs[] = {
        {"KEEP",   "g104c:keep",   BX + BW * 0.5f - btnW - 10.f * uk, kBrass},
        {"REVERT", "g104c:revert", BX + BW * 0.5f + 10.f * uk,        0xDDD5C5}
    };
    for (auto& cb : cbs) {
        ShortStr99 bt = sso99(cb.txt);
        void* b = o_ol_btn(ol, &bt);
        if (!b || !valid_obj(b)) continue;
        ShortStr99 bn = sso99(cb.nm);
        memcpy((uint8_t*)b + 0x50, &bn, sizeof bn);
        g96d_style_key_btn(b, btnW, btnH, cb.tint, kInk, 0.88f * uk);
        f_moveto(b, cb.x, Y(BY + BH - 36.f * uk, btnH), 0.f);
        add_child(b);
    }

    f_addwin99(layer, w);
    vfn99<void (SYSV*)(void*, bool, int)>(w, 0x9f8)(w, true, -1);
    g104c_cwin = w;
    g104c_cdeadline = GetTickCount64() + 10000ULL;
    g104c_clast_sec = 10;
    g104c_copen_flag.store(true, std::memory_order_release);
    slog("G10.4c confirm modal opened (window %p, screen %.0fx%.0f, 10s countdown)", w, SW, SH);
}

void g104c_on_button_release(const char* nm) {
    if (!g104c_cwin) return;
    if (!strcmp(nm, "g104c:keep")) g104c_finish_confirm(true, "KEEP button");
    else if (!strcmp(nm, "g104c:revert")) g104c_finish_confirm(false, "REVERT button");
}

bool g104c_handle_option_changed(const char* name) {
    if (!name || !name[0]) return false;
    if (_stricmp(name, "DISPLAY MODE") == 0) {
        g104c_pend_bl = !g104c_pend_bl;
        g104c_refresh_buttons();
        slog("G10.4c menu: DISPLAY MODE -> %s (dirty=%d)", g104c_pend_bl ? "BORDERLESS" : "WINDOWED", (int)g104c_is_dirty());
        return true;
    }
    if (_stricmp(name, "WINDOW SIZE") == 0) {
        if (g104c_modes.empty()) g104c_sync_from_platform(false);
        if (g104c_pend_bl) g104c_pend_bl = false;
        else if (!g104c_modes.empty()) g104c_pend_idx = (g104c_pend_idx + 1) % (int)g104c_modes.size();
        g104c_refresh_buttons();
        const auto& m = g104c_modes[g104c_pend_idx];
        slog("G10.4c menu: WINDOW SIZE -> %s (dirty=%d)", g104c_mode_label(m).c_str(), (int)g104c_is_dirty());
        return true;
    }
    if (_stricmp(name, "APPLY DISPLAY") == 0) {
        if (!g104c_is_dirty()) {
            slog("G10.4c menu: APPLY DISPLAY clicked (no pending change)");
            return true;
        }
        G104cState st = platform_g104c_state();
        int tw = st.mon_w, th = st.mon_h;
        if (!g104c_pend_bl && !g104c_modes.empty()) {
            tw = g104c_modes[g104c_pend_idx].w;
            th = g104c_modes[g104c_pend_idx].h;
        }
        slog("G10.4c menu: APPLY DISPLAY -> %s %dx%d", g104c_pend_bl ? "BORDERLESS" : "WINDOWED", tw, th);
        platform_g104c_apply(tw, th, g104c_pend_bl);
        g104c_open_delay = 4; // wait a few frames for surface resize & Global::screenWidth/Height to settle, then open 10s confirm modal
        return true;
    }
    return false;
}
#endif
static PFN_mk1 o_gettab = nullptr;

static std::atomic<bool> g99b_opt_open_flag{false};
static std::mutex g99b_mx;
static std::vector<int> g99b_tab_q;

static void* g99b_cap_list = nullptr;
static std::vector<std::string> g99b_cap_labels;

static bool str_text99(const void* s, char* out, size_t cap) {
    uint8_t b[24];
    if (!s || !cap || !rd(s, b, sizeof b)) { if (cap) out[0] = 0; return false; }
    if ((b[0] & 1) == 0) {
        size_t n = b[0] >> 1; if (n > 22) n = 22; if (n >= cap) n = cap - 1;
        memcpy(out, b + 1, n); out[n] = 0; return true;
    }
    uint64_t len = 0; const char* ptr = nullptr;
    memcpy(&len, b + 8, 8); memcpy(&ptr, b + 16, 8);
    if (!ptr || len > 1024) { out[0] = 0; return false; }
    size_t n = (size_t)len; if (n >= cap) n = cap - 1;
    if (!rd(ptr, out, n)) { out[0] = 0; return false; }
    out[n] = 0; return true;
}

static int l_count99(void* l) { return vfn99<int (SYSV*)(void*)>(l, 0xba8)(l); }
static void* l_at99(void* l, int i) { return vfn99<void* (SYSV*)(void*, int)>(l, 0xb90)(l, i); }
#ifdef G99C
extern const std::string& g91_startup_ini_path();
typedef void (SYSV* PFN_addopt_f)(void*, const void*, const void*, const void*, float, float, float*, bool);
typedef void (SYSV* PFN_void0)();
static PFN_addopt_f f_addopt_f = nullptr;
static PFN_void0 f_update_vol = nullptr;
static float g99c_user_snd = 1.f, g99c_user_mus = 1.f;
static bool g99c_was_open = false, g99c_dirty = false;
static void l_move99(void* l, void* o, int i) { vfn99<void (SYSV*)(void*, void*, int)>(l, 0xb78)(l, o, i); }
#ifdef G99D
static float g99d_aim_var = 0.50f;
static float g99d_user_aim = 0.50f;
static bool g99d_dirty = false;
static float clamp_aim(float v) { return v < 0.10f ? 0.10f : (v > 1.00f ? 1.00f : v); }
float g99d_aim_sens() { return g99d_user_aim; }

static void g99d_load_controls_ini() {
    const std::string& path = g91_startup_ini_path();
    float aim = 0.50f;
    bool found = false;
    FILE* f = fopen(path.c_str(), "rb");
    if (f) {
        bool in_ctl = false;
        char line[256];
        while (fgets(line, sizeof line, f)) {
            std::string s(line);
            while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
            size_t b = s.find_first_not_of(" \t");
            if (b == std::string::npos) continue;
            s = s.substr(b);
            if (s[0] == '#' || s[0] == ';') continue;
            if (s[0] == '[') { in_ctl = (s == "[controls]"); continue; }
            if (!in_ctl) continue;
            size_t eq = s.find('=');
            if (eq == std::string::npos) continue;
            std::string k = s.substr(0, eq), v = s.substr(eq + 1);
            while (!k.empty() && (k.back() == ' ' || k.back() == '\t')) k.pop_back();
            size_t vb = v.find_first_not_of(" \t");
            v = (vb == std::string::npos) ? "" : v.substr(vb);
            if (k == "aim_sensitivity") { aim = clamp_aim((float)atof(v.c_str()) / 100.f); found = true; }
        }
        fclose(f);
    }
    g99d_aim_var = aim;
    g99d_user_aim = aim;
    slog("G9.9d aim_sensitivity load (%s): %d%% (%s)", path.c_str(), (int)(aim * 100.f + 0.5f), found ? "ini" : "default");
}

static void g99d_save_controls_ini(float aim) {
    const std::string& path = g91_startup_ini_path();
    std::vector<std::string> out;
    FILE* f = fopen(path.c_str(), "rb");
    if (f) {
        bool in_ctl = false;
        char line[512];
        while (fgets(line, sizeof line, f)) {
            std::string s(line);
            while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
            std::string t = s;
            size_t b = t.find_first_not_of(" \t");
            t = (b == std::string::npos) ? "" : t.substr(b);
            if (!t.empty() && t[0] == '[') {
                in_ctl = (t == "[controls]");
                if (in_ctl) continue;
            }
            if (in_ctl) continue;
            out.push_back(s);
        }
        fclose(f);
    }
    while (!out.empty() && out.back().empty()) out.pop_back();
    if (!out.empty()) out.push_back("");
    char buf[64];
    out.push_back("[controls]");
    snprintf(buf, sizeof buf, "aim_sensitivity = %d", (int)(clamp_aim(aim) * 100.f + 0.5f));
    out.push_back(buf);
    FILE* w = fopen(path.c_str(), "wb");
    if (!w) { slog("G9.9d aim_sensitivity save FAILED: cannot open %s", path.c_str()); return; }
    for (const auto& l : out) { fwrite(l.data(), 1, l.size(), w); fputc('\n', w); }
    fclose(w);
    slog("G9.9d aim_sensitivity saved: %d%% -> %s", (int)(clamp_aim(aim) * 100.f + 0.5f), path.c_str());
}

void g99d_add_aim_slider(void* self, int tab_start, bool in_battle) {
    if (!self || !f_addopt_f) return;
    g99d_aim_var = g99d_user_aim;
    ShortStr99 empty = sso99("");
    ShortStr99 lbl = sso99("AIM SENSITIVITY");
    const int before = l_count99(self);
    f_addopt_f(self, &lbl, &empty, &empty, 0.10f, 1.00f, &g99d_aim_var, false);
    void* row = (l_count99(self) == before + 1) ? l_at99(self, before) : nullptr;
#ifdef G99G
    const int target_idx = tab_start + (in_battle ? 4 : 3);
#else
    const int target_idx = tab_start + 3;
#endif
    if (row && target_idx < l_count99(self)) {
        l_move99(self, row, target_idx);
    }
    slog("G9.9d CONTROLS tab (%s): added AIM SENSITIVITY slider at idx %d (val=%d%%, final=%d)",
         in_battle ? "battle" : "hub", target_idx, (int)(g99d_user_aim * 100.f + 0.5f), l_count99(self));
}
#endif

static float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }

static void g99c_load_audio_ini() {
    const std::string& path = g91_startup_ini_path();
    float snd = 1.f, mus = 1.f;
    bool found_snd = false, found_mus = false;
    FILE* f = fopen(path.c_str(), "rb");
    if (f) {
        bool in_audio = false;
        char line[256];
        while (fgets(line, sizeof line, f)) {
            std::string s(line);
            while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
            size_t b = s.find_first_not_of(" \t");
            if (b == std::string::npos) continue;
            s = s.substr(b);
            if (s[0] == '#' || s[0] == ';') continue;
            if (s[0] == '[') { in_audio = (s == "[audio]"); continue; }
            if (!in_audio) continue;
            size_t eq = s.find('=');
            if (eq == std::string::npos) continue;
            std::string k = s.substr(0, eq), v = s.substr(eq + 1);
            while (!k.empty() && (k.back() == ' ' || k.back() == '\t')) k.pop_back();
            size_t vb = v.find_first_not_of(" \t");
            v = (vb == std::string::npos) ? "" : v.substr(vb);
            if (k == "sound_volume") { snd = clamp01((float)atof(v.c_str()) / 100.f); found_snd = true; }
            else if (k == "music_volume") { mus = clamp01((float)atof(v.c_str()) / 100.f); found_mus = true; }
        }
        fclose(f);
    }
    *(float*)(GB + 0x16f8654) = snd;
    *(float*)(GB + 0x16f8658) = mus;
    g99c_user_snd = snd;
    g99c_user_mus = mus;
    slog("G9.9c audio load (%s): sound_volume=%d%% (%s) music_volume=%d%% (%s)",
         path.c_str(), (int)(snd * 100.f + 0.5f), found_snd ? "ini" : "default",
         (int)(mus * 100.f + 0.5f), found_mus ? "ini" : "default");
}

static void g99c_save_audio_ini(float snd, float mus) {
    const std::string& path = g91_startup_ini_path();
    std::vector<std::string> out;
    FILE* f = fopen(path.c_str(), "rb");
    if (f) {
        bool in_audio = false;
        char line[512];
        while (fgets(line, sizeof line, f)) {
            std::string s(line);
            while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
            std::string t = s;
            size_t b = t.find_first_not_of(" \t");
            t = (b == std::string::npos) ? "" : t.substr(b);
            if (!t.empty() && t[0] == '[') {
                in_audio = (t == "[audio]");
                if (in_audio) continue;
            }
            if (in_audio) continue;
            out.push_back(s);
        }
        fclose(f);
    }
    while (!out.empty() && out.back().empty()) out.pop_back();
    if (!out.empty()) out.push_back("");
    char buf[64];
    out.push_back("[audio]");
    snprintf(buf, sizeof buf, "sound_volume = %d", (int)(clamp01(snd) * 100.f + 0.5f));
    out.push_back(buf);
    snprintf(buf, sizeof buf, "music_volume = %d", (int)(clamp01(mus) * 100.f + 0.5f));
    out.push_back(buf);
    FILE* w = fopen(path.c_str(), "wb");
    if (!w) { slog("G9.9c audio save FAILED: cannot open %s", path.c_str()); return; }
    for (const auto& l : out) { fwrite(l.data(), 1, l.size(), w); fputc('\n', w); }
    fclose(w);
    slog("G9.9c audio saved: sound_volume=%d%% music_volume=%d%% -> %s",
         (int)(clamp01(snd) * 100.f + 0.5f), (int)(clamp01(mus) * 100.f + 0.5f), path.c_str());
}
#endif

static bool contains_ci(const std::string& hay, const char* needle) {
    if (!needle || !needle[0]) return false;
    std::string h = hay, n = needle;
    for (char& c : h) if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    for (char& c : n) if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    return h.find(n) != std::string::npos;
}

static bool is_graphics_row(const std::string& lab) {
    static const char* gfx[] = {
        "GRAPHICS", "QUALITY", "SHADOW", "RESOLUTION", "ANTI-ALIAS", "ANTIALIAS",
        "BLOOM", "EFFECTS", "DETAIL", "RENDER", "VSYNC", "FRAME", "FPS",
        "PARTICLE", "WATER", "POST", "TEXTURE", "LIGHTING"
    };
    for (const char* g : gfx) if (contains_ci(lab, g)) return true;
    return false;
}

static bool is_redundant_app_row(const std::string& lab) {
    static const char* drop[] = {
        "GOOGLE PLAY", "NOTIFICATION", "BATTERY"
    };
    for (const char* d : drop) if (contains_ci(lab, d)) return true;
    return is_graphics_row(lab);
}

static bool is_redundant_other_row(const std::string& lab) {
    static const char* drop[] = {
        "BUG REPORT", "PURCHASE", "RESTORE CODE", "PRIVACY"
    };
    for (const char* d : drop) if (contains_ci(lab, d)) return true;
    return false;
}

bool g99b_options_open() {
    return g99b_opt_open_flag.load(std::memory_order_acquire);
}

void g99b_tab_step(int dir) {
    std::lock_guard<std::mutex> lk(g99b_mx);
    g99b_tab_q.push_back(dir);
}

void g99b_frame() {
    void* ow = g98_open_options_win();
    const bool open = (ow != nullptr && valid_obj(ow) && !g96d_panel_open());
    g99b_opt_open_flag.store(open, std::memory_order_release);
#ifdef G104C
    {
        if (!open) {
            g104c_btns[0] = g104c_btns[1] = g104c_btns[2] = nullptr;
        }
        if (g104c_open_delay > 0) {
            if (--g104c_open_delay == 0) g104c_open_confirm_modal();
        }
        if (g104c_cwin) {
            int kr = g104c_key_req.exchange(0, std::memory_order_acq_rel);
            if (kr == 1) g104c_finish_confirm(true, "Enter key");
            else if (kr == 2) g104c_finish_confirm(false, "Esc key");
            else {
                ULONGLONG now = GetTickCount64();
                if (now >= g104c_cdeadline) {
                    g104c_finish_confirm(false, "timeout 10s");
                } else {
                    int rem = (int)((g104c_cdeadline - now + 999ULL) / 1000ULL);
                    if (rem != g104c_clast_sec && g104c_ccount && valid_obj(g104c_ccount) && f_settext99) {
                        g104c_clast_sec = rem;
                        char buf[48]; snprintf(buf, sizeof buf, "REVERTING IN %d SECONDS", rem);
                        ShortStr99 s = sso99(buf);
                        f_settext99(g104c_ccount, &s);
                    }
                }
            }
        }
        G104cState st = platform_g104c_state();
        if (st.seq != g104c_last_seq) {
            g104c_sync_from_platform(true);
            float SW = 0, SH = 0; rd(GB + 0x16f83f4, &SW, 4); rd(GB + 0x16f83f8, &SH, 4);
            slog("G10.4c sync: Global::screenWidth=%.0f screenHeight=%.0f game=%dx%d mode=%s (modes=%zu)",
                 SW, SH, st.w, st.h, st.borderless ? "borderless" : "windowed", g104c_modes.size());
            if (open) g104c_refresh_buttons();
        }
    }
#endif
#ifdef G99C
    {
        float* p_snd = (float*)(GB + 0x16f8654);
        float* p_mus = (float*)(GB + 0x16f8658);
        if (open) {
            float cur_snd = *p_snd, cur_mus = *p_mus;
            if (fabsf(cur_snd - g99c_user_snd) > 0.002f || fabsf(cur_mus - g99c_user_mus) > 0.002f) {
                cur_snd = clamp01(cur_snd);
                cur_mus = clamp01(cur_mus);
                *p_snd = cur_snd;
                *p_mus = cur_mus;
                g99c_user_snd = cur_snd;
                g99c_user_mus = cur_mus;
                g99c_dirty = true;
                if (f_update_vol) f_update_vol();
                slog("G9.9c audio live update: sound_volume=%d%% music_volume=%d%%",
                     (int)(cur_snd * 100.f + 0.5f), (int)(cur_mus * 100.f + 0.5f));
            }
#ifdef G99D
            if (fabsf(g99d_aim_var - g99d_user_aim) > 0.002f) {
                g99d_aim_var = clamp_aim(g99d_aim_var);
                g99d_user_aim = g99d_aim_var;
                g99d_dirty = true;
                slog("G9.9d aim_sensitivity live update: %d%% (%.2fx)",
                     (int)(g99d_user_aim * 100.f + 0.5f), g99d_user_aim);
            }
#endif
        } else {
            if (g99c_was_open && g99c_dirty) {
                g99c_dirty = false;
                g99c_save_audio_ini(g99c_user_snd, g99c_user_mus);
            }
#ifdef G99D
            if (g99c_was_open && g99d_dirty) {
                g99d_dirty = false;
                g99d_save_controls_ini(g99d_user_aim);
            }
            if (fabsf(g99d_aim_var - g99d_user_aim) > 0.002f) g99d_aim_var = g99d_user_aim;
#endif
            if (fabsf(*p_snd - g99c_user_snd) > 0.002f || fabsf(*p_mus - g99c_user_mus) > 0.002f) {
                *p_snd = g99c_user_snd;
                *p_mus = g99c_user_mus;
                if (f_update_vol) f_update_vol();
            }
        }
        g99c_was_open = open;
    }
#endif
    std::vector<int> steps;
    {
        std::lock_guard<std::mutex> lk(g99b_mx);
        if (!g99b_tab_q.empty()) steps.swap(g99b_tab_q);
    }
    if (!open || steps.empty()) return;
    void* tm = (uint8_t*)ow + 0xf38;
    for (int dir : steps) {
        int before = f_tm_selidx ? f_tm_selidx(tm) : -1;
        if (dir < 0 && f_tm_prev) f_tm_prev(tm, true, true);
        else if (dir > 0 && f_tm_next) f_tm_next(tm, true, true);
        int after = f_tm_selidx ? f_tm_selidx(tm) : -1;
        slog("G9.9b: Q/E tab step %s (OptionsWindow %p, idx %d -> %d)",
             dir < 0 ? "PREV (Q)" : "NEXT (E)", ow, before, after);
    }
}

static SYSV void* h_opt_gettab(void* self, const void* cat_str) {
    char nm[64] = "";
    str_text99(cat_str, nm, sizeof nm);
    const char* disp = nullptr;
    if (_stricmp(nm, "App") == 0) disp = "GAME";
    else if (_stricmp(nm, "Data") == 0) disp = "GRAPHICS";
    if (!disp) return o_gettab(self, cat_str);
    ShortStr99 ds = sso99(disp);
    void* btn = o_gettab(self, &ds);
    if (btn && valid_obj(btn)) {
        char bnm[64] = "";
        str_text99((uint8_t*)btn + 0x50, bnm, sizeof bnm);
        ShortStr99 orig = sso99(nm);
        memcpy((uint8_t*)btn + 0x50, &orig, sizeof orig);
        slog("G9.9b: getTab('%s') -> displayed '%s' (btn %p, name '%s' -> '%s')", nm, disp, btn, bnm, nm);
    }
    return btn;
}

bool g99b_handle_aof(void* self, const char* cat, bool flag, int tab_start, PFN_aof99 orig_aof, void* cat_str) {
    if (!cat || !cat[0]) return false;
    if (_stricmp(cat, "Data") == 0) {
        ShortStr99 app_s = sso99("App");
        g99b_cap_list = self;
        g99b_cap_labels.clear();
        orig_aof(self, &app_s, flag);
        g99b_cap_list = nullptr;
        const int n1 = l_count99(self);
        int removed = 0;
        for (int i = tab_start; i < n1; ++i) {
            const char* lb = (i < (int)g99b_cap_labels.size()) ? g99b_cap_labels[i].c_str() : "";
            slog("G9.9b GRAPHICS row[%d]: '%s'", i, lb);
        }
        for (int i = n1 - 1; i >= tab_start; --i) {
            std::string lb = (i < (int)g99b_cap_labels.size()) ? g99b_cap_labels[i] : "";
            if (!is_graphics_row(lb)) {
                void* it = l_at99(self, i);
                if (it && f_list_remove) { f_list_remove(self, it, true); ++removed; }
            }
        }
        slog("G9.9b GRAPHICS tab (Data): original=%d removed=%d final=%d (flag=%d)", n1 - tab_start, removed, l_count99(self), (int)flag);
#ifdef G104C
        if (f_addbtn99) {
            g104c_sync_from_platform(true);
            g104c_btns[0] = g104c_btns[1] = g104c_btns[2] = nullptr;
            const char* mode_txt = g104c_pend_bl ? "BORDERLESS" : "WINDOWED";
            G104cState st = platform_g104c_state();
            std::string size_txt;
            if (g104c_pend_bl) {
                char buf[48]; snprintf(buf, sizeof buf, "%dx%d*", st.mon_w, st.mon_h);
                size_txt = buf;
            } else if (!g104c_modes.empty()) {
                size_txt = g104c_mode_label(g104c_modes[g104c_pend_idx]);
            } else {
                size_txt = "1280x720";
            }
            struct RowDef { const char* lbl; const char* val; int slot; } rdefs[] = {
                {"DISPLAY MODE",  mode_txt,        0},
                {"WINDOW SIZE",   size_txt.c_str(), 1},
                {"APPLY DISPLAY", "CURRENT",       2}
            };
            void* rows[3] = {nullptr, nullptr, nullptr};
            for (int r = 0; r < 3; ++r) {
                const int b0 = l_count99(self);
                ShortStr99 l1 = sso99(rdefs[r].lbl), v1 = sso99(rdefs[r].val);
                g104c_cap_slot = rdefs[r].slot;
                f_addbtn99(self, &l1, &v1);
                g104c_cap_slot = -1;
                if (l_count99(self) == b0 + 1) rows[r] = l_at99(self, b0);
            }
            for (int r = 0; r < 3; ++r) {
                if (rows[r] && tab_start + r < l_count99(self)) l_move99(self, rows[r], tab_start + r);
            }
            g104c_refresh_buttons();
            slog("G10.4c GRAPHICS tab: added DISPLAY MODE (%s), WINDOW SIZE (%s), APPLY DISPLAY (modes=%zu, final=%d)",
                 mode_txt, size_txt.c_str(), g104c_modes.size(), l_count99(self));
        }
#endif
        return true;
    }
    if (_stricmp(cat, "App") == 0 || _stricmp(cat, "Other") == 0) {
        const bool is_app = (_stricmp(cat, "App") == 0);
        g99b_cap_list = self;
        g99b_cap_labels.clear();
        orig_aof(self, cat_str, flag);
        g99b_cap_list = nullptr;
        const int n1 = l_count99(self);
        int removed = 0;
        for (int i = tab_start; i < n1; ++i) {
            const char* lb = (i < (int)g99b_cap_labels.size()) ? g99b_cap_labels[i].c_str() : "";
            slog("G9.9b %s row[%d]: '%s'", is_app ? "GAME" : "OTHER", i, lb);
        }
        for (int i = n1 - 1; i >= tab_start; --i) {
            std::string lb = (i < (int)g99b_cap_labels.size()) ? g99b_cap_labels[i] : "";
            bool drop = is_app ? is_redundant_app_row(lb) : is_redundant_other_row(lb);
            if (drop) {
                void* it = l_at99(self, i);
                if (it && f_list_remove) {
                    f_list_remove(self, it, true);
                    ++removed;
                    slog("G9.9b %s: removed redundant row[%d] '%s'", is_app ? "GAME" : "OTHER", i, lb.c_str());
                }
            }
        }
        slog("G9.9b %s tab: original=%d removed=%d final=%d (flag=%d)",
             is_app ? "GAME" : "OTHER", n1 - tab_start, removed, l_count99(self), (int)flag);
#ifdef G99C
        if (is_app && f_addopt_f) {
            *(float*)(GB + 0x16f8654) = g99c_user_snd;
            *(float*)(GB + 0x16f8658) = g99c_user_mus;
            ShortStr99 empty = sso99("");
            ShortStr99 l_snd = sso99("SOUND VOLUME");
            ShortStr99 l_mus = sso99("MUSIC VOLUME");
            const int before_snd = l_count99(self);
            f_addopt_f(self, &l_snd, &empty, &empty, 0.f, 1.f, (float*)(GB + 0x16f8654), false);
            void* snd_row = (l_count99(self) == before_snd + 1) ? l_at99(self, before_snd) : nullptr;
            f_addopt_f(self, &l_mus, &empty, &empty, 0.f, 1.f, (float*)(GB + 0x16f8658), false);
            if (snd_row && tab_start + 1 < l_count99(self)) {
                l_move99(self, snd_row, tab_start + 1);
            }
            slog("G9.9c GAME tab: added SOUND VOLUME & MUSIC VOLUME sliders (final=%d, snd=%d%%, mus=%d%%)",
                 l_count99(self), (int)(*(float*)(GB + 0x16f8654) * 100.f + 0.5f), (int)(*(float*)(GB + 0x16f8658) * 100.f + 0.5f));
        }
#endif
        return true;
    }
    return false;
}
#endif

static void* make_sprite_at(void* parent, const char* tex, float x, float y, float w, float h, int idx) {
    ShortStr99 t = sso99(tex);
    void* s = f_new(0x648);
    f_spritector(s, &t, w, h);
    f_moveto(s, x, y, 0.f);
    if (idx >= 0) f_addchildat(parent, s, idx);
    else vfn99<void (SYSV*)(void*, void*)>(parent, 0x598)(parent, s);
    return s;
}

static SYSV void h_opt_init(void* self) {
    const bool tex_ok = g96d_ensure_textures();
    o_opt_init(self);
    if (!tex_ok || !self || !valid_obj(self)) return;
    float SW = 0, SH = 0; rd(GB + 0x16f83f4, &SW, 4); rd(GB + 0x16f83f8, &SH, 4);
    if (SW < 100.f || SH < 100.f) return;
    const float kx = SW / 569.f, ky = SH / 320.f;
#ifdef G104A
    const bool is_16_9 = fabsf((SW / SH) - (569.f / 320.f)) < 0.01f;
    const float uk = is_16_9 ? ky : (kx < ky ? kx : ky);
#endif
    auto Y = [&](float top, float h) { return SH - top - h; };

    // 1. Leather frame on window skin 1000 (9-slice 24)
    ShortStr99 ft = sso99("noble_pc_frame_t");
    f_skinws(self, 1000, &ft, SW, SH);
    void* fs = f_getel(self, 1000);
    if (fs && valid_obj(fs)) f_9s(fs, 24.f, 24.f, 24.f, 24.f);

    // 2. Find OptionsList's exact child index and insert tiled parchment IMMEDIATELY behind it (above dark gradients)
    void* ol = nullptr; rd(GB + 0x1832990, &ol, 8);
    int ol_idx = (ol && valid_obj(ol) && f_getchildidx) ? f_getchildidx(self, ol) : 2;
    if (ol_idx < 0) ol_idx = 2;
#ifdef G104A
    const float PW = is_16_9 ? (SW - 48.f * kx) : (521.f * uk);
    const float PH = is_16_9 ? (SH - 80.f * ky) : (240.f * uk);
    const float PX = is_16_9 ? (24.f * kx) : ((SW - PW) * 0.5f);
    const float PY = is_16_9 ? (38.f * ky) : (38.f * ky + ((SH - 80.f * ky) - PH) * 0.5f);
#else
    const float PX = 24.f * kx, PY = 38.f * ky, PW = SW - 48.f * kx, PH = SH - 80.f * ky;
#endif
    const int tx = (int)(PW / 128.f + 0.5f), ty = (int)(PH / 128.f + 0.5f);
    void* pa = make_sprite_at(self, "noble_pc_parch", PX, Y(PY, PH), PW, PH, ol_idx);
    if (pa && valid_obj(pa)) f_tile(pa, tx > 0 ? tx : 1, ty > 0 ? ty : 1);

    // 3. 4 brass corners (40x40) on top of the window frame corners
    make_sprite_at(self, "noble_pc_corner_tl", 0.f, Y(0.f, 40.f), 40.f, 40.f, -1);
    make_sprite_at(self, "noble_pc_corner_tr", SW - 40.f, Y(0.f, 40.f), 40.f, 40.f, -1);
    make_sprite_at(self, "noble_pc_corner_bl", 0.f, Y(SH - 40.f, 40.f), 40.f, 40.f, -1);
    make_sprite_at(self, "noble_pc_corner_br", SW - 40.f, Y(SH - 40.f, 40.f), 40.f, 40.f, -1);

    // 4. Clip OptionsList so rows never bleed into top tabs or bottom footer
    if (ol && valid_obj(ol) && f_clip) {
#ifdef G99G
        if (f_uisize99) {
#ifdef G104A
            const float pad = 4.f * uk;
#else
            const float pad = 4.f * ky;
#endif
            f_moveto(ol, PX, Y(PY + pad, PH - 2.f * pad), 0.f);
            f_uisize99(ol, PW, PH - 2.f * pad);
        }
#endif
        f_clip(ol, true);
    }

    // 5. Style CONTINUE button (element 1002): recolor labels to kInk FIRST, tint skin 1000 to kBrass, clear of bottom-right corner
    void* cont = f_getel(self, 1002);
    if (cont && valid_obj(cont)) {
        ShortStr99 kt = sso99("noble_pc_key");
        f_skinws(cont, 1000, &kt, 88.f, 22.f);
        f_colorrec(cont, kInk);
        void* cs = f_getel(cont, 1000);
        if (cs && valid_obj(cs)) { f_9s(cs, 8.f, 8.f, 8.f, 8.f); f_setcolor(cs, kBrass, 1.f); }
        f_moveto(cont, SW - 132.f, 6.f, 0.f);
    }
    slog("G9.9: OptionsWindow %p reskinned (%.0fx%.0f, parchment at idx %d %.0fx%.0f tiled %dx%d, 4 corners, clip=%d, continue=%p)",
         self, SW, SH, ol_idx, PW, PH, tx, ty, (int)(ol != nullptr), cont);
#ifdef G99B
    if (ol && valid_obj(ol) && o_ol_label && f_scale99) {
        ShortStr99 ht = sso99("Q / E: SWITCH TABS");
        void* hl = o_ol_label(ol, &ht);
        if (hl && valid_obj(hl)) {
            f_colorrec(hl, 0xC8BAA0);
            f_scale99(hl, 0.72f, 0.72f, 1.f);
            f_moveto(hl, 48.f, 11.f, 0.f);
            vfn99<void (SYSV*)(void*, void*)>(self, 0x598)(self, hl);
        }
    }
#endif
}

static SYSV void* h_ol_label(void* self, const void* txt) {
#ifdef G99B
    if (g99b_cap_list && self == g99b_cap_list) {
        int idx = l_count99(self) - 1;
        char lb[128] = "";
        str_text99(txt, lb, sizeof lb);
        if (idx >= 0 && idx < 128) {
            if ((int)g99b_cap_labels.size() <= idx) g99b_cap_labels.resize(idx + 1);
            if (g99b_cap_labels[idx].empty()) g99b_cap_labels[idx] = lb;
        }
    }
#endif
    void* r = o_ol_label(self, txt);
    if (r && valid_obj(r) && f_colorrec) f_colorrec(r, kInk);
    return r;
}

static void style_options_button(void* btn, bool is_toggle) {
    if (!btn || !valid_obj(btn) || !g96d_ensure_textures()) return;
    float bw = fx(btn, 0x2bc), bh = fx(btn, 0x2c0);
    if (bw < 30.f || bw > 300.f) bw = 90.f;
    if (bh < 12.f || bh > 60.f) bh = 22.f;
    ShortStr99 kt = sso99("noble_pc_key");
    f_skinws(btn, 1000, &kt, bw, bh);
    void* lb = nullptr;
    if (rd((uint8_t*)btn + 0x930, &lb, 8) && valid_obj(lb)) f_colorrec(lb, kInk);
    else if (is_toggle) f_colorrec(btn, kInk);
    void* s = f_getel(btn, 1000);
    if (s && valid_obj(s)) { f_9s(s, 8.f, 8.f, 8.f, 8.f); f_setcolor(s, 0xFFFFFF, 1.f); }
}

static SYSV void* h_ol_btn(void* self, const void* txt) {
    void* r = o_ol_btn(self, txt);
    style_options_button(r, false);
#ifdef G104C
    if (g104c_cap_slot >= 0 && g104c_cap_slot < 3) g104c_btns[g104c_cap_slot] = r;
#endif
    return r;
}

static SYSV void* h_ol_toggle(void* self, const void* a, const void* b) {
    void* r = o_ol_toggle(self, a, b);
    style_options_button(r, true);
    return r;
}

static SYSV void* h_ol_slider(void* self, const void* a, const void* b) {
    // Keep native dark-track + white-thumb slider untouched for crisp contrast on bright parchment
    return o_ol_slider(self, a, b);
}

void g99_install(uint8_t* base, uint64_t (*find)(const char*)) {
    GB = base;
    struct Need { const char* sym; uint64_t off; void** out; } need[] = {
        {"_Znwm", 0x14d9eb0, (void**)&f_new},
        {"_ZN11UIComponent22setElementSkinWithSizeEiRKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEff", 0xd6a6a0, (void**)&f_skinws},
        {"_ZN11UIComponent10getElementEi", 0xd6bd20, (void**)&f_getel},
        {"_ZN6Sprite19enable9SliceScalingEffff", 0xd1a270, (void**)&f_9s},
        {"_ZN13DisplayObject8setColorEif", 0xd36860, (void**)&f_setcolor},
        {"_ZN13DisplayObject17setColorRecursiveEi", 0xd37740, (void**)&f_colorrec},
        {"_ZN6Sprite11tileTextureEii", 0xd19a90, (void**)&f_tile},
        {"_ZN6SpriteC1ERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEff", 0xd18f50, (void**)&f_spritector},
        {"_ZN8Object3D6moveToEfff", 0xb08210, (void**)&f_moveto},
        {"_ZN13DisplayObject10addChildAtEPS_i", 0xd39900, (void**)&f_addchildat},
        {"_ZN13DisplayObject13getChildIndexEPS_", 0xd3a500, (void**)&f_getchildidx},
        {"_ZN4List15useClippingMaskEb", 0xd8e8a0, (void**)&f_clip}};
    for (auto& n : need) {
        uint64_t a = find(n.sym);
        if (!a || a - (uint64_t)base != n.off) {
            slog("G9.9: %s not at image+0x%llx (%p): not installed", n.sym, (unsigned long long)n.off, (void*)a);
            return;
        }
        *n.out = (void*)a;
    }
    int ok = 0;
    ok += swap_at(0x16b1090, 0x1256970, (void*)h_opt_init, (void**)&o_opt_init, "OptionsWindow::initAssets");
    ok += swap_at(0x162c638, 0x10efd30, (void*)h_ol_label, (void**)&o_ol_label, "OptionsList::getLabel");
    ok += swap_at(0x162c640, 0x105b4d0, (void*)h_ol_btn, (void**)&o_ol_btn, "OptionsList::getButton");
    ok += swap_at(0x162c648, 0x105b7f0, (void*)h_ol_toggle, (void**)&o_ol_toggle, "OptionsList::getToggleButton");
    ok += swap_at(0x162c650, 0x105bbd0, (void*)h_ol_slider, (void**)&o_ol_slider, "OptionsList::getSlider");
    slog("G9.9 installed %d of 5 hooks: OptionsWindow Kroma Studio reskin (4 provisional textures)", ok);
#ifdef G99B
    struct Need99b { const char* sym; uint64_t off; void** out; } need99b[] = {
        {"_ZN13ToggleManager14selectPreviousEbb", 0xe23920, (void**)&f_tm_prev},
        {"_ZN13ToggleManager10selectNextEbb", 0xe237e0, (void**)&f_tm_next},
        {"_ZN13ToggleManager16getSelectedIndexEv", 0xe238c0, (void**)&f_tm_selidx},
        {"_ZN11OptionsList18addGraphicsOptionsEv", 0x1059fb0, (void**)&f_ol_addgfx},
        {"_ZN15GameOptionsList5clearEv", 0x10e1220, (void**)&f_gol_clear},
        {"_ZN4List10removeItemEP13DisplayObjectb", 0xd8df50, (void**)&f_list_remove},
        {"_ZN8Object3D8setScaleEfff", 0xb08bd0, (void**)&f_scale99}};
    int syms_ok = 0;
    for (auto& n : need99b) {
        uint64_t a = find(n.sym);
        if (!a || a - (uint64_t)base != n.off) {
            slog("G9.9b: %s not at image+0x%llx (%p)", n.sym, (unsigned long long)n.off, (void*)a);
        } else {
            *n.out = (void*)a;
            ++syms_ok;
        }
    }
    int okb = swap_at(0x16b10b8, 0x1257900, (void*)h_opt_gettab, (void**)&o_gettab, "OptionsWindow::getTab");
    slog("G9.9b ready: %d/7 symbols, %d/1 hook (GAME/CONTROLS/GRAPHICS/OTHER tabs, Q/E switching, redundant rows removed)", syms_ok, okb);
#ifdef G99C
    {
        uint64_t a_opt = find("_ZN15GameOptionsList9addOptionERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEES8_S8_ffPfb");
        uint64_t a_vol = find("_ZN12SoundManager18updateGlobalVolumeEv");
        if (a_opt && a_opt - (uint64_t)base == 0x10e3ba0) f_addopt_f = (PFN_addopt_f)a_opt;
        if (a_vol && a_vol - (uint64_t)base == 0xc3dee0) f_update_vol = (PFN_void0)a_vol;
        g99c_load_audio_ini();
        slog("G9.9c ready: addOption(float*)=%p updateGlobalVolume=%p (SOUND VOLUME & MUSIC VOLUME sliders)",
             (void*)f_addopt_f, (void*)f_update_vol);
#ifdef G99D
        g99d_load_controls_ini();
        slog("G9.9d ready: AIM SENSITIVITY slider (0.10..1.00 ADS multiplier, startup.ini [controls])");
#endif
#ifdef G99G
        {
            uint64_t a_sz = find("_ZN11UIComponent7setSizeEff");
            if (a_sz && a_sz - (uint64_t)base == 0xd6bdc0) f_uisize99 = (PFN_uisize99)a_sz;
            slog("G9.9g ready: UIComponent::setSize=%p (OptionsList clipped cleanly inside parchment)", (void*)f_uisize99);
        }
#endif
#ifdef G104C
        {
            struct Need104c { const char* sym; uint64_t off; void** out; } n104c[] = {
                {"_ZN15GameOptionsList15addButtonOptionERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEES8_", 0x10e5800, (void**)&f_addbtn99},
                {"_ZN11LabelButton8setLabelERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE", 0xe29c90, (void**)&f_setlabel99},
                {"_ZN9TextField7setTextERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE", 0xd28370, (void**)&f_settext99},
                {"_ZN6WindowC1Ev", 0xd7ca60, (void**)&f_winctor99},
                {"_ZN6Window5closeEb", 0xd7dee0, (void**)&f_winclose99},
                {"_ZN7Layer2D9addWindowEP6Window", 0xe51200, (void**)&f_addwin99},
                {"_ZN4FillC1Effifff", 0xd1d910, (void**)&f_fillctor99},
                {"_ZN9TextField12getTextWidthEb", 0xd276a0, (void**)&f_textwidth99},
                {"_ZN11LabelButton8getLabelEv", 0xe2a300, (void**)&f_btnlabel99}
            };
            int okc = 0;
            for (auto& n : n104c) {
                uint64_t a = find(n.sym);
                if (a) { *n.out = (void*)a; ++okc; }
                else slog("G10.4c: missing symbol %s", n.sym);
            }
            slog("G10.4c ready: %d/9 symbols (GRAPHICS tab DISPLAY MODE / WINDOW SIZE / APPLY + 10s Keep/Revert modal)", okc);
        }
#endif
    }
#endif
#endif
}
