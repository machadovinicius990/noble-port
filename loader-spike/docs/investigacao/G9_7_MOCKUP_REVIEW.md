# G9.7 etapa 3, parte A — avaliação do protótipo Kroma Studio contra o motor do jogo

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Status: **entregue para aceite, sem aceite. Nada implementado.**

**M** = medido (janela/log/imagem); **C** = lido no código; **I** = inferência; **ND** = não determinado.
**Custo:** barato, médio, caro, impossível.

Somente leitura: sem build, sem abrir o jogo, sem editar a pasta de referência (hashes antes/depois em
`logs/g9/g97/mockup-review/REFERENCE_*.txt`).

## 0. O que há na pasta de referência

Pasta: `original game screenshots/ui references/kroma-studio/`, 28 arquivos e mais `kroma-studio.zip`, que contém os
mesmos 41 itens.

| Item | Conteúdo |
|---|---|
| Código do protótipo | React + TypeScript (Vite): `src/App.tsx`, `src/components/{GeneralTab, PcControlsTab, GamepadTab, ScrollableParchmentArea, SteampunkChrome, ConfirmModal}.tsx`, `src/theme/brassParchmentTheme.ts` (modo claro e escuro), `src/data/gameSettingsData.ts` |
| Plano | `.aistudio/artifacts/brain/…/implementation_plan.md`: palco 1280×720, abas GENERAL / PC CONTROLS / GAMEPAD, 9 linhas na ordem aprovada, 21 ações em 6 grupos, regras de captura e conflito |
| Imagem de conceito | `public/assets/aistudio/generated-image_8e53c446.png` (1376×768, tela PC CONTROLS) e cópia JPEG em `.aistudio/…/.tempmediaStorage/media_…jpg` (mesma imagem) |
| Sobras do modelo | `src/assets/images/showcase_*.jpg` (arquitetura, botânica, áudio industrial), sem relação com o menu |
| Projeto | `README.md` (modelo do AI Studio, pede `GEMINI_API_KEY`), `.env.example`, `package.json`, `bun.lock` |

**Faltam (ND):**
- capturas do protótipo rodando: das abas GENERAL e GAMEPAD e do modo escuro, só há o código. Não executei (sem rede,
  sem build);
- textura de qualquer peça: o protótipo desenha tudo com gradientes CSS e SVG (C, `brassParchmentTheme.ts`,
  `App.tsx:488`, `:663`). Todas as peças precisariam ser pintadas como textura para o jogo.

**Fontes do protótipo:** Cinzel, Source Serif 4 e JetBrains Mono (C, tema). Nenhuma está no pacote do jogo (C,
`container-entries.csv`).

## 1. Base do motor usada na avaliação (etapa 1 + leitura de hoje)

| Capacidade | Símbolo / endereço | Fonte |
|---|---|---|
| Textura nova vinda do carregador | `TextureManager::cache` 0xbae980 + `addTextureId` 0xbaf670 | M (G9.4e) |
| Sprite por nome | `Sprite::Sprite(string, l, a)` (PLT 0x151a8f0), `Sprite::setTexture` 0xd19550 | C |
| Escala 9/8 partes (moldura que estica) | `Sprite::enable9SliceScaling` 0xd1a270, `enable8SliceScaling` 0xd19ac0 (já usado em `addButtonOption`, slot 0x890) | C |
| Repetição de textura | `Sprite::tileTexture(int, int)` 0xd19a90 | C |
| Rotação 2D | `Object3D::setRotation(float)` 0xb087f0 | C |
| Retângulo de cor | `Fill::Fill(l, a, cor, alfa, …)` 0xd1d910 | C |
| Tingir | `DisplayObject::setColor(int, float)` 0xd36860, `setColorRecursive` | C |
| Caixa com textura | `Box::Box(…, string, …)` 0xd45390 | C |
| Slider | `Slider::Slider(double, double, double)` 0xd07b70; slider da `GameOptionsList::addOption` float (0x10e3ba0) | C/M |
| Lista com posição, recorte, rolagem | `List::setItemIndex` / `useClippingMask` / `enableStepMode`; `ScrollPane::setVScrollSlider` | C; ordem M (G9.6d) |
| Janela, foco, Esc | `Window`, `FocusManager`, G9.4d | M |
| Fontes do pacote | `noblemen_primary`, `big_noodle_titling`, `engebrechtre bd`, `Voltaire-Regular`, `steelfish rg` e outras | C |
| Unidade da UI | 569×320 unidades em 1280×720 (2,25 px); o jogo registra folhas 2× nessa resolução | M (T2, G9.4c) |

## 2. Avaliação dos elementos

### 2.1 Moldura e estrutura
| Elemento | Custo | Como no motor | Marca |
|---|---|---|---|
| Moldura de couro costurado | médio | 1 textura 9-slice (`enable9SliceScaling`) esticada na tela | C/I |
| Chapa de latão / cantoneiras com rebites | barato com textura | 1 textura de cantoneira, 4 sprites (girada com `setRotation` ou espelhada) | C/I |
| Título em banner ornamentado | médio | textura fixa do banner + `TextField` por cima | C/I |
| Abas laterais em placas de latão | médio | 1 textura de placa (9-slice) + `TextField`; 2 estados (ativa/inativa) por tingimento ou 2 texturas | C/I |
| Rodapé de ferro (APPLY/CANCEL/DEFAULT ALL) | médio | barra 9-slice + 3 botões `LabelButton` com textura de ferro; fixo fora da lista | C/I |

### 2.2 Pergaminho e conteúdo
| Elemento | Custo | Como no motor | Marca |
|---|---|---|---|
| Fundo de pergaminho | médio | textura grande esticada ou `tileTexture` (bordas rasgadas exigem 9-slice) | C/I |
| Linhas finas de tinta (grade) | barato | `Fill` 1–2 px na cor de tinta | C |
| Cabeçalhos de grupo com ornamento | barato a médio | `TextField` + 2 sprites de ornamento (1 textura) | C/I |
| Barra de rolagem em latão | médio | `ScrollPane::setVScrollSlider` + texturas de trilho e cursor; aparência e arrasto do cursor ND | C/ND |
| Selo de cera vermelho | barato com textura | 1 sprite pequeno | C/I |
| Carimbos decorativos do conceito (postal, manchas) | barato com textura | sprites estáticos; puramente decorativos | I |

### 2.3 Controles
| Elemento | Custo | Como no motor | Marca |
|---|---|---|---|
| Alavanca ON/OFF | médio | 2 texturas (ou 1 com 2 estados); a ligação à configuração existe em `addOption(…, int*)`. Animar a alavanca: rotação por quadro, médio-caro (sem tween confirmado) | C/I |
| Medidor de sensibilidade (latão) | médio | o slider da `addOption` float existe (M, SENSITIVITY na T2); trocar a aparência exige texturas do trilho e do cursor e saber as peças internas do slider (ND) | M/ND |
| Botões EDIT | barato | `addButtonOption` (M) + textura de latão no botão | M/C |
| Teclas desenhadas (KEY 1 / KEY 2) | médio | 1 textura de tecla 9-slice + `TextField` com o nome da tecla (`controls.ini`). Um ícone desenhado por tecla seria caro (~60 imagens) | C/I |
| Plaquinhas de rótulo | barato com textura | sprite 9-slice + texto | C/I |

### 2.4 Gamepad
| Elemento | Custo | Marca |
|---|---|---|
| Diagrama em desenho técnico | médio para a imagem (1 textura nova; `gamepad.pvr` do pacote é ND); caro como tela funcional, porque a entrada do controle no carregador não existe (G9.6c) | C/I/ND |
| Linhas de ligação botão → ação | barato se desenhadas na própria textura; médio se separadas (`Fill` + `setRotation`) | C/I |
| Realce bidirecional (lista ↔ diagrama) | médio (anel por cima nas posições conhecidas) | I |
| Botões do conceito (A, B, X, Y, LB…) | ligações só de exemplo; `IGamePad::getButtonName` dá os nomes do jogo | C |

### 2.5 Uso
| Elemento | Custo | Marca |
|---|---|---|
| Duas colunas de tecla | médio (linha própria: `Layout` + 2 `LabelButton`) | C/I |
| Recorte da lista | barato (`useClippingMask`) | C, efeito I |
| Rolagem (roda e arrasto) | barato: já funciona (M, G9.5 e T2) | M |
| Cabeçalho e rodapé fixos | médio (filhos da janela fora da lista) | I |
| Aviso de conflito na linha e no topo | médio (linha tingida + selo + `TextField`; faixa no topo fixa) | C/I |

### 2.6 Modo escuro
- **Custo:** médio a caro. Cada textura nova precisa de uma segunda versão (ou tingimento por `setColor`, que só
  escurece e não troca de material).
- **Troca em tempo real:** registrar de novo as peças (`addTextureId` para outra folha) e redesenhar a janela (I).
- **Fica para depois.**

## 3. Texturas novas necessárias

**Regras (M/C):**
- formato PNG RGBA embutido no executável, entregue por `TextureManager::cache` (formato 9 = RGBA8, G9.4e);
- recortes registrados com `addTextureId` numa **folha própria**. O carregador consegue fornecer todas (M, G9.4e). O
  jogo não exige que as peças estejam no atlas do pacote;
- a 1280×720 o jogo usa folhas 2× (2 px por unidade, M). A versão 4× só serve para janelas bem maiores (ND se o jogo
  pede 4× acima de algum tamanho);
- **sugestão:** uma folha 2× de 2048×2048 com todas as peças (≈16 MB de GPU), e a 4× só se necessário.

Tamanhos para a folha 2× (unidades × 2) e 4× (unidades × 4). Medidas em unidades da UI.

| Peça | Unidades | 2× (px) | 4× (px) | Escala | Fornecida pelo carregador? |
|---|---|---|---|---|---|
| Moldura de couro (9-slice) | 64×64 (cantos 24) | 128×128 | 256×256 | 9-slice | sim (M via G9.4e) |
| Cantoneira de latão | 40×40 | 80×80 | 160×160 | fixa, girada | sim |
| Banner do título | 220×40 | 440×80 | 880×160 | fixa | sim |
| Placa de latão (abas e rótulos, 9-slice) | 48×24 | 96×48 | 192×96 | 9-slice | sim |
| Barra e botão de ferro (9-slice) | 48×20 | 96×40 | 192×80 | 9-slice | sim |
| Pergaminho (área da lista) | 460×250, ou 128×128 repetido | 920×500 / 256×256 | 1840×1000 / 512×512 | esticado ou `tileTexture` | sim |
| Borda rasgada do pergaminho (9-slice) | 64×64 | 128×128 | 256×256 | 9-slice | sim |
| Alavanca ON e OFF | 36×24 cada | 72×48 cada | 144×96 cada | fixa | sim |
| Trilho e cursor do medidor | 80×12 + 12×20 | 160×24 + 24×40 | 320×48 + 48×80 | 9-slice / fixa | sim |
| Tecla (9-slice) | 24×24 | 48×48 | 96×96 | 9-slice | sim |
| Selo de cera | 22×22 | 44×44 | 88×88 | fixa | sim |
| Ornamento de cabeçalho | 16×10 | 32×20 | 64×40 | fixa | sim |
| Barra de rolagem (trilho + cursor) | 10×60 + 12×20 | 20×120 + 24×40 | 40×240 + 48×80 | 9-slice | sim |
| Diagrama do controle | 240×160 | 480×320 | 960×640 | fixa | sim (desenho novo, ou `gamepad.pvr` se servir, ND) |

**Riscos das texturas:**
- recarga após perda da GPU: ND (G9.4e tem verificação e fallback);
- arte nova é adaptação, não peça do original (política de fidelidade): registrar;
- o executável cresce alguns MB.

**Fontes:** Cinzel e Source Serif não estão no pacote.
- Fornecer uma fonte nova exigiria servir um arquivo extra pelo leitor virtual do pacote (`vobb`), para a `FontLibrary`
  ler pelo nome: ND, caro, e com questão de licença.
- Recomendação: usar fontes do pacote. Serifadas e de título: `engebrechtre bd`, `Voltaire-Regular`,
  `big_noodle_titling`, `noblemen_primary`.

## 4. Pergunta aberta: três níveis

| Nível | O que entra | Custo | Resolve |
|---|---|---|---|
| (1) Só reorganizar com peças do jogo | título, fechar, recorte, grupos, 2 colunas, rodapé, conflito; aparência das Opções | barato a médio | uso; não resolve o visual (fundo simplista, etapa 1) |
| (2) Peças do jogo + 3 a 5 texturas | (1) + pergaminho, moldura de couro, cantoneira, alavanca, tecla; abas e rodapé com tingimento das peças do jogo ou da placa | médio | uso + o essencial do clima "latão e pergaminho" (I) |
| (3) Design completo | (2) + banner, placas de latão, rodapé de ferro, selos, ornamentos, barra de latão, diagrama, modo escuro | caro | tudo do protótipo |

**Recomendação: nível (2)**, deixando o caminho aberto para o (3).

**Ordem proposta:**
1. Base da janela, junto com a G9.6d passo 3:
   - folha própria com moldura, cantoneira e pergaminho;
   - título;
   - recorte;
   - rodapé APPLY/CANCEL/DEFAULT ALL;
   - CONTINUE (fechar).
2. Tela PC CONTROLS: grupos, 2 colunas, peça de tecla, captura, conflito na linha e no topo.
3. GENERAL: as 9 linhas com alavancas e medidor.
   - **Decisão pendente:** o protótipo põe essas linhas numa janela nossa, e não na aba CONTROLS das Opções do jogo.
   - Ligar alavancas nossas às mesmas configurações (`addOption(…, int*)` com os mesmos globais) é médio (C/I).
   - Se as escritas são salvas no perfil pelo mesmo caminho: ND.
   - A alternativa é manter a aba CONTROLS do jogo como está e a janela nossa só para PC e gamepad.
4. Barra de rolagem de latão e ornamentos.

**Para depois:**
- GAMEPAD com diagrama: depende da entrada do controle, caro;
- modo escuro;
- ícone desenhado por tecla;
- banner e placas ornamentadas finais;
- fontes novas.

## 5. Diferenças do protótipo com as regras já decididas (para confirmar)

- **Conflito:** no protótipo a nova ação ganha a tecla e a anterior fica vazia, em vermelho com o selo. Isso é
  coerente com "aviso na linha que perde a tecla" (plano G9.6d §5). A regra da G9.6 ao carregar o arquivo (a primeira
  ação fica) continua valendo para o `controls.ini`.
- **Backspace limpa a tecla:** regra nova do protótipo, não decidida. Movimento, pause e pc_mode nunca podem ficar
  vazios (G9.6).
- **Esc:** na captura cancela, fora dela fecha. Pause = ESC fixo, Alt+Enter e Alt+F4 ignorados: iguais às decisões.
- **CONTROLLER como alavanca:** no jogo é uma opção de vários valores (DISABLED/ENABLED); com 2 valores a alavanca
  serve.

## 6. Integridade

- Protegidos (115) antes e depois: `logs/g9/g97/mockup-review/PROTECTED_BEFORE.txt` / `PROTECTED_AFTER.txt`.
- Pasta de referência: hashes antes e depois em `REFERENCE_BEFORE.txt` / `REFERENCE_AFTER.txt`, sem edição.
- Sem build, jogo, rede, commit, push ou upload.
