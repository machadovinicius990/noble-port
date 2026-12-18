# G9.9 — Reskin visual do menu de Opções (estilo Kroma Studio, 4 texturas provisórias)

Data: 2026-12-11  
Build: `build/g99.exe` (`1557f8f40b93c3a97748d8ebae5b63d78e18c4107f1713fa3a1cc40b7da8fdb3`, alvo `OUT=g99` com `-DG99` sobre `-DG98`).  
Status: **entregue para aceite visual da G9.9** (sem alteração de handlers, abas nativas ou salvamento).

## 1. O que entrou na G9.9 (somente acréscimos sob `#ifdef G99`)

- **Reutilização integral das 4 texturas provisórias aprovadas** (`src/g96d3a_tex.h`: `noble_pc_frame_t`, `noble_pc_corner_*`, `noble_pc_parch`, `noble_pc_key`); nenhuma textura nova adicionada (troca para texturas definitivas fica para passo único posterior).
- **Novo módulo `loader-spike/src/g99.cpp`** (5 ganchos de vtable conferidos antes da troca):
  - `OptionsWindow::initAssets` (`0x16b1090`): aplica moldura de couro na pele 1000 (`9-slice 24`), insere pergaminho repetido (`noble_pc_parch`) exatamente atrás da `OptionsList` via `DisplayObject::getChildIndex` (`0xd3a500`) + `addChildAt` (`0xd39900`) para ficar acima da vinheta escura, adiciona as 4 cantoneiras de latão (`40×40`), ativa `List::useClippingMask(true)` na `OptionsList` e estiliza `CONTINUE` (elemento `1002`) como botão de latão (`kBrass` + `kInk`), deslocado para `SW - 132 u` para ficar livre da cantoneira inferior direita.
  - `OptionsList::getLabel` (`0x162c638`): recolore todos os rótulos de opção para tinta escura (`kInk` `0x1E1813`).
  - `OptionsList::getButton` (`0x162c640`) e `OptionsList::getToggleButton` (`0x162c648`): aplicam a pele `noble_pc_key` (`9-slice 8`, creme `0xFFFFFF`) com texto em tinta escura (`kInk`), preservando 100% dos handlers originais.
  - `OptionsList::getSlider` (`0x162c650`): mantém o `Slider` nativo (trilho escuro + marcador branco) sem recolorir, garantindo contraste sobre o pergaminho claro.
- **Acréscimos mínimos:** `src/g96d.cpp` (exporta `g96d_ensure_textures()` e `g96d_style_key_btn()`), `src/g98.cpp` (estiliza `RETREAT` com `kBrass` + `kInk` em `SW - 218 u`, alinhado a `CONTINUE`), `src/loader.cpp` (`g99_install`), `build.sh` (alvo `OUT=g99`).
- **Abas verticais de latão e banner:** mantidos fora da G9.9 (ficam para a fase `GAMEPAD`, conforme decisão da G9.6e). As 4 abas nativas (`APP`, `CONTROLS`, `DATA`, `OTHER`) e `GENERAL` nativa permanecem intactas.

## 2. Testes na janela real (`T99a` → `T99c` + `T99c1600`)

Todos rodados sem pedir foco, com aviso prévio ao usuário, em cópias isoladas do perfil e de `controls.ini`, sem rede e sem Google Play:

- **`T99a`** (`g99-T99a-3aa5fbac.exe`, preservada em `logs/g9/g99/`): revelou `setColorRecursive` escurecendo `ToggleButton`/`CONTINUE` e vinheta sobre o pergaminho (corrigidos no `T99b`).
- **`T99b`** (`g99-T99b-937df9ce.exe`, preservada em `logs/g9/g99/`): todas as 4 abas legíveis; revelou leve sobreposição de `CONTINUE` na cantoneira inferior direita (corrigida deslocando `CONTINUE` e `RETREAT` no `T99c`).
- **`T99c` (1280×720, exit 0):**
  - **Hub — 4 abas nativas:** `T99c-01-hub-app.png`, `02-hub-controls.png`, `03-hub-data.png`, `04-hub-other.png` (todos os itens, toggles, slider `SENSITIVITY`, botões `LOG IN`, `EDIT`, `SAVE`, `LOAD`, `SEND`, `RESTORE`, `USE`, `RESET`, `VIEW` e `CONTINUE` legíveis, zero barras pretas).
  - **`PC CONTROLS` por cima + ordem do `Esc`:** `T99c-05-hub-pccontrols-top.png` → `06-hub-closed-via-esc.png` (voltou ao Hub).
  - **Batalha — 4 abas com `RETREAT` + cancelamento + retomada:** `T99c-07-battle-app.png`, `08-battle-controls.png`, `09-battle-data.png`, `10-battle-other.png`, `11-battle-resumed.png` (`RETREAT` e `CONTINUE` livres da cantoneira, `RETREAT` → confirmação → `Esc` cancela → `CONTINUE` retoma a batalha).
- **`T99c1600` (1600×900 via `--size 1600x900`, exit 0):**
  - `T99c1600-01-1600-app.png`, `02-1600-controls.png`, `03-1600-data.png`, `04-1600-other.png`, `05-1600-pccontrols.png` — escala limpa, alinhamento e legibilidade preservados em 1600×900.

## 3. Integridade e evidências

- Diff completo: `logs/g9/g99/G9_9.diff` (268 linhas).
- Hashes da entrega: `logs/g9/g99/G9_9_HASHES.sha256`.
- Arquivos protegidos: **120/120 OK** (`logs/g9/g99/after/PROTECTED_CHECK.txt`, incluindo `build/g98.exe`).
- Pasta de referência `kroma-studio`: **28/28 OK** (`logs/g9/g99/after/KROMA_CHECK.txt`).
- Sem commit, push ou upload. Parado aguardando aceite visual da G9.9.
