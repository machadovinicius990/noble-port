# G9.9b — Abas Temáticas (GAME / CONTROLS / GRAPHICS / OTHER), Navegação `Q`/`E` e Limpeza de Itens Redundantes

- **Build entregue:** `build/g99b.exe` (`f11f8bf1afa6d8b951e49b15d9bd5f5b7a86e5e4c7136f193599e09419331665`, `-DG99B` sobre `-DG99`).
- **Intermediárias preservadas em `logs/g9/g99b/`:** `g99b-T99ba-2ede8669.exe` (índice de rótulo off-by-1) e `g99b-T99bb-9c5f8206.exe` (antes de incluir `LEVEL DETAIL` em `GRAPHICS`).
- **Diff:** `logs/g9/g99b/G9_9B.diff` · **Hashes:** `logs/g9/g99b/G9_9B_HASHES.sha256`.

## 1. O que mudou

1. **Navegação entre abas por `Q` e `E`:**
   - Em `src/platform.cpp`, quando `OptionsWindow` está aberta e a janela `PC CONTROLS` **não** está aberta (`g99b_options_open()`), `Q` enfileira passo `-1` e `E` passo `+1` (consumindo `WM_KEYDOWN`/`WM_KEYUP` para nunca vazar para munição/melee em batalha).
   - Em `src/g99.cpp` (`g99b_frame()`), a fila é drenada na thread do jogo chamando `ToggleManager::selectPrevious(true, true)` (`0xe23920`) / `ToggleManager::selectNext(true, true)` (`0xe237e0`) sobre `(uint8_t*)ow + 0xf38`, com wrap-around completo (`GAME` ↔ `CONTROLS` ↔ `GRAPHICS` ↔ `OTHER`).
   - Dica discreta `"Q / E: SWITCH TABS"` adicionada no canto inferior esquerdo do rodapé (`x = 48 u, y = 11 u`, cor `0xC8BAA0`), livre da cantoneira de latão.

2. **Reorganização das 4 abas por tema (mantendo handlers 100% originais):**
   - `OptionsWindow::getTab` (`0x16b10b8` → `0x1257900`) exibe **`GAME`** no lugar de `App` e **`GRAPHICS`** no lugar de `Data`, restaurando o nome interno (`btn + 0x50`) para `"App"` / `"Data"` para preservar o roteamento nativo.
   - **`GAME`** (`App`): mantém **`SOUND`** e **`MUSIC`**; remove itens mobile/nuvem e gráficos movidos.
   - **`CONTROLS`**: preservada intacta (`PC CONTROLS | EDIT` no topo, `CONTROLLER`, `SENSITIVITY`, `QUICK TURN`, `LOOK: INVERSE X/Y`, `AUTO ATTACK`, `AUTO AIM`; em batalha, ordem original).
   - **`GRAPHICS`** (`Data`): popula as 5 opções gráficas nativas (**`LIGHTING`**, **`RESOLUTION`**, **`SHADOWS`**, **`SOFT SHADOWS`**, **`LEVEL DETAIL`**) com os handlers originais, substituindo `SAVE/LOAD: SERVER DATA`.
   - **`OTHER`**: mantém **`RESET DATA`** e remove itens redundantes/mobile.

3. **Itens redundantes removidos no PC:**
   - De `GAME`: `GOOGLE PLAY`, `NOTIFICATIONS`, `BATTERY SAVER` (além das 5 linhas gráficas movidas para `GRAPHICS`).
   - De `DATA` (substituída por `GRAPHICS`): `SAVE: SERVER DATA`, `LOAD: SERVER DATA`.
   - De `OTHER`: `BUG REPORT`, `PURCHASES` (`RESTORE`), `RESTORE CODE`, `PRIVACY POLICY`.

## 2. Testes (`T99bc` 1280×720 e `T99bc1600` 1600×900)

- **Ambiente:** janelas sem foco com aviso prévio, cópias isoladas de perfil (`data.fm`, `bootup_graphics_prefs.dat`) e `controls.ini`, sem rede e sem Google Play.
- **`T99bc` (1280×720, `logs/g9/g99b/run-T99bc.log`):** `exit 0`, `astc_failures=0`, `shaders failed=0`, `unimplemented imports: (none)`.
  - Hub: `GAME` (`SOUND`, `MUSIC`) → `E` → `CONTROLS` → `E` → `GRAPHICS` (5 opções) → `E` → `OTHER` (`RESET DATA`) → `E` → wrap exato para `GAME` (hash idêntico a `01-hub-game`) → `Q` → wrap exato para `OTHER` (hash idêntico a `04-hub-other`).
  - `PC CONTROLS` por cima: `E` pressionado com `PC CONTROLS` aberto não trocou a aba atrás; primeiro `Esc` fechou `PC CONTROLS` voltando exatamente à aba `CONTROLS` (hash idêntico a `02-hub-controls`); segundo `Esc` fechou Opções voltando ao Hub.
  - Batalha 3D: `Esc` abriu Opções direto com `RETREAT` + `CONTINUE` + `Q / E: SWITCH TABS`; `E` ciclou todas as 4 abas sem vazar input para combate; `RETREAT` → `Esc` cancelou → `CONTINUE` retomou batalha.
- **`T99bc1600` (1600×900, `logs/g9/g99b/run-T99bc1600.log`):** `exit 0`, todas as 4 abas legíveis e proporcionais.

## 3. Integridade

- **Protegidos:** `121 / 121 OK` (`logs/g9/g99b/after/PROTECTED_CHECK.txt`).
- **Referência `kroma-studio`:** `28 / 28 OK` (`logs/g9/g99b/after/KROMA_CHECK.txt`).
- Sem commit, push ou upload. Aguarda aceite do usuário.
