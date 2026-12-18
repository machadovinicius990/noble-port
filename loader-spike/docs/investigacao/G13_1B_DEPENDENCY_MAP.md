# G13.1b — Mapa de dependências do `loader-spike` (somente leitura)

Data: 2026-12-16. Só leitura (`Select-String`, `Get-ChildItem`, leitura de cabeçalho PE por script temporário, depois apagado). Nada alterado além deste relatório e do registro no `AGENTS.md`. Sem build, jogo, commit, push ou upload. `E:\noble_portable` continua ausente. Rótulos: **C** confirmado, **I** inferido, **ND** não determinado.

> **Aviso (honestidade):** para checar o compilador listei os nomes das pastas de `E:\downloads` (a exceção RA-01 autorizava só o compilador e o CMake como binários) e os nomes de `E:\Project noble`. Não abri nem li nenhum arquivo de lá além de `LICENSE.TXT` do llvm-mingw (primeiras linhas). A listagem mostra, entre outras, `ghidra_12.1.4_PUBLIC`, `SDL2-2.32.10`, `re-tools`, `jdk-21`. Nenhuma delas é usada pelo `build.sh` (C).

## Resumo

- **C** O código-fonte do `loader-spike` **não inclui nada de fora**: só `../include/miniaudio.h` e `../include/noblemen_mod.h` (ambos em `loader-spike/include`) e `astcenc.h`, que vem do `host/` pelo `-I` do `build.sh`.
- **C** Do `host/` o loader usa **somente o astc-encoder 5.4.0** (22 `.cpp` + cabeçalhos).
- **C** O `.exe` é estático, importa só DLLs do Windows (nenhuma instalação extra em Windows 10 ou 11).
- **C** Em tempo de execução precisa de 3 coisas de terceiros que o usuário fornece: `liborigingame.so`, os dois APKs de dados e uma pasta `angle/`.
- **C** Os caminhos fixos que quebram numa máquina alheia são só 5: `loader.cpp:1423, 1430, 1587, 1588` e `tools/nm_shader_patch.py:8, 27`; no `build.sh`, o compilador em `/e/downloads/...`.

## 1. Código-fonte (`src/`, `include/`)

| Arquivo:linha | O que é | Estado |
|---|---|---|
| `audio_opensl.cpp:33` `#include "../include/miniaudio.h"` | miniaudio 0.11.26 (4,2 MB), dentro do próprio `loader-spike/include` | C, interno |
| `mods.cpp:15` `#include "../include/noblemen_mod.h"` | API de mods, própria | C, interno |
| `platform.cpp:23` `#include "astcenc.h"` | astc-encoder; achado pelo `-I../host/dependencies/astc-encoder-5.4.0/Source` | **C, externo (host/)** |
| `loader.cpp:1423` | `assets/liborigingame.so`, senão `E:/Project noble/analysys/x86_64/liborigingame.so` | C, caminho fixo |
| `loader.cpp:1430` | `angle/libEGL.dll`, senão `C:/Program Files (x86)/Steam/bin/cef/cef.win64` | C, caminho fixo |
| `loader.cpp:1587-1588` | APKs em `assets/`, senão `E:/Project noble/split_assets_{main,patch}.config.astc.apk` | C, caminho fixo |
| `mods.cpp:275` | `LoadLibraryExA` da DLL de cada mod | C, dinâmico |
| `platform.cpp:2673-2676` | `LoadLibraryExA` de `libEGL.dll` e `libGLESv2.dll` | C, dinâmico |

Não há `#include` para `inspector/`, `remaster/` nem `E:\downloads` em `src/` ou `include/` (C). Os demais `#include <...>` são cabeçalhos do sistema, da libc++ e do Windows SDK do toolchain (miniaudio traz os de outras plataformas em blocos `#if`, sem uso).

`gl_gen.inc` é gerado por `tools/gen_gl.py` (já gerado e rastreável).

## 2. Build

| Item | Valor | Licença |
|---|---|---|
| Compilador | `/e/downloads/llvm-mingw-20250613-ucrt-x86_64/bin/x86_64-w64-mingw32-clang++` (C: `build.sh`, 341 linhas, bash) | llvm-mingw: Apache-2.0 com exceções LLVM + MinGW-w64 (ZPL/públicas) + libc++; **I**, o `LICENSE.TXT` está na pasta, não li completo |
| Padrão | `-std=c++20 -O1 -g -static` (astc: `-std=c++17 -O2 -msse4.1 -mpopcnt`) | — |
| Recursos | `windres` do mesmo llvm-mingw, `res/g101.rc` → `.o` (ícone `noblemen.ico`, `g101.manifest`) | — |
| Bibliotecas | `-lgdi32 -luser32 -lwinmm -lbcrypt` (+ `psapi` em alguns alvos) | Windows (sistema) |
| astcenc | `../host/dependencies/astc-encoder-5.4.0/Source/astcenc_*.cpp` compilados uma vez em `build/astc/*.o` | Apache-2.0 (Arm) |
| Geração do ícone | `res/src/make_icon.ps1` (PowerShell, `System.Drawing`) | próprio |
| Outros scripts de build | **nenhum** (só `build.sh`; sem CMake/Makefile/`.ps1` de build) | — |
| Pré-requisito do usuário | bash (Git Bash/MSYS) para rodar `build.sh`: **ND** se está aceitável para quem clonar | — |

**C** O `build.sh` tem um bloco por build (167 alvos), uma cópia do bloco `windres` para cada uma, todas apontando ao mesmo `res/g101.rc`. **I** Um alvo `release` único pode ficar com ~10 linhas.

## 3. Ferramentas e scripts

| Ferramenta | O que faz | Depende de | Uso |
|---|---|---|---|
| `tools/gen_gl.py` | gera `src/gl_gen.inc` (wrappers EGL/GLES) | Python 3 padrão (`re, sys, os`) | **só estudo/geração**, não no build normal |
| `tools/make_trailer_profile.py` | cria `profiles/trailer/` copiando o perfil do usuário | Python padrão; perfil do usuário | só trailer |
| `tools/nm_shader_patch.py` | `extract`/`make` de shader como diferença (`.nmpatch`) a partir do APK | Python padrão; APK do usuário; **recuo fixo `E:/Project noble`** (`:8`, `:27`) | mods (G14); útil ao público |
| `tools/*.example.ini` (6) | exemplos de cena/trailer | — | trailer |
| `res/src/make_icon.ps1` | desenha o ícone neutro | PowerShell + `System.Drawing` | uma vez |

- **C** Nenhum script de `tools/` lê `host/`, `inspector/` ou `E:\downloads` (conferido por busca de caminhos).
- **C** `logs/` contém 680 scripts (`.ps1/.py/.sh`) de teste; **ND** não os li. **I** Usam os `.exe` e o perfil locais, mas não o build.
- **C** Ghidra, `re-tools`, ReShade, Blender: **não** aparecem em `build.sh` nem em `src/`. Ghidra e ReShade só em estudos (`G14_0`, `G10_*`); Blender só em plano (`ROADMAP`).
- **C** Não existe pasta `loader-spike/assets/` nem `angle/` hoje (as builds recuam para `E:\Project noble` e Steam).

## 4. Execução (o que o `.exe` procura)

| Arquivo | Origem | Terceiros? |
|---|---|---|
| `assets/liborigingame.so` | binário Android x86_64 do jogo (`E:\Project noble\analysys\x86_64\`); **I** vem do `split_config.x86_64.apk` (23 MB) do jogo | **Sim** |
| `assets/split_assets_main.config.astc.apk` (541 MB) | dados do jogo (contém o `main.obb` de 567 MB) | **Sim** |
| `assets/split_assets_patch.config.astc.apk` | dados do jogo (patch) | **Sim** |
| `angle/libEGL.dll` + `libGLESv2.dll` (+ `d3dcompiler_47.dll`) | hoje do Steam/CEF: ANGLE `2.1.23105 git 5d4df51d1d7d` | **Sim** (ANGLE: BSD-3 do Chromium, **I**; `d3dcompiler_47.dll`: Microsoft, redistribuível pelo Windows SDK/aplicativo, **ND** termos) |
| `run/*.ini`, `run/data/` (`data.fm`) | gerados pelo próprio loader; `data.fm` é o save | Perfil do usuário (nunca publicar) |
| `run/mods/<id>/` e `mods.ini` | mods do usuário; DLL só se o mod tiver | Do autor do mod |
| `profiles/trailer/` | só build de trailer | cópia do perfil: nunca |

**C** O Steam/CEF também tem `dxcompiler.dll`, `dxil.dll`, `vulkan-1.dll` e `vk_swiftshader*`; **ND** se o ANGLE usado precisa de algum além de `d3dcompiler_47.dll` (o D3D11 do sistema cobre o resto). A G14.0 mediu o ReShade como `dxgi.dll` em `angle/` próprio.

## 5. Importações do `.exe` (C, leitura do cabeçalho PE em `g161b`, `g158b`, `g104d`; idênticas)

`KERNEL32`, `USER32`, `GDI32`, `WINMM`, `bcrypt` e 12 `api-ms-win-crt-*` (UCRT).
- Nenhum `d3d*`, `dxgi`, `opengl32`, `libEGL`, `ole32` ou `mmdevapi` na tabela de importação: ANGLE e áudio WASAPI são carregados dinamicamente (miniaudio usa `LoadLibrary`, **I**).
- Sem `msvcp`/`vcruntime`/`libc++.dll`/`libwinpthread`: linkado com `-static` (C).
- As `api-ms-win-crt-*` existem no Windows 10/11; Windows 7/8 precisam da atualização "Universal C Runtime" (**I**; o projeto mira Windows 10, RA-94).
- Nenhuma instalação além do Windows e de uma GPU com D3D11 (para o ANGLE) (I).

## 6. O que do `host/` o loader ainda usa

| Item | Uso | Veredito |
|---|---|---|
| `host/dependencies/astc-encoder-5.4.0/Source/*` | compilado pelo `build.sh` | **usado (C)** |
| `host/dependencies/astc-encoder-5.4.0.zip` | pacote original da biblioteca | útil só para comparar |
| Todo o resto de `host/` (`src/`, `include/`, `tests/`, `docs/`, `preserved/`, …) | **nada em `loader-spike/src`, `include`, `tools` ou `build.sh` o usa** (C) | **legado do projeto de outubro** (o host RTS/protótipo), exceto por referência em relatórios antigos |

**astc-encoder pode ser baixado do repositório oficial?** **I: sim.** O pacote é o upstream `ARM-software/astc-encoder`, tag 5.4.0 (cabeçalhos `SPDX Apache-2.0, Copyright 2020-2026 Arm Limited`, `LICENSE.txt` Apache-2.0, 22 `astcenc_*.cpp`). Basta o `build.sh` baixar ou o README pedir o arquivo, ou então vendorizar só `Source/` + `LICENSE.txt`. **ND** não comparei o hash do `.zip` local com o oficial (exigiria rede; fora desta etapa). **Atenção (C):** o `.gitignore` atual ignora `LICENSE.txt`/`CMakeLists.txt`/`.md` dessa pasta, então uma cópia vendorizada perderia a licença.

## 7. Licenças

| Biblioteca | Versão | Licença | Situação |
|---|---|---|---|
| miniaudio | 0.11.26 | MIT-0 ou domínio público (Unlicense) | **C**, `include/miniaudio.LICENSE.txt` presente |
| astc-encoder | 5.4.0 | Apache-2.0 (Arm) | **C**, `LICENSE.txt` na pasta do host |
| llvm-mingw / clang / libc++ / MinGW-w64 / UCRT headers | 20250613 | Apache-2.0 com exceções LLVM e MinGW-w64; o binário estático inclui libc++ e runtime | **I** (o `.exe` embute trechos; as licenças exigem aviso) |
| ANGLE | 2.1.23105 (git `5d4df51d1d7d`) | BSD-3-Clause (Chromium/Google) | **I**, **ND** arquivo de licença no pacote do Steam |
| `d3dcompiler_47.dll` | do Steam | Microsoft | **ND** |
| ReShade | 6.8.0 | BSD-3 (código aberto) | **I**, só guia da G14 |
| `liborigingame.so`, APKs, texturas, modelos, sons | — | **do jogo original, proprietários** | **ND** direito de redistribuição; **não publicar** |
| Código do loader (`src/`) | — | **sem licença definida** | **ND** (decisão G13.0) |
| `tools/*.py` | — | próprio, sem cabeçalho de licença | **ND** |
| Ícone `noblemen.ico` | — | desenhado por script, sem arte do jogo (G10.1) | **C** próprio |
| `host/` (código de outubro) | — | próprio; sem licença definida | **ND** |

## 8. Tabela final

| Dependência | Onde é usada | Terceiros | Entra na publicação | Usuário fornece | Risco |
|---|---|---|---|---|---|
| `loader-spike/src`, `include/noblemen_mod.h`, `res/`, `build.sh`, `tools/*.py`, `G*.md` | todo o loader | não | **sim** | — | Baixo; falta licença |
| miniaudio 0.11.26 | `audio_opensl.cpp` | sim (MIT-0/PD) | sim, com licença | — | Baixo |
| astc-encoder 5.4.0 | `platform.cpp`, `build.sh` | sim (Apache-2.0) | **fonte ou download oficial**, com `LICENSE.txt` | — | Baixo; cópia atual perde a licença pelo `.gitignore` |
| llvm-mingw 20250613 | `build.sh`, `windres` | sim | **não** (documentar versão) | sim (ou instalador oficial) | Médio: caminho `/e/downloads` fixo; recompilação difícil |
| `bash` (Git Bash) | `build.sh` | sim | não | sim | Baixo |
| `liborigingame.so` | `loader.cpp:1423` | **sim (jogo)** | **NÃO** | **sim** | **Alto** (legal) |
| `split_assets_main/patch` APKs | `loader.cpp:1587-1588`, `nm_shader_patch.py` | **sim (jogo)** | **NÃO** | **sim** | **Alto** (legal) |
| ANGLE (`libEGL`, `libGLESv2`) | `platform.cpp:2673` | sim (BSD-3, I) | **ND** (depende de baixar um build oficial) | provisoriamente sim | **Alto**: hoje vem do Steam |
| `d3dcompiler_47.dll` | ANGLE | sim (Microsoft) | **ND** | provisoriamente sim | Médio |
| ReShade (`dxgi.dll` em `angle/`) | só guia G14 | sim | não | opcional | Baixo |
| DLLs do sistema (kernel32, user32, gdi32, winmm, bcrypt, UCRT) | importação | sim (Windows) | não | já no Windows 10/11 | Baixo |
| `run/*.ini`, `data.fm`, `profiles/` | execução | perfil do usuário | **NUNCA** | gerado | Alto se vazar |
| `mods/<id>/` do usuário | `mods.cpp`, G14.1 | do autor | só mods próprios, sem arquivo do jogo | opcional | Médio |
| Python 3 (padrão) | `tools/*.py` | sim | não | opcional | Baixo |
| Ghidra, `re-tools`, SDL2, JDK, Blender | só estudos | sim | **não** | não | Nenhum para publicar |
| `host/` (resto) | nada do loader | próprio (legado) | **ND** (decisão) | — | Médio (`tests/` com arte do jogo) |
| `liborigingame.so` em `host/tests/arsenal-2026-10-28/research/` | nenhum | sim (jogo) | **NÃO** | — | **Alto**: não ignorado (G13.1) |

## 9. Decisões pedidas

1. Publicar o `host/` legado? Recomendo **não** (ou só o `src` e `include`, sem `tests`).
2. Astc-encoder: baixar do oficial (recomendado) ou vendorizar `Source/` + `LICENSE.txt`?
3. ANGLE: o usuário pega o ANGLE do próprio Steam/Chrome, ou escolhemos um build oficial a redistribuir? (Exige sonda de origem e licença na G13.3.)
4. Aceita exigir `bash` + llvm-mingw para compilar, ou quer um `build.ps1`?

*Parado aguardando decisão. G13.2 a G13.6 não iniciadas.*
