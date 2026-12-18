# G9.6d passo 3 — plano no layout novo (G9.7 nível 2): base da janela, captura, conflito, APPLY/CANCEL, padrão

Data: 2026-12-08. Responsável: Claude (Opus 5.5). Status: **plano, nada implementado, sem build. Aguarda aceite.**

**M** = medido; **C** = lido no código ou nos símbolos da cópia x86-64 (`51ab41be…`); **I** = inferência;
**ND** = não determinado.

Base: `G9_6D_PLAN.md` (§§3–7), passo 2 entregue (`G9_6D_STEP2.md`, `build/g96d2.exe`), avaliação aceita
`G9_7_MOCKUP_REVIEW.md` (nível 2) e as decisões de 2026-12-08 em `G9_DECISIONS.md`.

## 0. Resumo

- O passo 3 vira **três subpassos**, cada um com build própria, janela de teste e aceite:

  | Subpasso | Conteúdo | Grava `controls.ini`? | Build |
  |---|---|---|---|
  | 3a | base da janela no layout novo (moldura, cantoneiras, pergaminho, título, recorte, rodapé fixo), duas colunas de tecla, só leitura | não | `g96d3a.exe` |
  | 3b | captura, Backspace, conflito, padrão por ação e DEFAULT ALL numa **tabela pendente** | não | `g96d3b.exe` |
  | 3c | APPLY (validação, `.bak` numerado, gravação, recarga da G9.6), CANCEL, aviso de alterações não salvas | sim (só na cópia nos testes) | `g96d3c.exe` |

- O 3c ocupa o lugar do antigo passo 4 do `G9_6D_PLAN.md`. A separação deixa a parte visual ser aceita antes de mexer
  no arquivo do usuário.
- A janela é **só PC CONTROLS** neste passo. A aba GAMEPAD não aparece (fica para quando o gamepad entrar). As 9
  linhas GENERAL continuam na aba CONTROLS do jogo (decisão 1).

## 1. Layout da janela (3a)

Unidades da UI (569×320 a 1280×720; 1 unidade = 2,25 px, M). Medidas propostas (I), ajustáveis na captura do 3a:

```
┌ moldura de couro (9-slice) ─────────────────────────────────────────────┐
│◤ cantoneira                    PC CONTROLS                cantoneira ◥ │  título: 26 u
│ ┌ pergaminho (recortado) ────────────────────────────────────────────┐ │
│ │ [aviso de conflito no topo, só quando houver]                       │ │  faixa: 14 u
│ │ ACTION                         KEY 1            KEY 2               │ │  cabeçalho fixo
│ │ ── MOVEMENT ─────────────────────────────────────────────           │ │
│ │ MOVE FORWARD                   [ W ]            [ UP ]              │ │  linha: 18 u
│ │ ...                                                                 │ │
│ │ ── COMBAT ── / ── AMMO ── / ── MELEE ── / ── INTERFACE ── / LOADER  │ │
│ └─────────────────────────────────────────────────────────────────────┘ │
│◣  RIGHT-CLICK: DEFAULT   BACKSPACE: CLEAR   ESC: CANCEL               ◢ │  ajuda: 10 u
│     [ DEFAULT ALL ]                    [ CANCEL ]      [ APPLY ]          │  rodapé: 24 u
└──────────────────────────────────────────────────────────────────────────┘
```

- **Grupos** (G9.7 etapa 2, 21 ações): MOVEMENT, COMBAT, AMMO, MELEE, INTERFACE, LOADER, por `addHeader` ou
  `addSubHeader` (C, `GameOptionsList::addHeader` 0x10e21a0, `addSubHeader` 0x10e2140).
- **Duas colunas:** KEY 2 só existe para as 4 ações de movimento (decisão da G9.6d). Nas outras, a coluna KEY 2 fica
  vazia, sem botão. As 2 linhas extras de movimento do passo 2 desaparecem.
- **Pause:** linha mostra `ESC (FIXED)`, sem botão clicável.
- **Ação vazia:** a célula mostra o texto da decisão 2. **Para confirmar:** o jogo está só em inglês (G9.3), então
  proponho "NO KEY" na tela e "sem tecla" só na documentação.
- **Rodapé e cabeçalho fixos:** filhos da `Window`, fora da lista (I). Só a lista rola (roda e arrasto, G9.5).
- **Recorte:** `List::useClippingMask(true)` (C, 0xd8e8a0) na lista; efeito na tela a medir no 3a (I).
- **Barra de rolagem:** a do jogo, como está; a de latão fica para a etapa (3) da G9.7.

### 1.1 Como montar a linha de duas colunas

- O `addButtonOption` do passo 2 dá **um** botão por linha (M). Duas colunas pedem linha própria (custo médio, G9.7).
- Proposta: linha = `Layout` (C, `Layout::Layout(int, float, float)` 0xd7efb0) com `TextField` do nome (C, 0xd20640)
  e até 2 `LabelButton` (C, construtor 0xe26370) com a textura de tecla, acrescentada à lista pelo `List::addItem`
  do jogo (nome exato a conferir na leitura do 3a, ND).
- **Alternativa de menor risco**, se a linha própria não se comportar na lista (foco, toque, rolagem): manter
  `addButtonOption` e pôr o segundo botão como filho do item que o jogo criou. Decido na leitura antes do 3a e
  registro o motivo.
- O clique em cada célula é identificado como no passo 1: pelo nome gravado no próprio botão (+0x50), aqui no formato
  `pcmap:<ação>:<coluna>`, sem guardar ponteiro de botão.

### 1.2 Texturas do 3a

- Com a decisão 1, a **alavanca e o medidor não são usados agora** (as configurações GENERAL ficam no jogo). Ficam
  para o gamepad ou para depois.
- Texturas novas deste passo (4), numa folha 2× própria entregue por `TextureManager::cache` + `addTextureId`, como na
  G9.4e (M):

  | Peça | 2× (px) | Uso |
  |---|---|---|
  | moldura de couro (9-slice) | 128×128 | fundo da janela |
  | cantoneira de latão | 80×80 | 4 cantos (girada) |
  | pergaminho | 256×256 repetido (`tileTexture`) ou 920×500 | área da lista |
  | tecla (9-slice) | 48×48 | células KEY 1 / KEY 2 e botões do rodapé (tingidos) |

- **Arte:** desenhada por script local (sem serviço externo), como o presente da G9.4e. Antes de embutir, entrego a
  folha e uma montagem aproximada da janela para aceite visual. Arte nova = adaptação, registrada.
- **Falha da textura:** se a folha não carregar, a janela usa as peças do jogo (fundo `setElementSkin` do passo 2) e
  segue funcionando. Perda de contexto da GPU: mesma verificação da G9.4e.
- **Fontes:** só do pacote (`big_noodle_titling` no título, `noblemen_primary` nas linhas; I).

## 2. Captura (3b)

- **Entrar:** clicar numa célula KEY 1 ou KEY 2. A célula mostra "PRESS A KEY" (tingida). Só uma captura por vez.
- **Interceptação** (como no `G9_6D_PLAN.md` §4): na janela do carregador, a próxima `WM_KEYDOWN` ou
  `WM_L/R/MBUTTONDOWN` é consumida antes de tudo; o soltar também. O jogo não recebe nada.
- **Recusadas na captura**, com o motivo na própria célula e a captura continua: Enter, Alt, setas, PageUp/PageDown,
  Ctrl+Shift+F9…F12, a roda. Alt+Enter e Alt+F4 nunca passam pela captura.
- **Esc na captura:** cancela só a captura.
- **Backspace na captura (decisão 2):** limpa a célula ("NO KEY").
  - Movimento: só se a ação continuar com a outra tecla. KEY 1 e KEY 2 não podem ficar ambas vazias (proposta, ver §6).
  - pc_mode: recusado ("CAN'T BE EMPTY").
  - Pause não tem célula clicável.
- **Botão direito numa célula (fora da captura):** volta aquela ação ao padrão (decisão da G9.6d).
- **Cancelamento automático:** perder o foco, fechar a janela ou entrar em batalha cancela a captura e solta tudo
  (`release_held_inputs`). As ações do carregador ficam desligadas com a janela aberta.

## 3. Conflito (3b)

- **Regra no painel:** a ação que recebe a tecla fica com ela; a outra perde a tecla e fica "NO KEY", com a linha
  tingida de vermelho (sem selo de cera, que não está no nível 2) e o texto "TAKEN BY <ação>" (como no protótipo e no
  plano da G9.6d §5).
- **Faixa no topo:** "1 ACTION WITHOUT KEY" enquanto existir alguma ação vazia por conflito.
- **Protegidas:** se a tecla pertence a uma ação protegida e ela ficaria sem tecla, a captura é recusada com
  "USED BY <ação> (REQUIRED)". Pause (ESC) nunca entra em conflito porque ESC não é capturável.
- **Arquivo:** a regra da G9.6 ao carregar o `controls.ini` (a primeira ação fica com a tecla) continua valendo para
  edições feitas à mão.
- **DEFAULT ALL:** carrega os padrões na tabela pendente; nada é gravado.

## 4. APPLY, CANCEL e aviso (3c)

- **Tabela pendente:** todas as edições do 3b ficam numa cópia em memória. Nada muda no jogo até o APPLY.
- **APPLY:**
  1. valida com as regras da G9.6 (nomes, recusadas, protegidas não vazias);
  2. faz o `.bak` numerado do `controls.ini` atual;
  3. grava o arquivo inteiro (os comentários se perdem; aviso já decidido, exibido acima do rodapé antes do primeiro
     APPLY);
  4. aplica pelo caminho da recarga da G9.6 (só fora da batalha e com tudo solto; o painel só abre fora da batalha);
  5. fecha a janela.
  - Falha de gravação: o arquivo e a configuração em uso ficam como estavam, e a janela mostra o erro e continua aberta.
- **CANCEL:** descarta a tabela pendente e fecha.
- **Esc fora da captura:**
  - sem alterações: fecha (Voltar do jogo, G9.4d);
  - com alterações: a faixa do topo mostra "UNSAVED CHANGES — ESC AGAIN TO DISCARD"; o segundo Esc fecha sem gravar.
    Escolhido em vez de uma janela de confirmação do jogo, cujo caminho com dois botões é ND.
- **Restaurar padrão fora do painel:** Ctrl+Shift+F12 da G9.6 continua igual (cópia `.bak`), mesmo com o painel
  quebrado.

## 5. Testes previstos (com aviso antes de cada janela)

Cópia do perfil e do `controls.ini` (`--controls-ini`), sem rede e sem Google Play, entrada por `PostMessage`, sem
pedir foco, capturas só da janela do jogo. Hashes dos protegidos antes e depois.

| Janela | Subpasso | O que mostra |
|---|---|---|
| T3a | 3a | janela no layout novo nas 3 resoluções; rolagem com roda e arrasto; rodapé e cabeçalho fixos; abrir/fechar várias vezes; fallback sem a folha |
| T3b | 3b | captura de tecla e de botão do mouse; recusas; Esc e Backspace na captura; conflito com aviso na linha e no topo; protegida recusada; padrão por ação e DEFAULT ALL; arquivo **sem mudança** |
| T3c | 3c | APPLY com `.bak` numerado e conteúdo conferido; tecla nova funcionando numa batalha; CANCEL e Esc duplo sem gravar; falha de gravação simulada (arquivo só leitura na cópia) |
| T4 | depois do 3c, só com você fora | Alt+Tab, Alt+Enter e Ctrl+Shift com o painel aberto |

Sempre: o `controls.ini` é a fonte das teclas; nenhum caminho deixa o jogo sem controle (protegidas, fallback, F12);
sem edição em batalha.

## 6. Decisões pedidas

1. "NO KEY" na tela (inglês, G9.3) em vez de "sem tecla"?
2. Movimento: pode ficar com só uma das duas teclas (proposto), ou KEY 2 do movimento também é obrigatória?
3. Esc com alterações pendentes: "Esc de novo para descartar" (proposto) ou descartar direto?
4. Três subpassos 3a/3b/3c com aceite em cada um (proposto)?
5. Autorizar as janelas T3a, T3b e T3c sem foco, com aviso antes de cada uma.

## 7. Integridade desta etapa

Só documentação: `G9_6D_STEP3_PLAN.md`, acréscimo em `G9_DECISIONS.md` e uma linha no `AGENTS.md`. Símbolos lidos com
`llvm-nm` na cópia x86-64 (só leitura). Sem build, jogo, rede, commit, push ou upload.
