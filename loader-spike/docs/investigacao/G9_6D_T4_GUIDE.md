# G9.6d — Roteiro T4 (teste físico do usuário em `build/g96d3c.exe`)

Data: 2026-12-10  
Build: `build/g96d3c.exe` (`330e3616…6206`)  
Ambiente: cópia isolada do perfil e do `controls.ini` em `logs/g9/g96d3c/run-copy-T4/` (os originais em `run/` nunca são tocados).  
Log gravado em: `logs/g9/g96d3c/run-T4.log`.

---

## Como abrir

Execute o script de lançamento (duplo clique ou pelo terminal):
```bat
E:\noblemen_pc_research\loader-spike\logs\g9\g96d3c\run-t4-manual.bat
```
*(Ele cria a cópia em `logs/g9/g96d3c/run-copy-T4/` na primeira execução e abre `build/g96d3c.exe` apontando `--run-dir` e `--controls-ini` apenas para essa cópia.)*

---

## Passo a passo do que clicar e observar

### Preparação (chegar na janela `PC CONTROLS`)
1. No Hub, clique no ícone de **Opções** (engrenagem no canto superior direito) → **OPTIONS** → aba **CONTROLS**.
2. Clique em **EDIT** na primeira linha (**`PC CONTROLS | EDIT`**).
3. Confirme visualmente a janela `PC CONTROLS` (moldura de couro, cantoneiras, pergaminho, `MOVEMENT` e `COMBAT` visíveis).

---

### Teste 1 — Roda do mouse (fora e durante a captura)
1. **Fora da captura:** posicione o cursor sobre a lista de ações e gire a **roda do mouse** para baixo e para cima.
   - **Sucesso:** a lista rola suavemente até `AMMO`, `MELEE`, `INTERFACE` e `LOADER` (`PC MODE`, `SCREENSHOT`) e volta ao topo, sem abrir captura nem clicar acidentalmente em nenhuma célula.
2. **Durante a captura:** clique em **`RELOAD`** (`R`) para aparecer **`PRESS A KEY`**, e então gire a **roda do mouse**.
   - **Sucesso:** a captura **não** vincula a roda; o topo mostra **`MOUSE WHEEL NOT SUPPORTED`** em vermelho e a célula continua em **`PRESS A KEY`**.
3. Aperte **`Esc`** uma vez.
   - **Sucesso:** cancela somente a captura (`RELOAD` volta a mostrar `R`), sem fechar a janela `PC CONTROLS`.

---

### Teste 2 — `Alt+Enter` (tela cheia sem borda ↔ janela)
1. **Com `PC CONTROLS` aberto (fora da captura):** aperte **`Alt+Enter`** para ir a borderless fullscreen e depois **`Alt+Enter`** novamente para voltar a janela.
   - **Sucesso:** a janela alterna sem travar e o layout permanece alinhado; clicar em **`RELOAD`** depois continua abrindo **`PRESS A KEY`** normalmente.
2. **Durante a captura:** com **`RELOAD`** em **`PRESS A KEY`**, aperte **`Alt+Enter`**.
   - **Sucesso:** alterna tela cheia/janela **sem** capturar `ALT` nem `ENTER` como tecla da ação (ou recusa `ALT` se pressionado antes, sem vincular nada). Aperte **`Alt+Enter`** de volta se quiser e **`Esc`** para sair da captura.

---

### Teste 3 — `Alt+Tab` (perda e retorno de foco)
1. **Durante a captura:** clique em **`RELOAD`** (`PRESS A KEY`) e aperte **`Alt+Tab`** para trocar para outra janela do Windows (ex.: Explorer ou bloco de notas).
2. Volte para a janela **`Noblemen: 1896`** (`Alt+Tab` ou clique na barra de tarefas).
   - **Sucesso:**
     - `Alt+Tab` **não** vincula `TAB` nem `ALT` a `RELOAD`;
     - A captura foi **cancelada automaticamente** pela perda de foco (`RELOAD` voltou para `R`, não fica preso em `PRESS A KEY`);
     - Nenhuma tecla fica presa; clicar em células, rolar com a roda e usar setas (`←`/`→`/`↑`/`↓`) entre `KEY 1` e `KEY 2` continuam funcionando normalmente.

---

### Teste 4 — Fluxo rápido real (`APPLY` + `.bak` + `Esc` duplo, opcional mas recomendado)
1. Clique em **`RELOAD`** e aperte **`Z`** → aperte **`Esc`** uma vez → confirme **`ESC AGAIN TO DISCARD`** no topo (janela continua aberta).
2. Clique em **`APPLY`** → a janela fecha.
3. Reabra **`PC CONTROLS | EDIT`** → confirme que **`RELOAD`** agora mostra **`Z`**.
4. Clique em **`DEFAULT ALL`** → clique em **`APPLY`** → fecha.
5. Feche o jogo normalmente (`Alt+F4` ou botão fechar da janela).

---

## O que confirma falha (anotar para corrigir)
- Roda do mouse não rolar a lista de `PC CONTROLS` ou vincular uma tecla durante a captura.
- `Alt+Enter` ou `Alt+Tab` ser capturado como `ALT`/`ENTER`/`TAB`, deixar a captura travada em `PRESS A KEY` ou deslocar a área de clique das células/botão direito.
- Qualquer travamento, queda ou tecla presa após voltar do `Alt+Tab`.

Ao terminar, basta me dizer o que observou (e eu leio `logs/g9/g96d3c/run-T4.log` e `logs/g9/g96d3c/run-copy-T4/` para conferir os registros e os `.bak`).
