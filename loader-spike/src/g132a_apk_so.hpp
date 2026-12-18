// G13.2a + G13.2b: load liborigingame.so directly from split_config.x86_64.apk
// in memory (with loose liborigingame.so override), verify Noblemen: 1896 v1.04.10
// sizes and SHA-256 hashes, and (under G132B) resolve "PUT GAME FILES HERE" /
// --game-dir / exe_dir without hardcoded fallbacks and show a single consolidated
// MessageBox for missing files or unsupported version.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct G132aInput {
    std::string lib_cli;         // explicit --lib <path>, empty if not passed
    std::string config_apk_cli;  // explicit --config-apk <path>, empty if not passed
    std::string main_apk_cli;    // explicit --main-apk <path>, empty if not passed
    std::string patch_apk_cli;   // explicit --patch-apk <path>, empty if not passed
    bool skip_version_check = false;
    bool suppress_msgbox = false;
#ifdef G132B
    std::string game_dir_cli;    // explicit --game-dir <folder>, empty if not passed
    std::string angle_dir_cli;   // explicit --angle-dir <folder>, empty if not passed
    bool force_show_dialog = false; // explicit --show-dialog (overrides --audio-null suppression in dialog tests)
#endif
};

struct G132aResolved {
    std::string so_source_desc;  // human-readable description for logs
    std::string main_apk;
    uint64_t main_obb_off = 0;
    uint64_t main_obb_len = 0;
    std::string patch_apk;
    uint64_t patch_obb_off = 0;
    uint64_t patch_obb_len = 0;
#ifdef G132B
    std::string game_dir;        // resolved game files folder
    std::string angle_dir;       // resolved ANGLE folder (verified to contain libEGL.dll & libGLESv2.dll)
#endif
};

#ifdef G132B
// Returns directory containing the running executable (without trailing slash).
std::string g132b_exe_dir();
// Ensures all parent directories of a file path exist.
void g132b_ensure_parent_dirs(const std::string& file_path);
// Ensures a directory path (and its parents) exists.
void g132b_ensure_dir_tree(const std::string& dir_path);
#endif

// Returns 0 on success (populating out_so_bytes and out_resolved).
// Exit codes:
//   2 = corrupt/unreadable file, ZIP, or ELF header
//   7 = unsupported version (size or SHA-256 mismatch vs v1.04.10 when !skip_version_check)
//   8 = game files folder missing (G13.2b)
//   9 = one or more required game files or ANGLE DLLs missing (G13.2b)
int g132a_load_and_verify(const G132aInput& in, std::vector<uint8_t>& out_so_bytes, G132aResolved& out_resolved);
