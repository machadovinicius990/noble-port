// G9.5 phase 1 probe (built only into build/g95probe.exe, -DG95; test build, not for acceptance). Memory only.
// The mouse wheel is turned into the game's own wheel input event (type 0x1b, subtype 6), which ScrollPane::onInput
// (0xd78d90) and List::onInput already handle. Those handlers take the cursor position from Mouse::obj (+8/+0xc), the
// game's base mouse whose position is never written on Android (Mouse::addMouseEvent has no caller); so, only when a
// wheel turn is delivered, the position is written there first. The other readers of that position are the wheel
// handlers themselves and FocusManager::onInput on subtype 5 (controller focus), which the loader never produces.
// Event layout (C, Mouse::addMouseEvent 0xac5c60): +0 u16 type 0x1b, +2 u16 pointer id, +4 u16 subtype, +6 u16 = 1,
// +8/+0xc position, +0x10/+0x14 delta, +0x38/+0x40 Timing::getTime; one slot = 0x48 bytes from
// OriginApplication::osAddPendingInputEvent (0xe9eb30). The game decides the list itself: each ScrollPane/List tests the
// Mouse::obj position against its own bounds (vtable slot 0x690) and only that one scrolls.
// Position units: the same conversion as the Android touch path (addInputEvent 0xcd51a0): raw pixel * androidDriver+0x3a0
// - screenViewPort.xy, / screenViewPort.wh, * unrotatedScreenWidth/Height (rotation 0 only; other rotations are logged).
// The wheel is delivered on the game thread (eglSwapBuffers), never from the window thread.
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
struct TimePair { uint64_t a, b; };
typedef void* (SYSV* PFN_addpending)();
typedef TimePair (SYSV* PFN_gettime)();
static PFN_addpending f_addpending; static PFN_gettime f_gettime;
static void** p_mouse_obj; static int32_t* p_viewport; static float* p_unrot_w; static float* p_unrot_h; static float* p_rotation; static void** p_driver;
static std::atomic<int> g_acc{0};            // accumulated WHEEL_DELTA units (120 = one notch), window thread -> game thread
static std::atomic<int> g_cx{0}, g_cy{0};    // last wheel cursor, game-surface pixels * 16
static std::atomic<long long> g_ignored{0}, g_sent{0};
static float g_step = 24.0f;                 // event delta per notch (ScrollPane multiplies by 2.5)
static float g_sign = 1.0f;
#ifdef G95B
// G9.5 phase 2 (build/g95.exe): run/startup.ini [scroll] wheel = on/off, step = number (defaults on and 2; the loader
// never creates the file). wheel = off: no wheel or menu-key scrolling at all (today's behaviour).
#include <cstdio>
#include <string>
const std::string& g91_startup_ini_path();
static bool g_on = true;
bool g95_wheel_enabled() { return g_on; }
static void read_scroll_keys() {
    g_step = 2.0f;
    FILE* f = fopen(g91_startup_ini_path().c_str(), "rb"); if (!f) { slog("G9.5 scroll: %s absent -> wheel = on, step = 2 (defaults)", g91_startup_ini_path().c_str()); return; }
    bool sec = false; char line[256];
    while (fgets(line, sizeof line, f)) {
        std::string s(line); while (!s.empty() && strchr("\r\n \t", s.back())) s.pop_back();
        size_t b = s.find_first_not_of(" \t"); if (b == std::string::npos) continue; s = s.substr(b);
        if (s[0] == '#' || s[0] == ';') continue; if (s[0] == '[') { sec = (s == "[scroll]"); continue; } if (!sec) continue;
        size_t eq = s.find('='); if (eq == std::string::npos) continue;
        std::string k = s.substr(0, eq), v = s.substr(eq + 1);
        while (!k.empty() && strchr(" \t", k.back())) k.pop_back(); size_t vb = v.find_first_not_of(" \t"); v = vb == std::string::npos ? "" : v.substr(vb);
        if (k == "wheel") g_on = !(v == "off" || v == "0");
        else if (k == "step") { float x = (float)atof(v.c_str()); if (x > 0 && x <= 20) g_step = x; else slog("G9.5 scroll: step '%s' out of range (0-20], default 2 kept", v.c_str()); }
    }
    fclose(f);
    slog("G9.5 scroll: %s -> wheel = %s, step = %.2f", g91_startup_ini_path().c_str(), g_on ? "on" : "off", g_step);
}
#endif
void g95_install(uint8_t* base, uint64_t (*find)(const char*)) {
    (void)base;
    f_addpending = (PFN_addpending)find("_ZN17OriginApplication22osAddPendingInputEventEv");
    f_gettime = (PFN_gettime)find("_ZN6Timing7getTimeEv");
    p_mouse_obj = (void**)find("_ZN5Mouse3objE");
    p_viewport = (int32_t*)find("_ZN8Graphics14screenViewPortE");
    p_unrot_w = (float*)find("_ZN6Global20unrotatedScreenWidthE");
    p_unrot_h = (float*)find("_ZN6Global21unrotatedScreenHeightE");
    p_rotation = (float*)find("_ZN17OriginApplication14screenRotationE");
    p_driver = (void**)find("_ZN2fm13androidDriverE");
#ifdef G95B
    read_scroll_keys();
#else
    if (const char* v = getenv("NOBLEMEN_G95_STEP")) g_step = (float)atof(v);
#endif
    if (const char* v = getenv("NOBLEMEN_G95_SIGN")) g_sign = atof(v) < 0 ? -1.0f : 1.0f;
    slog("G9.5 probe: addPending=%p getTime=%p Mouse::obj@%p viewport@%p unrot@%p/%p rotation@%p driver@%p step=%.1f sign=%.0f",
         (void*)f_addpending, (void*)f_gettime, (void*)p_mouse_obj, (void*)p_viewport, (void*)p_unrot_w, (void*)p_unrot_h,
         (void*)p_rotation, (void*)p_driver, g_step, g_sign);
}
#ifdef G99G
extern bool g99b_options_open();
extern bool g96d_panel_open();
#endif
// window thread: one WM_MOUSEWHEEL (delta in WHEEL_DELTA units, cursor in game-surface pixels)
void g95_wheel_message(int delta, float gx, float gy, bool pc_mode, bool battle) {
#ifdef G99G
    const bool allow_menu = g99b_options_open() || g96d_panel_open();
    if (!pc_mode || (battle && !allow_menu)) { long long n = g_ignored.fetch_add(1); if (n < 20) slog("G9.5 wheel %d ignored (%s)", delta, !pc_mode ? "touch mode" : "battle"); return; }
#else
    if (!pc_mode || battle) { long long n = g_ignored.fetch_add(1); if (n < 20) slog("G9.5 wheel %d ignored (%s)", delta, !pc_mode ? "touch mode" : "battle"); return; }
#endif
    g_cx.store((int)(gx * 16)); g_cy.store((int)(gy * 16)); g_acc.fetch_add(delta);
}
#ifdef G95B
// window thread: menu keys (option D), only outside battle in the PC mode; same path as the wheel, at the cursor.
// Up/PageUp scroll up (like the wheel turned away), Down/PageDown scroll down; PageUp/PageDown = 3 notches.
void g95_key(int vk, float gx, float gy, bool pc_mode, bool battle) {
    int notch = vk == VK_UP ? 1 : vk == VK_DOWN ? -1 : vk == VK_PRIOR ? 3 : vk == VK_NEXT ? -3 : 0; if (!notch || !g_on) return;
#ifdef G99G
    const bool allow_menu = g99b_options_open() || g96d_panel_open();
    if (!pc_mode || (battle && !allow_menu)) { long long n = g_ignored.fetch_add(1); if (n < 20) slog("G9.5 key %d ignored (%s)", vk, !pc_mode ? "touch mode" : "battle"); return; }
#else
    if (!pc_mode || battle) { long long n = g_ignored.fetch_add(1); if (n < 20) slog("G9.5 key %d ignored (%s)", vk, !pc_mode ? "touch mode" : "battle"); return; }
#endif
    g_cx.store((int)(gx * 16)); g_cy.store((int)(gy * 16)); g_acc.fetch_add(notch * 120);
}
#endif
// game thread, once per frame
void g95_frame() {
    int acc = g_acc.exchange(0); if (acc == 0) return;
    if (!f_addpending || !f_gettime || !p_mouse_obj || !*p_mouse_obj || !p_viewport || !p_unrot_w || !p_unrot_h || !p_driver || !*p_driver) {
        slog("G9.5 wheel dropped: game symbols missing"); return; }
    const float rx = g_cx.load() / 16.0f, ry = g_cy.load() / 16.0f;
    const float s = *(float*)((uint8_t*)*p_driver + 0x3a0);
    const float vx = (float)p_viewport[0], vy = (float)p_viewport[1], vw = (float)p_viewport[2], vh = (float)p_viewport[3];
    const float rot = p_rotation ? *p_rotation : 0.0f;
    if (vw <= 0 || vh <= 0) { slog("G9.5 wheel dropped: viewport %g x %g", vw, vh); return; }
    const float px = (rx * s - vx) / vw * *p_unrot_w, py = (ry * s - vy) / vh * *p_unrot_h;
    float notches = acc / 120.0f; if (notches > 3) notches = 3; if (notches < -3) notches = -3;   // touchpad bursts: at most 3 notches per frame
    const float dy = notches * g_step * g_sign;
    uint8_t* mouse = (uint8_t*)*p_mouse_obj;
    memcpy(mouse + 8, &px, 4); memcpy(mouse + 0xc, &py, 4);      // only here, right before the wheel event
    uint8_t* ev = (uint8_t*)f_addpending(); if (!ev) { slog("G9.5 wheel dropped: input queue full"); return; }
    memset(ev, 0, 0x48);
    const uint16_t type = 0x1b, id = 0, sub = 6, one = 1; const float zero = 0.0f;
    memcpy(ev + 0, &type, 2); memcpy(ev + 2, &id, 2); memcpy(ev + 4, &sub, 2); memcpy(ev + 6, &one, 2);
    memcpy(ev + 8, &px, 4); memcpy(ev + 0xc, &py, 4); memcpy(ev + 0x10, &zero, 4); memcpy(ev + 0x14, &dy, 4);
    TimePair t = f_gettime(); memcpy(ev + 0x38, &t, 16);
    long long n = g_sent.fetch_add(1);
    if (n < 40 || n % 50 == 0)
        slog("G9.5 wheel #%lld: raw %d (%.2f notches) at surface (%.1f,%.1f) -> game (%.1f,%.1f) [scale %.3f viewport %g,%g %gx%g unrot %gx%g rot %g] event dy=%.1f",
             n + 1, acc, notches, rx, ry, px, py, s, vx, vy, vw, vh, *p_unrot_w, *p_unrot_h, rot, dy);
}
