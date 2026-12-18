// G15.6a (build/g156a.exe, -DG156A on top of -DG15_TRAILER): scene picker opened by the SKIRMISH button. Included by g96d.cpp: it
// uses the PC CONTROLS window parts (textures, buttons, labels). Trailer build only; memory only, except trailer_battle.ini on START.
//  - MapSelectScreen::onSkirmish (vtable slot image+0x15c44f8) opens the window instead of drawing the battle.
//  - START writes the file (g152_trailer.cpp) and, some frames after the window closed, calls the original onSkirmish.
//  - BACK closes; nothing is written and nothing is drawn.
//  - RANDOM is written as RANDOM; g152_trailer.cpp draws the value when onSkirmish runs.
bool g156_read(int sel[4], std::string* warn);                  // sel: index in kPick[].opts
bool g156_write(const int sel[4], std::string* err);
#ifdef G158
void g158_status(int map_sel, std::string* info, std::string* warn);   // G15.8a: troops of the file, checked against the map chosen here
static void* g_ptroop = nullptr; static float g_ptroopy = 0; static std::string g_ptwarn;
#endif
#ifdef G158B   // pages in one window: an object of another page waits outside the screen
struct PgObj { void* o; float x, y; int page; bool on; };
static std::vector<PgObj> g_pg; static int g_page = 0, g_pgb = -1;   // page shown; page of the objects being placed (-1: every page)
static void pg_put(const PgObj& p) { f_moveto(p.o, p.on && (p.page < 0 || p.page == g_page) ? p.x : p.x - 20000.f, p.y, 0.f); }
static void pmove(void* o, float x, float y, float) {
    if (!valid_obj(o)) return;
    for (PgObj& p : g_pg) if (p.o == o) { p.x = x; p.y = y; pg_put(p); return; }
    g_pg.push_back({o, x, y, g_pgb, true}); pg_put(g_pg.back());
}
static void pshow(void* o, bool on) { for (PgObj& p : g_pg) if (p.o == o && p.on != on) { p.on = on; pg_put(p); } }
static void pg_go(int page) { g_page = page; for (PgObj& p : g_pg) pg_put(p); }
static void pick_start_write(); static void pick_focus(int g, int i); static void pick_arrow(int vk);
#define PAGED(e, x, y) pmove(e, x, y, 0.f)
#else
#define pmove f_moveto
#define PAGED(e, x, y) e
#endif
typedef void (SYSV* PFN_sk)(void*, void*);
static PFN_sk o_onskirmish;
struct PickOpt { const char* label; const char* sum; };
struct PickGroup { const char* title; int n, cols; float x, y, w, h, gx, gy; const PickOpt* opts; };   // 569x320 design units, y from the top
static const PickOpt kPMap[] = {{"PLAINS", nullptr}, {"CEMETERY", nullptr}, {"OPEN FIELD", nullptr}, {"FOREST", nullptr}, {"HARBOR", nullptr}, {"BEACH", nullptr},
    {"TOWN", nullptr}, {"BEACH TOWN", nullptr}, {"CITY", nullptr}, {"BRIDGE", nullptr}, {"FARM", nullptr}, {"SWAMP", nullptr}, {"RANDOM", "RANDOM MAP"}};
static const PickOpt kPTime[] = {{"MORNING", nullptr}, {"DAY", nullptr}, {"SUNSET", nullptr}, {"NIGHT", nullptr}, {"RANDOM", "RANDOM TIME"}};
static const PickOpt kPRain[] = {{"NO", "NO RAIN"}, {"YES", "RAIN"}, {"RANDOM", "RANDOM RAIN"}};
static const PickOpt kPGround[] = {{"NORMAL", "NORMAL GROUND"}, {"SNOW", "SNOW"}, {"DESERT", "DESERT"}, {"RANDOM", "RANDOM GROUND"}};
static const PickGroup kPick[4] = {
    {"MAP", 13, 3, 34, 56, 90, 28, 6, 6, kPMap},          // 4 rows of 3 and RANDOM below, as wide as the grid
    {"TIME OF DAY", 5, 3, 336, 56, 64, 20, 5, 4, kPTime},
    {"RAIN", 3, 3, 336, 124, 64, 20, 5, 4, kPRain},
    {"GROUND", 4, 3, 336, 168, 64, 20, 5, 4, kPGround}};
static void* g_pwin = nullptr; static void* g_pbtn[4][13]; static void* g_psum = nullptr; static void* g_pwarn = nullptr;
#ifdef G175
static bool g_pmach = false; static void* g_pmachb = nullptr;   // G17.5: MACHINIMA (no AI) on or off, written at START
#endif
static int g_psel[4], g_pfg = 0, g_pfi = 0; static bool g_pfocus = false, g_pstarted = false;
static float g_puk = 1.f, g_pcx = 0, g_psumy = 0, g_pwarny = 0;
static void* g_pscreen = nullptr; static int g_pwait = 0; static bool g_prun = false;
static std::atomic<bool> g156_flag{false};
static std::vector<int> g156_q;    // keys and clicks, window thread -> game thread (g_ev_mx); clicks are 1000 + group * 100 + item
bool g156_open() { return g156_flag.load(std::memory_order_relaxed); }
void g156_key(int vk) { std::lock_guard<std::mutex> lk(g_ev_mx); g156_q.push_back(vk); }
static void g156_gone(void* s) { if (s && s == g_pwin) { slog("G15.6a picker: window %p destroyed by the game", s); g_pwin = nullptr; g_psum = g_pwarn = nullptr;
#ifdef G158
    g_ptroop = nullptr;
#endif
#ifdef G158B
    g_pg.clear(); g_page = 0;
#endif
    memset(g_pbtn, 0, sizeof g_pbtn); g156_flag.store(false); } }

static void pick_rect(int g, int i, float* x, float* y, float* w, float* h) {
    const PickGroup& p = kPick[g]; const int c = i % p.cols, r = i / p.cols;
    *x = p.x + c * (p.w + p.gx); *y = p.y + r * (p.h + p.gy); *w = p.w; *h = p.h;
    if (g == 0 && i == 12) *w = p.cols * p.w + (p.cols - 1) * p.gx;
}
static void pick_text(void* lb, const std::string& s, float y, float sc, int color) {
    if (!valid_obj(lb)) return;
    NdkStr n = make_ndk_str(s); f_settext(lb, &n); recolor(lb, color); f_scale(lb, sc, sc, 1.f);
    pmove(lb, g_pcx - (s.empty() ? 0.f : f_textwidth(lb, false) * sc * 0.5f), y, 0.f);
}
static void pick_cell(int g, int i) {
#ifdef G158B
    if (g > 3) return;   // the TROOPS button draws itself
#endif
    void* b = g_pbtn[g][i]; if (!valid_obj(b)) return;
    float x, y, w, h; pick_rect(g, i, &x, &y, &w, &h);
    const bool on = g_psel[g] == i, fo = g_pfocus && g_pfg == g && g_pfi == i;
    std::string t = kPick[g].opts[i].label; if (fo) t = "> " + t + " <";
    NdkStr n = make_ndk_str(t); f_setlabel(b, &n);
    key_look(b, w * g_puk, h * g_puk, on ? 0x8A6A2E : fo ? 0xFFE6A8 : 0xFFFFFF, on ? 0xFFF6DC : kInk, (g == 0 ? 0.80f : 0.72f) * g_puk);
}
static void pick_summary() {
    std::string s;
    for (int g = 0; g < 4; ++g) {
        if (g == 2 && g_psel[2] == 1 && g_psel[3] == 1) { s += ", SNOWFALL ON SNOW"; break; }   // rain sky on snow falls as snow
        const PickOpt& o = kPick[g].opts[g_psel[g]]; if (g) s += ", "; s += o.sum ? o.sum : o.label;
    }
    pick_text(g_psum, s, g_psumy, 0.90f * g_puk, kInk);
}
#ifdef G158B
#include "g158b_page.inc"
#elif defined(G158)
static bool pick_troops() {   // true when the error text changed (it was not on the screen yet)
    std::string info, warn; g158_status(g_psel[0], &info, &warn);
    auto fit = [&](void* lb, const std::string& s, float y, float sc, int color) {
        if (!valid_obj(lb)) return;
        pick_text(lb, s, y, sc, color); const float tw = f_textwidth(lb, false) * sc, mx = 505.f * g_puk;
        if (!s.empty() && tw > mx) pick_text(lb, s, y, sc * mx / tw, color);
    };
    fit(g_ptroop, info, g_ptroopy, 0.78f * g_puk, kInk2);
    const bool changed = warn != g_ptwarn; if (changed) fit(g_pwarn, warn, g_pwarny, 0.80f * g_puk, kConflictInk);
    if (changed) slog("G15.8a picker: %s | notice '%s'", info.c_str(), warn.c_str());
    g_ptwarn = warn; return changed && !warn.empty();
}
#endif
static void pick_choose(int g, int i, const char* how) {
    const int old = g_psel[g]; g_psel[g] = i; pick_cell(g, old); pick_cell(g, i); pick_summary();
    slog("G15.6a picker: %s = %s (%s)", kPick[g].title, kPick[g].opts[i].label, how);
#ifdef G158
    if (g == 0) pick_troops();
#endif
}
static void pick_focus(int g, int i) {
    const int og = g_pfg, oi = g_pfi; g_pfg = g; g_pfi = i; g_pfocus = true; pick_cell(og, oi); pick_cell(g, i);
    slog("G15.6a picker: focus %s / %s", kPick[g].title, kPick[g].opts[i].label);
}
static void pick_arrow(int vk) {
    if (!g_pfocus) { pick_focus(0, g_psel[0]); return; }   // the first arrow only shows where the focus is
    const float dx = vk == VK_LEFT ? -1.f : vk == VK_RIGHT ? 1.f : 0.f, dy = vk == VK_UP ? -1.f : vk == VK_DOWN ? 1.f : 0.f;
    float x, y, w, h; pick_rect(g_pfg, g_pfi, &x, &y, &w, &h);
    const float x1 = x + w, y1 = y + h, cx = x + w * 0.5f, cy = y + h * 0.5f;
    int bg = -1, bi = -1; float best = 1e9f;
    for (int g = 0; g < 4; ++g) for (int i = 0; i < kPick[g].n; ++i) {
        if (g == g_pfg && i == g_pfi) continue;
        float a, b, c, d; pick_rect(g, i, &a, &b, &c, &d);
        const float gap = dx > 0 ? a - x1 : dx < 0 ? x - (a + c) : dy > 0 ? b - y1 : y - (b + d);   // distance along the arrow
        if (gap < -0.5f) continue;
        if (dy != 0 && (g == 0) != (g_pfg == 0)) continue;                                          // up/down never jump between the two sides
        float side = dx != 0 ? fabsf(b + d * 0.5f - cy) : fabsf(a + c * 0.5f - cx);
        if (dy != 0 && a < cx && a + c > cx) side = 0;
        const float cost = gap + side * 3.f;
        if (cost < best) { best = cost; bg = g; bi = i; }
    }
    if (bg >= 0) pick_focus(bg, bi);
}
static void pick_close(const char* why) {
    slog("G15.6a picker: closing (%s)", why);
    if (valid_obj(g_pwin) && f_winclose) f_winclose(g_pwin, true);
}
#ifdef G158B
static void pick_start_write() {
#else
static void pick_start() {
#endif
    if (g_pstarted) return;
    std::string err;
#if defined(G158) && !defined(G158B)
    if (pick_troops()) { slog("G15.8a picker: START held once: the file changed and its error was not on the screen yet"); return; }
#endif
#ifdef G158B
    if (!g156_write(g_psel, &err)) { g_tmsg = err; if (g_page) t_refresh(); else { g_tfile = err; pick_troops(); } slog("G15.8b START refused: %s", err.c_str()); return; }
#else
    if (!g156_write(g_psel, &err)) { pick_text(g_pwarn, err, g_pwarny, 0.80f * g_puk, kConflictInk); slog("G15.6a picker: START refused: %s", err.c_str()); return; }
#endif
#ifdef G175
    { extern bool g175_machinima_write(bool); if (!g175_machinima_write(g_pmach)) slog("G17.5 picker: machinima key NOT written"); else slog("G17.5 picker: machinima = %s written", g_pmach ? "sim" : "nao"); }
#endif
    g_pstarted = true; g_prun = true; g_pwait = 0; pick_close("START");
}
static bool pick_open() {
    if (!f_winclose || !f_setlabel || !f_settext || !f_sprite0) return false;
    void* layer = nullptr; rd(GB + 0x18290a8, &layer, 8); if (!valid_obj(layer)) return false;
    float SW = 0, SH = 0; rd(GB + 0x16f83f4, &SW, 4); rd(GB + 0x16f83f8, &SH, 4); if (SW < 100 || SH < 100) return false;
    if (g_pwin) {   // the previous window is closed: the game removes and deletes it, as the PC CONTROLS panel does
        void* w = g_pwin; void* wl = nullptr; rd((uint8_t*)w + 0x678, &wl, 8); retire(w); g_pwin = nullptr;
        if (wl) vfn<void (SYSV*)(void*, void*)>(wl, 0x9b8)(wl, w);
    }
    std::string warn; g156_read(g_psel, &warn);
#ifdef G158B
    g_pg.clear(); g_pg.reserve(400); g_page = 0; g_pgb = -1; g_tfile = warn; const ULONGLONG t0 = GetTickCount64();
    for (int s = 0; s < 2; ++s) { g158b_side(s, g_psel[0], &g_tl[s], &g_tnote[s]); g_trnd[s] = g_tl[s].empty(); if (!g_tnote[s].empty()) g_tnote[s] += ". RANDOM USED"; t_log(s, "read from the file"); }
#endif
    g_tex_ok = register_textures();
    const float kx = SW / 569.f, ky = SH / 320.f, uk = kx < ky ? kx : ky, FX = (SW - 569.f * uk) * 0.5f, FY = (SH - 320.f * uk) * 0.5f;
    auto X = [&](float x) { return FX + x * uk; };
    auto Y = [&](float top, float h) { return SH - FY - top * uk - h; };   // h already in screen units
    uint8_t* w = (uint8_t*)f_new(0xf00); f_winctor(w); *(int*)(w + 0xea4) = 1;
    bool frame_ok = false;
    if (g_tex_ok) {
        ShortStr ft = sso("noble_pc_frame_t"); f_skinws(w, 1000, &ft, SW, SH);
        if (void* fs = f_getel(w, 1000)) { f_9s(fs, 24.f, 24.f, 24.f, 24.f); frame_ok = true; }
    }
    if (!frame_ok) vfn<void (SYSV*)(void*, int, int, float, float, float)>(w, 0x988)(w, 1000, 0x101010, 0.97f, SW, SH);
    const float PW = 525 * uk, PH = 228 * uk;
    if (g_tex_ok) {
        const int tx = (int)(PW / 128.f + 0.5f), ty = (int)(PH / 128.f + 0.5f);
        void* pa = sprite(w, "noble_pc_parch", X(22), Y(32, PH), PW, PH); f_tile(pa, tx > 0 ? tx : 1, ty > 0 ? ty : 1);
        sprite(w, "noble_pc_corner_tl", 0.f, SH - 40.f, 40.f, 40.f); sprite(w, "noble_pc_corner_tr", SW - 40.f, SH - 40.f, 40.f, 40.f);
        sprite(w, "noble_pc_corner_bl", 0.f, 0.f, 40.f, 40.f);       sprite(w, "noble_pc_corner_br", SW - 40.f, 0.f, 40.f, 40.f);
    } else fill_rect(w, X(22), Y(32, PH), PW, PH, kParch, 1.f);
    void* L = f_new(0x1160); f_golctor(L, 10.f, 10.f, 0); f_moveto(L, -100.f, -100.f, 0.f);   // only the factory of labels and buttons; stays empty
    vfn<void (SYSV*)(void*, void*)>(w, 0x598)(w, L);
    auto add = [&](void* o) { vfn<void (SYSV*)(void*, void*)>(w, 0x598)(w, o); };
    auto text = [&](const char* s, float x, float top, float sc, int color, int align) {
        void* o = make_label(L, s); if (!o) return (void*)nullptr;
        sc *= uk; recolor(o, color); f_scale(o, sc, sc, 1.f); const float tw = f_textwidth(o, false) * sc;
        pmove(o, X(x) - (align ? tw * 0.5f : 0.f), Y(top, fx(o, 0x2c0) * sc), 0.f); add(o); return o;
    };
    g_pwin = w; g_puk = uk; g_pcx = X(284.5f); g_pfocus = false; g_pfg = 0; g_pfi = g_psel[0]; g_pstarted = false; memset(g_pbtn, 0, sizeof g_pbtn);
#ifdef G158B
    g_pFX = FX; g_pFY = FY; g_pSH = SH; g_pgb = P_SCENE;
#endif
    text("SKIRMISH SCENE", 284.5f, 7, 1.35f, kParch, 1);
    for (int g = 0; g < 4; ++g) {
        const PickGroup& p = kPick[g];
        text(p.title, p.x, p.y - 18, 0.86f, kInk2, 0);
        PAGED(fill_rect(w, X(p.x), Y(p.y - 3, 0.8f), (p.cols * p.w + (p.cols - 1) * p.gx) * uk, 0.8f, kInkRule, 1.f), X(p.x), Y(p.y - 3, 0.8f));
        for (int i = 0; i < p.n; ++i) {
            void* b = make_button(L, p.opts[i].label); if (!b) continue;
            char nm[24]; snprintf(nm, sizeof nm, "scene:%d:%d", g, i); set_name(b, nm);
            float x, y, bw, bh; pick_rect(g, i, &x, &y, &bw, &bh);
            g_pbtn[g][i] = b; pick_cell(g, i); pmove(b, X(x), Y(y, bh * uk), 0.f); add(b);
        }
    }
    g_psum = make_label(L, ""); g_pwarn = make_label(L, "");
    g_psumy = Y(228, 11 * uk); g_pwarny = Y(243, 11 * uk);
#ifdef G158
    g_psumy = Y(223, 11 * uk); g_ptroopy = Y(235.5f, 10 * uk); g_pwarny = Y(246.5f, 11 * uk); g_ptwarn.clear();
    g_ptroop = make_label(L, ""); if (g_ptroop) add(g_ptroop);
#endif
    if (g_psum) add(g_psum);
    if (g_pwarn) add(g_pwarn);
#ifdef G175
    { extern bool g175_machinima_file(); g_pmach = g175_machinima_file(); g_pmachb = make_button(L, g_pmach ? "MACHINIMA (M): SIM" : "MACHINIMA (M): NAO"); if (g_pmachb) { set_name(g_pmachb, "scene:mach"); key_look(g_pmachb, 120 * uk, 20 * uk, g_pmach ? kBrass : 0xFFFFFF, kInk, 0.80f * uk); pmove(g_pmachb, X(406), Y(193, 20 * uk), 0.f); /* right of GROUND RANDOM: the first place, X(224) Y(286), was under TROOPS */ add(g_pmachb); } }
#endif
    pick_summary(); pick_text(g_pwarn, warn, g_pwarny, 0.80f * uk, kConflictInk);
#ifdef G158
    pick_troops();
#endif
    const char* help[4] = {"ARROWS, TAB: MOVE", "SPACE: CHOOSE", "ENTER: START", "ESC: BACK"};
    for (int i = 0; i < 4; ++i) text(help[i], 88.f + 131.f * i, 265, 0.78f, 0xC8BAA0, 1);
#ifdef G158B
    g_pgb = -1;
#endif
    struct { const char* t; const char* n; float x; } foot[2] = {{"BACK", "scene:back", 46}, {"START", "scene:start", 447}};
    for (auto& f : foot) if (void* b = make_button(L, f.t)) { set_name(b, f.n); key_look(b, 76 * uk, 20 * uk, kBrass, kInk, 0.86f * uk); pmove(b, X(f.x), Y(286, 20 * uk), 0.f); add(b);
#ifdef G158B
        (f.x < 100 ? g_pback : g_pstartb) = b;
#endif
    }
#ifdef G158B
    t_build(w, L); slog("G15.8b pages built: %d objects, %d troop buttons, %llu ms", (int)g_pg.size(), (int)g_ti.size(), (unsigned long long)(GetTickCount64() - t0));
    if (g_pg.size() > 390) slog("G15.8b WARNING: object table close to its reserve");
#endif
    f_addwin(layer, w);
    vfn<void (SYSV*)(void*, bool, int)>(w, 0x9f8)(w, true, -1);
    g156_flag.store(true);
    { std::lock_guard<std::mutex> lk(g_ev_mx); g156_q.clear(); }
    slog("G15.6a picker: opened (window %p, screen %.0fx%.0f, scale %.3f, offset %.0f,%.0f, textures %d) map=%s time=%s rain=%s ground=%s; notice '%s'", w, SW, SH, uk, FX, FY,
         (int)g_tex_ok, kPMap[g_psel[0]].label, kPTime[g_psel[1]].label, kPRain[g_psel[2]].label, kPGround[g_psel[3]].label, warn.c_str());
    return true;
}
static void g156_release(const char* nm) {   // LabelButton::onRelease, game thread; handled in the next frame, never inside the button's own event
    int g = -1, i = -1;
    std::lock_guard<std::mutex> lk(g_ev_mx);
    if (!strcmp(nm, "scene:start")) g156_q.push_back(VK_RETURN);
    else if (!strcmp(nm, "scene:back")) g156_q.push_back(VK_ESCAPE);
#ifdef G175
    else if (!strcmp(nm, "scene:mach")) g156_q.push_back(4000);
#endif
#ifdef G158B
    else if (!strcmp(nm, "scene:troops")) g156_q.push_back(3000);
    else if (sscanf(nm, "scene:t:%d", &i) == 1 && i >= 0) g156_q.push_back(5000 + i);
#endif
    else if (sscanf(nm, "scene:%d:%d", &g, &i) == 2 && g >= 0 && g < 4 && i >= 0 && i < kPick[g].n) g156_q.push_back(1000 + g * 100 + i);
}
static void g156_frame() {
    const bool open = valid_obj(g_pwin) && vfn<bool (SYSV*)(void*)>(g_pwin, 0xa88)(g_pwin);
    g156_flag.store(open);
    std::vector<int> q; { std::lock_guard<std::mutex> lk(g_ev_mx); q.swap(g156_q); }
    if (open && !g_pstarted) for (int k : q) {
#ifdef G175
        if (k == 4000) { g_pmach = !g_pmach; if (valid_obj(g_pmachb)) { NdkStr n = make_ndk_str(g_pmach ? "MACHINIMA (M): SIM" : "MACHINIMA (M): NAO"); f_setlabel(g_pmachb, &n); key_look(g_pmachb, 120 * g_puk, 20 * g_puk, g_pmach ? kBrass : 0xFFFFFF, kInk, 0.80f * g_puk); } slog("G17.5 picker: MACHINIMA %s", g_pmach ? "on" : "off"); continue; }
#endif
#ifdef G158B
        if (t_key(k)) { if (g_pstarted) break; continue; }
#endif
        if (k >= 1000) pick_choose((k - 1000) / 100, (k - 1000) % 100, "mouse");
#ifndef G158B
        else if (k == VK_RETURN) pick_start();
#endif
        else if (k == VK_ESCAPE) { pick_close("BACK"); break; }
        else if (k == VK_SPACE) { if (g_pfocus) pick_choose(g_pfg, g_pfi, "keyboard"); else pick_focus(0, g_psel[0]); }
        else if (k == VK_TAB || k == -VK_TAB) { const int g = g_pfocus ? (g_pfg + (k > 0 ? 1 : 3)) % 4 : 0; pick_focus(g, g_psel[g]); }
        else pick_arrow(k);
        if (g_pstarted) break;
    }
    if (g_prun && !open && ++g_pwait >= 3) {   // the window is closed: the original SKIRMISH, if its screen is still the current one
        g_prun = false; void* now = nullptr; rd(GB + 0x183c910, &now, 8);
        if (now && now == g_pscreen && valid_obj(now)) { slog("G15.6a picker: calling the original onSkirmish"); o_onskirmish(now, nullptr); }
        else slog("G15.6a picker: the map screen changed (%p -> %p): SKIRMISH not started", g_pscreen, now);
    }
}
static SYSV void h_onskirmish(void* self, void* ev) {
    if (g156_open() || g_prun) { slog("G15.6a picker: SKIRMISH ignored (picker already in use)"); return; }
    g_pscreen = self;
    if (!pick_open()) { slog("G15.6a WARNING: the picker could not be built -> original SKIRMISH"); o_onskirmish(self, ev); }
}
static void g156_install(uint64_t (*find)(const char*)) {
    const uint64_t a = find("_ZN15MapSelectScreen10onSkirmishEP5Event");
    const bool ok = a && a - (uint64_t)GB == 0xf793d0 && swap_at(0x15c44f8, 0xf793d0, (void*)h_onskirmish, (void**)&o_onskirmish, "MapSelectScreen::onSkirmish");
    slog("G15.6a picker: %s", ok ? "SKIRMISH opens the scene picker" : "NOT installed; SKIRMISH works as before");
}
