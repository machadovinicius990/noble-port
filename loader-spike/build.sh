#!/usr/bin/env bash
# Builds the loader spike (G2 to G6.9 + frame wait G7.1c + 60 fps G7.3 + graphics.ini G7.7 + depth copy, SHADOWS and start_quality G7.11, mod base G8.2) with the llvm-mingw toolchain already used by the project.
set -e
cd "$(dirname "$0")"
CXX=/e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-clang++
ASTC=../host/dependencies/astc-encoder-5.4.0/Source
mkdir -p build/astc
# astcenc library (read-only source tree), compiled once
for f in $ASTC/astcenc_*.cpp; do
  o=build/astc/$(basename "${f%.cpp}").o
  [ -f "$o" ] || $CXX -std=c++17 -O2 -DASTCENC_SSE=41 -DASTCENC_AVX=0 -DASTCENC_POPCNT=1 -DASTCENC_F16C=0 -DASTCENC_NEON=0 \
                 -msse4.1 -mpopcnt -I$ASTC -c "$f" -o "$o"
done
# G9.3a: OUT=g9diag adds the tutorial darkening diagnostic (src/g9diag.cpp, -DG9DIAG); other builds unchanged
EXTRA=""; [ "${OUT:-}" = g9diag ] && EXTRA="-DG9DIAG src/g9diag.cpp"
# G9.3d: OUT=g9text adds the PC wording of the tutorial texts (src/g9text.cpp, -DG9TEXT); other builds unchanged
[ "${OUT:-}" = g9text ] && EXTRA="-DG9TEXT src/g9text.cpp"
# G9.3e: OUT=g93e = g9text + orphan circles hidden, step 97 off in the PC mode, ammo by keyboard (src/g93e.cpp, -DG93E)
[ "${OUT:-}" = g93e ] && EXTRA="-DG9TEXT -DG93E src/g9text.cpp src/g93e.cpp"
# G9.3f: OUT=g93f = g93e + key labels on the HUD ammo button and the AmmoWindow cards, 2/76 key hint (src/g93f.cpp, -DG93F)
[ "${OUT:-}" = g93f ] && EXTRA="-DG9TEXT -DG93E -DG93F src/g9text.cpp src/g93e.cpp src/g93f.cpp"
# G10.1: OUT=g101 = g93f + window and lifecycle finish (-DG101): title, neutral icon and DPI manifest (res/), borderless (Alt+Enter),
# window.ini, fixed game surface stretched to the window, minimize -> Android background, pause on focus loss, crash message, no 20 s limit
if [ "${OUT:-}" = g101 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g101res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 src/g9text.cpp src/g93e.cpp src/g93f.cpp build/g101res.o"
fi
# G10.1.1: OUT=g1011 = g101 + no use of HUD pointers of a destroyed Controls (Controls::~Controls hook, generation checks,
# guarded reads) (-DG1011); crash-01 fix
if [ "${OUT:-}" = g1011 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g1011res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 src/g9text.cpp src/g93e.cpp src/g93f.cpp build/g1011res.o"
fi
# G9.4a: OUT=g94 = g1011 + video ads removed (-DG94, src/g94.cpp): video -> original completion, startup offer off, Free Gold hidden
if [ "${OUT:-}" = g94 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g94res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp build/g94res.o"
fi
# G9.4b: OUT=g94b = g94 + ad texts (approved table) + limits: tech points video 1 per battle, war shop recycle 1 per hour (-DG94B)
if [ "${OUT:-}" = g94b ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g94bres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp build/g94bres.o"
fi
# G9.4c: OUT=g94c = g94b + video ad icon shown as the original treasure chest (-DG94C, TextureManager::addTextureId hook)
if [ "${OUT:-}" = g94c ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g94cres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp build/g94cres.o"
fi
# G9.4d: OUT=g94d = g94c + Esc closes the battle pause (device Back via originOnBackBtn while the pause window is open) (-DG94D)
if [ "${OUT:-}" = g94d ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g94dres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp build/g94dres.o"
fi
# G9.4e: OUT=g94e = g94d + video ad icon as a gift box (new art, adaptation; src/g94e_icons.h from res/g94e/), chest fallback (-DG94E)
if [ "${OUT:-}" = g94e ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g94eres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp build/g94eres.o"
fi
# G9.1: OUT=g91 = g94e + fast open (-DG91, src/g91.cpp): the 15 s Firebase wait on the title screen is skipped (memory only);
# run/startup.ini [startup] fast_open = on/off (default on, read only if present). G9.4e texture diagnostics only with -DG94E_DIAG.
if [ "${OUT:-}" = g91 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g91res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp build/g91res.o"
fi
# G9.1c: OUT=g91b = g91 + H1 (Google Play authentication: immediate timeout) and H2 (no boot-up ad minimum), same fast_open key (-DG91B)
if [ "${OUT:-}" = g91b ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g91bres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp build/g91bres.o"
fi
# G9.2: OUT=g92 = g91b + store answer without Google Play billing (-DG92, src/shims.cpp): after each requestProducts the
# fake Java sends originOnRequestedProductsInfoChanged(false) once, as the original Java does without the billing service
if [ "${OUT:-}" = g92 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g92res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp build/g92res.o"
fi
# G9.2b: OUT=g92b = g91b + GOLD tab and gold "+" removed, not enough gold -> game's "You can't afford it." (-DG92B, src/g92b.cpp)
if [ "${OUT:-}" = g92b ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g92bres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp build/g92bres.o"
fi
# G9.2c: OUT=g92c = g92b + SPECIAL OFFERS tab (category 2) removed, requests for 2 -> 3 (BATTLE PACKS); key renamed to
# hide_real_money_tabs (-DG92C, src/g92b.cpp)
if [ "${OUT:-}" = g92c ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g92cres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp build/g92cres.o"
fi
# G9.5 phase 1: OUT=g95probe = g92c + mouse wheel probe (-DG95, src/g95.cpp); test build, not for acceptance
if [ "${OUT:-}" = g95probe ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g95proberes.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp build/g95proberes.o"
fi
# G9.5 phase 2: OUT=g95 = g92c + mouse wheel (option A) + menu keys (option D), run/startup.ini [scroll] (-DG95 -DG95B)
if [ "${OUT:-}" = g95 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g95res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp build/g95res.o"
fi
# G9.6: OUT=g96 = g95 + controls.ini validation, Ctrl+Shift+F9 reload, Ctrl+Shift+F11 open in Notepad, Ctrl+Shift+F12 restore (-DG96)
if [ "${OUT:-}" = g96 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g96res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp build/g96res.o"
fi
# G9.6c probe: OUT=g96cprobe = g96 + one row in the game's Options > CONTROLS, tap logged (-DG96C, src/g96c.cpp); test build
if [ "${OUT:-}" = g96cprobe ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g96cproberes.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96C src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96c.cpp build/g96cproberes.o"
fi
# G9.6d step 1: OUT=g96d1 = g96 + 'PC controls | Edit' row in Options > CONTROLS, tap logged only (-DG96D, src/g96d.cpp)
if [ "${OUT:-}" = g96d1 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g96d1res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp build/g96d1res.o"
fi
# G9.6d step 2: OUT=g96d2 = g96d1 + new CONTROLS order (PC row on top, AUTO ATTACK/AIM at the end, not in battle) + read-only panel (-DG96D2)
if [ "${OUT:-}" = g96d2 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g96d2res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp build/g96d2res.o"
fi
# G9.6d step 3a: OUT=g96d3a = g96d2 + read-only panel in the new layout (approved provisional textures, KEY 2 column, route B) (-DG96D3A)
if [ "${OUT:-}" = g96d3a ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g96d3ares.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp build/g96d3ares.o"
fi
# G9.6d step 3b: OUT=g96d3b = g96d3a + pending table, key/mouse capture, Backspace, conflict, right-click default, DEFAULT ALL; no disk write (-DG96D3B)
if [ "${OUT:-}" = g96d3b ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g96d3bres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp build/g96d3bres.o"
fi
# G9.6d step 3c: OUT=g96d3c = g96d3b + APPLY (validation, numbered .bak, save controls.ini, reload), CANCEL, Esc discard warning (-DG96D3C)
if [ "${OUT:-}" = g96d3c ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g96d3cres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp build/g96d3cres.o"
fi
# G9.8: OUT=g98 = g96d3c + Pause -> OptionsWindow directly + battle RETREAT button (-DG98, src/g98.cpp)
if [ "${OUT:-}" = g98 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g98res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp build/g98res.o"
fi
# G9.9: OUT=g99 = g98 + OptionsWindow Kroma Studio reskin using 4 provisional textures (-DG99, src/g99.cpp)
if [ "${OUT:-}" = g99 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g99res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp build/g99res.o"
fi
# G9.9b: OUT=g99b = g99 + Q/E tab switching + themed tabs (GAME/CONTROLS/GRAPHICS/OTHER) + redundant mobile/cloud options removed (-DG99B)
if [ "${OUT:-}" = g99b ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g99bres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp build/g99bres.o"
fi
# G9.9c: OUT=g99c = g99b + SOUND VOLUME & MUSIC VOLUME sliders in GAME tab (bound to SoundManager::globalSoundVolume/globalStreamVolume, saved in startup.ini [audio]) (-DG99C)
if [ "${OUT:-}" = g99c ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g99cres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp build/g99cres.o"
fi
# G9.9d: OUT=g99d = g99c + AIM SENSITIVITY slider in CONTROLS tab (0.10..1.00 ADS multiplier, saved in startup.ini [controls]) (-DG99D)
if [ "${OUT:-}" = g99d ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g99dres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp build/g99dres.o"
fi
# G9.9f: OUT=g99f = g99d + Director Mode Part 1 (free camera + pause + HUD hide + FOV + native slow-mo, battle only) (-DG99F, src/g99f_director.cpp)
if [ "${OUT:-}" = g99f ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g99fres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp build/g99fres.o"
fi
# G9.9g: OUT=g99g = g99f + PC CONTROLS in battle Options + wheel scroll in battle Options + OptionsList parchment clip fix + toggleable Director HUD (H) (-DG99G)
if [ "${OUT:-}" = g99g ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g99gres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp build/g99gres.o"
fi
# G9.9i: OUT=g99i = g99g with Director Mode slow-mo (V) disabled by default (post-production only; free cam, real pause, HUD H, FOV intact) (-DG99I)
if [ "${OUT:-}" = g99i ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g99ires.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp build/g99ires.o"
fi
# G9.9j: OUT=g99j = g99i + Director Mode keys remappable in PC CONTROLS ("DIRECTOR MODE" section, controls.ini [director], live reload, dynamic H HUD) (-DG99J)
if [ "${OUT:-}" = g99j ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g99jres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp build/g99jres.o"
fi
# G9.9k: OUT=g99k = g99j + Director HUD visible by default + Orbit/Follow target camera (revalidated every frame, smooth ease, 5 new remappable keys) (-DG99K)
if [ "${OUT:-}" = g99k ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g99kres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp build/g99kres.o"
fi
# G10.3a: OUT=g103a = g99k + OpenSL ES core + float32 mixer + miniaudio (WASAPI+null) backend + --audio-wav/--audio-null (-DG103A, src/audio_opensl.cpp)
if [ "${OUT:-}" = g103a ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g103ares.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp build/g103ares.o"
fi
# G10.3b: OUT=g103b = g103a + 8ms gain ramp + 64-voice eviction + --audio-stems + per-voice battle telemetry (3D/pitch/loops/latency) (-DG103B)
if [ "${OUT:-}" = g103b ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g103bres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp build/g103bres.o"
fi
# G10.4a: OUT=g104a = g103b + uniform UI scale k=min(kx,ky) and horizontal centering for Options and PC CONTROLS outside 16:9 (-DG104A)
if [ "${OUT:-}" = g104a ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g104ares.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp build/g104ares.o"
fi
# G10.4b: OUT=g104b = g104a + monitor-appropriate default window, startup.ini [window] persistence, and native-resolution Alt+Enter surface resize (-DG104B)
if [ "${OUT:-}" = g104b ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g104bres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp build/g104bres.o"
fi
# G10.4c: OUT=g104c = g104b + GRAPHICS tab DISPLAY MODE / WINDOW SIZE / APPLY DISPLAY selector + 10s Keep/Revert confirmation modal (-DG104C)
if [ "${OUT:-}" = g104c ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g104cres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp build/g104cres.o"
fi
# G11.1: OUT=g111 = g104c + Tactical Mode PC camera (WASD pan, wheel zoom) and essential shortcuts (Space pause, Z speed, ,/. squad cycle) (-DG111, src/g111_tactical.cpp)
if [ "${OUT:-}" = g111 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g111res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp build/g111res.o"
fi
# G11.1c: OUT=g111c_diag = g111 + heap/GL leak diagnostic tracker (-DG111C_DIAG, src/g111c_diag.cpp); diagnostic build only
if [ "${OUT:-}" = g111c_diag ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g111cdiagres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111C_DIAG src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g111c_diag.cpp build/g111cdiagres.o -lpsapi"
fi
# G11.1d: OUT=g111d = g111 + in-memory 1-byte CullMode fix (1->2 at 0x10bcc35 in Game3DEnvironment::clearGroundProps(false), gated on 51ab41be SHA-256 + opcode check) (-DG111D)
if [ "${OUT:-}" = g111d ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g111dres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp build/g111dres.o"
fi
# G12.1: OUT=g121 = g111d + save hardening (-DG121, src/g121_saves.cpp): Base64/zlib/Adler32 validation, 5 rotating backups, preflight recovery, pre-overwrite guard
if [ "${OUT:-}" = g121 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g121res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp build/g121res.o"
fi
# G12.2: OUT=g122 = g121 + strategic map End Turn shortcut (-DG122, src/g122_strategic.cpp)
if [ "${OUT:-}" = g122 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g122res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp build/g122res.o"
fi
# G12.2b: OUT=g122b = g122 with the turn guard, attack phase label and [strategic] kept on APPLY fixed; OUT=g122b_pt = test only, device language pt (-DG122, src/g122_strategic.cpp)
if [ "${OUT:-}" = g122b ] || [ "${OUT:-}" = g122b_pt ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g122bres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp build/g122bres.o"
  [ "$OUT" = g122b_pt ] && EXTRA="-DG122_TESTLANG $EXTRA"
fi
# G12.2c: OUT=g122c = g122b + WASD pan and Esc -> Options on the Hub/strategic map, no key on "Enemy Turn" (-DG122C); OUT=g122c_pt = test only, device language pt
if [ "${OUT:-}" = g122c ] || [ "${OUT:-}" = g122c_pt ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g122cres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp build/g122cres.o"
  [ "$OUT" = g122c_pt ] && EXTRA="-DG122_TESTLANG $EXTRA"
fi
# G10.4d: OUT=g104d = g122c + --monitor N (INTERNAL test tool, this run only; leave -DG104D_DEV out of a distribution build) (-DG104D -DG104D_DEV)
if [ "${OUT:-}" = g104d ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g104dres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp build/g104dres.o"
fi
# G14.1: OUT=g141 = g122c + mods made of files through a virtual patch.obb, manifest v2 (-DG141, src/g141_assets.cpp). Keeps the internal --monitor N of G10.4d (-DG104D_DEV: leave it out of a distribution build)
if [ "${OUT:-}" = g141 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g141res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG141 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g141_assets.cpp build/g141res.o"
fi
# G15.2: OUT=g152 = g104d + TRAILER BUILD: profiles/trailer only, Skirmish scene from trailer_battle.ini (-DG15_TRAILER, src/g152_trailer.cpp). Never in a normal or distribution build
if [ "${OUT:-}" = g152 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g152res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG15_TRAILER src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g152_trailer.cpp build/g152res.o"
fi
# G16.1: OUT=g161 = normal build: G14.1 + shield keys and labels, TELEPORT name (-DG161)
if [ "${OUT:-}" = g161 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g161res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG141 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g141_assets.cpp build/g161res.o"
fi
# G16.1: OUT=g161t = the same on the TRAILER BUILD G15.2 (profiles/trailer only)
if [ "${OUT:-}" = g161t ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g161tres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG15_TRAILER src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g152_trailer.cpp build/g161tres.o"
fi
# G15.6a: OUT=g156a = g161t + scene picker opened by SKIRMISH (-DG156A, only with -DG15_TRAILER; src/g156_picker.inc)
if [ "${OUT:-}" = g156a ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g156ares.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG156A -DG15_TRAILER src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g152_trailer.cpp build/g156ares.o"
fi
# G15.7: OUT=g161b = normal build g161 + HUD key lookup cache (-DG157, src/g93f.cpp)
if [ "${OUT:-}" = g161b ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g161bres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG157 -DG141 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g141_assets.cpp build/g161bres.o"
fi
# G15.7: OUT=g156b = trailer build g156a + HUD key lookup cache (-DG157, src/g93f.cpp)
if [ "${OUT:-}" = g156b ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g156bres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG157 -DG156A -DG15_TRAILER src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g152_trailer.cpp build/g156bres.o"
fi
# G15.8a: OUT=g158a = g156b + troops of each side from trailer_battle.ini, soldiers/fps log (-DG158, only with -DG15_TRAILER; src/g158_troops.inc)
if [ "${OUT:-}" = g158a ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g158ares.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG157 -DG156A -DG158 -DG15_TRAILER src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g152_trailer.cpp build/g158ares.o"
fi
# G15.8b: OUT=g158b = g158a + TROOPS page in the scene picker (-DG158B, only with -DG15_TRAILER; src/g158b_page.inc)
if [ "${OUT:-}" = g158b ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g158bres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG157 -DG156A -DG158 -DG158B -DG15_TRAILER src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g152_trailer.cpp build/g158bres.o"
fi
# G17.1: OUT=g171 = g158b + machinima probe: one actor without AI, F6 and BACKSPACE (-DG171, only with -DG15_TRAILER; src/g171_scene.cpp)
if [ "${OUT:-}" = g171 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g171res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG157 -DG156A -DG158 -DG158B -DG171 -DG15_TRAILER src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g152_trailer.cpp src/g171_scene.cpp build/g171res.o -lpsapi"
fi
# G17.2: OUT=g172 = g171 with several squads as actors and a script file (-DG172; src/g172_scene.cpp takes the place of src/g171_scene.cpp)
if [ "${OUT:-}" = g172 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g172res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG157 -DG156A -DG158 -DG158B -DG171 -DG172 -DG15_TRAILER src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g152_trailer.cpp src/g172_scene.cpp build/g172res.o -lpsapi"
fi
# G17.3: OUT=g173 = g172 with machinima buttons, no AI on either side and probes (-DG173; src/g173_scene.cpp takes the place of src/g172_scene.cpp)
if [ "${OUT:-}" = g173 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g173res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG157 -DG156A -DG158 -DG158B -DG171 -DG172 -DG173 -DG15_TRAILER src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g152_trailer.cpp src/g173_scene.cpp build/g173res.o -lpsapi"
fi
# G17.3c: OUT=g173c = g173 + markers, lines, F7/F9, START runs the Director pause (-DG173C; src/g173c_scene.cpp takes the place of src/g173_scene.cpp)
if [ "${OUT:-}" = g173c ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g173cres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG157 -DG156A -DG158 -DG158B -DG171 -DG172 -DG173 -DG173C -DG15_TRAILER src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g152_trailer.cpp src/g173c_scene.cpp build/g173cres.o -lpsapi"
fi
# G17.4: OUT=g174 = g173c + markers placed in the frame drawn, H hides everything, timeline (-DG174; src/g174_scene.cpp takes the place of src/g173c_scene.cpp)
if [ "${OUT:-}" = g174 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g174res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG157 -DG156A -DG158 -DG158B -DG171 -DG172 -DG173 -DG173C -DG174 -DG15_TRAILER src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g152_trailer.cpp src/g174_scene.cpp build/g174res.o -lpsapi"
fi
# G17.5: OUT=g175 = g174 + MACHINIMA mode with no AI, recording and free navigation in time (-DG175; src/g175_scene.cpp takes the place of src/g174_scene.cpp)
if [ "${OUT:-}" = g175 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g175res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG157 -DG156A -DG158 -DG158B -DG171 -DG172 -DG173 -DG173C -DG174 -DG175 -DG15_TRAILER src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g152_trailer.cpp src/g175_scene.cpp build/g175res.o -lpsapi"
fi
# G17.5b: OUT=g175b = g175 + MACHINIMA with any army: no AI from the first frame, the script never refuses the scene, warnings on screen (-DG175B; src/g175b_scene.cpp takes the place of src/g175_scene.cpp)
if [ "${OUT:-}" = g175b ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g175bres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG157 -DG156A -DG158 -DG158B -DG171 -DG172 -DG173 -DG173C -DG174 -DG175 -DG175B -DG15_TRAILER src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g152_trailer.cpp src/g175b_scene.cpp build/g175bres.o -lpsapi"
fi
# G17.6: OUT=g176 = g175b + CORRE with the run clip, staged fire with no damage, ATIRAR button (-DG176; src/g176_scene.cpp takes the place of src/g175b_scene.cpp)
if [ "${OUT:-}" = g176 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g176res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG157 -DG156A -DG158 -DG158B -DG171 -DG172 -DG173 -DG173C -DG174 -DG175 -DG175B -DG176 -DG15_TRAILER src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g152_trailer.cpp src/g176_scene.cpp build/g176res.o -lpsapi"
fi
# G17.8b: OUT=g178 = g176 + the Nobleman FREE in MACHINIMA (F5 / HEROI button), sound probe (-DG178; src/g178_scene.cpp takes the place of src/g176_scene.cpp)
if [ "${OUT:-}" = g178 ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g178res.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG157 -DG156A -DG158 -DG158B -DG171 -DG172 -DG173 -DG173C -DG174 -DG175 -DG175B -DG176 -DG178 -DG15_TRAILER src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g152_trailer.cpp src/g178_scene.cpp build/g178res.o -lpsapi"
fi
# G13.2a: OUT=g132a = normal build g161b + load liborigingame.so directly from split_config.x86_64.apk in memory (loose .so override) + v1.04.10 version/hash check (-DG132A, src/g132a_apk_so.cpp)
if [ "${OUT:-}" = g132a ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g132ares.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG157 -DG141 -DG132A src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g141_assets.cpp src/g132a_apk_so.cpp build/g132ares.o"
fi
# G13.2b: OUT=g132b = g132a + "PUT GAME FILES HERE", --game-dir, removal of hardcoded dev/Steam fallbacks, and single unified missing-files / version MessageBox (-DG132A -DG132B)
if [ "${OUT:-}" = g132b ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/g132bres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG104D_DEV -DG161 -DG157 -DG141 -DG132A -DG132B src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g141_assets.cpp src/g132a_apk_so.cpp build/g132bres.o"
fi
# G13.6: OUT=release = distribution build (no -DG104D_DEV, no -DG15_TRAILER, version in window title)
if [ "${OUT:-}" = release ]; then
  /e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-windres -I res res/g101.rc -O coff -o build/releaseres.o
  EXTRA="-DG9TEXT -DG93E -DG93F -DG101 -DG1011 -DG94 -DG94B -DG94C -DG94D -DG94E -DG91 -DG91B -DG92B -DG92C -DG95 -DG95B -DG96 -DG96D -DG96D2 -DG96D3A -DG96D3B -DG96D3C -DG98 -DG99 -DG99B -DG99C -DG99D -DG99F -DG99G -DG99I -DG99J -DG99K -DG103A -DG103B -DG104A -DG104B -DG104C -DG111 -DG111D -DG121 -DG122 -DG122C -DG104D -DG161 -DG157 -DG141 -DG132A -DG132B -DNM_VERSION=0.1.0-rc1 src/g9text.cpp src/g93e.cpp src/g93f.cpp src/g94.cpp src/g91.cpp src/g92b.cpp src/g95.cpp src/g96d.cpp src/g98.cpp src/g99.cpp src/g99f_director.cpp src/audio_opensl.cpp src/g111_tactical.cpp src/g121_saves.cpp src/g122_strategic.cpp src/g141_assets.cpp src/g132a_apk_so.cpp build/releaseres.o"
  OUT_EXE=NoblePort.exe
fi
OUT_EXE=${OUT_EXE:-${OUT:-g82loader}.exe}
$CXX -std=c++20 -O1 -g -Wall -Wno-unused-function -static -I$ASTC -o build/$OUT_EXE \
     src/loader.cpp src/shims.cpp src/platform.cpp src/mods.cpp src/sysv_asm.S $EXTRA build/astc/*.o -lgdi32 -luser32 -lwinmm -lbcrypt
sha256sum build/$OUT_EXE
