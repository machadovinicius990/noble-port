/* Noblemen loader - mod API, version 1 (G8).
 *
 * A mod is a Windows DLL in run/mods/<id>/mod.dll, listed in run/mods.ini. Every function below is optional.
 * The loader calls them on the game thread, except mod_set_api and mod_init (see below). Compile with MSVC, GCC
 * or Clang: the loader converts between the game's calling convention and the normal Windows one.
 *
 * The API only reads. There is no way to write to the save, and nothing about purchases, premium currency,
 * advertisements or network. A DLL runs inside the game process: install only mods you trust.
 */
#ifndef NOBLEMEN_MOD_H
#define NOBLEMEN_MOD_H

#ifdef __cplusplus
extern "C" {
#endif

#define NM_API_VERSION 1

typedef struct {
    int size;      /* sizeof(nm_unit_info): filled by the mod before the call */
    int type;      /* unit type: 1000..1066, or 18000 for an officer */
    int team;
    int is_local;  /* 1 = team of the player */
    int is_hero;   /* 1 = the hero of the player or of the enemy */
} nm_unit_info;

typedef struct {
    int size, version;                                      /* grows only at the end */
    void  (*log)(const char* text);                         /* one line in the loader log, prefixed with the mod id */
    float (*setting_float)(const char* key, float def);     /* [settings] of this mod's mod.ini */
    int   (*setting_int)(const char* key, int def);
    int   (*unit_info)(int unit_id, nm_unit_info* out);     /* 1 = filled, 0 = unknown unit */
    int   (*save_value)(const char* key, char* out, int n); /* read only; no keys in version 1: always 0 */
} nm_api;

#if defined(_WIN32)
#define NM_EXPORT __declspec(dllexport)
#else
#define NM_EXPORT
#endif

/* Called first, before mod_init. Return 0 to accept; any other value turns this mod off for the session.
 * The pointer stays valid until the game closes. */
NM_EXPORT int  mod_set_api(const nm_api* api);

/* Called once at start, after the game's static constructors and before the game itself starts.
 * At that moment the game thread does not exist yet: nothing of the game can be read. */
NM_EXPORT void mod_init(void);

/* A unit is being created for a battle (its stats are ready, its health is not set yet).
 * hp and dmg are multipliers, 1.0 at the first mod: multiply them. Each mod's result must stay finite and within
 * 0.1 .. 10, or it is discarded with a warning. The loader then adds (value - 1) as one stat bonus of the game,
 * at the same order as the game's cards: with a +20% card active, x2.0 gives x2.2. */
NM_EXPORT void mod_on_unit_stats(int unit_id, float* hp, float* dmg);

/* The same unit after the game finished setting it up. */
NM_EXPORT void mod_on_unit_spawn(int unit_id);

/* Before the game writes the player profile, and after it read it. */
NM_EXPORT void mod_on_save(void);
NM_EXPORT void mod_on_load(void);

/* unit_id: a number given by the loader to each unit created; never reused in a session; never a pointer. */

#ifdef __cplusplus
}
#endif
#endif
