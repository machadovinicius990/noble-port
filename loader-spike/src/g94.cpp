// G9.4a: video ads removed (built only into build/g94.exe, -DG94, on top of the g1011 build). Memory only; the library file
// is never written. Every patched pointer is verified before the swap. Decisions of the user (G9_DECISIONS.md, G9.4):
//  1. Rewarded videos are free: AdsPluginIronSource::showRewardedVideo (vtable slot 0x2c0) no longer asks Java for a video;
//     it queues the original completion IAds::onRewardedVideoAdComplete(1, "", <location name>). The completion is only put
//     in the IAds event queue; IAds::onUpdate dispatches it on a later frame to the screen that asked, which delivers its
//     own reward. The game's own intervals (IAds::canView / IAds::view) are not touched.
//  2. Startup offer "FREE SUPPLIES" not shown: in TopLayerCW::checkForAdPopUp (0x11d3360..0x11d7930) the offer window is
//     built only when IAds::canView("adCrate", 10800) (slot 0x2e8, call at 0x11d3b43) is true. That one call answers false;
//     every other canView call is unchanged.
//  3. "Free Gold" hidden: CWStoreList::addListItem(int, string) (vtable slot 0x8e0) is not run for item 11940 (0x2ea4,
//     "goldAd"); its two callers in CWStoreList::refresh (0x12f5fcb, 0x12f7665) do not use the returned item.
// Texts (913, 1680-1683, 1826, 578): changed only in g94b (-DG94B, src/g9text.cpp), after the user approved the table.
#include <windows.h>
#include <cstdint>
#include <cstring>

#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);

static uint8_t* GB = nullptr;
static unsigned long long off_of(const void* p) { uint64_t v = (uint64_t)p, b = (uint64_t)GB; return v >= b ? v - b : 0; }

static bool swap_pointer(void** slot, void* expect, void* repl) {
    if (*slot != expect) return false;
    DWORD old; if (!VirtualProtect(slot, 8, PAGE_READWRITE, &old)) return false;
    *slot = repl; VirtualProtect(slot, 8, old, &old);
    return true;
}
// libc++ std::string (NDK): short when bit 0 of byte 0 is clear (size = b0 >> 1, data at +1); long: size +8, data +16.
static void str_view(const void* s, const char** p, size_t* n) {
    const uint8_t* b = (const uint8_t*)s;
    if (b[0] & 1) { *n = *(const size_t*)(b + 8); *p = *(const char* const*)(b + 16); }
    else { *n = b[0] >> 1; *p = (const char*)(b + 1); }
}
struct NdkShort { uint8_t b[24]; NdkShort() { memset(b, 0, sizeof b); } };   // empty short string

// --- 1. rewarded video -> immediate original completion
typedef void (SYSV* PFN_show)(void*, int, float);
typedef void (SYSV* PFN_complete)(void*, int, const void*, const void*);
typedef void (SYSV* PFN_locname)(void* sret, void*, int);
static PFN_show o_show = nullptr;
static PFN_complete f_complete = nullptr;
static PFN_locname f_locname = nullptr;
static int g_videos = 0;
static SYSV void h_show(void* self, int loc, float timeout) {
    void* caller = __builtin_return_address(0);
    uint8_t name[24]; memset(name, 0, sizeof name);
    f_locname(name, self, loc);
    const char* p; size_t n; str_view(name, &p, &n);
    NdkShort type;
    ++g_videos;
    slog("G9.4a video #%d: location %d '%.*s' timeout %.1f caller=image+0x%llx -> no video; original completion queued (reward 1)",
         g_videos, loc, (int)n, p, timeout, off_of(caller));
    f_complete(self, 1, type.b, name);   // copies both strings into the queued DataEvent
    // the location string came from the game's allocator when long (> 22 chars); it is left allocated (one per video)
}

// --- 2. startup offer
typedef bool (SYSV* PFN_canview)(void*, const void*, int);
static PFN_canview o_canview = nullptr;
static SYSV bool h_canview(void* self, const void* s, int secs) {
    uint64_t ra = off_of(__builtin_return_address(0));
    const char* p; size_t n; str_view(s, &p, &n);
    if (ra >= 0x11d3360 && ra < 0x11d7930 && n == 7 && memcmp(p, "adCrate", 7) == 0) {
        static unsigned long long n_off = 0;   // checkForAdPopUp runs every frame: log the first answer and every 3600th
        if (n_off++ % 3600 == 0)
            slog("G9.4a startup offer: canView(\"adCrate\", %d) from checkForAdPopUp image+0x%llx -> false (offer not shown; call %llu)", secs, (unsigned long long)ra, n_off);
        return false;
    }
    return o_canview(self, s, secs);
}

// --- 3. store items
typedef void* (SYSV* PFN_additem)(void*, int, const void*);
static PFN_additem o_additem = nullptr;
static SYSV void* h_additem(void* self, int id, const void* s) {
    const char* p; size_t n; str_view(s, &p, &n);
    if (id == 0x2ea4) {
        slog("G9.4a store: item %d '%.*s' (Free Gold) not added; caller=image+0x%llx", id, (int)n, p, off_of(__builtin_return_address(0)));
        return nullptr;
    }
    void* r = o_additem(self, id, s);
    slog("G9.4a store: item %d '%.*s' added -> %p", id, (int)n, p, r);
    return r;
}

#ifdef G94B
// --- G9.4b limits (decision of the user, G9_DECISIONS.md): the two videos the game itself does not limit.
//  Tech points (ChooseHeroClassWindow::onAdForTech 0x10023e0): one use per battle. "Battle" = the generation counter of
//  G10.1.1, bumped when the battle Controls is destroyed (end of a battle); the battle preparation belongs to the next one.
//  War shop recycle (CWStoreList::onWarShopAdRefresh 0x130bfe0): one use per hour, wall clock, kept in
//  <run dir>/ad_limits.ini (new file next to the profile, created on first use; data.fm and run/*.ini untouched).
// A refused click returns before the original handler runs: no video request, no listener, nothing else changes.
#include <string>
#include <cstdio>
#include <ctime>
extern std::string g_run_dir;
unsigned g94_battle_generation();
static bool write_code(uint8_t* at, const uint8_t* bytes, size_t n) {
    DWORD old;
    if (!VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(at, bytes, n);
    VirtualProtect(at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return true;
}
// Prologue hook (same method as g93e.cpp): verifies `len` bytes, copies them to a bridge that jumps back.
static void* hook_prologue(uint64_t off, const uint8_t* expect, size_t len, void* hook, const char* name) {
    uint8_t* t = GB + off;
    if (memcmp(t, expect, len) != 0) { slog("G9.4b %s: prologue mismatch at image+0x%llx, limit NOT installed", name, (unsigned long long)off); return nullptr; }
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
    write_code(t, j, len);
    slog("G9.4b %s: hooked image+0x%llx (%zu-byte prologue)", name, (unsigned long long)off, len);
    return br;
}
// push r15; push r14; push r12; push rbx; sub rsp,0x168; mov rbx,rdi (17 bytes, no RIP-relative operand) - both handlers
static const uint8_t kHandlerPrologue[17] = {0x41,0x57,0x41,0x56,0x41,0x54,0x53,0x48,0x81,0xEC,0x68,0x01,0x00,0x00,0x48,0x89,0xFB};
typedef void (SYSV* PFN_handler)(void*, void*);
static PFN_handler o_tech = nullptr, o_warshop = nullptr;

static unsigned g_tech_gen = 0;          // generation in which the tech points video was used (0 = never)
static SYSV void h_tech(void* self, void* ev) {
    unsigned gen = g94_battle_generation();
    if (g_tech_gen == gen) { slog("G9.4b tech points: already used for this battle (generation %u) -> click ignored, no video", gen); return; }
    g_tech_gen = gen;
    slog("G9.4b tech points: allowed (first use for battle generation %u)", gen);
    o_tech(self, ev);
}

static std::string limits_path() { return g_run_dir + "/ad_limits.ini"; }
static long long read_warshop_last() {
    FILE* f = fopen(limits_path().c_str(), "r"); if (!f) return 0;
    char line[128]; long long v = 0;
    while (fgets(line, sizeof line, f)) sscanf(line, "warshop_recycle_last = %lld", &v);
    fclose(f); return v;
}
static void write_warshop_last(long long t) {
    std::string p = limits_path(), tmp = p + ".tmp";
    FILE* f = fopen(tmp.c_str(), "w"); if (!f) { slog("G9.4b war shop: cannot write %s", p.c_str()); return; }
    fprintf(f, "# G9.4b loader limits (not game data)\nwarshop_recycle_last = %lld\n", t);
    fclose(f);
    MoveFileExA(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING);
}
static const long long kWarshopInterval = 3600;
static SYSV void h_warshop(void* self, void* ev) {
    long long now = (long long)time(nullptr), last = read_warshop_last(), left = last + kWarshopInterval - now;
    if (last > 0 && left > 0 && last <= now) {
        slog("G9.4b war shop recycle: last use %lld s ago -> click ignored, no video (available in %lld min %lld s)", now - last, left / 60, left % 60);
        return;
    }
    write_warshop_last(now);
    slog("G9.4b war shop recycle: allowed (next in %lld s; %s)", kWarshopInterval, limits_path().c_str());
    o_warshop(self, ev);
}
#endif

#ifdef G94C
// --- G9.4c: the video ad icon becomes the original treasure chest (decision of the user, G9_4C_ICON_PROPOSAL.md).
// Application::Application registers every atlas piece with TextureManager::addTextureId(name, sheet, f0..f4) through
// GOT slot 0x16e85b0. "treasure_chest" is registered before "video_ad_icon" in both scales, on the same sheet. The hook
// keeps the chest's five numbers per sheet and, when "video_ad_icon" is registered on that sheet, passes the chest's
// numbers instead: every use of the name (the four buttons, the in-text icon) then shows the chest. Atlas, package and
// files are not changed; only the name table in memory.
#include <map>
#include <string>
typedef void* (SYSV* PFN_addtex)(const void*, const void*, float, float, float, float, float);
static PFN_addtex o_addtex = nullptr;
struct TexArgs { float f[5]; };
static std::map<std::string, TexArgs> g_chest;   // sheet -> chest numbers
static std::string sstr(const void* s) { const char* p; size_t n; str_view(s, &p, &n); return std::string(p, n); }
#ifdef G94E
// --- G9.4e: the video ad icon becomes a gift box: NEW ART, an adaptation of the port, not a piece of the original
// (approved drawing, G9_4E_ICON_OPTIONS.md). The two PNGs are embedded (src/g94e_icons.h) and handed to the game's own
// TextureManager::cache(name, bytes, size, format 9, w, h), which decodes PNG bytes (TextureData::loadRawData). The
// "video_ad_icon" piece is then registered on that texture. If the texture is not valid on the GPU right after, the
// chest of G9.4c is used (fallback). A check on the render thread (every 600 frames) re-registers the chest and logs it
// if the texture stops being valid. TextureData::load() does not reload raw textures (flag +0xca): after a real GPU
// context loss (a future native resolution / surface re-creation) the gift would not come back by itself.
#include "g94e_icons.h"
struct SStr { unsigned char b[24]; };
static SStr mk(const char* t) { SStr s{}; size_t n = strlen(t); s.b[0] = (unsigned char)(n << 1); memcpy(s.b + 1, t, n); return s; }
typedef void (SYSV* PFN_cache)(const void*, const void*, int, int, int, int);
typedef bool (SYSV* PFN_hasloaded)(const void*);
typedef void* (SYSV* PFN_gettex)(const void*);
typedef bool (SYSV* PFN_hasdata)(void*);
static PFN_cache f_cache = nullptr; static PFN_hasloaded f_hasloaded = nullptr; static PFN_gettex f_gettex = nullptr; static PFN_hasdata f_hasdata = nullptr;
static SStr g_gift_tex; static std::string g_gift_sheet; static int g_gift_state = 0;   // 0 none, 1 gift active, 2 chest fallback
static TexArgs g_gift_args; static bool g_have_fb = false; static TexArgs g_fb;
static bool gift_valid() {
    { static int force = -1; if (force < 0) { const char* v = getenv("NOBLEMEN_G94E_FORCE_FAIL"); force = (v && *v == '1') ? 1 : 0; if (force) slog("G9.4e test: NOBLEMEN_G94E_FORCE_FAIL=1 -> the gift texture is treated as not valid"); }
      if (force) return false; }
    if (!f_hasloaded || !f_gettex || !f_hasdata || !f_hasloaded(&g_gift_tex)) return false;
    void* td = f_gettex(&g_gift_tex); if (!td) return false;
    void* og = *(void**)((uint8_t*)td + 0x90); return og && f_hasdata(og);
}
static bool g94e_register(const void* name, const void* sheet, float scale, void** ret) {
    if (!f_cache || !f_hasloaded || !f_gettex || !f_hasdata) { slog("G9.4e: game texture functions not found -> chest (G9.4c)"); return false; }
    const bool big = scale >= 3.f; const unsigned char* png = big ? k_gift_150_png : k_gift_75_png; int len = big ? (int)sizeof k_gift_150_png : (int)sizeof k_gift_75_png;
    int px = big ? 150 : 75; g_gift_tex = mk(big ? "noble_pc_gift_4x" : "noble_pc_gift_2x");
    f_cache(&g_gift_tex, png, len, 9, px, px);
    if (!gift_valid()) { slog("G9.4e: gift texture %s not valid after TextureManager::cache -> chest (G9.4c) used", g_gift_tex.b + 1); return false; }
    { uint8_t* tdw = (uint8_t*)f_gettex(&g_gift_tex); *(float*)(tdw + 0xe8) = scale; }   // texture scale like the atlas sheets (e8 = 2.0 on icon_sheet1)
#ifdef G94E_DIAG   // texture diagnostics (G9.4e tests); off in normal builds
    { uint8_t* td = (uint8_t*)f_gettex(&g_gift_tex); int* i = (int*)(td + 0xc8); float* fl = (float*)(td + 0xe8);
      slog("G9.4e diag TextureData %p: c8..cb=%02x %02x %02x %02x cc=%d d0=%d d4=%d d8=%d dc=%d e0=%d e4=%d e8=%.3f f0=%d f4=%02x og=%p",
           (void*)td, td[0xc8], td[0xc9], td[0xca], td[0xcb], i[1], i[2], i[3], i[4], i[5], i[6], i[7], fl[0], *(int*)(td + 0xf0), td[0xf4], *(void**)(td + 0x90)); }
#endif
    auto it = g_chest.find(sstr(sheet)); if (it != g_chest.end()) { g_have_fb = true; g_fb = it->second; }
    g_gift_sheet = sstr(sheet); g_gift_args = TexArgs{{(float)px, (float)px, 0.f, 0.f, scale}}; g_gift_state = 1;
    slog("G9.4e video_ad_icon on sheet %s -> gift %s %dx%d scale %.1f (new art, adaptation); texture valid on the GPU", g_gift_sheet.c_str(), g_gift_tex.b + 1, px, px, scale);
    *ret = o_addtex(name, &g_gift_tex, (float)px, (float)px, 0.f, 0.f, scale);
    return true;
}
void g94e_tick(long long frame) {   // render thread (eglSwapBuffers), every 600 frames
    if (g_gift_state != 1) return;
#ifdef G94E_DIAG
    { static int once = 0; if (frame >= 1200 && !once) { once = 1; for (const char* nm : {"icon_sheet1.pvr", "noble_pc_gift_2x"}) { SStr k = mk(nm);
        if (!f_hasloaded(&k)) { slog("G9.4e diag %s not loaded", nm); continue; } uint8_t* td = (uint8_t*)f_gettex(&k); int* i = (int*)(td + 0xc8);
        slog("G9.4e diag %s: c8..cb=%02x %02x %02x %02x cc=%d d0=%d d4=%d d8=%d dc=%d e0=%d e4=%d e8=%.3f f4=%02x", nm, td[0xc8], td[0xc9], td[0xca], td[0xcb],
             i[1], i[2], i[3], i[4], i[5], i[6], i[7], *(float*)(td + 0xe8), td[0xf4]); } } }
#endif
    if (gift_valid()) { if (frame % 18000 == 0) slog("G9.4e gift texture still valid at frame %lld", frame); return; }
    if (g_have_fb) {
        SStr nm = mk("video_ad_icon"), sh = mk(g_gift_sheet.c_str()); const float* f = g_fb.f;
        o_addtex(&nm, &sh, f[0], f[1], f[2], f[3], f[4]);
        slog("G9.4e gift texture LOST at frame %lld -> video_ad_icon re-registered as the chest (G9.4c fallback)", frame);
    } else slog("G9.4e gift texture LOST at frame %lld and no chest numbers known -> icon may be blank", frame);
    g_gift_state = 2;
}
#endif
static SYSV void* h_addtex(const void* name, const void* sheet, float a, float b, float c, float d, float e) {
    std::string nm = sstr(name);
    if (nm == "treasure_chest") {
        g_chest[sstr(sheet)] = TexArgs{{a, b, c, d, e}};
        slog("G9.4c chest registered: sheet %s (%.1f %.1f %.1f %.1f %.1f)", sstr(sheet).c_str(), a, b, c, d, e);
    } else if (nm == "video_ad_icon") {
#ifdef G94E
        { void* r = nullptr; if (g94e_register(name, sheet, e, &r)) return r; }
#endif
        auto it = g_chest.find(sstr(sheet));
        if (it != g_chest.end()) {
            const float* f = it->second.f;
            slog("G9.4c video_ad_icon on sheet %s: (%.1f %.1f %.1f %.1f %.1f) -> chest (%.1f %.1f %.1f %.1f %.1f)", sstr(sheet).c_str(),
                 a, b, c, d, e, f[0], f[1], f[2], f[3], f[4]);
            return o_addtex(name, sheet, f[0], f[1], f[2], f[3], f[4]);
        }
        slog("G9.4c video_ad_icon on sheet %s: no chest registered on that sheet yet -> original kept", sstr(sheet).c_str());
    }
    return o_addtex(name, sheet, a, b, c, d, e);
}
#endif

static int patch_slot(uint64_t vt, uint64_t slot, uint64_t expect_off, void* repl, void** orig, const char* name) {
    void** at = (void**)(GB + vt + 0x10 + slot);
    void* expect = GB + expect_off;
    if (swap_pointer(at, expect, repl)) { *orig = expect; slog("G9.4a %s: vtable image+0x%llx slot 0x%llx patched", name, (unsigned long long)vt, (unsigned long long)slot); return 1; }
    slog("G9.4a %s: vtable slot holds image+0x%llx, expected image+0x%llx -> NOT installed", name, off_of(*at), (unsigned long long)expect_off);
    return 0;
}

#ifdef G94D
// G9.4d: Esc closes the battle pause. On Android the BACK the native side does not handle goes to Java, which calls
// Java_..._originOnBackBtn -> OriginApplication::osAddPendingBackBtnEvent; the loader never did. Here, only while the
// battle pause window (GamePauseWindow::current, vtable PauseWindow or Game3DPauseWindow) is open (Window::isOpen = +0x670),
// the loader calls that same function. The game then closes the top window (Window::onCloseButtonTap -> close(true)),
// the same close() the RESUME button uses (GameAction 0x71).
typedef void (SYSV* PFN_backbtn)(void*, void*);
static PFN_backbtn f_backbtn = nullptr;
static bool read_mem(const void* p, void* out, size_t n) {
    SIZE_T got = 0; return ReadProcessMemory(GetCurrentProcess(), p, out, n, &got) && got == n;
}
bool g94d_esc_back() {
    if (!GB || !f_backbtn) return false;
    void* cur = nullptr;
    if (!read_mem(GB + 0x1833b58, &cur, sizeof cur) || !cur) return false;      // GamePauseWindow::current
    void* vt = nullptr; uint8_t open = 0;
    if (!read_mem(cur, &vt, sizeof vt) || !read_mem((uint8_t*)cur + 0x670, &open, 1)) { slog("G9.4d Esc: pause window not readable -> nothing"); return false; }
    if (vt != GB + 0x16b4588 && vt != GB + 0x16694d0) { slog("G9.4d Esc: pause object vtable image+0x%llx unexpected -> nothing", off_of(vt)); return false; }
    if (!open) return false;
    f_backbtn(nullptr, nullptr);
    slog("G9.4d Esc: pause window open (Hub or battle) -> device Back sent (originOnBackBtn); the game closes the top window like RESUME");
    return true;
}
#endif
void g94_install(uint8_t* base, uint64_t (*find)(const char*)) {
    GB = base;
    f_complete = (PFN_complete)find("_ZN4IAds25onRewardedVideoAdCompleteEiRKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEES8_");
    f_locname = (PFN_locname)find("_ZN4IAds17getAdLocationNameEi");
    if (!f_complete || !f_locname || (uint64_t)f_complete - (uint64_t)GB != 0xb301c0 || (uint64_t)f_locname - (uint64_t)GB != 0xb2ef70) {
        slog("G9.4a: IAds symbols not found at the expected addresses -> nothing installed");
        return;
    }
    int ok = 0;
    ok += patch_slot(0x153a270, 0x2c0, 0xb27a20, (void*)h_show, (void**)&o_show, "AdsPluginIronSource::showRewardedVideo");
    ok += patch_slot(0x153a270, 0x2e8, 0xb2e980, (void*)h_canview, (void**)&o_canview, "IAds::canView (AdsPluginIronSource)");
    ok += patch_slot(0x16c4050, 0x8e0, 0x12f9180, (void*)h_additem, (void**)&o_additem, "CWStoreList::addListItem");
    slog("G9.4a installed: %d/3 patches (video -> completion, startup offer off, Free Gold hidden)", ok);
#ifdef G94B
    o_tech = (PFN_handler)hook_prologue(0x10023e0, kHandlerPrologue, sizeof kHandlerPrologue, (void*)h_tech, "ChooseHeroClassWindow::onAdForTech");
    o_warshop = (PFN_handler)hook_prologue(0x130bfe0, kHandlerPrologue, sizeof kHandlerPrologue, (void*)h_warshop, "CWStoreList::onWarShopAdRefresh");
    slog("G9.4b installed: tech points video %s, war shop recycle %s; ad texts in g9text (Text::get, any caller)",
         o_tech ? "1 per battle" : "NOT limited", o_warshop ? "1 per hour" : "NOT limited");
#endif
#ifdef G94C
    {
        void** slot = (void**)(GB + 0x16e85b0);
        void* expect = GB + 0xbaf670;
        if (swap_pointer(slot, expect, (void*)h_addtex)) { o_addtex = (PFN_addtex)expect; slog("G9.4c installed: TextureManager::addTextureId GOT slot 0x16e85b0 patched (video_ad_icon -> treasure_chest)"); }
        else slog("G9.4c: GOT slot 0x16e85b0 holds image+0x%llx, expected 0xbaf670 -> NOT installed", off_of(*slot));
    }
#endif
#ifdef G94D
    f_backbtn = (PFN_backbtn)find("Java_com_foursakenmedia_OriginJNIFunctions_originOnBackBtn");
    if (f_backbtn && (uint64_t)f_backbtn - (uint64_t)GB == 0xcd5d60) slog("G9.4d installed: Esc closes the battle pause (originOnBackBtn at image+0xcd5d60)");
    else { slog("G9.4d: originOnBackBtn not found at the expected address -> Esc on the pause unchanged"); f_backbtn = nullptr; }
#endif
#ifdef G94E
    f_cache = (PFN_cache)find("_ZN14TextureManager5cacheERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEPvi14GpuPixelFormatii");
    f_hasloaded = (PFN_hasloaded)find("_ZN14TextureManager9hasLoadedERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE");
    f_gettex = (PFN_gettex)find("_ZN14TextureManager14getTextureDataERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE");
    f_hasdata = (PFN_hasdata)find("_ZN9OgTexture17isSetUpAndHasDataEv");
    if (off_of((void*)f_cache) != 0xbae980 || off_of((void*)f_hasloaded) != 0xbaee30 || off_of((void*)f_gettex) != 0xbae650 || !f_hasdata) {
        slog("G9.4e: texture functions at unexpected addresses -> gift off, chest (G9.4c) kept"); f_cache = nullptr;
    } else slog("G9.4e installed: video_ad_icon -> gift box (new art, adaptation), chest as fallback; OgTexture::isSetUpAndHasData at image+0x%llx", off_of((void*)f_hasdata));
#endif
}
