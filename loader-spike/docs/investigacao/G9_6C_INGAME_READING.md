# G9.6c — Remapeamento "dentro do jogo": estudo e sonda (nada de painel)

Data: 2026-12-07. Responsável: Claude (Opus 5.5).
- Leitura do binário x86-64 (`51ab41be…`).
- Uma sonda de teste (`build/g96cprobe.exe` `4c8ef857…`, = g96 + `-DG96C`, `src/g96c.cpp`), rodada com o usuário
  fora do computador.
- Cópia do perfil (`logs/g9/g96c/run-copy-P1`), sem rede e sem Google Play, capturas só da janela do jogo.

A G9.6b continua parada. Sem painel, commit, push ou upload.
**M** = medido em janela/log; **C** = lido no código; **I** = inferência; **ND** = não determinado.

## 1. Aparência: dá para usar o visual do jogo?

**Sim, sem desenhar nada do zero (M+C).**
- A sonda acrescentou na aba CONTROLS a linha "PC CONTROLS | EDIT" chamando a própria função do jogo
  (`GameOptionsList::addButtonOption`). O jogo a desenhou com a fonte, a caixa e o botão das outras linhas, e ela
  rola com a lista (`P1-controls-end`).
- Os objetos de interface do jogo têm construtores exportados: `Window`, `OptionsList`/`GameOptionsList`, `LabelButton`,
  `LabelToggle`, `Sprite`, `Fill`.
- O jogo já tem até uma janela de edição de ações pronta (`GameOptionsList::getInputActionWindow`, com
  `addEditableInputAction`, `editInputAction`, `finalizeInputAction`).

**Menor forma de ter o painel "parecendo do jogo" (I):** abrir uma janela do jogo com uma lista do jogo e uma linha
por ação ("FIRE | MOUSE1"), montada com as mesmas funções. O próprio jogo desenha, rola e anima a abertura. Não é o
editor nativo: ele grava no `data.fm` e não conhece o mouse nem as ações do carregador, então serve só de modelo.

## 2. Botão no CONTROLS

- **Por que "Controls / Edit" não aparece (C, confirmado por M):**
  - as Opções deste jogo são `OptionsWindow` (criada pela janela de pausa), com uma lista `OptionsList`;
  - `OptionsList` é **subclasse** de `GameOptionsList`: o construtor chama o da base, e o objeto tem 0x11c8 bytes
    contra 0x1160;
  - ela substitui `addOptionsFor` (0x1057970) por uma versão que nunca acrescenta essa linha;
  - na sonda, o log confirmou a classe `11OptionsList` em todas as aberturas.
- **Linha nova sem mexer no pacote (M):** funciona. A sonda intercepta, só na memória, a entrada de `addOptionsFor`
  na tabela da `OptionsList` e, na aba "Controls", chama `addButtonOption("PC controls", "Edit")`. A linha aparece
  no fim da aba (`P1-controls-end`). Não foi preciso outro tipo de linha nem linha própria.
- **Como o clique chega (M+C):**
  - o toque na linha chega ao tratador da lista, `OptionsList::optionChanged` (entrada interceptada na mesma tabela);
  - o remetente é um `LabelButton` (`P1-click`, log);
  - **mas não é o mesmo objeto** que `getButton("PC controls")` devolve. A sonda, que comparava com ele, não o
    reconheceu e deixou o tratador do jogo seguir, sem efeito visível;
  - para a implementação, a linha precisa ser identificada de outro jeito: pelo texto do remetente ou guardando o
    botão que a própria `addButtonOption` cria, conferido a cada clique (ND, uma leitura curta).
- **Dono dos objetos e reabertura (M):**
  - a linha pertence à lista, e a lista à janela de Opções;
  - **fechar e reabrir as Opções no Hub reaproveita a mesma lista** (mesmo ponteiro, sem nova montagem, linha ainda
    lá; `P1-reopen`): a janela fica guardada pela janela de pausa;
  - **nas Opções da pausa da batalha a lista é outra** (outro ponteiro) e a linha é recriada (log, linha #4);
  - a sonda não guarda ponteiro entre chamadas, então não há ponteiro solto. Uma implementação precisa manter isso:
    nada guardado, tudo relido no clique.
  - O jogo chama `addOptionsFor` duas vezes por aba (montagem inicial e troca de aba): a linha é acrescentada a cada
    remontagem da lista, sem duplicar na tela (M).
- **Na batalha** a linha também aparece; numa implementação ela ficaria desligada ali, porque o painel não abre na
  batalha (I).
- **Erro meu:** ao testar o clique em outra linha, liguei LOOK: INVERSE X na cópia do perfil e desliguei em seguida
  (`P1-click-other`, `P1-revert`); o perfil real não foi tocado.

## 3. Entrada com o painel aberto

- Uma janela do jogo aberta por cima já bloqueia os toques no que está atrás: é como as outras janelas do jogo
  funcionam (I, pelo comportamento visto em todas as telas).
- O carregador desligaria as próprias ações (movimento, tiro etc.) enquanto o painel estiver aberto, como a pausa
  faz (I).
- Na captura, o carregador consome a próxima tecla ou botão do mouse sem repassar ao jogo.
- Soltar tudo ao abrir e ao fechar, com a rotina da G9.6 (`release_held_inputs`).
- Esc = Voltar do jogo, que fecha a janela do jogo = cancelar.
- **Diferença para a G9.6b:** lá o Windows tira o foco e o jogo solta tudo sozinho; aqui o carregador precisa engolir
  as teclas da captura. Esforço parecido nessa parte, mas os testes precisam do jogo em foco.

## 4. Estado e escala

- **Usa o contexto e o desenho do próprio jogo (C+M):** a linha foi desenhada pelo jogo na tela virtual 1280×720,
  esticada como o resto. Não precisa de contexto GL próprio nem de desenho do carregador.
- Tela cheia sem borda: igual ao resto do jogo.
- A abertura rápida não muda: o painel só seria criado quando pedido.
- **Riscos:**
  - vida dos objetos (como na G10.1.1): mitigado por não guardar ponteiros;
  - identificação do clique (ponto 2);
  - ordem das linhas na lista;
  - textos com letras que a fonte do jogo não tenha (só ASCII, I).

## 5. Gamepad

- **Como os botões chegam ao jogo (C):**
  - `android_main` (0xcd40e0) trata eventos de tecla do Android: código da tecla − 19, entre 0 e 0x59 (DPAD e
    `AKEYCODE_BUTTON_*`), vira um botão interno por uma tabela, com pressionado ou solto;
  - os eixos (joystick, origem `0x1000200`) vão pelo mesmo driver, `fm::androidDriver` (função do slot 0x148), com o
    valor;
  - antes de tratar o joystick, o código confere um sinal em `GamePad::obj+0x10` (ligado/desligado; provavelmente a
    opção CONTROLLER, I).
- **O que existe (C):**
  - `IGamePad` (`addPendingInput`, `getButtonName`, `isConnected`, `setEnabled`, `findGamePads`), `GamePad::obj`;
  - `GamePadMap`, que mostra os botões na tela;
  - o perfil guarda o botão do controle por ação (`getInputActionGamePadButton`);
  - navegação de menus por foco (`FocusManager`, `ScrollingFocusManager`), visto na G9.5.
- **Caminho provável (I):** o carregador lê o controle do Windows (XInput) e entrega como eventos de tecla e de
  joystick do Android pela fila falsa que já existe (ele já envia teclas do Android, como Voltar e Enter, e já trata
  `AMotionEvent_getAxisValue`). Com a opção CONTROLLER ligada, o próprio jogo cuidaria de menus, foco e batalha.
- **Remapeamento do gamepad:** o mesmo painel serviria (uma coluna "botão do controle"); a fonte seria uma seção
  `[gamepad]` no `controls.ini`.
- **Etapa própria.** ND: se o jogo, com o controle ligado, cobre toda a batalha e os menus no Android.

## 6. Comparação com a G9.6b (janela do Windows)

| | G9.6b (janela do Windows) | Painel dentro do jogo |
|---|---|---|
| Esforço | médio | médio a alto: a linha já funciona (M); faltam a janela, as linhas por ação, a captura e a identificação do clique |
| Risco | baixo a médio | médio: objetos do jogo (mitigado), clique, captura engolindo teclas |
| Aparência | estilo Windows (adaptação) | do jogo (fonte, caixas, rolagem, animação) |
| Abrir | combinação, barra de título, `--controls` | a linha no CONTROLS (mouse, sem teclado), mais a combinação |
| Testes sem pôr o jogo na frente | possível em boa parte (mensagens para a janela da tela) | não: precisam do jogo em foco, então só com você fora do computador |
| Reaproveitado da G9.6 | validação, `.bak`, restaurar, aplicar com tudo solto | igual |

## 7. Recomendação

1. **Painel dentro do jogo como caminho principal.** A sonda tirou o maior risco: a linha no CONTROLS funciona sem
   mexer no pacote e com o visual do jogo. A janela do Windows (G9.6b) fica **como reserva, sem implementar**.
2. **Antes de implementar, uma leitura curta (sem build):**
   - como identificar o botão da linha no clique (texto do remetente ou o botão criado);
   - como abrir uma janela do jogo com lista (modelo: `getInputActionWindow`).
3. **Implementação em duas partes:**
   - (a) painel com as 21 ações e a captura (teclado e mouse), com as regras, o `.bak` e o restaurar da G9.6;
   - (b) depois, gamepad (XInput → entrada do Android), com remapeamento no mesmo painel.
4. **A G9.6b deve continuar parada:** se o painel no jogo for aprovado, ela vira trabalho jogado fora. Fica como
   reserva caso a leitura do item 2 mostre um bloqueio.
5. **Testes do painel:** precisam do jogo em foco. Só com você fora do computador, ou no seu teste físico.

## 8. Integridade

- Perfil real (`data.fm` `f4d06867…`), `run/*.ini` (inclusive `controls.ini`), biblioteca, 9 APKs e executáveis iguais
  antes e depois (`logs/g9/g96c/PROTECTED_BEFORE.txt` / `_AFTER.txt`).
- Sonda: saída 0, 0 travamentos, nenhuma chamada de compra, vídeo ou anúncio.
- Código: só acréscimos (`src/g96c.cpp` novo, `#ifdef G96C` em `src/loader.cpp`, alvo em `build.sh`); sem `G96C` o
  `loader.cpp` é idêntico ao de antes.
- **Erro meu de script:** a primeira abertura gravou na pasta `logs/g9/g96cc`, movida depois para `logs/g9/g96c`. Os
  scripts foram corrigidos.
- Sem commit/push.
