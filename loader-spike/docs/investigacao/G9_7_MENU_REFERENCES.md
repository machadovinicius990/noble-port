# G9.7 etapa 2 — referências de menus de PC e estrutura proposta para o Noblemen

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Status: **entregue para aceite, sem aceite.** Etapa 3 (mockups) não
iniciada.

## Escopo e método
- **Objetivo:** estrutura e uso, não visual.
- **Fontes:** pesquisa só em fontes públicas (guias de acessibilidade, páginas oficiais, guias de terceiros, análises).
- **Sem imagens no repositório:** só descrição e links.
- **Sem acesso ao jogo:** sem rede para o jogo, sem Google Play, sem abrir o jogo, sem build.
- **Limite das fontes:** as páginas encontradas descrevem pouco do layout exato dos menus. O que a fonte não diz está
  marcado **ND**, sem completar de memória.
- **Custos no Noblemen:** quando aparecem, vêm da etapa 1 (`G9_7_MENU_READING.md`).

## 1. Jogos analisados

### 1.1 Company of Heroes 3 (RTS, guerra)
- **Opções:** Settings, aberto pelo menu principal ou por Esc. Há uma aba de controle; as outras abas são ND.
  Gráficos com poucas opções, algumas exigem reiniciar.
- **Teclado e mouse:**
  - aba Control → "View and Remap Control Buttons": lista de todas as ações;
  - sem editar arquivo;
  - ao sair com mudanças não salvas, aviso de que serão descartadas (patch 1.1.0);
  - colunas, conflito, busca: ND.
- **Gamepad:** ND.
- **Funcionou bem:** remapeamento sem arquivo; aviso ao sair sem salvar.
- **Atrapalha:** pedidos de jogadores por ações ainda não remapeáveis (fila de construção, painel de comandos).
- **Fontes:** [gamepressure](https://www.gamepressure.com/newsroom/coh-3-how-to-change-keybinds-use-wasd/z74f49),
  [patch notes Relic](https://help.relic.com/hc/en-us/articles/39307744455571-Company-of-Heroes-3-Patch-Notes-Archive),
  [compêndio de pedidos](https://community.companyofheroes.com/coh-franchise-home/company-of-heroes-3/forums/9-coh3-feedback/threads/4952-feature-request-and-bug-fix-request-compendium),
  [overclock3d (gráficos)](https://overclock3d.net/reviews/software/company_of_heroes_3_pc_performance_review_and_optimisation_guide/2/).

### 1.2 Total War: Warhammer III (estratégia, batalhas táticas)
- **Opções:** Esc → Settings → **Keys**.
- **Teclado e mouse:** teclas por contexto (campanha e batalha), por exemplo WASD, Tab, Ctrl+A, Backspace.
- **Ações escondidas:** parte dos controles avançados não aparece nas opções nem nos tutoriais (relato de jogadores).
- **Gamepad:** ND.
- **Funcionou bem:** separar campanha de batalha.
- **Atrapalha:** ações que existem mas não estão listadas.
- **Fontes:** [gamepressure](https://www.gamepressure.com/total-war-warhammer-3/keybinds-controls/z5f681),
  [Xbox Wire, hotkeys](https://news.xbox.com/en-us/2022/02/16/total-war-warhammer-3-hot-keys-revealed/),
  [Steam (controles ocultos)](https://steamcommunity.com/app/1142710/discussions/0/3185738120273745062),
  [Total War Academy](https://academy.totalwar.com/campaign-keyboard-and-mouse-controls/).

### 1.3 Men of War II (RTS com controle direto de unidade)
- **Opções:**
  - ícone de engrenagem no canto superior esquerdo;
  - seções numa coluna à esquerda: Game, Controls, Online;
  - a câmera do controle direto fica em Controls, sob o cabeçalho "Direct Control".
- **Teclado e mouse:** existe remapeamento de ações (guia da versão de testes); detalhes ND.
- **Funcionou bem:** opções do modo de controle direto agrupadas sob um cabeçalho dentro de Controls. É o mesmo caso
  do Noblemen: herói em terceira pessoa dentro de um jogo tático.
- **Fontes:** [CharlieIntel, câmera](https://charlieintel.com/games/how-to-customize-minimap-camera-in-men-of-war-2-best-settings-324198),
  [CharlieIntel, controle direto](https://charlieintel.com/games/men-of-war-2-direct-control-explained-324444),
  [guia playtest](https://gamepretty.com/men-of-war-ii-complete-guide-playtest-version/).

### 1.4 Mount & Blade II: Bannerlord (ação 3D + estratégia)
- **Opções:** Options → aba **Mouse and Keyboard**: escolher a ação e pressionar a nova tecla.
- **Grupos (guias):** movimento, ações, ordens, atalhos de telas, chat, mapa, batalha, modo foto.
- **Problemas:**
  - mudar teclas durante a batalha falhava (relato);
  - teclas do mapa não remapeáveis (guia).
- **Gamepad:** layouts padrão Xbox e PlayStation; remapeamento de controle dentro do jogo limitado (guia).
- **Funcionou bem:** grupos por contexto, iguais aos do jogo.
- **Atrapalha:** editar em batalha; partes não remapeáveis.
- **Fontes:** [gamepressure](https://www.gamepressure.com/mount-blade-ii-bannerlord/keybindings-controls/zdd0f3),
  [BisectHosting](https://www.bisecthosting.com/blog/mount-blade-bannerlord-controls-pc-xbox-playstation-controller-keyboard-mouse),
  [Steam (bug em batalha)](https://steamcommunity.com/app/261550/discussions/0/2293968408156947563).

### 1.5 Gears 5 (ação 3D em terceira pessoa com cobertura)
- **Opções:** menu de opções com seção de acessibilidade; os menus navegam com as convenções do controle Xbox.
- **Teclado e mouse:** remapeamento completo de teclas e botões, várias opções de mouse.
- **Remapeamento do controle:** duas colunas, entrada primária à direita e secundária à esquerda (nota oficial).
- **Gamepad:** presets, remapeamento completo, sensibilidade, zonas mortas e limiares, Xbox Adaptive Controller.
- **Mira:** zoom de mira em "segurar" com opção de alternar (toggle).
- **Funcionou bem:** primária e secundária; ajuste de mira e mouse muito detalhado.
- **Fontes:** [Gears 5 no PC](https://www.gearsofwar.com/gears-5-on-pc/),
  [acessibilidade Gears 5](https://www.gearsofwar.com/en-gb/games/gears-5/accessibility/),
  [Family Gaming Database](https://www.familygamingdatabase.com/accessibility/Gears+5),
  [Microsoft News](https://news.microsoft.com/features/gears-5-higher-bar-accessibility-more-people-can-play/).

### 1.6 Gears Tactics (tática por turnos, de referência para o lado tático)
- **Opções:**
  - gráficos com explicação de cada opção em linguagem simples e o custo estimado (GPU, CPU, memória);
  - submenu de acessibilidade.
- **Atrapalha:** opções relacionadas espalhadas em menus diferentes (legendas).
- **Teclado:** ND.
- **Fontes:** [PC Gamer, gráficos](https://www.pcgamer.com/gears-tactics-has-the-best-graphics-option-menus-ive-ever-seen-and-every-game-should-copy-them),
  [DualShockers, acessibilidade](https://www.dualshockers.com/gears-tactics-accessibility-features-and-options-available-at-launch/),
  [Windows Central](https://www.windowscentral.com/gears-tactics-has-ton-graphics-and-ui-settings-pc-players).

### 1.7 The Last of Us Part I (PC, ação 3D em terceira pessoa)
- **Teclado e mouse:** painel "Customize Controls"; remapeamento completo, com teclas **primária e secundária** para
  teclado e mouse.
- **Gamepad:** remapeamento de controle também.
- **Atrapalha:** não deixa uma tecla em mais de uma função, nem quando os contextos não se sobrepõem (análise).
- **Funcionou bem:** primária e secundária.
- **Fontes:** [PlayStation, página PC](https://www.playstation.com/en-us/games/the-last-of-us-part-i/pc/),
  [Inverse, análise de acessibilidade PC](https://www.inverse.com/gaming/last-of-us-tlou-pc-accessibility-review),
  [Destructoid, controles](https://www.destructoid.com/the-last-of-us-part-1-all-controls-list-for-pc/),
  [PC Gamer, setas remapeáveis](https://www.pcgamer.com/latest-patch-for-the-last-of-us-fixes-more-crashes-lets-you-rebind-the-arrow-keys).

### 1.8 Battlefield 2042 (guerra, tiro)
- **Teclado e mouse:** "Edit controls": clicar com o botão esquerdo, pressionar a nova tecla, confirmar.
- **Mira:** inversão vertical global com Off / On / Custom.
- **Atrapalha:** relatos de teclas padrão que não podem ser apagadas e de teclas perdidas em atualização.
- **Funcionou bem:** página oficial de acessibilidade descrevendo a tela.
- **Fontes:** [EA Able, editar controles](https://www.ea.com/able/resources/battlefield-2042/pc/mouse-keyboard-edit-controls),
  [EA Able, teclado e mouse](https://ea.com/able/resources/battlefield-2042/pc/mouse-and-keyboard),
  [fórum EA (teclas não apagáveis)](https://forums.ea.com/discussions/battlefield-2042-technical-issues-en/unable-to-delete-mouse-key-bindings/6940712).

### 1.9 Hell Let Loose (guerra, esquadrão)
- **Teclado e mouse:** teclas por papel do soldado (sub-abas por função).
- **Problemas:**
  - ação dupla na mesma tecla é a causa comum de "tecla morta" (guia);
  - não há confirmação de botão de restaurar tudo ou só a ação selecionada (relato).
- **Atrapalha:** conflito sem aviso claro.
- **Fontes:** [allthings.how](https://allthings.how/hell-let-loose-vietnam-keybinds-and-best-keyboard-and-mouse-settings/),
  [Magic Game World](https://www.magicgameworld.com/hell-let-loose-pc-keyboard-controls-guide/),
  [GamesRadar](https://www.gamesradar.com/hell-let-loose-controls).

### 1.10 Marvel's Spider-Man Remastered (PC, referência geral)
- **Teclado e mouse:**
  - tudo remapeável **menos Pausa (Esc)**;
  - um jogador só achou o conflito porque a tecla estava presa a uma ação no fim da lista (alternar contraste).
- **Atrapalha:** conflito escondido no fim de uma lista longa.
- **Funcionou bem:** Esc fixo para pausa, como a decisão 3 da G9.6d.
- **Fontes:** [gamenguides](https://gamenguides.com/marvels-spider-man-remastered-controls-and-shortcuts-guide),
  [Steam (conflito)](https://steamcommunity.com/app/1817070/discussions/0/3326492098293709682).

### 1.11 God of War (PC, referência geral)
- **Opções:** remapeamento completo de teclado e mouse; opção de desligar a aceleração do mouse (patch).
- **Atrapalha:** relato (na sequência) de tecla que aparece trocada no menu mas volta ao padrão no jogo, ou seja, o
  menu não reflete o estado real.
- **Fontes:** [NME](https://www.nme.com/news/sony-confirms-accessibility-options-for-god-of-war-pc-release-3130622),
  [PlayStation, diferenças PC](https://support.sms.playstation.com/hc/en-us/articles/4417313198477-Differences-between-PC-and-PS4-editions),
  [PC Gamer, aceleração](https://www.pcgamer.com/au/god-of-war-patch-lets-you-opt-out-of-mouse-acceleration).

### 1.12 Halo Infinite (referência geral de gamepad)
- **Gamepad:** submenu Controller com zona morta central e axial, limiar máximo, aceleração; as opções de botão por
  entrada ficam no fim do submenu.
- **Troca automática teclado ↔ controle e ícones:** ND nas fontes.
- **Fontes:** [Halo Waypoint, guia de configurações](https://support.halowaypoint.com/hc/en-us/articles/4407649252116-Guide-to-Halo-Infinite-Game-Settings),
  [PC Gamer](https://www.pcgamer.com/best-halo-infinite-controller-settings).

### 1.13 Guias e bancos de telas
- **Xbox Accessibility Guidelines:**
  - [XAG 107 (entrada)](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/107):
    remapear **ações**, não botões; remapeamento no jogo de todos os controles; inversão por eixo; sensibilidade por
    entrada com ±50%;
  - [XAG 112 (navegação)](https://devdocs.xbox.com/gaming/accessibility/xbox-accessibility-guidelines/112): ordem de
    foco lógica; listas lineares voltam ao início; a entrada que leva o foco a um elemento também o tira de lá;
  - [XAG 113 (foco visível)](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/113);
  - [XAG 114 (contexto: rótulos e cabeçalhos)](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/114);
  - [feature tags](https://learn.microsoft.com/en-us/gaming/accessibility/accessibility-feature-tags): remapeamento
    básico × completo.
- **Game Accessibility Guidelines:**
  [allow controls to be remapped](https://gameaccessibilityguidelines.com/allow-controls-to-be-remapped-reconfigured)
  (nível básico).
- **Game UI Database** (mais de 1.100 jogos; usar como fonte de imagens só para consulta):
  [descrição](https://gamefromscratch.com/the-game-ui-database/). Pesquisa direta no site não feita nesta etapa.

## 2. Padrões encontrados

| Ponto | O que é comum | O que atrapalha |
|---|---|---|
| Divisão das Opções | Jogo, Gráficos/Vídeo, Áudio, Controles; acessibilidade em seção própria (Gears) | opções relacionadas espalhadas (Gears Tactics) |
| Teclado e mouse | lista de ações por grupo de contexto; clicar e pressionar; primária e secundária (Gears 5, TLOU) | ações não listadas (TW:WH3); editar em batalha (Bannerlord) |
| Conflito | ND na maioria; aviso explícito é raro nas fontes | conflito escondido no fim da lista (Spider-Man); tecla morta (HLL); proibir qualquer repetição (TLOU) |
| Restaurar | por ação e geral; clareza sobre o alcance | não saber se reseta tudo ou só a ação (HLL) |
| Sair sem salvar | aviso de descarte (CoH3) | — |
| Gamepad | presets, remapeamento, sensibilidade, zona morta (Gears 5, Halo) | remapeamento limitado (Bannerlord) |
| Mira | sensibilidade e inversão por eixo (XAG 107; BF2042 Off/On/Custom) | — |
| Fixos | Esc / pausa fixo (Spider-Man) | — |
| Navegação | foco lógico, volta ao início, mesma tecla entra e sai (XAG 112) | — |

## 3. Estrutura recomendada para o Noblemen (sem desenho)

Custo no motor, pela etapa 1: **barato**, **médio**, **caro**, **ND**.

### (a) Árvore das Opções
- **Abas como hoje (APP, CONTROLS, DATA, OTHER):** mantidas, sem renomear as do jogo. Barato.
- **APP:** a do jogo (som, música, gráficos, nível de detalhe). Sem mudança.
- **CONTROLS**, na ordem aprovada:
  1. grupo "controles de entrada": PC CONTROLS | EDIT (abre a tela de PC); depois, quando houver, GAMEPAD | EDIT (abre
     a tela de gamepad). Barato (regra `setItemIndex` já implementada);
  2. meio, na ordem do jogo: CONTROLLER, SENSITIVITY, QUICK TURN, LOOK: INVERSE X, LOOK: INVERSE Y;
  3. fim: AUTO ATTACK, AUTO AIM (já implementado na G9.6d passo 2).
  - Subtítulos opcionais ("INPUT", "CAMERA & AIM", "ASSISTS"): médio (`addSubHeader`, efeito I).
- **DATA e OTHER:** as do jogo, sem mudança.
- **Acessibilidade:** não há aba própria; não criar agora (opcional futuro).

### (b) Tela de controles de PC (21 ações do `controls.ini`)
- **Grupos (cabeçalhos):**

  | Grupo | Ações |
  |---|---|
  | MOVEMENT | move_forward, move_back, move_left, move_right |
  | COMBAT | fire, aim, reload, take_cover, jump_cover, run |
  | AMMO | ammo, ammo_1, ammo_2, ammo_3, ammo_4 |
  | MELEE | melee_critical, melee_block |
  | INTERFACE | command, pause (ESC fixo, não editável) |
  | LOADER | pc_mode, screenshot |

  Cabeçalhos: médio.
- **Colunas:**
  - AÇÃO | TECLA 1 | TECLA 2; a tecla 2 só no movimento (decisão 1);
  - linha de 2 colunas: médio;
  - alternativa barata: uma coluna e linha "(2)" para o movimento, como no passo 2.
- **Captura:**
  - clicar → "PRESS A KEY", Esc cancela só a captura;
  - teclas recusadas mostram o motivo;
  - Alt+Enter e Alt+F4 nunca são capturados;
  - médio (plano G9.6d §4).
- **Conflito:**
  - aviso **na linha que perde a tecla** e no topo da lista, não escondido no fim;
  - pela regra da G9.6 a primeira ação fica com a tecla e a outra volta ao padrão ou fica vazia; nada é bloqueado;
  - médio.
- **Padrão:**
  - por ação: botão direito, com a dica no topo (decisão 2);
  - geral: DEFAULT ALL no rodapé, com o alcance explícito ("todas as ações");
  - barato a médio.
- **Rodapé fixo:** APPLY / CANCEL / DEFAULT ALL, com os rótulos do jogo `LABEL_APPLY`, `LABEL_CANCEL`,
  `LABEL_RESET_TO_DEFAULTS`. Médio.
- **Sair sem aplicar:** pergunta "descartar mudanças?" (`ConfirmWindow`, como no CoH3). Médio.
- **Antes do APPLY:** aviso de que os comentários do `controls.ini` se perdem e o `.bak` guarda o original (decisão
  registrada). Barato.
- **Busca/filtro:** evitar (lista curta, 23 linhas). Caro sem ganho.

### (c) Tela de gamepad
- **O que o jogo já tem (C, etapa 1):**
  - `GamePadMap(nome)` com `updateLabels`, `hideButton`, `hideInputAction`, `hideL1R1`/`hideL2R2`,
    `inputActionUpdated`, `onGamePadChange`;
  - `IGamePad::getButtonName` (nomes em texto);
  - `addEditableInputAction`, que mostra os nomes dos botões;
  - textos `LABEL_GAMEPAD`, `LABEL_PRESS_A_TO_SELECT`, `MESSAGE_PRESS_CONTROLLER_BUTTON`;
  - opção CONTROLLER (`Profile::gamePadEnabled`);
  - textura `gamepad.pvr`, conteúdo ND.
- **O que falta:**
  - entrada do controle no carregador (XInput → eventos do Android, G9.6c §5): caro;
  - seção `[gamepad]` no `controls.ini`: médio;
  - zona morta e sensibilidade próprias do stick: médio;
  - ícones por botão: ND (decodificar `gamepad.pvr` primeiro);
  - troca automática de rótulos teclado ↔ controle: ND.
- **Proposta:** lista "AÇÃO | BOTÃO" no mesmo estilo da tela de PC. O diagrama `GamePadMap` vem depois, se
  `gamepad.pvr` for um diagrama usável.

### (d) Pausa da batalha
- Ordem original do jogo, sem a linha PC e sem abrir a tela de controles (decisão G9.6d). Barato (já feito).
- Melhoria futura possível, só se pedida: mesma ordem e uma tela de controles só de leitura ali.

### (e) Essencial, opcional, evitar
- **Essencial:**
  - título e fechar visíveis;
  - grupos de ações;
  - captura com cancelamento;
  - conflito avisado na linha;
  - padrão por ação e geral;
  - APPLY/CANCEL fixos;
  - aviso ao sair sem aplicar;
  - Esc fixo;
  - recorte da lista e rolagem com roda e arrasto.
- **Opcional:**
  - segunda coluna de tecla;
  - subtítulos na aba CONTROLS;
  - descrição curta da ação selecionada;
  - tela de gamepad com diagrama.
- **Evitar:**
  - editar teclas em batalha;
  - ações que existem e não aparecem na tela;
  - conflito escondido;
  - menu mostrando teclas diferentes do que o jogo usa (sempre ler da tabela em memória do `controls.ini`);
  - proibir toda repetição de tecla sem explicar;
  - busca/filtro.

## Integridade
Só pesquisa web pública e leitura de arquivos do projeto. Protegidos (115) antes e depois em
`logs/g9/g97/PROTECTED_BEFORE.txt` / `PROTECTED_AFTER.txt`. Sem build, jogo, rede para o jogo, commit, push ou upload.
