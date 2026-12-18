// G9.3e: tutorial in the PC mode (built only into build/g93e.exe, -DG93E together with -DG9TEXT). Memory only; the library
// file is never written. Every patched pointer or byte is verified first.
//  1. Orphan highlight circles: a battle tutorial cue (GameTutorialCue, the white circle) placed on a touch control that G6.7
//     hides in the PC mode keeps its text but its circle sprite (cue+0x608) is hidden (DisplayObject::setVisibility 0).
//     The cue position (Vec2) is compared with the hidden controls' positions (+0x98/+0x9c, same HUD space; G9.3c logs
//     show the run cue at (23,138) = the run button).
//  2. Step 97 (quick turn): GameTutorial::add(97, ...) is skipped in the PC mode (GOT slot 0x16edd70). The only caller,
//     Controls::update (0xef6468 -> 0xef672e), counts the view before the call and does not use the result.
//  3. Ammo by keyboard: AmmoWindow::onOpen/onClose (vtable slots) tell platform.cpp when the original ammo window is open.
#include <windows.h>
#include <cstdint>
#include <cstring>

#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
bool platform_pc_mode();
void platform_set_ammo_window_open(bool on);
const char* g93e_hidden_hud_at(float x, float y, const void* obj);   // loader.cpp (G6.7 hidden set)

static uint8_t* GB = nullptr;
static unsigned long long off_of(void* p) { uint64_t v = (uint64_t)p, b = (uint64_t)GB; return v >= b ? v - b : 0; }

static bool write_code(uint8_t* at, const uint8_t* bytes, size_t n) {
    DWORD old;
    if (!VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(at, bytes, n);
    VirtualProtect(at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return true;
}
// Prologue hook (same method as g9diag.cpp): verifies `len` bytes, copies them to a bridge, jumps back.
static void* hook_prologue(uint64_t off, const uint8_t* expect, size_t len, void* hook, const char* name) {
    uint8_t* t = GB + off;
    if (memcmp(t, expect, len) != 0) { slog("G9.3e %s: prologue mismatch at image+0x%llx, hook NOT installed", name, (unsigned long long)off); return nullptr; }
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
    slog("G9.3e %s: hooked image+0x%llx (%zu-byte prologue)", name, (unsigned long long)off, len);
    return br;
}
static bool swap_pointer(void** slot, void* expect, void* repl) {
    if (*slot != expect) return false;
    DWORD old; if (!VirtualProtect(slot, 8, PAGE_READWRITE, &old)) return false;
    *slot = repl; VirtualProtect(slot, 8, old, &old);
    return true;
}

// --- 1. tutorial cues
typedef void (SYSV* PFN_setvis)(void*, int);
static PFN_setvis o_setvis = nullptr;
typedef void (SYSV* PFN_cue1)(void*, int, int, double);
typedef void (SYSV* PFN_cue2)(void*, int, int, void*, int, int, double, bool);
static PFN_cue1 o_cue1 = nullptr;
static PFN_cue2 o_cue2 = nullptr;
static void cue_check(void* self, float x, float y, void* target, const char* ctor, void* caller) {
    void* spr = *(void**)((uint8_t*)self + 0x608);
    const char* what = platform_pc_mode() ? g93e_hidden_hud_at(x, y, target) : nullptr;
    if (what && spr && o_setvis) {
        o_setvis(spr, 0);
        slog("G9.3e cue %p (%s) at (%.1f,%.1f) target=%p caller=image+0x%llx: on the hidden '%s' -> circle sprite %p hidden, text kept",
             self, ctor, x, y, target, off_of(caller), what, spr);
    } else
        slog("G9.3e cue %p (%s) at (%.1f,%.1f) target=%p caller=image+0x%llx: kept (%s)", self, ctor, x, y, target, off_of(caller),
             platform_pc_mode() ? "not on a hidden control" : "touch mode");
}
static SYSV void h_cue1(void* self, int a, int b, double pos) {
    void* caller = __builtin_return_address(0);
    o_cue1(self, a, b, pos);
    float xy[2]; memcpy(xy, &pos, 8);
    cue_check(self, xy[0], xy[1], nullptr, "Vec2", caller);
}
static SYSV void h_cue2(void* self, int a, int b, void* target, int c, int d, double pos, bool f) {
    void* caller = __builtin_return_address(0);
    o_cue2(self, a, b, target, c, d, pos, f);
    float xy[2]; memcpy(xy, &pos, 8);
    cue_check(self, xy[0], xy[1], target, "DisplayObject*", caller);
}

// --- 2. step 97 + step 60 (Quick Reload tutorial tracking)
typedef uint64_t (SYSV* PFN_add)(int, int);
static PFN_add o_add = nullptr;
static void** g_tut_obj_ptr = nullptr;
static bool g_tut60_seen = false;
bool g93e_tut60_active() {
    if (!g_tut60_seen) return false;
    if (g_tut_obj_ptr && *g_tut_obj_ptr == nullptr) { g_tut60_seen = false; return false; }
    return g_tut_obj_ptr != nullptr;
}
void g93e_clear_tut60() { g_tut60_seen = false; }
static SYSV uint64_t h_add(int id, int sub) {
    if (id == 97 && platform_pc_mode()) {
        slog("G9.3e GameTutorial::add(97, %d) skipped (quick turn is off in the PC mode); caller=image+0x%llx", sub, off_of(__builtin_return_address(0)));
        return 0;
    }
    if (id == 60 && platform_pc_mode()) {
        g_tut60_seen = true;
        slog("G9.3e GameTutorial::add(60, %d) Quick Reload tutorial active; caller=image+0x%llx", sub, off_of(__builtin_return_address(0)));
    }
    return o_add(id, sub);
}

// --- 3. ammo window
typedef void (SYSV* PFN_win)(void*);
static PFN_win o_open = nullptr, o_close = nullptr;
#ifdef G93F
void g93f_ammo_window(void* win);   // G9.3f: key labels on the cards
static SYSV void h_open(void* self) { o_open(self); g93f_ammo_window(self); platform_set_ammo_window_open(true); }
#else
static SYSV void h_open(void* self) { o_open(self); platform_set_ammo_window_open(true); }
#endif
static SYSV void h_close(void* self) { platform_set_ammo_window_open(false); o_close(self); }

void g93e_install(uint8_t* base, uint64_t (*find)(const char*)) {
    GB = base;
    g_tut_obj_ptr = (void**)find("_ZN12GameTutorial11tutorialObjE");
    o_setvis = (PFN_setvis)find("_ZN13DisplayObject13setVisibilityEi");
    static const uint8_t pro_cue1[15] = {0x55, 0x41, 0x56, 0x53, 0x48, 0x83, 0xEC, 0x10, 0x0F, 0x29, 0x04, 0x24, 0x41, 0x89, 0xD6};
    static const uint8_t pro_cue2[14] = {0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x53, 0x48, 0x83, 0xEC, 0x28};
    o_cue1 = (PFN_cue1)hook_prologue(0x1135cb0, pro_cue1, 15, (void*)&h_cue1, "GameTutorialCue ctor (Vec2)");
    o_cue2 = (PFN_cue2)hook_prologue(0x1136db0, pro_cue2, 14, (void*)&h_cue2, "GameTutorialCue ctor (DisplayObject*)");

    void** got_add = (void**)(GB + 0x16edd70);
    void* add_fn = (void*)find("_ZN12GameTutorial3addEii");
    if (add_fn && swap_pointer(got_add, add_fn, (void*)&h_add)) { o_add = (PFN_add)add_fn; slog("G9.3e GameTutorial::add GOT slot 0x16edd70 redirected (step 97 off in the PC mode)"); }
    else slog("G9.3e GameTutorial::add GOT slot 0x16edd70 does not hold the function (%p vs %p); step 97 NOT suppressed", *got_add, add_fn);

    void** vt = (void**)(GB + 0x15bdd18);
    void* f_open = GB + 0xf17a30; void* f_close = GB + 0xf17a60;
    int n_open = 0, n_close = 0;
    for (int i = 2; i < 2 + 400; ++i) {
        if (vt[i] == f_open && swap_pointer(&vt[i], f_open, (void*)&h_open)) { ++n_open; slog("G9.3e AmmoWindow vtable slot 0x%x: onOpen hooked", (i - 2) * 8); }
        else if (vt[i] == f_close && swap_pointer(&vt[i], f_close, (void*)&h_close)) { ++n_close; slog("G9.3e AmmoWindow vtable slot 0x%x: onClose hooked", (i - 2) * 8); }
    }
    o_open = (PFN_win)f_open; o_close = (PFN_win)f_close;
    slog("G9.3e AmmoWindow: onOpen %d slot(s), onClose %d slot(s)%s", n_open, n_close, (n_open && n_close) ? "" : " -> ammo window tracking NOT installed");
}
