// G3 minimal: window, ANGLE (EGL/GLES), ASTC decompression on upload, and a
// touch input queue fed by the Win32 mouse/keyboard, for the original
// liborigingame.so running in the loader spike.
#define WIN32_LEAN_AND_MEAN
#ifdef G101
#define _WIN32_WINNT 0x0A00   // G10.1: per-monitor DPI functions (Windows 10)
#endif
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <vector>
#include <string>
#include <unordered_map>
#include <map>
#include <atomic>
#include <algorithm>
#include <cmath>
#include "shims.hpp"
#include "astcenc.h"

typedef void* EGLDisplay; typedef void* EGLConfig; typedef void* EGLContext; typedef void* EGLSurface;
typedef int EGLint; typedef unsigned EGLBoolean;
typedef unsigned GLenum; typedef unsigned GLuint; typedef int GLint; typedef int GLsizei; typedef unsigned char GLboolean;
typedef float GLfloat; typedef unsigned GLbitfield; typedef long long GLintptr; typedef long long GLsizeiptr; typedef char GLchar;
typedef unsigned char GLubyte;

void looper_add(void* looper, int fd, int ident, void* cb, void* data);  // shims.cpp
bool java_keyboard_key(int vk);                                           // shims.cpp (fake Java text dialog)
static WPARAM g_kb_swallow_up = 0;

static HMODULE g_egl = nullptr, g_gles = nullptr;
typedef void* (WINAPI* PFN_eglGetProcAddressMS)(const char*);
static void* gl_load(HMODULE lib, const char* name) {
    void* p = lib ? (void*)GetProcAddress(lib, name) : nullptr;
    if (!p && g_egl) { auto gpa = (PFN_eglGetProcAddressMS)GetProcAddress(g_egl, "eglGetProcAddress"); if (gpa) p = gpa(name); }
    if (!p) slog("ANGLE: entry point %s not found", name);
    return p;
}
#include "gl_gen.inc"

// ------------------------------------------------------------------ window
struct FakeNativeWindow { uint32_t magic; HWND hwnd; };
static FakeNativeWindow g_win = {0x4E57494E, nullptr};
static std::unordered_map<std::string, void*>* g_registry = nullptr;
static std::atomic<int> g_shot_request{0};
static std::atomic<long long> g_frames{0};
static std::string g_shot_dir = "logs/shots";
static std::atomic<int> g_shot_index{0};

static void client_size(int* w, int* h) { RECT r; GetClientRect(g_win.hwnd, &r); *w = r.right - r.left; *h = r.bottom - r.top; }
#ifdef G101
// G10.1: the game screen keeps the size of the window at the start (graphics.ini window_size). The window may then be
// resized, maximized, made borderless or minimized: the surface stays at the game size and is stretched to the window
// (EGL_FIXED_SIZE_ANGLE), the mouse is converted to game coordinates, and the game never sees 0x0.
static int g_game_w = 1280, g_game_h = 720;
#ifdef G175
static bool g_g175_ldrag = false;   // G17.5: left button held in the Director (the playhead is dragged)
#endif
extern "C" SYSV int sh_ANativeWindow_getWidth(FakeNativeWindow*) { return g_game_w; }
extern "C" SYSV int sh_ANativeWindow_getHeight(FakeNativeWindow*) { return g_game_h; }
static void client_to_game(float* x, float* y) {
    int w, h; client_size(&w, &h); if (w <= 0 || h <= 0) return;
    *x = *x * g_game_w / w; *y = *y * g_game_h / h;
}
#else
extern "C" SYSV int sh_ANativeWindow_getWidth(FakeNativeWindow*) { int w, h; client_size(&w, &h); return w; }
extern "C" SYSV int sh_ANativeWindow_getHeight(FakeNativeWindow*) { int w, h; client_size(&w, &h); return h; }
#endif
// G7.7: on Android the surface gets buffers of this size and the system stretches them to the window (getWidth/getHeight keep
// the window size). Used by eglCreateWindowSurface below; 0x0 or the window size means a surface that follows the window.
static int g_buf_w = 0, g_buf_h = 0, g_surf_w = 0, g_surf_h = 0;   // requested buffers; fixed surface in use (0 = follows the window)
extern "C" SYSV int sh_ANativeWindow_setBuffersGeometry(FakeNativeWindow*, int w, int h, int f) { slog("ANativeWindow_setBuffersGeometry(%d, %d, %d)", w, h, f); g_buf_w = w; g_buf_h = h; return 0; }
#ifdef G104B
extern const std::string& g91_startup_ini_path();
typedef void (SYSV *PFN_QueueScreenResize)(int, int);
static PFN_QueueScreenResize g104b_queue_resize_fn = nullptr;
void platform_set_queue_resize_fn(void* fn) { g104b_queue_resize_fn = (PFN_QueueScreenResize)fn; }
static bool g104b_cli_size_override = false;
void platform_set_cli_size_override(bool on) { g104b_cli_size_override = on; }
#ifdef G104D_DEV
// G10.4d, INTERNAL test tool (not for a distribution build): --monitor N opens the window centred on monitor N, for this run only.
static int g104d_arg = -1;   // -1 = option absent: nothing below runs
void platform_set_dev_monitor(int n) { g104d_arg = n < 0 ? 0 : n; }
struct G104dMon { HMONITOR h; MONITORINFOEXA mi; int num; };
static bool g104d_pick(RECT* work) {   // 1 = the primary monitor; then the others by their \\.\DISPLAYn number
    std::vector<G104dMon> v;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM p) -> BOOL {
        G104dMon e{}; e.h = m; e.mi.cbSize = sizeof e.mi;
        if (GetMonitorInfoA(m, &e.mi)) { if (sscanf(e.mi.szDevice, "\\\\.\\DISPLAY%d", &e.num) != 1) e.num = 1000; ((std::vector<G104dMon>*)p)->push_back(e); }
        return TRUE; }, (LPARAM)&v);
    if (v.empty()) { slog("G10.4d WARNING: no monitor listed; --monitor ignored"); return false; }
    std::stable_sort(v.begin(), v.end(), [](const G104dMon& a, const G104dMon& b) {
        const bool pa = a.mi.dwFlags & MONITORINFOF_PRIMARY, pb = b.mi.dwFlags & MONITORINFOF_PRIMARY;
        return pa != pb ? pa : a.num < b.num; });
    for (size_t i = 0; i < v.size(); ++i) {
        DISPLAY_DEVICEA dd{}; dd.cb = sizeof dd; EnumDisplayDevicesA(v[i].mi.szDevice, 0, &dd, 0);
        const RECT& r = v[i].mi.rcMonitor;
        slog("G10.4d monitor %d: %s %s %ldx%ld at (%ld,%ld)%s", (int)i + 1, v[i].mi.szDevice, dd.DeviceID, r.right - r.left, r.bottom - r.top, r.left, r.top,
             v[i].mi.dwFlags & MONITORINFOF_PRIMARY ? " primary" : "");
    }
    int n = g104d_arg;
    if (n < 1 || n > (int)v.size()) { slog("G10.4d WARNING: --monitor %d does not exist (%d found); primary monitor used", n, (int)v.size()); n = 1; }
    *work = v[n - 1].mi.rcWork; slog("G10.4d --monitor: window goes to monitor %d, this run only; startup.ini [window] will not be written", n);
    return true;
}
#ifdef G132B
bool platform_get_dev_monitor_work(RECT* work) { return g104d_arg > 0 && work && g104d_pick(work); }
#endif
#endif
static EGLDisplay g104b_egl_dpy = nullptr;
static EGLConfig g104b_egl_cfg = nullptr;
static EGLContext g104b_egl_ctx = nullptr;
static EGLSurface g104b_engine_surf = nullptr;
static EGLSurface g104b_active_surf = nullptr;
static std::mutex g104b_rsz_mx;
static bool g104b_rsz_pending = false;
static int g104b_rsz_w = 0, g104b_rsz_h = 0;
static int g104b_win_save_w = 0, g104b_win_save_h = 0;
static std::atomic<long long> g104b_surf_recreates{0};
static void g104b_req_surface_resize(int nw, int nh) {
    if (nw < 320 || nh < 180) return;
    std::lock_guard<std::mutex> lk(g104b_rsz_mx);
    g104b_rsz_w = nw; g104b_rsz_h = nh; g104b_rsz_pending = true;
}
#endif

// ------------------------------------------------------------- input queue
// Android input events as the library reads them: key events, and touch MotionEvents with up to 8 pointers.
struct InEv { int type; int action; int key; int n; int ids[8]; float xs[8], ys[8]; };
struct FakeQueue { int rfd = -1, wfd = -1; std::mutex mx; std::deque<InEv*> q; bool attached = false; };
static FakeQueue g_queue;
static std::atomic<long long> g_events_delivered{0};
static void push_ev(InEv* e) {
    if (!g_queue.attached) { delete e; return; }
    { std::lock_guard<std::mutex> lk(g_queue.mx); g_queue.q.push_back(e); }
    char b = 1; _write(g_queue.wfd, &b, 1);
}
static void push_key(int action, int key) { InEv* e = new InEv{}; e->type = 1; e->action = action; e->key = key; push_ev(e); }
extern "C" SYSV void sh_AInputQueue_attachLooper(FakeQueue* q, void* looper, int ident, void* cb, void* data) {
    slog("AInputQueue_attachLooper(ident=%d)", ident);
    looper_add(looper, q->rfd, ident, cb, data); q->attached = true;
}
extern "C" SYSV void sh_AInputQueue_detachLooper(FakeQueue* q) { q->attached = false; }
extern "C" SYSV int sh_AInputQueue_getEvent(FakeQueue* q, InEv** out) {
    std::lock_guard<std::mutex> lk(q->mx);
    if (q->q.empty()) return -1;
    char b; _read(q->rfd, &b, 1);
    *out = q->q.front(); q->q.pop_front();
    return 0;
}
extern "C" SYSV int sh_AInputQueue_preDispatchEvent(FakeQueue*, InEv*) { return 0; }
static std::atomic<int> g_log_touch{0};
extern "C" SYSV void sh_AInputQueue_finishEvent(FakeQueue*, InEv* e, int handled) {
    long long n = g_events_delivered.fetch_add(1);
    if (n < 40 || g_log_touch > 0) {
        if (g_log_touch > 0) g_log_touch--;
        if (e->type == 1) slog("input event delivered: key action=%d key=%d handled=%d", e->action, e->key, handled);
        else slog("input event delivered: touch action=0x%x pointers=%d first id=%d (%.0f,%.0f) handled=%d", e->action, e->n, e->ids[0], e->xs[0], e->ys[0], handled);
    }
    delete e;
}
static size_t clampi(InEv* e, size_t i) { return (e->n > 0 && i < (size_t)e->n) ? i : 0; }
extern "C" SYSV int sh_AInputEvent_getType(InEv* e) { return e->type; }
extern "C" SYSV int sh_AInputEvent_getSource(InEv* e) { return e->type == 2 ? 0x1002 : 0x101; }   // TOUCHSCREEN / KEYBOARD
extern "C" SYSV int sh_AKeyEvent_getAction(InEv* e) { return e->action; }
extern "C" SYSV int sh_AKeyEvent_getKeyCode(InEv* e) { return e->key; }
extern "C" SYSV int sh_AMotionEvent_getAction(InEv* e) { return e->action; }
extern "C" SYSV size_t sh_AMotionEvent_getPointerCount(InEv* e) { return e->n > 0 ? e->n : 1; }
extern "C" SYSV int sh_AMotionEvent_getPointerId(InEv* e, size_t i) { return e->ids[clampi(e, i)]; }
extern "C" SYSV float sh_AMotionEvent_getX(InEv* e, size_t i) { return e->xs[clampi(e, i)]; }
extern "C" SYSV float sh_AMotionEvent_getY(InEv* e, size_t i) { return e->ys[clampi(e, i)]; }
extern "C" SYSV size_t sh_AMotionEvent_getHistorySize(InEv*) { return 0; }
extern "C" SYSV float sh_AMotionEvent_getHistoricalX(InEv* e, size_t i, size_t) { return e->xs[clampi(e, i)]; }
extern "C" SYSV float sh_AMotionEvent_getHistoricalY(InEv* e, size_t i, size_t) { return e->ys[clampi(e, i)]; }
extern "C" SYSV float sh_AMotionEvent_getAxisValue(InEv* e, int axis, size_t i) { i = clampi(e, i); return axis == 0 ? e->xs[i] : axis == 1 ? e->ys[i] : 0.f; }
extern "C" SYSV float sh_AMotionEvent_getHistoricalAxisValue(InEv* e, int axis, size_t i, size_t) { i = clampi(e, i); return axis == 0 ? e->xs[i] : axis == 1 ? e->ys[i] : 0.f; }

// --- touch state: the set of fingers currently down; every change is sent as one MotionEvent with all of them
struct Finger { int id; float x, y; };
static std::vector<Finger> g_fingers;   // window thread only
static void touch_send(int kind, int id) {   // kind: 0 down, 1 up, 2 move
    InEv* e = new InEv{}; e->type = 2; e->n = (int)std::min<size_t>(g_fingers.size(), 8);
    int idx = 0;
    for (int i = 0; i < e->n; ++i) { e->ids[i] = g_fingers[i].id; e->xs[i] = g_fingers[i].x; e->ys[i] = g_fingers[i].y; if (g_fingers[i].id == id) idx = i; }
    if (kind == 2) e->action = 2;                                              // ACTION_MOVE
    else if (g_fingers.size() == 1) e->action = kind == 0 ? 0 : 1;            // ACTION_DOWN / ACTION_UP
    else e->action = (kind == 0 ? 5 : 6) | (idx << 8);                         // ACTION_POINTER_DOWN / POINTER_UP + index
    push_ev(e);
}
static Finger* finger(int id) { for (auto& f : g_fingers) if (f.id == id) return &f; return nullptr; }
static void finger_down(int id, float x, float y) { if (finger(id)) return; g_fingers.push_back({id, x, y}); touch_send(0, id); }
static void finger_move(int id, float x, float y) { Finger* f = finger(id); if (!f || (f->x == x && f->y == y)) return; f->x = x; f->y = y; touch_send(2, id); }
static void finger_up(int id) {
    if (!finger(id)) return;
    touch_send(1, id);   // the UP event still lists the lifting finger
    g_fingers.erase(std::remove_if(g_fingers.begin(), g_fingers.end(), [&](const Finger& f) { return f.id == id; }), g_fingers.end());
}

// --- PC control layer (G6.4): physical input -> ActionId table (run/controls.ini, format 2, several keys per action)
// -> either the game's own touch controls (movement, fire, ammo: until G6.6) or a game command dispatched on the game
// thread, inside the Environment::update hook, to the original Controls handlers (no HUD coordinates).
enum Act { A_FWD, A_BACK, A_LEFT, A_RIGHT, A_FIRE, A_AIM, A_RELOAD, A_COVER,
#ifdef G161
           A_SHIELD, A_TESLA,   // G16.1: armour shield, Tesla Shield
#endif
           A_JUMP, A_RUN, A_AMMO, A_COMMAND, A_PAUSE, A_AUTO_BATTLE, A_MELEE_ENGAGE,
           A_AB_LEFT, A_AB_RIGHT, A_AB_DOWN, A_AB_SPEED,
           A_AMMO1, A_AMMO2, A_AMMO3, A_AMMO4, A_MELEE_CRIT, A_MELEE_BLOCK,   // G6.5
           A_TOGGLE, A_SHOT,
#ifdef G99J
           A_DIR_TOGGLE, A_DIR_PAUSE, A_DIR_HUD, A_DIR_FWD, A_DIR_BACK, A_DIR_LEFT, A_DIR_RIGHT,
           A_DIR_UP, A_DIR_DOWN, A_DIR_SPEED, A_DIR_FOV_IN, A_DIR_FOV_OUT,
#ifdef G99K
           A_DIR_TGT_NEXT, A_DIR_TGT_PREV, A_DIR_CAM_MODE, A_DIR_AUTOORB, A_DIR_RELEASE,
#endif
#endif
           A_COUNT };
static const char* g_act_name[A_COUNT] = {"move_forward", "move_back", "move_left", "move_right", "fire", "aim", "reload",
                                          "take_cover",
#ifdef G161
                                          "shield", "tesla_shield",
#endif
                                          "jump_cover", "run", "ammo", "command", "pause", "auto_battle", "melee_engage",
                                          "ab_view_left", "ab_view_right", "ab_view_down", "ab_speed",
                                          "ammo_1", "ammo_2", "ammo_3", "ammo_4", "melee_critical", "melee_block", "pc_mode", "screenshot"
#ifdef G99J
                                          , "dir_toggle", "dir_pause", "dir_hud", "dir_forward", "dir_back", "dir_left", "dir_right",
                                          "dir_up", "dir_down", "dir_speed", "dir_fov_in", "dir_fov_out"
#ifdef G99K
                                          , "dir_tgt_next", "dir_tgt_prev", "dir_cam_mode", "dir_autoorb", "dir_release"
#endif
#endif
};
static const bool g_act_loader[A_COUNT] = {
#ifdef G161
                                           false, false,
#endif
                                           false, false, false, false, false, false, false, false, false, false, false, false, false, false, false,
                                           false, false, false, false,
                                           false, false, false, false, false, false, true, true
#ifdef G99J
                                           , true, true, true, true, true, true, true, true, true, true, true, true
#ifdef G99K
                                           , true, true, true, true, true
#endif
#endif
};
#ifdef G99J
#ifdef G99K
static bool is_dir_act(int a) { return a >= A_DIR_TOGGLE && a <= A_DIR_RELEASE; }
static bool is_dir_in_mode_act(int a) { return a > A_DIR_TOGGLE && a <= A_DIR_RELEASE; }
#else
static bool is_dir_act(int a) { return a >= A_DIR_TOGGLE && a <= A_DIR_FOV_OUT; }
static bool is_dir_in_mode_act(int a) { return a > A_DIR_TOGGLE && a <= A_DIR_FOV_OUT; }
#endif
#endif
static std::vector<int> g_bind[A_COUNT];
#ifdef G99F
bool g99f_active();
void g99f_event(int act, bool down);
void g99f_add_mouse(int dx, int dy);
void g99f_add_wheel(int delta);
#ifdef G111
extern void g111_set_wasd(int idx, bool down);
extern void g111_on_wheel(int delta);
extern void g111_add_rot_delta(int dx, int dy);
extern void g111_queue_action(int act);
extern void g111_clear_held();
extern void g111_toggle_hud();
static bool g111_mmb_drag = false;
static int g111_mmb_lx = 0, g111_mmb_ly = 0;
#endif
#ifndef G99J
static const char* g99f_act_name[9] = {
    "director_toggle", "director_pause", "director_slowmo",
    "director_up", "director_down", "director_speed",
    "director_fov_in", "director_fov_out", "director_hud"
};
static int g99f_bind[9] = { VK_F8, 'P', 'V', 'T', 'G', 'B', '7', '8', 'H' };
static int g99f_match_dir_key(int vk) {
    for (int i = 0; i < 9; ++i) if (g99f_bind[i] && g99f_bind[i] == vk) return i;
    return -1;
}
#endif
#endif
static std::mutex g_bind_text_mx;   // G9.3d: bind (command thread) vs platform_action_key_text (game thread)
static const std::vector<int> g_bind_default[A_COUNT] = {{'W', VK_UP}, {'S', VK_DOWN}, {'A', VK_LEFT}, {'D', VK_RIGHT},
    {0x10001 /*MOUSE1*/}, {0x10002 /*MOUSE2*/}, {'R'}, {'C'},
#ifdef G161
    {'X'}, {'G'},
#endif
    {VK_SPACE}, {VK_SHIFT}, {'Q'}, {VK_TAB}, {VK_ESCAPE}, {'Z'}, {'V'},
    {'A'}, {'D'}, {'S'}, {VK_SHIFT},
    {'1'}, {'2'}, {'3'}, {'4'}, {'E'}, {'F'}, {VK_SCROLL}, {VK_F12}
#ifdef G99J
    , {VK_F8}, {'P'}, {'H'}, {'W'}, {'S'}, {'A'}, {'D'}, {'T'}, {'G'}, {'B'}, {'7'}, {'8'}
#ifdef G99K
    , {VK_TAB}, {'Q'}, {'O'}, {'U'}, {'X'}
#endif
#endif
};   // G6.6d: pc_mode on SCROLLLOCK (user request)
// screen points of the original HUD controls, measured at 1280x720 and scaled to the window (touch actions only)
struct Pt { float x, y; };
static Pt g_pt_joy = {300, 520}, g_pt_look = {900, 420}, g_pt_fire = {1124, 538}, g_pt_ammo = {1228, 200};
static float g_joy_radius = 110, g_look_sens = 1.0f;
static std::string g_ini = "run/controls.ini";
static bool g_pc_mode = false, g_key_down[A_COUNT];
static float g_look_x = 0, g_look_y = 0; static ULONGLONG g_look_last = 0;
static std::atomic<bool> g_direct_look_enabled{false};
static std::atomic<int32_t> g_direct_look_dx{0};
static std::atomic<int32_t> g_direct_look_dy{0};
static std::atomic<long long> g_direct_look_applied{0};
// G6.2 fix: dx only accumulates while the hook saw a valid TPS battle context recently
static std::atomic<unsigned long long> g_direct_look_ctx_ms{0};
static std::atomic<long long> g_direct_look_discarded{0};
static const unsigned long long kDirectLookCtxStaleMs = 250;
// G6.4: game-thread state published by the hook (battle environment alive, tactical command mode)
static std::atomic<unsigned long long> g_battle_env_ms{0};
static std::atomic<bool> g_command_mode{false};
static std::atomic<bool> g_autobattle_active{false};
void platform_set_autobattle_active(bool on) { g_autobattle_active.store(on, std::memory_order_relaxed); }
static bool is_ab_act(int a) { return a >= A_AB_LEFT && a <= A_AB_SPEED; }
struct PendingUp { int id; ULONGLONG at; };
static std::vector<PendingUp> g_pending_up;

// G6.4 game command queue: window thread -> game thread (drained by the Environment::update hook)
struct GameCmd { int cmd; ULONGLONG at; };
static std::mutex g_cmd_mx;
static std::deque<GameCmd> g_cmds;
static const char* g_cmd_name[] = {"reload", "run", "take_cover", "jump_cover", "aim_press", "aim_release", "command", "pause",
                                   "ammo_1", "ammo_2", "ammo_3", "ammo_4", "melee_critical", "melee_block", "auto_battle", "melee_engage",
                                   "ab_view_left", "ab_view_right", "ab_view_down", "ab_speed"
#ifdef G161
                                   , "shield", "tesla_shield"
#endif
};
static const int kCmdCount = (int)(sizeof g_cmd_name / sizeof g_cmd_name[0]);
static void queue_cmd(int c) {
    { std::lock_guard<std::mutex> lk(g_cmd_mx); g_cmds.push_back({c, GetTickCount64()}); }
    slog("G6.4 command queued: %s", g_cmd_name[c]);
}
int platform_take_game_cmd() {   // game thread; -1 = empty. Commands older than 500 ms are dropped (no battle update ran).
    std::lock_guard<std::mutex> lk(g_cmd_mx);
    while (!g_cmds.empty()) {
        GameCmd c = g_cmds.front(); g_cmds.pop_front();
        ULONGLONG age = GetTickCount64() - c.at;
        if (age > 500) { slog("G6.4 command dropped (stale %llu ms): %s", age, g_cmd_name[c.cmd]); continue; }
        return c.cmd;
    }
    return -1;
}
const char* platform_game_cmd_name(int c) { return (c >= 0 && c < kCmdCount) ? g_cmd_name[c] : "?"; }

static std::string key_name(int k) {
    if (k == 0x10001) return "MOUSE1"; if (k == 0x10002) return "MOUSE2"; if (k == 0x10003) return "MOUSE3";
    if ((k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9')) return std::string(1, (char)k);
    if (k >= VK_F1 && k <= VK_F12) return "F" + std::to_string(k - VK_F1 + 1);
    switch (k) { case VK_SPACE: return "SPACE"; case VK_SHIFT: return "SHIFT"; case VK_CONTROL: return "CTRL"; case VK_TAB: return "TAB";
                 case VK_MENU: return "ALT"; case VK_UP: return "UP"; case VK_DOWN: return "DOWN"; case VK_LEFT: return "LEFT"; case VK_RIGHT: return "RIGHT";
                 case VK_ESCAPE: return "ESC"; case VK_RETURN: return "ENTER";
                 case VK_OEM_3: return "APOSTROPHE"; case VK_SCROLL: return "SCROLLLOCK"; }   // G6.6b: VK 192, ABNT key ' " left of 1 (US: `)
    char b[16]; snprintf(b, sizeof b, "VK%d", k); return b;
}
static int key_from_name(std::string s) {
    size_t s0 = s.find_first_not_of(" \t"), s1 = s.find_last_not_of(" \t");
    if (s0 == std::string::npos) return 0;
    s = s.substr(s0, s1 - s0 + 1);
    for (auto& c : s) c = (char)toupper((unsigned char)c);
    for (int k = 1; k < 0x10004; ++k) { if (k == 256) k = 0x10001; if (key_name(k) == s) return k; }
    return 0;
}
static std::string keys_text(const std::vector<int>& v) { std::string r; for (size_t i = 0; i < v.size(); ++i) r += (i ? ", " : "") + key_name(v[i]); return r; }
static std::string trim(const std::string& t) { size_t a = t.find_first_not_of(" \t\r\n"), b = t.find_last_not_of(" \t\r\n"); return a == std::string::npos ? std::string() : t.substr(a, b - a + 1); }
static std::vector<std::string> split_keys(const std::string& v) {
    std::vector<std::string> r; size_t p = 0;
    while (true) { size_t q = v.find(',', p); std::string t = trim(v.substr(p, q == std::string::npos ? std::string::npos : q - p)); if (!t.empty()) r.push_back(t); if (q == std::string::npos) break; p = q + 1; }
    return r;
}
static void save_bindings() {
    FILE* f = fopen(g_ini.c_str(), "w"); if (!f) { slog("controls: cannot write %s", g_ini.c_str()); return; }
    fprintf(f, "# Noblemen loader - PC controls. Format 2: action = KEY[, KEY...]; empty = no key.\n");
    fprintf(f, "# Keys: A-Z 0-9 F1-F12 SPACE SHIFT CTRL ALT TAB ESC ENTER UP DOWN LEFT RIGHT MOUSE1 MOUSE2 MOUSE3 APOSTROPHE (ABNT key left of 1) SCROLLLOCK\n");
    fprintf(f, "version = 2\n\n[battle]\n");
    for (int a = 0; a < A_COUNT; ++a) if (!g_act_loader[a]) fprintf(f, "%s = %s\n", g_act_name[a], keys_text(g_bind[a]).c_str());
    fprintf(f, "\n[loader]\n");
#ifdef G99J
    for (int a = 0; a < A_COUNT; ++a) if (g_act_loader[a] && !is_dir_act(a)) fprintf(f, "%s = %s\n", g_act_name[a], keys_text(g_bind[a]).c_str());
    fprintf(f, "\n[director]\n");
    for (int a = 0; a < A_COUNT; ++a) if (is_dir_act(a)) fprintf(f, "%s = %s\n", g_act_name[a], keys_text(g_bind[a]).c_str());
#else
    for (int a = 0; a < A_COUNT; ++a) if (g_act_loader[a]) fprintf(f, "%s = %s\n", g_act_name[a], keys_text(g_bind[a]).c_str());
#endif
    fprintf(f, "# touch fallback only (F_LOOK drag); the mouse look uses the game Options > CONTROLS\nlook_sensitivity = %.2f\n", g_look_sens);
    fclose(f); slog("controls: saved %s (format 2)", g_ini.c_str());
}
static void load_bindings() {
    for (int a = 0; a < A_COUNT; ++a) g_bind[a] = g_bind_default[a];
    FILE* f = fopen(g_ini.c_str(), "r");
    if (!f) { slog("controls: %s not found, writing defaults", g_ini.c_str()); save_bindings(); return; }
    static const char* v1[][2] = {{"cover", "take_cover"}, {"jump", "jump_cover"}};   // format 1 names -> format 2 ids
    char line[512]; int n = 0, version = 1; bool migrate = false; std::vector<std::pair<std::string, std::string>> kv;
    bool seen[A_COUNT] = {};
    while (fgets(line, sizeof line, f)) {
        std::string l = line; size_t c = l.find('#'); if (c != std::string::npos) l.resize(c);
        size_t eq = l.find('='); if (eq == std::string::npos) continue;   // also skips [section] lines
        std::string k = trim(l.substr(0, eq)), v = trim(l.substr(eq + 1));
        if (k == "version") { version = atoi(v.c_str()); continue; }
        kv.push_back({k, v});
    }
    fclose(f);
    for (auto& [k0, v] : kv) {
        std::string k = k0;
        if (version < 2) for (auto& m : v1) if (k == m[0]) k = m[1];
        if (k == "look_sensitivity") { g_look_sens = (float)atof(v.c_str()); continue; }
        if (k == "mouse_look_sensitivity" || k == "invert_look_y") { slog("controls: %s ignored (the game Options > CONTROLS govern the mouse look)", k.c_str()); migrate = true; continue; }
        if (version < 2 && k == "pc_mode" && key_from_name(v) == VK_TAB) {
            slog("controls: format 1 'pc_mode = TAB' migrated to F1 (TAB is now the tactical command mode)"); migrate = true; continue; }
        int a = -1; for (int i = 0; i < A_COUNT; ++i) if (k == g_act_name[i]) a = i;
#if defined(G99F) && !defined(G99J)
        if (a < 0) {
            int da = -1; for (int i = 0; i < 9; ++i) if (k == g99f_act_name[i]) da = i;
            if (da >= 0) {
                auto ks = split_keys(v);
                if (!ks.empty()) { int kc = key_from_name(ks[0]); if (kc) g99f_bind[da] = kc; }
                continue;
            }
        }
#endif
        if (a < 0) { slog("controls: unknown action '%s' ignored", k.c_str()); continue; }
        seen[a] = true;
        std::vector<int> keys; bool bad = false;
        for (auto& t : split_keys(v)) { int kc = key_from_name(t); if (kc) keys.push_back(kc); else { bad = true; slog("controls: unknown key '%s' for %s", t.c_str(), k.c_str()); } }
        if (bad && keys.empty()) { slog("controls: %s keeps its default (%s)", k.c_str(), keys_text(g_bind[a]).c_str()); continue; }
        if (version < 2 && keys.size() == 1 && g_bind_default[a].size() > 1 && keys[0] == g_bind_default[a][0]) keys = g_bind_default[a];   // v1 default -> v2 default (adds the arrow)
        g_bind[a] = keys; ++n;
    }
    std::string s; for (int a = 0; a < A_COUNT; ++a) s += std::string(g_act_name[a]) + "=[" + keys_text(g_bind[a]) + "] ";
    slog("controls: loaded %s (format %d, %d bindings): %s", g_ini.c_str(), version, n, s.c_str());
    for (int a = A_AMMO1; a <= A_MELEE_BLOCK; ++a)
        if (!seen[a]) { slog("controls: %s missing in the file, default [%s] added (G6.5)", g_act_name[a], keys_text(g_bind[a]).c_str()); migrate = true; }
    if (!seen[A_AUTO_BATTLE]) { slog("controls: %s missing in the file, default [%s] added", g_act_name[A_AUTO_BATTLE], keys_text(g_bind[A_AUTO_BATTLE]).c_str()); migrate = true; }
    if (!seen[A_MELEE_ENGAGE]) { slog("controls: %s missing in the file, default [%s] added", g_act_name[A_MELEE_ENGAGE], keys_text(g_bind[A_MELEE_ENGAGE]).c_str()); migrate = true; }
    for (int a = A_AB_LEFT; a <= A_AB_SPEED; ++a)
        if (!seen[a]) { slog("controls: %s missing in the file, default [%s] added", g_act_name[a], keys_text(g_bind[a]).c_str()); migrate = true; }
    if (version < 2 || migrate) { slog("controls: rewriting %s in format 2", g_ini.c_str()); save_bindings(); }
}
bool platform_bind(const std::string& action, const std::string& key) {   // command channel; persists; KEY or KEY,KEY or NONE
    for (int a = 0; a < A_COUNT; ++a) if (action == g_act_name[a]) {
        std::vector<int> keys;
        if (key != "NONE") for (auto& t : split_keys(key)) { int k = key_from_name(t); if (!k) { keys.clear(); break; } keys.push_back(k); }
        if (keys.empty() && key != "NONE") break;
        slog("controls: %s [%s] -> [%s]", action.c_str(), keys_text(g_bind[a]).c_str(), keys_text(keys).c_str());
        { std::lock_guard<std::mutex> lk(g_bind_text_mx); g_bind[a] = keys; }   // G9.3d: the game thread may be composing a text
        save_bindings(); return true;
    }
    slog("controls: bind %s %s refused (unknown action or key)", action.c_str(), key.c_str()); return false;
}
// G9.3d: the single place where a game text reads an action's key (tutorial PC wording, g9text.cpp). First key of the
// action in the in-memory table (loaded from run/controls.ini at start, changed only by `bind`), controls.ini names;
// MOUSE1/2/3 spelled out. "" = unknown action or no key.
std::string platform_action_key_text(const char* action) {
    for (int a = 0; a < A_COUNT; ++a) if (!strcmp(action, g_act_name[a])) {
        int k;
        { std::lock_guard<std::mutex> lk(g_bind_text_mx); if (g_bind[a].empty()) return ""; k = g_bind[a][0]; }
        if (k == 0x10001) return "Left Mouse Button";
        if (k == 0x10002) return "Right Mouse Button";
        if (k == 0x10003) return "Middle Mouse Button";
        return key_name(k);
    }
    return "";
}
#ifdef G96D2
// G9.6d step 2 (read-only panel): the current keys of every action, in table order. Same in-memory table and lock as
// platform_action_key_text; key names as in controls.ini, the mouse spelled out. Nothing is changed here.
int platform_action_count() { return A_COUNT; }
bool platform_action_row(int a, std::string* name, std::vector<std::string>* keys, bool* loader_action) {
    if (a < 0 || a >= A_COUNT) return false;
    *name = g_act_name[a]; *loader_action = g_act_loader[a]; keys->clear();
    std::lock_guard<std::mutex> lk(g_bind_text_mx);
    for (int k : g_bind[a]) keys->push_back(k == 0x10001 ? "LEFT MOUSE" : k == 0x10002 ? "RIGHT MOUSE" : k == 0x10003 ? "MIDDLE MOUSE" : key_name(k));
    return true;
}
#ifdef G96D3B
bool platform_action_row_codes(int a, std::string* name, std::vector<int>* cur, std::vector<int>* def) {
    if (a < 0 || a >= A_COUNT) return false;
    *name = g_act_name[a]; cur->clear(); def->clear();
    { std::lock_guard<std::mutex> lk(g_bind_text_mx); *cur = g_bind[a]; }
    *def = g_bind_default[a];
    return true;
}
std::string platform_key_display(int k) {
    if (k == 0) return "NO KEY";
    if (k == 0x10001) return "LEFT MOUSE";
    if (k == 0x10002) return "RIGHT MOUSE";
    if (k == 0x10003) return "MIDDLE MOUSE";
    return key_name(k);
}
bool platform_key_accepted(int k) {
    if (k == 0x10001 || k == 0x10002 || k == 0x10003) return true;
    if ((k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9')) return true;
    if (k >= VK_F1 && k <= VK_F12) return true;
    return k == VK_SPACE || k == VK_SHIFT || k == VK_CONTROL || k == VK_TAB || k == VK_OEM_3 || k == VK_SCROLL;
}
bool g96d_panel_open();
bool g96d_capturing();
void g96d_capture_input(int code, bool is_wheel, bool ctrl_shift_fn);
void g96d_cancel_capture(const char* reason);
void g96d_right_click(float gx, float gy);
void g96d_nav_key(int vk);
void g96d_frame();
#if defined(G15_TRAILER) && defined(G156A)
bool g156_open(); void g156_key(int vk);
#endif
#ifdef G96D3C
void g96d_esc_key();
#endif
#ifdef G99B
bool g99b_options_open();
void g99b_tab_step(int dir);
#endif
static WPARAM g_g96d_swallow_vk = 0;
static int g_g96d_swallow_mouse = 0;   // bitmask: 1=L, 2=R, 4=M
#endif
#endif
#ifdef G101
static float sx(float x) { return x * g_game_w / 1280.f; }   // G10.1: HUD points are in game coordinates, not window pixels
static float sy(float y) { return y * g_game_h / 720.f; }
#else
static float sx(float x) { int w, h; client_size(&w, &h); return x * w / 1280.f; }
static float sy(float y) { int w, h; client_size(&w, &h); return y * h / 720.f; }
#endif
enum { F_JOY = 1, F_LOOK = 2, F_FIRE = 3, F_AIM = 4, F_TAP = 5, F_MOUSE = 9 };
static void tap(Pt p, int hold_ms = 80) { int id = F_TAP + (int)(g_pending_up.size() % 3); finger_down(id, sx(p.x), sy(p.y)); g_pending_up.push_back({id, GetTickCount64() + hold_ms}); }
// G6.2 cursor: hidden and confined to the client area only while the PC mode is on, the window is in the foreground and
// not minimized, and the player controls the hero in third person (the Environment::update hook reports a valid,
// unpaused battle context, not in the tactical command mode). Re-evaluated every tick; released otherwise.
// G6.4: while the cursor is free in PC mode (pause, tactical mode, menus) a left click is a tap at the cursor.
static bool g_cursor_captured = false, g_quitting = false;
static long long g_look_discarded_uncaptured = 0;
static void discard_look_deltas() { g_direct_look_dx.store(0, std::memory_order_relaxed); g_direct_look_dy.store(0, std::memory_order_relaxed); }
// G6.6 via B: the engine's own keyboard layer (the one the desktop/iOS builds feed from the OS thread): Keyboard::isAvailable
// on, Keyboard::onKeyDown/onKeyUp with engine key codes (A-Z 5..30, 0-9 31..40, SPACE 60, arrows 76..79). The move stick
// (AnalogStick::getDeltaX/Y) reads the "Move" input action keys; the attack stick presses while its hot key is held.
typedef void (SYSV *PFN_ekey)(int);
static PFN_ekey g_ek_down = nullptr, g_ek_up = nullptr;
static uint8_t* g_ek_avail = nullptr;
static bool g_move_touch = false;                          // --move-touch: the G6.4 touch joystick/fire button (via A)
static bool g_ek_state[128];
static long long g_ek_events = 0;
static std::atomic<bool> g_fire_held{false};               // fire held (PC mode): the game thread presses/releases the attack stick
static const int kEkMove[4] = {27, 23, 5, 8};              // W S A D: the keys the loader gives the "Move" action
void platform_set_engine_keyboard(void* down, void* up, void* avail) {
    g_ek_down = (PFN_ekey)down; g_ek_up = (PFN_ekey)up; g_ek_avail = (uint8_t*)avail;
    slog("G6.6 engine keyboard: onKeyDown=%p onKeyUp=%p isAvailable=%p (%s)", down, up, avail,
         g_move_touch ? "NOT used: --move-touch keeps the G6.4 touch controls" : "movement and fire through it");
}
void platform_set_move_touch(bool on) { g_move_touch = on; }
bool platform_engine_keyboard_active() { return g_ek_down && g_ek_avail && !g_move_touch && *g_ek_avail; }
bool platform_fire_held() { return g_fire_held.load(std::memory_order_relaxed); }
static bool ek_ready() { return g_ek_down && g_ek_avail && !g_move_touch; }
static void ek_key(int code, bool down) {
    if (!ek_ready() || code <= 0 || code >= 103) return;
    if (g_ek_state[code] == down) return;
    g_ek_state[code] = down;
    (down ? g_ek_down : g_ek_up)(code);
    if (g_ek_events++ < 400) slog("G6.6 engine key %d %s", code, down ? "down" : "up");
}
static void ek_release_all(const char* why) {
    int n = 0; for (int c = 1; c < 103; ++c) if (g_ek_state[c]) { ek_key(c, false); ++n; }
    if (n) slog("G6.6 engine keys released (%s): %d", why, n);
}
static void ek_set_available(bool on) {
    if (!ek_ready()) return;
    if (!on) ek_release_all("keyboard off");
    *g_ek_avail = on ? 1 : 0;
    slog("G6.6 Keyboard::isAvailable = %d", (int)on);
}

static void action(int a, bool down);
static bool g_focus_fix = true;   // G6.5; --no-focus-fix restores the G6.4 handling (A/B test only)
void platform_set_focus_fix(bool on) { g_focus_fix = on; }
static void release_held_inputs(const char* why) {   // a key released while the window had no focus never sends its up message
    std::string held;
    for (int a = 0; a < A_COUNT; ++a) if (g_key_down[a]) {
        held += std::string(held.empty() ? "" : ", ") + g_act_name[a];
        if (g_pc_mode) action(a, false);   // same path as a real release: the aim release is queued for the game
        g_key_down[a] = false;
    }
    for (int id : {F_JOY, F_LOOK, F_FIRE, F_AIM}) finger_up(id);
    ek_release_all(why);
#ifdef G122C
    { extern void g122c_clear(const char*); g122c_clear(why); }
#endif
    g_fire_held.store(false);
    if (finger(F_MOUSE)) { ReleaseCapture(); finger_up(F_MOUSE); held += held.empty() ? "left button (tap)" : ", left button (tap)"; }
    g_kb_swallow_up = 0;
#ifdef G111
    if (g111_mmb_drag) { g111_mmb_drag = false; ReleaseCapture(); }
    g111_clear_held();
#endif
    if (!held.empty() || strcmp(why, "PC mode change") != 0)
        slog("G6.5 input reset (%s): released [%s]", why, held.empty() ? "nothing held" : held.c_str());
}
static bool tps_context_fresh() {
    unsigned long long ctx = g_direct_look_ctx_ms.load(std::memory_order_relaxed);
    return ctx != 0 && GetTickCount64() - ctx <= kDirectLookCtxStaleMs;
}
// G6.8 first shot: the first shot after the start stalls the game thread for 0.4-1 s, so the battle context gets old
// (> 250 ms) although the game never said it was invalid. The trigger alone is kept through such a stall.
static const unsigned long long kFireStallMs = 3000;
static bool g_fire_stall = false;   // main thread: fire held through a stall of the game thread
static bool tps_context_stalled() {
    unsigned long long ctx = g_direct_look_ctx_ms.load(std::memory_order_relaxed);   // 0 = published as invalid
    return ctx != 0 && GetTickCount64() - ctx <= kFireStallMs;
}
static void fire_stall_end(const char* why, bool release) {
    if (!g_fire_stall) return;
    g_fire_stall = false;
    if (release) { g_key_down[A_FIRE] = false; g_fire_held.store(false); }
    if (GetCapture() == g_win.hwnd && !finger(F_MOUSE)) ReleaseCapture();
    slog("G6.8 fire: stall hold ended (%s)%s", why, release ? " -> trigger released" : "");
}
static bool battle_env_fresh() {
    unsigned long long t = g_battle_env_ms.load(std::memory_order_relaxed);
    return t != 0 && GetTickCount64() - t <= kDirectLookCtxStaleMs;
}
#ifdef G93E
// G9.3e: ammo by keyboard while the hero is not under control (tutorial pause, ammo window open). The original ammo
// window (AmmoWindow::onOpen/onClose, hooked in g93e.cpp on the game thread) is opened with the HUD ammo button tap and its
// n-th card is tapped (cards measured at 1280x720: centres x 285/521/758/994, y 400). Same touch path as a click.
static std::atomic<bool> g_ammo_win{false};
static std::atomic<unsigned long long> g_ammo_win_ms{0};
static int g_ammo_pending = 0; static ULONGLONG g_ammo_pending_at = 0;
static const Pt g_pt_ammo_card[4] = {{285, 400}, {521, 400}, {758, 400}, {994, 400}};
void platform_set_ammo_window_open(bool on) {   // game thread
    g_ammo_win.store(on); g_ammo_win_ms.store(GetTickCount64());
    slog("G9.3e ammo window %s", on ? "OPEN (AmmoWindow::onOpen)" : "closed (AmmoWindow::onClose)");
}
#endif
static void cursor_capture(bool want, const char* why, bool stalled = false) {
    HWND h = g_win.hwnd;
    if (want) {
        RECT r; GetClientRect(h, &r); MapWindowPoints(h, nullptr, (POINT*)&r, 2);
        RECT cur; GetClipCursor(&cur);
        if (memcmp(&cur, &r, sizeof r) != 0) ClipCursor(&r);   // re-assert: the system may have reset it
        if (!g_cursor_captured) {
            while (ShowCursor(FALSE) >= 0) {}
            g_cursor_captured = true; discard_look_deltas();
            slog("cursor: captured (hidden, confined to client %ld,%ld-%ld,%ld): %s", r.left, r.top, r.right, r.bottom, why);
        }
    } else if (g_cursor_captured) {
        ClipCursor(nullptr); while (ShowCursor(TRUE) < 0) {}
        g_cursor_captured = false; discard_look_deltas();
        for (int id : {F_JOY, F_LOOK, F_FIRE}) finger_up(id);   // no virtual finger stays on the pause/tactical screen
        ek_release_all("cursor released");
        if (stalled && g_key_down[A_FIRE] && g_fire_held.load()) {   // G6.8: keep the trigger; capture the mouse so that the button up always arrives
            g_fire_stall = true; SetCapture(h);
            slog("G6.8 fire: game thread stalled, trigger kept");
        } else {
        if (g_key_down[A_FIRE]) g_key_down[A_FIRE] = false;
        g_fire_held.store(false);   // G6.6: the game thread releases the attack stick (the button up is then ignored as already up)
        }
        slog("cursor: released (visible, free): %s", why);
    }
}
static void cursor_update() {
    HWND h = g_win.hwnd; if (!h) return;
    const char* why = "third-person hero control";
    bool want = true, stalled = false;
    if (g_quitting) { want = false; why = "closing"; }
    else if (!g_pc_mode) { want = false; why = "PC mode off"; }
    else if (GetForegroundWindow() != h) { want = false; why = "window not in foreground"; }
    else if (IsIconic(h)) { want = false; why = "minimized"; }
    else if (g_command_mode.load(std::memory_order_relaxed)) { want = false; why = "tactical command mode"; }
#ifdef G99F
#ifdef G173
    else if (g99f_active()) { extern bool g173_look(); want = g173_look(); why = want ? "director look (right button held)" : "director machinima: cursor free for the buttons"; }
#else
    else if (g99f_active()) { want = true; why = "director free camera"; }
#endif
#endif
    else if (g_direct_look_enabled.load(std::memory_order_relaxed) && !tps_context_fresh()) { want = false; stalled = tps_context_stalled(); why = "no third-person control (menu, pause, hub or map)"; }
    if (g_fire_stall && !g_fire_held.load()) fire_stall_end("button up or input reset", false);
    else if (g_fire_stall && !want && !stalled) fire_stall_end(why, true);
    cursor_capture(want, why, stalled);
}
void platform_release_cursor() { g_quitting = true; cursor_capture(false, "closing"); }
static void set_pc_mode(bool on);
// G6.6c: PC mode is the default (no key needed); F1 / APOSTROPHE still toggle it. With --move-touch the default stays off
// (touch mode, the reserve); F1 then turns on the G6.4 touch-emulation PC mode.
void platform_apply_default_pc_mode() {
    if (g_move_touch) { slog("G6.6c PC mode default: OFF (--move-touch: touch mode is the reserve; SCROLLLOCK turns it on)"); return; }
    slog("G6.6c PC mode default: ON at start (SCROLLLOCK toggles it manually)");
    set_pc_mode(true);
}
static void set_pc_mode(bool on) {
    if (on == g_pc_mode) return;
    g_pc_mode = on; slog("controls: PC control mode %s", on ? "ON (keyboard/mouse drive controls)" : "OFF (mouse clicks are taps)");
    ek_set_available(on);
    discard_look_deltas();
    release_held_inputs("PC mode change");
    cursor_update();
}
enum { GC_RELOAD, GC_RUN, GC_TAKE_COVER, GC_JUMP_COVER, GC_AIM_PRESS, GC_AIM_RELEASE, GC_COMMAND, GC_PAUSE,
       GC_AMMO1, GC_AMMO2, GC_AMMO3, GC_AMMO4, GC_MELEE_CRIT, GC_MELEE_BLOCK, GC_AUTO_BATTLE, GC_MELEE_ENGAGE,
       GC_AB_LEFT, GC_AB_RIGHT, GC_AB_DOWN, GC_AB_SPEED
#ifdef G161
       , GC_SHIELD, GC_TESLA
#endif
};
static void push_back_key() { push_key(0, 4); push_key(1, 4); }   // AKEYCODE_BACK
static void action(int a, bool down) {
    if (a == A_TOGGLE) { if (down) set_pc_mode(!g_pc_mode); return; }
    if (a == A_SHOT) { if (down) g_shot_request = 1; return; }
    if (!g_pc_mode) return;
    bool was = g_key_down[a]; g_key_down[a] = down;
    if (down == was) return;
    slog("controls: %s %s", g_act_name[a], down ? "down" : "up"); g_log_touch = 6;
    const bool hero = tps_context_fresh();   // third-person hero control right now (unpaused battle, not tactical)
    switch (a) {
    case A_FIRE:
        if (ek_ready()) g_fire_held.store(down);   // G6.6: the attack stick is pressed/released on the game thread (no touch)
        else if (down) finger_down(F_FIRE, sx(g_pt_fire.x), sy(g_pt_fire.y)); else finger_up(F_FIRE);   // via A (touch)
        break;
    // G6.4: the original handlers, on the game thread (no HUD coordinates)
    case A_AIM: queue_cmd(down ? GC_AIM_PRESS : GC_AIM_RELEASE); break;
    case A_RELOAD: if (down) queue_cmd(GC_RELOAD); break;
    case A_RUN: if (down) queue_cmd(GC_RUN); break;
    case A_COVER: if (down) queue_cmd(GC_TAKE_COVER); break;
    case A_JUMP: if (down) queue_cmd(GC_JUMP_COVER); break;
    case A_AUTO_BATTLE: if (down) queue_cmd(GC_AUTO_BATTLE); break;
    case A_MELEE_ENGAGE: if (down) queue_cmd(GC_MELEE_ENGAGE); break;
    case A_AB_LEFT: if (down) queue_cmd(GC_AB_LEFT); break;
    case A_AB_RIGHT: if (down) queue_cmd(GC_AB_RIGHT); break;
    case A_AB_DOWN: if (down) queue_cmd(GC_AB_DOWN); break;
    case A_AB_SPEED: if (down) queue_cmd(GC_AB_SPEED); break;
#ifdef G161
    case A_SHIELD: if (down) queue_cmd(GC_SHIELD); break;
    case A_TESLA: if (down) queue_cmd(GC_TESLA); break;
#endif
#ifdef G93E
    case A_AMMO:   // touch: opens the original ammo selector; not in the tactical mode (the HUD point is another control there)
        if (!down) break;
        if (g_command_mode.load(std::memory_order_relaxed)) { slog("G9.3e ammo: ignored (tactical command mode)"); break; }
        tap(g_pt_ammo); slog("G9.3e ammo: HUD ammo button tapped"); break;
#else
    case A_AMMO: if (down) tap(g_pt_ammo); break;   // touch: opens the original ammo selector
#endif
    // G6.5: direct ammo (n-th type of Game::ammoData) and the sabre QTE replies, on the game thread
#ifdef G93E
    case A_AMMO1: case A_AMMO2: case A_AMMO3: case A_AMMO4: {
        if (!down) break;
        const int n = a - A_AMMO1 + 1;
        if (hero) { queue_cmd(GC_AMMO1 + (n - 1)); break; }                       // G6.5 direct selection (hero in control)
        if (g_command_mode.load(std::memory_order_relaxed)) { slog("G9.3e ammo_%d: ignored (tactical command mode)", n); break; }
        if (g_ammo_win.load()) { tap(g_pt_ammo_card[n - 1]); slog("G9.3e ammo_%d: ammo window open -> card %d tapped", n, n); break; }
        if (battle_env_fresh()) {   // paused battle (tutorial cue on the ammo button): open the window, then tap the card
            tap(g_pt_ammo); g_ammo_pending = n; g_ammo_pending_at = GetTickCount64();
            slog("G9.3e ammo_%d: hero not in control (paused) -> HUD ammo button tapped, card %d pending", n, n); break;
        }
        slog("G9.3e ammo_%d: ignored (no battle)", n); break; }
#else
    case A_AMMO1: case A_AMMO2: case A_AMMO3: case A_AMMO4: if (down) queue_cmd(GC_AMMO1 + (a - A_AMMO1)); break;
#endif
    case A_MELEE_CRIT: if (down) queue_cmd(GC_MELEE_CRIT); break;
    case A_MELEE_BLOCK: if (down) queue_cmd(GC_MELEE_BLOCK); break;
    case A_COMMAND:
        if (!down) break;
        if (hero || g_command_mode.load(std::memory_order_relaxed)) queue_cmd(GC_COMMAND);
        else slog("controls: command ignored (no battle in progress, or paused)");
        break;
    case A_PAUSE:   // Esc: pause the battle without leaving PC mode; Esc leaves the tactical mode; elsewhere it is Back
        if (!down) break;
        if (g_command_mode.load(std::memory_order_relaxed) && battle_env_fresh()) queue_cmd(GC_COMMAND);
        else if (hero) queue_cmd(GC_PAUSE);
#ifdef G94D
        else if ([]{ extern bool g94d_esc_back(); return g94d_esc_back(); }()) {}   // G9.4d: battle pause open -> device Back
#endif
#ifdef G122C
        else if ([]{ extern bool g122c_esc(); return g122c_esc(); }()) {}   // G12.2c: Hub/map free -> Options; panel open -> close it
#endif
        else { slog("controls: pause -> Back (menu, pause window or map)"); push_back_key(); }
        break;
    default: break;   // movement handled in platform_tick
    }
}
#ifdef G99J
static std::string dir_key_short(int a) {
    int k = 0;
    { std::lock_guard<std::mutex> lk(g_bind_text_mx); if (a >= 0 && a < A_COUNT && !g_bind[a].empty()) k = g_bind[a][0]; }
    if (!k) return "-";
    if (k == 0x10001) return "M1";
    if (k == 0x10002) return "M2";
    if (k == 0x10003) return "M3";
    return key_name(k);
}
std::string platform_dir_hud_help() {
    char buf[320];
#ifdef G99K
    snprintf(buf, sizeof buf, "%s/ESC: EXIT  %s: PAUSE  %s/%s: TARGET  %s: ORBIT/FOLLOW  %s: AUTO  %s: FREE  %s/%s/%s/%s+%s/%s: MOVE  %s: SPD  %s/%s: FOV  %s: HUD",
             dir_key_short(A_DIR_TOGGLE).c_str(), dir_key_short(A_DIR_PAUSE).c_str(),
             dir_key_short(A_DIR_TGT_NEXT).c_str(), dir_key_short(A_DIR_TGT_PREV).c_str(),
             dir_key_short(A_DIR_CAM_MODE).c_str(), dir_key_short(A_DIR_AUTOORB).c_str(),
             dir_key_short(A_DIR_RELEASE).c_str(),
             dir_key_short(A_DIR_FWD).c_str(), dir_key_short(A_DIR_BACK).c_str(),
             dir_key_short(A_DIR_LEFT).c_str(), dir_key_short(A_DIR_RIGHT).c_str(),
             dir_key_short(A_DIR_UP).c_str(), dir_key_short(A_DIR_DOWN).c_str(),
             dir_key_short(A_DIR_SPEED).c_str(),
             dir_key_short(A_DIR_FOV_IN).c_str(), dir_key_short(A_DIR_FOV_OUT).c_str(),
             dir_key_short(A_DIR_HUD).c_str());
#else
    snprintf(buf, sizeof buf, "%s/ESC: EXIT   %s: PAUSE/RUN   %s/%s/%s/%s+%s/%s: MOVE   %s: CAM SPEED   %s/%s/WHEEL: FOV   %s: HIDE HUD",
             dir_key_short(A_DIR_TOGGLE).c_str(), dir_key_short(A_DIR_PAUSE).c_str(),
             dir_key_short(A_DIR_FWD).c_str(), dir_key_short(A_DIR_BACK).c_str(),
             dir_key_short(A_DIR_LEFT).c_str(), dir_key_short(A_DIR_RIGHT).c_str(),
             dir_key_short(A_DIR_UP).c_str(), dir_key_short(A_DIR_DOWN).c_str(),
             dir_key_short(A_DIR_SPEED).c_str(),
             dir_key_short(A_DIR_FOV_IN).c_str(), dir_key_short(A_DIR_FOV_OUT).c_str(),
             dir_key_short(A_DIR_HUD).c_str());
#endif
    return buf;
}
#endif
static void on_input_code(int code, bool down) {
    const bool ab = g_autobattle_active.load(std::memory_order_relaxed) && battle_env_fresh();
    for (int a = 0; a < A_COUNT; ++a) {
#ifdef G99J
        if (is_dir_act(a)) continue;
#endif
        if (ab && (a == A_BACK || a == A_LEFT || a == A_RIGHT || a == A_RUN)) continue;
        if (!ab && is_ab_act(a)) continue;
        for (int k : g_bind[a]) if (k == code) { action(a, down); break; }
    }
}
static bool is_bound(int code) {
    for (int a = 0; a < A_COUNT; ++a) {
#ifdef G99J
        if (is_dir_act(a)) continue;
#endif
        for (int k : g_bind[a]) if (k == code) return true;
    }
    return false;
}
static void on_mouse_delta(float dx, float dy) {
    if (!g_pc_mode || (dx == 0 && dy == 0)) return;
#ifdef G99F
#ifdef G173
    if (g99f_active()) { extern bool g173_look(); if (g173_look()) g99f_add_mouse((int)dx, (int)dy); return; }   // G17.3: the Director looks only while the right button is held
#endif
    if (g99f_active()) { g99f_add_mouse((int)dx, (int)dy); return; }
#endif
    if (g_direct_look_enabled.load(std::memory_order_relaxed)) {
        // G6.2: direct look (no F_LOOK touch drag); dx -> yaw, dy -> pitch, through the hook only
        if (!tps_context_fresh()) {   // not in a TPS battle: never accumulate
            discard_look_deltas();
            long long n = g_direct_look_discarded.fetch_add(1, std::memory_order_relaxed);
            if (n < 5 || (n % 500) == 0) slog("direct_look: dx=%d dy=%d discarded outside battle context (#%lld)", (int)dx, (int)dy, n + 1);
            return;
        }
        if (!g_cursor_captured) {   // transition (focus back, menu closed): no jump, the cursor is captured on the next tick
            discard_look_deltas();
            long long n = g_look_discarded_uncaptured++;
            if (n < 5 || (n % 500) == 0) slog("direct_look: dx=%d dy=%d discarded while the cursor is not captured (#%lld)", (int)dx, (int)dy, n + 1);
            return;
        }
        g_direct_look_dx.fetch_add((int32_t)dx, std::memory_order_relaxed);
        g_direct_look_dy.fetch_add((int32_t)dy, std::memory_order_relaxed);
        return;
    }
    if (!finger(F_LOOK)) { g_look_x = sx(g_pt_look.x); g_look_y = sy(g_pt_look.y); finger_down(F_LOOK, g_look_x, g_look_y); }
    g_look_x += dx * g_look_sens; g_look_y += dy * g_look_sens;
    finger_move(F_LOOK, g_look_x, g_look_y); g_look_last = GetTickCount64();
    if (fabsf(g_look_x - sx(g_pt_look.x)) > sx(260) || fabsf(g_look_y - sy(g_pt_look.y)) > sy(220)) finger_up(F_LOOK);   // re-centre the virtual finger
}
void platform_set_direct_look_enabled(bool on) { g_direct_look_enabled.store(on, std::memory_order_relaxed); }
int32_t platform_take_direct_look_dx() { return g_direct_look_dx.exchange(0, std::memory_order_relaxed); }
int32_t platform_take_direct_look_dy() { return g_direct_look_dy.exchange(0, std::memory_order_relaxed); }
void platform_set_direct_look_context(bool valid) {   // game thread, every Environment::update
    g_direct_look_ctx_ms.store(valid ? GetTickCount64() : 0, std::memory_order_relaxed);
    if (!valid) { g_direct_look_dx.store(0, std::memory_order_relaxed); g_direct_look_dy.store(0, std::memory_order_relaxed); }
}
void platform_set_battle_state(bool env_alive, bool command_mode) {   // game thread, every Environment::update
    g_battle_env_ms.store(env_alive ? GetTickCount64() : 0, std::memory_order_relaxed);
    bool prev = g_command_mode.exchange(env_alive && command_mode, std::memory_order_relaxed);
    if (prev != (env_alive && command_mode)) slog("G6.4 tactical command mode %s", (env_alive && command_mode) ? "ON" : "OFF");
}
bool platform_pc_mode() { return g_pc_mode; }
#ifdef G96D
bool platform_in_battle() { return GetTickCount64() - g_battle_env_ms.load(std::memory_order_relaxed) < 300; }   // G9.6d
#endif
void platform_record_direct_look(int32_t dx, int32_t dy, float yaw, float pitch, bool camera_only) {
    long long n = g_direct_look_applied.fetch_add(1, std::memory_order_relaxed);
    if (n < 10 || (n % 200) == 0)
        slog("direct_look #%lld: dx=%d dy=%d yaw=%.3f pitch=%.3f deg -> %s", n + 1, dx, dy, yaw, pitch,
             camera_only ? "env+0x9a4/0x9a8 (camera only)" : "env+0x75c/0x760");
}
// G6.6d: small notice in the bottom-left corner of the game window while the PC mode is off. A separate owned,
// layered, click-through, non-activating popup: it never takes the focus or a click and does not touch the game frame.
static HWND g_notice = nullptr;
static bool g_notice_shown = false;
static const wchar_t* kNoticeText = L"Modo PC desabilitado. Certas fun\u00e7\u00f5es podem estar inoperantes.\nAperte Scroll Lock para reativar.";
static HFONT notice_font() { static HFONT f = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"); return f; }
static LRESULT CALLBACK notice_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; GetClientRect(h, &r);
        HBRUSH b = CreateSolidBrush(RGB(18, 18, 18)); FillRect(dc, &r, b); DeleteObject(b);
        SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 205, 90));
        HGDIOBJ o = SelectObject(dc, notice_font());
        RECT t = r; InflateRect(&t, -8, -5); DrawTextW(dc, kNoticeText, -1, &t, DT_LEFT | DT_NOPREFIX);
        SelectObject(dc, o); EndPaint(h, &ps); return 0;
    }
    if (m == WM_NCHITTEST) return HTTRANSPARENT;
    if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(h, m, w, l);
}
static void notice_update() {
    HWND gw = g_win.hwnd; if (!gw) return;
    if (!g_notice) {
        WNDCLASSW wc{}; wc.lpfnWndProc = notice_proc; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"G66dNotice";
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&wc);
        HDC dc = GetDC(gw); HGDIOBJ o = SelectObject(dc, notice_font()); RECT t{0, 0, 0, 0};
        DrawTextW(dc, kNoticeText, -1, &t, DT_LEFT | DT_NOPREFIX | DT_CALCRECT); SelectObject(dc, o); ReleaseDC(gw, dc);
        g_notice = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"G66dNotice", L"",
                                   WS_POPUP, 0, 0, t.right + 16, t.bottom + 10, gw, nullptr, wc.hInstance, nullptr);   // owned by the game window
        if (g_notice) SetLayeredWindowAttributes(g_notice, 0, 215, LWA_ALPHA);
        slog("G6.6d notice window %s (%ldx%ld)", g_notice ? "created" : "NOT created", t.right + 16, t.bottom + 10);
    }
    if (!g_notice) return;
    const bool want = !g_pc_mode && !g_quitting && IsWindowVisible(gw) && !IsIconic(gw);
    if (want) {
        RECT c; GetClientRect(gw, &c); POINT p{c.left, c.bottom}; ClientToScreen(gw, &p);
        RECT n; GetWindowRect(g_notice, &n); int nw = n.right - n.left, nh = n.bottom - n.top;
        int x = p.x + 10, y = p.y - nh - 10;
        if (!g_notice_shown || n.left != x || n.top != y)
            SetWindowPos(g_notice, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | (g_notice_shown ? 0 : SWP_SHOWWINDOW));
        (void)nw;
    } else if (g_notice_shown) ShowWindow(g_notice, SW_HIDE);
    if (want != g_notice_shown) { g_notice_shown = want; slog("G6.6d notice %s", want ? "SHOWN (PC mode off)" : "hidden"); }
}
#ifdef G96
// --- G9.6: controls.ini validation, reload without restarting, open in Notepad, restore defaults (build/g96.exe) ---
// Fixed combinations (reserved, never actions): Ctrl+Shift+F9 = reload, Ctrl+Shift+F11 = open in Notepad,
// Ctrl+Shift+F12 = restore defaults. Reserved keys that an action may not take: ENTER (Android Enter, Alt+Enter) and ALT
// (Alt+Enter, Alt+Tab, Alt+F4). The file is never rewritten except by the restore (after a numbered backup); an
// unreadable file means defaults in memory and the file untouched. A reload or restore is applied on the window thread
// only outside battle and with no key or button held, after releasing every held input.
void platform_set_controls_ini(const std::string& p) { g_ini = p; }
const std::string& platform_controls_ini_path() { return g_ini; }
static bool g96_critical(int a) {
    return a == A_FWD || a == A_BACK || a == A_LEFT || a == A_RIGHT || a == A_PAUSE || a == A_TOGGLE
#ifdef G99J
           || a == A_DIR_TOGGLE
#endif
           ;
}
static bool g96_reserved_key(int k) { return k == VK_RETURN || k == VK_MENU; }
// read and validate; false = file absent (out = defaults). Unreadable or garbage: defaults, *unreadable = true.
static bool g96_read(std::vector<int> out[A_COUNT], float* look, bool* unreadable) {
    *unreadable = false;
    for (int a = 0; a < A_COUNT; ++a) out[a] = g_bind_default[a];
    DWORD attr = GetFileAttributesA(g_ini.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) return false;
    FILE* f = fopen(g_ini.c_str(), "rb");
    if (!f) { *unreadable = true; slog("G9.6 controls: %s exists but cannot be read: defaults in memory, file untouched", g_ini.c_str()); return true; }
    std::vector<std::pair<std::string, std::string>> kv; int version = 1, bad_bytes = 0, lines = 0; char line[512];
    while (fgets(line, sizeof line, f)) {
        ++lines;
        for (char* p = line; *p; ++p) { unsigned char c = (unsigned char)*p; if (c < 32 && c != '\t' && c != '\r' && c != '\n') ++bad_bytes; }
        std::string l = line; size_t c = l.find('#'); if (c != std::string::npos) l.resize(c);
        size_t eq = l.find('='); if (eq == std::string::npos) continue;
        std::string k = trim(l.substr(0, eq)), v = trim(l.substr(eq + 1));
        if (k == "version") { version = atoi(v.c_str()); continue; }
        kv.push_back({k, v});
    }
    fclose(f);
    if (bad_bytes > 0 || (lines > 0 && kv.empty())) {
        *unreadable = true;
        slog("G9.6 controls: %s is not a readable text file (%d control bytes, %zu entries): defaults in memory, file untouched", g_ini.c_str(), bad_bytes, kv.size());
        for (int a = 0; a < A_COUNT; ++a) out[a] = g_bind_default[a];
        return true;
    }
    static const char* v1[][2] = {{"cover", "take_cover"}, {"jump", "jump_cover"}
#ifdef G99J
        , {"director_toggle", "dir_toggle"}, {"director_pause", "dir_pause"}, {"director_hud", "dir_hud"},
        {"director_up", "dir_up"}, {"director_down", "dir_down"}, {"director_speed", "dir_speed"},
        {"director_fov_in", "dir_fov_in"}, {"director_fov_out", "dir_fov_out"}
#endif
    };
    std::map<int, int> used;       // gameplay/loader + dir_toggle
    std::map<int, int> used_ab;    // Auto Battle contextual controls
#ifdef G99J
    std::map<int, int> used_dir;   // all director actions (including dir_toggle)
#endif
    bool done[A_COUNT] = {};
    auto conflict_free = [&](int a, std::vector<int> keys, const char* what) {
        std::vector<int> ok;
        for (int k : keys) {
            bool hit = false;
            if (is_ab_act(a)) {
                auto it = used_ab.find(k);
                if (it != used_ab.end() && it->second != a) { slog("G9.6 controls: %s: key %s already used by %s (%s)", g_act_name[a], key_name(k).c_str(), g_act_name[it->second], what); hit = true; }
                if (!hit) ok.push_back(k);
                continue;
            }
#ifdef G99J
            if (!is_dir_in_mode_act(a)) {
                auto it = used.find(k);
                if (it != used.end() && it->second != a) { slog("G9.6 controls: %s: key %s already used by %s (%s)", g_act_name[a], key_name(k).c_str(), g_act_name[it->second], what); hit = true; }
            }
            if (!hit && is_dir_act(a)) {
                auto it = used_dir.find(k);
                if (it != used_dir.end() && it->second != a) { slog("G9.6 controls: %s: key %s already used by %s (%s)", g_act_name[a], key_name(k).c_str(), g_act_name[it->second], what); hit = true; }
            }
#else
            auto it = used.find(k);
            if (it != used.end() && it->second != a) { slog("G9.6 controls: %s: key %s already used by %s (%s)", g_act_name[a], key_name(k).c_str(), g_act_name[it->second], what); hit = true; }
#endif
            if (!hit) ok.push_back(k);
        }
        return ok;
    };
    auto take = [&](int a, const std::vector<int>& keys) {
        out[a] = keys;
        for (int k : keys) {
            if (is_ab_act(a)) { used_ab[k] = a; continue; }
#ifdef G99J
            if (!is_dir_in_mode_act(a)) used[k] = a;
            if (is_dir_act(a)) used_dir[k] = a;
#else
            used[k] = a;
#endif
        }
        done[a] = true;
    };
    auto fallback = [&](int a, const char* why) {   // the action's default, without keys already taken
        std::vector<int> d = conflict_free(a, g_bind_default[a], "default");
        if (d.empty() && g96_critical(a)) { d = g_bind_default[a]; slog("G9.6 controls: %s keeps its default [%s] despite a conflict (never empty)", g_act_name[a], keys_text(d).c_str()); }
        slog("G9.6 controls: %s -> default [%s] (%s)", g_act_name[a], keys_text(d).c_str(), why);
        take(a, d);
    };
    for (auto& [k0, v] : kv) {   // file order: the first action keeps a key
        std::string k = k0;
        for (auto& m : v1) if (k == m[0]) { if (version < 2 || k.compare(0, 9, "director_") == 0) k = m[1]; }
        if (k == "look_sensitivity") { *look = (float)atof(v.c_str()); continue; }
        if (k == "mouse_look_sensitivity" || k == "invert_look_y") continue;
        int a = -1; for (int i = 0; i < A_COUNT; ++i) if (k == g_act_name[i]) a = i;
        if (a < 0) { slog("G9.6 controls: unknown action '%s' ignored", k.c_str()); continue; }
        if (done[a]) { slog("G9.6 controls: %s appears twice; the first line is kept", g_act_name[a]); continue; }
        std::vector<int> keys; bool bad = false, reserved = false;
        for (auto& t : split_keys(v)) {
            int kc = key_from_name(t);
            if (!kc) { bad = true; slog("G9.6 controls: %s: unknown key '%s'", g_act_name[a], t.c_str()); continue; }
            if (g96_reserved_key(kc)) { reserved = true; slog("G9.6 controls: %s: key %s is reserved (refused)", g_act_name[a], key_name(kc).c_str()); continue; }
            keys.push_back(kc);
        }
        if (keys.empty() && (bad || reserved)) { fallback(a, bad ? "unknown key name" : "reserved key"); continue; }
        if (keys.empty()) { if (g96_critical(a)) fallback(a, "empty, must never be empty"); else take(a, keys); continue; }
        std::vector<int> ok = conflict_free(a, keys, "file");
        if (ok.size() != keys.size()) { fallback(a, "conflict"); continue; }
        take(a, keys);
    }
    for (int a = 0; a < A_COUNT; ++a) if (!done[a]) fallback(a, "not in the file");
    return true;
}
static void g96_apply(std::vector<int> nb[A_COUNT], const char* why) {
    release_held_inputs(why);
    { std::lock_guard<std::mutex> lk(g_bind_text_mx); for (int a = 0; a < A_COUNT; ++a) g_bind[a] = nb[a]; }
    std::string s; for (int a = 0; a < A_COUNT; ++a) s += std::string(g_act_name[a]) + "=[" + keys_text(g_bind[a]) + "] ";
    slog("G9.6 controls: %s applied: %s", why, s.c_str());
}
static void g96_load_bindings() {   // start: absent -> defaults written once (as before); otherwise never rewritten
    std::vector<int> nb[A_COUNT]; bool unreadable = false; float look = g_look_sens;
    bool exists = g96_read(nb, &look, &unreadable);
    for (int a = 0; a < A_COUNT; ++a) g_bind[a] = nb[a];
    g_look_sens = look;
    if (!exists) { slog("controls: %s not found, writing defaults", g_ini.c_str()); save_bindings(); return; }
    std::string s; for (int a = 0; a < A_COUNT; ++a) s += std::string(g_act_name[a]) + "=[" + keys_text(g_bind[a]) + "] ";
    slog("G9.6 controls: loaded %s%s: %s", g_ini.c_str(), unreadable ? " (unreadable: defaults)" : "", s.c_str());
}
static std::string g96_backup_name() {
    std::string b = g_ini + ".bak";
    if (GetFileAttributesA(b.c_str()) == INVALID_FILE_ATTRIBUTES) return b;
    for (int i = 1; i < 1000; ++i) { std::string n = b + "." + std::to_string(i); if (GetFileAttributesA(n.c_str()) == INVALID_FILE_ATTRIBUTES) return n; }
    return "";
}
static std::atomic<int> g96_pending{0};   // 1 = reload, 2 = restore
static bool g96_deferred_logged = false;
static void g96_request(int what) {
    if (what == 3) {   // open in Notepad
        char full[MAX_PATH]; if (!GetFullPathNameA(g_ini.c_str(), MAX_PATH, full, nullptr)) strcpy(full, g_ini.c_str());
        std::string cl = std::string("notepad.exe \"") + full + "\"";
        STARTUPINFOA si{}; si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_SHOWNORMAL; PROCESS_INFORMATION pi{};
        AllowSetForegroundWindow(ASFW_ANY);   // the game holds the foreground; let Notepad come to the front
        if (CreateProcessA(nullptr, (char*)cl.c_str(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); slog("G9.6 controls: %s opened in Notepad", full); }
        else slog("G9.6 controls: Notepad could not be started (error %lu)", GetLastError());
        return;
    }
    g96_pending.store(what); g96_deferred_logged = false;
    slog("G9.6 controls: %s requested; applied outside battle once every key and button is released", what == 1 ? "reload" : "restore defaults");
}
static bool g96_anything_held() {
    for (int a = 0; a < A_COUNT; ++a) if (g_key_down[a]) return true;
    for (int vk : {VK_CONTROL, VK_SHIFT, VK_MENU, VK_F9, VK_F11, VK_F12, VK_LBUTTON, VK_RBUTTON, VK_MBUTTON}) if (GetAsyncKeyState(vk) < 0) return true;
    return finger(F_MOUSE) != nullptr;
}
static void g96_tick() {   // window thread
    int what = g96_pending.load(); if (!what) return;
    if (GetTickCount64() - g_battle_env_ms.load(std::memory_order_relaxed) < 300) {
        if (!g96_deferred_logged) { slog("G9.6 controls: %s waits: battle in progress (applied when the battle ends)", what == 1 ? "reload" : "restore"); g96_deferred_logged = true; }
        return;
    }
    if (g96_anything_held()) return;
    g96_pending.store(0);
    if (what == 2) {
        std::string bak = g96_backup_name();
        if (GetFileAttributesA(g_ini.c_str()) != INVALID_FILE_ATTRIBUTES) {
            if (bak.empty() || !CopyFileA(g_ini.c_str(), bak.c_str(), TRUE)) { slog("G9.6 controls: restore cancelled: backup of %s failed (error %lu), file untouched", g_ini.c_str(), GetLastError()); return; }
            slog("G9.6 controls: backup %s -> %s", g_ini.c_str(), bak.c_str());
        }
        std::vector<int> nb[A_COUNT]; for (int a = 0; a < A_COUNT; ++a) nb[a] = g_bind_default[a];
        g96_apply(nb, "restore defaults");
        g_look_sens = 1.0f; save_bindings();
        return;
    }
    std::vector<int> nb[A_COUNT]; bool unreadable = false; float look = g_look_sens;
    if (!g96_read(nb, &look, &unreadable)) slog("G9.6 controls: %s not found: defaults in memory (file not created by a reload)", g_ini.c_str());
    g_look_sens = look;
    g96_apply(nb, unreadable ? "reload (unreadable file: defaults)" : "reload");
}
#ifdef G96D3C
static std::atomic<bool> g96d3c_release_req{false};
void platform_send_back_key() { push_back_key(); }
bool platform_apply_bindings(const std::vector<std::pair<std::string, std::vector<int>>>& rows, std::string* err_out, std::string* bak_out) {
    if (err_out) err_out->clear();
    if (bak_out) bak_out->clear();
    std::vector<int> nb[A_COUNT];
    { std::lock_guard<std::mutex> lk(g_bind_text_mx); for (int a = 0; a < A_COUNT; ++a) nb[a] = g_bind[a]; }
    for (const auto& kv : rows) {
        for (int a = 0; a < A_COUNT; ++a) if (kv.first == g_act_name[a]) { nb[a] = kv.second; break; }
    }
    // 1. Validate required actions: movement (at least 1 key), pause (fixed ESC), pc_mode (never empty), dir_toggle (G9.9j, never empty)
    for (int a : {A_FWD, A_BACK, A_LEFT, A_RIGHT, A_PAUSE, A_TOGGLE
#ifdef G99J
                  , A_DIR_TOGGLE
#endif
                 }) {
        if (nb[a].empty()) {
            char buf[96]; snprintf(buf, sizeof buf, "%s CANNOT BE EMPTY", g_act_name[a]);
            for (char* p = buf; *p; ++p) *p = (*p == '_') ? ' ' : (char)toupper((unsigned char)*p);
            if (err_out) *err_out = buf;
            slog("G9.6d 3c APPLY validation failed: %s (nothing written)", buf);
            return false;
        }
    }
    // 2. Validate no reserved keys and no duplicates within each conflict scope
    //    (G9.9j: gameplay/loader + dir_toggle cannot collide; director actions cannot collide with each other;
    //     in-director actions may share keys with gameplay actions like W/A/S/D because they only act when Director Mode is ON)
    std::map<int, int> seen;
#ifdef G99J
    std::map<int, int> seen_dir;
#endif
    for (int a = 0; a < A_COUNT; ++a) {
        for (int kc : nb[a]) {
            if (a != A_PAUSE && (kc == VK_ESCAPE || g96_reserved_key(kc))) {
                char buf[96]; snprintf(buf, sizeof buf, "RESERVED KEY: %s", key_name(kc).c_str());
                if (err_out) *err_out = buf;
                slog("G9.6d 3c APPLY validation failed: %s on %s (nothing written)", buf, g_act_name[a]);
                return false;
            }
#ifdef G99J
            if (!is_dir_in_mode_act(a)) {
                auto it = seen.find(kc);
                if (it != seen.end()) {
                    char buf[128]; snprintf(buf, sizeof buf, "DUPLICATE KEY %s (%s / %s)", key_name(kc).c_str(), g_act_name[it->second], g_act_name[a]);
                    for (char* p = buf; *p; ++p) *p = (*p == '_') ? ' ' : (char)toupper((unsigned char)*p);
                    if (err_out) *err_out = buf;
                    slog("G9.6d 3c APPLY validation failed: %s (nothing written)", buf);
                    return false;
                }
                seen[kc] = a;
            }
            if (is_dir_act(a)) {
                auto it = seen_dir.find(kc);
                if (it != seen_dir.end()) {
                    char buf[128]; snprintf(buf, sizeof buf, "DUPLICATE KEY %s (%s / %s)", key_name(kc).c_str(), g_act_name[it->second], g_act_name[a]);
                    for (char* p = buf; *p; ++p) *p = (*p == '_') ? ' ' : (char)toupper((unsigned char)*p);
                    if (err_out) *err_out = buf;
                    slog("G9.6d 3c APPLY validation failed: %s (nothing written)", buf);
                    return false;
                }
                seen_dir[kc] = a;
            }
#else
            auto it = seen.find(kc);
            if (it != seen.end()) {
                char buf[128]; snprintf(buf, sizeof buf, "DUPLICATE KEY %s (%s / %s)", key_name(kc).c_str(), g_act_name[it->second], g_act_name[a]);
                for (char* p = buf; *p; ++p) *p = (*p == '_') ? ' ' : (char)toupper((unsigned char)*p);
                if (err_out) *err_out = buf;
                slog("G9.6d 3c APPLY validation failed: %s (nothing written)", buf);
                return false;
            }
            seen[kc] = a;
#endif
        }
    }
    // 3. Numbered .bak backup before writing controls.ini
    if (GetFileAttributesA(g_ini.c_str()) != INVALID_FILE_ATTRIBUTES) {
        std::string bak = g96_backup_name();
        if (bak.empty() || !CopyFileA(g_ini.c_str(), bak.c_str(), TRUE)) {
            if (err_out) *err_out = "BACKUP FAILED - NOTHING SAVED";
            slog("G9.6d 3c APPLY cancelled: backup of %s failed (error %lu), file untouched", g_ini.c_str(), GetLastError());
            return false;
        }
        if (bak_out) *bak_out = bak;
        slog("G9.6d 3c APPLY: backup %s -> %s", g_ini.c_str(), bak.c_str());
    }
#ifdef G122
    // G12.2b: [strategic] is read-only for the loader; keep it when APPLY rewrites the file
    std::string strategic_sec;
    if (FILE* r = fopen(g_ini.c_str(), "r")) {
        char ln[512]; bool in = false;
        while (fgets(ln, sizeof ln, r)) {
            std::string t = trim(ln);
            if (!t.empty() && t[0] == '[') in = (t == "[strategic]");
            if (in && !t.empty()) strategic_sec += t + "\n";
        }
        fclose(r);
    }
#endif
    // 4. Write controls.ini (format 2)
    FILE* f = fopen(g_ini.c_str(), "w");
    if (!f) {
        if (err_out) *err_out = "CANNOT WRITE CONTROLS.INI";
        slog("G9.6d 3c APPLY failed: cannot open %s for writing", g_ini.c_str());
        return false;
    }
    fprintf(f, "# Noblemen loader - PC controls. Format 2: action = KEY[, KEY...]; empty = no key.\n");
    fprintf(f, "# Keys: A-Z 0-9 F1-F12 SPACE SHIFT CTRL ALT TAB ESC ENTER UP DOWN LEFT RIGHT MOUSE1 MOUSE2 MOUSE3 APOSTROPHE (ABNT key left of 1) SCROLLLOCK\n");
    fprintf(f, "version = 2\n\n[battle]\n");
    for (int a = 0; a < A_COUNT; ++a) if (!g_act_loader[a]) fprintf(f, "%s = %s\n", g_act_name[a], keys_text(nb[a]).c_str());
    fprintf(f, "\n[loader]\n");
#ifdef G99J
    for (int a = 0; a < A_COUNT; ++a) if (g_act_loader[a] && !is_dir_act(a)) fprintf(f, "%s = %s\n", g_act_name[a], keys_text(nb[a]).c_str());
    fprintf(f, "\n[director]\n");
    for (int a = 0; a < A_COUNT; ++a) if (is_dir_act(a)) fprintf(f, "%s = %s\n", g_act_name[a], keys_text(nb[a]).c_str());
#else
    for (int a = 0; a < A_COUNT; ++a) if (g_act_loader[a]) fprintf(f, "%s = %s\n", g_act_name[a], keys_text(nb[a]).c_str());
#endif
    fprintf(f, "# touch fallback only (F_LOOK drag); the mouse look uses the game Options > CONTROLS\nlook_sensitivity = %.2f\n", g_look_sens);
#ifdef G122
    if (!strategic_sec.empty()) fprintf(f, "\n%s", strategic_sec.c_str());
#endif
    if (fclose(f) != 0) {
        if (err_out) *err_out = "WRITE ERROR ON CONTROLS.INI";
        slog("G9.6d 3c APPLY failed: fclose error writing %s", g_ini.c_str());
        return false;
    }
    // 5. Reload live bindings in memory and schedule input reset on window thread
    { std::lock_guard<std::mutex> lk(g_bind_text_mx); for (int a = 0; a < A_COUNT; ++a) g_bind[a] = nb[a]; }
    g96d3c_release_req.store(true);
    std::string s; for (int a = 0; a < A_COUNT; ++a) s += std::string(g_act_name[a]) + "=[" + keys_text(nb[a]) + "] ";
    slog("G9.6d 3c APPLY: saved %s and reloaded in memory: %s", g_ini.c_str(), s.c_str());
    return true;
}
#endif
#endif
void platform_tick() {   // window thread: joystick from the movement keys, timed releases
    ULONGLONG now = GetTickCount64();
#ifdef G96
    g96_tick();   // G9.6: pending reload / restore of controls.ini
#endif
#ifdef G96D3C
    if (g96d3c_release_req.exchange(false)) release_held_inputs("PC CONTROLS APPLY");
#endif
#ifdef G93E
    if (g_ammo_pending) {
        if (g_ammo_win.load() && now - g_ammo_win_ms.load() >= 300) {
            tap(g_pt_ammo_card[g_ammo_pending - 1]); slog("G9.3e ammo_%d: ammo window opened -> card %d tapped", g_ammo_pending, g_ammo_pending); g_ammo_pending = 0;
        } else if (now - g_ammo_pending_at > 3000) { slog("G9.3e ammo_%d: the ammo window did not open in 3 s; pending selection dropped", g_ammo_pending); g_ammo_pending = 0; }
    }
#endif
    notice_update();   // G6.6d
    {   // G6.5 diagnostic: every change of the foreground window (which program holds the keyboard)
        static HWND s_fg = (HWND)-1; static long long n = 0; HWND fg = GetForegroundWindow();
        if (fg != s_fg && n++ < 200) {
            char cls[64] = "", title[96] = ""; if (fg) { GetClassNameA(fg, cls, sizeof cls); GetWindowTextA(fg, title, sizeof title); }
            DWORD pid = 0; if (fg) GetWindowThreadProcessId(fg, &pid);
            slog("G6.5 foreground window -> %s (class '%s', title '%s', pid %lu); keyboard focus on the game window: %d", fg == g_win.hwnd ? "GAME" : "other",
                 cls, title, pid, (int)(GetFocus() == g_win.hwnd));
        }
        s_fg = fg;
    }
    if (g_focus_fix && g_win.hwnd && GetForegroundWindow() == g_win.hwnd && GetFocus() != g_win.hwnd && !IsIconic(g_win.hwnd)) {
        static long long n = 0;
        HWND prev = GetFocus(); SetFocus(g_win.hwnd);
        if (n++ < 20) slog("G6.5 focus: window is in the foreground without the keyboard focus (focus=%p) -> SetFocus -> %d", (void*)prev, (int)(GetFocus() == g_win.hwnd));
    }
    if (!battle_env_fresh() && g_command_mode.load(std::memory_order_relaxed)) { g_command_mode = false; slog("G6.4 tactical command mode OFF (battle ended)"); }
    cursor_update();
    for (size_t i = 0; i < g_pending_up.size();) { if (now >= g_pending_up[i].at) { if (g_pending_up[i].id >= 0) finger_up(g_pending_up[i].id); g_pending_up.erase(g_pending_up.begin() + i); } else ++i; }
    if (finger(F_LOOK) && now - g_look_last > 150) finger_up(F_LOOK);
    float dx = (g_key_down[A_RIGHT] ? 1.f : 0.f) - (g_key_down[A_LEFT] ? 1.f : 0.f), dy = (g_key_down[A_BACK] ? 1.f : 0.f) - (g_key_down[A_FWD] ? 1.f : 0.f);
    // G6.4: the virtual joystick only while the hero is under control (cursor captured), never on the pause/tactical screens
    const bool move_ok = g_pc_mode && !g_autobattle_active.load(std::memory_order_relaxed) && (g_cursor_captured || !g_direct_look_enabled);
    if (ek_ready()) {   // G6.6 via B: engine keys W S A D held while the movement actions are held; no touch
        bool want[4] = {move_ok && g_key_down[A_FWD], move_ok && g_key_down[A_BACK], move_ok && g_key_down[A_LEFT], move_ok && g_key_down[A_RIGHT]};
        for (int i = 0; i < 4; ++i) ek_key(kEkMove[i], want[i]);
        if (finger(F_JOY)) finger_up(F_JOY);
    } else if (move_ok && (dx != 0 || dy != 0)) {
        float len = sqrtf(dx * dx + dy * dy); dx /= len; dy /= len;
        if (!finger(F_JOY)) finger_down(F_JOY, sx(g_pt_joy.x), sy(g_pt_joy.y));
        finger_move(F_JOY, sx(g_pt_joy.x) + dx * sx(g_joy_radius), sy(g_pt_joy.y) + dy * sx(g_joy_radius));
    } else if (finger(F_JOY)) finger_up(F_JOY);
}
#define WM_SPIKE_LOOK (WM_APP + 2)   // scripted mouse delta (same path as raw mouse input)
#ifdef G104C
#define WM_G104C_APPLY (WM_APP + 3)  // G10.4c: apply/revert/commit display settings on Win32 main thread
struct G104cMode { int w, h; bool is_native; };
struct G104cState { int w, h; bool borderless; int mon_w, mon_h; uint64_t seq; };
static std::atomic<uint64_t> g104c_seq{1};
static std::mutex g104c_mx;
static bool g104c_has_prev = false;
static int g104c_prev_w = 0, g104c_prev_h = 0, g104c_prev_x = 0, g104c_prev_y = 0;
static bool g104c_prev_bl = false;
static struct { bool pending; int w, h; bool borderless; bool is_revert; int rx, ry; } g104c_req{};
extern bool g104c_confirm_open();
extern void g104c_confirm_key(bool keep);
static WPARAM g_g104c_swallow_vk = 0;
#endif

#ifdef G101
// ------------------------------------------------------------ G10.1 window
// run/window.ini (--window-ini): mode (windowed / borderless), windowed position and client size, maximized,
// pause_on_focus_loss. Read at start if present; written at exit only if something differs from what was read
// (a start without changes creates and changes nothing).
struct WinState { bool borderless = false, maximized = false, pause_focus = true, has_pos = false; int x = 60, y = 60, cw = 0, ch = 0; };
static std::string g_win_ini = "run/window.ini";
static WinState g_ws_loaded, g_ws;            // as read (or defaults) / current
static bool g_ws_file = false;                // window.ini existed at start
static bool g_borderless = false;
static WINDOWPLACEMENT g_windowed_wp{};       // windowed placement kept while borderless
static std::atomic<bool> g_minimized{false};   // read by the game thread (frame hold, loader.cpp)
static std::atomic<int> g_life_req{0};        // 1 minimize, 2 restore: served on the Android UI thread (loader.cpp)
static long long g_focus_pauses = 0, g_focus_pause_skipped = 0;
static const DWORD kStyleWindowed = WS_OVERLAPPEDWINDOW | WS_VISIBLE, kStyleBorderless = WS_POPUP | WS_VISIBLE;
void platform_set_window_ini(const std::string& p) { g_win_ini = p; }
static void ws_read() {
    FILE* f = fopen(g_win_ini.c_str(), "r");
    if (!f) { slog("G10.1 window: %s absent; defaults (windowed at 60,60, pause_on_focus_loss = on); nothing is written unless something changes", g_win_ini.c_str()); g_ws_loaded = g_ws; return; }
    g_ws_file = true; char line[256]; int px = 0, py = 0, n = 0;
    while (fgets(line, sizeof line, f)) {
        char k[64] = "", v[128] = ""; char* c = strchr(line, '#'); if (c) *c = 0;
        if (sscanf(line, " %63[^= \t] = %127[^\r\n]", k, v) != 2) continue;
        std::string val = v; while (!val.empty() && (val.back() == ' ' || val.back() == '\t')) val.pop_back();
        if (!strcmp(k, "mode")) g_ws.borderless = val == "borderless";
        else if (!strcmp(k, "maximized")) g_ws.maximized = val == "on" || val == "1";
        else if (!strcmp(k, "pause_on_focus_loss")) g_ws.pause_focus = !(val == "off" || val == "0");
        else if (!strcmp(k, "position") && sscanf(val.c_str(), "%d,%d", &px, &py) == 2) { g_ws.x = px; g_ws.y = py; g_ws.has_pos = true; }
        else if (!strcmp(k, "size") && sscanf(val.c_str(), "%dx%d%n", &px, &py, &n) == 2 && px >= 320 && py >= 180 && px <= 7680 && py <= 4320) { g_ws.cw = px; g_ws.ch = py; }
    }
    fclose(f); g_ws_loaded = g_ws;
    slog("G10.1 window: %s read: mode=%s position=%s%d,%d size=%dx%d maximized=%d pause_on_focus_loss=%d", g_win_ini.c_str(),
         g_ws.borderless ? "borderless" : "windowed", g_ws.has_pos ? "" : "(default) ", g_ws.x, g_ws.y, g_ws.cw, g_ws.ch, (int)g_ws.maximized, (int)g_ws.pause_focus);
}
static bool ws_same(const WinState& a, const WinState& b) {
    return a.borderless == b.borderless && a.maximized == b.maximized && a.pause_focus == b.pause_focus && a.x == b.x && a.y == b.y && a.cw == b.cw && a.ch == b.ch;
}
static void ws_capture() {   // current state of the window (windowed values kept while borderless)
    HWND h = g_win.hwnd; if (!h) return;
    WINDOWPLACEMENT wp{}; wp.length = sizeof wp;
    if (g_borderless) wp = g_windowed_wp; else GetWindowPlacement(h, &wp);
    RECT r = wp.rcNormalPosition, a{0, 0, 0, 0};
    {   // rcNormalPosition is in workspace coordinates (relative to the work area): back to screen coordinates
        MONITORINFO mi{}; mi.cbSize = sizeof mi; GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &mi);
        OffsetRect(&r, mi.rcWork.left - mi.rcMonitor.left, mi.rcWork.top - mi.rcMonitor.top);
    }
    AdjustWindowRectExForDpi(&a, WS_OVERLAPPEDWINDOW, FALSE, 0, GetDpiForWindow(h));   // frame thickness at the window DPI
    g_ws.borderless = g_borderless;
    g_ws.maximized = wp.showCmd == SW_SHOWMAXIMIZED || (wp.showCmd == SW_SHOWMINIMIZED && (wp.flags & WPF_RESTORETOMAXIMIZED));
    g_ws.x = r.left; g_ws.y = r.top; g_ws.cw = (r.right - r.left) - (a.right - a.left); g_ws.ch = (r.bottom - r.top) - (a.bottom - a.top);
}
void platform_save_window_state() {   // main thread, at exit, before the window is destroyed
    if (!g_win.hwnd) return;
    ws_capture();
#ifdef G104B
    if (g104b_cli_size_override) {
        slog("G10.4b window: --size override active; startup.ini [window] left untouched");
    } else if (!ws_same(g_ws, g_ws_loaded)) {
        const std::string& path = g91_startup_ini_path();
        std::vector<std::string> out;
        FILE* f = fopen(path.c_str(), "rb");
        if (f) {
            bool in_win = false; char line[512];
            while (fgets(line, sizeof line, f)) {
                std::string s(line);
                while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
                std::string t = s; size_t b = t.find_first_not_of(" \t");
                t = (b == std::string::npos) ? "" : t.substr(b);
                if (!t.empty() && t[0] == '[') { in_win = (t == "[window]"); if (in_win) continue; }
                if (in_win) continue;
                out.push_back(s);
            }
            fclose(f);
        }
        while (!out.empty() && out.back().empty()) out.pop_back();
        if (!out.empty()) out.push_back("");
        char buf[128];
        out.push_back("[window]");
        snprintf(buf, sizeof buf, "width = %d", g_ws.cw); out.push_back(buf);
        snprintf(buf, sizeof buf, "height = %d", g_ws.ch); out.push_back(buf);
        snprintf(buf, sizeof buf, "x = %d", g_ws.x); out.push_back(buf);
        snprintf(buf, sizeof buf, "y = %d", g_ws.y); out.push_back(buf);
        snprintf(buf, sizeof buf, "mode = %s", g_ws.borderless ? "borderless" : "windowed"); out.push_back(buf);
        FILE* w = fopen(path.c_str(), "wb");
        if (w) {
            for (const auto& l : out) { fwrite(l.data(), 1, l.size(), w); fputc('\n', w); }
            fclose(w);
            slog("G10.4b window: saved [window] to %s (width=%d height=%d x=%d y=%d mode=%s)",
                 path.c_str(), g_ws.cw, g_ws.ch, g_ws.x, g_ws.y, g_ws.borderless ? "borderless" : "windowed");
        } else {
            slog("G10.4b window: FAILED to save [window] to %s", path.c_str());
        }
    } else {
        slog("G10.4b window: nothing changed; startup.ini [window] left as it was");
    }
    return;
#endif
    if (ws_same(g_ws, g_ws_loaded)) { slog("G10.1 window: nothing changed; %s %s", g_win_ini.c_str(), g_ws_file ? "left as it was" : "not created"); return; }
    FILE* f = fopen(g_win_ini.c_str(), "w"); if (!f) { slog("G10.1 window: cannot write %s", g_win_ini.c_str()); return; }
    fprintf(f, "# Noblemen loader - window (G10.1). Written when the window changed; delete this file for the defaults.\n[window]\n"
               "# windowed or borderless (Alt+Enter switches while playing)\nmode = %s\n"
               "# windowed position (screen pixels) and client size; the game picture keeps graphics.ini window_size and is stretched\n"
               "position = %d,%d\nsize = %dx%d\nmaximized = %s\n"
               "# on = a battle with the hero under control pauses when the window loses the focus\npause_on_focus_loss = %s\n",
            g_ws.borderless ? "borderless" : "windowed", g_ws.x, g_ws.y, g_ws.cw, g_ws.ch, g_ws.maximized ? "on" : "off", g_ws.pause_focus ? "on" : "off");
    fclose(f);
    slog("G10.1 window: %s %s (mode=%s position=%d,%d size=%dx%d maximized=%d)", g_win_ini.c_str(), g_ws_file ? "updated" : "CREATED",
         g_ws.borderless ? "borderless" : "windowed", g_ws.x, g_ws.y, g_ws.cw, g_ws.ch, (int)g_ws.maximized);
}
static RECT monitor_rect(HWND h, bool work) {
    MONITORINFO mi{}; mi.cbSize = sizeof mi; GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi);
    return work ? mi.rcWork : mi.rcMonitor;
}
static void set_borderless(bool on, const char* why) {
    HWND h = g_win.hwnd; if (!h || on == g_borderless) return;
    if (on) {
        g_windowed_wp.length = sizeof g_windowed_wp; GetWindowPlacement(h, &g_windowed_wp);
#ifdef G104B
        client_size(&g104b_win_save_w, &g104b_win_save_h);
        if (g104b_win_save_w < 320 || g104b_win_save_h < 180) { g104b_win_save_w = g_game_w; g104b_win_save_h = g_game_h; }
#endif
        RECT m = monitor_rect(h, false);
        SetWindowLongPtrW(h, GWL_STYLE, kStyleBorderless);
        SetWindowPos(h, HWND_TOP, m.left, m.top, m.right - m.left, m.bottom - m.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        g_borderless = true;
#ifdef G104B
        int mw = (int)(m.right - m.left), mh = (int)(m.bottom - m.top);
        g104b_req_surface_resize(mw, mh);
#ifdef G104C
        g104c_seq.fetch_add(1, std::memory_order_release);
#endif
        slog("G10.4b window: BORDERLESS native %dx%d at %ld,%ld (%s) -> surface resize queued (saved windowed %dx%d)",
             mw, mh, m.left, m.top, why, g104b_win_save_w, g104b_win_save_h);
#else
        const double ga = (double)g_game_w / g_game_h, ma = (double)(m.right - m.left) / (m.bottom - m.top);
        slog("G10.1 window: BORDERLESS full screen %ldx%ld at %ld,%ld (%s); game picture %dx%d stretched%s", m.right - m.left, m.bottom - m.top, m.left, m.top, why,
             g_game_w, g_game_h, fabs(ga - ma) > 0.01 ? " (aspect differs from the monitor: the picture is distorted)" : "");
#endif
    } else {
        SetWindowLongPtrW(h, GWL_STYLE, kStyleWindowed);
        SetWindowPlacement(h, &g_windowed_wp);
        SetWindowPos(h, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        g_borderless = false;
        int cw, ch; client_size(&cw, &ch);
#ifdef G104B
        int tw = g104b_win_save_w >= 320 ? g104b_win_save_w : cw;
        int th = g104b_win_save_h >= 180 ? g104b_win_save_h : ch;
        g104b_req_surface_resize(tw, th);
#ifdef G104C
        g104c_seq.fetch_add(1, std::memory_order_release);
#endif
        slog("G10.4b window: WINDOWED again, client %dx%d (%s) -> surface resize %dx%d queued", cw, ch, why, tw, th);
#else
        slog("G10.1 window: WINDOWED again, client %dx%d (%s)", cw, ch, why);
#endif
    }
}
static void keep_aspect(RECT* r, WPARAM edge) {   // WM_SIZING: the client keeps the game aspect while a border is dragged
    HWND h = g_win.hwnd; RECT a{0, 0, 0, 0}; AdjustWindowRectExForDpi(&a, (DWORD)GetWindowLongPtrW(h, GWL_STYLE), FALSE, 0, GetDpiForWindow(h));
    int fw = a.right - a.left, fh = a.bottom - a.top, cw = (r->right - r->left) - fw, ch = (r->bottom - r->top) - fh;
    if (edge == WMSZ_TOP || edge == WMSZ_BOTTOM) cw = ch * g_game_w / g_game_h; else ch = cw * g_game_h / g_game_w;
    if (edge == WMSZ_LEFT || edge == WMSZ_TOPLEFT || edge == WMSZ_BOTTOMLEFT) r->left = r->right - cw - fw; else r->right = r->left + cw + fw;
    if (edge == WMSZ_TOP || edge == WMSZ_TOPLEFT || edge == WMSZ_TOPRIGHT) r->top = r->bottom - ch - fh; else r->bottom = r->top + ch + fh;
}
static void fit_maximized(MINMAXINFO* mm) {   // maximize: the largest client of the game aspect inside the work area, centred
    // A maximized window keeps its title bar on the screen; only the sizing border (b) goes outside the work area.
    HWND h = g_win.hwnd; RECT w = monitor_rect(h, true), m = monitor_rect(h, false);
    RECT a{0, 0, 0, 0}; AdjustWindowRectExForDpi(&a, WS_OVERLAPPEDWINDOW, FALSE, 0, GetDpiForWindow(h));
    const int b = a.right, cap = -a.top - b;   // border thickness, title bar height
    int aw = w.right - w.left, ah = (w.bottom - w.top) - cap;
    int cw = aw, ch = cw * g_game_h / g_game_w; if (ch > ah) { ch = ah; cw = ch * g_game_w / g_game_h; }
    mm->ptMaxSize = {cw + 2 * b, ch + cap + 2 * b};
    mm->ptMaxPosition = {w.left - m.left + (aw - cw) / 2 - b, w.top - m.top + (ah - ch) / 2 - b};
}
int platform_take_life_request() { return g_life_req.exchange(0); }   // Android UI thread (loader.cpp)
bool platform_minimized() { return g_minimized.load(); }
static void on_size_event(WPARAM w) {
    if (w == SIZE_MINIMIZED && !g_minimized) {
        g_minimized = true; g_life_req.store(1); slog("G10.1 lifecycle: window MINIMIZED -> focus lost, onPause, onStop requested");
    } else if ((w == SIZE_RESTORED || w == SIZE_MAXIMIZED) && g_minimized) {
        g_minimized = false; g_life_req.store(2); slog("G10.1 lifecycle: window RESTORED -> onStart, onResume, focus gained requested");
    }
}
static void on_focus_lost() {   // window deactivated (Alt+Tab, another window, minimize)
    if (!g_ws.pause_focus) return;
    if (!tps_context_fresh() || g_command_mode.load(std::memory_order_relaxed)) {   // menus, offers, ads, pause, map, tactical mode: nothing
        if (g_focus_pause_skipped++ < 50) slog("G10.1 focus lost: no pause (no hero under control: menu, offer, pause, map or tactical mode)");
        return;
    }
    queue_cmd(GC_PAUSE); ++g_focus_pauses;
    slog("G10.1 focus lost: battle PAUSE requested (the game's pause button, as Esc); the game stays paused until the player resumes");
}
// test-only window commands from --cmd-file (loader.cpp): resize, maximize, minimize, restore, Alt+Enter, move
void platform_test_window(const std::string& c, int a, int b) {
    HWND h = g_win.hwnd; if (!h) return;
    if (c == "winsize") { RECT r{0, 0, a, b}; AdjustWindowRectExForDpi(&r, (DWORD)GetWindowLongPtrW(h, GWL_STYLE), FALSE, 0, GetDpiForWindow(h));
                          SetWindowPos(h, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER); }
    else if (c == "winmove") SetWindowPos(h, nullptr, a, b, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    else if (c == "maximize") ShowWindow(h, SW_MAXIMIZE);
    else if (c == "minimize") ShowWindow(h, SW_MINIMIZE);
    else if (c == "restore") { ShowWindow(h, SW_RESTORE); SetForegroundWindow(h); }
    else if (c == "altenter") set_borderless(!g_borderless, "Alt+Enter (script)");
    int cw, ch; client_size(&cw, &ch); RECT wr; GetWindowRect(h, &wr);
    slog("G10.1 test %s -> window %ld,%ld %ldx%ld, client %dx%d, minimized=%d zoomed=%d borderless=%d", c.c_str(), wr.left, wr.top, wr.right - wr.left, wr.bottom - wr.top,
         cw, ch, (int)IsIconic(h), (int)IsZoomed(h), (int)g_borderless);
}
void platform_g101_stats() { slog("G10.1 stats: focus pauses requested=%lld, focus losses without pause=%lld", g_focus_pauses, g_focus_pause_skipped); }
#ifdef G104C
static void g104c_save_window_ini_now() {
    if (!g_win.hwnd) return;
    if (g104b_cli_size_override) {
        slog("G10.4c window: --size override active; startup.ini [window] left untouched");
        return;
    }
    ws_capture();
    if (!g_borderless) { g_ws.cw = g_game_w; g_ws.ch = g_game_h; }
    else { g_ws.cw = g104b_win_save_w >= 640 ? g104b_win_save_w : g_ws.cw; g_ws.ch = g104b_win_save_h >= 360 ? g104b_win_save_h : g_ws.ch; }
    const std::string& path = g91_startup_ini_path();
    std::vector<std::string> out;
    FILE* f = fopen(path.c_str(), "rb");
    if (f) {
        bool in_win = false; char line[512];
        while (fgets(line, sizeof line, f)) {
            std::string s(line);
            while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
            std::string t = s; size_t b = t.find_first_not_of(" \t");
            t = (b == std::string::npos) ? "" : t.substr(b);
            if (!t.empty() && t[0] == '[') { in_win = (t == "[window]"); if (in_win) continue; }
            if (in_win) continue;
            out.push_back(s);
        }
        fclose(f);
    }
    while (!out.empty() && out.back().empty()) out.pop_back();
    if (!out.empty()) out.push_back("");
    char buf[128];
    out.push_back("[window]");
    snprintf(buf, sizeof buf, "width = %d", g_ws.cw); out.push_back(buf);
    snprintf(buf, sizeof buf, "height = %d", g_ws.ch); out.push_back(buf);
    snprintf(buf, sizeof buf, "x = %d", g_ws.x); out.push_back(buf);
    snprintf(buf, sizeof buf, "y = %d", g_ws.y); out.push_back(buf);
    snprintf(buf, sizeof buf, "mode = %s", g_ws.borderless ? "borderless" : "windowed"); out.push_back(buf);
    FILE* w = fopen(path.c_str(), "wb");
    if (w) {
        for (const auto& l : out) { fwrite(l.data(), 1, l.size(), w); fputc('\n', w); }
        fclose(w);
        g_ws_loaded = g_ws;
        slog("G10.4c window: committed [window] to %s (width=%d height=%d x=%d y=%d mode=%s)",
             path.c_str(), g_ws.cw, g_ws.ch, g_ws.x, g_ws.y, g_ws.borderless ? "borderless" : "windowed");
    } else {
        slog("G10.4c window: FAILED to save [window] to %s", path.c_str());
    }
}
void platform_g104c_list(std::vector<G104cMode>& out) {
    out.clear();
    HWND h = g_win.hwnd;
    HMONITOR mon = h ? MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST) : MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFOEXW mi{}; mi.cbSize = sizeof mi;
    if (!GetMonitorInfoW(mon, &mi)) { out.push_back({1280, 720, true}); return; }
    int mw = (int)(mi.rcMonitor.right - mi.rcMonitor.left);
    int mh = (int)(mi.rcMonitor.bottom - mi.rcMonitor.top);
    UINT dpi = h ? GetDpiForWindow(h) : GetDpiForSystem();
    RECT adj{0, 0, 0, 0}; AdjustWindowRectExForDpi(&adj, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);
    int aw = (int)(mi.rcWork.right - mi.rcWork.left) - (int)(adj.right - adj.left);
    int ah = (int)(mi.rcWork.bottom - mi.rcWork.top) - (int)(adj.bottom - adj.top);
    auto add_unique = [&](int w, int h, bool nat) {
        for (auto& e : out) { if (e.w == w && e.h == h) { if (nat) e.is_native = true; return; } }
        out.push_back({w, h, nat});
    };
    DEVMODEW dm{}; dm.dmSize = sizeof dm;
    for (DWORD i = 0; EnumDisplaySettingsW(mi.szDevice, i, &dm); ++i) {
        int dw = (int)dm.dmPelsWidth, dh = (int)dm.dmPelsHeight;
        if (dw >= 1024 && dh >= 600 && dw <= aw && dh <= ah) add_unique(dw, dh, dw == mw && dh == mh);
    }
    static const int kCommon169[][2] = {{1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3840, 2160}};
    for (auto& c : kCommon169) {
        if (c[0] <= aw && c[1] <= ah) add_unique(c[0], c[1], c[0] == mw && c[1] == mh);
    }
    add_unique(mw, mh, true);
    std::sort(out.begin(), out.end(), [](const G104cMode& a, const G104cMode& b) {
        return a.w != b.w ? a.w < b.w : a.h < b.h;
    });
}
G104cState platform_g104c_state() {
    HWND h = g_win.hwnd;
    RECT mr = h ? monitor_rect(h, false) : RECT{0, 0, 1920, 1080};
    return G104cState{g_game_w, g_game_h, g_borderless, (int)(mr.right - mr.left), (int)(mr.bottom - mr.top),
                      g104c_seq.load(std::memory_order_acquire)};
}
void platform_g104c_apply(int w, int h, bool borderless) {
    HWND hw = g_win.hwnd; if (!hw) return;
    {
        std::lock_guard<std::mutex> lk(g104c_mx);
        if (!g104c_has_prev) {
            RECT wr{}; GetWindowRect(hw, &wr);
            g104c_prev_w = g_borderless ? (g104b_win_save_w >= 640 ? g104b_win_save_w : g_game_w) : g_game_w;
            g104c_prev_h = g_borderless ? (g104b_win_save_h >= 360 ? g104b_win_save_h : g_game_h) : g_game_h;
            g104c_prev_x = wr.left; g104c_prev_y = wr.top;
            g104c_prev_bl = g_borderless;
            g104c_has_prev = true;
        }
        g104c_req = {true, w, h, borderless, false, 0, 0};
    }
    PostMessageA(hw, WM_G104C_APPLY, 0, 0);
}
void platform_g104c_revert() {
    HWND hw = g_win.hwnd; if (!hw) return;
    {
        std::lock_guard<std::mutex> lk(g104c_mx);
        if (!g104c_has_prev) return;
        g104c_req = {true, g104c_prev_w, g104c_prev_h, g104c_prev_bl, true, g104c_prev_x, g104c_prev_y};
        g104c_has_prev = false;
    }
    PostMessageA(hw, WM_G104C_APPLY, 0, 0);
}
void platform_g104c_commit() {
    HWND hw = g_win.hwnd; if (!hw) return;
    { std::lock_guard<std::mutex> lk(g104c_mx); g104c_has_prev = false; }
    PostMessageA(hw, WM_G104C_APPLY, 1, 0);
}
static void g104c_handle_apply_msg(HWND h, WPARAM wParam) {
    if (wParam == 1) { g104c_save_window_ini_now(); return; }
    decltype(g104c_req) req{};
    {
        std::lock_guard<std::mutex> lk(g104c_mx);
        if (!g104c_req.pending) return;
        req = g104c_req; g104c_req.pending = false;
    }
    const char* tag = req.is_revert ? "revert" : "apply";
    if (req.borderless) {
        if (!g_borderless) set_borderless(true, req.is_revert ? "G10.4c revert" : "G10.4c menu");
        else {
            RECT m = monitor_rect(h, false);
            int mw = (int)(m.right - m.left), mh = (int)(m.bottom - m.top);
            g104b_req_surface_resize(mw, mh);
            g104c_seq.fetch_add(1, std::memory_order_release);
        }
        slog("G10.4c display %s: mode=borderless (monitor native)", tag);
    } else {
        if (g_borderless) {
            SetWindowLongPtrW(h, GWL_STYLE, kStyleWindowed);
            g_borderless = false;
        }
        RECT wk = monitor_rect(h, true);
        UINT dpi = GetDpiForWindow(h);
        RECT adj{0, 0, 0, 0}; AdjustWindowRectExForDpi(&adj, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);
        int fw_extra = (int)(adj.right - adj.left), fh_extra = (int)(adj.bottom - adj.top);
        int max_cw = (int)(wk.right - wk.left) - fw_extra;
        int max_ch = (int)(wk.bottom - wk.top) - fh_extra;
        int win_cw = req.w, win_ch = req.h;
        if (win_cw > max_cw || win_ch > max_ch) {
            double sc = std::min((double)max_cw / (double)win_cw, (double)max_ch / (double)win_ch);
            win_cw = std::max(640, (int)llround(win_cw * sc));
            win_ch = std::max(360, (int)llround(win_ch * sc));
        }
        int fw = win_cw + fw_extra, fh = win_ch + fh_extra;
        int nx = req.is_revert ? req.rx : (int)wk.left + ((int)(wk.right - wk.left) - fw) / 2;
        int ny = req.is_revert ? req.ry : (int)wk.top + ((int)(wk.bottom - wk.top) - fh) / 2;
        if (nx < wk.left) nx = (int)wk.left;
        if (ny < wk.top) ny = (int)wk.top;
        SetWindowPos(h, nullptr, nx, ny, fw, fh, SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        g_windowed_wp.length = sizeof g_windowed_wp; GetWindowPlacement(h, &g_windowed_wp);
        g104b_win_save_w = req.w; g104b_win_save_h = req.h;
        g104b_req_surface_resize(req.w, req.h);
        g104c_seq.fetch_add(1, std::memory_order_release);
        slog("G10.4c display %s: mode=windowed game=%dx%d client=%dx%d at (%d,%d)", tag, req.w, req.h, win_cw, win_ch, nx, ny);
    }
}
#endif
#endif

#ifdef G99J
// Maps a physical key/mouse code to Director Mode events using live g_bind[A_DIR_*].
// Returns true if the message was consumed by Director Mode.
static bool g99j_match_act(int a, int code) {
    std::lock_guard<std::mutex> lk(g_bind_text_mx);
    for (int k : g_bind[a]) if (k == code) return true;
    return false;
}
static bool g99j_dispatch_code(int code, bool down, bool is_repeat) {
    if (g99j_match_act(A_DIR_TOGGLE, code)) {
        if (down && !is_repeat) {
            const bool in_b = GetTickCount64() - g_battle_env_ms.load(std::memory_order_relaxed) < 300;
            if (g99f_active() || (g_pc_mode && in_b)) {
                if (!g99f_active()) release_held_inputs("director toggle");
                g99f_event(0, true);
            } else {
                slog("G9.9j toggle ignored in WndProc (pc=%d battle=%d)", (int)g_pc_mode, (int)in_b);
            }
        }
        return true;
    }
    if (!g99f_active()) return false;
    if (code == VK_ESCAPE) {
        if (down && !is_repeat) g99f_event(13, true);
        return true;
    }
    static const int kMap[][2] = {
        {A_DIR_PAUSE, 1}, {A_DIR_UP, 3}, {A_DIR_DOWN, 4}, {A_DIR_SPEED, 5},
        {A_DIR_FOV_IN, 6}, {A_DIR_FOV_OUT, 7}, {A_DIR_HUD, 8},
        {A_DIR_FWD, 9}, {A_DIR_BACK, 10}, {A_DIR_LEFT, 11}, {A_DIR_RIGHT, 12}
#ifdef G99K
        , {A_DIR_TGT_NEXT, 14}, {A_DIR_TGT_PREV, 15}, {A_DIR_CAM_MODE, 16}, {A_DIR_AUTOORB, 17}, {A_DIR_RELEASE, 18}
#endif
    };
    for (auto& m : kMap) {
        if (g99j_match_act(m[0], code)) {
            const bool is_move = (m[1] == 3 || m[1] == 4 || (m[1] >= 9 && m[1] <= 12));
            if (!down || is_move || !is_repeat) g99f_event(m[1], down);
            return true;
        }
    }
    return code != VK_F12;   // keep F12 screenshot working, block hero/gameplay actions while Director Mode is ON
}
#endif
static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    float x = (float)(short)LOWORD(l), y = (float)(short)HIWORD(l);
    const bool pc_hero = g_pc_mode && g_cursor_captured;   // PC mode with the hero under control: buttons are actions
#ifdef G101
    static bool s_alt_enter_up = false;
    if (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST && m != WM_MOUSEWHEEL && m != WM_MOUSEHWHEEL) client_to_game(&x, &y);   // window pixels -> game
    switch (m) {
#ifdef G104C
    case WM_G104C_APPLY: g104c_handle_apply_msg(h, w); return 0;
#endif
    case WM_SYSKEYDOWN:
        if (w == VK_RETURN && (l & (1 << 29))) { if (!(l & 0x40000000)) set_borderless(!g_borderless, "Alt+Enter"); s_alt_enter_up = true; return 0; }
        break;
    case WM_SYSKEYUP: case WM_KEYUP:
        if (w == VK_RETURN && s_alt_enter_up) { s_alt_enter_up = false; return 0; }   // the Enter of Alt+Enter never reaches the game
        break;
    case WM_SIZING: if (!g_borderless) keep_aspect((RECT*)l, w); return TRUE;
    case WM_GETMINMAXINFO: if (g_win.hwnd && !g_borderless) fit_maximized((MINMAXINFO*)l); return 0;
    case WM_DPICHANGED: {
        const RECT* r = (const RECT*)l;
        if (!g_borderless) SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        slog("G10.1 window: DPI changed to %u (monitor change)", (unsigned)HIWORD(w)); return 0; }
    case WM_SIZE: on_size_event(w); break;
    case WM_ACTIVATE: if (g_focus_fix && LOWORD(w) == WA_INACTIVE) {
#ifdef G96D3B
        g96d_cancel_capture("focus lost (WM_ACTIVATE)");
#endif
        on_focus_lost();
    } break;
    }
#endif
    switch (m) {
    case WM_INPUT: {
        RAWINPUT ri; UINT sz = sizeof ri;
        if (GetRawInputData((HRAWINPUT)l, RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER)) != (UINT)-1 && ri.header.dwType == RIM_TYPEMOUSE &&
            !(ri.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) && GetForegroundWindow() == h)
            on_mouse_delta((float)ri.data.mouse.lLastX, (float)ri.data.mouse.lLastY);
        return DefWindowProcA(h, m, w, l);
    }
    case WM_SPIKE_LOOK: on_mouse_delta((float)(int)w, (float)(int)l); return 0;
    case WM_ACTIVATE: if (!g_focus_fix) {   // --no-focus-fix: the G6.4 behaviour, kept for the A/B reproduction
            if (LOWORD(w) == WA_INACTIVE) { cursor_capture(false, "focus lost (Alt+Tab or another window)"); if (g_pc_mode) for (bool& d : g_key_down) d = false; }
            slog("G6.4 focus (no fix): WM_ACTIVATE %s -> keyboard focus on the window: %d", LOWORD(w) == WA_INACTIVE ? "inactive" : "active", (int)(GetFocus() == h));
            return 0;
        } else {   // G6.5: DefWindowProc gives the keyboard focus to the activated window (before G6.5 it never ran)
        LRESULT r = DefWindowProcA(h, m, w, l);
        if (LOWORD(w) == WA_INACTIVE) { cursor_capture(false, "focus lost (Alt+Tab or another window)"); release_held_inputs("window deactivated"); }
        else if (!HIWORD(w) && GetFocus() != h) SetFocus(h);
        slog("G6.5 focus: WM_ACTIVATE %s -> keyboard focus on the window: %d", LOWORD(w) == WA_INACTIVE ? "inactive" : LOWORD(w) == WA_CLICKACTIVE ? "click-active" : "active",
             (int)(GetFocus() == h));
        return r;
    }
    case WM_KILLFOCUS:
        if (!g_focus_fix) { slog("G6.4 focus (no fix): WM_KILLFOCUS"); return 0; }
        slog("G6.5 focus: WM_KILLFOCUS (keyboard focus lost)");
#ifdef G96D3B
        g96d_cancel_capture("keyboard focus lost (WM_KILLFOCUS)");
#endif
        release_held_inputs("keyboard focus lost"); discard_look_deltas();
        return 0;
    case WM_SETFOCUS:
        if (!g_focus_fix) { slog("G6.4 focus (no fix): WM_SETFOCUS"); return 0; }
        slog("G6.5 focus: WM_SETFOCUS (keyboard focus back; keys and buttons start clean)");
        g_kb_swallow_up = 0;
#ifdef G111
        if (g111_mmb_drag) { g111_mmb_drag = false; ReleaseCapture(); }
        g111_clear_held();
#endif
        discard_look_deltas();
        return 0;
    case WM_CAPTURECHANGED:
        if (g_fire_stall && (HWND)l != h) fire_stall_end("mouse capture lost", true);
        if (finger(F_MOUSE) && (HWND)l != h) { finger_up(F_MOUSE); slog("G6.5 focus: mouse capture lost, the tap finger is lifted"); }
        return 0;
    case WM_SIZE:
#ifdef G96D3B
        if (w == SIZE_MINIMIZED) g96d_cancel_capture("window minimized");
#endif
        if (w == SIZE_MINIMIZED) cursor_capture(false, "minimized"); return DefWindowProcA(h, m, w, l);
    case WM_SETCURSOR: if (g_cursor_captured && LOWORD(l) == HTCLIENT) { SetCursor(nullptr); return TRUE; } return DefWindowProcA(h, m, w, l);
#ifdef G95
    case WM_MOUSEWHEEL: {   // G9.5 probe: the game's own wheel event (src/g95.cpp), delivered on the game thread
#ifdef G96D3B
        if (g96d_capturing()) { g96d_capture_input(0, true, false); return 0; }
#endif
#ifdef G99F
        if (g99f_active()) { g99f_add_wheel(GET_WHEEL_DELTA_WPARAM(w)); return 0; }
#endif
#ifdef G111
        if (g_pc_mode && g_command_mode.load(std::memory_order_relaxed) && !g99b_options_open() && !g96d_panel_open() && !g104c_confirm_open()) {
            g111_on_wheel(GET_WHEEL_DELTA_WPARAM(w));
            return 0;
        }
#endif
        void g95_wheel_message(int, float, float, bool, bool);
#ifdef G95B
        bool g95_wheel_enabled(); if (!g95_wheel_enabled()) return DefWindowProcA(h, m, w, l);   // wheel = off: as today
#endif
        POINT p{(short)LOWORD(l), (short)HIWORD(l)}; ScreenToClient(h, &p); float gx = (float)p.x, gy = (float)p.y; client_to_game(&gx, &gy);
        const bool battle = GetTickCount64() - g_battle_env_ms.load(std::memory_order_relaxed) < 300;
        g95_wheel_message(GET_WHEEL_DELTA_WPARAM(w), gx, gy, g_pc_mode, battle); return 0; }
#endif
    case WM_LBUTTONDOWN:
#ifdef G173
#ifdef G175
        if (g99f_active()) { extern void g173_mouse(int, float, float); g173_mouse(1, x / g_game_w, y / g_game_h); SetCapture(h); g_g175_ldrag = true; return 0; }   // G17.5: click, then drag until released
#else
        if (g99f_active()) { extern void g173_mouse(int, float, float); g173_mouse(1, x / g_game_w, y / g_game_h); return 0; }   // G17.3: machinima buttons and picking
#endif
#endif
#ifdef G96D3B
        if (g96d_capturing()) { g_g96d_swallow_mouse |= 1; g96d_capture_input(0x10001, false, false); return 0; }
#endif
#ifdef G99J
        if (g99j_dispatch_code(0x10001, true, false)) return 0;
#elif defined(G99F)
        if (g99f_active()) return 0;
#endif
        if (pc_hero) { on_input_code(0x10001, true); return 0; } SetCapture(h); finger_down(F_MOUSE, x, y); return 0;
    case WM_LBUTTONUP:
#ifdef G175
        if (g_g175_ldrag) { g_g175_ldrag = false; ReleaseCapture(); extern void g173_mouse(int, float, float); g173_mouse(5, x / g_game_w, y / g_game_h); return 0; }
#endif
#ifdef G96D3B
        if (g_g96d_swallow_mouse & 1) { g_g96d_swallow_mouse &= ~1; return 0; }
#endif
#ifdef G99J
        if (g99j_dispatch_code(0x10001, false, false)) return 0;
#elif defined(G99F)
        if (g99f_active()) return 0;
#endif
        if (g_pc_mode && !finger(F_MOUSE)) { on_input_code(0x10001, false); return 0; }
        ReleaseCapture(); finger_move(F_MOUSE, x, y); finger_up(F_MOUSE); return 0;
    case WM_RBUTTONDOWN:
#ifdef G173
        if (g99f_active()) { extern void g173_mouse(int, float, float); g173_mouse(2, 0, 0); SetCapture(h); return 0; }   // G17.3: hold to look around
#endif
#ifdef G96D3B
        if (g96d_capturing()) { g_g96d_swallow_mouse |= 2; g96d_capture_input(0x10002, false, false); return 0; }
        if (g96d_panel_open()) { g96d_right_click(x, y); return 0; }
#endif
#ifdef G99J
        if (g99j_dispatch_code(0x10002, true, false)) return 0;
#elif defined(G99F)
        if (g99f_active()) return 0;
#endif
        if (pc_hero) on_input_code(0x10002, true); return 0;
    case WM_RBUTTONUP:
#ifdef G173
        { extern bool g173_look(); if (g173_look()) { extern void g173_mouse(int, float, float); g173_mouse(3, 0, 0); ReleaseCapture(); return 0; } }
#endif
#ifdef G96D3B
        if (g_g96d_swallow_mouse & 2) { g_g96d_swallow_mouse &= ~2; return 0; }
        if (g96d_panel_open()) return 0;
#endif
#ifdef G99J
        if (g99j_dispatch_code(0x10002, false, false)) return 0;
#elif defined(G99F)
        if (g99f_active()) return 0;
#endif
        on_input_code(0x10002, false); return 0;
    case WM_MBUTTONDOWN:
#ifdef G96D3B
        if (g96d_capturing()) { g_g96d_swallow_mouse |= 4; g96d_capture_input(0x10003, false, false); return 0; }
#endif
#ifdef G111
        if (g_pc_mode && g_command_mode.load(std::memory_order_relaxed) && !g99f_active() && !g99b_options_open() && !g96d_panel_open() && !g104c_confirm_open()) {
            g111_mmb_drag = true;
            g111_mmb_lx = (short)LOWORD(l);
            g111_mmb_ly = (short)HIWORD(l);
            SetCapture(h);
            return 0;
        }
#endif
#ifdef G99J
        if (g99j_dispatch_code(0x10003, true, false)) return 0;
#endif
        if (pc_hero) on_input_code(0x10003, true); return 0;
    case WM_MBUTTONUP:
#ifdef G96D3B
        if (g_g96d_swallow_mouse & 4) { g_g96d_swallow_mouse &= ~4; return 0; }
#endif
#ifdef G111
        if (g111_mmb_drag) {
            g111_mmb_drag = false;
            ReleaseCapture();
            return 0;
        }
#endif
#ifdef G99J
        if (g99j_dispatch_code(0x10003, false, false)) return 0;
#endif
        on_input_code(0x10003, false); return 0;
    case WM_MOUSEMOVE:
#ifdef G175
        if (g_g175_ldrag) { if (w & MK_LBUTTON) { extern void g173_mouse(int, float, float); g173_mouse(4, x / g_game_w, y / g_game_h); return 0; } g_g175_ldrag = false; }   // G17.5: the playhead follows the mouse
#endif
#ifdef G111
        if (g111_mmb_drag) {
            if (!(w & MK_MBUTTON)) {
                g111_mmb_drag = false;
                ReleaseCapture();
            } else {
                const int mx = (short)LOWORD(l), my = (short)HIWORD(l);
                const int dx = mx - g111_mmb_lx, dy = my - g111_mmb_ly;
                g111_mmb_lx = mx; g111_mmb_ly = my;
                if (dx != 0 || dy != 0) g111_add_rot_delta(dx, dy);
                return 0;
            }
        }
#endif
        if (finger(F_MOUSE) && (w & MK_LBUTTON)) finger_move(F_MOUSE, x, y); return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN:
        { static long long n = 0; if (!(l & 0x40000000) && n++ < 300) slog("G6.5 key message: %s vk=%s pc_mode=%d", m == WM_SYSKEYDOWN ? "SYSKEYDOWN" : "KEYDOWN", key_name((int)w).c_str(), (int)g_pc_mode); }
#ifdef G122C
        if (m == WM_SYSKEYDOWN) { extern void g122c_clear(const char*); g122c_clear("Alt"); }
#endif
        if ((w == VK_RETURN || w == VK_ESCAPE) && java_keyboard_key((int)w)) { g_kb_swallow_up = w; return 0; }  // the Android dialog has focus
        if (w == VK_TAB && (GetKeyState(VK_MENU) < 0 || (l & (1 << 29)))) return DefWindowProcA(h, m, w, l);   // Alt+Tab belongs to the system
#ifdef G104C
        if (g104c_confirm_open()) {
            if (w == VK_RETURN || w == VK_ESCAPE) {
                if (!(l & 0x40000000)) { g_g104c_swallow_vk = w; g104c_confirm_key(w == VK_RETURN); }
                return 0;
            }
            return 0;
        }
#endif
#ifdef G96D3B
        if (m == WM_SYSKEYDOWN && w == VK_F4) return DefWindowProcA(h, m, w, l);   // Alt+F4 never captured
        if (g96d_capturing()) {
            if (!(l & 0x40000000)) {
                const bool csfn = (w == VK_F9 || w == VK_F11 || w == VK_F12) && GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_SHIFT) < 0;
                g_g96d_swallow_vk = w;
                g96d_capture_input((int)w, false, csfn);
            }
            return 0;
        }
#if defined(G15_TRAILER) && defined(G156A)
        if (g156_open()) {   // G15.6a: scene picker; every key stays in it
            if (m == WM_KEYDOWN && !(l & 0x40000000)) {
                g_g96d_swallow_vk = w;
                if (w == VK_TAB) g156_key(GetKeyState(VK_SHIFT) < 0 ? -VK_TAB : VK_TAB);
                else if (w == VK_LEFT || w == VK_RIGHT || w == VK_UP || w == VK_DOWN || w == VK_SPACE || w == VK_RETURN || w == VK_ESCAPE) g156_key((int)w);
#ifdef G175
                else if (w == 'M') g156_key(4000);   // G17.5: M switches MACHINIMA on or off
#endif
            }
            return 0;
        }
#endif
        if (g96d_panel_open()) {
            if (w == VK_LEFT || w == VK_RIGHT || w == VK_UP || w == VK_DOWN) {
                if (!(l & 0x40000000)) g96d_nav_key((int)w);
                return 0;
            }
#ifdef G96D3C
            if (w == VK_ESCAPE) {
                if (!(l & 0x40000000)) g96d_esc_key();
                return 0;
            }
            return 0;
#else
            if (w != VK_ESCAPE) return 0;   // loader gameplay actions disabled while panel is open; Esc closes panel normally
#endif
        }
#endif
#ifdef G99B
        if (g99b_options_open() && (w == 'Q' || w == 'E')) {
            if (!(l & 0x40000000)) g99b_tab_step(w == 'Q' ? -1 : 1);
            return 0;
        }
#endif
#ifdef G111
        if (g_pc_mode && !g99f_active() && !g99b_options_open() && !g96d_panel_open() && !g104c_confirm_open()) {
            if (g_command_mode.load(std::memory_order_relaxed)) {
                if (w == 'W' || w == 'S' || w == 'A' || w == 'D') {
                    g111_set_wasd(w == 'W' ? 0 : w == 'S' ? 1 : w == 'A' ? 2 : 3, true);
                    return 0;
                }
                if (w == VK_SPACE || w == 'Z' || w == VK_OEM_COMMA || w == VK_OEM_PERIOD) {
                    if (!(l & 0x40000000)) g111_queue_action(w == VK_SPACE ? 1 : w == 'Z' ? 2 : w == VK_OEM_COMMA ? 3 : 4);
                    return 0;
                }
            }
            if (platform_in_battle()) {
                bool is_hud_key = false;
#ifdef G99J
                for (int k : g_bind[A_DIR_HUD]) if (k == (int)w) { is_hud_key = true; break; }
#else
                if (w == 'H') is_hud_key = true;
#endif
                if (is_hud_key) {
                    if (!(l & 0x40000000)) g111_toggle_hud();
                    return 0;
                }
            }
        }
#endif
#ifdef G122
        if (m == WM_KEYDOWN && g_pc_mode && !g99f_active()) {
            extern int g122_end_turn_vk();
            extern bool g122_strategic_ready();
            extern bool g122_on_worldmap();
            extern const char* g122_block_reason();
            extern void g122_request_end_turn();
            if ((int)w == g122_end_turn_vk() && !(GetKeyState(VK_MENU) & 0x8000)) {
                if (g99b_options_open() || g96d_panel_open() || g104c_confirm_open()) {
                    if (!(l & 0x40000000) && g122_on_worldmap())
                        slog("G12.2 End Turn BLOCKED (reason=%s)", g96d_panel_open() ? "pc_controls_open" : g104c_confirm_open() ? "display_confirm_open" : "options_open");
                } else if (g122_strategic_ready()) {
                    if (!(l & 0x40000000)) g122_request_end_turn();
                    else slog("G12.2 End Turn: auto-repeat ignored");
                    return 0;
                } else if (!(l & 0x40000000) && g122_on_worldmap()) {
                    slog("G12.2 End Turn BLOCKED (reason=%s)", g122_block_reason());
                }
            }
        }
#endif
#ifdef G122C
        if (m == WM_KEYDOWN && g_pc_mode && !g99f_active()) { extern bool g122c_key(int, bool, bool); if (g122c_key((int)w, true, (l & 0x40000000) != 0)) return 0; }
#endif
#ifdef G174
        if (w == VK_DELETE && m == WM_KEYDOWN && g99f_active() && !g99b_options_open() && !g96d_panel_open() && !g104c_confirm_open()) {
            extern void g171_key(int); if (!(l & 0x40000000)) g171_key((int)w);   // G17.4: DELETE removes the block chosen on the timeline
            return 0;
        }
#endif
#ifdef G173C
        if ((w == VK_F7 || w == VK_F9) && m == WM_KEYDOWN && g99f_active() && !g99b_options_open() && !g96d_panel_open() && !g104c_confirm_open()) {
            extern void g171_key(int); if (!(l & 0x40000000)) g171_key((int)w);   // G17.3c: F7 bar, markers and lines on/off; F9 clean picture
            return 0;
        }
#endif
#ifdef G178
        if (w == VK_F5 && m == WM_KEYDOWN && (g99f_active() || platform_in_battle()) && !g99b_options_open() && !g96d_panel_open() && !g104c_confirm_open()) {
            extern void g171_key(int); if (!(l & 0x40000000)) g171_key((int)w);   // G17.8b: hero FREE / ACTOR in MACHINIMA
            return 0;
        }
#endif
#ifdef G171
        if ((w == VK_F6 || w == VK_BACK) && m == WM_KEYDOWN && (g99f_active() || platform_in_battle()) && !g99b_options_open() && !g96d_panel_open() && !g104c_confirm_open()) {
            extern void g171_key(int); if (!(l & 0x40000000)) g171_key((int)w);   // G17.1: scene start/stop, restart
            return 0;
        }
#endif
#ifdef G99J
        if (g99j_dispatch_code((int)w, true, (l & 0x40000000) != 0)) return 0;
#elif defined(G99F)
        {
            const int da = g99f_match_dir_key((int)w);
            if (da == 0) {
                if (!(l & 0x40000000)) {
                    const bool in_b = GetTickCount64() - g_battle_env_ms.load(std::memory_order_relaxed) < 300;
                    if (g99f_active() || (g_pc_mode && in_b)) {
                        if (!g99f_active()) release_held_inputs("director toggle");
                        g99f_event(0, true);
                    } else {
                        slog("G9.9f toggle ignored in WndProc (pc=%d battle=%d)", (int)g_pc_mode, (int)in_b);
                    }
                }
                return 0;
            }
            if (g99f_active()) {
                if (w == VK_ESCAPE) { if (!(l & 0x40000000)) g99f_event(13, true); return 0; }
                if (da > 0) { if (!(l & 0x40000000)) g99f_event(da, true); return 0; }
                for (int k : g_bind[A_FWD])   if (k == (int)w) { g99f_event(9, true); return 0; }
                for (int k : g_bind[A_BACK])  if (k == (int)w) { g99f_event(10, true); return 0; }
                for (int k : g_bind[A_LEFT])  if (k == (int)w) { g99f_event(11, true); return 0; }
                for (int k : g_bind[A_RIGHT]) if (k == (int)w) { g99f_event(12, true); return 0; }
                if (w != VK_F12) return 0;   // keep F12 screenshot working, block hero actions
            }
        }
#endif
#ifdef G96
        if ((w == VK_F9 || w == VK_F11 || w == VK_F12) && GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_SHIFT) < 0) {   // G9.6 fixed combinations
            if (!(l & 0x40000000)) g96_request(w == VK_F9 ? 1 : w == VK_F12 ? 2 : 3);
            return 0;   // never reaches an action (F12 = screenshot)
        }
#endif
#ifdef G95B
        if (w == VK_PRIOR || w == VK_NEXT || w == VK_UP || w == VK_DOWN) {   // G9.5 option D: menu scrolling at the cursor (repeat allowed)
            void g95_key(int, float, float, bool, bool);
            POINT p; GetCursorPos(&p); ScreenToClient(h, &p); int cw, ch; client_size(&cw, &ch);
            float gx = (float)p.x, gy = (float)p.y; if (p.x < 0 || p.y < 0 || p.x >= cw || p.y >= ch) { gx = cw / 2.0f; gy = ch / 2.0f; }
            client_to_game(&gx, &gy);
            g95_key((int)w, gx, gy, g_pc_mode, GetTickCount64() - g_battle_env_ms.load(std::memory_order_relaxed) < 300);
        }
#endif
        if (!(l & 0x40000000)) on_input_code((int)w, true);                                                  // ignore auto-repeat
        if (w == VK_ESCAPE && !(g_pc_mode && is_bound(VK_ESCAPE))) push_key(0, 4);                           // AKEYCODE_BACK (touch mode)
        if (w == VK_RETURN) push_key(0, 66);                                                                  // AKEYCODE_ENTER
        if (m == WM_SYSKEYDOWN && w == VK_F4) return DefWindowProcA(h, m, w, l);
        return 0;
    case WM_KEYUP: case WM_SYSKEYUP:
#ifdef G122C
        { extern bool g122c_key(int, bool, bool); if (g122c_key((int)w, false, false)) return 0; }
#endif
#ifdef G104C
        if (g_g104c_swallow_vk && w == g_g104c_swallow_vk) { g_g104c_swallow_vk = 0; return 0; }
        if (g104c_confirm_open()) return 0;
#endif
#ifdef G96D3B
        if (g_g96d_swallow_vk && w == g_g96d_swallow_vk) { g_g96d_swallow_vk = 0; return 0; }
        if (g96d_capturing()) return 0;
#ifdef G96D3C
        if (g96d_panel_open()) return 0;
#else
        if (g96d_panel_open() && w != VK_ESCAPE) return 0;
#endif
#endif
#ifdef G99B
        if (g99b_options_open() && (w == 'Q' || w == 'E')) return 0;
#endif
#ifdef G111
        if (w == 'W' || w == 'S' || w == 'A' || w == 'D') {
            g111_set_wasd(w == 'W' ? 0 : w == 'S' ? 1 : w == 'A' ? 2 : 3, false);
            if (g_pc_mode && g_command_mode.load(std::memory_order_relaxed) && !g99f_active() && !g99b_options_open() && !g96d_panel_open() && !g104c_confirm_open()) return 0;
        }
        if (g_pc_mode && g_command_mode.load(std::memory_order_relaxed) && !g99f_active() && !g99b_options_open() && !g96d_panel_open() && !g104c_confirm_open()) {
            if (w == VK_SPACE || w == 'Z' || w == VK_OEM_COMMA || w == VK_OEM_PERIOD) return 0;
        }
#endif
#ifdef G99J
        if (g99j_dispatch_code((int)w, false, false)) return 0;
#elif defined(G99F)
        {
            const int da = g99f_match_dir_key((int)w);
            if (da == 0) return 0;
            if (g99f_active()) {
                if (w == VK_ESCAPE) return 0;
                if (da > 0) { g99f_event(da, false); return 0; }
                for (int k : g_bind[A_FWD])   if (k == (int)w) { g99f_event(9, false); return 0; }
                for (int k : g_bind[A_BACK])  if (k == (int)w) { g99f_event(10, false); return 0; }
                for (int k : g_bind[A_LEFT])  if (k == (int)w) { g99f_event(11, false); return 0; }
                for (int k : g_bind[A_RIGHT]) if (k == (int)w) { g99f_event(12, false); return 0; }
                if (w != VK_F12) return 0;
            }
        }
#endif
        if (g_kb_swallow_up && w == g_kb_swallow_up) { g_kb_swallow_up = 0; return 0; }
        on_input_code((int)w, false);
        if (w == VK_ESCAPE && !(g_pc_mode && is_bound(VK_ESCAPE))) push_key(1, 4);
        if (w == VK_RETURN) push_key(1, 66);
        return 0;
    case WM_CLOSE: slog("window close requested"); platform_release_cursor(); PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

// ------------------------------------------------------------------- EGL
extern "C" SYSV EGLBoolean sh_eglChooseConfig(EGLDisplay d, const EGLint* a, EGLConfig* c, EGLint s, EGLint* n) {
    std::string at; for (const EGLint* p = a; p && *p != 0x3038; p += 2) at += "0x" + std::to_string(p[0]) + "=" + std::to_string(p[1]) + " ";
    EGLBoolean r = p_eglChooseConfig(d, a, c, s, n);
    slog("eglChooseConfig(%s) -> %u, %d configs", at.c_str(), r, n ? *n : -1);
    return r;
}
extern "C" SYSV EGLSurface sh_eglCreateWindowSurface(EGLDisplay d, EGLConfig c, void* win, const EGLint* a) {
    void* native = win == &g_win ? (void*)g_win.hwnd : win;
    int cw, ch; client_size(&cw, &ch);
    std::vector<EGLint> at; for (const EGLint* p = a; p && *p != 0x3038; p += 2) { at.push_back(p[0]); at.push_back(p[1]); }
#ifdef G101
    // G10.1: always a fixed surface (the game buffers, or the game screen) stretched to the window, which can change size
    if (win == &g_win && (g_buf_w <= 0 || g_buf_h <= 0)) { g_buf_w = g_game_w; g_buf_h = g_game_h; }
    const bool fixed = win == &g_win && g_buf_w > 0 && g_buf_h > 0;
#else
    const bool fixed = win == &g_win && g_buf_w > 0 && g_buf_h > 0 && cw > 0 && ch > 0 && (g_buf_w != cw || g_buf_h != ch);
#endif
    if (fixed) for (EGLint v : {0x3201, 1, 0x3057, g_buf_w, 0x3056, g_buf_h}) at.push_back(v);   // EGL_FIXED_SIZE_ANGLE, WIDTH, HEIGHT: stretched on present
    at.push_back(0x3038);
    EGLSurface s = p_eglCreateWindowSurface(d, c, native, at.data());
    if (fixed && !s) { slog("G7.7 surface: fixed size %dx%d refused (egl error 0x%x); the surface follows the window", g_buf_w, g_buf_h, p_eglGetError()); s = p_eglCreateWindowSurface(d, c, native, a); g_surf_w = g_surf_h = 0; }
    else { g_surf_w = fixed ? g_buf_w : 0; g_surf_h = fixed ? g_buf_h : 0; }
    if (g_surf_w) slog("G7.7 surface: buffers %dx%d stretched to the %dx%d window", g_surf_w, g_surf_h, cw, ch);
    slog("eglCreateWindowSurface(window=%s) -> %p (egl error 0x%x)", win == &g_win ? "spike HWND" : "unknown", s, p_eglGetError());
#ifdef G104B
    if (win == &g_win && s) {
        g104b_egl_dpy = d; g104b_egl_cfg = c;
        g104b_engine_surf = s; g104b_active_surf = s;
    }
#endif
    return s;
}
#ifdef G104B
static EGLSurface g104b_map_surf(EGLSurface s) { return (s && s == g104b_engine_surf && g104b_active_surf) ? g104b_active_surf : s; }
extern "C" SYSV EGLBoolean g104b_eglMakeCurrent(EGLDisplay d, EGLSurface draw, EGLSurface read, EGLContext ctx) {
    if (ctx) g104b_egl_ctx = ctx;
    return p_eglMakeCurrent(d, g104b_map_surf(draw), g104b_map_surf(read), ctx);
}
extern "C" SYSV EGLBoolean g104b_eglQuerySurface(EGLDisplay d, EGLSurface s, EGLint attr, EGLint* val) {
    return p_eglQuerySurface(d, g104b_map_surf(s), attr, val);
}
extern "C" SYSV EGLBoolean g104b_eglDestroySurface(EGLDisplay d, EGLSurface s) {
    EGLSurface real = g104b_map_surf(s);
    if (s == g104b_engine_surf) { g104b_engine_surf = nullptr; g104b_active_surf = nullptr; }
    return p_eglDestroySurface(d, real);
}
#endif
extern "C" SYSV void* sh_eglGetProcAddress(const char* name) {
    void* r = nullptr;
    if (g_registry) { auto it = g_registry->find(name); if (it != g_registry->end()) r = it->second; }
    slog("eglGetProcAddress(%s) -> %s", name, r ? "SysV wrapper" : "NULL (no wrapper)");
    return r;
}
static void write_bmp(const std::string& path, int w, int h, const std::vector<uint8_t>& rgba) {
    FILE* f = fopen(path.c_str(), "wb"); if (!f) return;
    int row = (w * 3 + 3) & ~3; uint32_t size = 54 + row * h;
    uint8_t hdr[54] = {'B', 'M'}; memcpy(hdr + 2, &size, 4); uint32_t off = 54; memcpy(hdr + 10, &off, 4);
    uint32_t ih = 40; memcpy(hdr + 14, &ih, 4); memcpy(hdr + 18, &w, 4); memcpy(hdr + 22, &h, 4);
    uint16_t pl = 1, bpp = 24; memcpy(hdr + 26, &pl, 2); memcpy(hdr + 28, &bpp, 2);
    fwrite(hdr, 1, 54, f);
    std::vector<uint8_t> line(row, 0);
    for (int y = 0; y < h; ++y) {   // GL rows start at the bottom, as BMP expects
        for (int x = 0; x < w; ++x) { const uint8_t* p = &rgba[(y * w + x) * 4]; line[x * 3] = p[2]; line[x * 3 + 1] = p[1]; line[x * 3 + 2] = p[0]; }
        fwrite(line.data(), 1, row, f);
    }
    fclose(f);
}
static void acache_end_frame();   // G7.13
#ifdef G94E
void g94e_tick(long long frame);   // G9.4e (g94.cpp)
#endif
#ifdef G95
void g95_frame();   // G9.5 probe (g95.cpp)
#endif
extern "C" SYSV EGLBoolean sh_eglSwapBuffers(EGLDisplay d, EGLSurface s) {
    acache_end_frame();
    long long n = g_frames.fetch_add(1);
#ifdef G95
    g95_frame();   // G9.5 probe: pending wheel turns -> game input queue (game thread)
#endif
#ifdef G96D3B
    g96d_frame();   // G9.6d 3b: process queued capture / right-click / focus nav on game thread
#endif
    if (n == 0) slog("POINT REACHED: first frame presented (eglSwapBuffers)");
    if (n == 59 || n == 599) slog("frames presented: %lld", n + 1);
#ifdef G94E
    if (n % 600 == 0) g94e_tick(n);   // G9.4e: gift texture still valid? (render thread)
#endif
    if (g_shot_request.exchange(0)) {
        int w, h; client_size(&w, &h);
        if (g_surf_w) { w = g_surf_w; h = g_surf_h; }               // G7.7: the back buffer, not the window
        GLint prev = 0; p_glGetIntegerv(0x8CAA, &prev);            // GL_READ_FRAMEBUFFER_BINDING
        p_glBindFramebuffer(0x8CA8, 0);                             // GL_READ_FRAMEBUFFER
        std::vector<uint8_t> px((size_t)w * h * 4);
        p_glPixelStorei(0x0D05, 4);                                 // GL_PACK_ALIGNMENT
        p_glReadPixels(0, 0, w, h, 0x1908, 0x1401, px.data());     // RGBA, UNSIGNED_BYTE
        p_glBindFramebuffer(0x8CA8, (GLuint)prev);
        char name[256]; snprintf(name, sizeof name, "%s/shot-%02d-frame%lld.bmp", g_shot_dir.c_str(), g_shot_index.fetch_add(1), n);
        write_bmp(name, w, h, px);
        slog("screenshot %s (%dx%d)", name, w, h);
    }
#ifdef G104B
    EGLBoolean swap_ok = p_eglSwapBuffers(d, g104b_map_surf(s));
    int tw = 0, th = 0; bool do_rsz = false;
    {
        std::lock_guard<std::mutex> lk(g104b_rsz_mx);
        if (g104b_rsz_pending) { tw = g104b_rsz_w; th = g104b_rsz_h; g104b_rsz_pending = false; do_rsz = true; }
    }
    if (do_rsz && g104b_egl_dpy && g104b_egl_cfg && g104b_egl_ctx && g104b_active_surf && (tw != g_game_w || th != g_game_h)) {
        double sx = (g_game_w > 0 && g_buf_w > 0) ? (double)g_buf_w / (double)g_game_w : 1.0;
        double sy = (g_game_h > 0 && g_buf_h > 0) ? (double)g_buf_h / (double)g_game_h : 1.0;
        if (sx < 0.25 || sx > 1.01) sx = 1.0;
        if (sy < 0.25 || sy > 1.01) sy = 1.0;
        int nbw = std::max(320, (int)llround(tw * sx));
        int nbh = std::max(180, (int)llround(th * sy));
        p_eglMakeCurrent(d, nullptr, nullptr, nullptr);
        p_eglDestroySurface(d, g104b_active_surf);
        EGLint at[] = {0x3201, 1, 0x3057, nbw, 0x3056, nbh, 0x3038};
        EGLSurface ns = p_eglCreateWindowSurface(d, g104b_egl_cfg, (void*)g_win.hwnd, at);
        if (ns && p_eglMakeCurrent(d, ns, ns, g104b_egl_ctx)) {
            g104b_active_surf = ns;
            g_game_w = tw; g_game_h = th;
            g_buf_w = g_surf_w = nbw; g_buf_h = g_surf_h = nbh;
            if (p_glViewport) p_glViewport(0, 0, nbw, nbh);
            if (g104b_queue_resize_fn) g104b_queue_resize_fn(tw, th);
#ifdef G104C
            g104c_seq.fetch_add(1, std::memory_order_release);
#endif
            long long rc = g104b_surf_recreates.fetch_add(1) + 1;
            slog("G10.4b surface resized: game=%dx%d buf=%dx%d (scale %.2fx%.2f, EGLContext preserved, recreates=%lld)",
                 tw, th, nbw, nbh, sx, sy, rc);
        } else {
            slog("G10.4b surface resize FAILED (%dx%d, egl err 0x%x)", nbw, nbh, p_eglGetError());
        }
    }
    return swap_ok;
#else
    return p_eglSwapBuffers(d, s);
#endif
}

// ------------------------------------------------------- GL: info / shaders
static const char* kAstcExt = "GL_KHR_texture_compression_astc_ldr";
static std::string g_ext_cache;
static GLint g_real_ext_count = -1;
static bool g_native_astc = false;
static bool g_has_fetch = false;   // G7.11
static void ext_init() {
    if (g_real_ext_count >= 0) return;
    p_glGetIntegerv(0x821D, &g_real_ext_count);                     // GL_NUM_EXTENSIONS
    const char* e = (const char*)p_glGetString(0x1F03);
    g_native_astc = e && strstr(e, kAstcExt);
    g_ext_cache = e ? e : "";
    if (!g_native_astc) g_ext_cache += std::string(" ") + kAstcExt;
    slog("GL_VENDOR=%s | GL_RENDERER=%s | GL_VERSION=%s", (const char*)p_glGetString(0x1F00), (const char*)p_glGetString(0x1F01), (const char*)p_glGetString(0x1F02));
    slog("ANGLE native ASTC: %s; %d extensions%s", g_native_astc ? "yes" : "no", g_real_ext_count,
         g_native_astc ? "" : "; ASTC is advertised and decompressed on upload");
    g_has_fetch = e && strstr(e, "GL_EXT_shader_framebuffer_fetch");
    slog("ANGLE has GL_EXT_shader_framebuffer_fetch: %s", g_has_fetch ? "yes" : "no");
}
extern "C" SYSV const GLubyte* sh_glGetString(GLenum n) { if (n == 0x1F03) { ext_init(); return (const GLubyte*)g_ext_cache.c_str(); } return p_glGetString(n); }
extern "C" SYSV const GLubyte* sh_glGetStringi(GLenum n, GLuint i) {
    if (n == 0x1F03) { ext_init(); if (!g_native_astc && (GLint)i == g_real_ext_count) return (const GLubyte*)kAstcExt; }
    return p_glGetStringi(n, i);
}
extern "C" SYSV void sh_glGetIntegerv(GLenum p, GLint* v) {
    p_glGetIntegerv(p, v);
    if (p == 0x821D) { ext_init(); if (!g_native_astc) *v = g_real_ext_count + 1; }
}
extern "C" SYSV void sh_glGetProgramiv(GLuint p, GLenum pn, GLint* v) { p_glGetProgramiv(p, pn, v); }
extern "C" SYSV void sh_glShaderSource(GLuint s, GLsizei c, const GLchar* const* str, const GLint* len) { p_glShaderSource(s, c, str, len); }
static std::atomic<int> g_shader_fail{0}, g_shader_ok{0}, g_link_fail{0}, g_link_ok{0};
extern "C" SYSV void sh_glCompileShader(GLuint s) {
    p_glCompileShader(s);
    GLint ok = 0; p_glGetShaderiv(s, 0x8B81, &ok);                   // GL_COMPILE_STATUS
    if (ok) { g_shader_ok++; return; }
    if (g_shader_fail++ < 12) { char log[1024] = {0}; p_glGetShaderInfoLog(s, sizeof log, nullptr, log); slog("shader compile FAILED: %s", log); }
}
// ------------------------------------------------- G7.11 scene depth copy
// Deferred lighting without framebuffer fetch: every light samples the depth texture that is attached to the framebuffer it draws to
// (undefined in GL; on ANGLE/D3D11 the read is empty). Those draws sample a copy of it instead. One copy per content, not per frame.
namespace dcopy {
struct Tex { GLenum fmt = 0, fo = 0, ty = 0; int w = 0, h = 0; bool storage = false; };
struct Smp { GLint loc; int unit; };
static std::unordered_map<GLuint, Tex> tex;                  // depth textures only
static std::unordered_map<GLuint, GLuint> fbo_depth;         // framebuffer -> depth texture
static std::unordered_map<GLuint, std::vector<Smp>> prog;    // sampler2D uniforms, filled at link
static std::vector<Smp>* cur = nullptr;
static GLuint bound[64] = {}, unit = 0, draw_fb = 0, read_fb = 0, cur_depth = 0;
static bool mask = true, test = false, scissor = false;
static GLuint copy = 0, copy_fb = 0, src_fb = 0, src = 0;
static Tex cfg;
static bool valid = false, failed = false;
static const int* lighting = nullptr;
static long long copies = 0, reads = 0;
static bool depth_fmt(GLenum x) { return x == 0x1902 || x == 0x81A5 || x == 0x81A6 || x == 0x8CAC || x == 0x88F0 || x == 0x8CAD || x == 0x84F9; }
static bool packed(GLenum x) { return x == 0x88F0 || x == 0x8CAD || x == 0x84F9; }
static void set_depth() { auto it = fbo_depth.find(draw_fb); cur_depth = draw_fb && it != fbo_depth.end() ? it->second : 0; }
static void written(GLuint t) { if (t && t == src) valid = false; }
static void on_draw() { if (mask && test) written(cur_depth); }
static void learn(GLuint p) {
    auto& v = prog[p]; v.clear(); GLint n = 0; p_glGetProgramiv(p, 0x8B86, &n);   // GL_ACTIVE_UNIFORMS
    for (GLint i = 0; i < n; ++i) {
        char nm[128]; GLsizei l; GLint sz; GLenum ty = 0; p_glGetActiveUniform(p, i, sizeof nm, &l, &sz, &ty, nm);
        if (ty == 0x8B5E) { const GLint loc = p_glGetUniformLocation(p, nm); if (loc >= 0) v.push_back({loc, 0}); }   // GL_SAMPLER_2D
    }
}
static void context_lost() {   // the objects died with the context: nothing to delete
    if (copy) slog("G7.11 depth copy: context destroyed after %lld copies, %lld light draws; caches dropped", copies, reads);
    tex.clear(); fbo_depth.clear(); prog.clear(); cur = nullptr; memset(bound, 0, sizeof bound);
    unit = draw_fb = read_fb = cur_depth = copy = copy_fb = src_fb = src = 0; mask = true; test = scissor = valid = failed = false; cfg = {};
}
static void drop_copy() {   // another size or format: the old objects belong to the live context
    if (copy) { p_glDeleteTextures(1, &copy); p_glDeleteFramebuffers(1, &copy_fb); p_glDeleteFramebuffers(1, &src_fb); }
    copy = copy_fb = src_fb = src = 0; valid = failed = false;
}
static bool refresh(int u) {   // the copy ends bound at unit u; framebuffers and scissor end as the game left them
    const Tex x = tex[cur_depth];
    if (copy && (cfg.w != x.w || cfg.h != x.h || cfg.fmt != x.fmt || cfg.storage != x.storage)) {
        slog("G7.11 depth copy: source changed (%dx%d 0x%x -> %dx%d 0x%x), copy remade", cfg.w, cfg.h, cfg.fmt, x.w, x.h, x.fmt); drop_copy();
    }
    if (failed) return false;
    p_glActiveTexture(0x84C0 + u);
    if (valid && src == cur_depth) { p_glBindTexture(0x0DE1, copy); return true; }
    const bool first = !copy; GLenum before = 0;
    if (first) { GLenum q; for (int i = 0; i < 16 && (q = p_glGetError()); ++i) before = q; }
    if (scissor) p_glDisable(0x0C11);
    if (first) {
        p_glGenTextures(1, &copy); p_glGenFramebuffers(1, &copy_fb); p_glGenFramebuffers(1, &src_fb); cfg = x; src = 0;
        p_glBindTexture(0x0DE1, copy);
        if (x.storage) p_glTexStorage2D(0x0DE1, 1, x.fmt, x.w, x.h); else p_glTexImage2D(0x0DE1, 0, (GLint)x.fmt, x.w, x.h, 0, x.fo, x.ty, nullptr);
        for (GLenum k : {0x2801, 0x2800}) p_glTexParameteri(0x0DE1, k, 0x2600);   // NEAREST
        for (GLenum k : {0x2802, 0x2803}) p_glTexParameteri(0x0DE1, k, 0x812F);   // CLAMP_TO_EDGE
        p_glBindFramebuffer(0x8CA9, copy_fb); p_glFramebufferTexture2D(0x8CA9, packed(x.fmt) ? 0x821A : 0x8D00, 0x0DE1, copy, 0);
    } else p_glBindTexture(0x0DE1, copy);
    p_glBindFramebuffer(0x8CA8, src_fb);
    if (src != cur_depth) { p_glFramebufferTexture2D(0x8CA8, packed(x.fmt) ? 0x821A : 0x8D00, 0x0DE1, cur_depth, 0); src = cur_depth; }
    p_glBindFramebuffer(0x8CA9, copy_fb);
    p_glBlitFramebuffer(0, 0, x.w, x.h, 0, 0, x.w, x.h, 0x100, 0x2600);
    const GLenum e = first ? p_glGetError() : 0;
    p_glBindFramebuffer(0x8CA9, draw_fb); p_glBindFramebuffer(0x8CA8, read_fb);
    if (scissor) p_glEnable(0x0C11);
    if (first) slog("G7.11 depth copy: %dx%d format 0x%x, blit error 0x%x (pending error before it: 0x%x)", x.w, x.h, x.fmt, e, before);
    if (e) { slog("G7.11 depth copy: blit refused; the lights keep the old path"); failed = true; valid = false; return false; }
    valid = true; ++copies; return true;
}
}
void platform_set_lighting_system(const int* p) { dcopy::lighting = p; }
extern "C" SYSV EGLBoolean sh_eglDestroyContext(EGLDisplay d, EGLContext c) { dcopy::context_lost(); return p_eglDestroyContext(d, c); }
extern "C" SYSV void sh_glActiveTexture(GLenum t) { dcopy::unit = t - 0x84C0; p_glActiveTexture(t); }
extern "C" SYSV void sh_glBindTexture(GLenum t, GLuint x) { if (t == 0x0DE1 && dcopy::unit < 64) dcopy::bound[dcopy::unit] = x; p_glBindTexture(t, x); }
extern "C" SYSV void sh_glBindFramebuffer(GLenum t, GLuint f) {
    if (t != 0x8CA9) dcopy::read_fb = f;
    if (t != 0x8CA8) { dcopy::draw_fb = f; dcopy::set_depth(); }
    p_glBindFramebuffer(t, f);
}
extern "C" SYSV void sh_glFramebufferTexture2D(GLenum t, GLenum a, GLenum tt, GLuint x, GLint l) {
    if (a == 0x8D00 || a == 0x821A) {
        const GLuint f = t == 0x8CA8 ? dcopy::read_fb : dcopy::draw_fb;
        if (x && tt == 0x0DE1 && !l) dcopy::fbo_depth[f] = x; else dcopy::fbo_depth.erase(f);
        dcopy::set_depth();
    }
    p_glFramebufferTexture2D(t, a, tt, x, l);
}
extern "C" SYSV void sh_glDeleteFramebuffers(GLsizei n, const GLuint* b) {
    for (GLsizei i = 0; i < n; ++i) if (b[i]) { dcopy::fbo_depth.erase(b[i]); if (b[i] == dcopy::draw_fb) dcopy::draw_fb = 0; if (b[i] == dcopy::read_fb) dcopy::read_fb = 0; }
    dcopy::set_depth(); p_glDeleteFramebuffers(n, b);
}
extern "C" SYSV void sh_glDeleteTextures(GLsizei n, const GLuint* b) {
    for (GLsizei i = 0; i < n; ++i) if (b[i]) {
        if (b[i] == dcopy::src) { dcopy::src = 0; dcopy::valid = false; }
        dcopy::tex.erase(b[i]); for (GLuint& x : dcopy::bound) if (x == b[i]) x = 0;
        for (auto it = dcopy::fbo_depth.begin(); it != dcopy::fbo_depth.end();) it = it->second == b[i] ? dcopy::fbo_depth.erase(it) : std::next(it);
    }
    dcopy::set_depth(); p_glDeleteTextures(n, b);
}
extern "C" SYSV void sh_glTexImage2D(GLenum t, GLint l, GLint i, GLsizei w, GLsizei h, GLint b, GLenum f, GLenum ty, const void* d) {
    if (t == 0x0DE1 && !l && dcopy::unit < 64) {
        const GLuint x = dcopy::bound[dcopy::unit];
        if (dcopy::depth_fmt(i)) dcopy::tex[x] = {(GLenum)i, f, ty, w, h, false}; else dcopy::tex.erase(x);
        dcopy::written(x);
    }
    p_glTexImage2D(t, l, i, w, h, b, f, ty, d);
}
extern "C" SYSV void sh_glDepthMask(GLboolean m) { dcopy::mask = m; p_glDepthMask(m); }
extern "C" SYSV void sh_glEnable(GLenum c) { if (c == 0x0B71) dcopy::test = true; else if (c == 0x0C11) dcopy::scissor = true; p_glEnable(c); }
extern "C" SYSV void sh_glDisable(GLenum c) { if (c == 0x0B71) dcopy::test = false; else if (c == 0x0C11) dcopy::scissor = false; p_glDisable(c); }
extern "C" SYSV void sh_glClear(GLbitfield m) { if ((m & 0x100) && dcopy::mask) dcopy::written(dcopy::cur_depth); p_glClear(m); }
extern "C" SYSV void sh_glInvalidateFramebuffer(GLenum t, GLsizei n, const GLenum* a) { dcopy::written(dcopy::cur_depth); p_glInvalidateFramebuffer(t, n, a); }
extern "C" SYSV void sh_glBlitFramebuffer(GLint a, GLint b, GLint c, GLint d, GLint e, GLint f, GLint g, GLint h, GLbitfield m, GLenum fl) { if (m & 0x100) dcopy::written(dcopy::cur_depth); p_glBlitFramebuffer(a, b, c, d, e, f, g, h, m, fl); }
extern "C" SYSV void sh_glUseProgram(GLuint p) { auto it = dcopy::prog.find(p); dcopy::cur = it == dcopy::prog.end() ? nullptr : &it->second; p_glUseProgram(p); }
extern "C" SYSV void sh_glUniform1i(GLint l, GLint v) { if (dcopy::cur) for (auto& s : *dcopy::cur) if (s.loc == l) s.unit = v; p_glUniform1i(l, v); }
extern "C" SYSV void sh_glDrawArrays(GLenum m, GLint f, GLsizei c) { dcopy::on_draw(); p_glDrawArrays(m, f, c); }
extern "C" SYSV void sh_glDrawElements(GLenum m, GLsizei c, GLenum t, const void* i) {
    using namespace dcopy;
    on_draw();
    int u = -1;
    if (!mask && cur_depth && cur && lighting && *lighting == 1 && !g_has_fetch && tex.count(cur_depth))
        for (auto& s : *cur) if (s.unit >= 0 && s.unit < 64 && bound[s.unit] == cur_depth) u = s.unit;
    if (u < 0) { p_glDrawElements(m, c, t, i); return; }
    ++reads; refresh(u);
    if (failed) { p_glActiveTexture(0x84C0 + u); p_glBindTexture(0x0DE1, bound[u]); }
    p_glDrawElements(m, c, t, i);
    p_glActiveTexture(0x84C0 + u); p_glBindTexture(0x0DE1, bound[u]); p_glActiveTexture(0x84C0 + unit);
}

extern "C" SYSV void sh_glLinkProgram(GLuint p) {
    p_glLinkProgram(p);
    GLint ok = 0; p_glGetProgramiv(p, 0x8B82, &ok);                  // GL_LINK_STATUS
    dcopy::learn(p);   // G7.11
    if (ok) { g_link_ok++; return; }
    if (g_link_fail++ < 12) { char log[1024] = {0}; p_glGetProgramInfoLog(p, sizeof log, nullptr, log); slog("program link FAILED: %s", log); }
}

// -------------------------------------------------------------- ASTC path
static bool astc_fmt(GLenum f, int* bx, int* by, bool* srgb) {
    static const int dims[14][2] = {{4, 4}, {5, 4}, {5, 5}, {6, 5}, {6, 6}, {8, 5}, {8, 6}, {8, 8}, {10, 5}, {10, 6}, {10, 8}, {10, 10}, {12, 10}, {12, 12}};
    if (f >= 0x93B0 && f <= 0x93BD) { *bx = dims[f - 0x93B0][0]; *by = dims[f - 0x93B0][1]; *srgb = false; return true; }
    if (f >= 0x93D0 && f <= 0x93DD) { *bx = dims[f - 0x93D0][0]; *by = dims[f - 0x93D0][1]; *srgb = true; return true; }
    return false;
}
static thread_local std::map<int, astcenc_context*> t_astc;
static std::atomic<long long> g_astc_textures{0}, g_astc_fail{0};
static bool astc_decode(int bx, int by, bool srgb, int w, int h, const void* data, size_t len, std::vector<uint8_t>& out) {
    int key = bx * 100 + by + (srgb ? 10000 : 0);
    astcenc_context*& ctx = t_astc[key];
    if (!ctx) {
        astcenc_config cfg;
        if (astcenc_config_init(srgb ? ASTCENC_PRF_LDR_SRGB : ASTCENC_PRF_LDR, bx, by, 1, ASTCENC_PRE_FASTEST, ASTCENC_FLG_DECOMPRESS_ONLY, &cfg) != ASTCENC_SUCCESS) return false;
        if (astcenc_context_alloc(&cfg, 1, &ctx, nullptr) != ASTCENC_SUCCESS) { ctx = nullptr; return false; }
    }
    out.assign((size_t)w * h * 4, 0);
    void* slice = out.data();
    astcenc_image img{}; img.dim_x = w; img.dim_y = h; img.dim_z = 1; img.data_type = ASTCENC_TYPE_U8; img.data = &slice;
    astcenc_swizzle swz{ASTCENC_SWZ_R, ASTCENC_SWZ_G, ASTCENC_SWZ_B, ASTCENC_SWZ_A};
    astcenc_error e = astcenc_decompress_image(ctx, (const uint8_t*)data, len, &img, &swz, 0);
    astcenc_decompress_reset(ctx);
    if (e != ASTCENC_SUCCESS && g_astc_fail++ < 8) slog("astcenc decompress failed: %s", astcenc_get_error_string(e));
    return e == ASTCENC_SUCCESS;
}
// G7.13 cache of decoded ASTC images. The game reloads the textures of the weapon of the hero from the file at every burst; decoding them
// again stops the frame for 56 ms. Key: the compressed bytes (compared in full), format and size, so another content is another entry.
// Only images seen in a frame with few uploads are kept (a loading screen has hundreds); least recently used out above the budget.
namespace acache {
struct Entry { int w, h, fmt; std::vector<uint8_t> src, px; unsigned long long used; };
static std::unordered_multimap<uint64_t, Entry> map;
static std::vector<std::pair<uint64_t, Entry>> fresh;       // of the current frame
static size_t bytes = 0, fresh_bytes = 0;
static int frame_uploads = 0;
static unsigned long long tick = 0;
static long long hits = 0, kept = 0, dropped = 0;
static const size_t kBudget = 256u << 20;
static const int kMaxPerFrame = 96;
static uint64_t hash(const uint8_t* p, size_t n, uint64_t h) {
    h ^= n * 0x9E3779B97F4A7C15ull;
    uint64_t v = 0;
    for (; n >= 8; p += 8, n -= 8) { memcpy(&v, p, 8); h = (h ^ v) * 0xFF51AFD7ED558CCDull; h ^= h >> 32; }
    v = 0; memcpy(&v, p, n); h = (h ^ v) * 0xC4CEB9FE1A85EC53ull; return h ^ (h >> 29);
}
static const uint8_t* get(GLenum f, int bx, int by, bool srgb, int w, int h, const void* d, size_t n, std::vector<uint8_t>& tmp) {
    const uint8_t* s = (const uint8_t*)d; ++frame_uploads;
    const uint64_t k = hash(s, n, ((uint64_t)f << 32) ^ ((uint64_t)w << 16) ^ (uint64_t)h);
    for (auto r = map.equal_range(k); r.first != r.second; ++r.first) {
        Entry& e = r.first->second;
        if (e.w == w && e.h == h && e.fmt == (int)f && e.src.size() == n && !memcmp(e.src.data(), s, n)) { e.used = ++tick; ++hits; return e.px.data(); }
    }
    const bool ok = astc_decode(bx, by, srgb, w, h, d, n, tmp);
    if (ok && frame_uploads <= kMaxPerFrame && fresh_bytes <= kBudget / 2) { fresh.push_back({k, Entry{w, h, (int)f, std::vector<uint8_t>(s, s + n), tmp, 0}}); fresh_bytes += n + tmp.size(); }
    else if (!fresh.empty()) { fresh.clear(); fresh_bytes = kBudget; }
    return tmp.data();
}
static void end_frame() {
    if (!fresh.empty() && frame_uploads <= kMaxPerFrame) {
        for (auto& x : fresh) { bytes += x.second.src.size() + x.second.px.size(); x.second.used = ++tick; ++kept; map.emplace(x.first, std::move(x.second)); }
        while (bytes > kBudget) {
            auto old = map.begin(); for (auto it = map.begin(); it != map.end(); ++it) if (it->second.used < old->second.used) old = it;
            bytes -= old->second.src.size() + old->second.px.size(); map.erase(old); ++dropped;
        }
    }
    fresh.clear(); fresh_bytes = 0; frame_uploads = 0;
}
}
static GLenum rgba_internal(bool srgb) { return srgb ? 0x8C43 : 0x8058; }   // SRGB8_ALPHA8 / RGBA8
extern "C" SYSV void sh_glCompressedTexImage2D(GLenum t, GLint l, GLenum f, GLsizei w, GLsizei h, GLint b, GLsizei n, const void* d) {
    int bx, by; bool srgb;
    if (!g_native_astc && astc_fmt(f, &bx, &by, &srgb)) {
        std::vector<uint8_t> px;
        if (g_astc_textures++ == 0) slog("first ASTC upload: format 0x%x %dx%d, decompressing to RGBA8", f, w, h);
        const uint8_t* img = acache::get(f, bx, by, srgb, w, h, d, (size_t)n, px);   // G7.13
        p_glTexImage2D(t, l, (GLint)rgba_internal(srgb), w, h, 0, 0x1908, 0x1401, img);
        return;
    }
    p_glCompressedTexImage2D(t, l, f, w, h, b, n, d);
}
extern "C" SYSV void sh_glCompressedTexSubImage2D(GLenum t, GLint l, GLint x, GLint y, GLsizei w, GLsizei h, GLenum f, GLsizei n, const void* d) {
    int bx, by; bool srgb;
    if (!g_native_astc && astc_fmt(f, &bx, &by, &srgb)) {
        std::vector<uint8_t> px; const uint8_t* img = acache::get(f, bx, by, srgb, w, h, d, (size_t)n, px); g_astc_textures++;   // G7.13
        p_glTexSubImage2D(t, l, x, y, w, h, 0x1908, 0x1401, img);
        return;
    }
    p_glCompressedTexSubImage2D(t, l, x, y, w, h, f, n, d);
}
extern "C" SYSV void sh_glCompressedTexSubImage3D(GLenum t, GLint l, GLint x, GLint y, GLint z, GLsizei w, GLsizei h, GLsizei dd, GLenum f, GLsizei n, const void* d) {
    int bx, by; bool srgb;
    if (!g_native_astc && astc_fmt(f, &bx, &by, &srgb)) {
        size_t per = (size_t)n / (dd > 0 ? dd : 1);
        for (int s = 0; s < dd; ++s) {
            std::vector<uint8_t> px; astc_decode(bx, by, srgb, w, h, (const uint8_t*)d + per * s, per, px);
            p_glTexSubImage3D(t, l, x, y, z + s, w, h, 1, 0x1908, 0x1401, px.data());
        }
        g_astc_textures++;
        return;
    }
    p_glCompressedTexSubImage3D(t, l, x, y, z, w, h, dd, f, n, d);
}
extern "C" SYSV void sh_glTexStorage2D(GLenum t, GLsizei l, GLenum f, GLsizei w, GLsizei h) {
    int bx, by; bool srgb;
    if (!g_native_astc && astc_fmt(f, &bx, &by, &srgb)) f = rgba_internal(srgb);
    if (t == 0x0DE1 && dcopy::unit < 64) {   // G7.11
        const GLuint x = dcopy::bound[dcopy::unit];
        if (dcopy::depth_fmt(f)) dcopy::tex[x] = {f, 0, 0, w, h, true}; else dcopy::tex.erase(x);
        dcopy::written(x);
    }
    p_glTexStorage2D(t, l, f, w, h);
}
extern "C" SYSV void sh_glTexStorage3D(GLenum t, GLsizei l, GLenum f, GLsizei w, GLsizei h, GLsizei d) {
    int bx, by; bool srgb;
    if (!g_native_astc && astc_fmt(f, &bx, &by, &srgb)) f = rgba_internal(srgb);
    p_glTexStorage3D(t, l, f, w, h, d);
}

// ------------------------------------------------------------------ setup
static void acache_end_frame() { acache::end_frame(); }
void platform_stats() {
    slog("G7.13 texture cache: %zu images, %.1f MB, %lld hits, %lld kept, %lld dropped", acache::map.size(), acache::bytes / 1048576.0, acache::hits, acache::kept, acache::dropped);
    slog("G7.11 depth copy: %lld copies, %lld light draws, %lld frames", dcopy::copies, dcopy::reads, g_frames.load());
    slog("stats: frames=%lld astc_uploads=%lld astc_failures=%lld shaders ok=%d failed=%d programs ok=%d failed=%d input_events=%lld direct_look_applied=%lld direct_look_discarded=%lld",
         g_frames.load(), g_astc_textures.load(), g_astc_fail.load(), g_shader_ok.load(), g_shader_fail.load(), g_link_ok.load(),
         g_link_fail.load(), g_events_delivered.load(), g_direct_look_applied.load(), g_direct_look_discarded.load());
}
void platform_request_shot() { g_shot_request = 1; }
void* platform_window() { return &g_win; }
void* platform_queue() { return &g_queue; }
HWND platform_hwnd() { return g_win.hwnd; }

#ifdef G111C_DIAG
extern void g111c_gl_bind_tex(uint32_t target, uint32_t id);
extern void g111c_gl_bind_rb(uint32_t id);
extern void g111c_gl_bind_buf(uint32_t target, uint32_t id);
extern void g111c_gl_gen_tex(int n, const uint32_t* ids, void* ret0, void* fp);
extern void g111c_gl_del_tex(int n, const uint32_t* ids);
extern void g111c_gl_tex_image(const char* kind, uint32_t target, int level, uint32_t ifmt, int w, int h, uint32_t type, void* ret0, void* fp);
extern void g111c_gl_gen_fbo(int n, const uint32_t* ids, void* ret0, void* fp);
extern void g111c_gl_del_fbo(int n, const uint32_t* ids);
extern void g111c_gl_gen_rb(int n, const uint32_t* ids, void* ret0, void* fp);
extern void g111c_gl_del_rb(int n, const uint32_t* ids);
extern void g111c_gl_rb_storage(int samples, uint32_t fmt, int w, int h, void* ret0, void* fp);
extern void g111c_gl_gen_buf(int n, const uint32_t* ids, void* ret0, void* fp);
extern void g111c_gl_del_buf(int n, const uint32_t* ids);
extern void g111c_gl_buf_data(uint32_t target, intptr_t sz, void* ret0, void* fp);

extern "C" SYSV void diag_glGenTextures(GLsizei n, GLuint* b) { p_glGenTextures(n, b); g111c_gl_gen_tex(n, b, __builtin_return_address(0), __builtin_frame_address(0)); }
extern "C" SYSV void diag_glDeleteTextures(GLsizei n, const GLuint* b) { g111c_gl_del_tex(n, b); sh_glDeleteTextures(n, b); }
extern "C" SYSV void diag_glBindTexture(GLenum t, GLuint x) { g111c_gl_bind_tex(t, x); sh_glBindTexture(t, x); }
extern "C" SYSV void diag_glTexImage2D(GLenum t, GLint l, GLint i, GLsizei w, GLsizei h, GLint b, GLenum f, GLenum ty, const void* d) {
    g111c_gl_tex_image("TexImg2D", t, l, (uint32_t)i, w, h, ty, __builtin_return_address(0), __builtin_frame_address(0));
    sh_glTexImage2D(t, l, i, w, h, b, f, ty, d);
}
extern "C" SYSV void diag_glTexStorage2D(GLenum t, GLsizei l, GLenum f, GLsizei w, GLsizei h) {
    g111c_gl_tex_image("TexStor2D", t, 0, f, w, h, 0, __builtin_return_address(0), __builtin_frame_address(0));
    sh_glTexStorage2D(t, l, f, w, h);
}
extern "C" SYSV void diag_glGenFramebuffers(GLsizei n, GLuint* b) { p_glGenFramebuffers(n, b); g111c_gl_gen_fbo(n, b, __builtin_return_address(0), __builtin_frame_address(0)); }
extern "C" SYSV void diag_glDeleteFramebuffers(GLsizei n, const GLuint* b) { g111c_gl_del_fbo(n, b); sh_glDeleteFramebuffers(n, b); }
extern "C" SYSV void diag_glGenRenderbuffers(GLsizei n, GLuint* b) { p_glGenRenderbuffers(n, b); g111c_gl_gen_rb(n, b, __builtin_return_address(0), __builtin_frame_address(0)); }
extern "C" SYSV void diag_glDeleteRenderbuffers(GLsizei n, const GLuint* b) { g111c_gl_del_rb(n, b); p_glDeleteRenderbuffers(n, b); }
extern "C" SYSV void diag_glBindRenderbuffer(GLenum t, GLuint r) { g111c_gl_bind_rb(r); p_glBindRenderbuffer(t, r); }
extern "C" SYSV void diag_glRenderbufferStorage(GLenum t, GLenum f, GLsizei w, GLsizei h) {
    g111c_gl_rb_storage(1, f, w, h, __builtin_return_address(0), __builtin_frame_address(0));
    p_glRenderbufferStorage(t, f, w, h);
}
extern "C" SYSV void diag_glRenderbufferStorageMultisample(GLenum t, GLsizei s, GLenum f, GLsizei w, GLsizei h) {
    g111c_gl_rb_storage(s, f, w, h, __builtin_return_address(0), __builtin_frame_address(0));
    p_glRenderbufferStorageMultisample(t, s, f, w, h);
}
extern "C" SYSV void diag_glGenBuffers(GLsizei n, GLuint* b) { p_glGenBuffers(n, b); g111c_gl_gen_buf(n, b, __builtin_return_address(0), __builtin_frame_address(0)); }
extern "C" SYSV void diag_glDeleteBuffers(GLsizei n, const GLuint* b) { g111c_gl_del_buf(n, b); p_glDeleteBuffers(n, b); }
extern "C" SYSV void diag_glBindBuffer(GLenum t, GLuint b) { g111c_gl_bind_buf(t, b); p_glBindBuffer(t, b); }
extern "C" SYSV void diag_glBufferData(GLenum t, GLsizeiptr s, const void* d, GLenum u) {
    g111c_gl_buf_data(t, (intptr_t)s, __builtin_return_address(0), __builtin_frame_address(0));
    p_glBufferData(t, s, d, u);
}
#endif

#ifdef G111D
extern void g111d_on_vbo_upload(uint32_t target, size_t sz);
extern "C" SYSV void g111d_glBufferData(GLenum t, GLsizeiptr s, const void* d, GLenum u) {
    if (s > 0) g111d_on_vbo_upload(t, (size_t)s);
    sh_glBufferData(t, s, d, u);
}
#endif

bool platform_init(const std::string& angle_dir, int w, int h, std::unordered_map<std::string, void*>& m) {
    std::string egl = angle_dir + "\\libEGL.dll", gles = angle_dir + "\\libGLESv2.dll";
    g_gles = LoadLibraryExA(gles.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    g_egl = LoadLibraryExA(egl.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    slog("ANGLE from %s: libEGL %s, libGLESv2 %s", angle_dir.c_str(), g_egl ? "loaded" : "FAILED", g_gles ? "loaded" : "FAILED");
    if (!g_egl || !g_gles) return false;
    gl_load_all();
    gl_register(m);
#ifdef G111D
    m["glBufferData"] = (void*)&g111d_glBufferData;
#endif
#ifdef G111C_DIAG
    m["glGenTextures"] = (void*)&diag_glGenTextures;
    m["glDeleteTextures"] = (void*)&diag_glDeleteTextures;
    m["glBindTexture"] = (void*)&diag_glBindTexture;
    m["glTexImage2D"] = (void*)&diag_glTexImage2D;
    m["glTexStorage2D"] = (void*)&diag_glTexStorage2D;
    m["glGenFramebuffers"] = (void*)&diag_glGenFramebuffers;
    m["glDeleteFramebuffers"] = (void*)&diag_glDeleteFramebuffers;
    m["glGenRenderbuffers"] = (void*)&diag_glGenRenderbuffers;
    m["glDeleteRenderbuffers"] = (void*)&diag_glDeleteRenderbuffers;
    m["glBindRenderbuffer"] = (void*)&diag_glBindRenderbuffer;
    m["glRenderbufferStorage"] = (void*)&diag_glRenderbufferStorage;
    m["glRenderbufferStorageMultisample"] = (void*)&diag_glRenderbufferStorageMultisample;
    m["glGenBuffers"] = (void*)&diag_glGenBuffers;
    m["glDeleteBuffers"] = (void*)&diag_glDeleteBuffers;
    m["glBindBuffer"] = (void*)&diag_glBindBuffer;
    m["glBufferData"] = (void*)&diag_glBufferData;
#endif
#ifdef G104B
    m["eglMakeCurrent"] = (void*)&g104b_eglMakeCurrent;
    m["eglQuerySurface"] = (void*)&g104b_eglQuerySurface;
    m["eglDestroySurface"] = (void*)&g104b_eglDestroySurface;
#endif
    m["ANativeWindow_getWidth"] = (void*)&sh_ANativeWindow_getWidth;
    m["ANativeWindow_getHeight"] = (void*)&sh_ANativeWindow_getHeight;
    m["ANativeWindow_setBuffersGeometry"] = (void*)&sh_ANativeWindow_setBuffersGeometry;
    m["AInputQueue_attachLooper"] = (void*)&sh_AInputQueue_attachLooper;
    m["AInputQueue_detachLooper"] = (void*)&sh_AInputQueue_detachLooper;
    m["AInputQueue_getEvent"] = (void*)&sh_AInputQueue_getEvent;
    m["AInputQueue_preDispatchEvent"] = (void*)&sh_AInputQueue_preDispatchEvent;
    m["AInputQueue_finishEvent"] = (void*)&sh_AInputQueue_finishEvent;
    m["AInputEvent_getType"] = (void*)&sh_AInputEvent_getType;
    m["AInputEvent_getSource"] = (void*)&sh_AInputEvent_getSource;
    m["AKeyEvent_getAction"] = (void*)&sh_AKeyEvent_getAction;
    m["AKeyEvent_getKeyCode"] = (void*)&sh_AKeyEvent_getKeyCode;
    m["AMotionEvent_getAction"] = (void*)&sh_AMotionEvent_getAction;
    m["AMotionEvent_getPointerCount"] = (void*)&sh_AMotionEvent_getPointerCount;
    m["AMotionEvent_getPointerId"] = (void*)&sh_AMotionEvent_getPointerId;
    m["AMotionEvent_getX"] = (void*)&sh_AMotionEvent_getX;
    m["AMotionEvent_getY"] = (void*)&sh_AMotionEvent_getY;
    m["AMotionEvent_getHistorySize"] = (void*)&sh_AMotionEvent_getHistorySize;
    m["AMotionEvent_getHistoricalX"] = (void*)&sh_AMotionEvent_getHistoricalX;
    m["AMotionEvent_getHistoricalY"] = (void*)&sh_AMotionEvent_getHistoricalY;
    m["AMotionEvent_getAxisValue"] = (void*)&sh_AMotionEvent_getAxisValue;
    m["AMotionEvent_getHistoricalAxisValue"] = (void*)&sh_AMotionEvent_getHistoricalAxisValue;
    g_registry = &m;
    int fds[2]; _pipe(fds, 4096, _O_BINARY); g_queue.rfd = fds[0]; g_queue.wfd = fds[1];
#ifdef G96
    g96_load_bindings();   // G9.6: validated, never rewritten (except the first creation)
#else
    load_bindings();
#endif
#ifdef G101
    // G10.1: per-monitor DPI awareness comes from the manifest (res/g101.manifest); the window is in physical pixels.
    slog("G10.1 DPI awareness: %s, system DPI %u", AreDpiAwarenessContextsEqual(GetThreadDpiAwarenessContext(), DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) ? "per-monitor v2" : "NOT per-monitor v2",
         GetDpiForSystem());
    g_game_w = w; g_game_h = h;
#ifdef G104B
    // G10.4b: monitor-appropriate default windowed size + [window] persistence in startup.ini (--size overrides without saving)
    auto default_for_mon = [](HMONITOR mon, int& dw, int& dh, int& dx, int& dy) {
        MONITORINFO mi{}; mi.cbSize = sizeof mi; GetMonitorInfoW(mon, &mi);
        int mw = (int)(mi.rcMonitor.right - mi.rcMonitor.left), mh = (int)(mi.rcMonitor.bottom - mi.rcMonitor.top);
        RECT a{0, 0, 0, 0}; AdjustWindowRectExForDpi(&a, WS_OVERLAPPEDWINDOW, FALSE, 0, GetDpiForSystem());
        int aw = (int)(mi.rcWork.right - mi.rcWork.left) - (int)(a.right - a.left);
        int ah = (int)(mi.rcWork.bottom - mi.rcWork.top) - (int)(a.bottom - a.top);
        if (mw == 1920 && mh == 1080 && aw >= 1600 && ah >= 900) { dw = 1600; dh = 900; }
        else if (mw <= 1366 && aw >= 1152 && ah >= 648) { dw = 1152; dh = 648; }
        else {
            dh = std::min(ah - 24, (int)llround(mh * 0.8333));
            dw = (int)llround((double)dh * (double)mw / (double)mh);
            if (dw > aw - 24) { dw = aw - 24; dh = (int)llround((double)dw * (double)mh / (double)mw); }
            dw &= ~1; dh &= ~1;
            if (dw < 640) dw = 640;
            if (dh < 360) dh = 360;
        }
        dx = (int)mi.rcWork.left + ((int)(mi.rcWork.right - mi.rcWork.left) - (dw + (int)(a.right - a.left))) / 2;
        dy = (int)mi.rcWork.top + ((int)(mi.rcWork.bottom - mi.rcWork.top) - (dh + (int)(a.bottom - a.top))) / 2;
        if (dx < mi.rcWork.left) dx = (int)mi.rcWork.left;
        if (dy < mi.rcWork.top) dy = (int)mi.rcWork.top;
    };
    g_ws = WinState{};
    HMONITOR prim = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    int def_w = 1280, def_h = 720, def_x = 60, def_y = 60;
    default_for_mon(prim, def_w, def_h, def_x, def_y);
    if (g104b_cli_size_override) {
        g_ws.cw = w; g_ws.ch = h; g_ws.x = def_x; g_ws.y = def_y; g_ws.borderless = false;
        slog("G10.4b window: CLI --size %dx%d overrides startup.ini [window] (will not save)", w, h);
    } else {
        int sw = 0, sh = 0, sx = def_x, sy = def_y; bool has_xy = false, bl = false, found_any = false, valid = true;
        FILE* sf = fopen(g91_startup_ini_path().c_str(), "rb");
        if (sf) {
            bool in_win = false; char line[256];
            while (fgets(line, sizeof line, sf)) {
                std::string s(line);
                while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
                size_t b = s.find_first_not_of(" \t"); if (b == std::string::npos) continue; s = s.substr(b);
                if (s[0] == '#' || s[0] == ';') continue;
                if (s[0] == '[') { in_win = (s == "[window]"); continue; }
                if (!in_win) continue;
                size_t eq = s.find('='); if (eq == std::string::npos) continue;
                std::string k = s.substr(0, eq), v = s.substr(eq + 1);
                while (!k.empty() && (k.back() == ' ' || k.back() == '\t')) k.pop_back();
                size_t vb = v.find_first_not_of(" \t"); v = (vb == std::string::npos) ? "" : v.substr(vb);
                found_any = true;
                if (k == "width") { char* e = nullptr; long tv = strtol(v.c_str(), &e, 10); if (!e || *e || tv < 640 || tv > 7680) valid = false; else sw = (int)tv; }
                else if (k == "height") { char* e = nullptr; long tv = strtol(v.c_str(), &e, 10); if (!e || *e || tv < 360 || tv > 4320) valid = false; else sh = (int)tv; }
                else if (k == "x") { char* e = nullptr; long tv = strtol(v.c_str(), &e, 10); if (!e || *e) valid = false; else { sx = (int)tv; has_xy = true; } }
                else if (k == "y") { char* e = nullptr; long tv = strtol(v.c_str(), &e, 10); if (!e || *e) valid = false; else { sy = (int)tv; has_xy = true; } }
                else if (k == "mode") { if (v == "borderless") bl = true; else if (v == "windowed") bl = false; else valid = false; }
            }
            fclose(sf);
        }
        if (!found_any || !valid || sw < 640 || sh < 360) {
            slog("G10.4b window: startup.ini [window] %s -> using monitor default %dx%d at (%d,%d) windowed",
                 !found_any ? "absent" : "invalid", def_w, def_h, def_x, def_y);
            g_ws.cw = def_w; g_ws.ch = def_h; g_ws.x = def_x; g_ws.y = def_y; g_ws.borderless = false;
        } else {
            RECT probe{sx, sy, sx + 200, sy + 100};
            HMONITOR mon = has_xy ? MonitorFromRect(&probe, MONITOR_DEFAULTTONULL) : prim;
            if (!mon) {
                slog("G10.4b window: saved position (%d,%d) is outside all monitors -> reset to default %dx%d at (%d,%d)",
                     sx, sy, def_w, def_h, def_x, def_y);
                g_ws.cw = def_w; g_ws.ch = def_h; g_ws.x = def_x; g_ws.y = def_y; g_ws.borderless = false;
            } else {
                g_ws.cw = sw; g_ws.ch = sh; g_ws.x = sx; g_ws.y = sy; g_ws.borderless = bl; g_ws.has_pos = has_xy;
                slog("G10.4b window: restored [window] from %s: %dx%d at (%d,%d) mode=%s",
                     g91_startup_ini_path().c_str(), sw, sh, sx, sy, bl ? "borderless" : "windowed");
            }
        }
        w = g_ws.cw; h = g_ws.ch;
        g_game_w = w; g_game_h = h;
    }
#else
    ws_read();
#endif
    WNDCLASSEXA wc{}; wc.cbSize = sizeof wc; wc.lpfnWndProc = wndproc; wc.hInstance = GetModuleHandleA(nullptr); wc.lpszClassName = "G3LoaderSpike";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = (HICON)LoadImageA(wc.hInstance, MAKEINTRESOURCEA(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    wc.hIconSm = (HICON)LoadImageA(wc.hInstance, MAKEINTRESOURCEA(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassExA(&wc);
    slog("G10.1 icon: %s", wc.hIcon ? "loaded (resource 1, neutral icon)" : "NOT found (default Windows icon)");
    int cw = g_ws.cw > 0 ? g_ws.cw : w, ch = g_ws.ch > 0 ? g_ws.ch : h, px = g_ws.x, py = g_ws.y;
#ifdef G104D_DEV
    RECT g104d_work{}; const bool g104d_on = g104d_arg >= 0 && g104d_pick(&g104d_work);
    if (g104d_on) { px = g104d_work.left; py = g104d_work.top; g104b_cli_size_override = true; }   // startup.ini was already read: from here the flag only blocks writing it
#endif
    {   // the saved (or default) place must be on a monitor; the window must fit its work area (it may be smaller than the game)
        RECT probe{px, py, px + 200, py + 100};
        HMONITOR mon = MonitorFromRect(&probe, MONITOR_DEFAULTTONULL);
        if (!mon) { slog("G10.1 window: saved position %d,%d is on no monitor; primary monitor used", px, py); px = 60; py = 60; mon = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY); }
        MONITORINFO mi{}; mi.cbSize = sizeof mi; GetMonitorInfoW(mon, &mi);
        RECT a{0, 0, 0, 0}; AdjustWindowRectExForDpi(&a, WS_OVERLAPPEDWINDOW, FALSE, 0, GetDpiForSystem());
        int aw = (mi.rcWork.right - mi.rcWork.left) - (a.right - a.left), ah = (mi.rcWork.bottom - mi.rcWork.top) - (a.bottom - a.top);
        if (cw > aw || ch > ah) { int nw = aw, nh = nw * h / w; if (nh > ah) { nh = ah; nw = nh * w / h; }
                                  slog("G10.1 window: client %dx%d does not fit the work area; %dx%d (the game picture stays %dx%d)", cw, ch, nw, nh, w, h); cw = nw; ch = nh; }
        if (px + a.left < mi.rcWork.left) px = mi.rcWork.left - a.left;
        if (py < mi.rcWork.top) py = mi.rcWork.top;
    }
    RECT r{0, 0, cw, ch}; AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, GetDpiForSystem());
#ifdef NM_VERSION
#define NM_STR2(x) #x
#define NM_STR(x) NM_STR2(x)
    const char* win_title = "Noble Port v" NM_STR(NM_VERSION) " (para Noblemen: 1896)";
#else
    const char* win_title = "Noble Port (para Noblemen: 1896)";
#endif
    g_win.hwnd = CreateWindowA("G3LoaderSpike", win_title, WS_OVERLAPPEDWINDOW,
                               px, py, r.right - r.left, r.bottom - r.top, nullptr, nullptr, wc.hInstance, nullptr);
#ifdef G104D_DEV
    if (g104d_on) {   // centred in the work area, with the real window size
        RECT q{}; GetWindowRect(g_win.hwnd, &q); const RECT& k = g104d_work;
        SetWindowPos(g_win.hwnd, nullptr, k.left + ((k.right - k.left) - (q.right - q.left)) / 2, k.top + ((k.bottom - k.top) - (q.bottom - q.top)) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        GetWindowRect(g_win.hwnd, &q); slog("G10.4d window at (%ld,%ld) %ldx%ld", q.left, q.top, q.right - q.left, q.bottom - q.top);
    }
#endif
    ShowWindow(g_win.hwnd, g_ws.maximized ? SW_SHOWMAXIMIZED : SW_SHOW);
    if (g_ws.borderless) set_borderless(true, "window.ini mode = borderless");
    { const bool pf = g_ws.pause_focus; ws_capture(); g_ws.pause_focus = pf; g_ws_loaded = g_ws; }   // baseline: what this start produced
    { int ccw, cch; client_size(&ccw, &cch); slog("window created: title '%s', client %dx%d, game screen %dx%d", win_title, ccw, cch, w, h); }
#else
    WNDCLASSA wc{}; wc.lpfnWndProc = wndproc; wc.hInstance = GetModuleHandleA(nullptr); wc.lpszClassName = "G3LoaderSpike";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassA(&wc);
    RECT r{0, 0, w, h}; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    g_win.hwnd = CreateWindowA("G3LoaderSpike", "Noblemen: 1896 - G3 loader spike (original x86-64 library)", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                               60, 60, r.right - r.left, r.bottom - r.top, nullptr, nullptr, wc.hInstance, nullptr);
    slog("window %dx%d created", w, h);
#endif
    RAWINPUTDEVICE rid{0x01, 0x02, 0, g_win.hwnd};   // generic desktop / mouse: relative motion for mouse look
    slog("raw mouse input %s", RegisterRawInputDevices(&rid, 1, sizeof rid) ? "registered" : "NOT registered");
    CreateDirectoryA("logs", nullptr); CreateDirectoryA(g_shot_dir.c_str(), nullptr);
    return g_win.hwnd != nullptr;
}
