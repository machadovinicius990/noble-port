# G9.6d — passo 2: nova ordem da aba CONTROLS e painel só de leitura

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Status: **entregue para aceite, sem aceite.** Passo 3 não iniciado.

**M** = medido em janela/log; **C** = lido no código; **I** = inferência; **ND** = não determinado.

## 1. Build

- `build/g96d2.exe` `edbbc63e54a02482e2aa52525cb2521ab852b6b2e01eb8982f0b3d834d5e352d` = g96d1 + `-DG96D2`.
  - Compilada do zero pelo `build.sh`, que compila todos os fontes a cada execução.
  - Os fontes não foram editados depois da compilação (fontes até 21:17:01, executável 21:17:36). O PE leva
    carimbo de data, por isso não há igualdade byte a byte provada com uma recompilação.
- Builds intermediárias preservadas:

  | Build | Hash | Por que foi substituída |
  |---|---|---|
  | `g96d2-pre-trace-77568c99.exe` | `77568c99…` | sem o log dos 7 valores |
  | `g96d2-T2a1-d4474abe.exe` | `d4474abe…` | tentativa 1: índice da linha PC errado na montagem sem limpeza |
  | `g96d2-T2a2-c268a66b.exe` | `c268a66b…` | tentativa 2: layout do painel |

- Sem `G96D2`, o código pré-processado de `g96d.cpp` e `platform.cpp` é idêntico ao de antes do passo 2 (conferido com
  `clang -E`). Ou seja, a `g96d1` continua reproduzível.
- Diff `logs/g9/g96d2/G9_6D_STEP2.diff`: 0 linhas removidas, 199 acrescentadas, em `src/g96d.cpp`,
  `src/platform.cpp` (acessor das teclas) e `build.sh` (alvo `OUT=g96d2`). `loader.cpp` sem mudança.

## 2. O que foi implementado

- **Ordem da aba CONTROLS** (leitura aceita: `G9_6D_ORDER_READING.md`):
  - depois da montagem da aba e da nossa linha, `List::setItemIndex` (do próprio jogo) leva "PC controls | Edit" ao
    início da aba;
  - AUTO ATTACK e AUTO AIM vão ao fim, nessa ordem. As duas são identificadas pela configuração ligada
    (`Game3DEnvironment::autoAttack` image+0x1832c18 e `autoAim` image+0x1832c14), e cada uma só conta se a sua chamada
    de `addOption` criou exatamente um item. Se faltar uma, nenhuma é movida;
  - nada é recriado.
- **Na pausa da batalha** a ordem original do jogo é mantida, sem a linha PC e sem mover as AUTO (sua decisão).
  Possível melhoria futura, só se você pedir: aplicar a mesma ordem ali.
- **Correção achada na T2 (tentativa 1, M e C):** `OptionsList::addOptionsFor` só limpa a lista quando o flag é 1.
  `OptionsList::addDefaultOptions` monta todas as abas numa lista só, com flag 0 e sem limpar. A linha PC passou a ir
  para o **início do bloco** da aba Controls (índice 0 quando o jogo limpa; contagem anterior quando só acrescenta),
  e não para o índice 0 da lista. Na T2 final: índice 15 na montagem sem limpeza e índice 0 na aba.
- **Painel só de leitura**, aberto pela linha:
  - janela `Window` do jogo em tela cheia, como a `OptionsWindow::initAssets` do jogo: `Global::screenWidth/Height`
    = 569×320 unidades;
  - lista `GameOptionsList` com largura da janela − 20 e altura `uiBounds` − 40, na posição (10, 30);
  - 25 linhas por `addButtonOption`: as 21 ações, com uma segunda linha para cada movimento (decisão 1), e pause como
    "ESC (FIXED)" (decisão 3). As teclas são lidas da tabela em memória do `controls.ini`;
  - aberto por `Layer2D::addWindow` na camada de cima e `Window::open`;
  - **Esc fecha** pelo Voltar do jogo (G9.4d);
  - o toque numa linha do painel só é registrado.
- **Vida dos objetos:**
  - ao reabrir, a janela anterior vai para `Layer2D::removeAndDeleteWindow`, que adia a destruição
    (`OriginApplication::deleteObject`, C/M);
  - os ganchos dos destrutores (`Window` e `GameOptionsList`, posições 0 e 8 da tabela) registram a destruição;
  - os ponteiros antigos nunca são usados de novo.
- **Funções novas usadas** (C, endereços conferidos na instalação): `_Znwm`, `Window::Window`,
  `GameOptionsList::GameOptionsList`, `Object3D::moveTo`, `FocusManager::add`, `Layer2D::addWindow`; e, por posição na
  tabela, `addOption` (int*), `GameOptionsList::optionChanged`, os destrutores, `Window::open`/`isOpen`,
  `setElementSkin`, `addChild`, `removeAndDeleteWindow` e `List::getNumItems`/`getItemAt`/`getItemIndex`/`setItemIndex`.
- **Log só de leitura dos 7 valores** a cada montagem da aba: evidência de que cada linha muda a configuração certa.

## 3. T2 (sem foco pedido; cópia do perfil; sem rede e sem Google Play)

- **Tentativas:** a 1 e a 2 estão preservadas (`run-T2-attempt1/2`, `shots/attempt1/2`); as provas abaixo são da
  tentativa 3, na build final.
- **Foco:** a janela veio para a frente uma vez ao abrir, e não houve outra troca de primeiro plano. Toda a entrada foi
  `PostMessage` do canal de teste. Capturas só da janela do jogo; quadros repetidos marcados, e repetição intencional
  quando a prova é "nada mudou".

| Prova | Capturas | Log |
|---|---|---|
| Linha PC no topo da aba | 02 | `moved to index 0 (tab starts at 0)` |
| AUTO ATTACK e AUTO AIM no fim | 10, 16 | `AUTO ATTACK 3 -> 6, AUTO AIM 4 -> 7 (of 8 items)` |
| Cada uma das 7 opções muda a sua configuração e mantém o valor ao sair (DATA) e voltar | 11-autoattack, 11-autoaim, 11-lookY, 11-lookX, 11-quickturn, 12-sensitivity, 13-controller | uma linha `G9.6d settings` por mudança; só o valor tocado muda (ex.: `autoAttack=1`, depois `autoAim=1`; `sensitivity=2.667`; `gamePadEnabled=1`) |
| Nada trocado ou corrompido; valores devolvidos aos iniciais | 14 (= 02) | último `settings` igual ao primeiro: `0 / 0.250 / 0 / 0 / 1 / 0 / 0` |
| Sem duplicar (trocas de aba e reabertura no Hub) | 15 (= 02), 16 (= 10) | 11 montagens: 11 linhas PC e 11 movimentos AUTO; nenhuma falha de identificação |
| Arrasto rola (aba e painel) | 10, 16; 04 (fim do painel) | — |
| Painel abre, mostra as teclas e fecha com Esc | 03, 04, 06 (= 02) | `opened read-only … 25 rows`; `G9.4d Esc … device Back` |
| Toque no painel só registrado | 05 e 08 (= 04) | `row 'MOVE LEFT' tapped`, `row 'MELEE CRITICAL' tapped … nothing changed` |
| Abrir e fechar várias vezes sem ponteiro solto | 07-cycle-1..3 (= 02) | 4 aberturas; cada janela anterior: `retired window … destroyed (deferred delete)` e `retired list …`; no fim, `Window D0` e `GameOptionsList D0` |
| Pausa da batalha com a ordem original | 21, 22 | `built in battle … heartbeat 1 … vtable image+0x15c0a20: no PC row, original order kept` |

- As capturas 21 e 22 da batalha são **idênticas byte a byte** às capturas 16 e 17 da T1b (`g96d1`, antes da nova
  ordem): a ordem da pausa não mudou.
- Na batalha aparece a linha condicional USER INTERFACE (o botão do LayoutManager), que fica no lugar original.
- Também foi registrado um Esc durante a preparação da batalha, com a lista da pausa montada e a linha recusada
  (`heartbeat 0`, tabela do `Environment`).
- **Não testado:**
  - a **roda do mouse** (precisa de foco real: o comando de teste usa `SendInput` e move o cursor do usuário). O
    mecanismo da G9.5 não mudou;
  - o teclado e o mouse físicos.
- **Limites visuais do painel:**
  - o fundo tem alfa 0,97, então as Opções aparecem muito fracas por trás;
  - a lista não é recortada no topo (uma borda de linha aparece acima da primeira linha visível ao rolar);
  - não há título nem botão de fechar visível (fecha com Esc).
  - Nenhum desses impede o uso. O passo 3 pode resolvê-los com `List::useClippingMask` e um título.

## 4. Para o seu teste físico

- Opções → CONTROLS: "PC CONTROLS | EDIT" no topo e AUTO ATTACK e AUTO AIM no fim. Mude cada uma das 7 opções, saia
  e volte à aba, e confira o valor.
- A roda do mouse e o arrasto rolando a aba e o painel.
- Clicar em EDIT: o painel abre com as teclas atuais; Esc fecha; abrir e fechar algumas vezes.
- Em batalha, Esc → OPTIONS → CONTROLS: sem a linha PC e na ordem original.

## 5. Decisão para quando o gamepad entrar

CONTROLLER (`Profile::gamePadEnabled`) é a opção do gamepad. Pelo seu pedido ela fica no meio. Quando o grupo do
gamepad entrar no topo, ela pode ir para esse grupo com a mesma regra (`setItemIndex` para a posição seguinte à linha
PC), sem refazer o resto. Decisão sua, quando chegar lá.

## 6. Integridade

- Protegidos (115: perfil real, `run/*.ini`, biblioteca, 9 APKs, executáveis anteriores incluindo `g96.exe` e
  `g96d1.exe`): **115/115 iguais** antes e depois (`logs/g9/g96d2/PROTECTED_BEFORE.txt` / `PROTECTED_AFTER.txt`).
- `run/` real só lido.
- Nenhuma chamada de compra, vídeo ou anúncio.
- Nenhum processo do jogo aberto ao fim; encerramento por `quit`, exit 0.
- Sem commit, push ou upload.
