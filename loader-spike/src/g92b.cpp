// G9.2 option B (built only into build/g92b.exe, -DG92B, on top of g91b). Memory only, every pointer/byte checked first.
// Decisions of the user (G9_DECISIONS.md, G9.2): remove the real-money GOLD tab and the gold "+"; key hide_gold_tab in
// run/startup.ini, section [startup], default on (the loader never creates the file).
//  1. CWStoreList::addCategory (CWStoreList vtable entry 0x16c48e8 only; the prep CWTechList keeps its own entry) skips
//     index 4 (GOLD). The caller destroys the by-value string itself, so skipping is safe.
//  2. Safety net: StorePanel::StorePanel(int, bool) (import slot 0x16ef220) and StorePanel::selectCategoryId (StorePanel
//     vtable entry 0x16b5b60) turn a request for category 4 into 0 (WAR SHOP).
//  3. Gold "+" of the top bar: TopMenuBar+0x638 is the gold box (CWCurrencyBox, confirmed by the tap sender); TopMenuBar::
//     onUpdate (vtable entry 0x15f2460) hides only its "+" child (box +0x960) with DisplayObject::setVisibility(0), and
//     TopMenuBar::onAddCurrency (entry 0x15f2490) ignores taps on the gold box (the silver box keeps its behaviour).
//  4. Not enough gold: in Game::cantAfford the gold branch (gold window "Get more gold!" -> store GOLD) is skipped by
//     jle -> jmp at 0x132c8e0; the game then takes its own path: the silver offer if silver is missing, otherwise its
//     generic "You can't afford it." (text 1088). This is the path the game itself uses in battle.
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>
#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
const std::string& g91_startup_ini_path();
static uint8_t* GB = nullptr;
static unsigned long long off_of(const void* p) { uint64_t v = (uint64_t)p, b = (uint64_t)GB; return v >= b ? v - b : 0; }
static bool rd(const void* p, void* out, size_t n) { SIZE_T got = 0; return ReadProcessMemory(GetCurrentProcess(), p, out, n, &got) && got == n; }
static bool swap_at(uint64_t at_off, uint64_t expect_off, void* repl, void** orig, const char* what) {
    void** at = (void**)(GB + at_off); void* expect = GB + expect_off;
    if (*at != expect) { slog("G9.2b %s NOT installed: image+0x%llx holds image+0x%llx, expected 0x%llx", what, (unsigned long long)at_off, off_of(*at), (unsigned long long)expect_off); return false; }
    DWORD old; if (!VirtualProtect(at, 8, PAGE_READWRITE, &old)) return false;
    *at = repl; VirtualProtect(at, 8, old, &old); if (orig) *orig = expect; return true;
}
static bool read_hide_key() {
    FILE* f = fopen(g91_startup_ini_path().c_str(), "rb"); if (!f) return true;
    bool on = true, sec = false; char line[256];
    while (fgets(line, sizeof line, f)) {
        std::string s(line); while (!s.empty() && strchr("\r\n \t", s.back())) s.pop_back();
        size_t b = s.find_first_not_of(" \t"); if (b == std::string::npos) continue; s = s.substr(b);
        if (s[0] == '#' || s[0] == ';') continue; if (s[0] == '[') { sec = (s == "[startup]"); continue; } if (!sec) continue;
        size_t eq = s.find('='); if (eq == std::string::npos) continue;
        std::string k = s.substr(0, eq), v = s.substr(eq + 1);
        while (!k.empty() && strchr(" \t", k.back())) k.pop_back(); size_t vb = v.find_first_not_of(" \t"); v = vb == std::string::npos ? "" : v.substr(vb);
#ifdef G92C
        if (k == "hide_real_money_tabs") on = !(v == "off" || v == "0");   // G9.2c: one key for GOLD and SPECIAL OFFERS
#else
        if (k == "hide_gold_tab") on = !(v == "off" || v == "0");
#endif
    }
    fclose(f); return on;
}
static const char* rtti_name(void* obj) {   // vtable[-1] -> typeinfo -> name
    void* vt = nullptr; void* ti = nullptr; const char* nm = nullptr;
    if (!obj || !rd(obj, &vt, 8) || !rd((uint8_t*)vt - 8, &ti, 8) || !rd((uint8_t*)ti + 8, &nm, 8)) return "?";
    return nm ? nm : "?";
}
typedef void (SYSV* PFN_addcat)(void*, void*, int);
typedef void (SYSV* PFN_spctor)(void*, int, bool);
typedef void (SYSV* PFN_selcat)(void*, int);
typedef void (SYSV* PFN_handler)(void*, void*);
typedef void (SYSV* PFN_setvis)(void*, int);
#ifdef G92C
static bool g_skip2 = false;   // set only when the onUpdate badge patch below is in place
#endif
static PFN_addcat o_addcat; static PFN_spctor o_spctor; static PFN_selcat o_selcat; static PFN_handler o_tmbupd, o_addcur; static PFN_setvis f_setvis;
static SYSV void h_addcat(void* self, void* str, int idx) {
    if (idx == 4) { slog("G9.2b store: GOLD tab (category 4) not added"); return; }
#ifdef G92C
    if (idx == 2 && g_skip2) { slog("G9.2c store: SPECIAL OFFERS tab (category 2) not added"); return; }
#endif
    o_addcat(self, str, idx);
}
static SYSV void h_spctor(void* self, int cat, bool b) {
    if (cat == 4) { slog("G9.2b store: StorePanel asked for category 4 (GOLD) -> 0 (WAR SHOP)"); cat = 0; }
#ifdef G92C
    if (cat == 2 && g_skip2) { slog("G9.2c store: StorePanel asked for category 2 (SPECIAL OFFERS) -> 3 (BATTLE PACKS)"); cat = 3; }
#endif
    o_spctor(self, cat, b);
}
static SYSV void h_selcat(void* self, int cat) {
    if (cat == 4) { slog("G9.2b store: selectCategoryId(4) (GOLD) -> 0 (WAR SHOP)"); cat = 0; }
#ifdef G92C
    if (cat == 2 && g_skip2) { slog("G9.2c store: selectCategoryId(2) (SPECIAL OFFERS) -> 3 (BATTLE PACKS)"); cat = 3; }
#endif
    o_selcat(self, cat);
}
static void* g_logged_tmb = nullptr;
static SYSV void h_tmbupd(void* self, void* ev) {
    o_tmbupd(self, ev);
    void* gold = nullptr; void* silver = nullptr;
    if (!rd((uint8_t*)self + 0x638, &gold, 8) || !rd((uint8_t*)self + 0x640, &silver, 8)) return;
    if (self != g_logged_tmb) {
        g_logged_tmb = self;
        slog("G9.2b top bar %p: +0x638 = %p (%s), +0x640 = %p (%s)", self, gold, gold ? rtti_name(gold) : "-", silver, silver ? rtti_name(silver) : "-");
    }
    static int no_hide = -1; if (no_hide < 0) { const char* v = getenv("NOBLEMEN_G92B_NO_HIDE"); no_hide = (v && *v == '1') ? 1 : 0;
        if (no_hide) slog("G9.2b test: NOBLEMEN_G92B_NO_HIDE=1 -> gold \"+\" left visible (confirmation of +0x638 only)"); }
    if (no_hide) return;
    // +0x638 is the whole gold box (CWCurrencyBox: icon, amount and "+"); the "+" is its child sprite +0x960
    // (icon_cancel.png, CWCurrencyBox::CWCurrencyBox 0xfd9255). Only that child is hidden; the box keeps the amount.
    void* plus = nullptr; if (!gold || !rd((uint8_t*)gold + 0x960, &plus, 8) || !plus) return;
    static void* s_logged_plus = nullptr; if (plus != s_logged_plus) { s_logged_plus = plus; slog("G9.2b top bar: gold box +0x960 = %p (%s)", plus, rtti_name(plus)); }
    int vis = 0; if (rd((uint8_t*)plus + 0x570, &vis, 4) && vis != 0) { f_setvis(plus, 0); slog("G9.2b top bar: gold \"+\" (box +0x960) hidden (visibility %d -> 0)", vis); }
}
static SYSV void h_addcur(void* self, void* ev) {
    void* sender = nullptr; void* gold = nullptr; void* silver = nullptr;
    rd((uint8_t*)ev + 0x10, &sender, 8); rd((uint8_t*)self + 0x638, &gold, 8); rd((uint8_t*)self + 0x640, &silver, 8);
    slog("G9.2b top bar: \"+\" tapped, sender %p = %s", sender, sender == gold ? "+0x638 (gold)" : sender == silver ? "+0x640 (silver)" : "other");
    static int no_hide = -1; if (no_hide < 0) { const char* v = getenv("NOBLEMEN_G92B_NO_HIDE"); no_hide = (v && *v == '1') ? 1 : 0; }
    if (sender == gold && !no_hide) { slog("G9.2b top bar: tap on the gold box ignored (its \"+\" is hidden; the store is opened by the cart)"); return; }
    o_addcur(self, ev);
}
void g92b_install(uint8_t* base, uint64_t (*find)(const char*)) {
    GB = base;
#ifdef G92C
    if (!read_hide_key()) { slog("G9.2c hide_real_money_tabs = off: GOLD and SPECIAL OFFERS tabs, gold \"+\" and the gold shortage window as original"); return; }
    slog("G9.2c hide_real_money_tabs = on (%s): GOLD and SPECIAL OFFERS tabs removed", g91_startup_ini_path().c_str());
#else
    if (!read_hide_key()) { slog("G9.2b hide_gold_tab = off: GOLD tab, gold \"+\" and the gold shortage window as original"); return; }
    slog("G9.2b hide_gold_tab = on (%s)", g91_startup_ini_path().c_str());
#endif
    f_setvis = (PFN_setvis)find("_ZN13DisplayObject13setVisibilityEi");
    int ok = 0;
    ok += swap_at(0x16c48e8, 0x1306c60, (void*)h_addcat, (void**)&o_addcat, "CWStoreList::addCategory");
    ok += swap_at(0x16ef220, 0x126c930, (void*)h_spctor, (void**)&o_spctor, "StorePanel ctor (import slot)");
    ok += swap_at(0x16b5b60, 0x126cc80, (void*)h_selcat, (void**)&o_selcat, "StorePanel::selectCategoryId");
    if (f_setvis && (uint64_t)f_setvis - (uint64_t)base == 0xd339f0) ok += swap_at(0x15f2460, 0xfdcad0, (void*)h_tmbupd, (void**)&o_tmbupd, "TopMenuBar::onUpdate");
    else slog("G9.2b DisplayObject::setVisibility not at the expected address -> gold \"+\" not hidden");
    ok += swap_at(0x15f2490, 0xfded30, (void*)h_addcur, (void**)&o_addcur, "TopMenuBar::onAddCurrency (log only)");
    uint8_t* at = base + 0x132c8e0; static const uint8_t ex[6] = {0x0f, 0x8e, 0xe1, 0x01, 0x00, 0x00}, rp[6] = {0xe9, 0xe2, 0x01, 0x00, 0x00, 0x90};
    if (memcmp(at, ex, 6) == 0) { DWORD old; if (VirtualProtect(at, 6, PAGE_EXECUTE_READWRITE, &old)) { memcpy(at, rp, 6); VirtualProtect(at, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), at, 6); ok++; } }
    else slog("G9.2b Game::cantAfford gold branch NOT changed: bytes at image+0x132c8e0 differ");
#ifdef G92C
    {   // CWStoreList::onUpdate reads the SPECIAL OFFERS tab badge (+0x838, set only by addCategory(2)) without a null check:
        // with the tab not created the badge block (hasSpecialOffer -> show/hide +0x838) is skipped, call -> jmp to 0x12f3ce2.
        uint8_t* u = base + 0x12f3cb9; static const uint8_t ue[5] = {0xe8, 0x92, 0xf6, 0x22, 0x00}, ur[5] = {0xe9, 0x24, 0x00, 0x00, 0x00};
        if (memcmp(u, ue, 5) == 0) { DWORD old; if (VirtualProtect(u, 5, PAGE_EXECUTE_READWRITE, &old)) { memcpy(u, ur, 5); VirtualProtect(u, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), u, 5); g_skip2 = true;
            slog("G9.2c CWStoreList::onUpdate: SPECIAL OFFERS badge block skipped (image+0x12f3cb9)"); } }
        else { slog("G9.2c CWStoreList::onUpdate bytes at image+0x12f3cb9 differ: SPECIAL OFFERS tab kept (not safe to remove)"); }
    }
#endif
    slog("G9.2b installed %d of 6 parts: GOLD tab removed, category 4 -> 0, gold \"+\" hidden, not enough gold -> game's \"You can't afford it.\" path", ok);
}
