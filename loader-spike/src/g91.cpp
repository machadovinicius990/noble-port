// G9.1: fast open (built only into build/g91.exe, -DG91, on top of g94e). Memory only; the library file is never written.
// TopLayerCW::onLoadFinished (0x11d12c0) calls itself again every 0.25 s while (1) a window is open, (2) the Google Play
// authentication is not resolved, or (3) the Firebase login is not resolved AND less than 15 s have passed. Offline,
// rule 3 only ends by the clock (~13 s of fixed wait on the title screen). The conditional jump of rule 3 at 0x11d1319
// (jbe 0x11d13e2, 6 bytes 0f 86 c3 00 00 00) becomes a direct jump to the same target (e9 c4 00 00 00 90). Rules 1 and 2
// keep working; the game then follows the same path it takes today after the 15 s. Bytes checked before; if they differ,
// nothing is written. Decision of the user (G9_DECISIONS.md, G9.1): option B; key fast_open in run/startup.ini, section
// [startup], default on; the file is read only if it exists (the loader never creates it).
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>
void slog(const char* fmt, ...);
static std::string g_startup_ini = "run/startup.ini";
void g91_set_startup_ini(const std::string& p) { g_startup_ini = p; }
#ifdef G92B
const std::string& g91_startup_ini_path() { return g_startup_ini; }   // G9.2b reads hide_gold_tab from the same file
#endif
static bool read_fast_open() {
    FILE* f = fopen(g_startup_ini.c_str(), "rb");
    if (!f) { slog("G9.1 startup: %s absent -> fast_open = on (default)", g_startup_ini.c_str()); return true; }
    bool on = true, in_section = false, seen = false; char line[256];
    while (fgets(line, sizeof line, f)) {
        std::string s(line); while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
        size_t b = s.find_first_not_of(" \t"); if (b == std::string::npos) continue; s = s.substr(b);
        if (s[0] == '#' || s[0] == ';') continue;
        if (s[0] == '[') { in_section = (s == "[startup]"); continue; }
        if (!in_section) continue;
        size_t eq = s.find('='); if (eq == std::string::npos) continue;
        std::string k = s.substr(0, eq), v = s.substr(eq + 1);
        while (!k.empty() && (k.back() == ' ' || k.back() == '\t')) k.pop_back();
        size_t vb = v.find_first_not_of(" \t"); v = vb == std::string::npos ? "" : v.substr(vb);
        if (k == "fast_open") { seen = true; if (v == "off" || v == "0") on = false; else if (v == "on" || v == "1") on = true;
                                else slog("G9.1 startup: fast_open = '%s' not understood -> on", v.c_str()); }
    }
    fclose(f);
    slog("G9.1 startup: %s read: fast_open = %s%s", g_startup_ini.c_str(), on ? "on" : "off", seen ? "" : " (key absent, default)");
    return on;
}
#ifdef G91B
// G9.1c (H1, H2), also governed by fast_open. Decisions of the user (G9_DECISIONS.md, G9.1c). Memory only, pointers checked.
//  H2: IAds::bootUpAdIsEnabled (slot 0x318 of AdsPluginIronSource, entry 0x153a598) answers false. Its three callers are all
//      about the boot-up ad: TopLayerCW::doLoad (minimum title time 10 s -> the game's own 3 s), checkForAdPopUp (boot-up
//      popup, already blocked by G9.4a) and AdsPluginIronSource::onMainThread (boot-up interstitial attempt).
//  H1: AndroidOSPluginGameNetwork::platformAuthenticatePlayer (slot 0x730; entries 0x1559750 and 0x155b958) calls the
//      original and then the game's own IGameNetwork::_timeOutAuthenticationPendingResults (0xb37990): the 30 s
//      "authentication timed out" path runs at once. The 30 s timer scheduled right after finds nothing pending.
#define SYSV __attribute__((sysv_abi))
static uint8_t* GB91 = nullptr;
typedef void (SYSV* PFN_vv)(void*);
static PFN_vv o_platauth = nullptr, f_timeout = nullptr;
static SYSV bool h_bootup(void*) { static int n = 0; if (n++ < 3) slog("G9.1 H2: bootUpAdIsEnabled -> false (no boot-up ad; minimum title time 3 s)"); return false; }
static SYSV void h_platauth(void* self) {
    o_platauth(self);
    slog("G9.1 H1: Google Play authentication asked; no answer is possible offline -> the game's own timeout runs now");
    f_timeout(self);
}
static bool swap91(uint64_t at_off, uint64_t expect_off, void* repl, const char* what) {
    void** at = (void**)(GB91 + at_off); void* expect = GB91 + expect_off;
    if (*at != expect) { slog("G9.1 %s NOT installed: entry image+0x%llx holds 0x%llx, expected image+0x%llx", what, (unsigned long long)at_off,
                             (unsigned long long)((uint8_t*)*at - GB91), (unsigned long long)expect_off); return false; }
    DWORD old; if (!VirtualProtect(at, 8, PAGE_READWRITE, &old)) return false;
    *at = repl; VirtualProtect(at, 8, old, &old); return true;
}
static void install_h1h2(uint8_t* base) {
    GB91 = base;
    if (swap91(0x153a598, 0xb2ed80, (void*)h_bootup, "H2")) slog("G9.1 H2 installed: AdsPluginIronSource slot 0x318 (bootUpAdIsEnabled) -> false");
    o_platauth = (PFN_vv)(base + 0xcd3540); f_timeout = (PFN_vv)(base + 0xb37990);
    int n = 0;
    if (swap91(0x1559750, 0xcd3540, (void*)h_platauth, "H1 (AndroidOSPluginGameNetwork)")) n++;
    if (swap91(0x155b958, 0xcd3540, (void*)h_platauth, "H1 (GenericOSPluginPhotonGameNetwork)")) n++;
    slog("G9.1 H1 installed in %d of 2 vtables: platformAuthenticatePlayer -> original + immediate timeout", n);
}
#endif
void g91_install(uint8_t* base) {
    if (!read_fast_open()) { slog("G9.1 fast open OFF: the 15 s wait for the Firebase login is kept (original behaviour)"); return; }
    uint8_t* at = base + 0x11d1319;
    static const uint8_t expect[6] = {0x0f, 0x86, 0xc3, 0x00, 0x00, 0x00};
    static const uint8_t repl[6]   = {0xe9, 0xc4, 0x00, 0x00, 0x00, 0x90};
    if (memcmp(at, expect, 6) != 0) {
        slog("G9.1 fast open NOT installed: bytes at image+0x11d1319 are %02x %02x %02x %02x %02x %02x, expected 0f 86 c3 00 00 00",
             at[0], at[1], at[2], at[3], at[4], at[5]);
        return;
    }
    DWORD old; if (!VirtualProtect(at, 6, PAGE_EXECUTE_READWRITE, &old)) { slog("G9.1 fast open NOT installed: VirtualProtect failed"); return; }
    memcpy(at, repl, 6); VirtualProtect(at, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), at, 6);
    slog("G9.1 fast open installed: TopLayerCW::onLoadFinished rule 3 (15 s Firebase wait) skipped at image+0x11d1319 (memory only); rules 1 and 2 kept");
#ifdef G91B
    install_h1h2(base);
#endif
}
