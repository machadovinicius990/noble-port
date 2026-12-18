// G13.2a + G13.2b:
// - G13.2a: small read-only ZIP central-directory reader to load
//   lib/x86_64/liborigingame.so directly from split_config.x86_64.apk into memory
//   (no disk extraction), loose liborigingame.so override, and fast v1.04.10
//   size + SHA-256 verification.
// - G13.2b: visible game folder "PUT GAME FILES HERE" (next to executable or via
//   --game-dir, with legacy "assets/" accepted), complete removal of hardcoded
//   fallbacks (E:/Project noble and Steam CEF), pre-window existence check for
//   all game APKs/.so + ANGLE DLLs, and one single consolidated MessageBoxW
//   (centered on --monitor N when set, suppressed under --audio-null / --no-dialog
//   unless --show-dialog is passed).

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <string>
#include <vector>
#include "shims.hpp"
#include "g132a_apk_so.hpp"

#if defined(G104D_DEV) && defined(G132B)
extern bool platform_get_dev_monitor_work(RECT* work);
#endif

namespace {

constexpr const char* kTargetVersion = "1.04.10";
#ifdef G132B
constexpr const char* kVisibleGameFolder = "PUT GAME FILES HERE";
constexpr const char* kLegacyGameFolder  = "assets";
#endif

constexpr const char* kSoEntry = "lib/x86_64/liborigingame.so";
constexpr uint64_t    kSoExpectedSize = 24100568ULL;
constexpr const char* kSoExpectedSha256 = "51ab41be2d13d4381cc3684c755147c31165f8e998400b300dfea8e04c1bd43b";

constexpr const char* kPatchEntry = "assets/pack/patch.obb";
constexpr uint64_t    kPatchExpectedSize = 35378ULL;
constexpr const char* kPatchExpectedSha256 = "65450cff2e7157e2c278ad5fadbd05bf86c64d3654ea05f0bd5c5b612e18d5e8";

constexpr const char* kMainEntry = "assets/pack/main.obb";
constexpr uint64_t    kMainExpectedSize = 567171878ULL;
constexpr size_t      kMainHeadBytes = 65536;   // 64 KB
constexpr size_t      kMainTailBytes = 262144;  // 256 KB (covers EOCD + central directory of main.obb)
constexpr const char* kMainExpectedSampleSha256 = "889fb93663f1192dedb8baf6493b44e7c12c089be603077bdd7edc54b9a3ff33";

uint16_t r16(const uint8_t* p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
uint32_t r32(const uint8_t* p) { return (uint32_t)r16(p) | ((uint32_t)r16(p + 2) << 16); }

bool path_is_file(const std::string& p) {
    if (p.empty()) return false;
    DWORD a = GetFileAttributesA(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool path_is_dir(const std::string& p) {
    if (p.empty()) return false;
    DWORD a = GetFileAttributesA(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

#ifdef G132B
std::string trim_trailing_sep(std::string p) {
    while (p.size() > 1 && (p.back() == '\\' || p.back() == '/')) {
        if (p.size() == 3 && p[1] == ':') break;
        p.pop_back();
    }
    return p;
}

std::string full_display_path(const std::string& p) {
    if (p.empty()) return p;
    char buf[MAX_PATH * 2] = {};
    DWORD n = GetFullPathNameA(p.c_str(), (DWORD)sizeof(buf), buf, nullptr);
    return (n > 0 && n < sizeof(buf)) ? std::string(buf) : p;
}

bool folder_has_any_game_file(const std::string& d) {
    return path_is_file(d + "/liborigingame.so") ||
           path_is_file(d + "/split_config.x86_64.apk") ||
           path_is_file(d + "/split_assets_main.config.astc.apk") ||
           path_is_file(d + "/split_assets_patch.config.astc.apk");
}

static thread_local HHOOK t_cbt_hook = nullptr;
static thread_local RECT  t_cbt_work{};

LRESULT CALLBACK cbt_center_msgbox(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HCBT_ACTIVATE) {
        HWND hw = (HWND)wParam;
        RECT q{};
        if (GetWindowRect(hw, &q)) {
            int w = q.right - q.left, h = q.bottom - q.top;
            int x = t_cbt_work.left + ((t_cbt_work.right - t_cbt_work.left) - w) / 2;
            int y = t_cbt_work.top  + ((t_cbt_work.bottom - t_cbt_work.top) - h) / 2;
            SetWindowPos(hw, HWND_TOPMOST, x, y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
        }
        HHOOK hk = t_cbt_hook;
        t_cbt_hook = nullptr;
        if (hk) UnhookWindowsHookEx(hk);
        return 0;
    }
    return CallNextHookEx(t_cbt_hook, code, wParam, lParam);
}
#endif

uint32_t calc_crc32(const uint8_t* p, size_t n) {
    uint32_t c = ~0u;
    for (size_t i = 0; i < n; ++i) {
        c ^= p[i];
        for (int b = 0; b < 8; ++b) c = (c >> 1) ^ (0xEDB88320u & -(c & 1u));
    }
    return ~c;
}

bool sha256_chunks_hex(const std::pair<const uint8_t*, size_t>* chunks, size_t nchunks, char out_hex[65]) {
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    bool ok = false;
    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0) {
        if (BCryptCreateHash(hAlg, &hHash, nullptr, 0, nullptr, 0, 0) == 0) {
            bool hash_ok = true;
            for (size_t c = 0; c < nchunks && hash_ok; ++c) {
                const uint8_t* ptr = chunks[c].first;
                size_t rem = chunks[c].second;
                while (rem > 0) {
                    ULONG step = (ULONG)std::min<size_t>(rem, 1u << 26);
                    if (BCryptHashData(hHash, (PUCHAR)ptr, step, 0) != 0) { hash_ok = false; break; }
                    ptr += step;
                    rem -= step;
                }
            }
            uint8_t digest[32] = {};
            if (hash_ok && BCryptFinishHash(hHash, digest, 32, 0) == 0) {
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

bool sha256_buf_hex(const uint8_t* data, size_t len, char out_hex[65]) {
    std::pair<const uint8_t*, size_t> ch{data, len};
    return sha256_chunks_hex(&ch, 1, out_hex);
}

bool pread_exact(HANDLE h, uint64_t at, void* dst, size_t n) {
    uint8_t* p = (uint8_t*)dst;
    while (n > 0) {
        OVERLAPPED ov{};
        ov.Offset = (DWORD)at;
        ov.OffsetHigh = (DWORD)(at >> 32);
        DWORD want = (DWORD)std::min<size_t>(n, 1u << 26);
        DWORD got = 0;
        if (!ReadFile(h, p, want, &got, &ov) || got == 0) return false;
        p += got;
        at += got;
        n -= got;
    }
    return true;
}

struct ScopedHandle {
    HANDLE h = INVALID_HANDLE_VALUE;
    ~ScopedHandle() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
};

struct ZipSpan {
    uint64_t data_off = 0;
    uint64_t usize = 0;
    uint32_t crc = 0;
};

bool zip_locate_stored(HANDLE h, uint64_t file_size, const std::string& apk_label,
                       const char* wanted_entry, ZipSpan& out, std::string& err) {
    if (file_size < 22) {
        err = "APK/ZIP inválido ou truncado (" + std::to_string((unsigned long long)file_size) + " bytes): " + apk_label;
        return false;
    }
    const size_t tail_len = (size_t)std::min<uint64_t>(file_size, 65557ULL);
    std::vector<uint8_t> tail(tail_len);
    if (!pread_exact(h, file_size - tail_len, tail.data(), tail_len)) {
        err = "Falha ao ler o diretório final do APK: " + apk_label;
        return false;
    }
    bool found_eocd = false;
    uint32_t num_entries = 0, cd_size = 0, cd_off = 0;
    for (size_t pos = tail_len - 22 + 1; pos-- > 0;) {
        if (r32(&tail[pos]) == 0x06054b50u) {
            uint32_t cs = r32(&tail[pos + 12]);
            uint32_t co = r32(&tail[pos + 16]);
            if ((uint64_t)co + (uint64_t)cs <= file_size) {
                found_eocd = true;
                num_entries = r16(&tail[pos + 10]);
                cd_size = cs;
                cd_off = co;
                break;
            }
        }
    }
    if (!found_eocd) {
        err = "Formato ZIP inválido (EOCD ausente): " + apk_label;
        return false;
    }
    std::vector<uint8_t> cd(cd_size);
    if (cd_size > 0 && !pread_exact(h, cd_off, cd.data(), cd_size)) {
        err = "Falha ao ler o diretório central do APK: " + apk_label;
        return false;
    }
    size_t p = 0;
    std::string other_arch;
    for (uint32_t i = 0; i < num_entries; ++i) {
        if (p + 46 > cd_size || r32(&cd[p]) != 0x02014b50u) {
            err = "Diretório central ZIP corrompido em: " + apk_label;
            return false;
        }
        const uint16_t method = r16(&cd[p + 10]);
        const uint32_t crc    = r32(&cd[p + 16]);
        const uint32_t csize  = r32(&cd[p + 20]);
        const uint32_t usize  = r32(&cd[p + 24]);
        const uint16_t nl     = r16(&cd[p + 28]);
        const uint16_t xl     = r16(&cd[p + 30]);
        const uint16_t cl     = r16(&cd[p + 32]);
        const uint32_t lhoff  = r32(&cd[p + 42]);
        const size_t next_p   = p + 46 + (size_t)nl + (size_t)xl + (size_t)cl;
        if (next_p > cd_size) {
            err = "Entrada truncada no diretório central de: " + apk_label;
            return false;
        }
        std::string name((const char*)&cd[p + 46], nl);
        if (name == wanted_entry) {
            if (method != 0 || csize != usize) {
                err = "A entrada '" + name + "' em " + apk_label + " está comprimida (método " +
                      std::to_string(method) + "); o carregador exige armazenamento direto (método 0).";
                return false;
            }
            uint8_t lh[30];
            if ((uint64_t)lhoff + 30 > file_size || !pread_exact(h, lhoff, lh, 30) || r32(lh) != 0x04034b50u) {
                err = "Cabeçalho local ZIP inválido para '" + name + "' em: " + apk_label;
                return false;
            }
            uint64_t data_off = (uint64_t)lhoff + 30ULL + r16(lh + 26) + r16(lh + 28);
            if (data_off + (uint64_t)usize > file_size) {
                err = "Dados truncados para '" + name + "' em: " + apk_label;
                return false;
            }
            out.data_off = data_off;
            out.usize = usize;
            out.crc = crc;
            return true;
        }
        if (name.rfind("lib/", 0) == 0 && name.find("/liborigingame.so") != std::string::npos) {
            other_arch = name;
        }
        p = next_p;
    }
    if (!other_arch.empty() && strcmp(wanted_entry, kSoEntry) == 0) {
        err = "Entrada '" + std::string(wanted_entry) + "' não encontrada em " + apk_label +
              " (encontrada arquitetura incompatível '" + other_arch + "'; use split_config.x86_64.apk).";
    } else {
        err = "Entrada obrigatória '" + std::string(wanted_entry) + "' não encontrada dentro de: " + apk_label;
    }
    return false;
}

#ifdef G132B
// Unified G13.2b error reporting & single Windows MessageBox (default ON for normal users;
// suppressed when suppress_msgbox is true unless force_show_dialog is true).
void show_unified_startup_error(const std::string& title_tag, const std::string& msg,
                                bool suppress_msgbox, bool force_show_dialog) {
    slog("G13.2b %s:\n%s", title_tag.c_str(), msg.c_str());
    fflush(nullptr);
    fprintf(stderr, "[Noble Port] %s:\n%s\n", title_tag.c_str(), msg.c_str());
    fflush(stderr);
    const bool open_dialog = force_show_dialog || !suppress_msgbox;
    if (open_dialog) {
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
#ifdef G104D_DEV
        RECT work{};
        if (platform_get_dev_monitor_work(&work)) {
            t_cbt_work = work;
            t_cbt_hook = SetWindowsHookExW(WH_CBT, cbt_center_msgbox, nullptr, GetCurrentThreadId());
        }
#endif
        int wlen = MultiByteToWideChar(CP_UTF8, 0, msg.c_str(), -1, nullptr, 0);
        std::wstring wmsg(wlen > 0 ? wlen : 1, L'\0');
        if (wlen > 0) MultiByteToWideChar(CP_UTF8, 0, msg.c_str(), -1, &wmsg[0], wlen);
        slog("G13.2b MessageBox opened (%s)", title_tag.c_str());
        fflush(nullptr);
        MessageBoxW(nullptr, wmsg.c_str(), L"Noble Port", MB_OK | MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
        if (t_cbt_hook) { UnhookWindowsHookEx(t_cbt_hook); t_cbt_hook = nullptr; }
        slog("G13.2b MessageBox closed");
        fflush(nullptr);
    }
}
#else
void report_startup_error(const std::string& title_tag, const std::string& msg, bool suppress_msgbox) {
    slog("G13.2a %s: %s", title_tag.c_str(), msg.c_str());
    fflush(nullptr);
    fprintf(stderr, "[Noble Port] %s:\n%s\n", title_tag.c_str(), msg.c_str());
    fflush(stderr);
    if (!suppress_msgbox) {
        DWORD pids[2] = {};
        DWORD n = GetConsoleProcessList(pids, 2);
        if (n <= 1) {
            int wlen = MultiByteToWideChar(CP_UTF8, 0, msg.c_str(), -1, nullptr, 0);
            std::wstring wmsg(wlen > 0 ? wlen : 1, L'\0');
            if (wlen > 0) MultiByteToWideChar(CP_UTF8, 0, msg.c_str(), -1, &wmsg[0], wlen);
            MessageBoxW(nullptr, wmsg.c_str(), L"Noble Port", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
        }
    }
}
#endif

std::string format_component_mismatch(const char* component, const std::string& source,
                                      uint64_t exp_size, const char* exp_sha,
                                      uint64_t got_size, const char* got_sha,
                                      const char* hash_kind) {
    char buf[1024];
    snprintf(buf, sizeof buf,
             "• %s (%s)\n"
             "  Esperado  : %llu bytes, %s %s\n"
             "  Encontrado: %llu bytes, %s %s",
             component, source.c_str(),
             (unsigned long long)exp_size, hash_kind, exp_sha,
             (unsigned long long)got_size, hash_kind, got_sha);
    return buf;
}

#ifndef G132B
std::string format_version_mismatch(const char* component, const std::string& source,
                                    uint64_t exp_size, const char* exp_sha,
                                    uint64_t got_size, const char* got_sha,
                                    const char* hash_kind) {
    char buf[1024];
    snprintf(buf, sizeof buf,
             "Versão não suportada em %s (%s). Esta versão do carregador requer Noblemen: 1896 v%s.\n"
             "  Esperado  : %llu bytes, %s %s\n"
             "  Encontrado: %llu bytes, %s %s\n"
             "Para continuar mesmo assim durante desenvolvimento, passe --skip-version-check.",
             component, source.c_str(), kTargetVersion,
             (unsigned long long)exp_size, hash_kind, exp_sha,
             (unsigned long long)got_size, hash_kind, got_sha);
    return buf;
}
#endif

}  // namespace

#ifdef G132B
std::string g132b_exe_dir() {
    char buf[MAX_PATH * 2] = {};
    DWORD n = GetModuleFileNameA(nullptr, buf, (DWORD)sizeof(buf));
    if (n == 0 || n >= sizeof(buf)) return ".";
    std::string s(buf, n);
    size_t sl = s.find_last_of("\\/");
    return sl == std::string::npos ? "." : s.substr(0, sl);
}

void g132b_ensure_dir_tree(const std::string& dir_path) {
    if (dir_path.empty()) return;
    std::string cur;
    for (size_t i = 0; i < dir_path.size(); ++i) {
        char c = dir_path[i];
        cur.push_back(c);
        if ((c == '\\' || c == '/') && cur.size() > 1 && !(cur.size() == 3 && cur[1] == ':')) {
            CreateDirectoryA(cur.c_str(), nullptr);
        }
    }
    CreateDirectoryA(cur.c_str(), nullptr);
}

void g132b_ensure_parent_dirs(const std::string& file_path) {
    size_t sl = file_path.find_last_of("\\/");
    if (sl != std::string::npos && sl > 0) {
        g132b_ensure_dir_tree(file_path.substr(0, sl));
    }
}
#endif

int g132a_load_and_verify(const G132aInput& in, std::vector<uint8_t>& out_so_bytes, G132aResolved& out_resolved) {
    LARGE_INTEGER qpf{}, t0{}, t1{};
    QueryPerformanceFrequency(&qpf);
    QueryPerformanceCounter(&t0);

#ifdef G132B
    // -------------------------------------------------------------------------
    // G13.2b: Resolve game folder ("PUT GAME FILES HERE", or legacy "assets/")
    // and ANGLE folder ("angle") from --game-dir or executable folder (with CWD
    // relative support), with ZERO hardcoded absolute fallbacks.
    // -------------------------------------------------------------------------
    const std::string exe_dir = g132b_exe_dir();
    std::string game_dir;
    bool used_legacy_assets = false;

    if (!in.game_dir_cli.empty()) {
        const std::string gd = trim_trailing_sep(in.game_dir_cli);
        const std::string sub_put = gd + "\\" + kVisibleGameFolder;
        const std::string sub_leg = gd + "\\" + kLegacyGameFolder;
        if (path_is_dir(sub_put) && (folder_has_any_game_file(sub_put) || !path_is_dir(sub_leg))) {
            game_dir = sub_put;
        } else if (path_is_dir(sub_leg)) {
            game_dir = sub_leg;
            used_legacy_assets = true;
        } else if (path_is_dir(gd) && folder_has_any_game_file(gd)) {
            game_dir = gd;
        } else {
            // If --game-dir points to a non-existent folder or empty root without subfolder, report it directly:
            game_dir = path_is_dir(gd) ? sub_put : gd;
        }
    } else {
        const std::string exe_put = exe_dir + "\\" + kVisibleGameFolder;
        const std::string exe_leg = exe_dir + "\\" + kLegacyGameFolder;
        const std::string cwd_put = kVisibleGameFolder;
        const std::string cwd_leg = kLegacyGameFolder;

        if (path_is_dir(exe_put) && (folder_has_any_game_file(exe_put) || (!path_is_dir(exe_leg) && !path_is_dir(cwd_put) && !path_is_dir(cwd_leg)))) {
            game_dir = exe_put;
        } else if (path_is_dir(exe_leg) && (folder_has_any_game_file(exe_leg) || (!path_is_dir(cwd_put) && !path_is_dir(cwd_leg)))) {
            game_dir = exe_leg;
            used_legacy_assets = true;
        } else if (path_is_dir(cwd_put) && (folder_has_any_game_file(cwd_put) || !path_is_dir(cwd_leg))) {
            game_dir = cwd_put;
        } else if (path_is_dir(cwd_leg)) {
            game_dir = cwd_leg;
            used_legacy_assets = true;
        } else if (path_is_dir(exe_put)) {
            game_dir = exe_put;
        } else if (path_is_dir(cwd_put)) {
            game_dir = cwd_put;
        } else {
            game_dir = exe_put;
        }
    }

    if (used_legacy_assets) {
        slog("G13.2b: legacy game folder '%s' accepted (%s); preferred visible folder name is '%s'",
             kLegacyGameFolder, game_dir.c_str(), kVisibleGameFolder);
    }

    std::string angle_dir;
    if (!in.angle_dir_cli.empty()) {
        angle_dir = trim_trailing_sep(in.angle_dir_cli);
    } else if (!in.game_dir_cli.empty() && path_is_dir(trim_trailing_sep(in.game_dir_cli) + "\\angle")) {
        angle_dir = trim_trailing_sep(in.game_dir_cli) + "\\angle";
    } else if (path_is_dir(exe_dir + "\\angle")) {
        angle_dir = exe_dir + "\\angle";
    } else if (path_is_dir("angle")) {
        angle_dir = "angle";
    } else {
        angle_dir = exe_dir + "\\angle";
    }

    out_resolved.game_dir = game_dir;
    out_resolved.angle_dir = angle_dir;

    const std::string disp_game_dir  = full_display_path(game_dir);
    const std::string disp_angle_dir = full_display_path(angle_dir);
    const bool game_folder_exists = path_is_dir(game_dir);
    const bool all_game_files_overridden = (!in.lib_cli.empty() || !in.config_apk_cli.empty()) &&
                                           !in.main_apk_cli.empty() && !in.patch_apk_cli.empty();
    const bool game_folder_missing = !game_folder_exists && !all_game_files_overridden;

    // Gather ALL missing required items before opening any game window (Objective 3).
    std::vector<std::string> missing;
    if (game_folder_missing) {
        missing.push_back("Pasta do jogo não encontrada: " + disp_game_dir);
    }

    bool use_loose_so = false;
    std::string loose_so_path;
    std::string config_apk_path;
    if (!in.lib_cli.empty()) {
        use_loose_so = true;
        loose_so_path = in.lib_cli;
        if (!path_is_file(loose_so_path)) {
            missing.push_back("liborigingame.so (--lib): " + full_display_path(loose_so_path));
        }
    } else if (!in.config_apk_cli.empty()) {
        use_loose_so = false;
        config_apk_path = in.config_apk_cli;
        if (!path_is_file(config_apk_path)) {
            missing.push_back("split_config.x86_64.apk (--config-apk): " + full_display_path(config_apk_path));
        }
    } else if (path_is_file(game_dir + "\\liborigingame.so")) {
        use_loose_so = true;
        loose_so_path = game_dir + "\\liborigingame.so";
        if (path_is_file(game_dir + "\\split_config.x86_64.apk")) {
            slog("G13.2b: loose %s found; using it instead of %s\\split_config.x86_64.apk",
                 loose_so_path.c_str(), game_dir.c_str());
        }
    } else if (path_is_file(game_dir + "\\split_config.x86_64.apk")) {
        use_loose_so = false;
        config_apk_path = game_dir + "\\split_config.x86_64.apk";
    } else {
        missing.push_back("split_config.x86_64.apk (ou liborigingame.so solto) na pasta do jogo");
    }

    out_resolved.main_apk  = !in.main_apk_cli.empty()  ? in.main_apk_cli  : (game_dir + "\\split_assets_main.config.astc.apk");
    out_resolved.patch_apk = !in.patch_apk_cli.empty() ? in.patch_apk_cli : (game_dir + "\\split_assets_patch.config.astc.apk");

    if (!path_is_file(out_resolved.main_apk)) {
        missing.push_back("split_assets_main.config.astc.apk" +
                          (!in.main_apk_cli.empty() ? (" (" + full_display_path(out_resolved.main_apk) + ")") : " na pasta do jogo"));
    }
    if (!path_is_file(out_resolved.patch_apk)) {
        missing.push_back("split_assets_patch.config.astc.apk" +
                          (!in.patch_apk_cli.empty() ? (" (" + full_display_path(out_resolved.patch_apk) + ")") : " na pasta do jogo"));
    }
    if (!path_is_file(angle_dir + "\\libEGL.dll")) {
        missing.push_back("libEGL.dll (ANGLE) na pasta \"" + disp_angle_dir + "\"");
    }
    if (!path_is_file(angle_dir + "\\libGLESv2.dll")) {
        missing.push_back("libGLESv2.dll (ANGLE) na pasta \"" + disp_angle_dir + "\"");
    }

    if (!missing.empty()) {
        std::string msg = game_folder_missing
            ? "Não foi possível iniciar Noble Port porque a pasta de arquivos do jogo não foi encontrada.\n\n"
            : "Não foi possível iniciar Noble Port porque faltam arquivos obrigatórios.\n\n";
        msg += "Pasta esperada do jogo (versão " + std::string(kTargetVersion) + "):\n  " + disp_game_dir + "\n";
        msg += "Pasta esperada do ANGLE:\n  " + disp_angle_dir + "\n\n";
        msg += "O que está faltando:\n";
        for (const auto& item : missing) {
            msg += "  • " + item + "\n";
        }
        msg += "\nColoque os APKs da versão 1.04.10 na pasta \"PUT GAME FILES HERE\" (veja o README.txt) "
               "e as DLLs libEGL.dll e libGLESv2.dll na pasta \"angle\".";
        const int exit_code = game_folder_missing ? 8 : 9;
        show_unified_startup_error(game_folder_missing ? "PASTA DO JOGO AUSENTE" : "FALTAM ARQUIVOS",
                                   msg, in.suppress_msgbox, in.force_show_dialog);
        return exit_code;
    }

    // All required files exist on disk. Now read .so in memory and verify v1.04.10 across .so, patch.obb, and main.obb,
    // collecting ALL version mismatches into ONE single unified dialog (Objective 4).
    std::vector<std::string> mismatches;

    if (use_loose_so) {
        ScopedHandle sh;
        sh.h = CreateFileA(loose_so_path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        LARGE_INTEGER sz{};
        if (sh.h == INVALID_HANDLE_VALUE || !GetFileSizeEx(sh.h, &sz) || sz.QuadPart <= 0) {
            show_unified_startup_error("ERRO DE LEITURA",
                                       "Não foi possível abrir ou ler a biblioteca do jogo:\n  " + full_display_path(loose_so_path),
                                       in.suppress_msgbox, in.force_show_dialog);
            return 2;
        }
        out_so_bytes.resize((size_t)sz.QuadPart);
        if (!pread_exact(sh.h, 0, out_so_bytes.data(), out_so_bytes.size())) {
            show_unified_startup_error("ERRO DE LEITURA",
                                       "Falha ao ler os bytes da biblioteca do jogo:\n  " + full_display_path(loose_so_path),
                                       in.suppress_msgbox, in.force_show_dialog);
            return 2;
        }
        out_resolved.so_source_desc = "loose:" + loose_so_path;
        slog("G13.2b: loaded loose library %s (%llu bytes)", loose_so_path.c_str(), (unsigned long long)out_so_bytes.size());
    } else {
        ScopedHandle sh;
        sh.h = CreateFileA(config_apk_path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        LARGE_INTEGER sz{};
        if (sh.h == INVALID_HANDLE_VALUE || !GetFileSizeEx(sh.h, &sz)) {
            show_unified_startup_error("ERRO DE LEITURA",
                                       "Não foi possível abrir o APK de código x86_64:\n  " + full_display_path(config_apk_path),
                                       in.suppress_msgbox, in.force_show_dialog);
            return 2;
        }
        ZipSpan span{};
        std::string zerr;
        if (!zip_locate_stored(sh.h, (uint64_t)sz.QuadPart, config_apk_path, kSoEntry, span, zerr)) {
            show_unified_startup_error("APK INVÁLIDO", zerr, in.suppress_msgbox, in.force_show_dialog);
            return 2;
        }
        out_so_bytes.resize((size_t)span.usize);
        if (span.usize > 0 && !pread_exact(sh.h, span.data_off, out_so_bytes.data(), out_so_bytes.size())) {
            show_unified_startup_error("ERRO DE LEITURA",
                                       "Falha ao ler '" + std::string(kSoEntry) + "' dentro de:\n  " + full_display_path(config_apk_path),
                                       in.suppress_msgbox, in.force_show_dialog);
            return 2;
        }
        const uint32_t got_crc = calc_crc32(out_so_bytes.data(), out_so_bytes.size());
        if (got_crc != span.crc) {
            char cbuf[320];
            snprintf(cbuf, sizeof cbuf, "CRC-32 inválido ao ler '%s' de %s (esperado 0x%08x, lido 0x%08x).",
                     kSoEntry, config_apk_path.c_str(), span.crc, got_crc);
            show_unified_startup_error("APK CORROMPIDO", cbuf, in.suppress_msgbox, in.force_show_dialog);
            return 2;
        }
        out_resolved.so_source_desc = "apk:" + config_apk_path + "!" + kSoEntry;
        slog("G13.2b: loaded %s directly from %s (@%llu +%llu bytes, crc32=0x%08x, in-memory, zero disk extraction)",
             kSoEntry, config_apk_path.c_str(), (unsigned long long)span.data_off,
             (unsigned long long)span.usize, got_crc);
    }

    char so_sha[65] = {};
    if (!sha256_buf_hex(out_so_bytes.data(), out_so_bytes.size(), so_sha)) {
        show_unified_startup_error("ERRO INTERNO", "Falha ao calcular SHA-256 (BCrypt) de liborigingame.so.",
                                   in.suppress_msgbox, in.force_show_dialog);
        return 3;
    }
    if ((uint64_t)out_so_bytes.size() != kSoExpectedSize || strcmp(so_sha, kSoExpectedSha256) != 0) {
        mismatches.push_back(format_component_mismatch("liborigingame.so", out_resolved.so_source_desc,
                                                       kSoExpectedSize, kSoExpectedSha256,
                                                       (uint64_t)out_so_bytes.size(), so_sha, "SHA-256"));
    }

    // Verify patch.obb
    {
        ScopedHandle sh;
        sh.h = CreateFileA(out_resolved.patch_apk.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        LARGE_INTEGER sz{};
        if (sh.h == INVALID_HANDLE_VALUE || !GetFileSizeEx(sh.h, &sz)) {
            show_unified_startup_error("ERRO DE LEITURA",
                                       "Não foi possível abrir o APK de patch:\n  " + full_display_path(out_resolved.patch_apk),
                                       in.suppress_msgbox, in.force_show_dialog);
            return 2;
        }
        ZipSpan span{};
        std::string zerr;
        if (!zip_locate_stored(sh.h, (uint64_t)sz.QuadPart, out_resolved.patch_apk, kPatchEntry, span, zerr)) {
            show_unified_startup_error("APK INVÁLIDO", zerr, in.suppress_msgbox, in.force_show_dialog);
            return 2;
        }
        std::vector<uint8_t> pbytes((size_t)span.usize);
        if (span.usize > 0 && !pread_exact(sh.h, span.data_off, pbytes.data(), pbytes.size())) {
            show_unified_startup_error("ERRO DE LEITURA",
                                       "Falha ao ler '" + std::string(kPatchEntry) + "' de:\n  " + full_display_path(out_resolved.patch_apk),
                                       in.suppress_msgbox, in.force_show_dialog);
            return 2;
        }
        if (calc_crc32(pbytes.data(), pbytes.size()) != span.crc) {
            show_unified_startup_error("APK CORROMPIDO",
                                       "CRC-32 inválido em '" + std::string(kPatchEntry) + "' dentro de:\n  " + full_display_path(out_resolved.patch_apk),
                                       in.suppress_msgbox, in.force_show_dialog);
            return 2;
        }
        char patch_sha[65] = {};
        if (!sha256_buf_hex(pbytes.data(), pbytes.size(), patch_sha)) {
            show_unified_startup_error("ERRO INTERNO", "Falha ao calcular SHA-256 de patch.obb.",
                                       in.suppress_msgbox, in.force_show_dialog);
            return 3;
        }
        if (span.usize != kPatchExpectedSize || strcmp(patch_sha, kPatchExpectedSha256) != 0) {
            mismatches.push_back(format_component_mismatch("patch.obb", out_resolved.patch_apk,
                                                           kPatchExpectedSize, kPatchExpectedSha256,
                                                           span.usize, patch_sha, "SHA-256"));
        }
        out_resolved.patch_obb_off = span.data_off;
        out_resolved.patch_obb_len = span.usize;
    }

    // Verify main.obb
    char main_sample_sha[65] = {};
    {
        ScopedHandle sh;
        sh.h = CreateFileA(out_resolved.main_apk.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        LARGE_INTEGER sz{};
        if (sh.h == INVALID_HANDLE_VALUE || !GetFileSizeEx(sh.h, &sz)) {
            show_unified_startup_error("ERRO DE LEITURA",
                                       "Não foi possível abrir o APK principal:\n  " + full_display_path(out_resolved.main_apk),
                                       in.suppress_msgbox, in.force_show_dialog);
            return 2;
        }
        ZipSpan span{};
        std::string zerr;
        if (!zip_locate_stored(sh.h, (uint64_t)sz.QuadPart, out_resolved.main_apk, kMainEntry, span, zerr)) {
            show_unified_startup_error("APK INVÁLIDO", zerr, in.suppress_msgbox, in.force_show_dialog);
            return 2;
        }
        const size_t hlen = (size_t)std::min<uint64_t>(span.usize, kMainHeadBytes);
        const size_t tlen = (size_t)std::min<uint64_t>(span.usize, kMainTailBytes);
        std::vector<uint8_t> head(hlen), tail(tlen);
        if ((hlen > 0 && !pread_exact(sh.h, span.data_off, head.data(), hlen)) ||
            (tlen > 0 && !pread_exact(sh.h, span.data_off + span.usize - tlen, tail.data(), tlen))) {
            show_unified_startup_error("ERRO DE LEITURA",
                                       "Falha ao ler amostra de '" + std::string(kMainEntry) + "' em:\n  " + full_display_path(out_resolved.main_apk),
                                       in.suppress_msgbox, in.force_show_dialog);
            return 2;
        }
        std::pair<const uint8_t*, size_t> chunks[2] = {
            {head.data(), head.size()},
            {tail.data(), tail.size()}
        };
        if (!sha256_chunks_hex(chunks, 2, main_sample_sha)) {
            show_unified_startup_error("ERRO INTERNO", "Falha ao calcular SHA-256 de main.obb.",
                                       in.suppress_msgbox, in.force_show_dialog);
            return 3;
        }
        if (span.usize != kMainExpectedSize || strcmp(main_sample_sha, kMainExpectedSampleSha256) != 0) {
            mismatches.push_back(format_component_mismatch("main.obb", out_resolved.main_apk,
                                                           kMainExpectedSize, kMainExpectedSampleSha256,
                                                           span.usize, main_sample_sha, "SHA-256(64KB+256KB)"));
        }
        out_resolved.main_obb_off = span.data_off;
        out_resolved.main_obb_len = span.usize;
    }

    if (!mismatches.empty()) {
        std::string msg = "Versão do jogo não suportada. Este carregador requer Noblemen: 1896 v" +
                          std::string(kTargetVersion) + ".\n\n"
                          "Pasta verificada:\n  " + disp_game_dir + "\n\n"
                          "Arquivos com tamanho ou hash incompatível:\n\n";
        for (size_t i = 0; i < mismatches.size(); ++i) {
            if (i > 0) msg += "\n\n";
            msg += mismatches[i];
        }
        msg += "\n\n(Para desenvolvimento, use --skip-version-check para continuar mesmo assim.)";
        if (!in.skip_version_check) {
            show_unified_startup_error("VERSÃO NÃO SUPORTADA", msg, in.suppress_msgbox, in.force_show_dialog);
            return 7;
        }
        slog("G13.2b WARNING (--skip-version-check):\n%s", msg.c_str());
    }

    QueryPerformanceCounter(&t1);
    const double ms = qpf.QuadPart ? (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)qpf.QuadPart : 0.0;
    slog("G13.2b: preflight + v%s check %s in %.2f ms | game_dir=%s | angle_dir=%s | so=%s (%llu B, %.16s...) | main.obb=@%llu+%llu (sample %.16s...) | patch.obb=@%llu+%llu",
         kTargetVersion, in.skip_version_check ? "BYPASSED (--skip-version-check)" : "OK", ms,
         game_dir.c_str(), angle_dir.c_str(),
         out_resolved.so_source_desc.c_str(), (unsigned long long)out_so_bytes.size(), so_sha,
         (unsigned long long)out_resolved.main_obb_off, (unsigned long long)out_resolved.main_obb_len, main_sample_sha,
         (unsigned long long)out_resolved.patch_obb_off, (unsigned long long)out_resolved.patch_obb_len);
    return 0;

#else
    // -------------------------------------------------------------------------
    // G13.2a behavior (kept intact when compiled without -DG132B)
    // -------------------------------------------------------------------------
    const bool has_local_assets_dir = path_is_dir("assets");
    const std::string base_dir = has_local_assets_dir ? "assets" : "E:/Project noble";

    bool use_loose_so = false;
    std::string loose_so_path;
    std::string config_apk_path;

    if (!in.lib_cli.empty()) {
        use_loose_so = true;
        loose_so_path = in.lib_cli;
    } else if (!in.config_apk_cli.empty()) {
        use_loose_so = false;
        config_apk_path = in.config_apk_cli;
    } else if (path_is_file(base_dir + "/liborigingame.so")) {
        use_loose_so = true;
        loose_so_path = base_dir + "/liborigingame.so";
        if (path_is_file(base_dir + "/split_config.x86_64.apk")) {
            slog("G13.2a: loose %s found; using it instead of %s/split_config.x86_64.apk",
                 loose_so_path.c_str(), base_dir.c_str());
        }
    } else {
        config_apk_path = base_dir + "/split_config.x86_64.apk";
        if (!has_local_assets_dir && !path_is_file(config_apk_path) &&
            path_is_file("E:/Project noble/analysys/x86_64/liborigingame.so")) {
            use_loose_so = true;
            loose_so_path = "E:/Project noble/analysys/x86_64/liborigingame.so";
        }
    }

    if (use_loose_so) {
        ScopedHandle sh;
        sh.h = CreateFileA(loose_so_path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        LARGE_INTEGER sz{};
        if (sh.h == INVALID_HANDLE_VALUE || !GetFileSizeEx(sh.h, &sz) || sz.QuadPart <= 0) {
            report_startup_error("ARQUIVO AUSENTE",
                                 "Biblioteca do jogo não encontrada ou ilegível: " + loose_so_path,
                                 in.suppress_msgbox);
            return 2;
        }
        out_so_bytes.resize((size_t)sz.QuadPart);
        if (!pread_exact(sh.h, 0, out_so_bytes.data(), out_so_bytes.size())) {
            report_startup_error("ERRO DE LEITURA",
                                 "Falha ao ler a biblioteca do jogo: " + loose_so_path,
                                 in.suppress_msgbox);
            return 2;
        }
        out_resolved.so_source_desc = "loose:" + loose_so_path;
        slog("G13.2a: loaded loose library %s (%llu bytes)", loose_so_path.c_str(), (unsigned long long)out_so_bytes.size());
    } else {
        ScopedHandle sh;
        sh.h = CreateFileA(config_apk_path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        LARGE_INTEGER sz{};
        if (sh.h == INVALID_HANDLE_VALUE || !GetFileSizeEx(sh.h, &sz)) {
            report_startup_error("APK AUSENTE",
                                 "APK de código x86_64 não encontrado: " + config_apk_path +
                                 " (também não há " + base_dir + "/liborigingame.so solto).",
                                 in.suppress_msgbox);
            return 2;
        }
        ZipSpan span{};
        std::string zerr;
        if (!zip_locate_stored(sh.h, (uint64_t)sz.QuadPart, config_apk_path, kSoEntry, span, zerr)) {
            report_startup_error("APK INVÁLIDO", zerr, in.suppress_msgbox);
            return 2;
        }
        out_so_bytes.resize((size_t)span.usize);
        if (span.usize > 0 && !pread_exact(sh.h, span.data_off, out_so_bytes.data(), out_so_bytes.size())) {
            report_startup_error("ERRO DE LEITURA",
                                 "Falha ao ler '" + std::string(kSoEntry) + "' dentro de: " + config_apk_path,
                                 in.suppress_msgbox);
            return 2;
        }
        const uint32_t got_crc = calc_crc32(out_so_bytes.data(), out_so_bytes.size());
        if (got_crc != span.crc) {
            char cbuf[256];
            snprintf(cbuf, sizeof cbuf, "CRC-32 inválido ao ler '%s' de %s (esperado 0x%08x, lido 0x%08x).",
                     kSoEntry, config_apk_path.c_str(), span.crc, got_crc);
            report_startup_error("APK CORROMPIDO", cbuf, in.suppress_msgbox);
            return 2;
        }
        out_resolved.so_source_desc = "apk:" + config_apk_path + "!" + kSoEntry;
        slog("G13.2a: loaded %s directly from %s (@%llu +%llu bytes, crc32=0x%08x, in-memory, zero disk extraction)",
             kSoEntry, config_apk_path.c_str(), (unsigned long long)span.data_off,
             (unsigned long long)span.usize, got_crc);
    }

    char so_sha[65] = {};
    if (!sha256_buf_hex(out_so_bytes.data(), out_so_bytes.size(), so_sha)) {
        report_startup_error("ERRO INTERNO", "Falha ao calcular SHA-256 (BCrypt) de liborigingame.so.", in.suppress_msgbox);
        return 3;
    }
    if ((uint64_t)out_so_bytes.size() != kSoExpectedSize || strcmp(so_sha, kSoExpectedSha256) != 0) {
        std::string msg = format_version_mismatch("liborigingame.so", out_resolved.so_source_desc,
                                                  kSoExpectedSize, kSoExpectedSha256,
                                                  (uint64_t)out_so_bytes.size(), so_sha, "SHA-256");
        if (!in.skip_version_check) {
            report_startup_error("VERSÃO NÃO SUPORTADA", msg, in.suppress_msgbox);
            return 7;
        }
        slog("G13.2a WARNING (--skip-version-check): %s", msg.c_str());
    }

    out_resolved.patch_apk = !in.patch_apk_cli.empty() ? in.patch_apk_cli : (base_dir + "/split_assets_patch.config.astc.apk");
    {
        ScopedHandle sh;
        sh.h = CreateFileA(out_resolved.patch_apk.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        LARGE_INTEGER sz{};
        if (sh.h == INVALID_HANDLE_VALUE || !GetFileSizeEx(sh.h, &sz)) {
            report_startup_error("APK AUSENTE",
                                 "APK de dados (patch) não encontrado: " + out_resolved.patch_apk,
                                 in.suppress_msgbox);
            return 2;
        }
        ZipSpan span{};
        std::string zerr;
        if (!zip_locate_stored(sh.h, (uint64_t)sz.QuadPart, out_resolved.patch_apk, kPatchEntry, span, zerr)) {
            report_startup_error("APK INVÁLIDO", zerr, in.suppress_msgbox);
            return 2;
        }
        std::vector<uint8_t> pbytes((size_t)span.usize);
        if (span.usize > 0 && !pread_exact(sh.h, span.data_off, pbytes.data(), pbytes.size())) {
            report_startup_error("ERRO DE LEITURA",
                                 "Falha ao ler '" + std::string(kPatchEntry) + "' de: " + out_resolved.patch_apk,
                                 in.suppress_msgbox);
            return 2;
        }
        if (calc_crc32(pbytes.data(), pbytes.size()) != span.crc) {
            report_startup_error("APK CORROMPIDO",
                                 "CRC-32 inválido em '" + std::string(kPatchEntry) + "' dentro de: " + out_resolved.patch_apk,
                                 in.suppress_msgbox);
            return 2;
        }
        char patch_sha[65] = {};
        if (!sha256_buf_hex(pbytes.data(), pbytes.size(), patch_sha)) {
            report_startup_error("ERRO INTERNO", "Falha ao calcular SHA-256 de patch.obb.", in.suppress_msgbox);
            return 3;
        }
        if (span.usize != kPatchExpectedSize || strcmp(patch_sha, kPatchExpectedSha256) != 0) {
            std::string msg = format_version_mismatch("patch.obb", out_resolved.patch_apk,
                                                      kPatchExpectedSize, kPatchExpectedSha256,
                                                      span.usize, patch_sha, "SHA-256");
            if (!in.skip_version_check) {
                report_startup_error("VERSÃO NÃO SUPORTADA", msg, in.suppress_msgbox);
                return 7;
            }
            slog("G13.2a WARNING (--skip-version-check): %s", msg.c_str());
        }
        out_resolved.patch_obb_off = span.data_off;
        out_resolved.patch_obb_len = span.usize;
    }

    out_resolved.main_apk = !in.main_apk_cli.empty() ? in.main_apk_cli : (base_dir + "/split_assets_main.config.astc.apk");
    char main_sample_sha[65] = {};
    {
        ScopedHandle sh;
        sh.h = CreateFileA(out_resolved.main_apk.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        LARGE_INTEGER sz{};
        if (sh.h == INVALID_HANDLE_VALUE || !GetFileSizeEx(sh.h, &sz)) {
            report_startup_error("APK AUSENTE",
                                 "APK principal de dados não encontrado: " + out_resolved.main_apk,
                                 in.suppress_msgbox);
            return 2;
        }
        ZipSpan span{};
        std::string zerr;
        if (!zip_locate_stored(sh.h, (uint64_t)sz.QuadPart, out_resolved.main_apk, kMainEntry, span, zerr)) {
            report_startup_error("APK INVÁLIDO", zerr, in.suppress_msgbox);
            return 2;
        }
        const size_t hlen = (size_t)std::min<uint64_t>(span.usize, kMainHeadBytes);
        const size_t tlen = (size_t)std::min<uint64_t>(span.usize, kMainTailBytes);
        std::vector<uint8_t> head(hlen), tail(tlen);
        if ((hlen > 0 && !pread_exact(sh.h, span.data_off, head.data(), hlen)) ||
            (tlen > 0 && !pread_exact(sh.h, span.data_off + span.usize - tlen, tail.data(), tlen))) {
            report_startup_error("ERRO DE LEITURA",
                                 "Falha ao ler amostra de '" + std::string(kMainEntry) + "' em: " + out_resolved.main_apk,
                                 in.suppress_msgbox);
            return 2;
        }
        std::pair<const uint8_t*, size_t> chunks[2] = {
            {head.data(), head.size()},
            {tail.data(), tail.size()}
        };
        if (!sha256_chunks_hex(chunks, 2, main_sample_sha)) {
            report_startup_error("ERRO INTERNO", "Falha ao calcular SHA-256 de main.obb.", in.suppress_msgbox);
            return 3;
        }
        if (span.usize != kMainExpectedSize || strcmp(main_sample_sha, kMainExpectedSampleSha256) != 0) {
            std::string msg = format_version_mismatch("main.obb", out_resolved.main_apk,
                                                      kMainExpectedSize, kMainExpectedSampleSha256,
                                                      span.usize, main_sample_sha, "SHA-256(64KB+256KB)");
            if (!in.skip_version_check) {
                report_startup_error("VERSÃO NÃO SUPORTADA", msg, in.suppress_msgbox);
                return 7;
            }
            slog("G13.2a WARNING (--skip-version-check): %s", msg.c_str());
        }
        out_resolved.main_obb_off = span.data_off;
        out_resolved.main_obb_len = span.usize;
    }

    QueryPerformanceCounter(&t1);
    const double ms = qpf.QuadPart ? (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)qpf.QuadPart : 0.0;
    slog("G13.2a: v%s check %s in %.2f ms | so=%s (%llu B, %.16s...) | main.obb=%s @%llu+%llu (sample %.16s...) | patch.obb=%s @%llu+%llu",
         kTargetVersion, in.skip_version_check ? "BYPASSED (--skip-version-check)" : "OK", ms,
         out_resolved.so_source_desc.c_str(), (unsigned long long)out_so_bytes.size(), so_sha,
         out_resolved.main_apk.c_str(), (unsigned long long)out_resolved.main_obb_off,
         (unsigned long long)out_resolved.main_obb_len, main_sample_sha,
         out_resolved.patch_apk.c_str(), (unsigned long long)out_resolved.patch_obb_off,
         (unsigned long long)out_resolved.patch_obb_len);
    return 0;
#endif
}
