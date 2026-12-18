# G10.4b — Janela Adequada ao Monitor, Persistência `[window]` e `Alt+Enter` em Resolução Nativa (`-DG104B`)

**Data:** 2026-12-12  
**Base:** `build/g104a.exe` (`ca1f5063…934a`)  
**Build entregue:** **`build/g104b.exe`** (`9a4af39aaedbfc303e9aafa29e5acb9fa6fe01ac5591b12ca1800b64ce596e5e`)  
**Referências:** `G10_4_NATIVE_RESOLUTION_STUDY.md` e `G10_4A_UNIFORM_UI_SCALE.md`.  
**G9.9d, G9.9j, G9.9k, G10.3a, G10.3b e G10.4a:** intactas; todas as mudanças desta etapa estão isoladas sob **`-DG104B`**.

---

## 1. O Que Foi Implementado (`-DG104B`)

- **Arquivos tocados:** `loader-spike/src/platform.cpp`, `loader-spike/src/loader.cpp` e `loader-spike/build.sh` (`OUT=g104b`). Nenhuma mudança em `RESOLUTION`/`LIGHTING`, áudio, HUD do Modo Diretor ou seletor de resolução no menu (G10.4c).
- **Tamanho padrão adequado ao monitor (`platform.cpp`):** sem `[window]` no `startup.ini` e sem `--size`, calcula um tamanho de janela confortável que cabe na área de trabalho (`rcWork`) respeitando a proporção do monitor e centralizado (no monitor de teste `1920×1080`, `WorkArea 1920×1040` → **`1600×900` em `(152, 50)`**, modo janela).
- **Persistência `[window]` no `startup.ini`:**
  - Chaves: `width`, `height`, `x`, `y`, `mode` (`windowed` / `borderless`).
  - Valida faixa (`640×360..7680×4320`), `mode` e presença em algum monitor atual (`MonitorFromRect(..., MONITOR_DEFAULTTONULL)`): ausente, inválido ou fora de qualquer monitor → cai no padrão sem travar.
  - `--size LxA` mantém prioridade absoluta e **nunca sobrescreve** `[window]` no `startup.ini`.
- **`Alt+Enter` em resolução nativa SEM recriar o contexto GL (`platform.cpp` + `loader.cpp`):**
  - Usa `MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST)` → `rcMonitor` (`WS_POPUP`, sem `ChangeDisplaySettings`).
  - Na thread GL (`sh_eglSwapBuffers`), preserva integralmente o `EGLContext` (todas as texturas, shaders, FBOs e texturas procedurais permanecem intactas!), destrói a `EGLSurface` antiga (`eglDestroySurface`), cria nova `EGLSurface` com `EGL_FIXED_SIZE_ANGLE` no tamanho nativo (preservando a razão de escala `RESOLUTION` ativa `sx × sy`, evitando o bug G4 / dupla escala), chama `glViewport` e invoca **`Graphics::queueScreenResize(tw, th)`** (`0xe88580`, nativo de `liborigingame.so`), atualizando `Global::screenWidth/Height`, `resolutionScaleX/Y`, viewport e `UIBounds::onScreenDimensionsChanged()`.
  - Indireção transparente (`g104b_eglMakeCurrent`, `g104b_eglQuerySurface`, `g104b_eglDestroySurface`, `sh_eglSwapBuffers`) garante zero vazamento de superfícies EGL.

---

## 2. Tabela de Aceite

### A. Critérios Automáticos (cópias isoladas, `--audio-null`, sem rede, sem Google Play)

| # | Critério | Resultado | Evidência (`build/g104b.exe`) |
|---|---|---|---|
| **A1** | `exit 0`, `astc_failures=0`, `shaders failed=0`, sem imports não implementados | **PASS** | 8/8 execuções com `exit=0`, `astc_failures=0`, `shaders failed=0`, `(none)` |
| **A2** | Padrão sem `[window]` e sem `--size` dentro da área de trabalho | **PASS** | `T104b_default`: monitor `1920×1080` (`WorkArea 1920×1040`) → **`1600×900` em `(152, 50)` windowed** |
| **A3** | Persistência (redimensionar/mover → fechar → reabrir) + ausente/inválido/fora de monitor | **PASS** | `T104b_persist1` salvou `1280×720` em `(120, 80)` → `T104b_persist2` restaurou exato; `T104b_invalid` e `T104b_offmon` (`99999,99999`) voltaram limpos para `1600×900` em `(152, 50)` |
| **A4** | `--size LxA` vence e não grava por cima de `startup.ini` | **PASS** | `T104b_cli` (`--size 1366x768`): abriu em `1366×768` e `CLI_INI_UNCHANGED=True` (SHA-256 idêntico) |
| **A5** | `Alt+Enter` ida e volta (3 ciclos): superfície vai a `1920×1080` nativo e volta ao tamanho/posição exatos | **PASS** | `T104b_altenter`: 3 ciclos completos (`1600×900 ↔ 1920×1080`, `EGLContext preserved`), retornando sempre a `window 152,50 1616×939, client 1600×900`; BMPs nativos `1920×1080` e `1600×900` |
| **A6** | Opções e `PC CONTROLS` abertas durante a troca: proporção e cliques OK | **PASS** | `T104b_altenter`: Opções aberta → `Alt+Enter` (`1920×1080`) → clique no slider `MUSIC VOLUME` (`100% → 14%`) → abriu `PC CONTROLS` em `1920×1080` → `Alt+Enter` de volta a `1600×900` limpo |
| **A7** | Hub, mapa e batalha com Modo Diretor após a troca | **PASS** | `T104b_altenter`: batalha + `F8` + `TAB` em `1920×1080` nativo (`G104b-T104b_altenter-07-battle-dir-native1080.png`) nítida e coordenadas exatas |
| **A8** | Tempo de quadro vs `g104a` (`< 0,5 ms`) + sessão 5 min com 10 trocas `Alt+Enter` sem vazamento | **PASS** | Batalha `1920×1080`: **`16,43 ms / 16,73 ms`** (`+0,01 / +0,06 ms` vs `g104a`); `T104b_stress5m` (5 min, `16.245` qd, `recreates=10`): `exit=0`, memória estabilizou/caiu (`WS 843 → 549,4 MB`), zero vazamento |
| **A9** | Resoluções `2560×1440`, `3440×1440`, `3840×2160` sem monitor físico | **REGISTRADO** | Cálculo de superfície com `--size` validado na G10.4/G10.4a; **tela cheia nativa nesses monitores NÃO foi testada** (monitor local é `1920×1080`) |

### B. Critérios Pendentes de Teste Físico do Usuário (em acesso remoto)

| # | Critério | Status |
|---|---|---|
| **B10** | `Alt+Enter` no monitor real (resolução nativa, DPI do Windows em 125%/150%/200%, proporção diferente de 16:9 se disponível) | **PENDENTE (teste físico)** |
| **B11** | Arrastar janela para outro monitor e ativar `Alt+Enter` usando o monitor certo | **PENDENTE (teste físico)** |
| **B12** | Sensação física de mouse, mira e câmera em tela cheia nativa + verificação audível de ausência de estalo no áudio durante a troca | **PENDENTE (teste físico)** |

---

## 3. O Que NÃO Foi Testado e Integridade

- **Não testado:** tela cheia nativa física em `2560×1440`, `3440×1440` e `3840×2160` (monitor local é `1920×1080`), DPI `125%/150%/200%`, multimonitor físico (B11) e audição física durante `Alt+Enter` (usuário em acesso remoto).
- **Diff:** `logs/g10/g10_4b/G10_4B.diff` · **Hashes:** `logs/g10/g10_4b/G10_4B_HASHES.sha256` · **Capturas:** `logs/g10/g10_4b/shots/`.
- **Integridade antes/depois:** `kroma-studio` **28/28 OK**; protegidos **126/128 OK** (apenas `run/data/internal/data.fm` e `run/controls.ini` dos testes físicos anteriores; `run/startup.ini` real intocado). Nenhum commit, push ou upload.
