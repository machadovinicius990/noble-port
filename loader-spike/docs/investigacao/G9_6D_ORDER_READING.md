# G9.6d — nova ordem da aba CONTROLS: leitura (sem build)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Só leitura da cópia x86-64 (`51ab41be…`, igual antes e depois),
com `llvm-objdump`, `llvm-nm` e `llvm-readelf`. Nada compilado, executado ou alterado no jogo.

**M** = medido em janela/log; **C** = lido no código; **I** = inferência; **ND** = não determinado.

Pedido: "PC controls | Edit" no **topo** (grupo de controles de entrada, onde entra o gamepad depois); AUTO ATTACK e
AUTO AIM no **fim**; o resto (CONTROLLER, SENSITIVITY, QUICK TURN, LOOK: INVERSE X/Y) no meio, na ordem de hoje.

## 0. Como a aba é montada

- **A lista é um `List` do jogo (C).** `GameOptionsList` herda de `List`. `GameOptionsList::clear` (0x10e1220) chama
  `List::clearItems` (slot 0xb50). Cada linha entra por `List::addItem` (slot 0xb68): em `addButtonOption`
  (0x10e2a50) e nas outras funções de acréscimo.
- **`OptionsList::addOptionsFor` (0x1057970) começa por `clear` (slot 0xc58) e cria as linhas na ordem das
  chamadas (C).** Ramo "Controls", com a configuração que cada linha liga (4º argumento, lido pela GOT):

  | Ordem | Linha | Chamada | Liga | Condição |
  |---|---|---|---|---|
  | — | botão do LayoutManager | `addLayoutManagerButton` (0xca0) | — | `Game::controls == 2` e `hasDraggableObjects` (C); não aparece no PC (M) |
  | 1 | CONTROLLER | `addOption` int* (0xcc0) | `Profile::gamePadEnabled` | — |
  | 2 | SENSITIVITY | `addOption` float* (0xcf0) | `Game3DEnvironment::sensitivity` | — |
  | — | FORCE TOUCH | `addOption` int* | `Player::forceTouchEnabled` | `Device::obj` slot 0x48 (C); não aparece no PC (M) |
  | 3 | AUTO ATTACK | `addOption` int* | `Game3DEnvironment::autoAttack` | — |
  | 4 | AUTO AIM | `addOption` int* | `Game3DEnvironment::autoAim` | — |
  | 5 | QUICK TURN | `addOption` int* | `Player::quickTurnEnabled` | — |
  | 6 | LOOK: INVERSE X | `addOption` int* | `Game3DEnvironment::inverseLookX` | — |
  | 7 | LOOK: INVERSE Y | `addOption` int* | `Game3DEnvironment::inverseLookY` | — |
  | 8 | PC CONTROLS \| EDIT | nossa linha, `addButtonOption` depois do original (passo 1) | — | fora da batalha |

## 1. Linha no começo da aba

- **`addButtonOption` não aceita posição (C):** só nome e texto, e acrescenta no fim com `addItem`.
- **O `List` do jogo tem posição (C):**
  - `List::addItemAt(obj, índice, bool)` (slot 0xb70);
  - `List::setItemIndex(obj, índice)` (slot 0xb78, 0xd8e550), que faz `getItemIndex` → `removeItem(obj, false)` (tira
    sem descartar) → `addItemAt(obj, índice, true)`. `addItemAt` e `removeItem` chamam `List::draw` (slot 0x920), que
    redistribui as linhas.
- **Proposta:** não interceptar no meio da montagem. Depois do `addOptionsFor` original e do nosso `addButtonOption`,
  pegar a linha nova como o último item (`getNumItems` slot 0xba8, `getItemAt` slot 0xb90) e chamar
  `setItemIndex(linha, 0)`. O ponteiro é usado só dentro da mesma chamada e não fica guardado.
- **Alternativa descartada:** interceptar `clear` (slot 0xc58) para acrescentar logo depois da limpeza. Exigiria
  estado entre duas funções e ficaria acoplado ao ponto exato da limpeza, sem ganho.

## 2. AUTO ATTACK e AUTO AIM para o fim

- **Só pela ordem de criação não dá (C):** as linhas são criadas dentro do original, numa sequência fixa. Mudar a
  sequência exigiria alterar o código do jogo; a reordenação tem de ser feita depois que a lista está pronta.
- **Identificação das duas linhas sem depender de texto ou posição (proposta):**
  - durante a nossa chamada do `addOptionsFor` da aba Controls, interceptar o slot 0xcc0 (`addOption` int*) da tabela
    de `OptionsList`;
  - quando o ponteiro ligado for `&Game3DEnvironment::autoAttack` ou `&autoAim` (endereços resolvidos na instalação),
    guardar, **só durante essa chamada**, o último item da lista logo depois de criado;
  - ao fim, `setItemIndex(AUTO ATTACK, último)` e depois `setItemIndex(AUTO AIM, último)`. As duas mantêm a ordem
    entre si.
  - Se uma delas não for encontrada, não mover nenhuma (registrar no log).
- **A reordenação não troca nem corrompe opções:**
  - `addOption` grava a ligação nome → `int*` num mapa do próprio objeto, por nome e não por posição (C: inserção no
    `std::map` em 0x10e1efa);
  - `optionChanged` (0x10e6060) identifica a opção copiando o nome do remetente e comparando nomes e mapas (C,
    lido em parte: comparações de texto e busca em mapa por nome);
  - `setItemIndex` só muda a posição do objeto de exibição, não recria nem apaga a linha (C, `removeItem` com
    `false`);
  - nenhum uso de índice de item (`getItemAt`/`getItems`) foi encontrado em `GameOptionsList`/`OptionsList`. O único
    uso de contagem é `getNumItems` em `addSubHeader` (C), que não é chamado na aba Controls.
- **Grau:** a ligação por nome é C; o comportamento visual completo depois do `setItemIndex` nesta lista é **I** até a
  janela. O jogo usar `setItemIndex` em outras listas é ND: as 17 chamadas do slot 0xb78 achadas são de outras
  classes com outro método nesse slot.

## 3. O que muda

- **Proteção contra duplicar:** nada muda. A linha continua acrescentada uma vez por montagem, depois da limpeza do
  próprio jogo (C, M no passo 1). Mover não cria objeto.
- **Reconhecimento do clique:** nada muda. O nome em +0x50 do botão continua o mesmo, e a posição não entra no teste.
- **Rolagem da G9.5:**
  - a roda gera o evento do próprio `ScrollPane` na posição do cursor (G9.5);
  - a altura total da lista não muda, só a ordem (I);
  - a linha PC fica visível sem rolar; AUTO ATTACK e AUTO AIM passam a exigir rolagem, como hoje a linha PC.
- **Navegação por foco (teclado/controle):** `List::getFocusManager` existe; a ordem de foco deve seguir a ordem dos
  itens (I/ND). O controle está desligado no PC (CONTROLLER DISABLED).

## 4. Riscos, teste físico e o grupo do gamepad

- **Riscos:**
  - `draw` da lista chamado três vezes a mais na montagem da aba (custo de uma redistribuição, sem medida);
  - se o jogo um dia remontar só uma parte da aba, a ordem poderia se desfazer até a próxima remontagem (I);
  - ponteiros da lista e das linhas usados só dentro da chamada, nenhum guardado;
  - linhas condicionais (LayoutManager, FORCE TOUCH), se aparecerem, ficam no meio, onde o jogo as pôs.
- **Para o seu teste físico:**
  - a aba CONTROLS abre com PC CONTROLS no topo;
  - AUTO ATTACK e AUTO AIM no fim;
  - mudar cada uma das 7 opções e confirmar que a opção certa muda (inclusive depois de sair e voltar à aba);
  - roda do mouse e arrasto rolando normalmente;
  - EDIT continua sem efeito no passo 1 e abre o painel no passo 2.
- **Gamepad depois, sem refazer a ordem:**
  - o topo vira um grupo com contador: cada linha do grupo é criada e posta em `setItemIndex(linha, k)`, k = 0, 1, 2…
    na ordem do grupo (PC primeiro, depois as do gamepad);
  - o meio e o fim não são tocados.
  - Ponto para decisão futura: CONTROLLER (`Profile::gamePadEnabled`) é de gamepad. Pelo seu pedido ele fica no meio;
    quando o grupo do gamepad entrar, pode-se mover para o topo com a mesma regra.
- **Avaliação:** reordenar as linhas existentes usa só funções do próprio `List` e não mexe nas ligações. Considero
  o risco baixo, não alto. A alternativa (só a linha PC no topo) continua disponível se a janela mostrar algum
  problema.

## 5. Para o passo 2 (`g96d2`), depois do aceite

- Ordem nova implementada junto com o painel só de leitura.
- A T2 ganha:
  - capturas da aba no topo e no fim;
  - mudança de uma opção do meio e de uma do fim, com o valor conferido no log;
  - reabrir, trocar de aba e pausa da batalha (sem a linha; ordem das outras igual à do jogo ou à nova, a decidir:
    proposta, a mesma ordem nova também na batalha).

## 6. Integridade

Só leitura do binário (hash `51ab41be…` igual antes e depois). Sem build, janela, perfil ou `run/` tocados. Arquivos de
trabalho só na pasta temporária da sessão. Sem commit, push ou upload.
