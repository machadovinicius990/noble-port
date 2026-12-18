# G9.6d — Passo 3c: APPLY com validação, `.bak` numerado, gravação e recarga, CANCEL e `ESC AGAIN TO DISCARD`

Data: 2026-12-10
Build: `build/g96d3c.exe` (`330e3616d299fea0fdb7777518c09fc5e49fed7de5bfb6351b84bedc2fd16206`, alvo `OUT=g96d3c` com `-DG96D3C` sobre `-DG96D3B`).
Status: **entregue para aceite do 3c** (leitura pós-3c dos menus não iniciada; aguarda aceite).

## 1. O que entrou no 3c (somente acréscimos sob `#ifdef G96D3C`)

- **`APPLY` (`pcf:apply`, `flag 1`) → `handle_apply_btn()` → `platform_apply_bindings()`:**
  - **Validação estrita antes de tocar o disco:**
    1. Movimento (`move_forward`, `move_back`, `move_left`, `move_right`): cada ação deve manter pelo menos 1 tecla.
    2. `pause` (fixo em `ESC`) e `pc_mode` nunca podem ficar vazios.
    3. Nenhuma tecla duplicada entre quaisquer ações/colunas.
    4. Nenhuma tecla reservada (`ENTER`, `ALT`, `ESC` fora de `pause`).
    - Se qualquer regra falhar: **não grava nada**, **não cria `.bak`**, mantém a janela aberta e exibe o motivo em vermelho no topo (`g_status_lbl`).
  - **Se não há alterações pendentes:** fecha a janela limpa via `Window::close(g_win, true)` sem regravar `controls.ini` nem criar `.bak` redundante.
  - **`.bak` numerado + gravação + recarga:**
    1. Copia o `controls.ini` atual para `<ini>.bak` (depois `.bak.1`, `.bak.2`, ... via `g96_backup_name()`). Se o backup falhar, aborta sem alterar o arquivo.
    2. Grava `controls.ini` no formato 2 (preservando `look_sensitivity`).
    3. Recarrega a tabela ativa `g_bind` em memória (sob `g_bind_text_mx`) e agenda `release_held_inputs("PC CONTROLS APPLY")` na thread da janela (`platform_tick`).
    4. Fecha a janela com `Window::close(g_win, true)` (`0xd7dee0`).
- **`ESC` com alterações pendentes (`g96d_esc_key` → `handle_esc_key`):**
  - Sem alterações pendentes: fecha a janela imediatamente.
  - Com alterações pendentes: primeiro `Esc` mostra **`ESC AGAIN TO DISCARD`** em vermelho sem fechar; segundo `Esc` descarta tudo e fecha sem gravar. Qualquer edição/captura/clique direito/`DEFAULT ALL` desarma o aviso.
- **`CANCEL` (`pcf:cancel`, `flag 1` → `handle_cancel_btn`):**
  - Sem alterações pendentes: fecha a janela imediatamente.
  - Com alterações pendentes: primeiro clique mostra **`UNSAVED CHANGES - ESC OR CANCEL AGAIN`** em vermelho sem fechar; segundo clique (ou `Esc`) descarta e fecha sem gravar.

## 2. Arquivos alterados e evidências

- `loader-spike/build.sh` (alvo `OUT=g96d3c`)
- `loader-spike/src/platform.cpp` (`platform_apply_bindings`, `platform_send_back_key`, `g96d3c_release_req` em `platform_tick`, roteamento de `VK_ESCAPE` para `g96d_esc_key()` quando o painel está aberto, sob `#ifdef G96D3C`)
- `loader-spike/src/g96d.cpp` (`Window::close` `0xd7dee0`, `handle_esc_key`, `handle_cancel_btn`, `handle_apply_btn`, `g_discard_armed`, sob `#ifdef G96D3C`)
- Diff completo: `logs/g9/g96d3c/G9_6D_STEP3C.diff` (374 linhas)
- Hashes da entrega: `logs/g9/g96d3c/G9_6D_STEP3C_HASHES.sha256`

## 3. Testes na janela real (`T3c1`, `T3c2`, `T3c2val`)

Todos rodados sem pedir foco, com aviso prévio ao usuário, em cópias isoladas do perfil e de `controls.ini` (nunca no original), sem rede e sem Google Play:

- **`T3c1`** (`g96d3c-T3c1-e6ec2e61.exe`, preservada em `logs/g9/g96d3c/`): exit 0; `.bak`/`.bak.1`/gravação/recarga/avisos funcionaram, mas revelou que `push_back_key()` na thread do jogo não fechava `g_win` (corrigido para `Window::close(g_win, true)` diretamente na thread do jogo) e trocou `—` por `-` (fonte bitmap do jogo).
- **`T3c2`** (`build/g96d3c.exe`, `330e3616…`): **exit 0**:
  1. `T3c2-02-esc-warn.png`: após mudar `RELOAD` → `Z`, primeiro `Esc` exibiu `ESC AGAIN TO DISCARD` mantendo o painel aberto.
  2. `T3c2-03-esc-discard.png`: segundo `Esc` fechou o painel (voltou à aba `CONTROLS`), `controls.ini` idêntico (`OK`), nenhum `.bak` criado.
  3. `T3c2-04-cancel-warn.png` / `05-cancel-discard.png`: após reabrir (`RELOAD` continuava `R`), mudar `RELOAD` → `X` e clicar `CANCEL` mostrou `UNSAVED CHANGES - ESC OR CANCEL AGAIN`; segundo `CANCEL` descartou e fechou sem criar `.bak` e sem alterar `controls.ini`.
  4. `T3c2-06-after-apply1.png`: após editar `RELOAD=Z`, `TAKE COVER=MOUSE3`, `AIM=NO KEY`, `MOVE FORWARD KEY 2=NO KEY` e clicar `APPLY`, criou `controls.ini.bak` (hash `47f81210…` = cópia original byte a byte), gravou `controls.ini` (diff conferido: `move_forward = W`, `aim = `, `reload = Z`, `take_cover = MOUSE3`), recarregou em memória e fechou o painel.
  5. `T3c2-07-reopen-reloaded.png`: reabrir `PC CONTROLS` na mesma sessão exibiu ao vivo `MOVE FORWARD = W / NO KEY`, `AIM = NO KEY`, `RELOAD = Z`, `TAKE COVER = MIDDLE MOUSE` e `1 ACTION WITHOUT KEY: AIM`.
  6. `T3c2-08-after-apply2.png`: `DEFAULT ALL` + `APPLY` criou o backup numerado `controls.ini.bak.1` (`538b1c72…`, idêntico ao pós-APPLY 1), restaurou padrões em `controls.ini` (`fcc476bc…`), recarregou em memória e fechou o painel.
- **`T3c2val`** (`NOBLEMEN_G96D3C_TEST_BAD_APPLY=dup`, **exit 0**):
  - `T3c2val-01-val-refused.png`: `APPLY` recusou com `DUPLICATE KEY R (FIRE / RELOAD)` visível no topo, painel mantido aberto, `controls.ini: OK` (zero gravações) e `NO_BAK_AFTER_VAL_FAIL=OK`.

## 4. Integridade e limites

- Arquivos protegidos: **118/118 OK** (`logs/g9/g96d3c/after/PROTECTED_CHECK.txt`, incluindo `build/g96d3a.exe`, `build/g96d3b.exe`, `run/controls.ini` original, perfil real, `liborigingame.so` e 9 APKs).
- Pasta de referência `kroma-studio`: **28/28 OK** (`logs/g9/g96d3c/after/KROMA_CHECK.txt`).
- Roda do mouse, `Alt+Enter` e `Alt+Tab` físicos ficam para a T4.
- Sem commit, push ou upload. Parado aguardando aceite do 3c antes da avaliação de leitura dos outros menus.
