// G8.2 mod base (design: G8_1_MOD_DESIGN.md with D1-D12). Mods are Windows DLLs (normal Windows calling convention);
// the hooks below are called by the game (System V) and call the mods as ordinary functions, so the compiler does the
// conversion. Every change to the game is in memory only, at the addresses approved in G8.1 §4, D7 and D11.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <unordered_map>
#include "shims.hpp"
#include "mods.hpp"
#include "../include/noblemen_mod.h"
#ifdef G141
#include "g141_assets.hpp"
#endif

namespace {

const char* const kLibrarySha256 = "51ab41be2d13d4381cc3684c755147c31165f8e998400b300dfea8e04c1bd43b";
const float kMin = 0.1f, kMax = 10.0f;

struct Mod {
    std::string id, name, version, dir;
    std::map<std::string, std::string> settings;
    HMODULE dll = nullptr; uint64_t lo = 0, hi = 0;
    int  (*set_api)(const nm_api*) = nullptr;
    void (*init)() = nullptr;
    void (*on_stats)(int, float*, float*) = nullptr;
    void (*on_spawn)(int) = nullptr;
    void (*on_save)() = nullptr;
    void (*on_load)() = nullptr;
    bool on = true;
};
std::vector<Mod> g_mods;
thread_local Mod* t_cur = nullptr;   // the mod being called on this thread (log, settings, crash attribution)
Mod* volatile g_cur_any = nullptr;   // same, visible to the crash handler of any thread

std::string trim(std::string s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
// INI reader: [section] and key = value; '#' and ';' start a comment line. Returns false if the file cannot be read.
bool read_ini(const std::string& path, std::vector<std::pair<std::string, std::pair<std::string, std::string>>>& out, std::vector<std::string>& bad) {
    FILE* f = fopen(path.c_str(), "rb"); if (!f) return false;
    std::string sec; char line[1024]; int n = 0;
    while (fgets(line, sizeof line, f)) {
        ++n; std::string l = trim(line);
        if (n == 1 && l.size() >= 3 && (uint8_t)l[0] == 0xEF && (uint8_t)l[1] == 0xBB && (uint8_t)l[2] == 0xBF) l = trim(l.substr(3));
        if (l.empty() || l[0] == '#' || l[0] == ';') continue;
        if (l[0] == '[') { size_t e = l.find(']'); sec = e == std::string::npos ? "" : trim(l.substr(1, e - 1)); continue; }
        size_t eq = l.find('=');
        if (eq == std::string::npos) { bad.push_back("line " + std::to_string(n) + ": " + l); continue; }
        out.push_back({sec, {trim(l.substr(0, eq)), trim(l.substr(eq + 1))}});
    }
    fclose(f); return true;
}
bool valid_id(const std::string& s) {
    if (s.empty() || s.size() > 32) return false;
    for (char c : s) if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
bool exists(const std::string& p, bool dir) {
    DWORD a = GetFileAttributesA(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && ((a & FILE_ATTRIBUTE_DIRECTORY) != 0) == dir;
}
std::string full(const std::string& p) { char b[MAX_PATH * 2]; DWORD n = GetFullPathNameA(p.c_str(), sizeof b, b, nullptr); return n ? std::string(b, n) : p; }
std::string sha256(const std::vector<uint8_t>& d) {
    BCRYPT_ALG_HANDLE alg = nullptr; BCRYPT_HASH_HANDLE h = nullptr; uint8_t out[32] = {0}; std::string s;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0) {
        if (BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0) {
            BCryptHashData(h, (PUCHAR)d.data(), (ULONG)d.size(), 0); BCryptFinishHash(h, out, 32, 0); BCryptDestroyHash(h);
            char x[3]; for (uint8_t b : out) { snprintf(x, sizeof x, "%02x", b); s += x; }
        }
        BCryptCloseAlgorithmProvider(alg, 0);
    }
    return s;
}
bool copy_tree(const std::string& src, const std::string& dst) {
    if (!CreateDirectoryA(dst.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA((src + "/*").c_str(), &fd); if (h == INVALID_HANDLE_VALUE) return true;
    bool ok = true;
    do {
        std::string n = fd.cFileName; if (n == "." || n == "..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ok = copy_tree(src + "/" + n, dst + "/" + n) && ok;
        else ok = CopyFileA((src + "/" + n).c_str(), (dst + "/" + n).c_str(), TRUE) && ok;
    } while (FindNextFileA(h, &fd));
    FindClose(h); return ok;
}

// --- calls into a mod: the mod is known while it runs ---
struct Enter {
    Mod* prev; Mod* prev_any;
    explicit Enter(Mod* m) : prev(t_cur), prev_any(g_cur_any) { t_cur = m; g_cur_any = m; }
    ~Enter() { t_cur = prev; g_cur_any = prev_any; }
};

// --- the API given to the mods (Windows calling convention, like the mods) ---
struct UnitRec { int type, team, local, hero; };
std::unordered_map<int, UnitRec> g_units;   // only the game thread writes and reads it
int g_next_unit = 0;
void api_log(const char* text) { slog("G8 mod %s: %s", t_cur ? t_cur->id.c_str() : "?", text ? text : "(null)"); }
const std::string* setting(const char* key) {
    if (!t_cur || !key) return nullptr;
    auto it = t_cur->settings.find(key); return it == t_cur->settings.end() ? nullptr : &it->second;
}
float api_setting_float(const char* key, float def) {
    const std::string* v = setting(key); if (!v) return def;
    char* e = nullptr; float f = strtof(v->c_str(), &e);
    if (e == v->c_str() || *e || !std::isfinite(f)) { slog("G8 mod %s: setting %s = '%s' is not a number; default %g used", t_cur->id.c_str(), key, v->c_str(), def); return def; }
    return f;
}
int api_setting_int(const char* key, int def) {
    const std::string* v = setting(key); if (!v) return def;
    char* e = nullptr; long n = strtol(v->c_str(), &e, 10);
    if (e == v->c_str() || *e) { slog("G8 mod %s: setting %s = '%s' is not an integer; default %d used", t_cur->id.c_str(), key, v->c_str(), def); return def; }
    return (int)n;
}
int api_unit_info(int id, nm_unit_info* out) {
    if (!out || out->size < (int)(2 * sizeof(int))) return 0;
    auto it = g_units.find(id); if (it == g_units.end()) return 0;
    nm_unit_info u{}; u.size = sizeof u; u.type = it->second.type; u.team = it->second.team; u.is_local = it->second.local; u.is_hero = it->second.hero;
    const int n = out->size < (int)sizeof u ? out->size : (int)sizeof u;
    memcpy((char*)out + sizeof(int), (char*)&u + sizeof(int), n - sizeof(int));   // the mod's own size stays
    return 1;
}
int api_save_value(const char*, char* out, int n) { if (out && n > 0) out[0] = 0; return 0; }   // no keys in version 1
const nm_api g_api = {sizeof(nm_api), NM_API_VERSION, api_log, api_setting_float, api_setting_int, api_unit_info, api_save_value};

// --- hooks (System V, called by the game) ---
uint8_t* B = nullptr;
uint8_t** g_map = nullptr;   // Player::map (D8)
typedef void (SYSV *PFN_void)(void*);
typedef void (SYSV *PFN_bonus)(void*, const void*, const void*, float, int);
PFN_void o_iap = nullptr, o_save = nullptr, o_load = nullptr;
PFN_bonus g_bonus = nullptr;   // CWModel::applyStatBonus 0x11fcea0

struct NdkString { uint8_t b[24]; explicit NdkString(const char* s) { memset(b, 0, sizeof b); size_t n = strlen(s); b[0] = (uint8_t)(n << 1); memcpy(b + 1, s, n); } };   // libc++ short string (n <= 22)
float* vbase(uint8_t* o, int64_t back, int field) { uint8_t* vt = *(uint8_t**)o; return (float*)(o + *(int64_t*)(vt - back) + field); }

bool keep(const Mod& m, const char* what, float before, float after, int id) {
    if (std::isfinite(after) && after >= kMin && after <= kMax) return true;
    slog("G8 mod %s: %s of unit %d = %g discarded (must be finite, %g to %g); %g kept", m.id.c_str(), what, id, after, kMin, kMax, before);
    return false;
}
void SYSV h_after_positioning(void* model) {
    uint8_t* p = (uint8_t*)model; const int id = ++g_next_unit;
    UnitRec r{*(int*)((uint8_t*)vbase(p, 0x18, 8)), *(int*)(p + 0x9c0), 0, p[0x1341] != 0};   // D8: type in the base object, team, hero
    if (g_map && *g_map) r.local = r.team == *(int*)(*g_map + 0xc4);
    g_units[id] = r;
    float hp = 1.0f, dmg = 1.0f;
    for (Mod& m : g_mods) if (m.on && m.on_stats) {
        float h = hp, d = dmg; { Enter e(&m); m.on_stats(id, &h, &d); }
        if (keep(m, "hp", hp, h, id)) hp = h;
        if (keep(m, "dmg", dmg, d, id)) dmg = d;
    }
    // D9: one stat bonus of the game each, order 500 like the cards (added to them); none at 1.0
    if (hp != 1.0f) { NdkString n("nmHealth"), a("health"); g_bonus(model, n.b, a.b, hp - 1.0f, 500); }
    if (dmg != 1.0f) { NdkString n("nmDamage"), a("damage"); g_bonus(model, n.b, a.b, dmg - 1.0f, 500); }
    o_iap(model);
    float wmin = -1, wmax = -1; uint8_t* w = *(uint8_t**)(p + 0xfb8);
    if (w) { wmin = *vbase(w, 0x28, 0x1c); wmax = *vbase(w, 0x28, 0x20); }
    slog("G8 unit %d: type %d team %d local %d hero %d officer %d -> hp x%.3f dmg x%.3f; health %.1f/%.1f, weapon damage %.2f-%.2f",
         id, r.type, r.team, r.local, r.hero, p[0x1342], hp, dmg, *vbase(p, 0x28, 0x14), *vbase(p, 0x28, 0x1c), wmin, wmax);
    for (Mod& m : g_mods) if (m.on && m.on_spawn) { Enter e(&m); m.on_spawn(id); }
}
void SYSV h_save(void* player) {
    for (Mod& m : g_mods) if (m.on && m.on_save) { Enter e(&m); m.on_save(); }
    o_save(player);
}
void SYSV h_load(void* player) {
    o_load(player);
    slog("G8: Player::load returned; mod_on_load");
    for (Mod& m : g_mods) if (m.on && m.on_load) { Enter e(&m); m.on_load(); }
}
void protect_write(uint64_t* slot, uint64_t v) { DWORD old; VirtualProtect(slot, 8, PAGE_READWRITE, &old); *slot = v; VirtualProtect(slot, 8, old, &old); }

}  // namespace

#ifdef G141
std::string g141_sha256(const void* d, size_t n) { return sha256(std::vector<uint8_t>((const uint8_t*)d, (const uint8_t*)d + n)); }
static std::string g141_reason(const G141Man& m, const std::string& lib) {   // why a v2 mod cannot run ("" = it can)
    const bool dll = exists(m.dir + "/mod.dll", false);
    if (!m.bad_type.empty()) return "type '" + m.bad_type + "' is not supported by this loader (assets, shader, code)";
    if (!m.t_assets && !m.t_shader && !m.t_code) return "type is missing (assets, shader, code)";
    if (!m.game.empty() && lib.compare(0, m.game.size(), m.game)) return "it was made for the library " + m.game + ", this one is " + lib;
    if (dll && !m.t_code) return "it has a mod.dll but type does not list code";
    if (!dll && m.t_code) return "mod.dll absent";
    return "";
}
static bool g141_is_on(const std::string& id) {
    for (auto& m : g_mods) if (m.id == id) return m.on;
    for (auto& m : g141_mods()) if (m.id == id) return true;
    return false;
}
#endif

bool mods_active() { for (auto& m : g_mods) if (m.on) return true; return false; }

bool mods_setup(const std::string& ini, const std::vector<uint8_t>& lib, std::string& run_dir) {
    std::vector<std::pair<std::string, std::pair<std::string, std::string>>> kv; std::vector<std::string> bad;
    if (!read_ini(ini, kv, bad)) { slog("G8 mods: %s absent; no mod, no hook", ini.c_str()); return false; }
    for (auto& b : bad) slog("G8 mods: %s: %s ignored (not key = value)", ini.c_str(), b.c_str());
    std::vector<std::string> on;
    for (auto& e : kv) {
        if (e.first != "mods") { slog("G8 mods: %s: [%s] %s ignored (unknown section)", ini.c_str(), e.first.c_str(), e.second.first.c_str()); continue; }
        const std::string& id = e.second.first; const std::string& v = e.second.second;
        if (!valid_id(id)) { slog("G8 mods: '%s' ignored: an id has 1 to 32 lower-case letters, digits or _", id.c_str()); continue; }
        bool dup = false; for (auto& o : on) dup = dup || o == id;
        for (auto& p : kv) if (&p < &e && p.first == "mods" && p.second.first == id) dup = true;
        if (dup) { slog("G8 mods: %s ignored: repeated in %s", id.c_str(), ini.c_str()); continue; }
        if (v == "off") { slog("G8 mods: %s off", id.c_str()); continue; }
        if (v != "on") { slog("G8 mods: %s = '%s' ignored (on or off)", id.c_str(), v.c_str()); continue; }
        on.push_back(id);
    }
    if (on.empty()) { slog("G8 mods: no mod on in %s; no hook", ini.c_str()); return false; }
    const std::string h = sha256(lib);
    if (h != kLibrarySha256) { slog("G8 mods: the library is %s, not %s: the addresses of the hooks are only known for that one; no mod loaded", h.c_str(), kLibrarySha256); return false; }
    std::string base = ini; size_t sl = base.find_last_of("/\\"); base = sl == std::string::npos ? "." : base.substr(0, sl);
    const std::string mods_dir = full(base + "/mods");
#ifdef G141
    std::vector<G141Man> man;
    for (auto& id : on) {   // manifests first: the load order depends on all of them
        const std::string dir = base + "/mods/" + id; G141Ini mk; std::vector<std::string> mb; G141Man x; x.id = id; x.dir = dir;
        if (exists(dir, true) && !(GetFileAttributesA(dir.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) && !exists(dir + "/disabled.txt", false) && read_ini(dir + "/mod.ini", mk, mb)) {
            x = g141_manifest(id, dir, mk);
            if (x.usable && (x.api == 2 ? !g141_reason(x, h).empty() : !exists(dir + "/mod.dll", false))) x.usable = false;   // the loop below says why
        }
        man.push_back(x);
    }
    on = g141_plan(on, man);
    const int max_api = 2;   // manifest version; the functions given to a DLL are still those of version 1
#else
    const int max_api = NM_API_VERSION;
#endif
    for (const std::string& id : on) {
        Mod m; m.id = id; m.dir = base + "/mods/" + id;
        const std::string fd = full(m.dir);
        if (fd.size() <= mods_dir.size() + 1 || _strnicmp(fd.c_str(), (mods_dir + "\\").c_str(), mods_dir.size() + 1)) { slog("G8 mods: %s ignored: %s is outside %s", id.c_str(), fd.c_str(), mods_dir.c_str()); continue; }
        if (!exists(m.dir, true)) { slog("G8 mods: %s ignored: folder %s absent", id.c_str(), m.dir.c_str()); continue; }
        if (GetFileAttributesA(m.dir.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) { slog("G8 mods: %s ignored: the folder is a link (it could lead outside mods/)", id.c_str()); continue; }
        if (exists(m.dir + "/disabled.txt", false)) { slog("G8 mods: %s OFF: it crashed the game before (see %s/disabled.txt); delete that file to turn it on again", id.c_str(), m.dir.c_str()); continue; }
        std::vector<std::pair<std::string, std::pair<std::string, std::string>>> mk; std::vector<std::string> mbad;
        if (!read_ini(m.dir + "/mod.ini", mk, mbad)) { slog("G8 mods: %s ignored: mod.ini absent", id.c_str()); continue; }
        for (auto& b : mbad) slog("G8 mods: %s/mod.ini: %s ignored", id.c_str(), b.c_str());
        std::string mid, api;
        for (auto& e : mk) {
            const std::string& k = e.second.first; const std::string& v = e.second.second;
            if (e.first == "settings") m.settings[k] = v;
            else if (e.first == "mod") {
                if (k == "id") mid = v; else if (k == "name") m.name = v; else if (k == "version") m.version = v; else if (k == "api") api = v;
#ifdef G141
                else if (g141_known_key(k) && std::any_of(man.begin(), man.end(), [&](const G141Man& x) { return x.id == id && x.api == 2; })) {}
#endif
                else slog("G8 mods: %s/mod.ini: unknown key %s ignored", id.c_str(), k.c_str());
            } else slog("G8 mods: %s/mod.ini: [%s] %s ignored (unknown section)", id.c_str(), e.first.c_str(), k.c_str());
        }
        if (mid != id) { slog("G8 mods: %s ignored: mod.ini says id = '%s'", id.c_str(), mid.c_str()); continue; }
        char* end = nullptr; long a = strtol(api.c_str(), &end, 10);
        if (api.empty() || *end || a < 1) { slog("G8 mods: %s ignored: api = '%s' is not a version", id.c_str(), api.c_str()); continue; }
        if (a > max_api) { slog("G8 mods: %s ignored: it needs api %ld, this loader has %d", id.c_str(), a, max_api); continue; }
#ifdef G141
        const G141Man* v2 = nullptr; for (auto& x : man) if (x.id == id && x.api == 2) v2 = &x;
        if (v2) {
            const std::string why = g141_reason(*v2, h); if (!why.empty()) { slog("G14.1 mods: %s ignored: %s", id.c_str(), why.c_str()); continue; }
            if (v2->t_code && v2->save == "shared") slog("G14.1 mods: %s: save = shared is not possible for a mod with a DLL; the separate profile is used", id.c_str());
            else if (!v2->save.empty() && v2->save != "shared" && v2->save != "separate") slog("G14.1 mods: %s: save = '%s' is not supported; the separate profile is used", id.c_str(), v2->save.c_str());
            if (!v2->t_code) { g141_add(*v2); slog("G14.1 mods: %s on ('%s' %s), files only", id.c_str(), v2->name.c_str(), v2->version.c_str()); continue; }
        }
#endif
        const std::string dll = m.dir + "/mod.dll";
        if (!exists(dll, false)) { slog("G8 mods: %s ignored: mod.dll absent", id.c_str()); continue; }
        m.dll = LoadLibraryExA(full(dll).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!m.dll) { slog("G8 mods: %s off: mod.dll does not load (Windows error %lu)", id.c_str(), GetLastError()); continue; }
        IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)((uint8_t*)m.dll + ((IMAGE_DOS_HEADER*)m.dll)->e_lfanew);
        m.lo = (uint64_t)m.dll; m.hi = m.lo + nt->OptionalHeader.SizeOfImage;
        m.set_api = (int (*)(const nm_api*))GetProcAddress(m.dll, "mod_set_api");
        m.init = (void (*)())GetProcAddress(m.dll, "mod_init");
        m.on_stats = (void (*)(int, float*, float*))GetProcAddress(m.dll, "mod_on_unit_stats");
        m.on_spawn = (void (*)(int))GetProcAddress(m.dll, "mod_on_unit_spawn");
        m.on_save = (void (*)())GetProcAddress(m.dll, "mod_on_save");
        m.on_load = (void (*)())GetProcAddress(m.dll, "mod_on_load");
        g_mods.push_back(m);
#ifdef G141
        if (v2) g141_add(*v2);   // a mod with a DLL may also bring files
#endif
    }
    for (Mod& m : g_mods) if (m.set_api) {
        int r; { Enter e(&m); r = m.set_api(&g_api); }
        if (r != 0) { m.on = false; slog("G8 mods: %s off for this session: mod_set_api returned %d", m.id.c_str(), r); }
    }
    for (Mod& m : g_mods) if (m.on)
        slog("G8 mods: %s on ('%s' %s): set_api %d init %d unit_stats %d unit_spawn %d save %d load %d", m.id.c_str(), m.name.c_str(), m.version.c_str(),
             !!m.set_api, !!m.init, !!m.on_stats, !!m.on_spawn, !!m.on_save, !!m.on_load);
#ifdef G141
    for (bool again = true; again;) {   // a DLL that did not load takes with it the mods that require it
        again = false;
        for (Mod& m : g_mods) if (!m.on) g141_drop(m.id);
        for (auto& x : man) if (x.usable && g141_is_on(x.id)) for (auto& r : x.needs) if (!g141_is_on(r.first)) {
            slog("G14.1 mods: %s OFF: it requires %s, which did not load", x.id.c_str(), r.first.c_str());
            for (Mod& m : g_mods) if (m.id == x.id) m.on = false;
            g141_drop(x.id); again = true; break;
        }
    }
    if (!mods_active() && !g141_mods().empty() && !g141_separate_profile()) { slog("G14.1 mods: only files, no DLL: the normal profile %s is used and no hook is installed", run_dir.c_str()); return false; }
    if (!mods_active() && g141_mods().empty())
#else
    if (!mods_active())
#endif
    { slog("G8 mods: no mod on after loading; no hook, profile %s", run_dir.c_str()); return false; }
    // D1: with a mod on, the game uses its own copy of the profile; the original folder is only read, the first time
    const std::string dst = run_dir + "-mods";
    if (!exists(dst, true)) {
        const std::string tmp = dst + ".tmp";
        if (exists(tmp, true)) { slog("G8 mods: %s exists (an interrupted copy); delete it. Mods off, profile %s", tmp.c_str(), run_dir.c_str()); for (auto& m : g_mods) m.on = false;
#ifdef G141
            g141_mods().clear();
#endif
            return false; }
        if (!copy_tree(run_dir, tmp) || !MoveFileA(tmp.c_str(), dst.c_str())) { slog("G8 mods: copy of %s to %s failed; mods off", run_dir.c_str(), dst.c_str()); for (auto& m : g_mods) m.on = false;
#ifdef G141
            g141_mods().clear();
#endif
            return false; }
        slog("G8 mods: profile %s copied to %s (first time)", run_dir.c_str(), dst.c_str());
    }
    slog("G8 mods: profile in use %s (%s is not opened)", dst.c_str(), run_dir.c_str());
    run_dir = dst;
    return true;
}

void mods_init() {
    for (Mod& m : g_mods) if (m.on && m.init) { slog("G8 mods: mod_init of %s", m.id.c_str()); Enter e(&m); m.init(); }
}

void mods_install(uint8_t* base, uint64_t img, uint64_t (*find)(const char*)) {
    if (!mods_active()) return;
    B = base;
    const uint64_t iap = find("_ZN7CWModel20initAfterPositioningEv"), save = find("_ZN10GamePlayer4saveEv"), load = find("_ZN6Player4loadEv");
    const uint64_t bonus = find("_ZN7CWModel14applyStatBonusERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEES8_fi");
    g_map = (uint8_t**)find("_ZN6Player3mapE");
    const bool known = iap == (uint64_t)B + 0x11fdda0 && save == (uint64_t)B + 0x11049a0 && load == (uint64_t)B + 0xf37580 && bonus == (uint64_t)B + 0x11fcea0 && g_map;
    static const uint64_t kIap[5] = {0x1633f50, 0x1635d18, 0x1698208, 0x1699f88, 0x16a6760};
    bool slots = img > 0x16ee658;
    for (uint64_t o : kIap) slots = slots && *(uint64_t*)(B + o) == iap;
    slots = slots && *(uint64_t*)(B + 0x15bf9a0) == load;
    if (!known || !slots) { slog("G8 mods: the hook points do not match (symbols %d, slots %d); mods off", known, slots); for (auto& m : g_mods) m.on = false; return; }
    g_bonus = (PFN_bonus)bonus;
    o_iap = (PFN_void)iap; for (uint64_t o : kIap) protect_write((uint64_t*)(B + o), (uint64_t)&h_after_positioning);
    o_load = (PFN_void)load; protect_write((uint64_t*)(B + 0x15bf9a0), (uint64_t)&h_load);
    uint64_t* got = (uint64_t*)(B + 0x16ee650);   // D11: GOT slot of the GamePlayer::save PLT stub (Player::save calls it)
    o_save = (PFN_void)*got; protect_write(got, (uint64_t)&h_save);
    slog("G8 mods: hooks installed: initAfterPositioning (5 vtable slots), Player::load (vtable 0x15bf9a0), GamePlayer::save (GOT 0x16ee650, chained before %s)",
         *(uint64_t*)&o_save == save ? "the original" : "the G7.13 level detail hook");
}

bool mods_crash(uint64_t rip) {
#ifdef G141
    { static bool once = false; if (!once) { once = true; g141_crash_note(); } }
#endif
    Mod* m = g_cur_any;
    if (!m) for (Mod& x : g_mods) if (rip >= x.lo && rip < x.hi) m = &x;
    if (!m) return false;
    slog("G8 MOD CRASH: the fault is in mod %s (%s); it will be off at the next start", m->id.c_str(), rip >= m->lo && rip < m->hi ? "inside its DLL" : "during a call to it");
    FILE* f = fopen((m->dir + "/disabled.txt").c_str(), "wb");
    if (f) { fprintf(f, "The game crashed in this mod. Delete this file to turn the mod on again.\r\n"); fclose(f); }
    return true;
}
