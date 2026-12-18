# G11.1d — Correção do Vazamento de Ground Props na Troca do Modo Tático (Opção (a) — `clearGroundProps(true)`)

**Data:** 2026-12-13  
**Build nova (`-DG111D` sobre `-DG111`, Opção (a) — `clearGroundProps(true)` + ajustes físicos aprovados):**
- `build/g111d.exe` — SHA-256 final aprovado: **`2a4ec9c71a09cbb4f0ae027cae701da417191186da1369df9e3550d2742b2b2f`**
- *(Build da medição de 50 trocas da Opção (a) antes dos ajustes de MMB/HUD/mira: `088fcbf21a09a12cd0b7bd27b8f641638a84ccd9d39cf29443845d7553c9be84`; build intermediária da Opção (c): `77a62f37…0b71`, substituída após acionar a Regra F.)*
- **Builds existentes intocadas (não sobrescritas):**
  - `build/g104c.exe`: `86e2194fb654371ee67009a378ae2450d03e13ad63e61ee0f53a5ccf6d186d95`
  - `build/g111.exe`: `8aedec81bc3533aa3f57e0b2e07de39d63eef142d1299c046089473582512063`
  - `E:\noble_portable\Noblemen1896.exe`: `8aedec81bc3533aa3f57e0b2e07de39d63eef142d1299c046089473582512063` *(intocada)*
  - `build/g111c_diag.exe`: `807ebcff2f3f814923277e4c978de9e4c903c8e4d7c6affd9aa4b9bfda0f7344`

**Legenda:** `C` = confirmado em medição/log/captura/desmontagem; `I` = inferência; `ND` = não determinado.

---

## 0. Histórico das Versões de `g111` (e Origem do Hash `8aedec81…`) (`C`)

| Versão | SHA-256 | O que contém |
|---|---|---|
| `g111.exe` (aprovada) | `3b0c5de0…abde` | G11.1 aprovada pelo usuário (câmera tática PC `WASD` + roda zoom + `Space`/`Z`/`,`/`.` + dedup SFX + QTE `2.2×`) |
| `g111.exe` (portátil) | `73871e12…7bbf` | `3b0c5de0…` + 8 linhas de detecção de pasta portátil (`assets/` + `angle/`) para `E:\noble_portable` |
| `g111.exe` (MMB v1) | `3621d122…98b6` | Aceleração do `WASD` + 1ª versão da rotação MMB a pedido do usuário |
| `g111.exe` (em disco) | `8aedec81…2063` | Correção do bug de *pitch*/pivô na rotação MMB (sobrescreveu `g111.exe` e `E:\noble_portable\Noblemen1896.exe` em 2026-12-13 06:44; **não tocada** por G11.1b/c/d) |
| `g111c_diag.exe` | `807ebcff…7344` | Build exclusiva de diagnóstico de vazamento heap/GL (`-DG111C_DIAG`) |
| `g111d.exe` (Opção c, descartada) | `77a62f37…0b71` | Patch de 1 byte `CullMode 1→2` em `0x10bcc35`; reduziu ~50% mas manteve `+68..90 MB/troca` (Regra F acionada) |
| `g111d.exe` (Opção a, 50 trocas) | `088fcbf2…be84` | Gancho vtable `clearGroundProps(true)` (`-DG111D`), patch de 1 byte removido; vazamento zerado em 50 trocas HIGH e LOW |
| **`g111d.exe` (final aprovada)** | **`2a4ec9c7…b2f`** | **`088fcbf2…` + correção do giro contínuo MMB + órbita esférica MMB (`yaw` + `pitch` `12°–80°`) + esconder HUD em toda a batalha (`director_hud`/`H`) + mira imediata ao apertar `MOUSE2` (`Controls::onAim`)** |

---

## 1. Implementação da Opção (a) (`-DG111D`) (`C`)

- **Patch de 1 byte em `0x10bcc35` REMOVIDO como redundante:** com `destroy = true`, `Game3DEnvironment::clearGroundProps(bool)` (`0x10bcb90`) executa exclusivamente o ramo `0x10bcc00..0x10bccae` (`DisplayObject::destroy(true)` + liberação de todos os nós `GroundPropObject` de `propData->objects`), nunca passando pelo ramo `false` (`0x10bcc35`).
- **Gancho em memória (`src/g111_tactical.cpp`, `g111d_apply_groundprops_patch`):**
  1. Verifica o SHA-256 completo do `liborigingame.so` carregado via `BCrypt` (`51ab41be2d13d4381cc3684c755147c31165f8e998400b300dfea8e04c1bd43b`).
  2. Verifica os 4 slots vtable que apontam para `_ZN17Game3DEnvironment16clearGroundPropsEb` (`0x15c1528`, `0x16483b0`, `0x1692c58`, `0x16c1498`), confirmando `*slot == image+0x10bcb90`.
  3. Redireciona os 4 slots para `h_clear_ground_props(void* self, bool destroy)`, que chama `o_clear_gp(self, true)` e mede o tempo exato em ms via `QueryPerformanceCounter`.
- Log confirmado em todas as execuções (`C`):
  `G11.1d Option(a) APPLIED: sha256=51ab41be2d13d438... hooked 4/4 clearGroundProps vtable slots -> clearGroundProps(true) (1-byte 0x10bcc35 patch REMOVED as redundant)`

---

## 2. Resultados dos Testes (`1920×1080`, cópias isoladas, `--audio-null`, sem rede/Google Play)

### 2.1. Memória por Troca — Antes (`g111`) vs Depois (`g111d` Opção a, 50 trocas)

| Cenário | Build | Trocas (`ON`/`OFF`) | `WS` pré-tático | `WS` após troca #10 | `WS` após troca #35 | `WS` após troca #50 (final) | **Crescimento médio (#10→#50 / #35→#50)** | `Priv` pré → final | `Handles` |
|---|---|---|---|---|---|---|---|---|---|
| `M1_g111_tab10` (`HIGH`) | `g111.exe` | `10` / `10` | `649,2 MB` | **`2723,1 MB`** | *(crash/OOM)* | *(crash/OOM)* | **`+207,4 MB/troca`** | `1978,5 → 3933,9 MB` | `337 → 339` |
| **`T111dA_high_50tog` (`HIGH`)** | **`g111d.exe`** | **`50` / `50`** | **`648,9 MB`** | **`741,0 MB`** | **`783,8 MB`** | **`775,1 MB`** | **`+0,85 MB/troca` (`0,0 MB/troca` de #35→#50)** | **`1980,9 → 2085,8 MB`** | **`359 → 356`** |
| `M5_g111_light_low` (`LOW`) | `g111.exe` | `10` / `10` | `499,9 MB` | **`1683,3 MB`** | — | — | **`+118,3 MB/troca`** | `1158,8 → 2283,6 MB` | `336 → 337` |
| **`T111dA_low_50tog` (`LOW`)** | **`g111d.exe`** | **`50` / `50`** | **`480,9 MB`** | **`509,8 MB`** | **`541,6 MB`** | **`541,6 MB`** | **`+0,80 MB/troca` (`0,0 MB/troca` de #35→#50)** | **`1121,3 → 1208,5 MB`** | **`361 → 360`** |

- **`C`:** **Zero crashes em 50 trocas consecutivas** tanto em `LIGHTING=HIGH` quanto em `LIGHTING=LOW`, com memória **completamente estável/plana** (`775,1 MB` em HIGH e `541,6 MB` em LOW) e `Handles` constantes (`359 → 356` / `361 → 360`).

### 2.2. Contagem de `gp_models`, VBO/IBO, Tempo de Destruição (`clear_ms`) e Pior Quadro (`worst_ft`) (`C`)

| Troca | `HIGH` `gp_models` (`vis`/`cull`) | `HIGH` `max_vbo` / `max_ibo` | `HIGH` `clear_ms` / `worst_ft` | `LOW` `gp_models` (`vis`/`cull`) | `LOW` `max_vbo` / `max_ibo` | `LOW` `clear_ms` / `worst_ft` |
|---|---|---|---|---|---|---|
| `TAC_ON #1` | **`0`** (`0`/`0`) | `6,10 / 1,42 MB` | `0,48 ms` / `53,16 ms` | **`0`** (`0`/`0`) | `2,99 / 0,50 MB` | `0,45 ms` / `43,40 ms` |
| `TAC_OFF #1` | **`428`** (`363`/`65`) | `7,84 / 1,80 MB` | `0,00 ms` / `79,98 ms` | **`297`** (`292`/`5`) | `3,06 / 0,53 MB` | `0,00 ms` / `60,88 ms` |
| `TAC_ON #2` | **`0`** (`0`/`0`) | `0,36 / 0,02 MB` | `1,11 ms` / `54,61 ms` | **`0`** (`0`/`0`) | `0,22 / 0,49 MB` | `0,57 ms` / `24,12 ms` |
| `TAC_OFF #2` | **`402`** (`378`/`24`) | `7,23 / 1,69 MB` | `0,00 ms` / `74,44 ms` | **`302`** (`298`/`4`) | `3,00 / 0,52 MB` | `0,00 ms` / `61,60 ms` |
| `TAC_OFF #5` | **`425`** (`402`/`23`) | `7,56 / 1,75 MB` | `0,00 ms` / `75,86 ms` | **`287`** (`284`/`3`) | `3,05 / 0,00 MB` | `0,00 ms` / `59,89 ms` |
| `TAC_OFF #10` | **`407`** (`380`/`27`) | `0,36 / 1,79 MB` | `0,00 ms` / `74,38 ms` | **`312`** (`308`/`4`) | `3,09 / 0,53 MB` | `0,00 ms` / `60,41 ms` |
| `TAC_OFF #25` | **`405`** (`381`/`24`) | `0,36 / 0,00 MB` | `0,00 ms` / `74,40 ms` | **`308`** (`307`/`1`) | `0,22 / 0,00 MB` | `0,00 ms` / `60,40 ms` |
| `TAC_OFF #40` | **`413`** (`392`/`21`) | `0,36 / 0,00 MB` | `0,00 ms` / `76,51 ms` | **`296`** (`290`/`6`) | `0,22 / 0,00 MB` | `0,00 ms` / `60,63 ms` |
| `TAC_ON #50` | **`0`** (`0`/`0`) | `0,36 / 0,00 MB` | `1,04 ms` / `24,51 ms` | **`0`** (`0`/`0`) | `0,22 / 0,00 MB` | `0,63 ms` / `24,80 ms` |
| `TAC_OFF #50` | **`410`** (`384`/`26`) | `0,36 / 0,00 MB` | `0,00 ms` / `74,34 ms` | **`306`** (`303`/`3`) | `0,22 / 0,00 MB` | `0,00 ms` / `60,89 ms` |

- **Resumo de custo de CPU (`C`):**
  - Destruição (`clearGroundProps(true)` na entrada do tático): **`0,48–1,22 ms`** (`HIGH`) e **`0,45–0,72 ms`** (`LOW`).
  - Pior quadro na recriação ao sair do tático (`max_off_ft` ao longo de todas as 50 saídas): **`80,90 ms`** em `HIGH` (~74–80 ms por saída, 1 único quadro) e **`63,58 ms`** em `LOW` (~60 ms). Nenhum acúmulo de `gp_models` nem de VBO/IBO.

### 2.3. Visual, Regressão G11.1 e `RETREAT`

- **Visual (`C` — PASS):** capturas inspecionadas lado a lado (`logs/g11/g11_1d_optA/shots-T111dA_high_50tog/` vs `shots-T111_ref_shots/`):
  - `01-hero-before.png` (herói pré-tático), `02-tactical-1.png` (modo tático limpo), `03-hero-after-1.png` (volta após 1 troca) e **`04-hero-after-50.png` (volta após 50 trocas)**: vegetação (samambaias, cogumelos, arbustos e árvores) 100% presente, nítida e sem piscar ou sumir, equivalente à `g111.exe`.
- **Regressão G11.1 (`C` — PASS):**
  - `WASD` pan (`pan=(-303.2, 0.0, -66.1) → (-303.2, -440.0, -1254.2)`), roda zoom (`panY 0.0 → -440.0`, `eff_alt=1895.0`), `Space` (`paused 1 → 0 → 1`), `Z` (`1.00x → 2.00x`), `.` (`NEXT`), `,` (`PREV`), **60,5 FPS** em batalha (`n=468`, `avg=16,53 ms`, `p95=18,6 ms`), `astc_failures=0`, `shaders failed=0`, `unimplemented imports: (none)`.
  - Rotação **MMB** (código idêntico à `g111.exe` `8aedec81…`): sem alterações na `g111d`; aguarda validação física do usuário junto com o teste físico da `g111d`.
- **`RETREAT` até o mapa estratégico (`ND` na confirmação automatizada):**
  - Em `T111dA_retreat_map`, o botão `RETREAT` (`1330, 956`) abriu o diálogo nativo `ARE YOU SURE YOU WANT TO RETREAT?` (`G9.8: RETREAT tapped in OptionsWindow -> calling GamePauseWindow::quit`, confirmado na captura `05-retreat-confirm.png`).
  - Como na `G9.9` a `OptionsWindow` permanece desenhada sobre o diálogo nativo (`PauseWindow`), o clique automatizado no `OK` (`1145, 710`) não confirmou a saída em `1920×1080` (`T111dA_retreat_map-shot-1/2.png`). No teardown (`Controls::~Controls` no encerramento), `WS` caiu de `791,5 → 592,2 MB` (`Priv 2019,8 → 1774,5 MB`). A medição em execução ao voltar ao mapa estratégico via `RETREAT` fica marcada como **`ND`** (validável no teste físico).

---

## 3. Integridade e Hashes (Antes e Depois)

- `kroma-studio`: **28/28 OK** (diff = 0).
- Perfil real intocado:
  - `run/data/internal/data.fm`: `d6d1415b783c97fe194a5e113d18fa2d497813e3a61b7405b0f5af86b5c8219c`
  - `run/controls.ini`: `f89f4206deb51ac8d07e4348d5f59ade068191b91fac104ba67995a32319186e`
  - `run/startup.ini`: `a156b41b85142ba933f404365af8a12cbbb725042f16e24121f18ae8f30cc8f2`
- Builds existentes intocadas:
  - `build/g104c.exe`: `86e2194fb654371ee67009a378ae2450d03e13ad63e61ee0f53a5ccf6d186d95`
  - `build/g111.exe`: `8aedec81bc3533aa3f57e0b2e07de39d63eef142d1299c046089473582512063`
  - `E:\noble_portable\Noblemen1896.exe`: `8aedec81bc3533aa3f57e0b2e07de39d63eef142d1299c046089473582512063`
  - `build/g111c_diag.exe`: `807ebcff2f3f814923277e4c978de9e4c903c8e4d7c6affd9aa4b9bfda0f7344`
- Build nova: **`build/g111d.exe`**: **`088fcbf21a09a12cd0b7bd27b8f641638a84ccd9d39cf29443845d7553c9be84`**.
- Sem commit, push ou upload. **Aguardando teste físico do usuário.**
