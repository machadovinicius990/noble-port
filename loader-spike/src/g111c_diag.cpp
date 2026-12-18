// G11.1c: Diagnostic-only heap + GL leak tracker for Tactical Mode toggles (-DG111C_DIAG).
// Compiled ONLY into build/g111c_diag.exe. Never changes game behavior.
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

void slog(const char* fmt, ...);
extern bool g99b_options_open();

static uint8_t* g_so_base = nullptr;
static uint64_t g_so_end = 0;
static std::atomic<bool> g_diag_ready{false};
static thread_local bool t_in_diag = false;

void g111c_set_game_base(uint8_t* base, size_t span) {
    g_so_base = base;
    g_so_end = (uint64_t)base + span;
    g_diag_ready.store(true, std::memory_order_release);
    slog("G111C_DIAG: armed game_base=%p span=0x%llx", base, (unsigned long long)span);
}

static uint32_t resolve_so_caller(void* ret0, void* fp) {
    if (!g_so_base) return 0;
    const uint64_t b = (uint64_t)g_so_base;
    const uint64_t a0 = (uint64_t)ret0;
    auto is_so = [&](uint64_t a) -> bool { return a >= b && a < g_so_end; };
    auto is_alloc_wrapper = [&](uint64_t off) -> bool {
        // _Znwm (0x14d9eb0..0x14d9f10), _Znam (0x14d9f10..0x14d9fa0), PLT (>= 0x1510000)
        return (off >= 0x14d9e80 && off < 0x14da050) || off >= 0x1510000;
    };
    if (is_so(a0)) {
        uint32_t off0 = (uint32_t)(a0 - b);
        if (!is_alloc_wrapper(off0)) return off0;
        // Scan a few stack slots above current frame for the real C++ caller of operator new
        if (fp) {
            const uint64_t* sp = (const uint64_t*)fp;
            for (int i = 1; i <= 14; ++i) {
                uint64_t cand = sp[i];
                if (is_so(cand)) {
                    uint32_t co = (uint32_t)(cand - b);
                    if (!is_alloc_wrapper(co) && co >= 0x100000) return co;
                }
            }
        }
        return off0;
    }
    return 0; // non-game caller (loader/ANGLE/CRT)
}

// ---------------- Heap tracking ----------------
struct HeapRec {
    uint32_t caller;
    size_t size;
    int epoch;
};
struct EpochHeapDelta {
    int64_t alloc_cnt = 0, free_cnt = 0;
    int64_t alloc_bytes = 0, free_bytes = 0;
};

static std::mutex g_mx;
static std::unordered_map<void*, HeapRec> g_live_heap;
static size_t g_live_heap_bytes = 0;
static int g_epoch = 0;
static int g_battle_base_epoch = 0;
static EpochHeapDelta g_ep_heap;

void g111c_on_alloc(void* p, size_t sz, void* ret0, void* fp) {
    if (!p || !g_diag_ready.load(std::memory_order_acquire) || t_in_diag) return;
    t_in_diag = true;
    const uint32_t caller = resolve_so_caller(ret0, fp);
    {
        std::lock_guard<std::mutex> lk(g_mx);
        auto it = g_live_heap.find(p);
        if (it != g_live_heap.end()) {
            g_live_heap_bytes -= it->second.size;
            it->second = {caller, sz, g_epoch};
        } else {
            g_live_heap.emplace(p, HeapRec{caller, sz, g_epoch});
        }
        g_live_heap_bytes += sz;
        g_ep_heap.alloc_cnt++;
        g_ep_heap.alloc_bytes += (int64_t)sz;
    }
    t_in_diag = false;
}

void g111c_on_free(void* p) {
    if (!p || !g_diag_ready.load(std::memory_order_acquire) || t_in_diag) return;
    t_in_diag = true;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        auto it = g_live_heap.find(p);
        if (it != g_live_heap.end()) {
            g_live_heap_bytes -= it->second.size;
            g_ep_heap.free_cnt++;
            g_ep_heap.free_bytes += (int64_t)it->second.size;
            g_live_heap.erase(it);
        }
    }
    t_in_diag = false;
}

void g111c_on_realloc(void* old_p, void* new_p, size_t new_sz, void* ret0, void* fp) {
    if (!g_diag_ready.load(std::memory_order_acquire) || t_in_diag) return;
    if (old_p) g111c_on_free(old_p);
    if (new_p && new_sz) g111c_on_alloc(new_p, new_sz, ret0, fp);
}

// ---------------- GL tracking ----------------
struct GlTexRec {
    uint32_t gen_caller = 0;
    uint32_t img_caller = 0;
    int w = 0, h = 0;
    uint32_t fmt = 0;
    size_t est_bytes = 0;
    int epoch = 0;
};
struct GlFboRec { uint32_t caller = 0; int epoch = 0; };
struct GlRbRec  { uint32_t gen_caller = 0; uint32_t st_caller = 0; int w = 0, h = 0, samples = 1; uint32_t fmt = 0; size_t est_bytes = 0; int epoch = 0; };
struct GlBufRec { uint32_t gen_caller = 0; uint32_t data_caller = 0; size_t bytes = 0; int epoch = 0; };

struct GlStorageEv {
    const char* kind;
    uint32_t caller;
    uint32_t id;
    int w, h;
    uint32_t fmt;
    size_t bytes;
};

static std::unordered_map<uint32_t, GlTexRec> g_gl_tex;
static std::unordered_map<uint32_t, GlFboRec> g_gl_fbo;
static std::unordered_map<uint32_t, GlRbRec>  g_gl_rb;
static std::unordered_map<uint32_t, GlBufRec> g_gl_buf;

static int g_ep_tex_gen = 0, g_ep_tex_del = 0;
static int g_ep_fbo_gen = 0, g_ep_fbo_del = 0;
static int g_ep_rb_gen  = 0, g_ep_rb_del  = 0;
static int g_ep_buf_gen = 0, g_ep_buf_del = 0;
static int64_t g_ep_tex_bytes = 0, g_ep_rb_bytes = 0, g_ep_buf_bytes = 0;
static std::vector<GlStorageEv> g_ep_gl_evs;

static uint32_t g_bound_tex_2d = 0;
static uint32_t g_bound_rb = 0;
static std::unordered_map<uint32_t, uint32_t> g_bound_buf; // target -> id

static size_t gl_fmt_bpp(uint32_t fmt, uint32_t type) {
    switch (fmt) {
        case 0x1908: // GL_RGBA
            if (type == 0x140B) return 8; // HALF_FLOAT
            if (type == 0x1406) return 16; // FLOAT
            if (type == 0x8033 || type == 0x8034) return 2; // 4444 / 5551
            return 4;
        case 0x1907: // GL_RGB
            if (type == 0x8363) return 2; // 565
            if (type == 0x140B) return 6;
            return 4; // GPU aligns RGB8 to 4B
        case 0x8058: case 0x8C43: case 0x8059: case 0x88F0: case 0x81A6: case 0x8CAC: case 0x822E: // RGBA8, SRGB8_ALPHA8, RGB10_A2, DEPTH24_STENCIL8, DEPTH24, DEPTH32F, R32F
            return 4;
        case 0x881A: case 0x822F: case 0x8CAD: // RGBA16F, RG16F(4), DEPTH32F_STENCIL8(8)
            return (fmt == 0x822F) ? 4 : 8;
        case 0x8814: // RGBA32F
            return 16;
        case 0x881B: case 0x8C3A: // RGB16F(8), R11F_G11F_B10F(4)
            return (fmt == 0x8C3A) ? 4 : 8;
        case 0x8051: case 0x8C41: // RGB8, SRGB8
            return 4;
        case 0x8D62: case 0x8056: case 0x8057: case 0x81A5: case 0x822D: case 0x822B: // RGB565, RGBA4, RGB5_A1, DEPTH16, R16F, RG8
            return 2;
        case 0x8229: case 0x1903: case 0x1906: case 0x1909: // R8, RED, ALPHA, LUMINANCE
            return 1;
        case 0x1902: // GL_DEPTH_COMPONENT
            return (type == 0x1403) ? 2 : 4;
        case 0x84F9: // GL_DEPTH_STENCIL
            return 4;
        default:
            return 4;
    }
}

void g111c_gl_bind_tex(uint32_t target, uint32_t id) {
    if (!g_diag_ready.load(std::memory_order_acquire) || t_in_diag) return;
    if (target == 0x0DE1) { std::lock_guard<std::mutex> lk(g_mx); g_bound_tex_2d = id; }
}
void g111c_gl_bind_rb(uint32_t id) {
    if (!g_diag_ready.load(std::memory_order_acquire) || t_in_diag) return;
    std::lock_guard<std::mutex> lk(g_mx); g_bound_rb = id;
}
void g111c_gl_bind_buf(uint32_t target, uint32_t id) {
    if (!g_diag_ready.load(std::memory_order_acquire) || t_in_diag) return;
    t_in_diag = true;
    { std::lock_guard<std::mutex> lk(g_mx); g_bound_buf[target] = id; }
    t_in_diag = false;
}

void g111c_gl_gen_tex(int n, const uint32_t* ids, void* ret0, void* fp) {
    if (!g_diag_ready.load(std::memory_order_acquire) || t_in_diag || n <= 0 || !ids) return;
    t_in_diag = true;
    uint32_t c = resolve_so_caller(ret0, fp);
    {
        std::lock_guard<std::mutex> lk(g_mx);
        for (int i = 0; i < n; ++i) if (ids[i]) { g_gl_tex[ids[i]] = GlTexRec{c, 0, 0, 0, 0, 0, g_epoch}; g_ep_tex_gen++; }
    }
    t_in_diag = false;
}
void g111c_gl_del_tex(int n, const uint32_t* ids) {
    if (!g_diag_ready.load(std::memory_order_acquire) || t_in_diag || n <= 0 || !ids) return;
    t_in_diag = true;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        for (int i = 0; i < n; ++i) if (ids[i] && g_gl_tex.erase(ids[i])) g_ep_tex_del++;
    }
    t_in_diag = false;
}
void g111c_gl_tex_image(const char* kind, uint32_t target, int level, uint32_t ifmt, int w, int h, uint32_t type, void* ret0, void* fp) {
    if (!g_diag_ready.load(std::memory_order_acquire) || t_in_diag) return;
    if (level != 0 || w <= 0 || h <= 0) return;
    t_in_diag = true;
    uint32_t c = resolve_so_caller(ret0, fp);
    size_t b = (size_t)w * (size_t)h * gl_fmt_bpp(ifmt, type);
    {
        std::lock_guard<std::mutex> lk(g_mx);
        uint32_t id = (target == 0x0DE1) ? g_bound_tex_2d : 0;
        if (id) {
            auto& r = g_gl_tex[id];
            r.img_caller = c; r.w = w; r.h = h; r.fmt = ifmt; r.est_bytes = b; r.epoch = g_epoch;
        }
        g_ep_tex_bytes += (int64_t)b;
        if (g_ep_gl_evs.size() < 256) g_ep_gl_evs.push_back({kind, c, id, w, h, ifmt, b});
    }
    t_in_diag = false;
}

void g111c_gl_gen_fbo(int n, const uint32_t* ids, void* ret0, void* fp) {
    if (!g_diag_ready.load(std::memory_order_acquire) || t_in_diag || n <= 0 || !ids) return;
    t_in_diag = true;
    uint32_t c = resolve_so_caller(ret0, fp);
    {
        std::lock_guard<std::mutex> lk(g_mx);
        for (int i = 0; i < n; ++i) if (ids[i]) { g_gl_fbo[ids[i]] = GlFboRec{c, g_epoch}; g_ep_fbo_gen++; }
    }
    t_in_diag = false;
}
void g111c_gl_del_fbo(int n, const uint32_t* ids) {
    if (!g_diag_ready.load(std::memory_order_acquire) || t_in_diag || n <= 0 || !ids) return;
    t_in_diag = true;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        for (int i = 0; i < n; ++i) if (ids[i] && g_gl_fbo.erase(ids[i])) g_ep_fbo_del++;
    }
    t_in_diag = false;
}

void g111c_gl_gen_rb(int n, const uint32_t* ids, void* ret0, void* fp) {
    if (!g_diag_ready.load(std::memory_order_acquire) || t_in_diag || n <= 0 || !ids) return;
    t_in_diag = true;
    uint32_t c = resolve_so_caller(ret0, fp);
    {
        std::lock_guard<std::mutex> lk(g_mx);
        for (int i = 0; i < n; ++i) if (ids[i]) { g_gl_rb[ids[i]] = GlRbRec{c, 0, 0, 0, 1, 0, 0, g_epoch}; g_ep_rb_gen++; }
    }
    t_in_diag = false;
}
void g111c_gl_del_rb(int n, const uint32_t* ids) {
    if (!g_diag_ready.load(std::memory_order_acquire) || t_in_diag || n <= 0 || !ids) return;
    t_in_diag = true;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        for (int i = 0; i < n; ++i) if (ids[i] && g_gl_rb.erase(ids[i])) g_ep_rb_del++;
    }
    t_in_diag = false;
}
void g111c_gl_rb_storage(int samples, uint32_t fmt, int w, int h, void* ret0, void* fp) {
    if (!g_diag_ready.load(std::memory_order_acquire) || t_in_diag || w <= 0 || h <= 0) return;
    t_in_diag = true;
    uint32_t c = resolve_so_caller(ret0, fp);
    int s = samples > 1 ? samples : 1;
    size_t b = (size_t)w * (size_t)h * gl_fmt_bpp(fmt, 0) * (size_t)s;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        uint32_t id = g_bound_rb;
        if (id) {
            auto& r = g_gl_rb[id];
            r.st_caller = c; r.w = w; r.h = h; r.samples = s; r.fmt = fmt; r.est_bytes = b; r.epoch = g_epoch;
        }
        g_ep_rb_bytes += (int64_t)b;
        if (g_ep_gl_evs.size() < 256) g_ep_gl_evs.push_back({"RB", c, id, w, h, fmt, b});
    }
    t_in_diag = false;
}

void g111c_gl_gen_buf(int n, const uint32_t* ids, void* ret0, void* fp) {
    if (!g_diag_ready.load(std::memory_order_acquire) || t_in_diag || n <= 0 || !ids) return;
    t_in_diag = true;
    uint32_t c = resolve_so_caller(ret0, fp);
    {
        std::lock_guard<std::mutex> lk(g_mx);
        for (int i = 0; i < n; ++i) if (ids[i]) { g_gl_buf[ids[i]] = GlBufRec{c, 0, 0, g_epoch}; g_ep_buf_gen++; }
    }
    t_in_diag = false;
}
void g111c_gl_del_buf(int n, const uint32_t* ids) {
    if (!g_diag_ready.load(std::memory_order_acquire) || t_in_diag || n <= 0 || !ids) return;
    t_in_diag = true;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        for (int i = 0; i < n; ++i) if (ids[i] && g_gl_buf.erase(ids[i])) g_ep_buf_del++;
    }
    t_in_diag = false;
}
void g111c_gl_buf_data(uint32_t target, intptr_t sz, void* ret0, void* fp) {
    if (!g_diag_ready.load(std::memory_order_acquire) || t_in_diag || sz <= 0) return;
    t_in_diag = true;
    uint32_t c = resolve_so_caller(ret0, fp);
    {
        std::lock_guard<std::mutex> lk(g_mx);
        uint32_t id = g_bound_buf[target];
        if (id) {
            auto& r = g_gl_buf[id];
            r.data_caller = c; r.bytes = (size_t)sz; r.epoch = g_epoch;
        }
        g_ep_buf_bytes += (int64_t)sz;
        if (sz >= 65536 && g_ep_gl_evs.size() < 256) g_ep_gl_evs.push_back({"BUF", c, id, (int)sz, 0, target, (size_t)sz});
    }
    t_in_diag = false;
}

// ---------------- Reporting ----------------
static void dump_snapshot(const char* tag, bool dump_top_callers) {
    t_in_diag = true;
    PROCESS_MEMORY_COUNTERS_EX pmc{}; pmc.cb = sizeof pmc;
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof pmc);
    double ws_mb = pmc.WorkingSetSize / 1048576.0;
    double priv_mb = pmc.PrivateUsage / 1048576.0;

    static double s_prev_ws = 0, s_prev_priv = 0;
    double d_ws = ws_mb - s_prev_ws, d_priv = priv_mb - s_prev_priv;
    s_prev_ws = ws_mb; s_prev_priv = priv_mb;

    size_t heap_bytes = 0, heap_cnt = 0;
    EpochHeapDelta eh{};
    int tgen, tdel, fgen, fdel, rgen, rdel, bgen, bdel;
    int64_t tb, rb, bb;
    size_t live_tex_n = 0, live_tex_b = 0, live_fbo_n = 0, live_rb_n = 0, live_rb_b = 0, live_buf_n = 0, live_buf_b = 0;
    std::vector<GlStorageEv> evs;
    std::unordered_map<uint32_t, std::pair<int64_t, int64_t>> caller_since_base; // caller -> (count, bytes)
    std::unordered_map<uint32_t, std::pair<int64_t, int64_t>> caller_this_ep;
    std::unordered_map<uint32_t, int> gl_tex_by_caller, gl_fbo_by_caller, gl_rb_by_caller, gl_buf_by_caller;
    int cur_ep = 0, base_ep = 0;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        cur_ep = g_epoch; base_ep = g_battle_base_epoch;
        heap_bytes = g_live_heap_bytes;
        heap_cnt = g_live_heap.size();
        eh = g_ep_heap; g_ep_heap = {};
        tgen = g_ep_tex_gen; tdel = g_ep_tex_del; g_ep_tex_gen = g_ep_tex_del = 0;
        fgen = g_ep_fbo_gen; fdel = g_ep_fbo_del; g_ep_fbo_gen = g_ep_fbo_del = 0;
        rgen = g_ep_rb_gen;  rdel = g_ep_rb_del;  g_ep_rb_gen  = g_ep_rb_del  = 0;
        bgen = g_ep_buf_gen; bdel = g_ep_buf_del; g_ep_buf_gen = g_ep_buf_del = 0;
        tb = g_ep_tex_bytes; rb = g_ep_rb_bytes; bb = g_ep_buf_bytes;
        g_ep_tex_bytes = g_ep_rb_bytes = g_ep_buf_bytes = 0;
        evs.swap(g_ep_gl_evs);

        live_tex_n = g_gl_tex.size();
        for (auto& kv : g_gl_tex) {
            live_tex_b += kv.second.est_bytes;
            if (kv.second.epoch >= base_ep && base_ep > 0) gl_tex_by_caller[kv.second.img_caller ? kv.second.img_caller : kv.second.gen_caller]++;
        }
        live_fbo_n = g_gl_fbo.size();
        for (auto& kv : g_gl_fbo) if (kv.second.epoch >= base_ep && base_ep > 0) gl_fbo_by_caller[kv.second.caller]++;
        live_rb_n = g_gl_rb.size();
        for (auto& kv : g_gl_rb) {
            live_rb_b += kv.second.est_bytes;
            if (kv.second.epoch >= base_ep && base_ep > 0) gl_rb_by_caller[kv.second.st_caller ? kv.second.st_caller : kv.second.gen_caller]++;
        }
        live_buf_n = g_gl_buf.size();
        for (auto& kv : g_gl_buf) {
            live_buf_b += kv.second.bytes;
            if (kv.second.epoch >= base_ep && base_ep > 0) gl_buf_by_caller[kv.second.data_caller ? kv.second.data_caller : kv.second.gen_caller]++;
        }

        if (dump_top_callers) {
            for (auto& kv : g_live_heap) {
                if (kv.second.epoch >= base_ep && base_ep > 0) {
                    auto& p = caller_since_base[kv.second.caller];
                    p.first++; p.second += (int64_t)kv.second.size;
                }
                if (kv.second.epoch == cur_ep) {
                    auto& p = caller_this_ep[kv.second.caller];
                    p.first++; p.second += (int64_t)kv.second.size;
                }
            }
        }
        g_epoch++;
    }

    slog("[G111C] %s (ep=%d) | WS=%.1fMB (%+.1f) Priv=%.1fMB (%+.1f) | HeapLive=%.2fMB (%zu objs) epNet=%+.2fMB (+%lld/-%lld)",
         tag, cur_ep, ws_mb, d_ws, priv_mb, d_priv,
         heap_bytes / 1048576.0, heap_cnt,
         (eh.alloc_bytes - eh.free_bytes) / 1048576.0, (long long)eh.alloc_cnt, (long long)eh.free_cnt);
    slog("[G111C] GL %s | Tex:+%d/-%d(net=%+d live=%zu est=%.1fMB epUp=%.1fMB) FBO:+%d/-%d(net=%+d live=%zu) RB:+%d/-%d(net=%+d live=%zu est=%.1fMB epUp=%.1fMB) Buf:+%d/-%d(net=%+d live=%zu est=%.1fMB epUp=%.1fMB)",
         tag, tgen, tdel, tgen - tdel, live_tex_n, live_tex_b / 1048576.0, tb / 1048576.0,
         fgen, fdel, fgen - fdel, live_fbo_n,
         rgen, rdel, rgen - rdel, live_rb_n, live_rb_b / 1048576.0, rb / 1048576.0,
         bgen, bdel, bgen - bdel, live_buf_n, live_buf_b / 1048576.0, bb / 1048576.0);

    if (!evs.empty()) {
        // Group GL storage events by (kind, caller, w, h, fmt)
        struct Gk { const char* k; uint32_t c; int w; int h; uint32_t f; };
        std::vector<std::pair<Gk, std::pair<int, size_t>>> grp;
        for (auto& e : evs) {
            bool found = false;
            for (auto& g : grp) {
                if (strcmp(g.first.k, e.kind) == 0 && g.first.c == e.caller && g.first.w == e.w && g.first.h == e.h && g.first.f == e.fmt) {
                    g.second.first++; g.second.second += e.bytes; found = true; break;
                }
            }
            if (!found) grp.push_back({{e.kind, e.caller, e.w, e.h, e.fmt}, {1, e.bytes}});
        }
        std::sort(grp.begin(), grp.end(), [](auto& a, auto& b) { return a.second.second > b.second.second; });
        int lim = (int)std::min<size_t>(grp.size(), 15);
        for (int i = 0; i < lim; ++i) {
            auto& g = grp[i];
            slog("  [G111C_GL_STOR] %s caller=0x%x %dx%d fmt=0x%x count=%d total=%.2fMB",
                 g.first.k, g.first.c, g.first.w, g.first.h, g.first.f, g.second.first, g.second.second / 1048576.0);
        }
    }

    if (dump_top_callers) {
        auto print_top = [](const char* hdr, const std::unordered_map<uint32_t, std::pair<int64_t, int64_t>>& m) {
            std::vector<std::pair<uint32_t, std::pair<int64_t, int64_t>>> v(m.begin(), m.end());
            std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second.second > b.second.second; });
            int lim = (int)std::min<size_t>(v.size(), 20);
            int64_t sum = 0; for (auto& x : v) sum += x.second.second;
            slog("  [%s] total_retained=%.2fMB (%zu unique callers):", hdr, sum / 1048576.0, v.size());
            for (int i = 0; i < lim; ++i) {
                if (v[i].second.second < 1024) break;
                slog("    #%02d caller=0x%07x count=%lld bytes=%.2fMB (%.1fKB)",
                     i + 1, v[i].first, (long long)v[i].second.first, v[i].second.second / 1048576.0, v[i].second.second / 1024.0);
            }
        };
        print_top("G111C_HEAP_THIS_EP", caller_this_ep);
        print_top("G111C_HEAP_CUMUL_BATTLE", caller_since_base);
        if (!gl_tex_by_caller.empty() || !gl_fbo_by_caller.empty() || !gl_rb_by_caller.empty() || !gl_buf_by_caller.empty()) {
            slog("  [G111C_GL_RETAINED_SINCE_BATTLE_ENTER] tex_callers=%zu fbo_callers=%zu rb_callers=%zu buf_callers=%zu",
                 gl_tex_by_caller.size(), gl_fbo_by_caller.size(), gl_rb_by_caller.size(), gl_buf_by_caller.size());
            for (auto& kv : gl_tex_by_caller) slog("    GL_TEX_LIVE caller=0x%07x count=%d", kv.first, kv.second);
            for (auto& kv : gl_fbo_by_caller) slog("    GL_FBO_LIVE caller=0x%07x count=%d", kv.first, kv.second);
            for (auto& kv : gl_rb_by_caller)  slog("    GL_RB_LIVE  caller=0x%07x count=%d", kv.first, kv.second);
            for (auto& kv : gl_buf_by_caller) slog("    GL_BUF_LIVE caller=0x%07x count=%d", kv.first, kv.second);
        }
    }
    t_in_diag = false;
}

void g111c_on_frame(bool env_alive, bool tac_now) {
    static bool s_prev_battle = false;
    static bool s_prev_tac = false;
    static int s_toggle_idx = 0;
    static int s_snap_countdown = 0;
    static char s_pending_tag[64] = {};
    static bool s_post_exit_pending = false;
    static ULONGLONG s_exit_ms = 0;
    static bool s_prev_opt = false;

    const bool opt_now = g99b_options_open();
    if (opt_now != s_prev_opt) {
        s_prev_opt = opt_now;
        dump_snapshot(opt_now ? "OPTIONS_OPEN" : "OPTIONS_CLOSE", false);
    }

    if (env_alive && !s_prev_battle) {
        s_prev_battle = true;
        s_prev_tac = tac_now;
        s_toggle_idx = 0;
        s_post_exit_pending = false;
        dump_snapshot("BATTLE_ENTER", false);
        { std::lock_guard<std::mutex> lk(g_mx); g_battle_base_epoch = g_epoch; }
    } else if (!env_alive && s_prev_battle) {
        s_prev_battle = false;
        s_prev_tac = false;
        s_snap_countdown = 0;
        dump_snapshot("BATTLE_EXIT", true);
        s_post_exit_pending = true;
        s_exit_ms = GetTickCount64();
    }

    if (s_post_exit_pending && !env_alive && (GetTickCount64() - s_exit_ms) >= 4000) {
        s_post_exit_pending = false;
        dump_snapshot("POST_BATTLE_EXIT_4S", true);
    }

    if (env_alive && tac_now != s_prev_tac) {
        s_prev_tac = tac_now;
        if (tac_now) s_toggle_idx++;
        snprintf(s_pending_tag, sizeof s_pending_tag, "TAC_%s_%d", tac_now ? "ON" : "OFF", s_toggle_idx);
        s_snap_countdown = 3; // wait 3 frames so render/deferred allocations settle
    }

    if (s_snap_countdown > 0) {
        if (--s_snap_countdown == 0) {
            // Dump full caller breakdown on every OFF and on toggle 1 ON
            bool full = (strstr(s_pending_tag, "OFF") != nullptr) || (s_toggle_idx == 1);
            dump_snapshot(s_pending_tag, full);
        }
    }
}

void g111c_manual_snapshot(const char* tag) {
    dump_snapshot(tag, true);
}
