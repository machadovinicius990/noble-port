// G11.1: Tactical Mode PC camera (WASD pan + mouse wheel zoom) and essential shortcuts
// (Space = active pause, Z = game speed cycle, Comma/Period = previous/next squad).
// Built only into build/g111.exe under -DG111. Only active when tac=1 (env+0xa98 != 0),
// PC mode is ON, Director Mode is OFF, and no Options / PC CONTROLS / Confirm modal is open.
#include <windows.h>
#ifdef G111D
#include <bcrypt.h>
#include <cstdio>
#include <cstring>
#endif
#include <atomic>
#include <cmath>
#include <cstdint>
#include <deque>
#include <mutex>

#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);

extern bool g99f_active();
extern bool g99b_options_open();
extern bool g96d_panel_open();
extern bool g104c_confirm_open();
extern bool platform_in_battle();

static uint8_t* G111_GB = nullptr;
static bool rd111(const void* p, void* out, size_t n) {
    SIZE_T got = 0;
    return p && ReadProcessMemory(GetCurrentProcess(), p, out, n, &got) && got == n;
}

#ifdef G111D
static std::atomic<size_t> g111d_max_vbo{0};
static std::atomic<size_t> g111d_max_ibo{0};
void g111d_on_vbo_upload(uint32_t target, size_t sz) {
    if (target == 0x8892) {
        size_t cur = g111d_max_vbo.load(std::memory_order_relaxed);
        while (sz > cur && !g111d_max_vbo.compare_exchange_weak(cur, sz, std::memory_order_relaxed)) {}
    } else if (target == 0x8893) {
        size_t cur = g111d_max_ibo.load(std::memory_order_relaxed);
        while (sz > cur && !g111d_max_ibo.compare_exchange_weak(cur, sz, std::memory_order_relaxed)) {}
    }
}

static bool sha256_file_hex(const char* path, char out_hex[65]) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    bool ok = false;
    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0) {
        if (BCryptCreateHash(hAlg, &hHash, nullptr, 0, nullptr, 0, 0) == 0) {
            uint8_t buf[65536];
            size_t n = 0;
            bool rd_ok = true;
            while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
                if (BCryptHashData(hHash, buf, (ULONG)n, 0) != 0) { rd_ok = false; break; }
            }
            uint8_t digest[32] = {};
            if (rd_ok && BCryptFinishHash(hHash, digest, 32, 0) == 0) {
                static const char* hex = "0123456789abcdef";
                for (int i = 0; i < 32; ++i) {
                    out_hex[i * 2] = hex[digest[i] >> 4];
                    out_hex[i * 2 + 1] = hex[digest[i] & 0xf];
                }
                out_hex[64] = '\0';
                ok = true;
            }
            BCryptDestroyHash(hHash);
        }
        BCryptCloseAlgorithmProvider(hAlg, 0);
    }
    fclose(f);
    return ok;
}

typedef void (SYSV* PFN_clear_gp)(void*, bool);
static PFN_clear_gp o_clear_gp = nullptr;
static LARGE_INTEGER g111d_qpf{};
static double g111d_last_clear_ms = 0.0;
static double g111d_max_clear_ms = 0.0;
static int g111d_clear_calls = 0;

static void SYSV h_clear_ground_props(void* self, bool destroy) {
    if (!o_clear_gp) return;
    LARGE_INTEGER t0{}, t1{};
    QueryPerformanceCounter(&t0);
    // Option (a): force destroy=true so clearGroundProps destroys GroundProp Models AND clears propData->objects list
    o_clear_gp(self, true);
    QueryPerformanceCounter(&t1);
    double ms = g111d_qpf.QuadPart ? (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)g111d_qpf.QuadPart : 0.0;
    g111d_last_clear_ms = ms;
    if (ms > g111d_max_clear_ms) g111d_max_clear_ms = ms;
    g111d_clear_calls++;
    (void)destroy;
}

void g111d_apply_groundprops_patch(uint8_t* base, const char* so_path) {
    QueryPerformanceFrequency(&g111d_qpf);
    static const char* kExpectSha = "51ab41be2d13d4381cc3684c755147c31165f8e998400b300dfea8e04c1bd43b";
    char got_sha[65] = {};
    if (!so_path || !sha256_file_hex(so_path, got_sha)) {
        slog("G11.1d Option(a) REFUSED: could not hash %s", so_path ? so_path : "(null)");
        return;
    }
    if (strcmp(got_sha, kExpectSha) != 0) {
        slog("G11.1d Option(a) REFUSED: library SHA-256 mismatch (got %.16s..., expected 51ab41be...)", got_sha);
        return;
    }
    // Hook all 4 vtable slots pointing to Game3DEnvironment::clearGroundProps(bool) (image+0x10bcb90).
    // The 1-byte CullMode patch at 0x10bcc35 is REMOVED (redundant when destroy=true takes 0x10bcc00..0x10bccae).
    static const uint64_t kSlots[4] = { 0x15c1528, 0x16483b0, 0x1692c58, 0x16c1498 };
    void* expect = (void*)(base + 0x10bcb90);
    int hooked = 0;
    for (uint64_t off : kSlots) {
        void** slot = (void**)(base + off);
        if (*slot != expect) {
            slog("G11.1d Option(a): slot image+0x%llx holds %p, expected %p (skipped)", (unsigned long long)off, *slot, expect);
            continue;
        }
        DWORD old_prot = 0;
        if (VirtualProtect(slot, 8, PAGE_READWRITE, &old_prot)) {
            *slot = (void*)&h_clear_ground_props;
            DWORD dummy = 0;
            VirtualProtect(slot, 8, old_prot, &dummy);
            hooked++;
        }
    }
    if (hooked > 0) {
        o_clear_gp = (PFN_clear_gp)expect;
        slog("G11.1d Option(a) APPLIED: sha256=%.16s... hooked %d/4 clearGroundProps vtable slots -> clearGroundProps(true) (1-byte 0x10bcc35 patch REMOVED as redundant)", got_sha, hooked);
    } else {
        slog("G11.1d Option(a) REFUSED: 0/4 vtable slots matched image+0x10bcb90");
    }
}

#ifdef G132A
static bool sha256_mem_hex(const uint8_t* data, size_t len, char out_hex[65]) {
    if (!data || !len) return false;
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    bool ok = false;
    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0) {
        if (BCryptCreateHash(hAlg, &hHash, nullptr, 0, nullptr, 0, 0) == 0) {
            bool rd_ok = true;
            size_t off = 0;
            while (off < len) {
                ULONG step = (ULONG)(len - off > (1u << 26) ? (1u << 26) : (len - off));
                if (BCryptHashData(hHash, (PUCHAR)(data + off), step, 0) != 0) { rd_ok = false; break; }
                off += step;
            }
            uint8_t digest[32] = {};
            if (rd_ok && BCryptFinishHash(hHash, digest, 32, 0) == 0) {
                static const char* hex = "0123456789abcdef";
                for (int i = 0; i < 32; ++i) {
                    out_hex[i * 2] = hex[digest[i] >> 4];
                    out_hex[i * 2 + 1] = hex[digest[i] & 0xf];
                }
                out_hex[64] = '\0';
                ok = true;
            }
            BCryptDestroyHash(hHash);
        }
        BCryptCloseAlgorithmProvider(hAlg, 0);
    }
    return ok;
}

void g111d_apply_groundprops_patch_mem(uint8_t* base, const uint8_t* so_data, size_t so_len) {
    QueryPerformanceFrequency(&g111d_qpf);
    static const char* kExpectSha = "51ab41be2d13d4381cc3684c755147c31165f8e998400b300dfea8e04c1bd43b";
    char got_sha[65] = {};
    if (!sha256_mem_hex(so_data, so_len, got_sha)) {
        slog("G11.1d Option(a) REFUSED: could not hash in-memory library (%zu bytes)", so_len);
        return;
    }
    if (strcmp(got_sha, kExpectSha) != 0) {
        slog("G11.1d Option(a) REFUSED: library SHA-256 mismatch (got %.16s..., expected 51ab41be...)", got_sha);
        return;
    }
    static const uint64_t kSlots[4] = { 0x15c1528, 0x16483b0, 0x1692c58, 0x16c1498 };
    void* expect = (void*)(base + 0x10bcb90);
    int hooked = 0;
    for (uint64_t off : kSlots) {
        void** slot = (void**)(base + off);
        if (*slot != expect) {
            slog("G11.1d Option(a): slot image+0x%llx holds %p, expected %p (skipped)", (unsigned long long)off, *slot, expect);
            continue;
        }
        DWORD old_prot = 0;
        if (VirtualProtect(slot, 8, PAGE_READWRITE, &old_prot)) {
            *slot = (void*)&h_clear_ground_props;
            DWORD dummy = 0;
            VirtualProtect(slot, 8, old_prot, &dummy);
            hooked++;
        }
    }
    if (hooked > 0) {
        o_clear_gp = (PFN_clear_gp)expect;
        slog("G11.1d Option(a) APPLIED: sha256=%.16s... hooked %d/4 clearGroundProps vtable slots -> clearGroundProps(true) (1-byte 0x10bcc35 patch REMOVED as redundant)", got_sha, hooked);
    } else {
        slog("G11.1d Option(a) REFUSED: 0/4 vtable slots matched image+0x10bcb90");
    }
}
#endif

static double g111d_edge_worst_ft = 0.0;
static double g111d_global_worst_off_ft = 0.0;

static void g111d_log_groundprops_state(void* env, const char* tag, int toggle_idx) {
    if (!env) return;
    // Passively walk env+0x788 (std::list<GroundPropData>, matching clearGroundProps 0x10bcb9b)
    uintptr_t list_head = (uintptr_t)env + 0x788;
    uintptr_t node = 0;
    int groups = 0, total_models = 0, vis_models = 0, cull_models = 0, other_models = 0;
    if (rd111((void*)(list_head + 8), &node, 8)) {
        for (int g = 0; g < 128 && node && node != list_head; ++g) {
            groups++;
            uintptr_t obj_head = node + 0x48;
            uintptr_t onode = 0;
            if (rd111((void*)(node + 0x50), &onode, 8)) {
                for (int k = 0; k < 4096 && onode && onode != obj_head; ++k) {
                    void* mdl = nullptr;
                    if (rd111((void*)(onode + 0x28), &mdl, 8) && mdl) {
                        total_models++;
                        uint8_t cm = 0xff;
                        if (rd111((uint8_t*)mdl + 0x1cf, &cm, 1)) {
                            if (cm == 1) vis_models++;
                            else if (cm == 2) cull_models++;
                            else other_models++;
                        }
                    }
                    uintptr_t next_o = 0;
                    if (!rd111((void*)(onode + 8), &next_o, 8) || next_o == onode) break;
                    onode = next_o;
                }
            }
            uintptr_t next_n = 0;
            if (!rd111((void*)(node + 8), &next_n, 8) || next_n == node) break;
            node = next_n;
        }
    }
    const double vbo_mb = g111d_max_vbo.exchange(0, std::memory_order_relaxed) / 1048576.0;
    const double ibo_mb = g111d_max_ibo.exchange(0, std::memory_order_relaxed) / 1048576.0;
    slog("G11.1d [%s #%d] gp_groups=%d gp_models=%d (vis=%d cull=%d other=%d) max_vbo=%.2fMB max_ibo=%.2fMB clear_ms=%.2f (max=%.2f) worst_ft=%.2fms (max_off_ft=%.2fms)",
         tag, toggle_idx, groups, total_models, vis_models, cull_models, other_models, vbo_mb, ibo_mb,
         g111d_last_clear_ms, g111d_max_clear_ms, g111d_edge_worst_ft, g111d_global_worst_off_ft);
    g111d_edge_worst_ft = 0.0;
}
#endif

typedef void (SYSV* PFN_ctl_ev)(void*, void*);
typedef void (SYSV* PFN_void0)();
typedef void (SYSV* PFN_syncview)(void*);

static PFN_ctl_ev f_cmd_pause = nullptr;
static PFN_ctl_ev f_game_speed = nullptr;
static PFN_void0 f_prev_squad = nullptr;
static PFN_void0 f_next_squad = nullptr;
static PFN_syncview f_cam_rotmat = nullptr;
static PFN_syncview f_cam_xfmat = nullptr;
static uint8_t* p_paused = nullptr;

// Thread-safe input state (Win32 thread -> game thread)
static std::atomic<bool> g111_wasd[4] = {false, false, false, false}; // 0=W, 1=S, 2=A, 3=D
static std::atomic<int> g111_wheel_delta{0};
static std::atomic<int> g111_rot_dx{0};
static std::atomic<int> g111_rot_dy{0};
static std::atomic<bool> g111_tac_hud_hide{false};
static std::mutex g111_q_mx;
static std::deque<int> g111_q; // 1=pause(Space), 2=speed(Z), 3=prev(,), 4=next(.), 5=toggle HUD(director_hud/H)

void g111_toggle_hud() {
    const bool nv = !g111_tac_hud_hide.load(std::memory_order_acquire);
    g111_tac_hud_hide.store(nv, std::memory_order_release);
    slog("G11.1 battle HUD: %s", nv ? "HIDDEN" : "VISIBLE");
}

bool g111_hud_hidden() {
    if (!g111_tac_hud_hide.load(std::memory_order_acquire)) return false;
    if (!platform_in_battle()) {
        g111_tac_hud_hide.store(false, std::memory_order_release);
        return false;
    }
    if (g99f_active() || g99b_options_open() || g96d_panel_open() || g104c_confirm_open()) return false;
    return true;
}

void g111_set_wasd(int idx, bool down) {
    if (idx >= 0 && idx < 4) g111_wasd[idx].store(down, std::memory_order_release);
}
void g111_on_wheel(int delta) {
    g111_wheel_delta.fetch_add(delta, std::memory_order_acq_rel);
}
void g111_add_rot_delta(int dx, int dy) {
    g111_rot_dx.fetch_add(dx, std::memory_order_acq_rel);
    g111_rot_dy.fetch_add(dy, std::memory_order_acq_rel);
}
void g111_queue_action(int act) {
    std::lock_guard<std::mutex> lk(g111_q_mx);
    if (g111_q.size() < 16) g111_q.push_back(act);
}
void g111_clear_held() {
    for (int i = 0; i < 4; ++i) g111_wasd[i].store(false, std::memory_order_release);
    g111_wheel_delta.store(0, std::memory_order_release);
    g111_rot_dx.store(0, std::memory_order_release);
    g111_rot_dy.store(0, std::memory_order_release);
}

void g111_install(uint8_t* base, uint64_t (*find)(const char*)) {
    G111_GB = base;
    struct Need { const char* sym; uint64_t off; void** out; } need[] = {
        {"_ZN8Controls14onCommandPauseEP5Event", 0xeff770, (void**)&f_cmd_pause},
        {"_ZN8Controls11onGameSpeedEP5Event", 0xefdd80, (void**)&f_game_speed},
        {"_ZN17SquadCommandLabel19selectPreviousSquadEv", 0xf8b520, (void**)&f_prev_squad},
        {"_ZN17SquadCommandLabel15selectNextSquadEv", 0xf8b920, (void**)&f_next_squad},
        {"_ZN6Camera20updateRotationMatrixEv", 0xaf4480, (void**)&f_cam_rotmat},
        {"_ZN6Camera21updateTransformMatrixEv", 0xaf47d0, (void**)&f_cam_xfmat},
        {"_ZN11GameObjects6pausedE", 0, (void**)&p_paused}
    };
    int ok = 0;
    for (auto& n : need) {
        uint64_t a = find(n.sym);
        if (a && (n.off == 0 || a - (uint64_t)base == n.off)) {
            *n.out = (void*)a;
            ++ok;
        } else {
            slog("G11.1: symbol %s mismatch/missing (%p)", n.sym, (void*)a);
        }
    }
    slog("G11.1 tactical PC camera ready: %d/7 symbols (WASD pan, MMB yaw orbit, wheel zoom, Space pause, Z speed, ,/. squad cycle)", ok);
}

void g111_tick(void* env, void* ctl, bool tac) {
    static bool s_in_tac = false;
    static float s_base_cam_y = 2335.f;
    static float s_base_pitch = 35.f;
    static float s_base_yaw = 0.f;
    static float s_yaw_off = 0.f;
    static float s_pitch_off = 0.f;
    static float s_vx = 0.f, s_vz = 0.f;
    static ULONGLONG s_last_ms = 0;
    static ULONGLONG s_last_pan_log = 0;

    // Safe altitude offset range for env+0xaa8 (panY), added directly to cam.y in Environment::syncView (0xf52eb7)
    static constexpr float kMinPanY = -1500.f;
    static constexpr float kMaxPanY =  1200.f;

    const bool blocked = !tac || !env || g99f_active() || g99b_options_open() || g96d_panel_open() || g104c_confirm_open();
#ifdef G111D
    {
        static bool s_d_prev_tac = false;
        static int s_d_tog = 0;
        static int s_d_cd = 0;
        static bool s_d_was_on = false;
        static LARGE_INTEGER s_prev_qpc{};
        LARGE_INTEGER cur_qpc{};
        QueryPerformanceCounter(&cur_qpc);
        double fms = (s_prev_qpc.QuadPart && g111d_qpf.QuadPart) ? (double)(cur_qpc.QuadPart - s_prev_qpc.QuadPart) * 1000.0 / (double)g111d_qpf.QuadPart : 0.0;
        s_prev_qpc = cur_qpc;
        if (env && tac != s_d_prev_tac) {
            s_d_prev_tac = tac;
            if (tac) s_d_tog++;
            s_d_was_on = tac;
            s_d_cd = 6; // capture worst frame across first 6 frames of recreation
            g111d_edge_worst_ft = fms;
        }
        if (env && s_d_cd > 0) {
            if (fms > g111d_edge_worst_ft) g111d_edge_worst_ft = fms;
            if (!s_d_was_on && fms > g111d_global_worst_off_ft) g111d_global_worst_off_ft = fms;
            if (--s_d_cd == 0) {
                g111d_log_groundprops_state(env, s_d_was_on ? "TAC_ON" : "TAC_OFF", s_d_tog);
            }
        }
        if (!env) { s_d_prev_tac = false; s_d_tog = 0; s_d_cd = 0; s_prev_qpc.QuadPart = 0; }
    }
#endif
    if (blocked) {
        if (!env) g111_tac_hud_hide.store(false, std::memory_order_release);
        if (s_in_tac) {
            s_in_tac = false;
            s_vx = s_vz = 0.f;
            s_yaw_off = 0.f;
            s_pitch_off = 0.f;
            g111_clear_held();
            std::lock_guard<std::mutex> lk(g111_q_mx);
            g111_q.clear();
        }
        return;
    }

    const ULONGLONG now = GetTickCount64();
    float px = 0.f, py = 0.f, pz = 0.f;
    rd111((uint8_t*)env + 0xaa4, &px, 4);
    rd111((uint8_t*)env + 0xaa8, &py, 4);
    rd111((uint8_t*)env + 0xaac, &pz, 4);
    const int paused_now = p_paused ? (int)(*p_paused != 0) : -1;

    if (!s_in_tac) {
        s_in_tac = true;
        s_vx = s_vz = 0.f;
        s_yaw_off = 0.f;
        s_pitch_off = 0.f;
        s_last_ms = now;
        s_last_pan_log = 0;
        void* cam = nullptr; float cy = 2335.f, cp = 35.f, cyaw = 0.f;
        if (rd111((uint8_t*)env + 0x5b8, &cam, 8) && cam) {
            if (rd111((uint8_t*)cam + 0x634, &cy, 4) && std::isfinite(cy) && cy > 400.f && cy < 8000.f) s_base_cam_y = cy - py;
            else s_base_cam_y = 2335.f;
            if (rd111((uint8_t*)cam + 0x63c, &cp, 4) && std::isfinite(cp) && cp >= 10.f && cp <= 80.f) s_base_pitch = cp;
            else s_base_pitch = 35.f;
            if (rd111((uint8_t*)cam + 0x640, &cyaw, 4) && std::isfinite(cyaw)) s_base_yaw = cyaw;
        } else {
            s_base_cam_y = 2335.f;
            s_base_pitch = 35.f;
        }
        slog("G11.1 tactical entered: pan=(%.1f,%.1f,%.1f) base_cam_y=%.1f base_rot=(%.1f,%.1f) paused=%d",
             px, py, pz, s_base_cam_y, s_base_pitch, s_base_yaw, paused_now);
    }

    float dt = (float)(now - s_last_ms) * 0.001f;
    s_last_ms = now;
    if (dt < 0.001f) dt = 0.001f;
    if (dt > 0.05f) dt = 0.05f;

    // 0. Middle mouse button drag rotation (horizontal yaw + vertical pitch orbit around ground focus)
    const int rdx = g111_rot_dx.exchange(0, std::memory_order_acq_rel);
    const int rdy = g111_rot_dy.exchange(0, std::memory_order_acq_rel);
    bool rot_changed = false;
    if (rdx != 0) {
        s_yaw_off += (float)rdx * 0.25f;
        while (s_yaw_off >= 360.f) s_yaw_off -= 360.f;
        while (s_yaw_off < 0.f) s_yaw_off += 360.f;
        rot_changed = true;
    }
    if (rdy != 0) {
        static constexpr float kMinPitch = 12.f;
        static constexpr float kMaxPitch = 80.f;
        float np = s_base_pitch + s_pitch_off + (float)rdy * 0.20f;
        if (np < kMinPitch) np = kMinPitch;
        if (np > kMaxPitch) np = kMaxPitch;
        s_pitch_off = np - s_base_pitch;
        rot_changed = true;
    }

    // 1. WASD pan (faster RTS speed, camera-yaw-relative, smooth accel/decel, proportional to altitude, FPS-independent)
    float ix = (g111_wasd[3].load(std::memory_order_acquire) ? 1.f : 0.f) -
               (g111_wasd[2].load(std::memory_order_acquire) ? 1.f : 0.f);
    float iz = (g111_wasd[1].load(std::memory_order_acquire) ? 1.f : 0.f) -
               (g111_wasd[0].load(std::memory_order_acquire) ? 1.f : 0.f);
    const float ilen = sqrtf(ix * ix + iz * iz);
    if (ilen > 0.001f) { ix /= ilen; iz /= ilen; }
    // Rotate WASD vector by current yaw offset so W always moves forward into the view
    const float yrad = s_yaw_off * 0.0174532925f;
    const float cs = cosf(yrad), sn = sinf(yrad);
    const float wx = ix * cs - iz * sn;
    const float wz = ix * sn + iz * cs;

    float eff_alt = s_base_cam_y + py;
    if (!std::isfinite(eff_alt) || eff_alt < 400.f) eff_alt = 400.f;
    if (eff_alt > 4500.f) eff_alt = 4500.f;
    float spd = eff_alt * 1.25f;
    if (spd < 700.f) spd = 700.f;
    if (spd > 4800.f) spd = 4800.f;
    const float tvx = wx * spd, tvz = wz * spd;
    const float alpha = 1.f - expf(-14.f * dt);
    s_vx += (tvx - s_vx) * alpha;
    s_vz += (tvz - s_vz) * alpha;
    if (fabsf(s_vx) < 0.5f && ix == 0.f && iz == 0.f) s_vx = 0.f;
    if (fabsf(s_vz) < 0.5f && ix == 0.f && iz == 0.f) s_vz = 0.f;

    bool cam_dirty = false;
    if (s_vx != 0.f || s_vz != 0.f) {
        const float npx = px + s_vx * dt;
        const float npz = pz + s_vz * dt;
        if (std::isfinite(npx) && std::isfinite(npz)) {
            *(float*)((uint8_t*)env + 0xaa4) = npx;
            *(float*)((uint8_t*)env + 0xaac) = npz;
            cam_dirty = true;
        }
    }

    // 2. Mouse wheel zoom via env+0xaa8 (panY altitude offset, preserving safe bounds; env+0x9fc untouched)
    const int wdelta = g111_wheel_delta.exchange(0, std::memory_order_acq_rel);
    if (wdelta != 0 && std::isfinite(py)) {
        const float notches = (float)wdelta / 120.f;
        // Wheel up (+notches) zooms IN (lower altitude -> smaller panY); wheel down zooms OUT (+panY)
        float npy = py - notches * 220.f;
        if (npy < kMinPanY) npy = kMinPanY;
        if (npy > kMaxPanY) npy = kMaxPanY;
        if (std::isfinite(npy) && fabsf(npy - py) > 0.05f) {
            const float old_py = py;
            *(float*)((uint8_t*)env + 0xaa8) = npy;
            py = npy;
            cam_dirty = true;
            slog("G11.1 zoom: delta=%d panY=%.1f -> %.1f [%.1f..%.1f] eff_alt=%.1f paused=%d",
                 wdelta, old_py, npy, kMinPanY, kMaxPanY, s_base_cam_y + npy, paused_now);
        }
    }

    // Apply & clamp via native Environment::syncView (vtable +0xa28) — updates Camera even while paused
    const bool has_rot = (fabsf(s_yaw_off) > 0.01f || fabsf(s_pitch_off) > 0.01f);
    if (cam_dirty || rot_changed || has_rot) {
        void** vt = nullptr;
        if (rd111(env, &vt, 8) && vt) {
            PFN_syncview sv = nullptr;
            if (rd111((uint8_t*)vt + 0xa28, &sv, 8) && sv) sv(env);
        }
        // Apply MMB spherical orbit (yaw + pitch) on top of the freshly synced tactical camera.
        // NOTE: Environment::syncView resets cam.xyz from env+0xaa4..0xaac but does NOT reset cam+0x63c/0x640
        // when paused; therefore we MUST compute from constant base yaw (0.0 deg) and s_base_pitch instead of
        // reading back our own modified cam+0x63c/0x640.
        if (has_rot) {
            void* cam = nullptr;
            if (rd111((uint8_t*)env + 0x5b8, &cam, 8) && cam) {
                float cx = 0.f, cy = 0.f, cz = 0.f;
                if (rd111((uint8_t*)cam + 0x630, &cx, 4) && rd111((uint8_t*)cam + 0x634, &cy, 4) &&
                    rd111((uint8_t*)cam + 0x638, &cz, 4)) {
                    const float base_p = fminf(fmaxf(s_base_pitch, 12.f), 80.f);
                    const float base_p_rad = base_p * 0.0174532925f;
                    const float dist_h0 = fminf(fmaxf(cy * 1.15f, 500.f), 2200.f);
                    const float fx = cx;
                    const float fz = cz - dist_h0;
                    const float fy = cy - dist_h0 * tanf(base_p_rad);
                    const float orbit_r = dist_h0 / cosf(base_p_rad);

                    float ny = s_yaw_off;
                    while (ny >= 360.f) ny -= 360.f;
                    while (ny < 0.f) ny += 360.f;
                    const float np = fminf(fmaxf(base_p + s_pitch_off, 12.f), 80.f);
                    const float ny_rad = ny * 0.0174532925f;
                    const float np_rad = np * 0.0174532925f;
                    const float horiz = orbit_r * cosf(np_rad);
                    const float ncx = fx - sinf(ny_rad) * horiz;
                    const float ncy = fmaxf(fy + sinf(np_rad) * orbit_r, fy + 120.f);
                    const float ncz = fz + cosf(ny_rad) * horiz;
                    if (std::isfinite(ncx) && std::isfinite(ncy) && std::isfinite(ncz) &&
                        std::isfinite(np) && std::isfinite(ny)) {
                        *(float*)((uint8_t*)cam + 0x630) = ncx;
                        *(float*)((uint8_t*)cam + 0x634) = ncy;
                        *(float*)((uint8_t*)cam + 0x638) = ncz;
                        *(float*)((uint8_t*)cam + 0x63c) = np;
                        *(float*)((uint8_t*)cam + 0x640) = ny;
                        *((uint8_t*)cam + 0x793) = 1; // force rotation matrix recompute
                        if (f_cam_rotmat) f_cam_rotmat(cam);
                        if (f_cam_xfmat) f_cam_xfmat(cam);
                    }
                }
            }
        }
        if ((cam_dirty || rot_changed) && (now - s_last_pan_log >= 400 || s_last_pan_log == 0)) {
            s_last_pan_log = now;
            float ax = 0.f, ay = 0.f, az = 0.f;
            rd111((uint8_t*)env + 0xaa4, &ax, 4);
            rd111((uint8_t*)env + 0xaa8, &ay, 4);
            rd111((uint8_t*)env + 0xaac, &az, 4);
            void* cam = nullptr; float cx = 0.f, cy = 0.f, cz = 0.f, crp = 0.f, cry = 0.f;
            if (rd111((uint8_t*)env + 0x5b8, &cam, 8) && cam) {
                rd111((uint8_t*)cam + 0x630, &cx, 4);
                rd111((uint8_t*)cam + 0x634, &cy, 4);
                rd111((uint8_t*)cam + 0x638, &cz, 4);
                rd111((uint8_t*)cam + 0x63c, &crp, 4);
                rd111((uint8_t*)cam + 0x640, &cry, 4);
            }
            slog("G11.1 cam update: pan=(%.1f,%.1f,%.1f) cam=(%.1f,%.1f,%.1f) rot=(%.1f,%.1f) paused=%d",
                 ax, ay, az, cx, cy, cz, crp, cry, paused_now);
        }
    }

    // 3, 4, 5. Discrete shortcuts (Space pause, Z speed, ,/. squad cycle)
    std::deque<int> acts;
    {
        std::lock_guard<std::mutex> lk(g111_q_mx);
        if (!g111_q.empty()) acts.swap(g111_q);
    }
    for (int a : acts) {
        if (a == 1 && ctl && f_cmd_pause) {
            int before = p_paused ? (int)(*p_paused != 0) : -1;
            f_cmd_pause(ctl, nullptr);
            int after = p_paused ? (int)(*p_paused != 0) : -1;
            slog("G11.1 Space pause: paused %d -> %d", before, after);
        } else if (a == 2 && ctl && f_game_speed) {
            float before = 0.f, after = 0.f;
            rd111((uint8_t*)ctl + 0x9bc, &before, 4);
            f_game_speed(ctl, nullptr);
            rd111((uint8_t*)ctl + 0x9bc, &after, 4);
            slog("G11.1 Z game speed: %.2fx -> %.2fx", before, after);
        } else if (a == 3 && f_prev_squad) {
            f_prev_squad();
            slog("G11.1 , squad cycle: PREV");
        } else if (a == 4 && f_next_squad) {
            f_next_squad();
            slog("G11.1 . squad cycle: NEXT");
        } else if (a == 5) {
            const bool nv = !g111_tac_hud_hide.load(std::memory_order_acquire);
            g111_tac_hud_hide.store(nv, std::memory_order_release);
            slog("G11.1 tactical HUD: %s", nv ? "HIDDEN" : "VISIBLE");
        }
    }
}
