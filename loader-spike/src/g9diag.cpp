// G9.3a: diagnostic of the tutorial screen darkening (built only into build/g9diag.exe, -DG9DIAG).
// Round 1 (NOBLEMEN_G9DIAG unset or "0"): logs only, behaviour unchanged.
// Round 2: NOBLEMEN_G9DIAG=A blocks GameTutorialCue::addScreenOverlay; =C zeroes the background alpha of
// OverlayMessageWindow (the constant 0.65 loaded at 0x105dd7b for setElementSkin(1000, 0, alpha, w, h)).
// =B: the cue constructors/construct() never call setFilled (G9_3_OVERLAY_READING.md); the cue's own drawn piece is the
//     sprite at cue+0x608 (pointer/finger/aura texture by type +0x600). B hides that sprite (DisplayObject::setVisibility 0).
// All addresses come from G9_3_OVERLAY_READING.md / the G9.3a reading; every patched byte is verified first.
// Memory only: the library file is never touched.
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
void platform_request_shot();

static uint8_t* GB = nullptr;
static char g_mode = '0';

static unsigned long long off_of(void* p) {
    uint64_t v = (uint64_t)p, b = (uint64_t)GB;
    return v >= b ? (unsigned long long)(v - b) : 0ULL;
}

static std::string sstr(const void* p) {   // libc++ (NDK) std::string, x86-64 layout
    if (!p) return "(null)";
    const uint8_t* b = (const uint8_t*)p;
    std::string s;
    if (!(b[0] & 1)) s.assign((const char*)b + 1, b[0] >> 1);
    else {
        size_t n = *(const size_t*)(b + 8);
        const char* d = *(const char* const*)(b + 16);
        if (n > 600) n = 600;
        s.assign(d, n);
    }
    for (char& c : s) if (c == '\n' || c == '\r') c = '|';
    return s;
}

static std::atomic<int> g_pending_shots{0};
static void shot_later(int ms) {   // one delayed screenshot (after the fade-in); never more than 2 pending
    if (g_pending_shots.fetch_add(1) >= 2) { g_pending_shots.fetch_sub(1); return; }
    std::thread([ms] { Sleep(ms); platform_request_shot(); g_pending_shots.fetch_sub(1); }).detach();
}

static bool write_code(uint8_t* at, const uint8_t* bytes, size_t n) {
    DWORD old;
    if (!VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(at, bytes, n);
    VirtualProtect(at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return true;
}

// Prologue hook: verifies `len` bytes, copies them to a bridge (plus optional extra bridge code), jumps back.
static void* hook_prologue(uint64_t off, const uint8_t* expect, size_t len, void* hook, const char* name,
                           const uint8_t* extra = nullptr, size_t extra_len = 0, size_t resume_len = 0) {
    uint8_t* t = GB + off;
    if (memcmp(t, expect, len) != 0) { slog("G9DIAG %s: prologue mismatch at image+0x%llx, hook NOT installed", name, (unsigned long long)off); return nullptr; }
    uint8_t* br = (uint8_t*)VirtualAlloc(nullptr, 128, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!br) return nullptr;
    size_t keep = extra ? len - resume_len : len;   // with extra code, the last resume_len bytes are re-encoded
    memcpy(br, t, keep);
    if (extra) memcpy(br + keep, extra, extra_len);
    size_t p = keep + extra_len;
    br[p] = 0xFF; br[p + 1] = 0x25; memset(br + p + 2, 0, 4);
    uint64_t back = (uint64_t)(t + len);
    memcpy(br + p + 6, &back, 8);
    FlushInstructionCache(GetCurrentProcess(), br, 128);
    uint8_t j[32];
    j[0] = 0xFF; j[1] = 0x25; memset(j + 2, 0, 4);
    uint64_t h = (uint64_t)hook;
    memcpy(j + 6, &h, 8);
    memset(j + 14, 0x90, len - 14);
    write_code(t, j, len);
    slog("G9DIAG %s: hooked image+0x%llx (%zu-byte prologue)", name, (unsigned long long)off, len);
    return br;
}

// --- GameTutorialCue::addScreenOverlay(bool, float alpha, int color, float duration) 0x1137a90
typedef void (SYSV* PFN_overlay)(void*, bool, float, int, float);
static PFN_overlay o_overlay;
static std::atomic<int> n_overlay{0};
static SYSV void h_overlay(void* cue, bool above, float alpha, int color, float dur) {
    void* ret = __builtin_return_address(0);
    int n = n_overlay.fetch_add(1) + 1;
    void* target = cue ? *(void**)((uint8_t*)cue + 0x648) : nullptr;
    slog("G9DIAG addScreenOverlay #%d cue=%p target(+0x648)=%p above=%d alpha=%.3f color=%d dur=%.3f caller=image+0x%llx",
         n, cue, target, (int)above, alpha, color, dur, off_of(ret));
    if (g_mode == 'A') { slog("G9DIAG addScreenOverlay #%d BLOCKED (mode A)", n); shot_later(700); return; }
    o_overlay(cue, above, alpha, color, dur);
    slog("G9DIAG addScreenOverlay #%d done: overlay sprite(+0x628)=%p", n, *(void**)((uint8_t*)cue + 0x628));
    shot_later(700);
}

// --- GameTutorialCue::GameTutorialCue(int, int, Vec2) 0x1135cb0 and (int, int, DisplayObject*, int, int, Vec2, bool) 0x1136db0
typedef void (SYSV* PFN_cue1)(void*, int, int, double);
typedef void (SYSV* PFN_cue2)(void*, int, int, void*, int, int, double, bool);
static PFN_cue1 o_cue1;
static PFN_cue2 o_cue2;
typedef void (SYSV* PFN_setvis)(void*, int);
static PFN_setvis o_setvis;
static void cue_after(void* self) {
    int type = *(int*)((uint8_t*)self + 0x600);
    void* spr = *(void**)((uint8_t*)self + 0x608);
    float a = spr ? *(float*)((uint8_t*)spr + 0x2b8) : -1.f;
    slog("G9DIAG cue %p built: type(+0x600)=%d sprite(+0x608)=%p alpha(+0x2b8)=%.3f", self, type, spr, a);
    if (g_mode == 'B' && spr && o_setvis) { o_setvis(spr, 0); slog("G9DIAG cue %p: sprite +0x608 HIDDEN (mode B)", self); }
    shot_later(900);
}
static SYSV void h_cue1(void* self, int a, int b, double pos) {
    float xy[2]; memcpy(xy, &pos, 8);
    slog("G9DIAG cue ctor(int,int,Vec2) cue=%p a=%d b=%d pos=(%.1f,%.1f) caller=image+0x%llx", self, a, b, xy[0], xy[1], off_of(__builtin_return_address(0)));
    o_cue1(self, a, b, pos);
    cue_after(self);
}
static SYSV void h_cue2(void* self, int a, int b, void* target, int c, int d, double pos, bool f) {
    float xy[2]; memcpy(xy, &pos, 8);
    slog("G9DIAG cue ctor(int,int,DisplayObject*,...) cue=%p a=%d b=%d target=%p c=%d d=%d pos=(%.1f,%.1f) flag=%d caller=image+0x%llx",
         self, a, b, target, c, d, xy[0], xy[1], (int)f, off_of(__builtin_return_address(0)));
    o_cue2(self, a, b, target, c, d, pos, f);
    cue_after(self);
}

// --- GameTutorial::add(int, int) 0x12c59b0 (builds each tutorial)
typedef uint64_t (SYSV* PFN_add)(int, int);
static PFN_add o_add;
extern "C" { thread_local int g9_in_add = 0; }
static void dump_tutorial_map(const char* when) {   // Profile::tutorials: std::map<int id, int viewCount> (GOT 0x16d8928)
    uint8_t* m = *(uint8_t**)(GB + 0x16d8928);
    if (!m) return;
    std::string out; int n = 0;
    uint8_t* end = m + 8;                     // end node (its left = root)
    uint8_t* x = *(uint8_t**)m;               // begin node
    while (x && x != end && n < 400) {
        char b[32]; snprintf(b, sizeof b, " %d:%d", *(int*)(x + 0x1c), *(int*)(x + 0x20)); out += b; ++n;
        uint8_t* r = *(uint8_t**)(x + 8);
        if (r) { x = r; while (*(uint8_t**)x) x = *(uint8_t**)x; }
        else { uint8_t* p = *(uint8_t**)(x + 0x10); while (p != end && *(uint8_t**)p != x) { x = p; p = *(uint8_t**)(x + 0x10); } x = p; }
    }
    slog("G9DIAG Profile::tutorials %s (size %llu):%s", when, (unsigned long long)*(uint64_t*)(m + 0x10), out.c_str());
}
static SYSV uint64_t h_add(int id, int sub) {
    slog("G9DIAG GameTutorial::add id=%d sub=%d caller=image+0x%llx", id, sub, off_of(__builtin_return_address(0)));
    ++g9_in_add;
    uint64_t r = o_add(id, sub);
    --g9_in_add;
    slog("G9DIAG GameTutorial::add id=%d sub=%d returned", id, sub);
    dump_tutorial_map("after add");
    return r;
}

// --- Text::get(int, ...) / Text::getFor(int, int, int, ...): GOT slots 0x16e62d0 / 0x16edda0 -> asm thunks (memory only).
// The thunks keep the argument registers (rax/al intact for the varargs), call the original, then log key and returned
// string from the values saved on their own stack (re-entrant). Only calls made inside GameTutorial::add are logged. Limitation: a 7th+ integer argument passed on the
// stack would be shifted by the thunk's call; tutorial texts use at most a few format arguments.
extern "C" { void* g9_orig_get = nullptr; void* g9_orig_getfor = nullptr; }
extern "C" SYSV void g9_text_log(int kind, const void* out, int a, int b, int c) {
    if (!g9_in_add) return;
    std::string t = sstr(out);
    if (kind == 0) slog("G9DIAG Text::get key=%d -> \"%s\"", a, t.c_str());
    else slog("G9DIAG Text::getFor key=%d/%d/%d -> \"%s\"", a, b, c, t.c_str());
}
asm(R"(
.text
.globl g9_get_thunk
g9_get_thunk:
    push %rdi
    push %rsi
    push %rdx
    call *g9_orig_get(%rip)
    push %rax
    push %rax
    mov $0, %edi
    mov 0x20(%rsp), %rsi
    mov 0x18(%rsp), %edx
    xor %ecx, %ecx
    xor %r8d, %r8d
    call g9_text_log
    pop %rax
    pop %rax
    add $0x18, %rsp
    ret

.globl g9_getfor_thunk
g9_getfor_thunk:
    push %rdi
    push %rsi
    push %rdx
    push %rcx
    push %r8
    call *g9_orig_getfor(%rip)
    push %rax
    push %rax
    mov $1, %edi
    mov 0x30(%rsp), %rsi
    mov 0x28(%rsp), %edx
    mov 0x20(%rsp), %ecx
    mov 0x18(%rsp), %r8d
    call g9_text_log
    pop %rax
    pop %rax
    add $0x28, %rsp
    ret
)");
extern "C" void g9_get_thunk();
extern "C" void g9_getfor_thunk();

// --- OverlayMessageWindow::OverlayMessageWindow(std::string, const std::string&, bool) 0x105dcd0
typedef void (SYSV* PFN_omw)(void*, void*, const void*, bool);
static PFN_omw o_omw;
static float g_bg_alpha = 0.f;
static std::atomic<int> n_omw{0};
static SYSV void h_omw(void* self, void* title, const void* msg, bool b) {
    int n = n_omw.fetch_add(1) + 1;
    std::string t = sstr(title), m = sstr(msg);   // read before the call: the by-value title may be moved
    slog("G9DIAG OverlayMessageWindow #%d this=%p bool=%d background(element 1000) alpha=%.3f caller=image+0x%llx title=\"%s\" msg=\"%s\"",
         n, self, (int)b, g_mode == 'C' ? 0.f : g_bg_alpha, off_of(__builtin_return_address(0)), t.c_str(), m.c_str());
    o_omw(self, title, msg, b);
    shot_later(900);
}

// --- GamePlayer::doViewTutorial(int, bool) 0x1103e20 (how the game marks a tutorial as viewed)
typedef uint64_t (SYSV* PFN_view)(void*, int, bool);
static PFN_view o_view;
static SYSV uint64_t h_view(void* self, int id, bool b) {
    slog("G9DIAG GamePlayer::doViewTutorial this=%p id=%d flag=%d caller=image+0x%llx", self, id, (int)b, off_of(__builtin_return_address(0)));
    return o_view(self, id, b);
}

void g9diag_install(uint8_t* base, uint64_t (*find)(const char*)) {
    GB = base;
    o_setvis = (PFN_setvis)find("_ZN13DisplayObject13setVisibilityEi");
    const char* m = getenv("NOBLEMEN_G9DIAG");
    g_mode = (m && *m) ? m[0] : '0';
    slog("G9DIAG mode=%c (0 = log only, A = block addScreenOverlay, B = no target (log only), C = background alpha 0 in OverlayMessageWindow, D = menu pointerAlpha 0, E = battle cue style in menus)", g_mode);

    static const uint8_t pro14[14] = {0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x53, 0x48, 0x83, 0xEC, 0x28};
    o_overlay = (PFN_overlay)hook_prologue(0x1137a90, pro14, 14, (void*)&h_overlay, "addScreenOverlay");
    o_cue2 = (PFN_cue2)hook_prologue(0x1136db0, pro14, 14, (void*)&h_cue2, "GameTutorialCue ctor (DisplayObject*)");

    static const uint8_t cue1[16] = {0x55, 0x41, 0x56, 0x53, 0x48, 0x83, 0xEC, 0x10, 0x0F, 0x29, 0x04, 0x24, 0x41, 0x89, 0xD6, 0x89};
    // 0x1135cb0: push rbp; push r14; push rbx; sub rsp,0x10; movaps [rsp],xmm0; mov r14d,edx  (15 bytes) + next byte check
    o_cue1 = (PFN_cue1)hook_prologue(0x1135cb0, cue1, 15, (void*)&h_cue1, "GameTutorialCue ctor (Vec2)");

    static const uint8_t pro17_add[17] = {0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x53, 0x48, 0x81, 0xEC, 0x88, 0x03, 0x00, 0x00};
    o_add = (PFN_add)hook_prologue(0x12c59b0, pro17_add, 17, (void*)&h_add, "GameTutorial::add");

    static const uint8_t pro17_omw[17] = {0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x53, 0x48, 0x81, 0xEC, 0xC8, 0x00, 0x00, 0x00};
    o_omw = (PFN_omw)hook_prologue(0x105dcd0, pro17_omw, 17, (void*)&h_omw, "OverlayMessageWindow ctor");

    // doViewTutorial: 11 push bytes + `mov r15, [rip+0x5d4af6]` (GOT 0x16d8928), re-encoded as movabs + load
    static const uint8_t pro_view[18] = {0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x53, 0x50,
                                         0x4C, 0x8B, 0x3D, 0xF6, 0x4A, 0x5D, 0x00};
    uint8_t extra[13];
    extra[0] = 0x49; extra[1] = 0xBF;                       // movabs r15, imm64
    uint64_t got = (uint64_t)(GB + 0x16d8928);
    memcpy(extra + 2, &got, 8);
    extra[10] = 0x4D; extra[11] = 0x8B; extra[12] = 0x3F;  // mov r15, [r15]
    o_view = (PFN_view)hook_prologue(0x1103e20, pro_view, 18, (void*)&h_view, "GamePlayer::doViewTutorial", extra, 13, 7);

    {   // Text::get / Text::getFor GOT slots (memory only); originals resolved from the GOT itself
        void** sg = (void**)(GB + 0x16e62d0); void** sf = (void**)(GB + 0x16edda0);
        if ((uint8_t*)*sg == GB + 0xb580c0 && (uint8_t*)*sf == GB + 0xb5a1b0) {
            g9_orig_get = *sg; g9_orig_getfor = *sf;
            DWORD old;
            VirtualProtect(sg, 8, PAGE_READWRITE, &old); *sg = (void*)&g9_get_thunk; VirtualProtect(sg, 8, old, &old);
            VirtualProtect(sf, 8, PAGE_READWRITE, &old); *sf = (void*)&g9_getfor_thunk; VirtualProtect(sf, 8, old, &old);
            slog("G9DIAG Text::get / Text::getFor GOT slots redirected (logging only inside GameTutorial::add)");
        } else slog("G9DIAG Text GOT slots do not point to 0xb580c0/0xb5a1b0 (%p %p); text logging NOT installed", *sg, *sf);
    }
    // Background alpha of OverlayMessageWindow: movss xmm0, [rip-0x83cce3] (0x8210a0) at 0x105dd7b
    memcpy(&g_bg_alpha, GB + 0x8210a0, 4);
    static const uint8_t bg_load[8] = {0xF3, 0x0F, 0x10, 0x05, 0x1D, 0x33, 0x7C, 0xFF};
    uint8_t* at = GB + 0x105dd7b;
    if (memcmp(at, bg_load, 8) != 0) slog("G9DIAG background alpha load mismatch at image+0x105dd7b; mode C unavailable");
    else if (g_mode == 'C') {
        static const uint8_t zero[8] = {0x0F, 0x57, 0xC0, 0x90, 0x90, 0x90, 0x90, 0x90};   // xorps xmm0,xmm0; nop x5
        write_code(at, zero, 8);
        slog("G9DIAG mode C: OverlayMessageWindow background alpha %.3f -> 0 (image+0x105dd7b patched in memory)", g_bg_alpha);
    } else slog("G9DIAG OverlayMessageWindow background alpha constant = %.3f (image+0x8210a0)", g_bg_alpha);
    // G9.3b mode D: GameTutorial::add stores pointerAlpha = 0.65 (0x3f266666) at 0x12c5a2a when Game::environment is null
    // (menus), together with pointerTexture "UI_reverse_circle_mask.png" and pointerColor 0. D writes 0 instead (memory only).
    static const uint8_t pa_store[8] = {0x41, 0xC7, 0x04, 0x24, 0x66, 0x66, 0x26, 0x3F};
    uint8_t* pa = GB + 0x12c5a2a;
    if (memcmp(pa, pa_store, 8) != 0) slog("G9DIAG pointerAlpha store mismatch at image+0x12c5a2a; mode D unavailable");
    else if (g_mode == 'D') {
        static const uint8_t zero[8] = {0x41, 0xC7, 0x04, 0x24, 0x00, 0x00, 0x00, 0x00};
        write_code(pa, zero, 8);
        slog("G9DIAG mode D: menu pointerAlpha 0.65 -> 0 (image+0x12c5a2a patched in memory); texture and colour unchanged");
    }
    // G9.3b mode E: the jne at 0x12c5a28 skips the menu overrides when Game::environment is set (battle). E makes it always
    // jump, so menus keep the battle cue style: pointerTexture "attack_button_bg", colour 0xffffff, alpha 0.25 (memory only).
    uint8_t* jn = GB + 0x12c5a28;
    if (jn[0] != 0x75 || jn[1] != 0x21) slog("G9DIAG menu-style branch mismatch at image+0x12c5a28; mode E unavailable");
    else if (g_mode == 'E') {
        static const uint8_t jmp[1] = {0xEB};
        write_code(jn, jmp, 1);
        slog("G9DIAG mode E: menu cues use the battle style (attack_button_bg, white, 0.25); image+0x12c5a28 jne -> jmp in memory");
    }
    if (g_mode == 'B') slog("G9DIAG mode B: no setFilled in the cue; hiding the cue sprite +0x608 instead (setVisibility=%p)", (void*)o_setvis);
}
