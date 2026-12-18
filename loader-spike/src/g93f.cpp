// G9.3f: key labels on the ammo controls in the PC mode (built only into build/g93f.exe, -DG93F together with -DG93E -DG9TEXT).
// Memory only. Uses the original desktop key-label mechanism of Button (no new display object): Button::bindHotKey (vtable
// slot 0xc30) stores the engine key code (+0x6c4) and Button::updateHotKeyLabel (slot 0xc78) copies the template
// Button::hotKeyLabelBox (created in Application::Application, "hotKeys" text style) with the name Keyboard::keyNames[code].
// The key comes from platform_action_key_text() (the single place for the loader's bindings), so a remap is followed.
// Profile::inputActions is NOT changed (profile data): the original binds the HUD ammo button to "Ammo Select", whose key
// is -1 in this profile; the label is bound on the button objects only.
// bindHotKey also lets the engine press the button when its Keyboard receives that code. The loader sends the engine only the
// movement codes (W=27 S=23 A=5 D=8, platform.cpp kEkMove); a key in that set is never bound (no double action).
//  1. HUD ammo button (Controls+0xa28): key of the action "ammo" (controls.ini name; "ammo_menu" in the request).
//  2. AmmoWindow cards (std::map<int type, Button*> at AmmoWindow+0xf08, type 500..503): keys of "ammo_1".."ammo_4".
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <cstdio>
#include <cstdlib>

#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
bool platform_pc_mode();
bool platform_engine_keyboard_active();
std::string platform_action_key_text(const char* action);
#ifdef G157
HWND platform_hwnd();
#endif

static uint8_t* GB = nullptr;
static const char* const* g_key_names = nullptr;   // Keyboard::keyNames (char* table indexed by the engine key code)
static uint8_t* g_kb_avail = nullptr;              // Keyboard::isAvailable
static const int kMaxCode = 103;                   // engine key codes 0..102 (platform.cpp ek_key)

static bool readable(const void* p, size_t n) {
    MEMORY_BASIC_INFORMATION mi;
    if (!p || !VirtualQuery(p, &mi, sizeof mi) || mi.State != MEM_COMMIT || (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    return (const uint8_t*)p + n <= (const uint8_t*)mi.BaseAddress + mi.RegionSize;
}
// engine code whose Keyboard::keyNames entry equals the loader's key text; -1 when none
#ifdef G157
static int engine_code_search(const std::string& name, const char** found = nullptr) {
    if (!g_key_names || name.empty()) return -1;
    for (int c = 0; c < kMaxCode; ++c) {
        const char* s = g_key_names[c];
        if (s && readable(s, 1) && !strcmp(s, name.c_str())) { if (found) *found = s; return c; }
    }
    return -1;
}
// G15.7: the search above costs one VirtualQuery per table entry (about 0.1 ms each inside the 25 MB image) and g93f_tick
// asked for it for every button on every battle update. The answer is kept per key text, so a remap or another profile
// is a different entry. Everything is dropped at each battle start and AmmoWindow opening (g93f_forget), when the
// keyboard layout changes, and when any pointer of the engine's name table changes (language). Game thread only, after install.
struct CodeHit { std::string name; int code; const char* str; };
static CodeHit g_hit[16]; static int g_hit_n = 0;
static const char* g_hit_names[kMaxCode]; static HKL g_hit_layout = nullptr;
static void codes_forget(const char* why) { if (g_hit_n) slog("G15.7 key cache: %d entries dropped (%s)", g_hit_n, why); g_hit_n = 0; }
static int engine_code(const std::string& name, const char** found = nullptr) {
    if (!g_key_names || name.empty()) return -1;
    if (memcmp(g_hit_names, g_key_names, sizeof g_hit_names)) { codes_forget("engine key names changed"); memcpy(g_hit_names, g_key_names, sizeof g_hit_names); }
    HKL hl = GetKeyboardLayout(GetWindowThreadProcessId(platform_hwnd(), nullptr));
    if (hl != g_hit_layout) { codes_forget("keyboard layout changed"); g_hit_layout = hl; }
    for (int i = 0; i < g_hit_n; ++i) if (g_hit[i].name == name) { if (found && g_hit[i].code >= 0) *found = g_hit[i].str; return g_hit[i].code; }
    const char* s = nullptr; int c = engine_code_search(name, &s);
    if (g_hit_n == 16) codes_forget("full");
    g_hit[g_hit_n++] = {name, c, s};
    slog("G15.7 key cache: '%s' -> %d searched and kept", name.c_str(), c);
    return (found && c >= 0) ? (*found = s, c) : c;
}
#else
static int engine_code(const std::string& name, const char** found = nullptr) {
    if (!g_key_names || name.empty()) return -1;
    for (int c = 0; c < kMaxCode; ++c) {
        const char* s = g_key_names[c];
        if (s && readable(s, 1) && !strcmp(s, name.c_str())) { if (found) *found = s; return c; }
    }
    return -1;
}
#endif
static bool forwarded_to_engine(int code) { return code == 27 || code == 23 || code == 5 || code == 8; }

// desired engine code for an action now: -1 outside the PC mode, without the engine keyboard, unknown or forwarded keys
static int desired_code(const char* action, std::string* why, bool allow_move_key = false) {
    if (!platform_pc_mode()) { *why = "PC mode off"; return -1; }
    if (!platform_engine_keyboard_active() || !g_kb_avail || !*g_kb_avail) { *why = "engine keyboard off"; return -1; }
    std::string k = platform_action_key_text(action);
    if (k.empty()) { *why = "no key in controls.ini"; return -1; }
    int c = engine_code(k);
    if (c < 0) { *why = "key '" + k + "' has no engine key name"; return -1; }
    if (!allow_move_key && forwarded_to_engine(c)) { *why = "key '" + k + "' is a movement key sent to the engine"; return -1; }
    *why = "key '" + k + "'"; return c;
}

typedef void (SYSV* PFN_bind)(void*, int, bool, bool, bool);
typedef void (SYSV* PFN_upd)(void*);
typedef void (SYSV* PFN_align)(void*, int, int, float, float, bool);
struct Align { int h, v; float dx, dy; };
static Align g_align_hud = {2, 0, 3.f, 3.f};     // HUD ammo button: top-left corner (bottom-left covers the ammo icon, seen in F3-15/F3-17)
static Align g_align_card = {2, 1, 3.f, 3.f};    // AmmoWindow cards: bottom-left corner (free of the title and description, F3-16)
#ifdef G111
static Align g_align_qte = {6, 6, 0.f, 0.f};     // Sabre QTE buttons (critical / block): centered right on the QTE icon, scaled 2.2x
typedef void (SYSV* PFN_set_vis)(void*, int);
typedef void (SYSV* PFN_set_scale)(void*, float, float, float);
static PFN_set_vis g_qte_set_vis = nullptr;
static PFN_set_scale g_qte_set_scale = nullptr;
#endif
static bool is_button(void* b) { return b && readable(b, 0x8a0) && readable(*(void**)b, 0xc80); }
// Last label state applied per button (key code shown, -1 = hidden). Button::bindHotKey does nothing while
// Keyboard::isAvailable is 0 (PC mode off), so the key code may stay bound then; Button::updateHotKeyLabel hides the
// label in that state (it requires isAvailable), and shows it again when the PC mode returns.
static void* g_state_btn[8]; static int g_state_code[8]; static int g_state_n = 0;
static int* state_of(void* btn) {
    for (int i = 0; i < g_state_n; ++i) if (g_state_btn[i] == btn) return &g_state_code[i];
    int i = g_state_n < 8 ? g_state_n++ : 0;   // HUD button + 4 cards per battle; old entries are reused
    g_state_btn[i] = btn; g_state_code[i] = -2; return &g_state_code[i];
}
#ifdef G1011
// G10.1.1: called by loader.cpp at every battle start; the buttons of the previous battle are gone (a new button may get
// the same address and would then be taken as already labelled)
static void* g_melee_squad = nullptr;
void* g93f_melee_squad() { return g_melee_squad; }
void g93f_forget() {
    if (g_state_n) slog("G10.1.1 G9.3f: label state of %d old button(s) forgotten (new battle)", g_state_n);
    g_state_n = 0;
    g_melee_squad = nullptr;
#ifdef G157
    codes_forget("new battle or ammo window");
#endif
}
#endif
static void bind(void* btn, int code, const char* what, const std::string& why, const Align& al) {
    if (!is_button(btn)) return;
    int* st = state_of(btn);
    if (*st == code) return;   // nothing changed since the last frame
    uint8_t* b = (uint8_t*)btn;
    int before = *(int32_t*)(b + 0x6c4);
    if (code >= 0 || (g_kb_avail && *g_kb_avail)) {   // bind the new key (or remove it, when the keyboard is on)
        if (before != code) ((PFN_bind)((*(void***)btn)[0xc30 / 8]))(btn, code, true, false, false);   // Button::bindHotKey(code, label, no hide, no flag)
        // Button::alignHotKey(h, v, dx, dy, registration): read in Button::draw: h 2 = left edge, 3 = right, 6 = centre;
        // v 0 / 1 = the two vertical edges, 6 = centre; registration aligns the box by the same corner. Default (template)
        // placement sits outside the right edge and is cut at the screen border; the label goes inside a free corner.
        if (code >= 0) ((PFN_align)((*(void***)btn)[0xc28 / 8]))(btn, al.h, al.v, al.dx, al.dy, true);
    }
    ((PFN_upd)((*(void***)btn)[0xc78 / 8]))(btn);                              // Button::updateHotKeyLabel
    *st = code;
    void* box = *(void**)(b + 0x860);
    slog("G9.3f %s %p: label %s (%s); hot key %d -> %d, label box %p, enabled=%d/%d show=%d", what, btn, code >= 0 ? "shown" : "hidden",
         why.c_str(), before, *(int32_t*)(b + 0x6c4), box, b[0x6c0], b[0x6c1], b[0x6c2]);
}

// 1. HUD ammo button (and in G11.1, sabre QTE prompts), every battle frame (game thread, from run_pc_commands)
void g93f_tick(uint8_t* controls) {
    if (!controls) return;
    std::string why; int c = desired_code("ammo", &why);
    bind(*(void**)(controls + 0xa28), c, "HUD ammo button", why, g_align_hud);
    { std::string aw; int ac = desired_code("auto_battle", &aw);
      bind(*(void**)(controls + 0xa08), ac, "HUD auto battle button (0xa08)", aw, g_align_hud);
      bind(*(void**)(controls + 0xa10), ac, "HUD auto battle button (0xa10)", aw, g_align_hud); }
    static const struct { int off; const char *act, *what; } kAbBtns[4] = {
        {0xa98, "ab_view_left", "HUD AB view left"}, {0xaa0, "ab_view_right", "HUD AB view right"},
        {0xaa8, "ab_view_down", "HUD AB view down"}, {0xa30, "ab_speed", "HUD AB speed"}};
    for (auto& k : kAbBtns) { std::string w; int kc = desired_code(k.act, &w, true); bind(*(void**)(controls + k.off), kc, k.what, w, g_align_hud); }
#ifdef G161
    // G16.1: teleporter, armour shield and Tesla Shield (the game creates them and decides when they are visible)
    static const struct { int off; const char *act, *what; } kG161[3] = {
        {0x9f8, "take_cover", "HUD teleporter button"}, {0x9d0, "shield", "HUD shield button"}, {0xa00, "tesla_shield", "HUD Tesla Shield button"}};
    for (auto& k : kG161) { std::string w; int kc = desired_code(k.act, &w); bind(*(void**)(controls + k.off), kc, k.what, w, g_align_hud); }
#endif
#ifdef G111
    // G11.1 polish: ensure sabre QTE prompts (Controls+0xb28 critical, +0xb40 block) are visible in PC mode
    // and display their real key label from controls.ini (melee_critical / melee_block).
    static void* s_qte_btn[2] = {nullptr, nullptr};
    static int s_qte_code[2] = {-2, -2};
    static const int kQteOff[2] = {0xb28, 0xb40};
    static const char* kQteAct[2] = {"melee_critical", "melee_block"};
    static const char* kQteName[2] = {"QTE critical", "QTE block"};
    for (int i = 0; i < 2; ++i) {
        void* btn = *(void**)(controls + kQteOff[i]);
        if (btn != s_qte_btn[i]) {
            s_qte_btn[i] = btn;
            s_qte_code[i] = -2;
        }
        if (!is_button(btn)) continue;
        uint8_t* b = (uint8_t*)btn;
        int32_t vis = *(int32_t*)(b + 0x570);
        if (vis <= 0 && g_qte_set_vis) {
            g_qte_set_vis(btn, 1);
            slog("G11.1 %s %p: restored visibility (%d -> %d)", kQteName[i], btn, vis, *(int32_t*)(b + 0x570));
        }
        std::string qwhy;
        int qc = desired_code(kQteAct[i], &qwhy);
        if (s_qte_code[i] != qc) {
            int before = *(int32_t*)(b + 0x6c4);
            if (qc >= 0 || (g_kb_avail && *g_kb_avail)) {
                if (before != qc) ((PFN_bind)((*(void***)btn)[0xc30 / 8]))(btn, qc, true, false, false);
                if (qc >= 0) ((PFN_align)((*(void***)btn)[0xc28 / 8]))(btn, g_align_qte.h, g_align_qte.v, g_align_qte.dx, g_align_qte.dy, true);
            }
            ((PFN_upd)((*(void***)btn)[0xc78 / 8]))(btn);
            void* box = *(void**)(b + 0x860);
            if (qc >= 0 && box && g_qte_set_scale) {
                g_qte_set_scale(box, 2.2f, 2.2f, 1.0f);
            }
            s_qte_code[i] = qc;
            slog("G11.1 %s %p: key label %s (%s), vis=%d, hot key %d -> %d, box=%p (scale 2.2x)",
                 kQteName[i], btn, qc >= 0 ? "shown" : "hidden", qwhy.c_str(),
                 *(int32_t*)(b + 0x570), before, *(int32_t*)(b + 0x6c4), box);
        }
    }
#endif
}
// 2. AmmoWindow cards, when the window opens (game thread, from the G9.3e onOpen hook)
void g93f_ammo_window(void* win) {
    uint8_t* w = (uint8_t*)win;
    if (!readable(w + 0xf08, 0x18)) return;
#ifdef G1011
    g93f_forget();   // cards of an earlier opening may be gone; label the buttons of this opening from scratch
#endif
    uint8_t* end = w + 0xf10; size_t size = *(size_t*)(w + 0xf18);
    uint8_t* n = *(uint8_t**)(w + 0xf08);
    for (size_t i = 0; n && n != end && i < size && i < 16; ++i) {
        int type = *(int32_t*)(n + 0x20); void* btn = *(void**)(n + 0x28);
        if (type >= 500 && type <= 503 && is_button(btn) && *(int32_t*)((uint8_t*)btn + 0x880) == type) {
            char act[16], what[32]; snprintf(act, sizeof act, "ammo_%d", type - 499); snprintf(what, sizeof what, "ammo card %d (type %d)", type - 499, type);
            std::string why; bind(btn, desired_code(act, &why), what, why, g_align_card);
        } else slog("G9.3f AmmoWindow node %zu: type %d button %p not a card (skipped)", i, type, btn);
        // in-order successor (libc++ tree node: left +0, right +8, parent +0x10)
        uint8_t* r = *(uint8_t**)(n + 8);
        if (r) { while (*(uint8_t**)r) r = *(uint8_t**)r; n = r; }
        else { for (;;) { uint8_t* p = *(uint8_t**)(n + 0x10); if (*(uint8_t**)p == n) { n = p; break; } n = p; } }
    }
}

typedef void (SYSV* PFN_show_melee)(void*, void*);
static PFN_show_melee o_show_melee = nullptr;
static void* hook_prologue_93f(uint64_t off, const uint8_t* expect, size_t len, void* hook, const char* name) {
    uint8_t* t = GB + off;
    if (memcmp(t, expect, len) != 0) { slog("G9.3f %s: prologue mismatch at image+0x%llx, hook NOT installed", name, (unsigned long long)off); return nullptr; }
    uint8_t* br = (uint8_t*)VirtualAlloc(nullptr, 128, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!br) return nullptr;
    memcpy(br, t, len);
    br[len] = 0xFF; br[len + 1] = 0x25; memset(br + len + 2, 0, 4);
    uint64_t back = (uint64_t)(t + len);
    memcpy(br + len + 6, &back, 8);
    FlushInstructionCache(GetCurrentProcess(), br, 128);
    uint8_t j[32];
    j[0] = 0xFF; j[1] = 0x25; memset(j + 2, 0, 4);
    uint64_t h = (uint64_t)hook;
    memcpy(j + 6, &h, 8);
    memset(j + 14, 0x90, len - 14);
    DWORD old;
    if (!VirtualProtect(t, len, PAGE_EXECUTE_READWRITE, &old)) return nullptr;
    memcpy(t, j, len);
    VirtualProtect(t, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), t, len);
    slog("G9.3f %s: hooked image+0x%llx (%zu-byte prologue)", name, (unsigned long long)off, len);
    return br;
}
static SYSV void h_show_melee(void* self, void* enemy) {
    o_show_melee(self, enemy);
    g_melee_squad = self;
    void* btn = readable((uint8_t*)self + 0x740, 8) ? *(void**)((uint8_t*)self + 0x740) : nullptr;
    if (is_button(btn)) {
        std::string mw; int mc = desired_code("melee_engage", &mw);
        bind(btn, mc, "HUD melee engage button", mw, g_align_hud);
    }
}

void g93f_install(uint8_t* base, uint64_t (*find)(const char*)) {
    GB = base;
    static const uint8_t pro_show_melee[16] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x53, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00};
    o_show_melee = (PFN_show_melee)hook_prologue_93f(0xF12540, pro_show_melee, 16, (void*)&h_show_melee, "Squad::showMeleeLabel");
    void** kn = (void**)find("_ZN8Keyboard8keyNamesE");
    g_key_names = kn ? (const char* const*)kn : nullptr;
    g_kb_avail = (uint8_t*)find("_ZN8Keyboard11isAvailableE");
#ifdef G111
    g_qte_set_vis = (PFN_set_vis)find("_ZN13DisplayObject13setVisibilityEi");
    g_qte_set_scale = (PFN_set_scale)find("_ZN8Object3D8setScaleEfff");
#endif
    if (const char* e = getenv("NOBLEMEN_G93F_ALIGN"))   // test only: "h,v,dx,dy" to compare label corners without a rebuild
        if (sscanf(e, "%d,%d,%f,%f", &g_align_hud.h, &g_align_hud.v, &g_align_hud.dx, &g_align_hud.dy) == 4) slog("G9.3f HUD label alignment from NOBLEMEN_G93F_ALIGN");
    slog("G9.3f label alignment: HUD h=%d v=%d, cards h=%d v=%d (offset %.1f,%.1f)", g_align_hud.h, g_align_hud.v, g_align_card.h, g_align_card.v, g_align_hud.dx, g_align_hud.dy);
    std::string names;
    for (const char* a : {"ammo", "ammo_1", "ammo_2", "ammo_3", "ammo_4"}) {
        std::string k = platform_action_key_text(a); const char* f = nullptr; int c = engine_code(k, &f);
        names += std::string(a) + "=" + k + "->" + std::to_string(c) + " ";
    }
    slog("G9.3f installed: Keyboard::keyNames=%p isAvailable=%p; %s", (void*)g_key_names, (void*)g_kb_avail, names.c_str());
}
