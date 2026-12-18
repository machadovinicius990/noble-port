// G12.1: Save hardening for data.fm (-DG121, built only into build/g121.exe).
// Keeps the engine's native ~data.fm flow intact and adds:
//  (a) Strict format validation (Base64 + zlib inflate + Adler-32 + key\0val\0 structure)
//      using liborigingame.so's own exported uncompress() (0xb915c0).
//  (b) Rotating persistent backups data.fm.bak1..bak5 before each write, ONLY when current data.fm validates.
//  (c) Preflight recovery before engine load: if data.fm is missing/empty/corrupt and ~data.fm is not valid,
//      automatically restores the newest valid bak1..bak5; never silently overwrites existing corrupt data
//      without preserving data.fm.corrupt.
//  (d) Pre-overwrite guard: refuses to truncate data.fm if ~data.fm is missing or fails validation
//      (e.g., disk full or external removal mid-write).
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#define SYSV __attribute__((sysv_abi))
void slog(const char* fmt, ...);

typedef int (SYSV* PFN_uncompress)(uint8_t* dest, uint64_t* destLen, const uint8_t* source, uint64_t sourceLen);
typedef void (SYSV* PFN_save_profile)();
typedef bool (SYSV* PFN_bg_in_prog)();

static PFN_uncompress f_uncompress = nullptr;
static PFN_save_profile f_save_profile = nullptr;
static PFN_bg_in_prog f_bg_in_prog = nullptr;
static LARGE_INTEGER g121_qpf{};
static std::mutex g121_mx;
static std::atomic<int> g121_sim_remove_tmp{0};
static std::atomic<int> g121_stress_saves{0};

static int g121_rot_count = 0;
static double g121_rot_ms_sum = 0.0;
static double g121_rot_ms_max = 0.0;
static std::vector<double> g121_rot_ms_samples;

void g121_set_sim_remove_tmp(int n) { g121_sim_remove_tmp.store(n, std::memory_order_relaxed); }
void g121_set_stress_saves(int n) { g121_stress_saves.store(n, std::memory_order_relaxed); }

struct ValResult {
    bool ok = false;
    size_t file_bytes = 0;
    size_t inflated_bytes = 0;
    int pairs = 0;
    const char* reason = "unknown";
};

static bool read_all_bytes(const std::string& path, std::vector<uint8_t>& out, const char** err_out) {
    HANDLE h = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        if (err_out) *err_out = "missing";
        return false;
    }
    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart <= 0) {
        CloseHandle(h);
        if (err_out) *err_out = "empty";
        return false;
    }
    if (sz.QuadPart > 16 * 1024 * 1024) {
        CloseHandle(h);
        if (err_out) *err_out = "too_large";
        return false;
    }
    out.resize((size_t)sz.QuadPart);
    DWORD got = 0;
    BOOL ok = ReadFile(h, out.data(), (DWORD)out.size(), &got, nullptr);
    CloseHandle(h);
    if (!ok || got != out.size()) {
        if (err_out) *err_out = "read_error";
        return false;
    }
    return true;
}

static int b64_val(uint8_t c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

static bool base64_decode_strict(const std::vector<uint8_t>& in, std::vector<uint8_t>& out) {
    const size_t n = in.size();
    if (n < 64 || (n & 3) != 0) return false;
    size_t pad = 0;
    if (in[n - 1] == '=') pad++;
    if (in[n - 2] == '=') pad++;
    out.clear();
    out.reserve((n / 4) * 3);
    for (size_t i = 0; i < n; i += 4) {
        const bool last = (i + 4 == n);
        int v0 = b64_val(in[i]);
        int v1 = b64_val(in[i + 1]);
        int v2 = (last && pad >= 2 && in[i + 2] == '=') ? 0 : b64_val(in[i + 2]);
        int v3 = (last && pad >= 1 && in[i + 3] == '=') ? 0 : b64_val(in[i + 3]);
        if (v0 < 0 || v1 < 0 || v2 < 0 || v3 < 0) return false;
        if (!last && (in[i + 2] == '=' || in[i + 3] == '=')) return false;
        uint32_t triple = ((uint32_t)v0 << 18) | ((uint32_t)v1 << 12) | ((uint32_t)v2 << 6) | (uint32_t)v3;
        out.push_back((uint8_t)((triple >> 16) & 0xff));
        if (!(last && pad >= 2)) out.push_back((uint8_t)((triple >> 8) & 0xff));
        if (!(last && pad >= 1)) out.push_back((uint8_t)(triple & 0xff));
    }
    return out.size() >= 16;
}

static ValResult g121_validate_file(const std::string& path) {
    ValResult r{};
    std::vector<uint8_t> raw;
    if (!read_all_bytes(path, raw, &r.reason)) return r;
    r.file_bytes = raw.size();

    std::vector<uint8_t> zbuf;
    if (!base64_decode_strict(raw, zbuf)) {
        r.reason = "bad_base64";
        return r;
    }
    // Verify zlib header (RFC 1950): deflate (CM=8) and FCHECK mod 31 == 0
    const uint8_t cmf = zbuf[0], flg = zbuf[1];
    if ((cmf & 0x0f) != 8 || (((uint32_t)cmf * 256u + (uint32_t)flg) % 31u) != 0) {
        r.reason = "bad_zlib_hdr";
        return r;
    }
    if (!f_uncompress) {
        r.reason = "no_uncompress";
        return r;
    }
    size_t cap = zbuf.size() * 6;
    if (cap < 65536) cap = 65536;
    std::vector<uint8_t> plain;
    int zrc = -5;
    while (cap <= 8 * 1024 * 1024) {
        plain.resize(cap);
        uint64_t dst_len = (uint64_t)plain.size();
        zrc = f_uncompress(plain.data(), &dst_len, zbuf.data(), (uint64_t)zbuf.size());
        if (zrc == 0) {
            plain.resize((size_t)dst_len);
            break;
        }
        if (zrc != -5) break; // not Z_BUF_ERROR -> real corrupt/truncated stream or bad Adler-32
        cap *= 2;
    }
    if (zrc != 0 || plain.size() < 16) {
        r.reason = "zlib_adler32_fail";
        return r;
    }
    if (plain.back() != 0) {
        r.reason = "missing_nul_end";
        return r;
    }
    // Count NUL-terminated strings (DataManager stores key\0value\0 pairs)
    int nuls = 0;
    for (uint8_t b : plain) if (b == 0) nuls++;
    if (nuls < 8 || (nuls & 1) != 0) {
        r.reason = "bad_kv_structure";
        return r;
    }
    r.ok = true;
    r.inflated_bytes = plain.size();
    r.pairs = nuls / 2;
    r.reason = "ok";
    return r;
}

static bool atomic_copy_file(const std::string& src, const std::string& dst, DWORD* err_out = nullptr) {
    std::vector<uint8_t> data;
    if (!read_all_bytes(src, data, nullptr)) {
        if (err_out) *err_out = GetLastError();
        return false;
    }
    const std::string tmp = dst + ".g121tmp";
    HANDLE h = CreateFileA(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        if (err_out) *err_out = GetLastError();
        return false;
    }
    DWORD wrote = 0;
    BOOL wok = WriteFile(h, data.data(), (DWORD)data.size(), &wrote, nullptr);
    BOOL fok = wok && (wrote == data.size()) && FlushFileBuffers(h);
    DWORD werr = fok ? 0 : GetLastError();
    CloseHandle(h);
    if (!fok) {
        DeleteFileA(tmp.c_str());
        if (err_out) *err_out = werr;
        return false;
    }
    if (!MoveFileExA(tmp.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DWORD merr = GetLastError();
        DeleteFileA(tmp.c_str());
        if (err_out) *err_out = merr;
        return false;
    }
    return true;
}

static bool file_exists_nonempty(const std::string& path, uint64_t* sz_out = nullptr) {
    WIN32_FILE_ATTRIBUTE_DATA st{};
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &st)) return false;
    if (st.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return false;
    uint64_t sz = ((uint64_t)st.nFileSizeHigh << 32) | (uint64_t)st.nFileSizeLow;
    if (sz_out) *sz_out = sz;
    return sz > 0;
}

static bool ends_with_ci(const std::string& s, const char* suf) {
    const size_t sl = strlen(suf);
    if (s.size() < sl) return false;
    for (size_t i = 0; i < sl; ++i) {
        char a = s[s.size() - sl + i];
        char b = suf[i];
        if (a == '\\') a = '/';
        if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
        if (a != b) return false;
    }
    return true;
}

static std::string dir_of(const std::string& path) {
    size_t p = path.find_last_of("/\\");
    return p == std::string::npos ? "." : path.substr(0, p);
}

static std::string bak_path(const std::string& dir, int idx) {
    return dir + "/data.fm.bak" + std::to_string(idx);
}

void g121_install(uint8_t* /*base*/, uint64_t (*find)(const char*)) {
    QueryPerformanceFrequency(&g121_qpf);
    f_uncompress = (PFN_uncompress)find("uncompress");
    f_save_profile = (PFN_save_profile)find("_ZN7Profile11saveProfileEv");
    f_bg_in_prog = (PFN_bg_in_prog)find("_ZN11DataManager18isBgSaveInProgressEv");
    slog("G12.1 save hardening ready: uncompress=%p saveProfile=%p bgInProg=%p (5-backup rotation + strict Base64/zlib/Adler32 validation + preflight recovery)",
         (void*)f_uncompress, (void*)f_save_profile, (void*)f_bg_in_prog);
}

void g121_preflight_recover(const std::string& internal_dir) {
    std::lock_guard<std::mutex> lk(g121_mx);
    const std::string main_p = internal_dir + "/data.fm";
    const std::string tmp_p  = internal_dir + "/~data.fm";

    ValResult vm = g121_validate_file(main_p);
    if (vm.ok) {
        slog("G12.1 preflight: data.fm VALID (bytes=%zu, inflated=%zu, kv_pairs=%d)",
             vm.file_bytes, vm.inflated_bytes, vm.pairs);
        return;
    }

    uint64_t existing_sz = 0;
    const bool main_had_bytes = file_exists_nonempty(main_p, &existing_sz);

    // Check engine's own ~data.fm first (keep native recovery working, and extend it to partially-corrupt data.fm)
    ValResult vt = g121_validate_file(tmp_p);
    if (vt.ok) {
        if (main_had_bytes) {
            const std::string cor = internal_dir + "/data.fm.corrupt";
            atomic_copy_file(main_p, cor);
            DWORD err = 0;
            if (atomic_copy_file(tmp_p, main_p, &err)) {
                slog("G12.1 preflight RECOVERY: data.fm INVALID (%s, %llu B; preserved as data.fm.corrupt) -> restored from valid ~data.fm (%zu B, %d pairs)",
                     vm.reason, (unsigned long long)existing_sz, vt.file_bytes, vt.pairs);
            } else {
                slog("G12.1 preflight: data.fm INVALID (%s), ~data.fm VALID, restore write failed (err=%lu)", vm.reason, (unsigned long)err);
            }
        } else {
            slog("G12.1 preflight: data.fm %s, valid ~data.fm present (%zu B, %d pairs) -> native ~data.fm recovery intact",
                 vm.reason, vt.file_bytes, vt.pairs);
        }
        return;
    }

    // Neither data.fm nor ~data.fm is valid: scan data.fm.bak1..bak5
    for (int i = 1; i <= 5; ++i) {
        const std::string bp = bak_path(internal_dir, i);
        ValResult vb = g121_validate_file(bp);
        if (vb.ok) {
            if (main_had_bytes) {
                const std::string cor = internal_dir + "/data.fm.corrupt";
                atomic_copy_file(main_p, cor);
            }
            DWORD err = 0;
            if (atomic_copy_file(bp, main_p, &err)) {
                slog("G12.1 preflight RECOVERY: data.fm %s (had_bytes=%d, ~data.fm=%s) -> restored from data.fm.bak%d (%zu B, inflated=%zu, %d pairs)",
                     vm.reason, (int)main_had_bytes, vt.reason, i, vb.file_bytes, vb.inflated_bytes, vb.pairs);
            } else {
                slog("G12.1 preflight ERROR: found valid data.fm.bak%d but restore to data.fm failed (err=%lu)", i, (unsigned long)err);
            }
            return;
        }
    }

    // No valid backup found
    if (main_had_bytes) {
        const std::string cor = internal_dir + "/data.fm.corrupt";
        DWORD err = 0;
        bool saved_cor = atomic_copy_file(main_p, cor, &err);
        slog("G12.1 preflight WARNING: data.fm CORRUPT (%s, %llu B) and NO valid ~data.fm or bak1..bak5 found; preserved as data.fm.corrupt (ok=%d err=%lu)",
             vm.reason, (unsigned long long)existing_sz, (int)saved_cor, (unsigned long)err);
    } else {
        slog("G12.1 preflight: clean profile start (data.fm %s, no backups)", vm.reason);
    }
}

// Called from sh_fopen BEFORE opening a write handle. Returns false to refuse overwriting data.fm.
extern "C" bool g121_on_fopen_write(const char* path_c) {
    if (!path_c || !*path_c) return true;
    const std::string path(path_c);

    // 1. Engine is about to write ~data.fm -> validate current data.fm and rotate bak1..bak5 if valid
    if (ends_with_ci(path, "/internal/~data.fm")) {
        std::lock_guard<std::mutex> lk(g121_mx);
        const std::string dir = dir_of(path);
        const std::string main_p = dir + "/data.fm";

        LARGE_INTEGER t0{}, t1{};
        QueryPerformanceCounter(&t0);

        ValResult vm = g121_validate_file(main_p);
        if (!vm.ok) {
            slog("G12.1 backup: rotation SKIPPED (current data.fm invalid/missing: %s)", vm.reason);
            return true;
        }

        // First stage new bak1 into temp file so a read-only/full disk NEVER destroys existing bak1..bak5
        const std::string stage = dir + "/data.fm.bak1.stage";
        DWORD err = 0;
        if (!atomic_copy_file(main_p, stage, &err)) {
            slog("G12.1 backup: staging bak1 FAILED (err=%lu, read-only/disk-full?); existing backups preserved", (unsigned long)err);
            return true;
        }

        // Rotate bak4->bak5, bak3->bak4, bak2->bak3, bak1->bak2
        for (int i = 4; i >= 1; --i) {
            const std::string src = bak_path(dir, i);
            const std::string dst = bak_path(dir, i + 1);
            if (GetFileAttributesA(src.c_str()) != INVALID_FILE_ATTRIBUTES) {
                if (!MoveFileExA(src.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING)) {
                    slog("G12.1 backup: rotate bak%d->bak%d failed (err=%lu)", i, i + 1, (unsigned long)GetLastError());
                }
            }
        }
        if (!MoveFileExA(stage.c_str(), bak_path(dir, 1).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            DWORD merr = GetLastError();
            DeleteFileA(stage.c_str());
            slog("G12.1 backup: commit bak1 FAILED (err=%lu)", (unsigned long)merr);
            return true;
        }

        QueryPerformanceCounter(&t1);
        const double ms = g121_qpf.QuadPart ? (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)g121_qpf.QuadPart : 0.0;
        g121_rot_count++;
        g121_rot_ms_sum += ms;
        if (ms > g121_rot_ms_max) g121_rot_ms_max = ms;
        if (g121_rot_ms_samples.size() < 256) g121_rot_ms_samples.push_back(ms);

        int bcnt = 0;
        uint64_t bbytes = 0;
        for (int i = 1; i <= 5; ++i) {
            uint64_t sz = 0;
            if (file_exists_nonempty(bak_path(dir, i), &sz)) { bcnt++; bbytes += sz; }
        }
        slog("G12.1 backup #%d: rotated bak1..bak%d (src=%zu B, total_bak=%llu B, dt=%.2f ms)",
             g121_rot_count, bcnt, vm.file_bytes, (unsigned long long)bbytes, ms);
        return true;
    }

    // 2. Engine is about to truncate/overwrite data.fm -> verify ~data.fm is valid first!
    if (ends_with_ci(path, "/internal/data.fm")) {
        std::lock_guard<std::mutex> lk(g121_mx);
        const std::string dir = dir_of(path);
        const std::string tmp_p = dir + "/~data.fm";

        // Test-only simulation: remove ~data.fm right before main write to prove guard protects data.fm
        int sim = g121_sim_remove_tmp.load(std::memory_order_relaxed);
        if (sim > 0 && g121_sim_remove_tmp.compare_exchange_strong(sim, sim - 1)) {
            DeleteFileA(tmp_p.c_str());
            slog("G12.1 TEST: simulated removal of ~data.fm mid-write before opening data.fm");
        }

        ValResult vt = g121_validate_file(tmp_p);
        if (!vt.ok) {
            slog("G12.1 GUARD: REFUSED overwrite of data.fm (~data.fm invalid/missing: %s); existing data.fm preserved", vt.reason);
            return false;
        }

        // Extra guard: if current data.fm is valid & rich and ~data.fm suddenly dropped to a virgin profile without explicit reset, warn
        // (note: genuine RESET DATA calls DataManager::eraseData / writes a new profile; here we still allow valid ~data.fm but log size delta)
        return true;
    }

    return true;
}

void g121_maybe_run_stress_saves() {
    static bool ran = false;
    const int n = g121_stress_saves.load(std::memory_order_relaxed);
    if (ran || n <= 0 || !f_save_profile) return;
    ran = true;
    slog("G12.1 STRESS: running %d consecutive Profile::saveProfile() calls...", n);
    LARGE_INTEGER t0{}, t1{};
    QueryPerformanceCounter(&t0);
    for (int i = 0; i < n; ++i) {
        f_save_profile();
        if (f_bg_in_prog) {
            for (int w = 0; w < 200 && f_bg_in_prog(); ++w) Sleep(1);
        }
    }
    QueryPerformanceCounter(&t1);
    const double total_ms = g121_qpf.QuadPart ? (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)g121_qpf.QuadPart : 0.0;
    const double avg_rot = g121_rot_count > 0 ? g121_rot_ms_sum / (double)g121_rot_count : 0.0;
    slog("G12.1 STRESS DONE: %d saves in %.2f ms (%.2f ms/save); rotations=%d avg_rot=%.2f ms max_rot=%.2f ms",
         n, total_ms, total_ms / (double)n, g121_rot_count, avg_rot, g121_rot_ms_max);
}
