// G14.1: mods made of files (no DLL). See G14_1_VIRTUAL_PATCH.md.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
typedef std::vector<std::pair<std::string, std::pair<std::string, std::string>>> G141Ini;   // (section, (key, value)) as read by mods.cpp

// Manifest v2 (api = 2). A v1 manifest (api = 1) is a DLL mod, as in G8.
struct G141Man {
    std::string id, name, version, dir; int api = 0; bool usable = false;
    bool t_assets = false, t_shader = false, t_code = false; std::string bad_type, game, save;
    std::vector<std::pair<std::string, std::string>> needs;   // requires: id, minimum version ("" = any)
    std::vector<std::string> after, conflicts, new_names;
    bool separate = false;                                    // profile: DLL, or save = separate
};
bool g141_known_key(const std::string& k);                    // v2 keys of [mod]
G141Man g141_manifest(const std::string& id, const std::string& dir, const G141Ini& ini);
// Load order: the order of mods.ini, adjusted by requires / load_after. What cannot run is dropped with a log line;
// unusable ids are kept, because mods_setup says why they are ignored.
std::vector<std::string> g141_plan(const std::vector<std::string>& on, const std::vector<G141Man>& man);
void g141_add(const G141Man& m);                              // the mod is on and may bring files
void g141_drop(const std::string& id);
std::vector<G141Man>& g141_mods();
bool g141_separate_profile();
// Builds the virtual patch.obb (original entries + files of the mods) and registers it as /vobb/patch.obb.
// With no file to serve, nothing is done and the original patch.obb stays.
void g141_build(const char* main_apk, uint64_t main_off, uint64_t main_len, const char* patch_apk, uint64_t patch_off, uint64_t patch_len);
void g141_crash_note();
std::string g141_sha256(const void* d, size_t n);             // mods.cpp

// shims.cpp: a virtual read-only file made of pieces (memory, or ranges of open files).
struct VPiece {
    uint64_t at = 0, len = 0;
    std::vector<uint8_t> mem;                                 // used when h is null
    void* h = nullptr; uint64_t off = 0;
    std::string note; bool noted = false;                     // logged the first time the game reads it
};
void vobb_register_pieces(const char* vpath, std::vector<VPiece>&& p);
