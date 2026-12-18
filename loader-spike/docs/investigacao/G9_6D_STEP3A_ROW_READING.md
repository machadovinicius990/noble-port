# G9.6d passo 3a — leitura: linha de duas colunas dentro da `List` do jogo

Data: 2026-12-08. Responsável: Claude (Opus 5.5). Status: **leitura concluída, entregue para decisão. Nada implementado,
sem build, sem jogo.**

Fonte: cópia x86-64 `E:\Project noble\analysys\x86_64\liborigingame.so` (SHA-256 `51ab41be…`, igual), lida com
`llvm-nm` e `llvm-objdump` (só leitura). **C** = lido no código; **M** = medido em janela anterior; **I** = inferência;
**ND** = não determinado.

## 1. Veredito

**Viável (C/I), com um ponto a provar na própria T3a:** fazer o clique da coluna KEY 2 chegar ao carregador. Se esse
ponto falhar, há uma alternativa (§5), e a decisão volta para você.

## 2. Como a `List` do jogo trata uma linha

- **Item genérico:** `List::addItem(DisplayObject*, bool)` (0xd8e270) aceita qualquer objeto de tela (C). Por dentro
  chama `addChild` (slot 0x598) e o arranjo (slot 0x920).
- **Tamanho:** `List::getItemDimensions` (0xd90cd0) lê a largura e a altura do próprio item (+0x2bc/+0x2c0) (C). A
  lista não conhece colunas. Um segundo botão filho dentro da área da linha não muda a montagem.
- **Toque:** `List::onInput` (0xd8e8e0) trata a rolagem e termina em `UIComponent::onInput` (C), que distribui o toque
  aos filhos. É por esse caminho que o botão de `addButtonOption` já recebe o clique (M, passos 1 e 2).
- **Foco (teclado/controle):** cada botão é registrado no `FocusManager` da lista (`getFocusManager`, slot 0xc40;
  `add`, slot 0x890) com **duas coordenadas**: coluna e linha (o contador +0xe38 vai para uma ou para a outra conforme a
  orientação +0xdec) (C). Logo, dois botões na mesma linha (coluna 0 e 1) são suportados pelo modelo de foco (I forte).
- **Como `addButtonOption` monta a linha** (0x10e2710, C):
  1. cria a linha a partir do modelo de UI do pacote (`UIComponent::getFromSDKData`, 0xd612b0);
  2. põe a linha na lista (slot 0xb68 da lista, com flag 1);
  3. preenche os textos (slot 0x5e8, 3 vezes);
  4. cria o botão, registra o ouvinte do toque (evento **0x793**, `EventDispatcher::addEventListener`) apontando para
     `GameOptionsList::optionChanged`;
  5. registra o botão no foco; posiciona com `Object3D::moveTo`.
- **O editor de teclas do próprio jogo** (`addEditableInputAction`, 0x10e4c00, não usado no Android) monta **um botão
  por ação** e escreve no texto as duas teclas juntas (`InputAction::getDirectionalKeysString`) e o nome do botão do
  controle (`IGamePad::getButtonName`) (C). O jogo não tem pronta uma linha com duas colunas clicáveis.

## 3. Proposta para a linha de duas colunas

1. Linha criada por `addButtonOption` como hoje: nome da ação + botão KEY 1. Tudo que o passo 2 já provou continua
   igual (M).
2. Nas 4 ações de movimento, um **segundo botão** (`LabelButton`, construtor 0xe26370; `setLabel` 0xe29c90) é criado
   pelo carregador e posto como **filho da linha** (slot 0x598), na coluna KEY 2 (`moveTo`).
3. Esse botão é registrado no `FocusManager` na coluna 1 da mesma linha.
4. O nome `pcmap:<ação>:2` é gravado no botão (+0x50), como no passo 1, sem guardar ponteiro.
5. Textura de tecla (aprovada antes) nos dois botões; o botão KEY 1 do jogo é reposicionado para a coluna KEY 1.

**Vida dos objetos:** o segundo botão é filho da linha, então é destruído com ela pelo próprio jogo (I forte). O
carregador não guarda ponteiro (mesma regra da G10.1.1 e do passo 2).

## 4. Ponto ND: o clique do KEY 2 chegar ao carregador

O botão do jogo recebe o toque pelo ouvinte do evento 0x793. O nosso segundo botão precisa de um caminho também. Duas
rotas, nesta ordem:

| Rota | Como | Risco |
|---|---|---|
| A | Registrar no nosso botão o **mesmo ouvinte** que `addButtonOption` registra: `FunctorWrapper` com a mesma tabela (GOT 0x16e3bf0 + 0x10), o mesmo dono (a lista), o mesmo ponteiro de método (16 bytes em 0x822d10) e o mesmo valor 0x300010, evento 0x793. O toque cai em `optionChanged`, onde o passo 1 já identifica o botão pelo nome +0x50. | médio: é a mesma sequência do jogo, mas inclui o encadeamento do `FunctorWrapper` na lista do dono (+0x8) e a retirada ao sair. Copiar exatamente; conferir na T3a. |
| B | Interceptar `LabelButton::onRelease` (0xe2a4f0) e tratar só botões com nome `pcmap:*`; os outros seguem direto ao original. | baixo a médio: função usada por todos os botões, mas a interceptação sai na primeira comparação. |

**Prova na T3a:** clicar em KEY 1 e KEY 2 de uma linha de movimento e ver no log `pcmap:<ação>:1` e `:2`; rolar e
clicar de novo; abrir e fechar a janela várias vezes. Se nenhuma rota funcionar, paro e volto a você com a
alternativa da §5.

## 5. Alternativa se a linha de duas colunas não funcionar

**Alternativa 1: linha extra para a segunda tecla** (é o que o passo 2 já mostra, M)

- `MOVE FORWARD` com KEY 1 numa linha e `MOVE FORWARD (2)` logo abaixo, com a segunda tecla.
- Perda visual:
  - não há duas colunas alinhadas; o cabeçalho "KEY 1 / KEY 2" deixa de fazer sentido (vira "KEY");
  - o grupo MOVEMENT tem 8 linhas em vez de 4 (lista 4 linhas mais longa);
  - a ligação entre as duas teclas da mesma ação fica só no nome "(2)".
- Ganho: tudo pelo caminho do jogo, já testado.

**Alternativa 2: um botão com as duas teclas no texto** ("W / UP"), como o editor do próprio jogo — **não recomendada**:
para editar a segunda tecla seria preciso outro gesto, menos claro.

## 6. Integridade

Só leitura da biblioteca (hash igual). Arquivos escritos: este relatório; acréscimos em `G9_DECISIONS.md` e
`AGENTS.md`. Sem build, jogo, rede, commit, push ou upload. Nenhum arquivo do perfil, de `run/` ou executável tocado.
