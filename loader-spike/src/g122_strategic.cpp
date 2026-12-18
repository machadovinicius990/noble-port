// G12.2: Strategic map End Turn keyboard shortcut (-DG122, built only into build/g122.exe).
// - Reads [strategic] end_turn=<KEY> from controls.ini (read-only, default ENTER / VK_RETURN).
// - Fires WorldMapScreen::onEndTurn(wms, &valid_event) with a real Event constructed via
//   Event::Event(0, endTurnButton) (never nullptr), respecting all native engine guards:
//   OriginApplication::isWindowOpen(true), GameTutorial::tutorialObj, UpgradeCard::selectedCard,
//   WorldMapScreen+0x8e0, WorldMap+0xc0 (team of the turn) == +0xc4 (local team), +0xbc (turn phase) != 2,
//   WorldMapEnvironment+0x820 (anim timer), (g122b: g122 required +0xc4 == 0, never true, so Enter never fired)
//   and endTurnButton (WorldMapScreen+0x910) visible.
// - Appends " [<KEY>]" to Text::get(495/496/497) inside WorldMapScreen (both English and Portuguese).
#include <windows.h>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
bool platform_pc_mode();
bool platform_in_battle();
const std::string& platform_controls_ini_path();

extern bool g99f_active();
extern bool g99b_options_open();
extern bool g96d_panel_open();
extern bool g104c_confirm_open();

static uint8_t* G122_GB = nullptr;
static bool rd122(const void* p, void* out, size_t n) {
    SIZE_T got = 0;
    return p && ReadProcessMemory(GetCurrentProcess(), p, out, n, &got) && got == n;
}

typedef void (SYSV* PFN_on_end_turn)(void* wms, void* ev);
typedef void (SYSV* PFN_event_ctor)(void* ev, int type, void* target);
typedef void (SYSV* PFN_event_dtor)(void* ev);
typedef bool (SYSV* PFN_is_win_open)(void* app, bool include_closing);
typedef bool (SYSV* PFN_can_attack)(void* wm);

static PFN_on_end_turn f_on_end_turn = nullptr;
static PFN_event_ctor  f_event_ctor  = nullptr;
static PFN_event_dtor  f_event_dtor  = nullptr;
static PFN_is_win_open f_is_win_open = nullptr;
typedef void* (SYSV* PFN_open_panel)(void* bar);
static PFN_open_panel  f_open_panel  = nullptr;   // TopMenuBar::getOpenPanel: store, headquarters, armory... are panels, not windows
static void** p_bar_ptr = nullptr;                // TopMenuBar::current

static void** p_wms_ptr      = nullptr; // Game::worldMapScreen (0x183c8e0)
static void** p_wme_ptr      = nullptr; // Game::worldMapEnvironment (0x183c8f8)
static void** p_sel_card_ptr = nullptr; // UpgradeCard::selectedCard (0x183c788)
static void** p_tut_obj_ptr  = nullptr; // GameTutorial::tutorialObj (0x183c7d8)
static void** p_app_ptr      = nullptr; // OriginApplication::instance / app (GOT 0x16d7ad0)

static std::atomic<int>  g122_vk{VK_RETURN};
static std::string       g122_label = "ENTER";
static std::atomic<bool> g122_ready{false};
static std::atomic<bool> g122_on_map{false};
static std::atomic<const char*> g122_last_why{"init"};
static std::atomic<int>  g122_req{0};

static int parse_vk_name(const std::string& raw, std::string& norm_out) {
    std::string u;
    for (char c : raw) if (!isspace((unsigned char)c)) u.push_back((char)toupper((unsigned char)c));
    if (u.empty()) return 0;
    norm_out = u;
    if (u == "ENTER" || u == "RETURN") { norm_out = "ENTER"; return VK_RETURN; }
    if (u == "SPACE") return VK_SPACE;
    if (u == "TAB") return VK_TAB;
    if (u == "BACKSPACE") return VK_BACK;
    if (u.size() == 1 && ((u[0] >= 'A' && u[0] <= 'Z') || (u[0] >= '0' && u[0] <= '9'))) return (int)(unsigned char)u[0];
    if (u.size() >= 2 && u[0] == 'F') {
        int fn = atoi(u.c_str() + 1);
        if (fn >= 1 && fn <= 12) return VK_F1 + (fn - 1);
    }
    return 0;
}

#ifdef G122C
// G12.2c: pan keys of the strategic map, [strategic] pan_up/pan_left/pan_down/pan_right (read-only, default W A S D)
static const char* const g122c_pan_name[4] = {"pan_up", "pan_left", "pan_down", "pan_right"};
static int g122c_pan_vk[4] = {'W', 'A', 'S', 'D'};
static void g122c_parse_pan_key(const std::string& k, const std::string& v) {
    for (int i = 0; i < 4; ++i) if (k == g122c_pan_name[i]) {
        std::string norm; const int vk = parse_vk_name(v, norm);
        if (vk) g122c_pan_vk[i] = vk;
        else slog("G12.2c controls: invalid [strategic] %s='%s' -> keeping %c", k.c_str(), v.c_str(), g122c_pan_vk[i]);
    }
}
#endif

static void load_strategic_key_from_ini() {
    const std::string& ini = platform_controls_ini_path();
    g122_vk.store(VK_RETURN, std::memory_order_release);
    g122_label = "ENTER";
    FILE* f = fopen(ini.c_str(), "rb");
    if (!f) {
        slog("G12.2 controls: %s absent -> [strategic] end_turn=ENTER (default)", ini.c_str());
        return;
    }
    bool in_sec = false;
    char line[256];
    bool found = false;
    while (fgets(line, sizeof line, f)) {
        std::string s(line);
        while (!s.empty() && strchr("\r\n \t", s.back())) s.pop_back();
        size_t b = s.find_first_not_of(" \t");
        if (b == std::string::npos) continue;
        s = s.substr(b);
        if (s[0] == '#' || s[0] == ';') continue;
        if (s[0] == '[') { in_sec = (s == "[strategic]"); continue; }
        if (!in_sec) continue;
        size_t eq = s.find('=');
        if (eq == std::string::npos) continue;
        std::string k = s.substr(0, eq), v = s.substr(eq + 1);
        while (!k.empty() && strchr(" \t", k.back())) k.pop_back();
        size_t vb = v.find_first_not_of(" \t");
        v = (vb == std::string::npos) ? "" : v.substr(vb);
#ifdef G122C
        g122c_parse_pan_key(k, v);
#endif
        if (k == "end_turn") {
            std::string norm;
            int vk = parse_vk_name(v, norm);
            if (vk != 0) {
                g122_vk.store(vk, std::memory_order_release);
                g122_label = norm;
                found = true;
            } else {
                slog("G12.2 controls: invalid [strategic] end_turn='%s' -> keeping default ENTER", v.c_str());
            }
        }
    }
    fclose(f);
    slog("G12.2 controls: [strategic] end_turn=%s (vk=0x%x, source=%s)",
         g122_label.c_str(), g122_vk.load(std::memory_order_acquire), found ? ini.c_str() : "default");
}

int g122_end_turn_vk() { return g122_vk.load(std::memory_order_acquire); }
const std::string& g122_end_turn_label() { return g122_label; }
extern "C" const char* g122_end_turn_label_c() { return g122_label.c_str(); }
bool g122_strategic_ready() { return g122_ready.load(std::memory_order_acquire); }
bool g122_on_worldmap() { return g122_on_map.load(std::memory_order_acquire); }
const char* g122_block_reason() { return g122_last_why.load(std::memory_order_acquire); }
void g122_request_end_turn() { g122_req.store(1, std::memory_order_release); }

#ifdef G122C
static void g122c_install(uint64_t (*find)(const char*));
static void g122c_frame();
#endif
#ifdef G122_TESTLANG
static uint64_t (*g122_findp)(const char*) = nullptr;
uint64_t g122_find(const char* n) { return g122_findp ? g122_findp(n) : 0; }
#endif
void g122_install(uint8_t* base, uint64_t (*find)(const char*)) {
#ifdef G122_TESTLANG
    g122_findp = find;
#endif
    G122_GB = base;
    f_on_end_turn  = (PFN_on_end_turn)find("_ZN14WorldMapScreen9onEndTurnEP5Event");
    f_event_ctor   = (PFN_event_ctor)find("_ZN5EventC1EiP15EventDispatcher");
    f_event_dtor   = (PFN_event_dtor)find("_ZN5EventD1Ev");
    f_is_win_open  = (PFN_is_win_open)find("_ZN17OriginApplication12isWindowOpenEb");
    f_open_panel   = (PFN_open_panel)find("_ZN10TopMenuBar12getOpenPanelEv");
    p_bar_ptr      = (void**)find("_ZN10TopMenuBar7currentE");
    p_wms_ptr      = (void**)find("_ZN4Game14worldMapScreenE");
    p_wme_ptr      = (void**)find("_ZN4Game19worldMapEnvironmentE");
    p_sel_card_ptr = (void**)find("_ZN11UpgradeCard12selectedCardE");
    p_tut_obj_ptr  = (void**)find("_ZN12GameTutorial11tutorialObjE");
    // OriginApplication::app global pointer via GOT 0x16d7ad0 (verified in DataManager::save / AndroidOSPluginDataManager)
    p_app_ptr      = *(void***)(base + 0x16d7ad0);
    load_strategic_key_from_ini();
#ifdef G122C
    g122c_install(find);
#endif
    slog("G12.2 strategic End Turn ready: onEndTurn=%p eventCtor=%p isWinOpen=%p wms@%p wme@%p card@%p tut@%p",
         (void*)f_on_end_turn, (void*)f_event_ctor, (void*)f_is_win_open,
         (void*)p_wms_ptr, (void*)p_wme_ptr, (void*)p_sel_card_ptr, (void*)p_tut_obj_ptr);
}

static bool eval_strategic_can_end_turn(void** out_wms, void** out_btn, int* out_phase, const char** why_blocked) {
    if (!platform_pc_mode()) { if (why_blocked) *why_blocked = "touch_mode"; return false; }
    if (platform_in_battle()) { if (why_blocked) *why_blocked = "in_battle"; return false; }
    if (g99f_active()) { if (why_blocked) *why_blocked = "director_mode"; return false; }
    if (g99b_options_open()) { if (why_blocked) *why_blocked = "options_open"; return false; }
    if (g96d_panel_open()) { if (why_blocked) *why_blocked = "pc_controls_open"; return false; }
    if (g104c_confirm_open()) { if (why_blocked) *why_blocked = "display_confirm_open"; return false; }

    void* wms = nullptr;
    if (!p_wms_ptr || !rd122(p_wms_ptr, &wms, 8) || !wms) { if (why_blocked) *why_blocked = "no_worldmap_screen"; return false; }
    void* wme = nullptr;
    if (!p_wme_ptr || !rd122(p_wme_ptr, &wme, 8) || !wme) { if (why_blocked) *why_blocked = "no_worldmap_env"; return false; }

    // Check native open windows (Victory, Defeat, Alerts, Messages, Confirm, Store, Battle prep, Options, etc.)
    void* app = nullptr;
    if (p_app_ptr && f_is_win_open && rd122(p_app_ptr, &app, 8) && app) {
        if (f_is_win_open(app, true)) { if (why_blocked) *why_blocked = "native_window_open"; return false; }
    }
    // Check menu panels over the map (store, upgrades, hero...): isWindowOpen does not count them
    void* bar = nullptr;
    if (p_bar_ptr && f_open_panel && rd122(p_bar_ptr, &bar, 8) && bar) {
        if (f_open_panel(bar)) { if (why_blocked) *why_blocked = "menu_panel_open"; return false; }
    }
    // Check active tutorial overlay
    void* tut = nullptr;
    if (p_tut_obj_ptr && rd122(p_tut_obj_ptr, &tut, 8) && tut) { if (why_blocked) *why_blocked = "tutorial_open"; return false; }
    // Check card selection active
    void* card = nullptr;
    if (p_sel_card_ptr && rd122(p_sel_card_ptr, &card, 8) && card) { if (why_blocked) *why_blocked = "card_selected"; return false; }

    // Card opened from the hand but not used yet: selectedCard is still null; the hand list is WorldMapScreen+0x990
    // (next +8, value +0x10) and card+0x93a = opened, the field WorldMapScreen::onCardSelect(nullptr) 0x12c17c4 looks for
    {
        uint8_t* const head = (uint8_t*)wms + 0x990; uint8_t* node = nullptr;
        bool list_ok = rd122(head + 8, &node, 8);
        for (int i = 0; list_ok && node != head && i < 64; ++i) {
            void* c = nullptr; uint8_t opened = 0;
            if (!node || !rd122(node + 0x10, &c, 8) || (c && !rd122((uint8_t*)c + 0x93a, &opened, 1))) { list_ok = false; break; }
            if (opened) { if (why_blocked) *why_blocked = "card_open"; return false; }
            if (!rd122(node + 8, &node, 8)) list_ok = false;
        }
        if (!list_ok) { if (why_blocked) *why_blocked = "card_list_unreadable"; return false; }
    }

    // Check WorldMapScreen internal guards (matching WorldMapScreen::onEndTurn 0x12c24e0..0x12c2e13)
    uint8_t busy = 1;
    if (!rd122((uint8_t*)wms + 0x8e0, &busy, 1) || busy != 0) { if (why_blocked) *why_blocked = "wms_busy"; return false; }
    void* wm = nullptr;
    if (!rd122((uint8_t*)wms + 0x8e8, &wm, 8) || !wm) { if (why_blocked) *why_blocked = "no_worldmap"; return false; }
    // Same tests as WorldMapScreen::onEndTurn 0x12c2ddb..0x12c2df4: [+0xc0] == [+0xc4] and [+0xbc] != 2
    int32_t cur_team = -1, local_team = -2, phase = -1;
    if (!rd122((uint8_t*)wm + 0xc0, &cur_team, 4) || !rd122((uint8_t*)wm + 0xc4, &local_team, 4) || cur_team != local_team) { if (why_blocked) *why_blocked = "ai_turn"; return false; }
    if (!rd122((uint8_t*)wm + 0xbc, &phase, 4) || phase == 2) { if (why_blocked) *why_blocked = "attack_phase_running"; return false; }

    float anim_t = 0.f;
    if (rd122((uint8_t*)wme + 0x820, &anim_t, 4) && anim_t > 0.f) { if (why_blocked) *why_blocked = "map_animating"; return false; }

    // Check End Turn LabelButton at WorldMapScreen+0x910 is present and visible
    void* btn = nullptr;
    if (!rd122((uint8_t*)wms + 0x910, &btn, 8) || !btn) { if (why_blocked) *why_blocked = "no_endturn_btn"; return false; }
    float btn_alpha = 0.f;
    if (rd122((uint8_t*)btn + 0x2b8, &btn_alpha, 4) && btn_alpha <= 0.05f) { if (why_blocked) *why_blocked = "btn_hidden"; return false; }

    if (out_wms) *out_wms = wms;
    if (out_btn) *out_btn = btn;
    if (out_phase) *out_phase = phase;
    return true;
}

#ifdef G122_TESTLANG
// Test build only (g122b_pt.exe): switch the game to Portuguese with the game's own Game::setLanguage, in memory, for label captures
extern uint64_t g122_find(const char*);
static void g122_test_language() {
    static int n = 0;
    if (++n != 240) return;
    typedef int (SYSV* PFN_iso)(const void*); typedef bool (SYSV* PFN_setl)(int);
    PFN_iso iso = (PFN_iso)g122_find("_ZN4Text22getLanguageFromIsoCodeERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE");
    PFN_setl setl = (PFN_setl)g122_find("_ZN4Game11setLanguageEi");
    alignas(16) uint8_t str[24] = {2 << 1, 'p', 't', 0};   // libc++ short string
    const int id = iso ? iso(str) : -1;
    // AndroidOSPluginDevice::_hasLanguage -> true (in memory): the fake Java lists no app language, so only English is accepted
    uint8_t* has = (uint8_t*)g122_find("_ZN21AndroidOSPluginDevice12_hasLanguageEi");
    if (has) { static const uint8_t ret1[3] = {0xB0, 0x01, 0xC3}; memcpy(has, ret1, 3); FlushInstructionCache(GetCurrentProcess(), has, 3); }
    const bool ok = setl && id > 0 && setl(id);
    slog("G12.2 TEST language pt -> id %d, Game::setLanguage=%d", id, (int)ok);
}
#endif

void g122_frame() {
#ifdef G122_TESTLANG
    g122_test_language();
#endif
    void* wms_chk = nullptr;
    const bool on_map = (p_wms_ptr && rd122(p_wms_ptr, &wms_chk, 8) && wms_chk != nullptr);
    g122_on_map.store(on_map, std::memory_order_release);
    void* wms = nullptr;
    void* btn = nullptr;
    int phase = -1;
    const char* why = "ok";
    const bool ok = eval_strategic_can_end_turn(&wms, &btn, &phase, &why);
    g122_ready.store(ok, std::memory_order_release);
    g122_last_why.store(ok ? "ok" : (why ? why : "blocked"), std::memory_order_release);

#ifdef G122C
    g122c_frame();
#endif
    if (g122_req.exchange(0, std::memory_order_acq_rel) == 0) return;

    if (!ok || !wms || !btn || !f_on_end_turn || !f_event_ctor) {
        slog("G12.2 End Turn IGNORED on game thread (reason=%s)", why ? why : "not_ready");
        return;
    }

    // Check if canEnterAttackPhase() (WorldMap vtable+0x370) is true before firing, for clear logging
    int can_atk = -1;
    void* wm = nullptr;
    if (rd122((uint8_t*)wms + 0x8e8, &wm, 8) && wm) {
        void** vt = nullptr;
        if (rd122(wm, &vt, 8) && vt) {
            PFN_can_attack fn = nullptr;
            if (rd122((uint8_t*)vt + 0x370, &fn, 8) && fn) can_atk = fn(wm) ? 1 : 0;
        }
    }

    // Build a valid Event(0, endTurnButton) — never pass nullptr!
    alignas(16) uint8_t ev_buf[128] = {};
    f_event_ctor(ev_buf, 0, btn);
    slog("G12.2 End Turn FIRED via key [%s]: wms=%p btn=%p phase_before=%d canEnterAttackPhase=%d",
         g122_label.c_str(), wms, btn, phase, can_atk);
    f_on_end_turn(wms, ev_buf);
    if (f_event_dtor) f_event_dtor(ev_buf);

    int phase_after = -1, team_after = -1;
    if (wm) {
        rd122((uint8_t*)wm + 0xbc, &phase_after, 4);
        rd122((uint8_t*)wm + 0xc0, &team_after, 4);
    }
    slog("G12.2 End Turn AFTER: phase=%d -> %d, currentTeam=%d", phase, phase_after, team_after);
}

#ifdef G122C
// ---------------------------------------------------------------------------------------------------------------------
// G12.2c (build/g122c.exe): WASD pan of the strategic map and Esc -> Options on the Hub and on the map.
// - Pan: WorldMapEnvironment::scroll(dx, dz) (0x10813f0), the function update() calls with the mouse drag; it applies the
//   map limits itself. Called on the game thread. No camera field is written here.
// - Esc: TopMenuBar::onClose(Event*) (0xfde030) with this = TopMenuBar::current and Event(0x793, button at +0x5e8), what
//   the listener of the gear button receives. No panel open: it opens the pause window (G9.8 turns it into Options).
//   A panel open (store, headquarters...): the same button is the back arrow and the call closes the panel.
// - Anything else on top (native window, tutorial, opened card, TO BATTLE!): Esc goes on as before, never to Options.
#include <cmath>
bool java_keyboard_open();   // shims.cpp

typedef void (SYSV* PFN_scroll)(void* wme, float dx, float dz);
typedef void (SYSV* PFN_bar_ev)(void* bar, void* ev);
static PFN_scroll f_scroll = nullptr;
static PFN_bar_ev f_bar_close = nullptr;
static std::atomic<bool> g122c_held[4] = {};
static std::atomic<bool> g122c_pan_ready{false};
static std::atomic<const char*> g122c_pan_why{"init"};
static std::atomic<int> g122c_esc_mode{0};   // 0 = not ours, 1 = open Options, 2 = close the open panel
static std::atomic<const char*> g122c_esc_why{"init"};
static std::atomic<int> g122c_esc_req{0};

static void g122c_install(uint64_t (*find)(const char*)) {
    const uint64_t b = (uint64_t)G122_GB;
    uint64_t a = find("_ZN19WorldMapEnvironment6scrollEff");
    if (a == b + 0x10813f0) f_scroll = (PFN_scroll)a; else slog("G12.2c: WorldMapEnvironment::scroll not at the expected address -> no pan");
    a = find("_ZN10TopMenuBar7onCloseEP5Event");
    if (a == b + 0xfde030) f_bar_close = (PFN_bar_ev)a; else slog("G12.2c: TopMenuBar::onClose not at the expected address -> Esc unchanged");
    for (int i = 0; i < 4; ++i) if (g122c_pan_vk[i] == g122_vk.load()) slog("G12.2c controls: %s uses the end_turn key; end_turn wins", g122c_pan_name[i]);
    slog("G12.2c ready: pan=%d esc=%d keys up/left/down/right = 0x%x 0x%x 0x%x 0x%x", f_scroll != nullptr, f_bar_close != nullptr,
         g122c_pan_vk[0], g122c_pan_vk[1], g122c_pan_vk[2], g122c_pan_vk[3]);
}

// window thread: focus lost, Alt, options... (also the game thread when something opens over the map)
void g122c_clear(const char* why) {
    bool any = false;
    for (auto& h : g122c_held) any |= h.exchange(false);
    if (any) slog("G12.2c pan keys released (%s)", why);
}
// window thread; true = key consumed
bool g122c_key(int vk, bool down, bool repeat) {
    int idx = -1;
    for (int i = 0; i < 4; ++i) if (g122c_pan_vk[i] == vk) idx = i;
    if (idx < 0) return false;
    if (!down) return g122c_held[idx].exchange(false);
    if (!g122c_pan_ready.load(std::memory_order_acquire)) {
        if (!repeat && g122_on_map.load()) slog("G12.2c pan BLOCKED (reason=%s)", g122c_pan_why.load());
        return false;
    }
    if (!repeat) g122c_held[idx].store(true);   // a repeat never starts the pan: after a block the key must be pressed again
    return true;
}
// window thread; true = Esc handled here
bool g122c_esc() {
    const int m = g122c_esc_mode.load(std::memory_order_acquire);
    if (m == 0) { slog("G12.2c Esc not used (reason=%s)", g122c_esc_why.load()); return false; }
    g122c_esc_req.store(m, std::memory_order_release);
    return true;
}

static void* g122c_bar() {
    void* bar = nullptr; void* vt = nullptr;
    if (!p_bar_ptr || !rd122(p_bar_ptr, &bar, 8) || !bar || !rd122(bar, &vt, 8) || vt != G122_GB + 0x15f1be0) return nullptr;
    return bar;
}
// Something on top of the Hub/map? (panel = a TopMenuBar panel is open and nothing is above it)
static const char* g122c_covered(void* wms, bool* panel) {
    *panel = false;
    if (g99f_active()) return "director_mode";
    if (g99b_options_open()) return "options_open";
    if (g96d_panel_open()) return "pc_controls_open";
    if (g104c_confirm_open()) return "display_confirm_open";
    if (java_keyboard_open()) return "text_box_open";
    void* app = nullptr;
    if (p_app_ptr && f_is_win_open && rd122(p_app_ptr, &app, 8) && app && f_is_win_open(app, true)) return "native_window_open";
    void* o = nullptr;
    if (p_tut_obj_ptr && rd122(p_tut_obj_ptr, &o, 8) && o) return "tutorial_open";
    if (wms) {
        if (p_sel_card_ptr && rd122(p_sel_card_ptr, &o, 8) && o) return "card_selected";
        uint8_t* const head = (uint8_t*)wms + 0x990; uint8_t* node = nullptr;
        if (!rd122(head + 8, &node, 8)) return "card_list_unreadable";
        for (int i = 0; node != head && i < 64; ++i) {
            void* c = nullptr; uint8_t opened = 0;
            if (!node || !rd122(node + 0x10, &c, 8) || (c && !rd122((uint8_t*)c + 0x93a, &opened, 1))) return "card_list_unreadable";
            if (opened) return "card_open";
            if (!rd122(node + 8, &node, 8)) return "card_list_unreadable";
        }
        uint8_t busy = 1;
        if (!rd122((uint8_t*)wms + 0x8e0, &busy, 1) || busy) return "wms_busy";
    }
    if (f_open_panel && f_open_panel(nullptr)) { *panel = true; return "menu_panel_open"; }
    return nullptr;
}

static void g122c_frame() {
    static float s_vx = 0.f, s_vz = 0.f, s_ex = 0.f, s_ez = 0.f;
    static bool s_moving = false; static ULONGLONG s_last = 0, s_log = 0; static int s_stable = 0, s_ext = 0; static float s_ext_max = 0.f;
    static int s_lim = 0;
    const ULONGLONG now = GetTickCount64();
    float dt = (float)(now - s_last) * 0.001f; s_last = now;
    if (dt > 0.05f) dt = 0.05f;

    void* wms = nullptr; void* wme = nullptr; void* bar = nullptr;
    if (p_wms_ptr) rd122(p_wms_ptr, &wms, 8);
    if (p_wme_ptr) rd122(p_wme_ptr, &wme, 8);
    const char* base_why = nullptr;
    void* env = nullptr; void* evt = nullptr;
    if (rd122(G122_GB + 0x183c8d0, &env, 8) && env) rd122(env, &evt, 8);
    if (!platform_pc_mode()) base_why = "touch_mode";
    else if (platform_in_battle() || evt == G122_GB + 0x15c0a20) base_why = "in_battle";
    else if (!(bar = g122c_bar())) base_why = "no_menu_bar";
    bool panel = false;
    const char* why = base_why ? base_why : g122c_covered(wms, &panel);
    uint8_t starting = 0;
    if (!why && wme && (!rd122((uint8_t*)wme + 0x81c, &starting, 1) || starting)) why = "battle_starting";

    // --- Esc
    int mode = !f_bar_close || base_why ? 0 : !why ? 1 : panel ? 2 : 0;
    if (mode) { if (s_stable < 10) { ++s_stable; mode = 0; } } else s_stable = 0;   // 10 free frames: not in the middle of a transition
    g122c_esc_why.store(why ? why : mode ? "ok" : "settling");
    g122c_esc_mode.store(mode, std::memory_order_release);
    const int req = g122c_esc_req.exchange(0);
    if (req) {
        void* btn = nullptr;
        if (req != mode || !rd122((uint8_t*)bar + 0x5e8, &btn, 8) || !btn || !f_event_ctor) slog("G12.2c Esc dropped on the game thread (reason=%s)", why ? why : "state changed");
        else {
            alignas(16) uint8_t ev[128] = {};
            f_event_ctor(ev, 0x793, btn);
            slog("G12.2c Esc -> TopMenuBar::onClose(this=%p, Event 0x793 from the gear button %p): %s", bar, btn, mode == 1 ? "open Options" : "close the open panel");
            f_bar_close(bar, ev);
            if (f_event_dtor) f_event_dtor(ev);
            s_stable = 0; g122c_esc_mode.store(0); why = "esc_just_used";
        }
    }

    // --- Pan
    if (!why && (!wms || !wme)) why = "not_on_map";
    void* cam = nullptr; void* map = nullptr; float zoom = 1.f;
    if (!why && (!rd122((uint8_t*)wme + 0x5b8, &cam, 8) || !cam || !rd122((uint8_t*)wme + 0x948, &map, 8) || !map || !f_scroll)) why = "no_camera";
    // Own turn only: measured in the enemy turn, the game recentres the view on every enemy action (jumps up to 386 units a
    // frame). Same test as WorldMapEnvironment::onInput 0x107bc35..0x107bc4c, which ignores the mouse drag then.
    int32_t team = -1, local = -2; void* wm = nullptr; float anim = 0.f;
    if (!why && (!rd122((uint8_t*)wms + 0x8e8, &wm, 8) || !wm || !rd122((uint8_t*)wm + 0xc0, &team, 4) || !rd122((uint8_t*)wm + 0xc4, &local, 4) || team != local)) why = "enemy_turn";
    if (!why) rd122((uint8_t*)wme + 0x820, &anim, 4);
    g122c_pan_why.store(why ? why : "ok");
    g122c_pan_ready.store(!why, std::memory_order_release);
    if (why) { g122c_clear(why); if (s_moving) { slog("G12.2c pan stop (blocked: %s)", why); s_moving = false; } s_vx = s_vz = 0.f; return; }

    if (anim > 0.f) { s_vx = s_vz = 0.f; if (s_moving) { s_moving = false; slog("G12.2c pan paused (map_animating)"); } return; }   // the keys stay held

    float ix = (g122c_held[3].load() ? 1.f : 0.f) - (g122c_held[1].load() ? 1.f : 0.f);
    float iz = (g122c_held[2].load() ? 1.f : 0.f) - (g122c_held[0].load() ? 1.f : 0.f);
    const bool any = ix != 0.f || iz != 0.f;
    if (!any && !s_moving) return;
    const float len = sqrtf(ix * ix + iz * iz); if (len > 1.f) { ix /= len; iz /= len; }
    rd122((uint8_t*)cam + 0x648, &zoom, 4); if (!(zoom > 0.2f && zoom < 5.f)) zoom = 1.f;
    const float spd = 2000.f / zoom, k = 1.f - expf(-14.f * dt);   // world units/s (a tile is 660); zoomed out = faster
    s_vx += (ix * spd - s_vx) * k; s_vz += (iz * spd - s_vz) * k;
    if (!any && fabsf(s_vx) < 5.f && fabsf(s_vz) < 5.f) s_vx = s_vz = 0.f;
    auto pos = [&](float* x, float* z) {   // view position relative to the map (scroll moves the camera or the map table)
        float cx = 0, cz = 0, mx = 0, mz = 0;
        rd122((uint8_t*)cam + 0x630, &cx, 4); rd122((uint8_t*)cam + 0x638, &cz, 4); rd122((uint8_t*)map + 0x98, &mx, 4); rd122((uint8_t*)map + 0xa0, &mz, 4);
        *x = cx - mx; *z = cz - mz; };
    float x0, z0, x1, z1; pos(&x0, &z0);
    if (!s_moving) { s_moving = true; s_ext = 0; s_ext_max = 0.f; s_lim = 0; s_log = now; slog("G12.2c pan start: view=(%.0f,%.0f) zoom=%.2f", x0, z0, zoom); }
    else { const float d = fmaxf(fabsf(x0 - s_ex), fabsf(z0 - s_ez)); if (d > 1.f) { ++s_ext; if (d > s_ext_max) s_ext_max = d; } }   // the game moved the view itself
    const float dx = s_vx * dt, dz = s_vz * dt;
    f_scroll(wme, dx, dz);
    pos(&x1, &z1); s_ex = x1; s_ez = z1;
    if (fabsf(dx) > 0.5f && fabsf(x1 - x0) < 0.25f * fabsf(dx)) { s_vx = 0.f; const int f = dx < 0 ? 1 : 2; if (!(s_lim & f)) { s_lim |= f; slog("G12.2c pan LIMIT %s: view=(%.1f,%.1f) zoom=%.2f", dx < 0 ? "left" : "right", x1, z1, zoom); } }
    if (fabsf(dz) > 0.5f && fabsf(z1 - z0) < 0.25f * fabsf(dz)) { s_vz = 0.f; const int f = dz < 0 ? 4 : 8; if (!(s_lim & f)) { s_lim |= f; slog("G12.2c pan LIMIT %s: view=(%.1f,%.1f) zoom=%.2f", dz < 0 ? "up" : "down", x1, z1, zoom); } }
    if (now - s_log >= 250) { s_log = now; slog("G12.2c pan: view=(%.0f,%.0f) v=(%.0f,%.0f) moved_by_game=%d (max %.0f) zoom=%.2f", x1, z1, s_vx, s_vz, s_ext, s_ext_max, zoom); }
    if (!any && s_vx == 0.f && s_vz == 0.f) { s_moving = false; slog("G12.2c pan stop: view=(%.1f,%.1f) moved_by_game=%d (max %.0f)", x1, z1, s_ext, s_ext_max); }
}
#endif
