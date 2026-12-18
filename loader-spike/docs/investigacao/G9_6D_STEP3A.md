# G9.6d passo 3a — janela no layout novo (só leitura), coluna KEY 2 e rota B

Data: 2026-12-08. Responsável: Claude (Opus 5.5). Status: **entregue para aceite, sem aceite.**

**M** = medido em janela/log; **C** = lido no código; **I** = inferência; **ND** = não determinado.

## 1. Build

- `build/g96d3a.exe` `fb138428ee151da149c46d7003b0764eaa81a48cb34a4f576dcececdcea83057` (= g96d2 + `-DG96D3A`).
- Builds das tentativas preservadas: `g96d3a-T3a1-crash-be1eee3d.exe`, `g96d3a-T3a2-dfc5b0e5.exe`, `g96d3a-T3a3-69562fb0.exe`;
  cópia da final `g96d3a-T3a4-fb138428.exe`. `g96d2.exe` (`edbbc63e…`) inalterada.
- Código: só acréscimos (`logs/g9/g96d3a/G9_6D_STEP3A.diff`: 249 linhas novas, 0 removidas) em `src/g96d.cpp` sob
  `#ifdef G96D3A`, e um alvo novo em `build.sh`. `src/platform.cpp` e `src/loader.cpp` não mudaram. Sem `G96D3A`, as
  builds anteriores compilam o mesmo código.
- Texturas: as 4 provisórias aprovadas, embutidas por `res/g96d3a/MakeSheet.py` em `src/g96d3a_tex.h` (folha 512×128
  com as 4 cantoneiras e a tecla; moldura 128×128 e pergaminho 256×256 em texturas próprias), alfa pré-multiplicado e
  linhas invertidas como na G9.4e. Arte nova (adaptação), não peça do original.

## 2. O que a janela faz (só leitura)

- Moldura de couro: pele de fundo da própria janela (elemento 1000), tela inteira, 9-slice 24 u. Pergaminho repetido
  (4×2), 4 cantoneiras.
- Título "PC CONTROLS", cabeçalho fixo ACTION / KEY 1 / KEY 2, linha de ajuda em 3 partes, rodapé fixo DEFAULT ALL /
  CANCEL / APPLY. Tudo com a fonte do menu do jogo (`GameOptionsList::getLabel` e `getButton`, os mesmos que
  `addButtonOption` usa), recolorido.
- Lista do jogo recortada (`List::useClippingMask`), grupos MOVEMENT, COMBAT, AMMO, MELEE, INTERFACE, LOADER (rótulos
  próprios), 21 ações. Pause mostra `ESC (FIXED)`.
- KEY 2 só nas 4 ações de movimento: `LabelButton` criado pelo `getButton` da lista, filho da linha de
  `addButtonOption`, registrado no `FocusManager` na coluna 1. Nenhum ponteiro de botão guardado.
- Nomes nos botões (+0x50): `pcmap:<ação>:1`, `pcmap:<ação>:2`, `pcf:default_all|cancel|apply`.
- Nada é gravado: nenhum clique muda tecla ou arquivo.

## 3. Rota B (prova do KEY 2)

`LabelButton::onRelease` (tabela `LabelButton`, posição 0xa10, image+0x15ab3d8) envolvido: registra só botões
`pcmap:*` e `pcf:*`, e toda chamada segue ao original. **A rota B funcionou; a rota A não foi necessária.**

| Prova (T3a, tentativa 4) | Resultado |
|---|---|
| KEY 1 de MOVE FORWARD | `pcmap:move_forward:1`, flag 1 (também chegou ao `optionChanged` do jogo) |
| KEY 2 de MOVE FORWARD e MOVE RIGHT | `pcmap:move_forward:2`, `pcmap:move_right:2`, flag 1 |
| Rodapé | `pcf:default_all`, `pcf:cancel`, `pcf:apply`, flag 1 |
| Rolar (arrasto) e clicar de novo | `pcmap:move_back:2`, `pcmap:move_left:2`, `pcmap:fire:1` nas novas posições |
| Arrasto começando sobre uma tecla | `pcmap:move_right:1` com **flag 0** (soltar após arrastar ≠ clique); arrastos fora das teclas não registram nada |
| Abrir e fechar 3 vezes (Esc + EDIT) | janela e lista antigas destruídas pelo próprio jogo (destrutores registrados), nova abre; KEY 2 da janela nova responde (`pcmap:move_forward:2`) |
| Queda | nenhuma (`CRASH` 0 vezes, saída 0) |

Para o 3b: contar como clique só `flag 1` (M).

## 4. Legibilidade do texto

- A fonte do menu do jogo é branca. Sobre o pergaminho, a troca para tinta escura (`DisplayObject::setColorRecursive`)
  **funcionou** nas linhas e nos cabeçalhos (M, capturas). Nas teclas, o texto fica no `TextField` em +0x930 do
  `LabelButton`; recolorido, ficou escuro e legível sobre a tecla bege (M).
- Título em cor de pergaminho sobre o couro; ajuda em bege claro; rodapé com tecla tingida de latão e texto escuro.

## 5. Tentativas (preservadas em `logs/g9/g96d3a/`)

| Tentativa | Resultado | Causa / correção |
|---|---|---|
| T3a (1) | **queda** ao abrir a janela | `setColorRecursive` num item da lista criado por `addHeader` cujo primeiro valor não era tabela virtual. Corrigido: sem recolorir itens de `addHeader`; grupos com rótulo próprio; toda chamada de cor passa por checagem de tabela virtual. Elementos de pele com ids novos não são criados (`getElement` nulo): trocado por sprites. |
| T3a2 | abriu, layout errado | eixo Y dos filhos da janela cresce para cima (M); moldura 9-slice em peça de folha desenhou a folha inteira; `LabelButton::getLabel` devolve o texto, não o campo. Cliques da rota B já provados aqui. |
| T3a3 | layout certo, moldura pequena | sprite 9-slice avulso fica no tamanho natural (M). Corrigido usando a pele da janela. |
| T3a4 | **prova completa** | ver §3. |

## 6. Limites e pendências

- KEY 2 destruído com a linha: inferência forte (I), não medido diretamente (não há gancho no destrutor do botão);
  janela e lista destruídas medidas (M).
- Roda do mouse, Alt+Enter e Alt+Tab não testados (precisam de foco; ficam para a T4).
- Navegação por teclado entre KEY 1 e KEY 2 (coluna 1 do `FocusManager`) registrada, não testada.
- Faixa ACTION / KEY 1 / KEY 2 e grupos são proposta da G9.7; a ordem dos grupos segue a lista do carregador.
- A linha de ajuda já mostra as teclas do 3b (DEFAULT, CLEAR, CANCEL), que ainda não fazem nada (só leitura).
- Pequeno traço vertical à esquerda das teclas: faz parte da linha do jogo (I), não foi mexido.

## 7. Integridade

- Testes só em cópias do perfil (`run-copy-T3a*`), sem rede (`isNetworkAvailable` → false) e sem Google Play; capturas
  só da janela do jogo. `controls.ini` das cópias igual antes e depois em todas as tentativas.
- Protegidos 116/116 iguais antes e depois (`PROTECTED_BEFORE.txt` / `PROTECTED_AFTER.txt`, inclui `g96d2.exe`).
- Nenhuma compra, anúncio ou vídeo. Sem commit, push ou upload.

## 8. Ajuste visual do 3a (2026-12-10, sem lógica nova)

- **Build:** `build/g96d3a.exe` `c0033b96d316c17b409f50344a9f66ced896451352127d28dfb82f7ca2b9443d` (cópia `g96d3a-T3a6-c0033b96.exe`; anteriores `T3a4-fb138428` e `T3a5-8192f311` preservadas).
- **Arquivos tocados:** `src/g96d.cpp` (`#ifdef G96D3A`), `res/g96d3a/MakeSheet.py` e `src/g96d3a_tex.h` (as 4 texturas aprovadas em `res/g96d3a/approved/` não mudaram). Diff: `logs/g9/g96d3a/G9_6D_STEP3A_VIS.diff`.
- **O que mudou:**
  1. **Linhas compactas:** altura `16,0 u` + espaçamento `1,2 u` = `17,2 u` (`~38,7 px` a 1280×720), exibindo ~8–9 ações por tela; teclas `62×14,5 u`.
  2. **Alinhamento e grupos:** nomes das ações alinhados à esquerda no mesmo recuo de `ACTION` (`pad_x = 12 u`); títulos de grupo em `Sprite` transparente com linha fina (`kInkRule`) abaixo (na tentativa `T3a5`, usar `Fill` com alfa 0 desenhou barra preta; corrigido na `T3a6`).
  3. **Traços verticais à esquerda de KEY 1 e KEY 2:** causa confirmada nos pixels — na folha 512×128 anterior, `corner_br` (`x=368..448`) encostava em `key` (`x=448..496`), vazando na filtragem bilinear. Corrigido com margem transparente >= 8 px em volta de cada peça em `MakeSheet.py`.
  4. **Rodapé e ajuda:** botões `62×19 u` com ~29 px (`13 u`) de margem da borda inferior; linha de ajuda em escala `0,78×` com folga entre o pergaminho e o rodapé.
  5. **Título:** `PC CONTROLS` centralizado na largura da janela em escala `1,35×`.
  6. **Faixa esquerda reservada:** pergaminho começa em `PX = 94 u` (`~211 px` a 1280×720), reservando a faixa esquerda para as futuras abas verticais sem implementá-las.
- **T3a6 (sem foco, cópia do perfil e do `controls.ini`, sem rede/Google Play):** saída 0; capturas `logs/g9/g96d3a/shots/T3a6-02-top.png`, `T3a6-03-mid.png`, `T3a6-04-end.png`; rota B reconfirmada (`pcmap:move_forward:1`, `pcmap:move_forward:2`, `pcf:default_all`, `pcf:cancel`, `pcf:apply`, todos `flag 1`); `controls.ini` inalterado.
- **Integridade:** protegidos 116/116 e `kroma-studio` 28/28 iguais antes e depois (`logs/g9/g96d3a/before-vis/`). Sem commit, push ou upload. Aguardando aceite visual antes do 3b.
