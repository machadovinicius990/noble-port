# G6.3 — Comandos de PC no jogo original: investigação e especificação

Data: 29/11/2026. Etapa **somente leitura e documentação**. Nenhum código, build ou binário foi alterado nesta rodada.

- **Base:** `build/g62loader.exe`, SHA-256 `da4395064c1789ba6492004d2e256a8866d963b985a191dc9877b1e57648b1e4`. Hash igual no início e no fim.
- **Biblioteca analisada:** cópia x86-64 `E:\Project noble\analysys\x86_64\liborigingame.so`, SHA-256 `51ab41be…d43b`. Hash igual antes e depois.
- **Ferramentas:** `llvm-nm`, `llvm-objdump`, `llvm-readelf` e `llvm-strings` do llvm-mingw já usado no projeto, mais scripts Python só de leitura.
  - Os scripts ficaram na pasta temporária da sessão.
  - O Ghidra não foi aberto.
- **Endereços:** todos são endereços virtuais ELF da biblioteca x86-64.
- **Legenda:**
  - **[D]** demonstrado no binário (desmontagem, relocação ou tabela);
  - **[L]** visto em log de execução já existente;
  - **[I]** inferência;
  - **[ND]** não determinado.

---

## 0. Resumo para decisão

1. **O motor já tem um sistema de ações nomeadas ("InputAction").**
   - `Player::Player()` registra 18 ações por `Profile::addInputAction`, slot virtual `0x2b8` [D]. As ações estão na §2.1.
   - `Controls::init` liga os botões do HUD a essas ações pelo nome, com `Button::bindToInputAction` (slot `0xa78`) [D].
   - **Nenhuma ação tem tecla de atalho** (hotkey = −1 em todas) [D]. A única tecla real é **Esc = Pause**, ligada direto no botão de pausa (`bindHotKey(75)`) [D].
2. **O teclado nativo está dormente no Android.**
   - `Keyboard::isAvailable` (0x1782728) nunca é gravado pelo jogo, só lido [D].
   - `Keyboard::onKeyDown`/`onKeyUp` não têm chamador [D].
   - Ligar esse caminho é possível, mas nunca foi exercitado nesta versão. Ver a via B da §4.
3. **O controle (gamepad) nativo está vivo, mas "sem controle conectado".**
   - O callback de entrada do Android (dentro de `android_main`, 0xcd4290) faz duas coisas:
     - traduz `KEYCODE_BUTTON_*` e o direcional em botões do motor (tabela da §2.3) [D];
     - lê eixos de joystick e chama `AndroidOSPlugin::addGamePadEvent` (slot `0x148`) [D].
   - O jogo pergunta ao Java `getGameControllerIds()[I` a cada ~1,45 s. O JNI falso do carregador responde vazio [L: `logs/g62-run-12.log:1763`].
   - Por isso, para o jogo, nunca há controle conectado.
4. **Todas as ações de batalha do herói têm um manipulador original** em `Controls::on*`. Cada um enfileira um `GameAction` com ID fixo (tabela da §1).
   - Quase todos ignoram o `Event*`, o que permite chamá-los diretamente na thread do jogo (§1.2).
   - Essa é a via mais limpa e independente do HUD para ações discretas.
5. **Troca de munição direta é viável sem abrir o menu.**
   - `AmmoWindow::onAmmoSelect` só grava `Player::selectedAmmoType` (0x16f8fe4) e `AmmoData::startingSelectCount` [D].
   - `CWModel::shootProjectile` lê esse global a cada tiro [D].
6. **Conflito do Tab.** O botão nativo **Command** (`Controls::onCommand`, 0xefe6d0) é o modo tático. Ele pausa o jogo (`GamePauseWindow::pause`) e liga o cursor do motor (`FocusManager::activateMouseMode`) [D]. Proposta: **Tab = Command** e o alternador do modo PC passa para **F1** (§3).
7. **Risco na correção do G6.2.**
   - O texto original diz *"While in cover, double tap anywhere to jump over cover and immediately turn around."* [D: string 0x82fc0b].
   - O toque duplo gera a mesma ação **0x6e** da meia-volta, tratada em `ActionController::doGameAction` (0x10110b5) [D].
   - O bloqueio do G6.2 desvia `TPSEnvironment::turnAround`, que é quem enfileira a 0x6e. Portanto, **no modo PC ele provavelmente também desliga o pulo de cobertura** [I forte].
   - Isso precisa ser corrigido na G6.4 (§1.3), antes de declarar a tecla Espaço.
8. **Corrigindo o estudo de 25/11 (`NATIVE_INPUT_STUDY.md` §7):** o deslocamento de 10000 do HUD em `Controls::update` **não** acontece "com controle conectado".
   - Ele só ocorre com *toque forçado* (`Player::forceTouchEnabled`), propriedade do dispositivo e **sem** controle [D: `f3459c-bounded.c`, linhas 165–176].
   - O estudo de 25/11 também trocou os eixos: `rotateCharacterX` é a inclinação (`env+0x974`), não o giro. Isso já tinha sido corrigido no G6.2 §8.
9. **Ocultar botões um a um é viável.** Não existe chave nativa por botão para "modo PC".
   - O "esconder controles" nativo (`Controls::onHideControls`, `+0x9af`) apaga o conjunto inteiro registrado no `LayoutManager`, **incluindo vida, munição e cobertura**. Não serve.
   - O caminho é a visibilidade por widget, com os campos de `Controls` listados na §5.

---

## 1. Ações de batalha do herói: pontos de entrada reais

### 1.1 Tabela de ações

Os IDs foram tirados do `movl $id, %edi` antes de `GameAction::queueActionWithOwner`/`queueAction` em cada manipulador [D].

| Ação | Manipulador original | GameAction | Depende do HUD? | Via mais limpa (proposta) |
|---|---|---|---|---|
| Correr (liga/desliga a corrida automática) | `Controls::onRun` 0xefd490 | 0xc8 | não | chamar o manipulador |
| Agachar | `Controls::onCrouch` 0xefd500 | 0xc9 | não | manipulador (só se a classe tiver; ver §1.4) |
| Escudo | `Controls::onShield` 0xefd540 | 0xca | não | manipulador |
| Soltar escudo | `Controls::onDropShield` 0xefd830 | 0xcf | não | manipulador |
| Mira (alterna) | `Controls::onAim` 0xefd610 | 0xcb (grava `cam+0xa97=1`) | não | manipulador |
| Mira enquanto segura | `onAimPress` 0xefd670 / `onAimRelease` 0xefd6f0 | slots `0x10c0`/`0xc60` | usa `Event*` (repassa) | press/release com evento sintético, ou `onAim` duas vezes [ND: qual dos dois é o da mira precisa] |
| Zoom | `Controls::onZoom` 0xefd720 | 0xcc | não | manipulador |
| Alvo rápido | `Controls::onQuickTarget` 0xefd8a0 | 0xcd (`queueAction`) | não | manipulador |
| Entrar/sair da cobertura | `Controls::onTakeCover` 0xefd7b0 | 0xce | não | manipulador (§1.3) |
| Recarregar | `Controls::onReloadWeapon` 0xefe1e0 | 0xd3 | não | manipulador |
| Recarga rápida (ativa) | `Controls::onFastReload` 0xefe090 | 0xd2 | sim: só vale com o aviso de tempo visível (lê o alfa `+0x2b8` do botão em `Controls+0xb58`) | mesmo manipulador; a regra de tempo original fica intacta |
| QTE corpo a corpo: crítico | `Controls::onMeleeCritical` 0xefdf30 | 0xd0 | sim: aviso `Controls+0xb28` | manipulador, só com o aviso visível |
| QTE corpo a corpo: bloqueio | `Controls::onMeleeBlock` 0xefdfe0 | 0xd1 | sim: aviso `Controls+0xb40` | manipulador, só com o aviso visível |
| Recuar do corpo a corpo | `Controls::onMeleeRetreat` 0xefd760 | 0xda | não | manipulador |
| Abrir o menu de munição | `Controls::onAmmoRollOut` 0xefe240 | cria `AmmoWindow` | não | manipulador |
| Escolher munição | `AmmoWindow::onAmmoSelect` 0xf17ad0 | grava `Player::selectedAmmoType` | usa o botão do evento (`+0x880` = tipo) | ver §1.5 |
| Modo tático (Command) | `Controls::onCommand` 0xefe6d0 | pausa e libera o cursor | testa `Event*` (aceita nulo) | manipulador; §3 |
| Ordens de esquadrão | `onCommandWeapon` 0xeff7f0 (0xd8), `HoldGround`, `Retreat`, `Follow`, `Defend`, `Entrench`, `NextSquad`, `ClearWayPoints`, `Untarget` | 0xd8–0xe0 | dentro do modo tático | etapa própria (G6.8) |
| Pausa | botão `Controls+0x980`, hotkey nativa **ESC (75)** | — | — | ver §3 |
| Velocidade do jogo / batalha automática | `onGameSpeed` 0xefdd80 / `onAutoPlay` 0xefd980 | — | não | manipulador |
| Meia-volta | `TPSEnvironment::turnAround` 0x1185340 | 0x6e | toque duplo ou deslizar | desligado no modo PC desde o G6.2 |
| Movimento | joystick `GameMoveStick` em `Game3DControls+0x940` | ação por quadro 0x64 (`processAction`) | sim, hoje é toque | §4 |
| Olhar | acumuladores `env+0x760`/`0x75c` | ação por quadro 0x65 | não | **já direto** no G6.2 |
| Tiro | joystick `GameAttackStick` em `TPSControls+0x948`; disparo por `PendingGameAction+0x5c` → slot `0xa98` | por quadro | sim, hoje é toque | §4 |

### 1.2 Como chamar os manipuladores

- **Instância:** `Game::controls` (global 0x183c8d8) [D].
- **Event nulo:** os manipuladores abaixo não leem `rsi` (o `Event*`) [D: contagem de usos de `%rsi`], então podem ser chamados com `Event* = nullptr`:
  - `onRun`, `onCrouch`, `onShield`, `onAim`, `onAimRelease`, `onZoom`, `onTakeCover`, `onReloadWeapon` e `onAmmoRollOut`;
  - `onFastReload`, `onMeleeCritical` e `onMeleeBlock`, que só leem campos do próprio `Controls`.
- **Event não nulo:** `onAimPress` repassa o evento; `onAmmoSelect` lê `event+0x10`. Esses dois precisam de evento sintético ou de outra via.
- **Thread:** a chamada tem de ser feita **na thread do jogo**. O gancho de `Environment::update` (G6.2) já roda lá e serve como ponto de despacho.
- **Escolha entre recarga e recarga rápida:** `Controls::playerCharacterIsReloading` (0xf01bd0) decide. Uma tecla única pode chamar `onFastReload` durante a recarga e `onReloadWeapon` fora dela, sem coordenadas.

### 1.3 Cobertura (C) e pular cobertura (Espaço)

- **Cobertura no original:**
  - é automática: *"You automatically take cover when walking or running near sandbags, walls…"* [D: string 0x842faf];
  - existe uma ação explícita, `Controls::onTakeCover` → 0xce [D];
  - também existe a ação nomeada pelo dado 23000 (0x59d8), que é o mesmo número testado em `onTakeCover` (slot `0x1468`). Ela fica no controle D-Right [D/I];
  - **C** pode chamar `onTakeCover`. Isso não desliga a cobertura automática.
- **Pular cobertura (Espaço):**
  - o original usa o **toque duplo em cobertura**, que vira a ação **0x6e** (a mesma da meia-volta);
  - em `ActionController::doGameAction` (0x10110b5), a 0x6e chama, para o herói, o slot `0x15d0` do `CWModel` com `true`;
  - se o retorno é verdadeiro, grava `CWModel+0x1359`, e `CWModel::gameUpdate` (0x1201332) depois chama `turnAroundAction`; se é falso, vira na hora [D];
  - a resolução do slot `0x15d0` deu `CWModel::setCoverTo(bool)`, e `tryToJumpOverCurrentCover` fica no slot `0x15f8`. Não achei um chamador direto do pulo [ND: elo exato entre 0x6e e o pulo].
- **Conclusão:** o bloqueio do G6.2 em `turnAround` provavelmente também tira o pulo no modo PC [I forte]. Proposta para a G6.4:
  - Espaço enfileira `GameAction::queueAction(0x6e, …)` **só quando o herói está em cobertura**, sem passar pelo detector de toque duplo;
  - fora da cobertura, Espaço não faz nada e a meia-volta continua desligada;
  - teste em janela: pular um saco de areia com Espaço e conferir que Shift e WASD não giram.

### 1.4 Outras ações de combate

- **Agachar, escudo e soltar escudo:** dependem da classe e da armadura (`onShield` mostra aviso por `Text` quando não pode).
- **QTE de sabre:** existe `Controls::getQuickTimeButton(float)` (0xefc150).
- **Mira automática:** `Controls::onAutoAim` (0xefd940).
- **Seleção de alvo na batalha automática:** botões `leftTargetBtn` `+0xa98`, `selfTarget` `+0xaa8` e `rightTarget` `+0xaa0`.
- Nenhuma dessas ações exige coordenada se for chamada pelo manipulador.

### 1.5 Munição por teclas numéricas

- **Gravação:** `AmmoWindow::onAmmoSelect` lê o tipo do botão (`button+0x880`) e procura em `Game::ammoData` (mapa `int → AmmoData`, global 0x183c968). Depois grava:
  - `Player::selectedAmmoType` (0x16f8fe4) com o tipo;
  - `AmmoData::startingSelectCount` (0x18326a8) com `entry+0x30` [D: 0xf17ddb–0xf17def].
- **Leitura:** `CWModel::shootProjectile` lê `Player::selectedAmmoType` no tiro, e `Controls::update` também o lê, provavelmente para o ícone [D].
- **Proposta:** 1, 2, 3… escolhem, na thread do jogo, o n-ésimo tipo **disponível** de `Game::ammoData`, na mesma ordem de chave do mapa usada pelo `AmmoWindow`. Depois gravam os dois globais como a janela faz.
- **[ND]:**
  - os valores numéricos de `Game::AMMO_EXPLOSIVE`/`AMMO_PIERCING` e o tipo "padrão";
  - a regra de "desmarcar" (`TUTORIAL_DESELECT_AMMO`);
  - a checagem de disponibilidade e quantidade que `onAmmoSelect` faz antes de gravar.
  - Proposta: ler o mapa em tempo de execução e registrar no log antes de ligar as teclas.
- **Alternativa mais fiel e mais cara:** abrir `AmmoWindow` (`onAmmoRollOut`) e disparar `onAmmoSelect` com um evento sintético cujo `+0x10` aponte o botão n. Isso mantém som e checagens originais. Escolha na G6.5.

---

## 2. Infraestrutura nativa de PC e controle encontrada

### 2.1 Ações registradas por `Player::Player()`

Cada linha é uma chamada `addInputAction(nome, hotkey, botão_do_controle, …)` [D: `logs/g63/player-ctor-input-actions.txt`].

| Nome | Hotkey | Botão do controle |
|---|---|---|
| Move | −1 | L-Stick (9) |
| Look | −1 | R-Stick (10) |
| Pause | −1 | Pause (11) |
| Attack | −1 | R1 (6) |
| Aim | −1 | L1 (4) |
| Run/Retreat | −1 | A (0) |
| Shield | −1 | X (2) |
| Ammo Select | −1 | Y (3) |
| Auto Play | −1 | D-Left (14) |
| Game Speed | −1 | D-Right (15) |
| Melee | −1 | D-Up (12) |
| Melee Critical | −1 | Y (3) |
| Melee Block | −1 | X (2) |
| Quick Reload | −1 | Y (3) |
| Command | −1 | Pause (11) |
| Reload | −1 | RS (17) |
| (nome do dado 23000) | −1 | D-Right (15) |
| (nome do dado 23005) | −1 | D-Down (13) |

- **Nomes dos botões** (`IGamePad::buttonNames`, 0x16f7e70): 0 A, 1 B, 2 X, 3 Y, 4 L1, 5 L2, 6 R1, 7 R2, 8 D-Pad, 9 L-Stick, 10 R-Stick, 11 Pause, 12–15 direcional, 16 LS, 17 RS.
- **Códigos de tecla do motor** (`Keyboard::keyNames`, 0x16f7f00):
  - 5 a 30 = A a Z; 31 a 40 = 0 a 9; 41 a 59 = F1 a F19;
  - 60 SPACE, 62 TAB, 73 ENTER, 75 ESC, 76 a 79 setas, 85 a 102 teclado numérico;
  - 1 SHIFT, 2 CTRL.
- **Flags de cada ação:** `InputAction+0x20` = hotkey, `+0x24` = botão do controle; os flags `+0x70`, `+0x71` e `+0x72` viram os argumentos de `bindHotKey`/`bindGamePadButton` [D: `Button::inputActionUpdated` 0xe12630].
  - `+0x71` vira `Button+0x6bf`, o flag "esconder este botão quando houver controle", aplicado por `Button::updateGamePadStatus` com `decVisibility`/`incVisibility` [D].
  - O valor desse flag nas ações registradas parece ser 0 [I: o argumento correspondente é zerado nas chamadas].
- **Edição em tempo de execução:** `Profile::editInputAction` (0xb6ed50) e `Profile::setInputActionToDirectionalInput` (0xb6ee30) existem [D].
- **Menu nativo de remapeamento:** `GameOptionsList::addInputActionsMenu` (0x10e1380) está no binário, mas não tem chamador nesta versão [D: só aparece na vtable].

### 2.2 Teclado nativo

- `Button::onInput`, `AnalogStick::getDeltaX/Y` e `isMoving` (0xe1b8b0…), `ToggleManager::updateBindings` e `GameOptionsList` consultam `Keyboard::isAvailable` [D].
- O joystick lê a ação nomeada como **entrada direcional** (WASD, por exemplo) quando o teclado ou o controle está ativo [D: 0xe1ba22–0xe1bafc].
- Ninguém grava `Keyboard::isAvailable` e ninguém chama `Keyboard::onKeyDown/onKeyUp` [D].

### 2.3 Controle nativo

- **Teclas Android para botões do motor** [D: tabela de salto 0x91f298, desmontada]: DPAD_UP 12, DPAD_DOWN 13, DPAD_LEFT 14, DPAD_RIGHT 15, BUTTON_A 0, B 1, X 2, Y 3, L1 4, R1 6, L2 5, R2 7, THUMBL 16, THUMBR 17, START 11.
- **Fluxo:** o botão vai para `addGamePadEvent(botão, 9 = pressiona / 10 = solta, x, y)`. Daí segue para `IGamePad::buttonIsPressedForPlayer` (slot `0x38`) e `IGamePad::addPendingInput` (slot `0x58`) [D].
- **Eixos de movimento:** eixos 0/1 (X/Y), 11/14 (Z/RZ), 15/16 (direcional), 17/18/22/23 (gatilhos) [D: 0xcd436d…].
- **"Conectado":** `AndroidOSPluginGamePad::isConnected` exige `+0x11` (posto a 1 no construtor), `+0x10` (`Profile::gamePadEnabled`, inicial −1 = ligado) e a lista de IDs do Java não vazia (`+0x2530`) [D].
  - Hoje a lista vem vazia: o JNI falso devolve 0 em `GetArrayLength` [L].

### 2.4 O que muda com o controle conectado [ND em janela]

- `Button::updateGamePadStatus` esconde só os botões com o flag `+0x6bf`.
- `FocusManager::onGamePadChange` passa a navegar os menus por foco.
- Rótulos de botão do controle (`gamepad.pvr`) podem aparecer.
- A mira automática do `GameAttackStick` pode mudar (`setAutoAim`).
- **Nada disso foi exercitado.** Ligar o controle virtual pode mudar o jogo de formas difíceis de reverter só no modo PC, como o foco nos menus e a mira automática.

---

## 3. Tab e Esc: conflito e proposta

- **Hoje:**
  - `pc_mode = TAB` liga e desliga a tradução PC;
  - Esc no modo PC primeiro sai do modo PC e só depois vira Back.
- **No original:**
  - o botão **Command** (`Controls+0xa90`) é o modo tático. Ele pausa a batalha, mostra os rótulos dos esquadrões e liga o modo cursor (`FocusManager::activateMouseMode`) [D];
  - **Esc é a hotkey nativa de Pausa** (`bindHotKey(75)` no botão `Controls+0x980`) [D].
- **Proposta:**
  1. **Tab = Command** (modo tático), pelo manipulador `onCommand`.
  2. O alternador do modo PC sai do Tab e vai para **F1**. Proposta adicional: o modo PC começa ligado por padrão na batalha. F1 continua desligando o modo PC, como saída para depurar o toque.
  3. **Esc = Pausa** no modo PC, sem sair do modo PC, pelo botão nativo `+0x980`. O cursor já é solto na pausa pela lógica do G6.2.
  4. **Cursor no modo tático:** como `onCommand` pausa o jogo, o cursor tem de ficar livre e visível. A verificação de "contexto de terceira pessoa" do G6.2 precisa tratar o modo tático, pois o gancho de `Environment::update` pode continuar rodando durante a pausa [ND]. Testar na G6.4.
  5. **Alt+Tab** continua sendo do sistema. Como o Tab passa a ser uma ação do jogo, ele tem de ser ignorado com Alt segurado.

---

## 4. Movimento e tiro sem toque (vias para decidir)

| Via | Como | A favor | Contra |
|---|---|---|---|
| **A. Toque atual (G6)** | WASD e Mouse1 viram dedos virtuais no joystick e no botão de tiro | já funciona | depende da posição do HUD; impede esconder joystick e tiro, pois o joystick só aceita entrada com alfa > 0 [D: 0xe1b8f5] |
| **B. Teclado nativo** | ligar `Keyboard::isAvailable`, alimentar `Keyboard::onKeyDown/onKeyUp` com os códigos do motor, e usar `Profile::setInputActionToDirectionalInput("Move", W, S, A, D)` e `editInputAction` para as demais ações | mecanismo original e independente do HUD; base pronta para remapeamento | caminho nunca exercitado no Android; efeitos colaterais desconhecidos (rótulos de tecla nos botões, `ToggleManager`, menus) |
| **C. Controle virtual** | o JNI responde `getGameControllerIds = [1]`; o carregador envia `KEYCODE_BUTTON_*` e eixos pela fila de entrada existente | caminho vivo no binário (o jogo já pesquisa o controle) | muda o jogo inteiro para "modo controle" (foco de menu, mira automática); movimento analógico, não digital |
| **D. Escrever o vetor do joystick** | gravar os deltas do `GameMoveStick` antes do `update` original | sem toque | campos internos não lidos [ND]; mais frágil |

**Recomendação:**
- ações discretas pela via dos manipuladores (§1.2);
- para movimento e tiro, um teste curto da **via B** primeiro, só com "Move" (WASD) e "Attack" (Mouse1), mantendo a via A como plano de reserva;
- a via C só se a B falhar.

Detalhes do tiro:
- O tiro contínuo do original é "segurar o joystick de ataque".
- Na via B, "Attack" ligado ao botão do mouse precisa repetir enquanto o botão estiver pressionado [ND: se o `GameAttackStick` aceita entrada direcional ou de botão].

---

## 5. HUD: ocultar botões redundantes só no modo PC

### 5.1 Campos de `Controls`

Mapeados pelas chamadas `LayoutManager::add(widget, nome)` em `Controls::init` e pelos construtores [D].

| Widget | Campo | Ocultar no modo PC? |
|---|---|---|
| Joystick de movimento (`GameMoveStick`) | `Game3DControls+0x940` | sim, **só se** o movimento não for por toque (vias B, C ou D) |
| Joystick de tiro (`GameAttackStick`) | `TPSControls+0x948` | sim, mesma condição |
| Correr (`runBtn`) | `+0x9c8` | sim (Shift) |
| Mira (`aimBtn`) | `+0x9d8` | sim (Mouse2) |
| Escudo (`shieldBtn`) | `+0x9d0` | sim, se tiver tecla |
| Munição (`ammoBtn`) | `+0xa28` | decisão: mostra o tipo atual; sugiro **manter** |
| Command (`commandBtn`) | `+0xa90` | sim (Tab) |
| Pausa (`pauseButton`) | `+0x980` | sim (Esc) |
| Velocidade (`gameSpeedBtn`) / batalha automática (`autoPlayBtn`) | `+0xa20` / `+0xa08` | manter até ganharem tecla |
| Botões de alvo da batalha automática | `+0xa98` / `+0xaa0` / `+0xaa8` | manter |
| **Barra de vida** | `+0xb70` | **manter** |
| **Barra de munição/recarga** (também é o botão "Reload") | `+0xb78` | **manter** |
| **Indicador de cobertura** | `+0xb90` | **manter** |
| **Retícula** | `+0xb88` | **manter** |
| **Notificações** / **cluster superior** (pontos e moral) | `+0xc18` / `+0xb18` | **manter** |
| **Avisos de tempo** (recarga rápida, QTE) | `+0xb58`, `+0xb28`, `+0xb40` | **manter** (são o retorno visual das teclas) |

### 5.2 Mecanismo

- **Visibilidade com contador** (`DisplayObject::decVisibility`/`incVisibility`), é o que o próprio `Button::updateGamePadStatus` usa [D]:
  - aplicar uma vez ao entrar no modo PC e desfazer ao sair;
  - sempre na thread do jogo e só com `Game::controls` válido;
  - o modo toque fica intacto ao desligar o modo PC.
- **Riscos:**
  - `Controls::updateControls` (slot `0xc10`) anima o alfa (`+0x2b8`) do conjunto quando "esconder controles" muda [D];
  - algum caminho do jogo pode chamar `setVisibility` absoluto (visto em `onCommand`) [D];
  - um widget invisível pode deixar de receber toque, por isso **não esconder o que ainda é acionado por toque**.
- **Não usar `Controls::onHideControls`:** ele apaga junto vida, munição e cobertura.
- **Alternativa menos invasiva:** `Profile::editInputAction` com o flag `+0x71` + controle conectado. Só funciona com a via C.

---

## 6. Arquitetura para remapeamento futuro

### 6.1 Camadas (tudo em `loader-spike/src/platform.cpp`, mais o despacho no gancho do `loader.cpp`)

| Camada | Responsabilidade |
|---|---|
| (a) entrada física | `InputCode` = tecla (VK), botão do mouse, roda; estado pressionado/solto e borda. Só a thread da janela. |
| (b) tabela de ações | `ActionId` → nome no `.ini`, contexto, tipo (borda / segurar / eixo) e lista de `InputCode`. Carregada de `run/controls.ini`. |
| (c) despacho | `ActionId` → *backend*: `handler` (`Controls::onX(nullptr)`), `game_action` (`queueAction(id)`), `ammo_slot(n)`, `look` (acumuladores do G6.2), `touch` (ponto do G6, reserva) ou `android_key`. As ações vão por uma fila sem trava e são executadas **na thread do jogo**, dentro do gancho de `Environment::update`. |

- **Contextos:** `battle` (terceira pessoa), `command` (modo tático), `menu`, `strategic` (mapa) e `loader`.
- **Conflito:** a mesma tecla em duas ações do mesmo contexto é rejeitada com aviso no log; vale o padrão.

### 6.2 Lista inicial de `ActionId`

| `ActionId` | Contexto | Tipo | Padrão | Backend proposto |
|---|---|---|---|---|
| `move_forward` / `move_back` / `move_left` / `move_right` | battle | segurar | W / S / A / D | touch (hoje) → via B |
| `look` | battle | eixo | mouse | look (já existe) |
| `fire` | battle | segurar | MOUSE1 | touch (hoje) → via B |
| `aim` | battle | segurar | MOUSE2 | handler `onAimPress`/`Release` ou `onAim` |
| `reload` | battle | borda | R | handler (`onReloadWeapon`; durante a recarga, `onFastReload`) |
| `run` | battle | borda | SHIFT | handler `onRun` |
| `take_cover` | battle | borda | C | handler `onTakeCover` |
| `jump_cover` | battle | borda | SPACE | `game_action 0x6e`, só em cobertura |
| `shield` / `drop_shield` | battle | borda | X / — | handler |
| `crouch` | battle | borda | CTRL | handler `onCrouch` |
| `zoom` | battle | borda | Z | handler `onZoom` |
| `quick_target` | battle | borda | T | handler `onQuickTarget` |
| `melee_critical` / `melee_block` / `melee_retreat` | battle | borda | E / F / — | handler, só com o aviso visível |
| `ammo_menu` | battle | borda | Q | handler `onAmmoRollOut` |
| `ammo_1` … `ammo_4` | battle | borda | 1 … 4 | `ammo_slot(n)` |
| `command` | battle, command | borda | TAB | handler `onCommand` |
| `pause` | battle | borda | ESC | botão nativo `+0x980` |
| `game_speed` / `auto_play` | battle | borda | — | handler |
| `squad_*` (0xd8–0xe0) | command | borda | a definir na G6.8 | handler |
| `pc_mode` | loader | borda | F1 | carregador |
| `screenshot` | loader | borda | F12 | carregador (já existe) |

### 6.3 Formato proposto do `run/controls.ini` (versão 2)

```ini
# Noblemen loader - controles de PC. Formato 2.
version = 2

[battle]
move_forward = W, UP
move_back    = S, DOWN
move_left    = A, LEFT
move_right   = D, RIGHT
fire         = MOUSE1
aim          = MOUSE2
reload       = R
run          = SHIFT
take_cover   = C
jump_cover   = SPACE
ammo_menu    = Q
ammo_1       = 1
ammo_2       = 2
ammo_3       = 3
command      = TAB
pause        = ESC

[command]
command      = TAB

[loader]
pc_mode      = F1
screenshot   = F12
```

- **Valores:** nomes de tecla do `key_from_name` atual, mais `ESC`, `1`–`9`, `Z`, `E`, `F`, `T`, `MOUSE4`/`MOUSE5`, `WHEELUP`/`WHEELDOWN` e combinações `CTRL+X`.
- **Várias teclas por ação:** separadas por vírgula.
- **Valor vazio:** deixa a ação sem tecla.
- **Compatibilidade:** um `.ini` sem `version` é lido como formato 1 e convertido; `pc_mode = TAB` do formato 1 é migrado para F1 com aviso no log.
- **Linhas inertes:** `look_sensitivity`, `mouse_look_sensitivity` e `invert_look_y` continuam no arquivo; a sensibilidade e a inversão vêm do menu nativo (G6.2).
- **Escrita:** só o carregador escreve, e só quando um remapeamento for feito. As linhas desconhecidas são preservadas.

---

## 7. Próximas etapas propostas (cada uma com parada para revisão e teste em janela)

| Etapa | Escopo | Teste em janela |
|---|---|---|
| **G6.4** — tabela de ações e despacho na thread do jogo | camadas (a)/(b)/(c); `.ini` versão 2 com migração; ações discretas por manipulador (recarga e recarga rápida, Shift, C, mira); **Espaço = 0x6e só em cobertura** (corrige o efeito do bloqueio do G6.2); Tab = Command; F1 = modo PC; Esc = Pausa; cursor livre no modo tático | recarga, recarga rápida na janela de tempo, cobertura com C, pular cobertura com Espaço, Shift e WASD sem giro, modo tático por Tab com cursor, Esc pausa; mouse físico pelo usuário |
| **G6.5** — munição direta e QTE | ler `Game::ammoData` no log; 1–4; disponibilidade e "desmarcar"; QTE E/F | trocar munição sem abrir o menu e conferir o tipo no tiro; QTE de sabre |
| **G6.6** — movimento e tiro sem toque | teste da via B (teclado nativo) só para Move e Attack; se falhar, via C; via A segue de reserva | andar, correr, atirar segurando, sem toque nenhum no log |
| **G6.7** — HUD limpo no modo PC | visibilidade por widget (§5) para o que já tem tecla e não usa toque | capturas com e sem modo PC; vida, munição, cobertura e avisos visíveis; modo toque intacto |
| **G6.8** — modo tático | ordens de esquadrão por tecla e clique no modo Command | dar ordens a dois esquadrões |
| Depois | menus e mapa estratégico (foco nativo ou atalhos), tela de remapeamento | — |

---

## 8. Não determinado (para não tomar como fato)

- **Pulo de cobertura:** o elo exato entre a ação 0x6e e o pulo (slot `0x15d0` × `0x15f8`).
- **Ações 23000/23005:** os nomes (vêm de um mapa de dados no `Player`).
- **Munição:** os valores dos tipos e a regra de desmarcar.
- **`onAimPress`** × **`onAim`**: qual é a mira precisa do original.
- **Teclado nativo:** o comportamento real com `Keyboard::isAvailable` ligado.
- **Controle conectado:** os efeitos no jogo (§2.4).
- **Gancho no modo tático:** se o `Environment::update` roda durante `GamePauseWindow::pause`.
- **Tiro contínuo** pela via B.
- **G6.2 em janela:** o efeito do bloqueio de `turnAround` sobre o pulo **não foi testado em janela**.

---

## 9. Evidências e integridade

- **Extratos em `logs/g63/`:**
  - `player-ctor-input-actions.txt` (registro das 18 ações);
  - `controls-init-bindings.txt` (ligações dos botões; a coluna de `esi` não vale para `bindToInputAction`, que recebe texto);
  - `cwuibutton-vtable.txt` (slots de `Button`);
  - `actioncontroller-0x6e.txt` (tratamento da meia-volta e do pulo);
  - `addGamePadEvent.txt`.
- **Log de execução existente:** `logs/g62-run-12.log:112` e `:1763` (pergunta pelo controle e resposta vazia).
- **Arquivos inalterados:** biblioteca original e APKs não foram tocados; `build/g62loader.exe` está com hash igual.
- **Nada foi feito fora disto:** nenhum fonte de `loader-spike/src/` alterado, nada compilado, nenhuma janela aberta. `host/`, NobleEngine e L1–L4 intocados. Sem commit, push ou upload.
- **AGENTS.md não foi atualizado:** a ordem desta etapa limita a documentação a `loader-spike/`.
