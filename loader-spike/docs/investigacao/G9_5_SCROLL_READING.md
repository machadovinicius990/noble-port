# G9.5 — Rolagem: leitura (nada implementado)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Só leitura: desmontagem da cópia x86-64 (`51ab41be…`), fontes do
carregador e uma abertura de medição em janela numa cópia do perfil (`logs/g9/g95/run-copy-S1`, `build/g92c.exe`,
saída 0, sem rede e sem Google Play). Sem código, build, commit, push ou upload.
**M** = medido em janela/log; **C** = lido no código; **I** = inferência; **ND** = não determinado.

## 1. Como a entrada chega hoje às listas

| Entrada | O que o carregador faz | Resultado nas listas |
|---|---|---|
| Botão esquerdo + arrastar | vira um dedo na tela: pressionar, mover, soltar (`platform.cpp` `WM_LBUTTONDOWN/MOUSEMOVE/LBUTTONUP` → `finger_*`) (C) | **rola**, com inércia, como no celular (M) |
| Roda do mouse | `WM_MOUSEWHEEL` não tem tratamento; vai ao `DefWindowProc` e o jogo não recebe nada (C) | **não rola** (C; a roda não pôde ser enviada pelo canal de teste, então sem medida em janela) |
| Setas e WASD | viram as ações de movimento do herói (`on_input_code`); fora da batalha não há efeito (C) | **não rolam** (M: teclas chegaram, log `G6.5 key message`, lista parada) |
| PageUp/PageDown/Home/End | sem associação (C) | não rolam (C) |
| Botões direito e do meio | só agem com o herói sob controle (C) | nada nos menus (C) |
| Esc / Enter | Voltar / Enter do Android | não rolam (C) |

Arrastar começando **em cima de uma carta** também rola e não abre a carta (M, Quartel). Um arraste curto de 30 px
rolou ~110 px pela inércia, sem toque (M, cartas). Nenhuma lista medida mostra barra de rolagem (M).

## 2. Por tela

| Tela | Lista | Hoje (arrastar) | Roda / teclado | Fonte |
|---|---|---|---|---|
| Cartas de batalha (Battle Cards) | grade vertical com seções ENHANCE/ATTACK/BUILD | rola; clique na seção à direita pula para ela | não | M (`S1-cards*`) |
| Quartel (Barracks, UNITS/ARMIES) | grade vertical | rola, também começando sobre uma carta | não | M (`S1-barracks*`) |
| Opções → CONTROLS | lista vertical (CONTROLLER … LOOK: INVERSE Y) | rola, começando fora das caixas; sobre a linha SENSITIVITY o arraste mexe no controle deslizante (I) | não | M (`S1-controls*`) |
| Loja (WAR SHOP, AMMO, BATTLE PACKS, SILVER) | cartões fixos (3 a 5) que cabem na tela | nada a rolar | — | M (G9.2c) |
| Armory, Officer's Tent, preparação da batalha (TECH POINTS) | listas da mesma família (`CWUnitList`, `CWTechList`) | não medido agora | — | I (pelas classes) |
| Mapa estratégico / câmera | rolagem própria (`WorldMapEnvironment::scroll`), não é lista | não medido (a campanha abriu direto numa batalha pendente) | — | ND |

## 3. A roda no código do jogo

- `ScrollPane::onInput` (0xd78d90) trata o evento de entrada 0x1b com 7 subtipos. O subtipo **6** é a roda (C):
  1. lê a posição do cursor em `Mouse::obj` (+8/+0xc), sem conferir ponteiro nulo;
  2. testa se o cursor está sobre a lista (slot 0x690);
  3. rola pelo delta do evento (+0x10/+0x14, multiplicado por constantes).
- `Mouse::obj` não é nulo: um inicializador estático põe nele o mouse "base" do jogo (`Mouse::getBaseInterface`) (C).
  Mas a posição desse mouse base nunca é atualizada no Android:
  - `Mouse::moveTo` é vazio;
  - `Mouse::addMouseEvent`, que grava a posição, não tem chamador (C).
  Então a posição fica em 0,0 (I forte), e um evento 6 sozinho falharia no teste "cursor sobre a lista".
- `Mouse::addMouseEvent` gera os subtipos 0, 1, 2, 3 e 5, não o 6 (C). Quem gera o 6 continua ND (provavelmente a
  versão de computador).
- Também existem a barra de rolagem nativa (`setVScrollSlider`, `updateScrollBars`) e `ScrollingFocusManager`
  (navegação por foco, do controle). Nenhuma lista medida usa barra (M); o foco por teclado não foi lido a fundo (ND).

## 4. Opções para corrigir (só para a roda; o arraste já funciona)

| Opção | Como | Esforço | Risco |
|---|---|---|---|
| **A. Evento nativo de roda** | no modo PC, `WM_MOUSEWHEEL` → evento 0x1b/6 na fila do jogo (`OriginApplication::osAddPendingInputEvent`), com o delta; antes, gravar a posição do cursor em `Mouse::obj`+8/+0xc | médio | médio: precisa confirmar em janela os campos do evento (+0x10/+0x14), que o mouse base aceita a posição gravada e que o evento chega à lista sob o cursor (encaminhamento ND) |
| **B. Arraste simulado** | roda → pressionar, mover N px, soltar do "dedo" | baixo | médio: sobre um controle deslizante ou botão o arraste age neles; um soltar curto pode virar toque (caso GOOGLE PLAY da G7.6); fora das listas arrasta o mapa |
| **C. Rolar a lista diretamente** | guardar a última `ScrollPane` desenhada sob o cursor (gancho em `ScrollPane::onInput` ou no desenho) e chamar `ScrollPane::scroll` com o delta | médio a alto | baixo a médio: não passa pela fila de toques nem clica; precisa achar a lista certa quando há várias |
| D. Teclado (PageUp/PageDown, setas nos menus) | depois de A ou C, as mesmas teclas chamam a mesma rolagem, só fora da batalha | baixo (sobre A/C) | baixo; conflito a evitar: setas já são movimento na batalha |
| E. Barra de rolagem nativa | ligar `setVScrollSlider` nas listas longas | médio | baixo, mas é acabamento visual (fica para depois, não é correção) |
| F. Deixar como está | só o arraste com o botão esquerdo | nenhum | nenhum; a roda continua sem função |

**Recomendação (I):**
1. **A**, começando por uma sonda pequena numa build de teste (um evento de roda na lista de CONTROLS e nas cartas),
   para confirmar os campos antes de ligar de vez.
2. Se a sonda falhar, **C**.
3. **D** junto, só fora da batalha.
4. **B** não recomendada, pelo risco de clique acidental.
5. **E** fica para depois.

Fora deste passo: câmera do mapa estratégico e da batalha (outro caminho, `WorldMapEnvironment::scroll`).

## 5. Integridade

Perfil real (`data.fm` `f4d06867…`), `run/*.ini`, biblioteca, 9 APKs e executáveis iguais antes e depois
(`logs/g9/g95/PROTECTED_BEFORE.txt` / `_AFTER.txt`). `run/startup.ini` não foi criado. Na abertura de medição: 0
travamentos, nenhuma chamada de compra, vídeo ou anúncio. Capturas em `logs/g9/g95/shots/`. Sem commit/push.

## 6. Fase 1 — sonda da opção A (2026-12-07; build de teste, não é entrega)

Plano aprovado pelo usuário: sonda de A; se falhar, C; D junto. Câmera do mapa e da batalha fora; barra (E) depois.

### 6.1 Leitura antes de mexer na posição do mouse do jogo

Quem lê a posição em `Mouse::obj`+8/+0xc (C, todas as leituras do ponteiro na biblioteca):

| Leitor | Quando | Efeito |
|---|---|---|
| `ScrollPane::onInput` (0xd790a6) | subtipo 6 (roda) | testa se o cursor está sobre a lista |
| `List::onInput` (0xd8ed50) | ramo da roda, com a opção `+0xe30` da lista ligada | idem |
| `FocusManager::onInput` (0xe1e32b, 0xe1e603) | subtipo 5 (movimento do mouse), só com o foco do controle ativo (`+0x5b9`) | o carregador não gera subtipo 5; o controle está desligado |

Os demais usos de `Mouse::obj` são chamadas de métodos sem posição: cursor, `freeze`/`unfreeze`, janelas, loja e rede.
Nenhum realce, clique ou hover dos menus lê essa posição. Por isso a sonda grava a posição **só no momento de um giro
de roda**, logo antes do evento. `Mouse::obj` aponta para o mouse base do jogo, posto por um inicializador
estático (C); o ponteiro foi conferido em janela.

### 6.2 Evento de roda e como o jogo escolhe a lista (C)

- **Evento:** uma vaga de 0x48 bytes de `OriginApplication::osAddPendingInputEvent` (0xe9eb30). É o mesmo formato
  que `Mouse::addMouseEvent` (0xac5c60) preenche:

  | Campo | Valor |
  |---|---|
  | `+0` u16 tipo | 0x1b |
  | `+2` u16 id do ponteiro | 0 |
  | `+4` u16 subtipo | **6** |
  | `+6` u16 | 1 |
  | `+8/+0xc` | posição |
  | `+0x10/+0x14` | delta |
  | `+0x38/+0x40` | `Timing::getTime` |

- **Delta:** `ScrollPane` soma à rolagem `dx × 2,5` e `dy × (−2,5)`, e guarda a variação como velocidade. Por isso a
  inércia do arraste vem de graça (C+M).
- **Posição:** usa a mesma conversão do toque do Android (`addInputEvent` 0xcd51a0):
  `pixel × androidDriver+0x3a0 − viewport`, dividido pelo viewport e multiplicado por `unrotatedScreenWidth/Height`.
  Valores medidos: escala 1,0, viewport 0,0 1280×720, tela UI 568,9×320, rotação 0.
- **Escolha da lista:** cada `ScrollPane`/`List` que recebe o evento testa a posição do `Mouse::obj` contra a própria
  área (slot 0x690). Só a que contém o cursor rola. Não há lista "ativa": é a que está sob o cursor.
- O evento é entregue na thread do jogo, a cada quadro, nunca pela thread da janela.

### 6.3 Medições (build `build/g95probe-tested-752fec59.exe`, cópias `run-copy-P1..P3`, sem rede e sem Google Play)

Comando de teste novo, só no canal de teste: `oswheel x y delta`, que envia a roda do Windows (`SendInput`).

| Caso | Resultado | Captura |
|---|---|---|
| CONTROLS, roda para baixo | a lista rola para baixo (sentido natural) | `P1-w1down` |
| CONTROLS, roda para cima | volta ao topo | `P1-w2up` |
| Roda sobre a linha SENSITIVITY | a lista rola; o valor do controle deslizante não muda (barra no mesmo lugar depois de voltar) | `P1-w4slider`, `P1-w5back` |
| Cartas, passo 24 (inicial) | 1 volta pula quase uma seção inteira: exagerado | `P1-c1`, `P1-c2` |
| Cartas, passo 4 | 1 volta ≈ 317 px (cerca de 1¼ fileira), constante | `P2-c1`, `P2-c2` |
| Cartas, passo 2 | 1 volta ≈ 158 px (meia fileira); 2 voltas para cima voltam ao topo; com inércia | `P3-c1`, `P3-c3up` |
| Hub (fora de listas) | nada muda | `P3-hubwheel` |

Três aberturas, saída 0, nenhum travamento, nenhuma chamada de compra, vídeo ou anúncio. Toque: nenhum (a roda não
pressiona nada).

**Conclusão: a sonda funcionou.** Caminho proposto para a fase 2: **opção A**, sem precisar de C.
- Passo padrão sugerido: 2 (≈ 158 px por volta, com inércia).
- Touchpad: o acumulado é limitado a 3 voltas por quadro.

**Não testado na fase 1** (fica para a fase 2):
- batalha (a sonda ignora a roda quando o ambiente de batalha está ativo, mas isso não foi visto em janela);
- Quartel, Armory, Officer's Tent e TECH POINTS;
- teclas de D;
- touchpad real e roda física.

**Ponto para decisão:** sobre o SENSITIVITY a roda rola a lista (o valor não muda). A regra "a roda não faz nada sobre
controles deslizantes" exigiria detectar o controle sob o cursor: mais trabalho, risco baixo. Você aceita que ela role
a lista ali, ou quer o bloqueio?

### 6.4 Arquivos e integridade

- Arquivos tocados:
  - `src/g95.cpp` (novo);
  - acréscimos sob `#ifdef G95` em `src/platform.cpp` e `src/loader.cpp`;
  - alvo `OUT=g95probe` em `build.sh`.
- Diff `logs/g9/g95/G9_5_PROBE.diff`: 0 linhas removidas. Sem `G95`, `platform.cpp` e `loader.cpp` pré-processados
  são idênticos aos de antes.
- Executável testado: `g95probe-tested-752fec59.exe`. A `build/g95probe.exe` (`9c78e162…`) foi recompilada depois só
  para corrigir a posição de um comentário; não foi testada em janela.
- Perfil real, `run/*.ini`, biblioteca, 9 APKs e executáveis anteriores iguais antes e depois
  (`logs/g9/g95/PROTECTED_AFTER_P.txt`). Sem commit/push.
