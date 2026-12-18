// G9.6c probe (built only into build/g96cprobe.exe, -DG96C, on top of g96; test build, not for acceptance). Memory only.
// Question: can a row be added to the game's own Options > CONTROLS tab, and how would its click reach the loader?
//  - The Options window of this game is OptionsWindow (PauseWindow); its list is OptionsList, a subclass of
//    GameOptionsList (OptionsList ctor calls the GameOptionsList ctor; object 0x11c8 > 0x1160 bytes), whose
//    addOptionsFor (vtable entry image+0x162c610 -> 0x1057970) never adds the native "Controls / Edit" row.
//  - Probe: after the original addOptionsFor, on the Controls tab, GameOptionsList::addButtonOption(label, button text)
//    adds one row. Its tap listener (event 0x793, slot 0xd10) is OptionsList::optionChanged (entry image+0x162c578 ->
//    0x105a210); the probe logs the tap sender and, if it is our button (looked up live with OptionsList::getButton,
//    never stored), only logs it and does not call the original. No panel; nothing else changes.
// Ownership: the row belongs to the list, the list to the OptionsWindow; the game destroys both when the window
// closes. The probe keeps no pointer between calls (list and button are read from the call arguments every time).
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
static uint8_t* GB = nullptr;
static unsigned long long off_of(const void* p) { uint64_t v = (uint64_t)p, b = (uint64_t)GB; return v >= b ? v - b : 0; }
static bool rd(const void* p, void* out, size_t n) { SIZE_T got = 0; return ReadProcessMemory(GetCurrentProcess(), p, out, n, &got) && got == n; }
static bool swap_at(uint64_t at_off, uint64_t expect_off, void* repl, void** orig, const char* what) {
    void** at = (void**)(GB + at_off); void* expect = GB + expect_off;
    if (*at != expect) { slog("G9.6c %s NOT installed: image+0x%llx holds image+0x%llx, expected 0x%llx", what, (unsigned long long)at_off, off_of(*at), (unsigned long long)expect_off); return false; }
    DWORD old; if (!VirtualProtect(at, 8, PAGE_READWRITE, &old)) return false;
    *at = repl; VirtualProtect(at, 8, old, &old); if (orig) *orig = expect; return true;
}
static const char* rtti_name(void* obj) {
    void* vt = nullptr; void* ti = nullptr; const char* nm = nullptr;
    if (!obj || !rd(obj, &vt, 8) || !rd((uint8_t*)vt - 8, &ti, 8) || !rd((uint8_t*)ti + 8, &nm, 8)) return "?";
    return nm ? nm : "?";
}
// libc++ (NDK) std::string, short form only (length < 23): byte 0 = length * 2, then the characters and a NUL
struct ShortStr { uint8_t b[24]; };
static ShortStr sso(const char* s) { ShortStr r{}; size_t n = strlen(s); if (n > 22) n = 22; r.b[0] = (uint8_t)(n * 2); memcpy(r.b + 1, s, n); return r; }
static void str_text(const void* str, char* out, size_t cap) {   // read a libc++ std::string (short or long)
    out[0] = 0; uint8_t b[24]; if (!rd(str, b, 24)) return;
    if (!(b[0] & 1)) { size_t n = b[0] >> 1; if (n >= cap) n = cap - 1; memcpy(out, b + 1, n); out[n] = 0; return; }
    uint64_t n = 0; const char* p = nullptr; memcpy(&n, b + 8, 8); memcpy(&p, b + 16, 8);
    if (n >= cap) n = cap - 1; if (!p || !rd(p, out, n)) { out[0] = 0; return; } out[n] = 0;
}
static const char* kLabel = "PC controls", *kButton = "Edit";
typedef void (SYSV* PFN_aof)(void*, void*, bool);
typedef void (SYSV* PFN_handler)(void*, void*);
typedef void (SYSV* PFN_addbtn)(void*, const void*, const void*);
typedef void* (SYSV* PFN_getbtn)(void*, const void*);
static PFN_aof o_aof; static PFN_handler o_changed; static PFN_addbtn f_addbtn; static PFN_getbtn f_getbtn;
static long long g_rows = 0;
static SYSV void h_aof(void* self, void* cat, bool flag) {
    o_aof(self, cat, flag);
    char name[64]; str_text(cat, name, sizeof name);
    slog("G9.6c probe: addOptionsFor list %p (%s) tab '%s' flag %d", self, rtti_name(self), name, (int)flag);
    if (_stricmp(name, "Controls") != 0 || !f_addbtn) return;
    ShortStr l = sso(kLabel), b = sso(kButton);
    f_addbtn(self, &l, &b);
    void* btn = f_getbtn ? f_getbtn(self, &l) : nullptr;
    slog("G9.6c probe: row '%s / %s' added #%lld on list %p; getButton -> %p (%s)", kLabel, kButton, ++g_rows, self, btn, btn ? rtti_name(btn) : "-");
}
static SYSV void h_changed(void* self, void* ev) {
    void* sender = nullptr; rd((uint8_t*)ev + 0x10, &sender, 8);
    ShortStr l = sso(kLabel);
    void* ours = f_getbtn ? f_getbtn(self, &l) : nullptr;
    if (ours && sender == ours) { slog("G9.6c probe: '%s' row tapped (sender %p, list %p): the loader would open its panel here; original handler not called", kLabel, sender, self); return; }
    slog("G9.6c probe: optionChanged list %p sender %p (%s)", self, sender, sender ? rtti_name(sender) : "-");
    o_changed(self, ev);
}
void g96c_install(uint8_t* base, uint64_t (*find)(const char*)) {
    GB = base;
    f_addbtn = (PFN_addbtn)find("_ZN15GameOptionsList15addButtonOptionERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEES8_");
    f_getbtn = (PFN_getbtn)find("_ZN11OptionsList9getButtonERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE");
    int ok = 0;
    ok += swap_at(0x162c610, 0x1057970, (void*)h_aof, (void**)&o_aof, "OptionsList::addOptionsFor");
    ok += swap_at(0x162c578, 0x105a210, (void*)h_changed, (void**)&o_changed, "OptionsList::optionChanged");
    slog("G9.6c probe installed %d of 2 hooks; addButtonOption=%p getButton=%p", ok, (void*)f_addbtn, (void*)f_getbtn);
}
