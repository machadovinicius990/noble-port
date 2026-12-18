# G11.0 — Estudo do Modo Tático no PC (Somente Leitura)

**Data:** 2026-12-12  
**Base de referência:** `build/g104c.exe` (`86e2194f…6d95`) e `E:\Project noble\analysys\x86_64\liborigingame.so`.  
**Escopo:** somente leitura estática e observação passiva em cópias isoladas (`--audio-null`, sem rede, sem Google Play). Nenhum código alterado, nenhuma build nova.  
**Legenda de evidência:** **C** = confirmado no código/disassembly/log/captura · **I** = inferência técnica · **ND** = não determinado.

---

## 1. Respostas às 10 Perguntas Técnicas

### 1.1 Entrada e saída do modo tático, flags, câmera e interface
- **Entrada/saída (`C`):** `Controls::onCommand(Event*)` (`0xefe6d0`) inverte a flag booleana **`env + 0xa98`** (`xorb $0x1, 0xa98(%rdi)` em `0xefe779`), após validar `Controls::canCommand()` (`0xf024b0`) e `GameTutorialCue`. No carregador atual (`loader.cpp:820`, `platform.cpp:667`), a ação `command` (`TAB` por padrão) enfileira `GC_COMMAND`, que invoca `Controls::onCommand(ctl, nullptr)` na thread do jogo; `Esc` (`A_PAUSE`) quando `g_command_mode == true` também sai do modo tático primeiro (`platform.cpp:674`).
- **Mudança de estado ao entrar (`C`):**
  1. Ativa modo mouse no `FocusManager::activateMouseMode(bool, bool, bool)` (`0xefe859`).
  2. Pausa a simulação automaticamente via `GamePauseWindow::pause()` (`0xefe902`) (pausa tática ativa).
  3. O carregador detecta `env+0xa98 != 0` (`loader.cpp:865`), publica `g_command_mode = true` (`platform.cpp:775`) e **solta o cursor** (`cursor_update`, `platform.cpp:593`), convertendo cliques esquerdos em toques no ponto do cursor.
  4. A câmera transita para a visão aérea tática (`env+0xaa4..0xaac`, `env+0x9fc`, `env+0xa00`) e o HUD de combate (mira/munição/cobertura) é substituído pela barra tática (`PLAY/PAUSE`, `INFO`, `RESET`, `X`, `◀`/`▶`, `TARGET`, `MOVE TO`, `STOP`, `FOLLOW`, `PROTECT`) e rótulos 2D sobre os esquadrões (`SquadCommandLabel`).
- **Ao sair (`C`):** chama `FocusManager::deactivate()` (`0xefeccc`), `GamePauseWindow::unpause()` (`0xefecdb`), limpa `env+0xa98`, e o carregador recaptura o cursor para o herói em terceira pessoa.

### 1.2 Entidades selecionáveis e mecanismo de seleção
- **Entidades (`C`):** a unidade de seleção é o **esquadrão (`Squad*`)**, enumerado em `Squad::activeSquads` (`0x18322d0`), incluindo infantaria, herói/oficiais (ex.: `JACKSON S. GRANT`, `MILO RANSOM`, `GUS MOTT` nas capturas) e unidades especiais/artilharia representadas por `SquadCommandLabel` (`Controls::addSquadCommandLabelFor(Squad*)` `0xeff4b0`).
- **Como a seleção funciona hoje (`C`):**
  - Cada esquadrão recebe um badge 2D clicável (`SquadCommandLabel`, construtor `0xf84270`) em `Layer2D`.
  - Clicar no badge dispara **`SquadCommandLabel::onToggle(Event*)`** (`0xf8a500`), que adiciona/remove o rótulo da lista estática **`SquadCommandLabel::selectedLabels`** (`0x1832758`, `std::list<SquadCommandLabel*>`) — **o motor já suporta seleção múltipla nativamente!**
  - Há também `SquadCommandLabel::setSelected(bool)` (`0xf8ade0`), `isSelected()` (`0xf8ae20`), `onPressAndHold(Event*)` (`0xf8ad60`), `selectNextSquad()` (`0xf8b920`) e `selectPreviousSquad()` (`0xf8b520`).
  - Clicar no badge de um esquadrão inimigo com aliados selecionados enfileira ordem de alvo (`GameAction::queueAction` em `0xf8a852`) em vez de selecioná-lo (`C`).

### 1.3 Ordens, eventos de toque e pontos de gancho
- **Ordens por botão nativo (`C`):** `Controls::onCommandHoldGround` (`0xeff990`, `STOP`), `onCommandRetreat` (`0xeffb30`), `onCommandClearWayPoints` (`0xeffce0`), `onCommandEntrench` (`0xeffec0`), `onCommandUntarget` (`0xf000e0`, `TARGET`), `onCommandFollow` (`0xf002f0`, `FOLLOW`), `onCommandDefend` (`0xf004c0`, `PROTECT`), `onCommandWeapon` (`0xeff7f0`).
- **Ordens no mapa (`C`):** quando `env+0xa98 != 0`, `Environment::onInput(InputEvent*)` (`0xf53d30`, checagem em `0xf542fd`) chama **`SquadCommandLabel::inputTap(float, float)`** (`0xf8b040`). Essa função projeta o toque 2D no terreno 3D e enfileira **`GameAction::queueAction(int, bool, float, float, float, float, float)`** (`0x113f040`, chamadas em `0xf8b169` e `0xf8b3a7`) para os esquadrões em `selectedLabels`, respeitando as flags modais estáticas: `pendingEntrench` (`0x1832750`), `choosingFiringArc` (`0x1832751`), `choosingFollowTarget` (`0x1832752`), `choosingDefendTarget` (`0x1832753`).
- **Ponto de gancho para mouse/teclado (`I`):**
  - **Botão direito para dar ordem (RTS clássico):** traduzir clique direito no mapa diretamente para `SquadCommandLabel::inputTap(gx, gy)` (ou toque sintético no ponto do cursor quando houver esquadrão selecionado).
  - **Teclas de ordem:** despachar diretamente os handlers `Controls::onCommand*` na thread do jogo (mesmo padrão seguro da `G6.4` `run_pc_commands`).

### 1.4 Câmera tática e interação com Modo Diretor e herói
- **Estado da câmera tática (`C`):** desmontagem de `SquadCommandLabel::scrollToPosition(Vec3)` (`0xf8b7d0`) comprova que a câmera tática usa campos diretos em `Environment`:
  - `env + 0xaa4`, `env + 0xaa8`, `env + 0xaac`: **`Vec3` offset de pan (X/Y/Z)** no terreno;
  - `env + 0x9fc`: **distância / zoom**;
  - `env + 0xa00`: **ângulo de inclinação (pitch)**;
  - `env + 0x7cc`: fator de suavização;
  - `env + 0x5b8`: `Camera*` (`Layer3D::camera`), atualizada por `env->syncView()` (vtable `+0xa28`).
  - O motor também possui `CameraController` (`0xac2300..0xac3e90`: `doCameraDrag`, `doCameraRotate`, `enablePinchZoom`, `onInput` checando `FocusManager::isMouseModeActive()` em `0xac2cca`).
- **WASD / Roda / Rotação (`I`):**
  - **WASD pan:** atualizar `env+0xaa4`/`0xaac` (ou `scrollToPosition`) proporcional a `dt` na thread do jogo, com limites do mapa.
  - **Zoom (roda do mouse):** ajustar `env+0x9fc` com clamp seguro (evitando gestos de 2 dedos).
  - **Rotação (Q/E ou arrasto do botão do meio):** ajustar ângulo horizontal da câmera tática (`ND`: verificar o offset exato de yaw tático no `Environment::syncView` antes de implementar rotação).
- **Interação com Modo Diretor (`C`):** confirmado no log passivo (`G9.9f toggle ignored (... tac=1)`): o Modo Diretor (`F8`) **já é bloqueado** enquanto `tac=1`, evitando qualquer conflito entre as duas câmeras. Ao sair do modo tático (`TAB`/`Esc`), a câmera volta automaticamente ao herói.

### 1.5 Entrada atual no carregador (`G6`, `G9.5`)
- **O que já funciona (`C`):**
  - `TAB` entra/sai do modo tático (`A_COMMAND` → `GC_COMMAND` → `Controls::onCommand`).
  - `Esc` sai do modo tático antes de abrir pausa (`platform.cpp:674`).
  - Cursor fica livre (`platform.cpp:593`) e clique esquerdo envia toque (`F_MOUSE`) nas coordenadas convertidas (`client_to_game`), permitindo clicar nos botões nativos e badges `SquadCommandLabel`, além de arrastar o mapa com botão esquerdo.
- **O que falha ou falta (`C`/`I`):**
  - **WASD não move a câmera tática** (com `g_command_mode=true`, `move_ok=false` e o teclado fica inoperante no modo tático).
  - **Roda do mouse não dá zoom** (`g95.cpp` só rola listas 2D).
  - **Botão direito não dá ordens** (clique direito não é tratado no modo tático).
  - **Sem caixa de seleção (marquee)**, sem atalhos de ordens (`Stop`/`Follow`/`Protect`/`Retreat`/`Entrench`), sem grupos de controle (`Ctrl+1..9`), sem atalho de pausa ativa (`Space`) ou velocidade (`1×/2×`).
- **Reaproveitável (`C`):** fila `queue_cmd`/`run_pc_commands` (`platform.cpp`/`loader.cpp`), `g_command_mode`, `controls.ini` (formato 2 com seção `[tactical]` futura, igual a `[director]`), e a conversão `client_to_game` + `Global::screenWidth/Height`.

### 1.6 Caixa de seleção (marquee)
- **Existe no motor? (`C`):** **Não.** Não há símbolo de caixa/retângulo de seleção em área em `liborigingame.so`.
- **O que seria preciso (`I`):**
  1. Ao arrastar botão esquerdo além de um limiar (ex.: `> 8 px`) sem estar sobre botão de UI, desenhar um retângulo 2D translúcido (`Fill` + bordas em `topLayer`, mesmo mecanismo já provado no `g99.cpp`/`g99f_director.cpp`, usando coordenadas lógicas `SW × SH` compatíveis com `G10.4a/b/c`).
  2. Ao soltar, iterar pelos `SquadCommandLabel` ativos (ou `Squad::activeSquads` projetados via matriz da câmera `Camera` / posição 2D do badge `DisplayObject`), testar quais aliados caem dentro do retângulo `(x0,y0)-(x1,y1)` e chamar `SquadCommandLabel::setSelected(true/false)` (`0xf8ade0`) sincronizando `SquadCommandLabel::selectedLabels` (`0x1832758`).
  3. **Atenção:** clique curto (`<= 8 px`) continua como clique normal (seleção única ou clique em UI); arrasto com botão do meio (ou direito se não houver seleção) pode ficar para pan de câmera.

### 1.7 Interface tática em 16:9, 16:10 e 21:9
- **Observação direta nas capturas (`C`):** em `1920×1080` (`G110-g110_1920x1080-01-tactical-ui.png`) e `3440×1440` (`G110-g110_3440x1440-01-tactical-ui.png`), toda a UI tática nativa é **100% responsiva**:
  - Topo esquerdo: `▶` (pausa ativa), `ⓘ` (expandir info), `↻` (resetar visão).
  - Topo centro: relógio (`02:06`), barras de moral/estrelas, bônus de cartas.
  - Topo direito: `✕` (sair do modo tático).
  - Base centro: `TARGET`, `MOVE TO`, `STOP`, `FOLLOW`, `PROTECT`; cantos inferiores `◀`/`▶` (esquadrão anterior/próximo).
  - Badges `SquadCommandLabel` acompanham a projeção 3D sem esticar nem cortar em 21:9.
- **O que observar com mouse (`I`):** em telas muito cheias de tropas, os badges `SquadCommandLabel` podem se sobrepor perto do topo (como visto em `3440×1440` atrás dos bônus de moral); atalhos de ciclo (`◀`/`▶`), caixa de seleção e grupos de controle resolvem essa limitação.

### 1.8 Atalhos, grupos de controle e conflitos
- **Já existem no motor (`C`):** alternar modo tático (`Controls::onCommand`), pausa tática (`onCommandPause`), próximo/anterior esquadrão (`selectNextSquad`/`selectPreviousSquad`), velocidade (`onGameSpeed`), auto-play (`onAutoPlay`), e as 8 ações `onCommand*`.
- **Seriam novos no carregador (`I`):** grupos de controle (`Ctrl+1..5` salvar / `1..5` selecionar / duplo toque centralizar via `scrollToPosition`), selecionar todos os aliados (`A` ou `Ctrl+A`), centralizar câmera (`C` ou duplo toque), pausa ativa (`Space`), zoom (roda), pan (`WASD`).
- **Conflitos (`C`/`I`):** como o modo tático só atua com `g_command_mode == true` (quando o herói não está sob controle e o Modo Diretor `F8` está bloqueado), as teclas internas do modo tático **não conflitam** com combate (`WASD`, `1..4`, `Space`, `Q`, `E`, `R`, `C`) nem com o Modo Diretor (`F8`, `P`, `H`, `TAB`, `Q`, `O`, `U`, `X`) — seguindo exatamente a política já validada da `G9.9j` (seção própria `[tactical]` em `controls.ini`; apenas a tecla de entrada `command` = `TAB` é compartilhada com combate e já existe).

### 1.9 Pausa ativa, velocidade de jogo, áudio e Modo Diretor
- **Pausa ativa (`C`):** `Controls::onCommand` pausa automaticamente ao entrar (`GamePauseWindow::pause()`), e o botão `▶` (`Controls::onCommandPause` `0xeff770`) alterna `pause()` / `unpause()` sem sair do modo tático!
- **Velocidade (`C`):** `Controls::onGameSpeed` (`0xefdd80`) / `refreshGameSpeed()` (`0xf01b20`) alternam a velocidade nativa de batalha (`Game3DEnvironment::setGameSpeed`).
- **Áudio (`C`):** conforme `G10.2`/`G10.3b`, `GamePauseWindow::pause()` chama apenas `SoundManager::pauseDelayedSounds(-1)` — música e sons em curso continuam tocando enquanto pausado, e novos efeitos param até despausar.
- **Modo Diretor (`C`):** `F8` é ignorado quando `tac=1`, evitando conflito de pausa/câmera.

### 1.10 Riscos
- **Multi-thread (`C`):** toda chamada a `Controls::onCommand*`, `SquadCommandLabel::*`, `env+0xaa4` e `GameAction::queueAction` **deve** ocorrer na thread do jogo (dentro do hook de `Environment::update`), nunca na thread Win32 — mesmo padrão já provado em `G6.4` e `G9.9k`.
- **Ponteiros de esquadrões/rótulos destruídos (`C`):** grupos de controle (`Ctrl+1..5`) não podem guardar `Squad*` ou `SquadCommandLabel*` sem revalidação a cada quadro contra `Squad::activeSquads` (`0x18322d0`) + `Squad::isDefeated()` (`0xf0ec90`) + leitura protegida (`ReadProcessMemory`), exatamente como na `G9.9k`.
- **Checksum de `GameAction` e multiplayer (`C`):** `GameAction::queueAction` (`0x113f040`) e `GameAction::addChecksum` (`0x113de80`) alimentam o lockstep multiplayer. Usar os próprios handlers nativos (`Controls::onCommand*`, `SquadCommandLabel::inputTap`, `SquadCommandLabel::onToggle`) mantém o fluxo de `GameAction` 100% íntegro. O carregador não usa rede (modo offline).
- **Save (`C`):** o modo tático em batalha não altera `data.fm` diretamente; apenas o resultado normal da batalha salva pelo fluxo do motor.

---

## 2. Mapa de Classes, Funções, Endereços e Flags

| Símbolo / Campo | Endereço / Offset | Papel | Evidência |
|---|---|---|---|
| `Environment + 0xa98` | `env + 0xa98` (`uint8_t`) | Flag `commandMode` (modo tático ligado/desligado) | **C** |
| `Environment + 0xaa4..0xaac` | `env + 0xaa4` (`Vec3`) | Offset de pan da câmera tática (`scrollToPosition`) | **C** |
| `Environment + 0x9fc` / `0xa00` | `env + 0x9fc`, `0xa00` (`float`) | Distância (zoom) e inclinação (pitch) da câmera tática | **C** |
| `Controls::onCommand(Event*)` | `0xefe6d0` | Entra/sai do modo tático (`pause`/`unpause`, `FocusManager`) | **C** |
| `Controls::canCommand()` | `0xf024b0` | Valida se o modo tático está permitido | **C** |
| `Controls::onCommandPause(Event*)` | `0xeff770` | Alterna pausa ativa dentro do modo tático | **C** |
| `Controls::onCommandHoldGround/Retreat/ClearWayPoints/Entrench/Untarget/Follow/Defend/Weapon` | `0xeff990`, `0xeffb30`, `0xeffce0`, `0xeffec0`, `0xf000e0`, `0xf002f0`, `0xf004c0`, `0xeff7f0` | Handlers nativos das ordens táticas | **C** |
| `Controls::onGameSpeed(Event*)` | `0xefdd80` | Alterna velocidade de jogo | **C** |
| `Controls::onAutoPlay(Event*)` | `0xefd980` | Alterna modo automático | **C** |
| `SquadCommandLabel::selectedLabels` | `0x1832758` (`std::list`) | Lista de esquadrões atualmente selecionados (multi-seleção) | **C** |
| `SquadCommandLabel::setSelected(bool)` / `onToggle` | `0xf8ade0` / `0xf8a500` | Seleciona/desseleciona badge de esquadrão | **C** |
| `SquadCommandLabel::inputTap(float, float)` | `0xf8b040` | Converte toque 2D no mapa em ordem `GameAction` | **C** |
| `SquadCommandLabel::scrollToPosition(Vec3)` | `0xf8b7d0` | Centraliza a câmera tática numa posição 3D | **C** |
| `SquadCommandLabel::selectNextSquad` / `Previous` | `0xf8b920` / `0xf8b520` | Cicla seleção entre esquadrões | **C** |
| `SquadCommandLabel::pendingEntrench/choosing*` | `0x1832750..0x1832753` | Flags de sub-modo de ordem (trincheira, arco, seguir, defender) | **C** |
| `Squad::activeSquads` | `0x18322d0` | Lista global de esquadrões vivos na batalha | **C** |
| `Environment::onInput(InputEvent*)` | `0xf53d30` | Despacha toques para `SquadCommandLabel::inputTap` quando `tac=1` | **C** |
| `GameAction::queueAction(...)` | `0x113f040` | Enfileira ordens táticas para a simulação | **C** |

---

## 3. Tabela "O Que Já Funciona / O Que Falta / Risco"

| Capacidade | O que já funciona hoje (`g104c.exe`) | O que falta para PC | Risco |
|---|---|---|---|
| **Entrar/sair** | `TAB` entra/sai; `Esc` sai antes de pausar; cursor liberado | Nada crítico (manter comportamento atual) | **Baixo** |
| **Selecionar esquadrão** | Clique esquerdo no badge `SquadCommandLabel` (já suporta multi-seleção em `selectedLabels`) e `◀`/`▶` | Clique simples para seleção exclusiva (e `Shift+clique` para somar), selecionar todos | **Baixo** |
| **Caixa de seleção (marquee)** | Não existe | Arrasto esquerdo com retângulo 2D em `topLayer` + teste de área contra badges/esquadrões aliados | **Médio** |
| **Ordens (mover/atacar/etc.)** | Clique nos 5 botões inferiores + toque no mapa/inimigo | Botão direito para mover/atacar direto no mapa (`inputTap`), atalhos de teclado para `STOP`/`FOLLOW`/`PROTECT`/`RETREAT`/`ENTRENCH` | **Baixo–Médio** |
| **Câmera tática** | Arrasto esquerdo (pan), botão `↻` (reset) | `WASD` pan contínuo (`env+0xaa4/0xaac`), roda do mouse para zoom (`env+0x9fc`), rotação opcional (`Q`/`E` ou botão do meio) | **Baixo–Médio** |
| **Pausa ativa & velocidade** | Botão `▶` na tela | Atalho `Space` para pausa ativa (`onCommandPause`) e tecla para velocidade (`onGameSpeed`) | **Baixo** |
| **Grupos de controle** | Não existe | `Ctrl+1..5` salvar / `1..5` selecionar / duplo toque centralizar (`scrollToPosition`) com revalidação por quadro | **Médio** |
| **Interface (16:9 / 16:10 / 21:9)** | 100% responsiva e legível em 16:9 e 21:9 | Dicas sutis de atalho nos botões ou barra de ajuda (opcional) | **Baixo** |

---

## 4. Opções de Implementação e Recomendação

| Opção | Descrição | Custo | Risco | Veredicto |
|---|---|---|---|---|
| **A — Só traduzir mouse/teclado em toques sintéticos** | Simular arrastos/pinças de 2 dedos para câmera/zoom e cliques em coordenadas de botões | Médio (pinça sintética é frágil; coordenadas de botões mudam por proporção) | **Médio–Alto** | Não recomendada para câmera/botões |
| **B — Chamar funções internas diretamente para tudo** | Chamar `Squad::addWayPoint`/`setTargetSquad` pulando `SquadCommandLabel` e `GameAction` | Médio | **Alto** (quebra `GameAction`/visuais de linha de ordem/flags modais) | Não recomendada para ordens |
| **C — Híbrida limpa (Recomendada)** | **Câmera:** `env+0xaa4/0xaac` (WASD) + `env+0x9fc` (roda) com clamp; **Botões/pausa/velocidade:** chamar `Controls::onCommand*` na thread do jogo; **Ordens no mapa (botão direito):** chamar `SquadCommandLabel::inputTap(gx, gy)` (que gera `GameAction` e linhas nativas); **Seleção/caixa/grupos:** usar `SquadCommandLabel::setSelected` + `selectedLabels` + `scrollToPosition` com revalidação por quadro | **Baixo–Médio** | **Baixo** | **RECOMENDADA** |

---

## 5. Plano Proposto em Subetapas (Menor Risco → Maior Risco, a validar pelo usuário)

1. **G11.1 — Câmera tática PC (WASD pan + roda zoom) + atalhos essenciais (`Space` pausa ativa, `1×/2×` velocidade, `◀`/`▶` ciclar esquadrão):**
   - *Aceite automático:* entrar em batalha → `TAB` → mover câmera via `WASD` (medir deslocamento de `env+0xaa4/0xaac`), dar zoom com roda (`env+0x9fc`), pausar/despausar com `Space` (relógio para/anda), sair com `Esc`/`TAB` sem vazamento para o herói nem quebra do Modo Diretor; capturas em `1920×1080` e `3440×1440`; `exit 0`, frame time `< 0,5 ms` diff.
   - *Teste físico:* sensação de velocidade/limites de pan e zoom.
2. **G11.2 — Botão direito para ordens (`inputTap`) + atalhos de ordens (`STOP`, `FOLLOW`, `PROTECT`, `RETREAT`, `ENTRENCH`):**
   - *Aceite automático:* selecionar esquadrão → clique direito no terreno gera waypoint/linha de ordem (log `GameAction::queueAction` + captura) → atalho `STOP` limpa ordem → sem interferir nos cliques de UI.
   - *Teste físico:* fluidez de dar ordens com botão direito em combate real.
3. **G11.3 — Caixa de seleção (marquee) + seleção exclusiva / `Shift` + grupos de controle (`Ctrl+1..5` / `1..5` / centralizar):**
   - *Aceite automático:* arrastar retângulo sobre 2+ esquadrões aliados seleciona ambos (`selectedLabels.size() >= 2`, captura do retângulo em `1920×1080` e `3440×1440`); salvar grupo `Ctrl+1`, desselecionar, recuperar com `1` e centralizar; destruir esquadrão do grupo sem crash.
   - *Teste físico:* ergonomia de caixa de seleção e grupos em batalha grande.
4. **G11.4 (opcional) — Ações remapeáveis da seção `TACTICAL MODE` em `PC CONTROLS` (`controls.ini [tactical]`):**
   - *Aceite automático:* seção visível e remapeável no editor da `G9.6d`/`G9.9j` sem conflitos com combate ou Modo Diretor.

---

## 6. O Que NÃO Foi Determinado (`ND`)

- Offset exato de rotação horizontal (yaw) da câmera tática em `Environment::syncView` (caso se deseje rotação `Q`/`E` além de pan/zoom).
- Limites exatos de borda do terreno para clamp de `env+0xaa4/0xaac` (se `Environment` expõe bounding box do mapa ou se basta ler os limites da `NavMesh`/terreno).
- Lista exata dos `int` action IDs internos passados a `GameAction::queueAction` para cada sub-ordem (desnecessário se usarmos a Opção C chamando `SquadCommandLabel::inputTap` e `Controls::onCommand*`).
- Comportamento tático com `16:10` (`1920×1200`) capturado ao vivo (inferido OK pela responsividade verificada em `1920×1080` e `3440×1440`).
- **Evidências de captura:** `logs/g11/g11_0/shots/` (`1920×1080` e `3440×1440`, `exit 0`, `astc_failures=0`, `shaders failed=0`, `unimplemented imports: (none)`).
