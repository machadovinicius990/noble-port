# G10.4c — Seletor de Resolução e Modo de Tela na Aba `GRAPHICS` (`-DG104C`)

**Data:** 2026-12-12  
**Base:** `build/g104b.exe` (`9a4af39a…6e5e`)  
**Build entregue:** **`build/g104c.exe`** (`86e2194fb654371ee67009a378ae2450d03e13ad63e61ee0f53a5ccf6d186d95`)  
**Referências:** `G10_4_NATIVE_RESOLUTION_STUDY.md`, `G10_4A_UNIFORM_UI_SCALE.md` e `G10_4B_NATIVE_WINDOW.md`.  
**G9.9d, G9.9j, G9.9k, G10.3a, G10.3b, G10.4a e G10.4b:** intactas; todas as mudanças desta etapa estão isoladas sob **`-DG104C`**.

---

## 1. Parte 0 — Varredura Prévia das Telas do Motor (`build/g104b.exe`)

Executada em cópias isoladas (`--audio-null`, sem rede, sem Google Play) nas 3 proporções (`1920×1080` 16:9, `1920×1200` 16:10, `3440×1440` 21:9; todas com `exit 0`, `astc_failures=0`, `shaders failed=0`, `unimplemented imports: (none)`).

| Tela | 16:9 (`1920×1080`) | 16:10 (`1920×1200`) | 21:9 (`3440×1440`) | Observação |
|---|---|---|---|---|
| **Hub (Acampamento 3D + Barra Superior)** | **OK** | **OK** | **OK** | Projeção 3D Hor+; barra superior ancorada nas bordas sem esticar nem cortar. |
| **War Shop (Loja — `CWStoreList`)** | **OK** | **OK** | **OK** | 3 cartas centradas proporcionalmente, abas (`WAR SHOP / AMMO / BATTLE PACKS / SILVER`) e botão de reciclar íntegros. |
| **Detalhe/Desbloqueio de Carta (Popup)** | **OK** | **OK** | **OK** | Carta centrada, botão `UNLOCK` à direita e legenda inferior centralizada e legível. |
| **Mapa Estratégico (`StrategicMap`)** | **OK** | **OK** | **OK** | Tabuleiro 3D centralizado (em 21:9 revela área extra da mesa à esquerda), banner `ENEMY TURN` e medidor `0/3 EARTHSHAKER` íntegros. |
| **Opções (`GAME`/`CONTROLS`/`OTHER`) & `PC CONTROLS`** | **OK** | **OK** | **OK** | Escala uniforme `G10.4a` validada. |
| **Batalha + HUD Modo Diretor** | **OK** | **OK** | **OK** | 3D Hor+ e cartão/barra nativos de `G9.9k` proporcionais. |
| **Armory / Barracks / Battle Cards (edifícios 3D do Hub)** | **NÃO ALCANÇADA (script)** | **NÃO ALCANÇADA (script)** | **NÃO ALCANÇADA (script)** | Edifícios 3D usam raycast de câmera no Hub; os cliques em coordenadas 2D fixas do script permaneceram no Hub/Loja. Sem bloqueio para a G10.4c. |

**Conclusão da Parte 0:** nenhum defeito de proporção, corte ou ilegibilidade encontrado nas telas alcançadas que bloqueie a G10.4c.

---

## 2. Parte 1 & Parte 2 — Layout da Aba `GRAPHICS` e Arquitetura (`-DG104C`)

- **Espaço disponível na aba `GRAPHICS` (`g99.cpp` / `OptionsList`):** a aba possuía apenas **5 linhas** (`LIGHTING`, `RESOLUTION`, `SHADOWS`, `SOFT SHADOWS`, `LEVEL DETAIL`) dentro de uma `GameOptionsList` rolável (`PH - 2·pad = 232·uk`, comportando ~5–6 linhas visíveis + rolagem nativa G9.5).
- **Escolha dos controles (zero assets novos):** reutilizamos `GameOptionsList::addButtonOption` (mesma infraestrutura de `PC CONTROLS | EDIT`), herdando automaticamente o visual Kroma Studio (`noble_pc_key` + `kInk`) e a escala uniforme da `G10.4a`:
  1. **`DISPLAY MODE`:** botão de ciclo `WINDOWED` ↔ `BORDERLESS`.
  2. **`WINDOW SIZE`:** botão de ciclo com a lista enumerada de `EnumDisplaySettingsW` do monitor atual (sem duplicatas/taxas de atualização, limitada ao que cabe na área útil no modo janela, incluindo tamanhos 16:9 comuns `1280×720`, `1600×900`, `1920×1080`, `2560×1440`, `3840×2160` quando couberem, e sempre a resolução nativa do monitor marcada com `*`, ex.: `1920X1080*`). No monitor de teste `1920×1080`, enumerou **7 modos**: `1024×768`, `1128×634`, `1280×720`, `1280×800`, `1600×900`, `1760×990`, `1920×1080*`.
  3. **`APPLY DISPLAY`:** `CURRENT` (sem pendência) ou `APPLY` (latão `kBrass` quando há mudança selecionada).
- **Aplicação imediata segura + Confirmação com reversão de 10 s (`KEEP DISPLAY SETTINGS?`):**
  - Ao clicar `APPLY`, o pedido é enviado à thread Win32 (`WM_G104C_APPLY`), que aplica `SetWindowPos` (ou `set_borderless` no modo sem bordas) e enfileira o redimensionamento de superfície (`g104b_req_surface_resize` → `EGL_FIXED_SIZE_ANGLE` + `Graphics::queueScreenResize` na thread GL, **preservando 100% o `EGLContext`**).
  - Após a superfície assentar (4 quadros), abre-se o modal nativo centralizado (`Window` com `UIComponent::setSize(SW, SH)` em `OriginApplication::topLayer` `0x18290a8`, mesmas 4 texturas provisórias): título `KEEP DISPLAY SETTINGS?`, contagem regressiva ao vivo (`REVERTING IN 10..1 SECONDS`) e botões `KEEP` (`Enter` ou clique) e `REVERT` (`Esc` ou clique).
  - **Confirmar (`KEEP` / `Enter`):** grava `[window]` em `startup.ini` (respeitando `--size`, que nunca sobrescreve o arquivo).
  - **Não confirmar (10 s) ou `REVERT` / `Esc`:** reverte automaticamente ao tamanho, posição e modo anteriores.
- **Sincronismo com `Alt+Enter`:** contador atômico `g104c_seq` (atualizado após `g_game_w/h` na thread GL e em `set_borderless`) mantém `DISPLAY MODE` e `WINDOW SIZE` sincronizados em tempo real após qualquer `Alt+Enter`.
- **Arquivos tocados (todos sob `#ifdef G104C`):** `src/platform.cpp`, `src/g99.cpp`, `src/g96d.cpp`, `build.sh`.

---

## 3. Tabela de Aceite

### A. Critérios Automáticos (cópias isoladas, `--audio-null`, sem rede, sem Google Play)

| # | Critério | Resultado | Evidência (`build/g104c.exe`) |
|---|---|---|---|
| **A1** | `exit 0`, `astc_failures=0`, `shaders failed=0`, sem imports não implementados | **PASS** | 100% das execuções com `exit=0`, `astc_failures=0`, `shaders failed=0`, `(none)` |
| **A2** | Varredura da Parte 0 com tabela por tela e proporção + capturas | **PASS** | §1 acima + capturas em `logs/g10/g10_4c/parte0/shots/` (`1920×1080`, `1920×1200`, `3440×1440`) |
| **A3** | Aba `GRAPHICS` em 16:9, 16:10 e 21:9 proporcional/legível; demais abas idênticas à `g104b` em `1280×720` e `1920×1080` | **PASS** | `GAME` tab SHA-256 **idêntica** (`1280×720`: `3C2AE7FF3A6C`; `1920×1080`: `C67E525894B1`, 0 pixels diferentes); `GRAPHICS` limpa em `1280×720`, `1920×1080`, `1920×1200` e `3440×1440` |
| **A4** | Troca de tamanho pelo menu (>= 4 tamanhos) + 3 ciclos janela ↔ sem bordas com log de `Global::screenWidth/Height` | **PASS** | `T104c_final`: `1600×900` → `1760×990` → `1920×1080*` → `1280×720` → `BORDERLESS 1920×1080` + 3 ciclos completos (`recreates=1..8`, `EGLContext preserved`, `Global::screenWidth=569 screenHeight=320`) |
| **A5** | Persistência `[window]` + fallback para arquivo inválido ou monitor trocado | **PASS** | `T104c_final` salvou `[window]` e `T104c_reopen_final` restaurou exato (`1780×1001 at 62,0 mode=borderless` → `1920×1080` nativo); `T104c_invalid` e `T104c_offmon` (`88888,88888`) caíram limpos para `1600×900` em `(152,50)` |
| **A6** | Sincronismo `Alt+Enter` ↔ controle do menu | **PASS** | `T104c_final`: `Alt+Enter` com Opções abertas disparou `G10.4c sync` e atualizou `DISPLAY MODE`/`WINDOW SIZE` ao vivo (`WINDOWED` ↔ `BORDERLESS`) |
| **A7** | Reversão de 10 s (`Manter?`): timeout reverte; `KEEP` confirma e grava | **PASS** | `T104c_final`: modal centralizado `KEEP DISPLAY SETTINGS?` (`13.4647s` → `23.4643s`, `timeout 10s`) reverteu limpo para `1600×900 at (152,50)`; cliques diretos em `KEEP` confirmaram e gravaram `[window]` |
| **A8** | Hub, mapa e batalha com Modo Diretor após trocas; Opções/`PC CONTROLS` proporcionais | **PASS** | `T104c_battle_g4`: batalha + `F8` + `TAB` (`HERO [1/10]`, `PAUSED \| ORBIT`) em `1920×1080` sem bordas após troca pelo menu (`G104c-T104c_battle_g4-02-battle-dir-after-switch.png`) |
| **A9** | Frame time em batalha vs `g104b` (`< 0,5 ms`) + sessão 5 min com 15 trocas pelo menu sem vazamento | **PASS** | Batalha: **`16,45 / 16,67 ms`** (`+0,02 / -0,06 ms` vs `g104b` `16,43 / 16,73 ms`); `T104c_stress5m` (5 min, `17.557` qd, **`recreates=15`** pelo menu): `WS 397,4 → 332,9 MB`, `Handles 335 → 329`, `players 44/42`, `underruns=0`, zero vazamento |
| **A10** | `RESOLUTION` + `LIGHTING` combinados + troca de tamanho pelo menu sem bug G4 | **PASS** | `T104c_battle_g4`: `RESOLUTION=LOW` + `LIGHTING=HIGH` + troca para `BORDERLESS 1920×1080` pelo menu sem encolhimento (`G104c-T104c_battle_g4-01-g4-check-opt.png`) |

### B. Critérios Pendentes de Teste Físico do Usuário (em acesso remoto)

| # | Critério | Status |
|---|---|---|
| **B11** | Troca de tamanho e modo no monitor real, com DPI do Windows em 125%/150%/200% e proporção ≠ 16:9 (se disponível) | **PENDENTE (teste físico)** |
| **B12** | Sensação física de mouse, mira e câmera após cada troca | **PENDENTE (teste físico)** |
| **B13** | Música sem corte ou estalo durante a troca pelo menu | **PENDENTE (teste físico)** |

---

## 4. O Que NÃO Foi Testado e Integridade

- **Não testado:** monitor físico acima de `1920×1080` ou fora de 16:9 em tela cheia nativa, DPI Windows em `125%/150%/200%`, ambiente multimonitor, audição física durante a troca (testes com `--audio-null`), e edifícios 3D do Hub (Armory/Barracks/Battle Cards) por script na Parte 0.
- **Diff:** `logs/g10/g10_4c/G10_4C.diff` · **Hashes:** `logs/g10/g10_4c/G10_4C_HASHES.sha256` · **Capturas:** `logs/g10/g10_4c/shots/` e `logs/g10/g10_4c/parte0/shots/`.
- **Integridade antes/depois:** `kroma-studio` **28/28 OK**; protegidos **126/128 OK** (apenas `run/data/internal/data.fm` e `run/controls.ini` dos testes físicos anteriores; `run/startup.ini` real intocado). Nenhum commit, push ou upload.
