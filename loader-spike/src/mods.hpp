// G8.2 mod base: run/mods.ini, run/mods/<id>/{mod.ini, mod.dll}. See G8_1_MOD_DESIGN.md and G8_2_IMPLEMENTATION_REPORT.md.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Reads mods.ini, checks the library hash, validates and loads each mod listed "on", calls mod_set_api.
// With at least one mod loaded, run_dir becomes run_dir + "-mods" (copied from run_dir the first time).
// mods.ini absent or empty, or no mod loaded: nothing changes and false is returned.
bool mods_setup(const std::string& mods_ini, const std::vector<uint8_t>& library_file, std::string& run_dir);
bool mods_active();
// mod_init of each mod (start thread, after the static constructors, before any game thread exists).
void mods_init();
// Hooks (memory only): CWModel::initAfterPositioning in the 5 vtable slots, GamePlayer::save through the GOT slot
// of its PLT stub (0x16ee650, chained with whatever is there), Player::load in the Player vtable (0x15bf9a0).
void mods_install(uint8_t* base, uint64_t image_size, uint64_t (*find)(const char*));
// From the crash handler: true when the fault belongs to a mod (its name is logged and disabled.txt written).
bool mods_crash(uint64_t rip);
