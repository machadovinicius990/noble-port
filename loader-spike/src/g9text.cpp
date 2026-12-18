// G9.3d: PC wording for the tutorial texts (built only into build/g9text.exe, -DG9TEXT).
// Only Text::get (0xb580c0) and Text::getFor (0xb5a1b0) are touched, through their GOT slots 0x16e62d0 / 0x16edda0 (memory
// only; the library file is never written). A text is rewritten only when:
//   1. the call returns into GameTutorial::add (0x12c59b0 .. 0x12dd721), read from the call's own return address;
//   2. its key is one of the approved keys below (G9_3D_TEXT_SWAP.md, table "aplicado");
//   3. the PC mode is on (in the touch mode the original wording is right);
//   4. the original text still contains the expected English words (else: original kept, warning in the log).
// {action} placeholders read the first key of that action through platform_action_key_text(), the single place where a
// text reads a key (run/controls.ini names; MOUSE1/2/3 spelled out). An empty action keeps the original text (warning).
// The thunks do not move the stack the original sees: they swap the return address for a post-handler, so stack-passed
// varargs reach Text::get/getFor unchanged; argument registers (and xmm0-7, al) are saved and restored around the entry hook.
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);
std::string platform_action_key_text(const char* action);
bool platform_pc_mode();
extern "C" SYSV void* sh_malloc(size_t n);
extern "C" SYSV void sh_free(void* p);

static uint8_t* GB = nullptr;
static uint64_t g_add_lo = 0, g_add_hi = 0;

// libc++ (NDK) std::string, x86-64: short = byte0 size<<1, data at +1 (<= 22 chars); long = +0 alloc|1, +8 size, +16 data.
static std::string sread(const void* p) {
    const uint8_t* b = (const uint8_t*)p;
    if (!(b[0] & 1)) return std::string((const char*)b + 1, b[0] >> 1);
    return std::string(*(const char* const*)(b + 16), *(const size_t*)(b + 8));
}
// Rewrites the string object the caller owns (the sret Text::get/getFor just filled). The old long buffer came from the
// library's operator new (malloc import -> sh_malloc), so sh_free releases it; the new one is allocated the same way, and the
// caller frees it with its own operator delete (free import -> sh_free).
static void swrite(void* p, const std::string& s) {
    uint8_t* b = (uint8_t*)p;
    if (b[0] & 1) sh_free(*(void**)(b + 16));
    if (s.size() <= 22) {
        memset(b, 0, 24);
        b[0] = (uint8_t)(s.size() << 1);
        memcpy(b + 1, s.data(), s.size());
    } else {
        size_t alloc = (s.size() + 16) & ~(size_t)15;   // room for the terminator, even
        char* d = (char*)sh_malloc(alloc);
        memcpy(d, s.data(), s.size());
        d[s.size()] = 0;
        *(size_t*)b = alloc | 1;
        *(size_t*)(b + 8) = s.size();
        *(char**)(b + 16) = d;
    }
}

// --- approved keys (G9.3d). kind 0 = Text::get(id); kind 1 = Text::getFor(2, id, field).
// whole = the original must be exactly `from` and becomes `to`; otherwise every occurrence of `from` is replaced.
struct Rule { int kind, id, field; bool whole; const char* from; const char* to; };
static const Rule g_rules[] = {
    {0, 397, 0, true, "Drag to Move", "{move_forward} {move_left} {move_back} {move_right} to Move"},
    {0, 398, 0, true, "Drag to Look", "Move the Mouse to Look"},
    {0, 399, 0, true, "Toggle Run On/Off", "{run}: Toggle Run On/Off"},
    {0, 402, 0, true, "Slight press to Aim", "{aim} to Aim"},
    {0, 403, 0, true, "Hard press to Shoot", "{fire} to Shoot"},
    {0, 404, 0, true, "Tap to Aim", "{aim} to Aim"},
    {0, 405, 0, true, "Press and Hold to Shoot", "Hold {fire} to Shoot"},
    {1, 98, 2, false, "double tap anywhere to jump over cover and immediately turn around.", "press {jump_cover} to jump over cover."},
    {1, 59, 2, false, "tap them quickly", "press {melee_block} (Defense) or {melee_critical} (Critical Strike) quickly"},
    {1, 166, 2, true, "You can custom tailor your controls, including button placement and other things in the options menu during battle.",
     "Mouse sensitivity can be changed in the Options menu."},
    {1, 39, 2, false, "Tap a unit to select it, then tap anywhere", "Click a unit to select it, then click anywhere"},
    {1, 39, 2, false, "tap an enemy", "click an enemy"},
    {1, 25, 5, false, "Tap an army to select it. Tap a tile", "Click an army to select it. Click a tile"},
    {1, 108, 1, false, "Tap and hold your Army", "Click and hold your Army"},
    {1, 61, 2, false, "by pressing the", "by clicking the"},
    {1, 135, 2, false, "by tapping your Nobleman's name", "by clicking your Nobleman's name"},
#ifdef G93E
    {1, 60, 2, false, "Tap the Quick Reload icon", "Press {reload} to Quick Reload"},   // G9.3e/G13.6: show {reload} key instead of mouse click
#endif
#ifdef G93F
    {1, 76, 2, false, "devastate an entire enemy squad!", "devastate an entire enemy squad! Press {ammo} to open ammo or {ammo_2} for HE."},   // G9.3f: requested by the user
#endif
};

static std::string one_line(std::string s) { for (char& c : s) if (c == '\n' || c == '\r') c = '|'; return s; }

// Expands {action}; false when an action has no key (the caller keeps the original text).
static bool expand(const std::string& in, std::string& out, std::string& missing) {
    out.clear();
    for (size_t i = 0; i < in.size();) {
        if (in[i] == '{') {
            size_t j = in.find('}', i);
            std::string act = in.substr(i + 1, j - i - 1);
            std::string k = platform_action_key_text(act.c_str());
            if (k.empty()) { missing = act; return false; }
            out += k; i = j + 1;
        } else out += in[i++];
    }
    return true;
}

static void apply(int kind, void* sret, int a, int b, int c) {
    int id = kind == 0 ? a : b, field = kind == 0 ? 0 : c;
    if (kind == 1 && a != 2) return;
    std::string orig = sread(sret), text = orig;
    bool any_rule = false, changed = false;
    for (const Rule& r : g_rules) {
        if (r.kind != kind || r.id != id || r.field != field) continue;
        any_rule = true;
        if (!platform_pc_mode()) continue;
        std::string to, missing;
        if (!expand(r.to, to, missing)) {
            slog("G9TEXT WARNING key=%s%d/%d: action '%s' has no key in controls.ini; original text kept", kind ? "2/" : "get ", id, field, missing.c_str());
            return;
        }
        bool hit = false;
        if (r.whole) {
            if (text == r.from) { text = to; hit = true; }
        } else {
            size_t p = 0;
            while ((p = text.find(r.from, p)) != std::string::npos) { text.replace(p, strlen(r.from), to); p += to.size(); hit = true; }
        }
        changed |= hit;
        if (!hit) {
            slog("G9TEXT WARNING key=%s%d/%d: expected words not found; original text kept: \"%s\"", kind ? "2/" : "get ", id, field, one_line(orig).c_str());
            return;
        }
    }
    if (changed) {
        swrite(sret, text);
        slog("G9TEXT swap key=%s%d/%d: \"%s\" -> \"%s\"", kind ? "2/" : "get ", id, field, one_line(orig).c_str(), one_line(text).c_str());
    } else if (any_rule) slog("G9TEXT key=%s%d/%d kept (touch mode): \"%s\"", kind ? "2/" : "get ", id, field, one_line(orig).c_str());
    else slog("G9TEXT seen (no rule) key=%s%d/%d: \"%s\"", kind ? "2/" : "get ", id, field, one_line(orig).c_str());
}

#ifdef G94B
// G9.4b: texts that mention video ads (G9_4A_ADS.md §4, approved by the user). Text::get(id) only, any caller, both input
// modes (the videos are gone in both). The original English text must match exactly; otherwise it is kept (warning).
struct AdRule { int id; const char* from; const char* to; };
static const AdRule g_ad_rules[] = {
    {913,  "Make any purchase to disable all involuntary ads!", ""},
    {1826, "Watch a video ad to recycle war shop", "Click to recycle the war shop"},
    {1680, "Watch an ad to double your Silver?", "Double your Silver?"},
    {1681, "Watch an ad to triple your Silver?", "Triple your Silver?"},
    {1682, "Watch an ad to quadruple your Silver?", "Quadruple your Silver?"},
    {1683, "Watch an ad to increase your Silver?", "Increase your Silver?"},
    {578,  "Watch", "Collect"},
};
static void ad_text(void* sret, int id) {
    if (id != 913 && id != 1826 && id != 578 && (id < 1680 || id > 1683)) return;   // hot path: one compare per call
    for (const AdRule& r : g_ad_rules) {
        if (r.id != id) continue;
        std::string orig = sread(sret);
        static int seen[2000];
        bool first = seen[id]++ == 0;
        if (orig != r.from) {
            if (first) slog("G9.4b WARNING text %d: original \"%s\" is not the expected English text; kept", id, one_line(orig).c_str());
            return;
        }
        swrite(sret, r.to);
        if (first) slog("G9.4b text %d: \"%s\" -> \"%s\" (logged once)", id, r.from, r.to);
        return;
    }
}
#endif

// --- per-thread frames: the thunk enters, the original runs with the caller's exact stack, the post-handler leaves.
struct Frame { uint64_t ret; void* sret; int kind, a, b, c; };
static thread_local std::vector<Frame>* t_frames = nullptr;
extern "C" SYSV void g9t_enter(int kind, uint64_t ret, void* sret, int a, int b, int c) {
    if (!t_frames) t_frames = new std::vector<Frame>();
    t_frames->push_back({ret, sret, kind, a, b, c});
}
extern "C" SYSV uint64_t g9t_leave() {
    Frame f = t_frames->back();
    t_frames->pop_back();
    if (f.kind != 2 && f.ret >= g_add_lo && f.ret < g_add_hi) apply(f.kind, f.sret, f.a, f.b, f.c);
#ifdef G94B
    else if (f.kind == 0) ad_text(f.sret, f.a);
#endif
#ifdef G122
    // 497 "End Turn", 496 "Enemy Turn" (Text::get); 1687 = attack phase label (Text::getUpper, WorldMapScreen::refresh 0x12bd375)
#ifdef G122C
    const bool enemy_label = false;       // G12.2c: no key on "Enemy Turn" (Enter does nothing then)
#else
    const bool enemy_label = f.a == 496;
#endif
    if (((f.kind == 0 && (enemy_label || f.a == 497)) || (f.kind == 2 && f.a == 1687)) && platform_pc_mode() &&
        f.ret >= (uint64_t)(GB + 0x12b6000) && f.ret < (uint64_t)(GB + 0x12c3040)) {
        extern const char* g122_end_turn_label_c();
        std::string orig = sread(f.sret);
        const std::string tag = std::string(" [") + g122_end_turn_label_c() + "]";
        if (!orig.empty() && (orig.size() < tag.size() || orig.compare(orig.size() - tag.size(), tag.size(), tag) != 0)) {
            std::string nw = orig + tag;
            swrite(f.sret, nw);
            static int s_g122_seen[1688];
            if (s_g122_seen[f.a]++ < 3) slog("G12.2 label id=%d: \"%s\" -> \"%s\"", f.a, one_line(orig).c_str(), one_line(nw).c_str());
        }
    }
#endif
    return f.ret;
}
extern "C" { void* g9t_orig_get = nullptr; void* g9t_orig_getfor = nullptr; void* g9t_orig_getupper = nullptr; }
// Entry: rsp = 8 mod 16. Save rdi rsi rdx rcx r8 r9 rax + xmm0-7 (0xb8 bytes -> rsp = 0 mod 16), call g9t_enter, restore,
// replace the return address with the post-handler and jump to the original. Post-handler: rax = sret (kept), call
// g9t_leave (it rewrites the string if needed and returns the real return address), jump there.
#define G9T_SAVE \
    "    sub $0xb8, %rsp\n" \
    "    mov %rdi, 0x00(%rsp)\n    mov %rsi, 0x08(%rsp)\n    mov %rdx, 0x10(%rsp)\n    mov %rcx, 0x18(%rsp)\n" \
    "    mov %r8, 0x20(%rsp)\n    mov %r9, 0x28(%rsp)\n    mov %rax, 0x30(%rsp)\n" \
    "    movdqu %xmm0, 0x38(%rsp)\n    movdqu %xmm1, 0x48(%rsp)\n    movdqu %xmm2, 0x58(%rsp)\n    movdqu %xmm3, 0x68(%rsp)\n" \
    "    movdqu %xmm4, 0x78(%rsp)\n    movdqu %xmm5, 0x88(%rsp)\n    movdqu %xmm6, 0x98(%rsp)\n    movdqu %xmm7, 0xa8(%rsp)\n"
#define G9T_RESTORE \
    "    mov 0x00(%rsp), %rdi\n    mov 0x08(%rsp), %rsi\n    mov 0x10(%rsp), %rdx\n    mov 0x18(%rsp), %rcx\n" \
    "    mov 0x20(%rsp), %r8\n    mov 0x28(%rsp), %r9\n    mov 0x30(%rsp), %rax\n" \
    "    movdqu 0x38(%rsp), %xmm0\n    movdqu 0x48(%rsp), %xmm1\n    movdqu 0x58(%rsp), %xmm2\n    movdqu 0x68(%rsp), %xmm3\n" \
    "    movdqu 0x78(%rsp), %xmm4\n    movdqu 0x88(%rsp), %xmm5\n    movdqu 0x98(%rsp), %xmm6\n    movdqu 0xa8(%rsp), %xmm7\n" \
    "    add $0xb8, %rsp\n"
asm(".text\n"
    ".globl g9t_get_thunk\n"
    "g9t_get_thunk:\n" G9T_SAVE
    "    mov $0, %edi\n    mov 0xb8(%rsp), %rsi\n    mov 0x00(%rsp), %rdx\n    mov 0x08(%rsp), %ecx\n    xor %r8d, %r8d\n    xor %r9d, %r9d\n"
    "    call g9t_enter\n" G9T_RESTORE
    "    lea g9t_after(%rip), %r11\n    mov %r11, (%rsp)\n    jmp *g9t_orig_get(%rip)\n"
    ".globl g9t_getfor_thunk\n"
    "g9t_getfor_thunk:\n" G9T_SAVE
    "    mov $1, %edi\n    mov 0xb8(%rsp), %rsi\n    mov 0x00(%rsp), %rdx\n    mov 0x08(%rsp), %ecx\n    mov 0x10(%rsp), %r8d\n    mov 0x18(%rsp), %r9d\n"
    "    call g9t_enter\n" G9T_RESTORE
    "    lea g9t_after(%rip), %r11\n    mov %r11, (%rsp)\n    jmp *g9t_orig_getfor(%rip)\n"
    ".globl g9t_getupper_thunk\n"
    "g9t_getupper_thunk:\n" G9T_SAVE
    "    mov $2, %edi\n    mov 0xb8(%rsp), %rsi\n    mov 0x00(%rsp), %rdx\n    mov 0x08(%rsp), %ecx\n    xor %r8d, %r8d\n    xor %r9d, %r9d\n"
    "    call g9t_enter\n" G9T_RESTORE
    "    lea g9t_after(%rip), %r11\n    mov %r11, (%rsp)\n    jmp *g9t_orig_getupper(%rip)\n"
    "g9t_after:\n"
    "    push %rax\n    sub $8, %rsp\n    call g9t_leave\n    mov %rax, %r11\n    add $8, %rsp\n    pop %rax\n    jmp *%r11\n");
extern "C" void g9t_get_thunk();
extern "C" void g9t_getfor_thunk();
extern "C" void g9t_getupper_thunk();

void g9text_install(uint8_t* base) {
    GB = base;
    g_add_lo = (uint64_t)(GB + 0x12c59b0);
    g_add_hi = (uint64_t)(GB + 0x12dd721);
    void** sg = (void**)(GB + 0x16e62d0);
    void** sf = (void**)(GB + 0x16edda0);
    if ((uint8_t*)*sg != GB + 0xb580c0 || (uint8_t*)*sf != GB + 0xb5a1b0) {
        slog("G9TEXT Text GOT slots do not point to 0xb580c0/0xb5a1b0 (%p %p); tutorial PC texts NOT installed", *sg, *sf);
        return;
    }
    g9t_orig_get = *sg; g9t_orig_getfor = *sf;
    DWORD old;
    VirtualProtect(sg, 8, PAGE_READWRITE, &old); *sg = (void*)&g9t_get_thunk; VirtualProtect(sg, 8, old, &old);
    VirtualProtect(sf, 8, PAGE_READWRITE, &old); *sf = (void*)&g9t_getfor_thunk; VirtualProtect(sf, 8, old, &old);
#ifdef G122
    void** su = (void**)(GB + 0x16edc08);   // Text::getUpper(int, ...) GOT slot
    if ((uint8_t*)*su == GB + 0xb585a0) {
        g9t_orig_getupper = *su;
        VirtualProtect(su, 8, PAGE_READWRITE, &old); *su = (void*)&g9t_getupper_thunk; VirtualProtect(su, 8, old, &old);
        slog("G12.2 label: Text::getUpper GOT slot redirected (attack phase label 1687)");
    } else slog("G12.2 label: Text::getUpper GOT slot unexpected (%p); attack phase label keeps no key", *su);
#endif
    slog("G9TEXT installed: Text::get / Text::getFor GOT slots redirected; %d rules; swap only inside GameTutorial::add, PC mode, English", (int)(sizeof g_rules / sizeof g_rules[0]));
    std::string mv;
    for (const char* a : {"move_forward", "move_left", "move_back", "move_right", "run", "aim", "fire", "jump_cover", "melee_block", "melee_critical"})
        mv += std::string(a) + "=[" + platform_action_key_text(a) + "] ";
    slog("G9TEXT key texts now: %s", mv.c_str());
}
