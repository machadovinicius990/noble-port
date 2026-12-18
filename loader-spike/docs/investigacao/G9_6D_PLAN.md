# G9.6d — Painel de remapeamento dentro do jogo: plano (nada implementado, sem build)

Data: 2026-12-07. Responsável: Claude (Opus 5.5).
- Decisão do usuário (`G9_DECISIONS.md`): painel dentro do jogo, aberto pela linha "PC CONTROLS | EDIT" da aba
  CONTROLS; G9.6b parada como reserva.
- Base: sonda da G9.6c (`G9_6C_INGAME_READING.md`). Leitura só da cópia x86-64 (`51ab41be…`).

**M** = medido em janela/log; **C** = lido no código; **I** = inferência; **ND** = não determinado.

## 1. Identificar o botão da linha no clique

- **O que o tratador recebe (C):** `GameOptionsList::addButtonOption` (0x10e2710) cria duas peças:
  - o rótulo (método do slot 0xdd0);
  - o **botão** (slot 0xdd8, um `LabelButton`), que grava **o nome da opção na própria memória, em +0x50**
    (`std::string`, 0x10e2a83) e recebe o ouvinte do toque (evento 0x793 → `optionChanged`, 0x10e2b19).
- O remetente do clique é esse botão. A busca por nome (`getButton`) devolve outra peça da linha, por isso a sonda
  não casou (M).
- **Como reconhecer, sem guardar ponteiro (C):** no tratador, ler o `std::string` em remetente+0x50, com leitura
  protegida, e comparar com o nome da nossa opção.
  - O nome é uma marca do próprio jogo, gravada na criação.
  - Usar um nome que nenhuma opção do jogo use (ex.: "PC controls").
  - Nada é guardado entre chamadas; não há ponteiro solto.

## 2. Linha duplicada e recriação

- **Medido na sonda:**
  - o jogo chama `addOptionsFor` na montagem inicial e a cada troca de aba, e a lista é limpa antes de remontar a
    aba: a linha apareceu uma vez só;
  - **no Hub**, reabrir as Opções reaproveita a mesma lista, sem remontar, e a linha continua lá;
  - **na pausa da batalha** a lista é nova, e a linha foi acrescentada nela.
- **Proteção extra (I):** antes de acrescentar, perguntar ao jogo se já existe linha com esse nome
  (`getButton(nome)`); se existir, não acrescentar. A conferir no primeiro passo: se a busca não devolve peça de uma
  remontagem anterior.
- **Na batalha:** a linha **não é acrescentada** (mesmo critério de batalha da G9.5/G9.6). O painel não abre ali.

## 3. Abrir uma janela do jogo com lista

- **Modelo do próprio jogo (C):** `GameOptionsList::getInputActionWindow` (0x10efbf0), a janela de edição de teclas
  que o jogo não usa:
  1. cria um `Window` (0xf00 bytes);
  2. aplica o fundo (`setElementSkin`, slot 0x988, cor 0x444444) e uma borda;
  3. cria um `GameOptionsList` (0x1160 bytes) dentro dele (`moveTo`, `addChild`);
  4. acrescenta uma linha por ação (slot 0xd08);
  5. registra no foco.
  - Quem abre é `addInputActionsMenu`, que entrega a janela à camada de cima (`TopLayer`, slot 0x9a8).
  - Abrir e fechar animam como as outras janelas do jogo (`Window::open`/`close`).
- **Plano:** o carregador faz o mesmo com as funções do jogo.
  - Memória pelo mesmo alocador que o jogo usa (I).
  - Linhas:
    - `addHeader`/`addSubHeader` para os títulos ("BATTLE", "LOADER");
    - `addButtonOption(nome da ação, teclas)` para cada ação;
    - `addStaticOption` para avisos.
  - O jogo desenha, rola (inclusive com a roda da G9.5) e anima.
- **Dono:** a janela passa a ser do jogo quando é aberta. O carregador guarda só o ponteiro da lista do painel, e o
  apaga quando o jogo destrói essa lista (interceptar o destrutor de `GameOptionsList` e conferir se é a nossa, como
  na G10.1.1).
- **Fechar:**
  - Esc = Voltar do jogo, que fecha a janela do topo (G9.4d): **cancela sem gravar**;
  - "APPLY" grava e fecha;
  - "CANCEL" fecha sem gravar.

## 4. Capturar a tecla ou o botão do mouse

- **Entrar em captura:** clicar no botão de uma ação liga o modo captura. O botão passa a mostrar "PRESS A KEY"; o
  painel é remontado, sem guardar ponteiro de botão.
- **Interceptar a entrada (C, `src/platform.cpp`):** na janela do carregador, enquanto a captura está ligada, a
  próxima `WM_KEYDOWN` ou `WM_LBUTTON/RBUTTON/MBUTTONDOWN` é consumida antes de tudo:
  - não vai a `on_input_code`;
  - não vira toque;
  - não chega ao jogo, que não reage por trás.
  - O soltar correspondente também é consumido.
- **Teclas recusadas na captura:**
  - Enter, Alt;
  - setas e PageUp/PageDown (rolagem da G9.5);
  - Ctrl+Shift+F9/F10/F11/F12;
  - a roda (não é capturável).
  - O botão mostra o motivo, e a captura continua.
- **Esc:**
  - na captura: cancela só a captura (consumido, não vira Voltar);
  - fora da captura: é o Voltar normal, que fecha o painel (cancelar).
- **Segurança:**
  - perder o foco, fechar o painel ou entrar em batalha cancela a captura;
  - ao abrir e ao fechar, soltar tudo (`release_held_inputs`, G9.6);
  - as ações do carregador ficam desligadas enquanto o painel estiver aberto.

## 5. Nomes, conflito, aviso e "padrão"

- **Nomes (I):** em inglês, como o resto do jogo (decisão da G9.3): MOVE FORWARD, MOVE BACK, MOVE LEFT, MOVE RIGHT,
  FIRE, AIM, RELOAD, TAKE COVER, JUMP COVER, RUN, AMMO MENU, COMMAND MODE, PAUSE, AMMO 1 … AMMO 4, MELEE CRITICAL,
  MELEE BLOCK, PC MODE, SCREENSHOT. As teclas usam os nomes do `controls.ini`, e o mouse aparece como "LEFT MOUSE",
  "RIGHT MOUSE", "MIDDLE MOUSE".
- **Duas teclas:** hoje só o movimento usa duas (W/↑ etc.).
  - Proposta: uma linha por ação mostrando "W / UP".
  - O clique troca a primeira tecla. A segunda das ações de movimento ganha uma linha própria ("MOVE FORWARD (2)").
  - As outras ações ficam com uma tecla.
- **Conflito:** valem as regras da G9.6 (a primeira ação do arquivo fica com a tecla). O painel calcula o resultado
  antes de aplicar. A linha da ação que perderia a tecla mostra o aviso (`addStaticOption`: "Q: USED BY AMMO MENU →
  DEFAULT"). Nada é bloqueado.
- **Padrão por ação:** proposta, clique com o botão direito no botão da ação (fora da captura). Uma linha de ajuda no
  topo explica. Alternativa: uma linha "DEFAULT" depois de cada ação, mas isso dobra o tamanho da lista.
- **Linhas finais:** "DEFAULT ALL", "APPLY", "CANCEL".
- **Ações protegidas** (movimento, pause, pc_mode): não podem ficar vazias. Pause fica com ESC fixo, a menos que você
  decida outra coisa (pergunta da G9.6b).

## 6. Testes: o que precisa do jogo na frente

- **O canal de teste entrega mensagens direto à janela do jogo (C, `post_input` e `click` em `src/loader.cpp`):**
  `click x y` e `key X down/up` usam `PostMessage`, **sem precisar de foco**. Dá para testar sem pôr o jogo na frente:
  abrir as Opções, clicar na linha, abrir o painel, capturar teclas e botões do mouse, Esc, aplicar e cancelar.
- **Precisam de foco real:**
  - as combinações Ctrl+Shift (o carregador lê o estado real das teclas);
  - Alt+Tab, Alt+Enter, tela cheia;
  - o comando `focus` dos scripts, que **não será usado**.
- **Ponto de atenção (I):** a abertura do jogo cria uma janela nova, e o Windows pode dar a ela o primeiro plano ao
  aparecer. Peço autorização para cada janela de teste e aviso antes.
- **Janelas propostas**, cada uma curta (até 10 min), em cópia do perfil e do `controls.ini`, sem rede e sem Google
  Play, capturas só da janela do jogo:

  | Janela | O que testa |
  |---|---|
  | T1 | linha na aba CONTROLS, clique reconhecido, reabrir, batalha sem a linha |
  | T2 | painel abre e fecha com Esc, abre e fecha várias vezes, sem ponteiro solto |
  | T3 | captura (tecla, botão do mouse, recusadas, Esc), conflito, padrão, aplicar e cancelar; arquivo e `.bak` na cópia |
  | T4 (com foco, só com você fora) | Ctrl+Shift, Alt+Enter/tela cheia, Alt+Tab com o painel aberto |

## 7. Esforço, riscos e ordem

- **Esforço:** médio a alto, em 4 passos pequenos, cada um com aceite seu:
  1. **Passo 1:** linha "PC CONTROLS | EDIT" definitiva. Reconhecimento pelo nome em +0x50, sem duplicar, fora da
     batalha. O clique só registra. (T1)
  2. **Passo 2:** painel só de leitura. Janela do jogo com as 21 ações e as teclas atuais; fecha com Esc; destrutor
     interceptado. (T2)
  3. **Passo 3:** captura e edição numa tabela pendente. Recusas, Esc, conflito, padrão por ação e geral; ainda sem
     gravar. (T3, parte 1)
  4. **Passo 4:** aplicar. Validação, `.bak` numerado, gravação, aplicação pelo caminho da recarga da G9.6; cancelar.
     Depois, regressão curta. (T3, parte 2, e T4)
- **Riscos:**
  - vida dos objetos do jogo (mitigado: só o ponteiro da lista, apagado no destrutor);
  - campos internos (+0x50, slots 0x988/0x598/0xd08/0x9a8), conferidos em cada passo;
  - captura engolindo uma tecla a mais (mitigado: cancela ao perder o foco ou fechar);
  - fonte do jogo sem alguma letra (nomes só em inglês, ASCII).
- **Sempre valendo:**
  - Esc fecha o painel;
  - Alt+Enter e Alt+F4 nunca passam pela captura;
  - o Ctrl+Shift+F12 da G9.6 restaura o padrão mesmo com o painel quebrado;
  - o `controls.ini` continua sendo a fonte das teclas.
- **Para depois (gamepad):** coluna do botão do controle no mesmo painel, leitura do XInput entregue como teclas e
  eixos do Android (G9.6c §5), seção `[gamepad]` no `controls.ini`.

## 8. Decisões pedidas

1. Segunda tecla: linha própria só para as 4 de movimento (proposto), ou uma segunda linha para todas?
2. Padrão por ação: botão direito no botão da ação (proposto) ou uma linha "DEFAULT" por ação?
3. Pause: ESC fixo (proposto) ou segunda tecla editável?
4. Autorizar as janelas T1 a T3 sem foco quando chegar a cada passo; a T4 só com você fora.

## 9. Integridade

Só leitura do binário e dos fontes. Nenhum arquivo do jogo, perfil ou `run/` alterado; sem build. Hashes dos
protegidos antes e depois em `logs/g9/g96c/PROTECTED_BEFORE_PLAN.txt` / `_AFTER_PLAN.txt`. Sem commit/push.
