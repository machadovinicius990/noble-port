# G13.6b — Rótulos de tecla no HUD (Auto Battle e Melee) + re-teste do ZIP

Data: 2026-12-18  
Legenda: **C** = confirmado por leitura/execução; **I** = inferido; **ND** = não determinado.

## Passo 0 — Estado inicial
- **C:** `G13.6` registrada em `AGENTS.md`.
- **C:** Base de partida: `release.exe` (`207f5b278095605bc31947a3e3e9f27df9cbd1702a2ed8418c4d2e9eeedf7258`) e ZIP (`0eb6218e5856eb7f4f2a6657c3814248cbceef8dec5703fa44364e86cd81b51b`).
- **C:** Baseline salvo em `logs/g13/g13_6b/protected_before.sha256` (238) e `kroma_before.sha256` (28); `E:\noble_portable` ausente (`False`).

## Passo 1 — Diagnóstico do Auto Battle (`C`)
- No print isolado da build anterior (`diag-shot-1.png`), `[Q]` e `[X]` apareciam à direita, mas o botão circular `⟳` do Auto Battle à esquerda (`pos=(23, 230)`) estava sem letra.
- **Causa:** `g93f.cpp` vinculava `auto_battle` (`Z`) apenas em `Controls+0xa70` (`pos=(64, 297)`), que não é o botão visível à esquerda; o botão visível em `pos=(23, 230)` está em `Controls+0xa08` / `Controls+0xa10`.

## Passo 2 — Diagnóstico do ícone das espadas / Melee (`C`)
- O ícone flutuante das espadas sobre o esquadrão inimigo é criado por `Squad::showMeleeLabel(Squad*)` (`0xF12540`, botão em `Squad+0x740`) e aciona `Squad::onMeleeButton(Event*)` (`0xF12CB0`).
- Não existia ação nem tecla em `platform.cpp` para engajar melee (`melee_critical = E` e `melee_block = F` são apenas para o QTE de sabre após entrar em melee).
- O usuário escolheu **`V`** como tecla padrão.

## Passo 3 — Mudanças de código (mínimas)
- `loader-spike/src/g93f.cpp`:
  - `g93f_tick`: vinculado `auto_battle` em `Controls+0xa08` e `Controls+0xa10` (ambos em `pos=(23, 230)` com `g_align_hud`). Motivo: exibir `[Z]` no botão `⟳` visível do Auto Battle.
  - `g93f_install` / `h_show_melee`: hook de prólogo (16 bytes) em `Squad::showMeleeLabel` (`0xF12540`) para registrar `g_melee_squad` e aplicar o rótulo da tecla configurada em `melee_engage` no botão `Squad+0x740` via `bind(..., g_align_hud)`.
  - `g93f_melee_squad()` / `g93f_forget()`: expõe o `Squad*` ativo e limpa na troca de batalha.
- `loader-spike/src/platform.cpp`:
  - Adicionada ação `melee_engage` (padrão `V`, comando `GC_MELEE_ENGAGE = 15`, migração automática em `controls.ini`). Motivo: acionar o engajamento melee pela tecla configurada.
- `loader-spike/src/loader.cpp`:
  - Resolvido `Squad::onMeleeButton` (`_ZN5Squad13onMeleeButtonEP5Event`) e adicionado `case 15` em `run_pc_commands` verificando `g93f_melee_squad()`, `Squad+0x740` e visibilidade (`+0x570 > 0`) antes de chamar `Squad::onMeleeButton(sq, nullptr)` (deslocando `GC_SHIELD`/`GC_TESLA` para `16`/`17`).

## Passo 4 — Build (`OUT=release`) (`C`)
- Compilado via `build.ps1` (`OUT=release`, sem `-DG104D_DEV`, sem `-DG15_TRAILER`).
- 2 avisos pré-existentes (`platform.cpp:1820`, `g99f_director.cpp:162`), 0 avisos novos.
- `loader-spike/build/release.exe`: `13.466.624` bytes, SHA-256 `9a4ef04b4267db8f4d2e67709f9ffe3fd7c8ea4d23efae7fa0b2d73e00fcbebe`.

## Passo 5 — Teste automatizado em cópia isolada (`w_step5b`, `C` / `ND`)
- **C:** ANGLE de staging conferido contra `SHA256SUMS`; `PATH` limpo; `--audio-null`.
- **C:** Log: `G9.3f Squad::showMeleeLabel: hooked image+0xf12540`, `G9.3f HUD auto battle button (0xa08) ... label shown (key 'Z')`, `G9.3f HUD auto battle button (0xa10) ... label shown (key 'Z')`, `G6.4 auto_battle: Controls::onAutoPlay`.
- **C:** Print `logs/g13/g13_6b/shots/step5b-shot-1.png`: **`[Z]`** visível e legível no canto superior esquerdo do botão `⟳` do Auto Battle, no mesmo padrão de `[Q]` e `[X]`.
- **C:** Métricas medidas: `frames=2987`, `astc_uploads=2517 astc_failures=0`, `shaders ok=242 failed=0`, `programs ok=121 failed=0`, `unimplemented imports actually called: (none)` (comparação com G13.6 `w_autobattle_test`: `216`/`108` vs `242`/`121` por mais tempo/elementos em cena; ambos `0` falhas e `none`).
- **ND:** No roteiro automático não houve aproximação suficiente de esquadrão inimigo para disparar `Squad::showMeleeLabel` em cena; o rótulo `[V]` e o disparo de `V` em combate ficam pendentes de verificação visual ao vivo no seu teste.

## Passos 6 e 7 — ZIP novo e teste com save limpo (`C`)
- **C:** `E:\angle_build\release_test\Noblemen1896-v0.1.0-rc1-win64.zip`: `7.061.124` bytes, SHA-256 `0f635737a02ed4f01d3aa252d26ce9a86d1f182440d2acc060358829e34f9422`, `16` entradas, `0` arquivos proibidos (`.apk`, `.so`, `.obb`, `.fm`, `.log`). `SHA256SUMS` e `G13_6_HASHES.sha256` atualizados.
- **C:** Descompactado em `w_step7` com save limpo (sem `data.fm` do trailer), `PATH` limpo e `--audio-null`: título `Noblemen: 1896 (PC Loader v0.1.0-rc1)`, criação de perfil limpa (`step7-shot-1.png`: nível `1`, `25` prata, `0` ouro), `frames=891`, `astc_uploads=770 astc_failures=0`, `shaders ok=98 failed=0`, `programs ok=49 failed=0`, `unimplemented imports actually called: (none)`.

## Passo 8 — Integridade e como desfazer (`C`)
- `protected_diff=0` (`238/238`), `kroma_diff=0` (`28/28`), `E:\noble_portable` ausente (`False`), `E:\angle_build\angle` e `E:\angle_build\staging` preservados, `leftover_binaries=0`.
- **Como desfazer:** reverter as edições em `loader-spike/src/g93f.cpp`, `loader-spike/src/platform.cpp` e `loader-spike/src/loader.cpp`, recompilar `OUT=release`, apagar `loader-spike/logs/g13/g13_6b/` e `loader-spike/G13_6B_ROTULOS.md`.

## Pendência e decisões do usuário
- **Pendência obrigatória (`ND`):** **ainda falta o teste físico do usuário em PC limpo**, com áudio real e monitor padrão (incluindo conferência visual do `[V]` no ícone das espadas ao se aproximar de um esquadrão inimigo), antes de qualquer publicação.
- **Decisões pendentes:**
  1. Tecla do melee definida como **`V`** (confirmar após teste ao vivo se mantém `V`).
  2. Publicar **somente o código-fonte** ou **código-fonte + ZIP**.
  3. Autorizar o **teste em PC limpo** e a publicação (`G13.7` em diante).

---

## G13.6c — Re-teste com `--monitor 2` (2026-12-18)

### 1. Linhas de comando exatas da G13.6b (`C`)
- **Passo 5 (`w_step5`):** `release.exe --audio-null --size 1280x720 --seconds 95 --cmd-file "...\cmd-step5.txt" --log "...\run-step5.log"` — **`--monitor 2` ausente (`C`)**.
- **Passo 5b (`w_step5b`):** `release.exe --audio-null --size 1280x720 --seconds 95 --cmd-file "...\cmd-step5b.txt" --log "...\run-step5b.log"` — **`--monitor 2` ausente (`C`)**.
- **Passo 7 (`w_step7`):** `release.exe --audio-null --size 1280x720 --seconds 35 --cmd-file "...\cmd-step7.txt" --log "...\run-step7.log"` — **`--monitor 2` ausente (`C`)**.

### 2. Re-teste com `--monitor 2` no `release.exe` (`9a4ef04b…bebe`) e no ZIP (`0f635737…9422`) (`C` / `ND`)
- **Comportamento do `--monitor 2` no `OUT=release` (`C`):** `build.sh` (`L350–L352`) compila `OUT=release` **sem** `-DG104D_DEV`, e a flag `--monitor` fica dentro de `#ifdef G104D_DEV` (`platform.cpp:84–109`). Por isso, mesmo passando `--monitor 2` na linha de comando, `release.exe` ignora a flag e abre no monitor primário (`\\.\DISPLAY1`, `1920x1080`, confirmado tanto pelo log quanto pelo usuário).
- **Passos 2–3 (`w_p2`, `release.exe --monitor 2 --audio-null --size 1280x720`):**
  - **C:** `[Z]` confirmado visível e sem corte no botão do Auto Battle (`p2-shot-1.png`); `frames=3098`, `astc_uploads=2497 astc_failures=0`, `shaders ok=264 failed=0`, `programs ok=132 failed=0`, `unimplemented imports actually called: (none)`.
  - **ND:** `press W 10.0` não alcançou distância de melee (`G6.4 melee_engage: ignored (sq=0000000000000000 btn=0000000000000000 vis=0)`), mantendo `[V]` e o disparo por `V` como `ND` até o teste interativo em combate.
- **Passo 4 (`w_p4`, ZIP `0f635737…9422` descompactado, save limpo, `--monitor 2 --audio-null --size 1280x720`):**
  - **C:** título `Noblemen: 1896 (PC Loader v0.1.0-rc1)`, `Screen: \\.\DISPLAY1`, criação de perfil limpa (`p4-shot-1.png`: nível `1`, `25` prata, `0` ouro), `frames=885`, `shaders ok=98 failed=0`, `programs ok=49 failed=0`, `unimplemented imports actually called: (none)`.
- **Passo 5 (Integridade, `C`):** `protected_diff=0` (`238/238`), `kroma_diff=0` (`28/28`), `E:\noble_portable` ausente (`False`), ZIP com `16` entradas e `0` proibidos.
- **Pendência:** ainda falta o **teste físico do usuário em PC limpo** e a **decisão final sobre a tecla `V`** após vê-la em combate.

