# G13.6d-FINAL — Correções pós-teste e controles nativos do Auto Battle

Data: 2026-12-18  
Legenda: **C** = confirmado por leitura/execução; **I** = inferido; **ND** = não determinado.

## Passo 0 — Estado inicial (antes das alterações)
- `G13.6d-INV` confirmada em `AGENTS.md`. Base: `release.exe` (`9a4ef04b…bebe`), ZIP (`0f635737…9422`), `protected_before.sha256` (`238`), `kroma_before.sha256` (`28`).

| Item | Feito antes | Prova |
|---|---|---|
| (a) `Z` por `dispatchEvent` | Não | `loader.cpp` chamava `h_auto_play(ctl, nullptr)` direto. |
| (b) Visão `A/S/D` no Auto Battle | Não | Ausente em `platform.cpp` e `loader.cpp`. |
| (c) `SHIFT` = velocidade no Auto Battle | Não | `platform.cpp:719` sempre enfileirava `GC_RUN`. |
| (d) Botões `0xa98`/`0xaa0` visíveis no Auto Battle | Não | `loader.cpp:448` (`kHudHide[]`) escondia permanentemente no modo PC. |
| (e) Escopo "Auto Battle" no menu de editar botões | Não | `g96d.cpp:381–386` só separava Jogo vs Director. |
| (f) Correção do `V` (visibilidade real) | Não | `loader.cpp` exigia `*(mbtn + 0x570) > 0`. |
| (g) Gráficos só em perfil novo | Não | `loader.cpp:1242–1246` aplicava `kMax` em todo início. |

## Mudanças de código (Passos 1–6)
- `loader-spike/src/loader.cpp`:
  - `case 14` (`auto_battle`): trocado para `EventDispatcher::dispatchEvent(btn, 0x793, btn)` em `Controls+0xa08` (`autoPlayBtn`, fallback `0xa10` e `h_auto_play`), mantendo a trava `isWindowOpen`. Motivo: disparar tanto `Controls::onAutoPlay` quanto o listener do `GameTutorial`.
  - `run_hud` / `hud_drop`: `g_ab_arrows_shown` restaura `0xa98` e `0xaa0` com `h_inc_vis` quando `mover+0x6ad != 0` (Auto Battle ON) e esconde de novo com `h_dec_vis` ao desligar. Motivo: manter `G6.7`/`G6.9` intactos no modo TPS normal e exibir as setas de visão no Auto Battle.
  - `case 16..19`: despacho `0x793` para `0xa98` (`ab_view_left`), `0xaa0` (`ab_view_right`), `0xaa8` (`ab_view_down`) e `0xa30` (`ab_speed`, fallback `Controls::onGameSpeed`). `GC_SHIELD`/`GC_TESLA` deslocados para `20`/`21`.
  - `case 15` (`melee_engage`): condição ajustada para `(mvis > 0 || malpha > 0.01f)`. Motivo: `Squad::showMeleeLabel` controla fade/visibilidade por `alpha` (`+0x2b8`).
  - `readable(mv, 0x6ae)`: corrigido alinhamento de leitura de `mover+0x6ad` (o helper `readable` exige ponteiro alinhado a 8 bytes).
  - `g_profile_is_new` + `g77_apply_options`: aplica `lighting=1`, `resolution=2`, `n_shadows=4` e `groundPropLevel=2` **somente** quando `run\data\internal\data.fm` não existia na partida. `ssao` permanece travado em `0` (Off) no release (ver `G13_6D_SSAO.md`).
- `loader-spike/src/platform.cpp`:
  - Novas ações `ab_view_left` (`A`), `ab_view_right` (`D`), `ab_view_down` (`S`), `ab_speed` (`SHIFT`), comandos `GC_AB_LEFT..GC_AB_SPEED` (`16..19`), escopo `used_ab` em `g96_read`, `platform_set_autobattle_active(bool)`, roteamento contextual em `on_input_code` e bloqueio de movimento (`move_ok`) durante Auto Battle.
- `loader-spike/src/g93f.cpp`:
  - Rótulos dinâmicos nos botões `0xa98`, `0xaa0`, `0xaa8` e `0xa30` (`allow_move_key=true` apenas para as 3 setas de visão).
- `loader-spike/src/g96d.cpp`:
  - Adicionados rótulos `AUTO BATTLE`, `MELEE ENGAGE`, `AUTO: VIEW LEFT`, `AUTO: VIEW RIGHT`, `AUTO: VIEW DOWN`, `AUTO: SPEED` e escopo `is_ab` em `same_conflict_scope`.

## Build, ZIP e testes (Passos 7, 9 e 10)
- **`release.exe` (`C`):** `13.495.808` bytes, SHA-256 `a6de4695a49cd9e39ab3d243dd3ae67145a0e034154e73b15a34ec62a00ed350` (2 avisos pré-existentes, 0 novos; `ssao` travado em Off).
- **ZIP (`C`):** `E:\angle_build\release_test\Noblemen1896-v0.1.0-rc1-win64.zip` (`7.071.814` bytes, SHA-256 `5ff152d7f6a5557105b6080830507cd9e8d86fb7377df72e1811ccd0ae8db537`, `16` entradas, `0` proibidos). `SHA256SUMS` e `G13_6_HASHES.sha256` atualizados.
- **Teste de batalha isolado (`w_final_test3`, ANGLE de staging, `PATH` limpo, `--audio-null`, `C`):**
  - `G13.6d graphics: existing profile -> keeping saved choices (not overwritten)`
  - `G9.3f HUD AB view left/right/down/speed`: rótulos `'A'`, `'D'`, `'S'`, `'SHIFT'` mostrados.
  - `G13.6d auto_battle: dispatchEvent(btn=... [0xa08], 0x793, btn) [ab_before=0]` -> `auto_battle ON: view arrows 0xa98/0xaa0 restored`.
  - `ab_view_left` (`0xa98`), `ab_view_right` (`0xaa0`), `ab_view_down` (`0xaa8`), 2× `ab_speed` (`0xa30`) despachados via `0x793`.
  - `final3-ab-shot-1.png`: **`[Z]`** no botão `⟳` branco, **`AUTO-BATTLE`** ativo, **`[S]`** no botão `▼`.
  - `auto_battle OFF: view arrows 0xa98/0xaa0 hidden again` -> `G6.4 run: Controls::onRun` restaurado.
  - `frames=2860`, `astc_uploads=2497 astc_failures=0`, `shaders ok=238 failed=0`, `programs ok=119 failed=0`, `unimplemented imports actually called: (none)`.
- **Teste do ZIP descompactado com save limpo (`w_step9_clean`, `C`):**
  - `G13.6d start_quality (new profile): lighting choice 1, resolution choice 2, n_shadows choice 4`
  - `frames=896`, `astc_uploads=770 astc_failures=0`, `shaders ok=98 failed=0`, `programs ok=49 failed=0`, `unimplemented imports actually called: (none)`.
- **Integridade (`C`):** `protected_diff=0` (`238/238`), `kroma_diff=0` (`28/28`), `E:\noble_portable` ausente (`False`), `ssao_test.exe` fora do repositório (`True`).
- **Como desfazer:** reverter `loader-spike/src/loader.cpp`, `platform.cpp`, `g93f.cpp`, `g96d.cpp`, recompilar `OUT=release` e apagar `E:\angle_build\ssao_test`.

## Pendências e decisões do usuário
- **Só o teste físico do usuário pode confirmar (`ND`):**
  1. `V` (`melee_engage`) em combate real com o ícone das espadas visível.
  2. Comportamento visual/prático de `A/S/D` e `SHIFT` durante o Auto Battle e encerramento do círculo do tutorial ao apertar `Z`.
  3. Teste físico em **PC limpo** (sem Visual Studio, `E:\downloads` ou `E:\Project noble`, com áudio real).
- **Decisões pendentes:** `ssao` (recomendação: manter Off, ver `G13_6D_SSAO.md`), manter `V`, publicar só o fonte ou também o ZIP, e autorizar `G13.7` em diante.

---

## G13.6e — Aviso de versão de teste (`rc1`) no pacote (2026-12-18)
- **Texto adicionado (`C`):** aviso de versão de teste (`rc1`, PT + EN) no topo de `README.md` (repositório e pacote) e linha equivalente em `CHANGELOG.md`. Nenhum código alterado.
- **`release.exe` inalterado (`C`):** `a6de4695a49cd9e39ab3d243dd3ae67145a0e034154e73b15a34ec62a00ed350`.
- **ZIP regenerado (`C`):** `E:\angle_build\release_test\Noblemen1896-v0.1.0-rc1-win64.zip` (`7.072.462` bytes, SHA-256 `35b08493d51a2feeb9cfc38b47236f85870c0c1c2a44d25048143dde42debff0`), `16` entradas, `0` proibidos. `SHA256SUMS` e `G13_6_HASHES.sha256` atualizados.
- **Teste descompactado com save limpo (`w_clean`, `PATH` limpo, `--audio-null`, ANGLE de staging conferido, `C`):** `G13.6d start_quality (new profile)` aplicado, `frames=836`, `astc_uploads=770 astc_failures=0`, `shaders ok=98 failed=0`, `programs ok=49 failed=0`, `unimplemented imports actually called: (none)`.
- **Integridade (`C`):** `protected_diff=0` (`238/238`), `kroma_diff=0` (`28/28`), `E:\noble_portable` ausente (`False`).
- **Nota:** o teste em PC Windows limpo **não** foi feito (o usuário não tem outro PC); o aviso `rc1` deixa isso explícito.
- **Decisões pendentes:** publicar **somente o fonte** ou **fonte + ZIP**, e autorizar a publicação (`G13.7` em diante).
