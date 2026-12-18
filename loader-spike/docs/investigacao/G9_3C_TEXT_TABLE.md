# G9.3c — Textos de toque do tutorial: levantamento (sem troca)

06/12/2026. Somente levantamento. Nenhum texto foi trocado e nenhum código do
carregador mudou. Os testes rodaram só em cópias do perfil (`logs/g9/run-copy-C1`,
perfil novo; `logs/g9/run-copy-C2`, cópia do perfil real). Não houve gasto de AP
ou ouro, compra nem anúncio. Sem commit, push ou upload.

Executável usado: o `build/g9diag.exe` já existente (`b5970efa…`), sem nova
compilação. A execução C1 rodou no modo E (registro mais o estilo de batalha nos
menus) e a C2 no modo 0 (só registro).

## 1. Como foi feito

| Fonte | O que deu |
|---|---|
| Tabelas do pacote (`main.obb` no APK, lido em memória; `patch.obb` não tem tabelas) | 2.516 chaves `en`/`pt`; 246 são `for_tutorial:*` |
| Biblioteca x86-64 (`51ab41be…`), leitura estática | 2.537 registros de texto: `Text::add(id, NOME, padrão)` e `Text::addDescriptor(tipo, …, id, …, campo, …, texto)`, todos com nome recuperado. Ids conhecidos conferem: 397, 398, 399, 893 e 1795 |
| Chamadas a `Text::get` (1.102) e `Text::getFor` (302) | id passado em cada uma e a função de onde vem (item 4) |
| Janela C1 (perfil novo, modo E) | Hub → mapa → batalha de treino até o passo 6/1 e além (§5) |
| Janela C2 (cópia do perfil real, `tutorial1 = 0`) | o passo 1 do tutorial volta (item 6) |

Correção de premissa: o "id de `Text::get` = número da linha da tabela", usado
pelo script da pasta antiga `logs/g9/g9c/`, está errado (`label_drag_to_move` é a
linha 442, mas o id é 397). Essa pasta, de 03/12, não tem relatório nem hash e
tem um arquivo de saída que o script salvo não gera. Ela foi preservada e não
usei nada dela. A chave certa vem do nome no registro: `Text::add(397,
"LABEL_DRAG_TO_MOVE", …)` → `label_drag_to_move`; `addDescriptor(2,
"FOR_TUTORIAL", 6, "Player::TUTORIAL_GET_INTO_RANGE", 2, "DESCRIPTION", …)` →
`for_tutorial:tutorial_get_into_range:description`.

## 2. Contagem

- **24 itens do tutorial** com linguagem de toque, gesto ou botão da tela:
  - 10 rótulos (`Text::get`);
  - 14 falas ou descrições (`Text::getFor(2, id, campo)`).
- **7 falsos positivos** descartados. A palavra aparece em outro sentido:
  - "hold this strategic point": 2/56, 2/156, 2/95, 2/109;
  - "Command Screen": 2/86, 2/163;
  - título 2/91/0.
- **44 ocorrências fora do tutorial**, só listadas. Lista completa em
  `logs/g9/g93c/touch_hits_all.tsv`. Exemplos: 848 "Tap to Continue." das janelas
  de vitória e derrota; "Tap for Info" da lista de tecnologia; alertas da loja.

## 3. Tabela

Colunas: **chave** (tipo/id/campo) | texto original (inglês, o idioma em uso) |
ação real | tecla atual em `run/controls.ini` | texto PC proposto | onde aparece |
risco de reaproveitamento.

Convenções:
- "remapeável" quer dizer que a ação está em `run/controls.ini [battle]`;
- `{ação}` na proposta é lido de `run/controls.ini` na hora de exibir (regra no §4);
- a versão em português segue a mesma regra sobre o texto `pt` do pacote.

### 3.1 Rótulos (`Text::get`, lidos só dentro de `GameTutorial::add`)

| Chave | Texto original | Ação real | Tecla atual | Texto PC proposto | Onde aparece | Risco |
|---|---|---|---|---|---|---|
| get 397 `label_drag_to_move` | Drag to Move | mover (`move_forward/back/left/right`) | W A S D (e setas); **remapeável** | `{move_forward} {move_left} {move_back} {move_right} to Move` → "W A S D to Move" | batalha de treino, passo 3/1 (visto: `C1-6`) | baixo: 1 chamada, em `GameTutorial::add` |
| get 398 `label_drag_to_look` | Drag to Look | olhar | mouse; **não remapeável** (só SENSITIVITY e INVERSE Y nas Opções) | "Move the Mouse to Look" | passo 3/2 (visto: `C1-6`) | baixo |
| get 399 `label_toggle_run` | Toggle Run On/Off | correr | SHIFT; **remapeável** (`run`) | "{run}: Toggle Run On/Off" → "SHIFT: Toggle Run On/Off" | passo 4/1. Registrado no log, **mas não visível na captura** (o botão de correr fica escondido no modo PC, G6.7) | baixo |
| get 893 `message_look_in_run_dir` | Look in the direction you want to run | olhar | mouse | sem palavra de toque. Troca opcional: "Use the Mouse to look where you want to run" | passo 4/2. Registrado, **não visível** na captura | baixo |
| get 400 `label_use_force_touch` | Use Force Touch | escolha de toque forçado | não existe no PC | não trocar; o tutorial 10 é de aparelho com toque forçado (aparece no PC: **não determinado**) | tutorial 10 (`onForceTouchChoice`) | baixo |
| get 401 `label_use_screen_buttons` | Use Screen Buttons | idem | não existe no PC | idem | tutorial 10 | baixo |
| get 402 `label_slight_press_to_aim` | Slight press to Aim | mirar | MOUSE2; **remapeável** (`aim`) | "{aim} to Aim" → "Right Mouse Button to Aim" | tutorial 10 | baixo |
| get 403 `label_hard_press_to_shoot` | Hard press to Shoot | atirar | MOUSE1; **remapeável** (`fire`) | "{fire} to Shoot" | tutorial 10 | baixo |
| get 404 `label_tap_to_aim` | Tap to Aim | mirar | MOUSE2 | "{aim} to Aim" | tutorial 10 | baixo |
| get 405 `label_press_and_hold_to_shoot` | Press and Hold to Shoot | atirar | MOUSE1 | "Hold {fire} to Shoot" | tutorial 10 | baixo |

### 3.2 Falas e descrições (`Text::getFor(2, id, campo)`; o tipo 2 é `FOR_TUTORIAL`)

| Chave | Texto original | Ação real | Tecla atual | Texto PC proposto | Onde aparece | Risco |
|---|---|---|---|---|---|---|
| 2/60/2 `tutorial_quick_reload` | Tap the Quick Reload icon when it appears to quickly reload your weapon. | recarga rápida: a mesma tecla de recarga, durante a recarga, chama `Controls::onFastReload` (G6.3) | R; **remapeável** (`reload`) | "Press {reload} again when the Quick Reload icon appears to quickly reload your weapon." | batalha (o evento de analytics é `Tutorial_7_Battle1_QuickReload`); disparado por `Controls::showFastReload` | nenhum: tipo 2 só é lido em `GameTutorial::add` |
| 2/97/2 `tutorial_quick_turn` | Double tap anywhere to quickly turn around. | meia-volta (`turnAround`) | **bloqueada no modo PC desde a G6.2**; sem tecla | **sem texto PC possível.** Decidir: suprimir este passo no modo PC ou liberar uma tecla de meia-volta | batalha | nenhum |
| 2/98/2 `tutorial_cover_quick_turn` | While in cover, double tap anywhere to jump over cover and immediately turn around. | pular a cobertura (toque duplo do carregador) | SPACE; **remapeável** (`jump_cover`) | "While in cover, press {jump_cover} to jump over cover." A parte "and immediately turn around" depende da meia-volta bloqueada: **não determinado** se ainda acontece | batalha | nenhum |
| 2/59/2 `tutorial_melee_quick_time` | …[[keyWord:Defense]] and [[keyWord:Critical Strike]] icons will randomly appear - tap them quickly to block hits and do critical attacks. | QTE corpo a corpo | E (`melee_critical`), F (`melee_block`); **remapeáveis** | "…press {melee_block} for Defense and {melee_critical} for Critical Strike when the icons appear." | batalha com corpo a corpo | nenhum |
| 2/13/2 `tutorial_melee` | Tap to charge into Melee. | iniciar corpo a corpo (rótulo sobre o esquadrão, `Squad::showMeleeLabel`) | **nenhuma tecla** em `controls.ini` (na tabela original, só o D-Up do controle) | **pendente de decisão**: criar uma ação ou dizer "Click the Melee label" (no modo PC o botão esquerdo atira) | batalha | nenhum |
| 2/167/2 `tutorial_force_touch_prompt` | Use Force Touch for Aiming and Shooting? This can be changed at any time from the Options menu. | toque forçado | não existe no PC | não trocar; se aparecer no PC, suprimir (aparecer: **não determinado**) | batalha (`Tutorial_6b_Battle1_ForceTouchPrompt`) | nenhum |
| 2/166/2 `tutorial_edit_controls` | You can custom tailor your controls, including button placement and other things in the options menu during battle. | personalizar controles | no PC, `run/controls.ini` | "You can change your keys in run/controls.ini; mouse sensitivity is in the Options menu." (sugestão; redação a decidir) | batalha | nenhum |
| 2/17/2 `tutorial_auto_battle_spectate` | Press the arrows to cycle through spectating different units. | setas da tela na batalha automática | sem tecla; clique (as setas de alvo do HUD somem no modo PC, G6.9; se estas são as mesmas: **não determinado**) | "Click the arrows to cycle through spectating different units." | batalha automática (`Controls::onAutoPlay`) | nenhum |
| 2/125/2 `tutorial_auto_play_targeting` | …force the currently viewed unit to target specific enemies by tapping on their banners. Double tap anywhere on the screen to re-enable auto targeting. | escolher alvo e voltar à mira automática | clique; o toque duplo vira duplo clique? **não determinado** no modo PC (o botão esquerdo atira) | "…by clicking on their banners. Double-click anywhere to re-enable auto targeting." (depende do teste) | batalha automática | nenhum |
| 2/39/2 `tutorial_command_info` | Tap a unit to select it, then tap anywhere to order them to run there. … While selected on a unit, tap an enemy to force target them. | modo tático: `command` libera o cursor | TAB abre; seleção por clique; `command` **remapeável** | "Click a unit to select it, then click anywhere to order them to run there. … click an enemy to force target them." (opcional: "Press {command} to open the Command Screen.") | batalha, tela de comando | nenhum |
| 2/25/5 `tutorial_battle_map_move_and_attack:info` | Tap an army to select it. Tap a tile to move there. … | mapa estratégico | clique do mouse | "Click an army to select it. Click a tile to move there. …" | mapa estratégico | nenhum |
| 2/108/1 `tutorial_supply_lines2:1` | …Tap and hold your Army to quickly enable the Move Command… | mapa estratégico, segurar | segurar o botão do mouse | "…Click and hold your Army to quickly enable the Move Command…" | mapa estratégico | nenhum |
| 2/61/2 `tutorial_skirmish` | …Continue the War Campaign by pressing the [[keyWord:Campaign]] button… Play Skirmish Battles by pressing the [[keyWord:Skirmish]] button… | botões de menu | clique | trocar "pressing" por "clicking" (2 ocorrências) | Hub e mapa, depois da primeira batalha | nenhum |
| 2/135/2 `tutorial_gun_modules` | …by tapping your Nobleman's name at the top left. | botão do menu | clique | "…by clicking your Nobleman's name at the top left." | Hub | nenhum |

Notas:
- Nenhuma tela do nome nem fala do Hub (`2/0/1`, `2/0/2`, `get 1795`) usa
  linguagem de toque. A fala avança com clique, sem aviso escrito (captura
  `C1-2-dialog1`).
- Marcadores como `[[keyWord:…]]`, `[[icon0]]` e `[name]` são resolvidos depois
  da leitura do texto e têm de ser mantidos na troca.

## 4. Regra de composição e ponto de troca

**Onde a troca entra:** nos próprios `Text::get` (0xb580c0) e `Text::getFor`
(0xb5a1b0), pelos slots de GOT `0x16e62d0` e `0x16edda0`. O `g9diag` já desvia
esses dois slots só para registrar. Todos os 24 itens passam por essas duas
funções. **Nenhuma função além delas é necessária.**

Os argumentos chegam assim:
- o primeiro registrador é o endereço de retorno da string;
- `Text::get`: `esi` = id;
- `Text::getFor`: `esi` = tipo, `edx` = id, `ecx` = campo.

**Como limitar ao tutorial:**
1. trocar só quando o endereço de retorno cai dentro de `GameTutorial::add`
   (0x12c59b0 até 0x12dd721), a mesma regra que o `g9diag` já usa para o
   registro;
2. trocar só as chaves da tabela acima, por (tipo, id, campo) ou id.

Leitura estática que sustenta isso:
- `getFor` com tipo 2 só é chamado dentro de `GameTutorial::add`: 29 chamadas,
  nenhuma fora;
- os rótulos 397 a 405, 893, 1533 e 1535 têm uma chamada cada, todas em
  `GameTutorial::add`;
- o 86 ("Equipment") também é usado em `CWTechList` e não está na tabela.

Resto não fechado: 16 chamadas de `Text::get` e 4 de `getFor` recebem o id em
registrador (alertas `Layer2D::openAlert*`, `TextField::setText`, opções de
entrada, `CWTechList`). Elas não estão dentro de `GameTutorial::add` e ficam de
fora pela regra 1.

**Regra de composição:**
- O texto PC é montado no momento em que o jogo chama `Text::get/getFor`, isto é,
  quando a dica ou a mensagem é criada (`GameTutorial::add`).
- `{ação}` vira a primeira tecla daquela ação em `run/controls.ini`, com os nomes
  do próprio arquivo (W, SHIFT, SPACE…). MOUSE1, MOUSE2 e MOUSE3 viram "Left /
  Right / Middle Mouse Button" (em português: "botão esquerdo, direito e do
  meio").
- Se a ação estiver vazia, fica o texto original, com aviso no log.
- Uma troca de tecla feita com uma dica já na tela só aparece na próxima vez que
  o texto for lido. Para ver a tecla nova, o tutorial precisa estar pendente de
  novo (§6).

## 5. Bloqueio E e peças escuras (item 5)

Capturas para o usuário julgar o destaque do modo E (sem escurecimento, círculo
branco do estilo de batalha):
- `logs/g9/g93c/shots/C1-4-dialog3.png`: botão de batalha do Hub;
- `logs/g9/g93c/shots/C1-5-campaignmap.png`: botão CAMPAIGN do mapa.

Comparação com o original (escurecido): `logs/g9/g93c/shots/C2-3-map.png`, mesmo
passo 1, modo 0.

No modo E continuam escuras, como já se sabia:
- a tela do nome (`C1-1-name`);
- a fala (`C1-2-dialog1`).

**Plano para as duas peças escuras restantes** (não executado):
1. registro passivo, numa cópia, de `Layer2D::fade` (0xe54fe0),
   `IGraphics::setColorOverlay` (0xe76d40) e `DisplayObject::enableColorOverlay`
   (0xd36e50), com o endereço de retorno, entre a tela do nome e o fim da fala;
2. só para o candidato que aparecer, um bloqueio de teste por vez, medido com o
   mesmo brilho da G9.3b;
3. só leitura antes: o caminho `Game::showOverlayMessage` → `OverlayMessageWindow`
   e quem abre a tela do nome (`GameTutorial::add(0,1)` → `onSetName`). São
   funções novas, a listar antes de abrir.

**Batalha de treino na C1:** passos 3/1 e 3/2 ("DRAG TO MOVE / DRAG TO LOOK",
`C1-6`), 4/1 a 4/3 (só no log) e 6/1 ("TAKE COVER NEAR THE ENEMY.", `C1-9` em
diante). O tutorial não avançou depois do 6/1:
- dois milicianos caíram e a moral inimiga chegou a 0%;
- o último miliciano não caiu, e o herói não morreu (a vida não passou de 1);
- a cobertura numa cerca longe do inimigo (`C1-33`) não contou.

A execução foi encerrada aí. **O resto do tutorial da primeira batalha continua
não percorrido na janela.** Pela leitura estática, os candidatos seguintes entram
por `Controls`, `CWModel` e `Squad`. O 60 (recarga rápida) está confirmado pelo
evento `Tutorial_7_Battle1_QuickReload`. A ordem exata não é conhecida: os ids
5, 7, 9, 46, 47, 97, 98 e 167 entram por registrador.

## 6. Progresso do tutorial no `data.fm` (item 6)

- **Formato do arquivo** (lido em memória, em cópias):
  - o `data.fm` é texto base64 de dados zlib, com pares chave/valor separados por
    NUL;
  - o valor `Origin.Player.player1::data` é outro bloco base64 + zlib, no mesmo
    formato;
  - não achei campo de integridade (hash, checksum, assinatura).
- **Chave do tutorial:** `Origin.Player.player1::data > tutorial<id> = <contagem>`,
  com 186 ids.
  - `Profile::addTutorial(id)` (0xb6f8c0) monta `"tutorial" + id`.
  - Em seguida chama o slot 0xd8 do próprio `Profile`, que é
    `Object::initialize(nome, int*, padrão, bool, bool)` (relocação em
    0x153d0b0).
  - Ou seja, cada id é uma propriedade inteira persistente que aponta para o valor
    do mapa `Profile::tutorials`.
  - `setTutorialAsViewed`/`setTutorialAsNotViewed` só mudam o mapa. A gravação
    acontece quando o perfil é salvo.
- **Quando grava:** na C1, a memória tinha 0, 3, 4 e 6 em 1, mas o arquivo da
  cópia ficou com os 186 em 0. Sair no meio da batalha não salvou o progresso.
- **Perfil real** (lido em memória, hash `001c6f96…` igual antes e depois): 116
  ids em 1.
- **Recriar o estado pendente numa cópia:**
  - pelo `setTutorialAsNotViewed`, como foi pedido, **não testado**: exige uma
    chamada nova no carregador, isto é, edição de código, que esta etapa não
    autoriza;
  - testado sem código, num caminho equivalente: na cópia C2 do perfil real,
    regravei `tutorial1 = 0` com `logs/g9/g93c/SetTutorialInCopy.py`. O script
    recusa qualquer caminho fora de `run-copy-*` e confere a ida e volta antes de
    gravar.
  - Resultado: a cópia abriu normalmente (prata 955 e ouro 16, iguais ao real) e
    o passo 1 voltou no mapa da campanha (`GameTutorial::add id=1 sub=1`;
    `C2-3-map.png`).
  - Depois de fechar, a cópia continua com `tutorial1 = 0`: só mostrar a dica não
    marca o id como visto.

## 7. Não determinado

1. Se o tutorial 10 e a pergunta 2/167 (toque forçado) aparecem no PC (rótulos
   400 a 405).
2. Se 4/1 ("Toggle Run On/Off") e 4/2 são desenhados no modo PC: foram
   registrados, mas não aparecem na captura.
3. A ordem e o gatilho dos passos da batalha 1 depois do 6/1 (ids por
   registrador). O 6/1 não avançou na janela.
4. Se a meia-volta depois do pulo da cobertura (2/98) acontece com a meia-volta
   bloqueada no modo PC.
5. Duplo clique e clique em estandarte no modo PC durante a batalha automática
   (2/125), e se as setas de 2/17 são as mesmas escondidas na G6.9.
6. A tecla para "charge into Melee" (2/13): não existe ação em `controls.ini`.
7. As 16 chamadas de `Text::get` e 4 de `getFor` com id dinâmico (fora do
   tutorial pela regra do §4).
8. As peças escuras da tela do nome e da fala (plano no §5).

## 8. Decisões pedidas ao usuário

- Revisar os textos PC propostos (§3), em inglês e no português correspondente.
- 2/97 (meia-volta): suprimir no modo PC ou criar uma tecla.
- 2/13 (corpo a corpo): criar uma ação ou indicar o clique.
- 2/166 (personalizar controles): redação final.
- Destaque do modo E: aceitar como D4 (capturas no §5).

## 9. Arquivos e integridade

Novos, todos de leitura ou geração própria:
- `logs/g9/g93c/` com os scripts:
  - `ListTables.py`, `FindCallers.py`, `Descriptors.py`, `BuildTable.py`;
  - `GetIds.py` e `GetIdsEdi.py`, `GotRefs.py`;
  - `DecodeSave.py`, `SetTutorialInCopy.py`.
- `logs/g9/g93c/` com as saídas:
  - `registry.tsv`, `all_registered.tsv`, `touch_hits_all.tsv`;
  - `get_sites.tsv`, `tutadd_sites.tsv`;
  - desmontagens `*.asm`.
- Roteiros de janela (cópias dos da G9.3a) em `logs/g9/g93c/run/`.
- Execuções:
  - logs `logs/g9/run-C1.log` e `run-C2.log`;
  - 41 capturas em `logs/g9/g93c/shots/`, mais os BMP;
  - perfis `logs/g9/run-copy-C1` e `run-copy-C2`.

Não alterados:
- código (`src/`, `build.sh`);
- executáveis;
- `run/controls.ini` e `run/mods.ini`;
- biblioteca, APKs e `data.fm` real (`001c6f96…`);
- a pasta antiga `logs/g9/g9c/`.

Hashes antes e depois em `logs/g9/g93c/G9_3C_HASHES.sha256`.

Compra e anúncio: só aparece o `GetMethodID` de `makePurchase` na partida (busca
do método, não chamada). Uma oferta de anúncio com recompensa foi recusada com NO
THANKS na C2.
