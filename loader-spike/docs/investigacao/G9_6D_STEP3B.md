# G9.6d — Passo 3b: captura de tecla e mouse, Backspace, conflito, botão direito, DEFAULT ALL e lista pendente (sem gravar)

Data: 2026-12-10
Build: `build/g96d3b.exe` (`42f04b8cf5f08e816482dca32cb419c2165108e98a0f4d4bfacc8f8495e88d4c`, alvo `OUT=g96d3b` com `-DG96D3B` sobre `-DG96D3A`).
Status: **entregue para aceite do 3b** (sem gravação em `controls.ini`; passo 3c não iniciado).

## 1. O que entrou no 3b (somente acréscimos sob `#ifdef G96D3B`)

- **Lista pendente em memória (`g_rows`):** carregada das ligações ativas (`platform_action_row_codes`) ao abrir o painel; nenhuma gravação em disco (`APPLY` e `CANCEL` apenas registram no log e avisam na faixa de status que não salvam no 3b).
- **Captura de tecla e mouse (`h_lbrel` → `start_capture` → `handle_capture_event`):**
  - Clicar (`flag 1`) numa célula `pcmap:<ação>:<1|2>` inicia a captura (`PRESS A KEY`, destaque âmbar `0x9B824E`, texto `kParch`, aviso na faixa superior do pergaminho). `pause` (`ESC (FIXED)`) não entra em captura.
  - Aceita `A-Z`, `0-9`, `F1-F12`, `SPACE`, `SHIFT`, `CTRL`, `TAB`, `APOSTROPHE`, `SCROLLLOCK`, `MOUSE1`, `MOUSE2`, `MOUSE3`.
  - Recusa durante a captura (mostra o motivo em vermelho na faixa superior e mantém a captura ativa): `ENTER`, `ALT`, setas (`UP/DOWN/LEFT/RIGHT`), `PageUp`/`PageDown`, `Ctrl+Shift+F9..F12` e roda do mouse. `Alt+Enter`, `Alt+F4` e `Alt+Tab` nunca entram em captura.
  - `Esc` durante a captura cancela somente a captura sem fechar a janela; fora da captura, fecha a janela normalmente.
  - Auto-cancelamento da captura em perda de foco (`WM_ACTIVATE`/`WM_KILLFOCUS`), minimização (`WM_SIZE`), fechamento do painel ou entrada em batalha (`g96d_frame`).
- **Backspace:** limpa a célula para `"NO KEY"` — exceto `pc_mode` (nunca vazio), `pause` (`ESC (FIXED)`) e a última tecla restante de uma ação de movimento (`move_*` pode ficar com uma das duas teclas, nunca sem nenhuma).
- **Conflito:** a nova ação assume a tecla e a anterior fica sem tecla (`"NO KEY"`, célula vermelha `0xE8B8B2` / tinta `0x9B2820` + aviso no topo com a contagem de ações sem tecla). Se retirar a tecla deixasse uma ação protegida vazia (`pc_mode` ou última tecla de `move_*`), a captura recusa com `"USED BY <AÇÃO> (REQUIRED)"`.
- **Botão direito sobre uma célula (fora da captura):** usa `Sprite::hitTest` (slot `0x690`, com conversão de coordenadas para UI bottom-up e checagem de recorte na `g_plist`) para restaurar a ação clicada ao padrão na lista pendente (respeitando ações protegidas).
- **`DEFAULT ALL` (`pcf:default_all`, `flag 1`):** carrega os 21 padrões na lista pendente, limpa conflitos e atualiza todas as células sem gravar em disco.
- **Navegação por teclado entre `KEY 1` e `KEY 2` (`handle_nav_key`):** setas chamam `FocusManager::moveFocus` na lista (`g_plist`) e destacam visualmente a célula focada (`0xFFE6A8`).

## 2. Arquivos alterados e evidências

- `loader-spike/build.sh` (alvo `OUT=g96d3b`)
- `loader-spike/src/loader.cpp` (`BACKSPACE`/`BACK`, comandos de teste `rclick`/`mclick` em `--cmd-file`, sob `#ifdef G96D3B`)
- `loader-spike/src/platform.cpp` (`platform_action_row_codes`, `platform_key_display`, `platform_key_accepted`, roteamento de captura/clique direito/navegação no `wndproc` e `g96d_frame()` em `sh_eglSwapBuffers`, sob `#ifdef G96D3B`)
- `loader-spike/src/g96d.cpp` (lógica completa do 3b sob `#ifdef G96D3B`, limpeza de ponteiros nos destrutores `h_wd2/h_wd0/h_gd2/h_gd0`)
- Diff completo: `logs/g9/g96d3b/G9_6D_STEP3B.diff` (856 linhas)
- Hashes da entrega: `logs/g9/g96d3b/G9_6D_STEP3B_HASHES.sha256`

## 3. Testes na janela real (`T3b1` → `T3b3`)

Rodados sem pedir foco, com aviso prévio ao usuário, em cópia isolada do perfil e de `controls.ini`, sem rede e sem Google Play:

- **`T3b1`** (`g96d3b-T3b1-ca2304d0.exe`, preservada em `logs/g9/g96d3b/`): exit 0; revelou que `ScrollingFocusManager::moveFocus` travava o deslocamento horizontal (trocado para `FocusManager::moveFocus` direto) e ajustou as coordenadas de clique do roteiro.
- **`T3b2`** (`g96d3b-T3b2-050c1df8.exe`, preservada em `logs/g9/g96d3b/`): exit 0; 7 de 8 etapas perfeitas; revelou eixo Y invertido no `hitTest` do clique direito (corrigido para `*p3b_unrot_h - ...`).
- **`T3b3`** (`build/g96d3b.exe`, `42f04b8c…`): **exit 0**, todas as 8 etapas com capturas distintas (`logs/g9/g96d3b/shots/T3b3-01-open.png` a `08-default-all.png`) e `controls.ini: OK` (zero gravações):
  1. `01-open`: abertura limpa do painel (visual 3a preservado).
  2. `02-nav`: setas moveram o foco no `FocusManager` entre `KEY 1` e `KEY 2` (`pcmap:move_forward:2` → `move_back:2` → `move_back:1` → `move_back:2`), com destaque visual.
  3. `03-capture-refused`: clique em `RELOAD` abriu captura (`PRESS A KEY`); `ENTER` e `UP` recusados com motivo visível, mantendo captura.
  4. `04-bound-key-mouse`: `ESC` cancelou só a captura (painel permaneceu aberto); `RELOAD` → `Z`; `TAKE COVER` → `MIDDLE MOUSE` (`mclick`).
  5. `05-backspace-refused`: `BACKSPACE` limpou `AIM` (`NO KEY` vermelho) e `MOVE FORWARD KEY 2` (`NO KEY`, permitido pois `KEY 1 = W` ficou); `BACKSPACE` em `MOVE FORWARD KEY 1` recusado (`MOVE FORWARD NEEDS AT LEAST ONE KEY`).
  6. `06-conflict`: `FIRE` tentando `W` recusado (`USED BY MOVE FORWARD (REQUIRED)`); `FIRE` pegando `Z` deslocou `RELOAD` para `NO KEY` vermelho com faixa `2 WITHOUT KEY (RELOAD TAKEN BY FIRE)`.
  7. `07-rclick-reset`: clique direito em `FIRE`, `RELOAD` e `MOVE FORWARD` restaurou cada ação ao padrão (`LEFT MOUSE`, `R`, `W/UP`), mantendo `AIM` (`NO KEY`) e `TAKE COVER` (`MIDDLE MOUSE`).
  8. `08-default-all`: `DEFAULT ALL` restaurou todas as 21 ações na lista pendente e limpou conflitos; `APPLY`/`CANCEL` apenas registrados no log; `ESC` fechou o painel; `controls.ini` intacto.

## 4. Integridade e limites

- Arquivos protegidos: **117/117 OK** (`logs/g9/g96d3b/after/PROTECTED_CHECK.txt`, incluindo `build/g96d3a.exe`, perfil real, `run/*.ini`, `liborigingame.so` e os 9 APKs).
- Pasta de referência `kroma-studio`: **28/28 OK** (`logs/g9/g96d3b/after/KROMA_CHECK.txt`).
- Roda do mouse, `Alt+Enter` e `Alt+Tab` físicos ficam para a T4.
- Sem commit, push ou upload. Parado aguardando aceite do 3b antes de iniciar o 3c.
