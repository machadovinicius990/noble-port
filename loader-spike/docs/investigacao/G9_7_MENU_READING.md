# G9.7 etapa 1 — o que o motor permite no visual dos menus (só leitura)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Status: **aceito pelo usuário com 3 ajustes (aplicados abaixo).**

**M** = medido em janela/log; **C** = lido no código; **I** = inferência; **ND** = não determinado.

## Contexto
O painel só de leitura da G9.6d passo 2 (`g96d2.exe`) foi achado feio e ruim de usar. A G9.7 tem três etapas:
1. viabilidade (esta);
2. referências de menus de PC;
3. mockups, que ficam em standby.

A G9.6d fica parada no passo 2; o passo 3 (captura) espera a decisão de design.

**Fontes desta leitura:**
- cópia x86-64 `51ab41be…`, lida com `llvm-nm`, `llvm-objdump` e `llvm-readelf`;
- inventários já existentes:
  - `host/tests/vs1-lot2-ui-2026-10-21/native-research/piece-map.csv` (637 peças de atlas);
  - `host/tests/phase9/inventory/container-entries.csv` (entradas do pacote).

Sem build, sem abrir o jogo, sem nova extração.

## 1. Peças visuais reaproveitáveis

- **Kit de interface do motor (C, símbolos):**

  | Grupo | Classes |
  |---|---|
  | Janelas | `Window` (`open`/`close`/animação padrão, `onCloseButtonTap`), `ConfirmWindow` (`setLabels`, confirmar/cancelar), `AlertWindow` |
  | Abas | `TabSet` (`addScreen`, `selectScreenAt`) |
  | Botões | `LabelButton`, `LabelToggle`, `ToggleButton`, `SpriteButton`, `CWUIButton`, `PanelButton` |
  | Controles e texto | `Slider`, `TextField` |
  | Caixas e preenchimentos | `LabelBox` (`setPadding`), `Box` (caixa com textura, 2 chamadores), `Fill`, `Sprite` |
  | Disposição e rolagem | `Layout`, `TreeLayout`, `ScrollPane`, `MenuScrollPane`, `List`, `ListItemHeader` |
  | Foco | `FocusManager`, `ScrollingFocusManager` |
  | Gamepad | `GamePadMap` (`updateLabels`, `hideL1R1`, `hideInputAction`), `IGamePad` |

- **Peças de atlas (C, `piece-map.csv`):** `button1`, `button2`, `button_2tone`, `confirm_button`, `icon_check`,
  `icon_up_arrow`/`icon_down_arrow`, `main_tab_button`, `card_bg1` e outras, em 2× e 4×.
- **Texturas soltas no pacote (C, `container-entries.csv`):** ainda não decodificadas, conteúdo ND. Decodificar fica
  para depois (o usuário avisa).

  | Textura | SHA-256 do índice |
  |---|---|
  | `gamepad.pvr.astc.ktx` | `44CEBDF6…` |
  | `gamepad@2x.pvr.astc.ktx` | `F0FB49E0…` |
  | `keyboard.pvr.astc.ktx` | `063A1BC0…` |
  | `keyboard@2x.pvr.astc.ktx` | `FE79A4DA…` |
  | `gradiant@4x.pvr.astc.ktx` | `59551911…` |
  | `icon_options@4x.pvr.astc.ktx` | `7368BE02…` |

- **Como o jogo monta as próprias Opções (C, `OptionsWindow::initAssets` 0x1256970):**
  - janela em tela cheia com fundo transparente (`setElementSkin(1000, 0, 0, tela)`);
  - dois `Sprite("gradiant.pvr")` de fundo;
  - `Fill` branco 100×5 (linha sob a aba ativa);
  - abas num `Layout` de botões;
  - `OptionsList(largura − 20, uiBounds.h − 40)` em (10, 30);
  - botão de fechar = elemento 1002 da `Window` (`+0x698`, `setElementSkin(1002, 0x990000, 0, 80, 30)`), com um
    `Layout(TextField "CONTINUE", Sprite "icon_next_target")` e `GameGUI::setDefaultPressAnimationOn`.
- **Conclusão:** um painel com cabeçalho, botão de fechar e fundo próprio pode ser montado só com objetos do jogo, sem
  desenho GL do carregador (C para as peças, I para a composição). O passo 2 já criou `Window`, `GameOptionsList` e
  linhas desse jeito (M).
- **Sons de clique:** existem (`Map UI*.wav`, `SoundManager`), mas o áudio do carregador é silencioso (G10, M).

## 2. Layout

- **Lista (C):** `List::addItemAt`, `setItemIndex`, `useClippingMask`, `useMask`, `enableFadeMask`,
  `enableStepMode`, `scrollToItem`.
- **Barra de rolagem (C):** `ScrollPane::setVScrollSlider`, `setVPageButtons`, `scrollBarWidth`,
  `updateScrollBars`. Aparência da barra: ND.
- **Abas:** `TabSet` (C, sem chamador direto achado) ou o mesmo esquema das Opções: `Layout` de botões + `Fill` (C).
- **Colunas (ação | tecla 1 | tecla 2):** `GameOptionsList` monta "rótulo à direita + 1 controle" (C/M). Duas teclas
  pedem uma linha própria (`Layout` + 2 `LabelButton`) dentro de `List::addItem`, que aceita qualquer objeto (C para as
  peças, I para o resultado).
- **Cabeçalho e rodapé fixos:** filhos da `Window` fora da lista não rolam (I). Ficaria assim:
  - título como `TextField` acima de y = 30;
  - APPLY / CANCEL / DEFAULT como `LabelButton` abaixo da lista, com a lista mais baixa.
- **Rótulos traduzidos prontos (C, strings):** `LABEL_APPLY`, `LABEL_CANCEL`, `LABEL_RESET_TO_DEFAULTS`,
  `LABEL_DEFAULTS`, `LABEL_CLOSE`, `LABEL_BACK`, `LABEL_CONTINUE`, `LABEL_CONTROLS`, `LABEL_KEY`, `LABEL_KEY_TYPE`,
  `LABEL_GAMEPAD`, `LABEL_EDIT`, `LABEL_MOUSE_LEFT_CLICK_ABBREVIATION`, `LABEL_MOUSE_RIGHT_CLICK_ABBREVIATION`.
- **Problemas do passo 2, todos com solução dentro do motor:**

  | Problema (M) | Solução |
  |---|---|
  | Lista sem recorte no topo | `useClippingMask` / `enableFadeMask` (C; efeito I) |
  | Sem título nem botão de fechar | `TextField` + elemento 1002 como nas Opções (C) |
  | Opções visíveis por trás (alfa 0,97) | Fundo opaco ou textura própria (C, item 9) |

## 3. Texto

- **Fontes no pacote (C):** `noblemen_primary.ttf`, `noblemen_tertiary.ttf`, `big_noodle_titling.ttf`,
  `FjallaOne-Regular.ttf`, `OpenSans-CondBold.ttf`, `Oswald-Light.ttf`, `Gobold Regular.ttf`, `steelfish rg.ttf`,
  `coolvetica rg.ttf`, `Voltaire-Regular.ttf`, `Arial.ttf`, `cyrillic.ttf`, `asian.otf` e outras.
  - Fonte padrão: `OriginApplication::primaryFont`, usada no CONTINUE (C).
- **Glifos:** gerados em tempo de execução (`FontLibrary::addCharacterToTexture`, `FontManager::expandDynamic`,
  `fontHasAllCharacters`, `characterSetLanguageFiles`, C).
- **Português:** o jogo tem PT (`language_flag_pt.png`, `LABEL_PORTUGUESE`, C) e a tabela de textos PT (C,
  AGENTS 17/11), então os acentos devem funcionar (I forte). A decisão atual do projeto é só inglês (G9.3).
- **Tamanho e cor:** `TextField` (estilo, tamanho) e `setColor` (slot 0x398, C).
- **Alinhamento:** pelo `Layout` e pela `GameOptionsList` (C).
- **Medidas (M, T2):**
  - a tela vale 569×320 unidades em 1280×720 (2,25 px por unidade);
  - uma linha da lista ocupa ~101 px;
  - a caixa de valor tem 180×68 px;
  - o rótulo termina em x ≈ 617 px.
- **Desenho de tecla:** só existe o `Button::hotKeyLabelBox` (caixa com o nome da tecla, G9.3f, M). Não há atlas de
  teclas (C); o conteúdo de `keyboard.pvr` é ND.
- **Mouse:** `LABEL_MOUSE_*_ABBREVIATION` ("L-Click", C).
- **Gamepad:** `IGamePad::getButtonName` devolve os nomes dos botões como texto (C); ícones ND.

## 4. Reuso nas três telas (I)

- **Comum:** a mesma `Window` com fundo, título, botão de fechar e a mesma lista com recorte.
- **Específico:**
  - Opções gerais: a `OptionsList` do jogo (só reordenar e acrescentar);
  - controles de PC: linhas com 1 ou 2 teclas + rodapé;
  - gamepad: `GamePadMap` (C, sem chamador direto achado, ND) com `gamepad.pvr` como diagrama (ND), ou lista com
    `getButtonName`.
- **Ordem:** o grupo do gamepad entra no topo pela regra aprovada (`setItemIndex` a partir do início da aba, depois da
  linha PC), sem tocar no meio nem no fim (C, `G9_6D_ORDER_READING.md`).

## 5. Navegação

- **Foco (C):** `FocusManager` da janela (+0x6a8) e `ScrollingFocusManager`. Foco por controle:
  `FocusManager::onGamePadChange`, `ToggleManager::bindToGamePadButtons`.
- **Rolagem:** a roda da G9.5 chega a qualquer `ScrollPane` sob o cursor (C/M); o arrasto foi medido no painel (M).
- **Esc:** é o Voltar do jogo e fecha a janela do topo (M, T2).
- **Alt+Enter e Alt+F4:** tratados no `wndproc` do carregador antes do jogo (C, G10.1). Na captura do passo 3 ficam
  fora da lista de teclas capturáveis.

## 6. Alternativas

| | Esforço | Risco | Aparência | Tela cheia / escala | Foco | Abertura rápida |
|---|---|---|---|---|---|---|
| (a) polir o painel com peças do jogo | baixo | baixo | igual às Opções | segue a UI do jogo | o do jogo | sem efeito |
| (b) tela nova com objetos do jogo (abas, colunas, rodapé) | médio | médio (mais classes e campos internos) | depende das peças e das texturas (item 9) | igual à (a) | o do jogo | sem efeito |
| (c) tela desenhada pelo carregador (GL/Win32) | alto | alto (contexto GL do jogo, Alt+Enter, perda de GPU, foco) | livre | precisa refazer escala e tela cheia | próprio | pode atrasar |

## 7. Medidas e custos para os mockups (1280×720 virtual)

As medidas servem para o mockup ser implementável. Os itens de custo são **marcação de custo** (barato, caro,
impossível), não uma restrição do primeiro mockup.

- **Medidas atuais (M):**
  - unidade da UI = 2,25 px;
  - lista de y ≈ 67 px até ~650 px;
  - linha com pitch ~101 px, rótulo alinhado à direita até x ≈ 617, caixa de valor 180×68 px a partir de x = 662;
  - abas em y ≈ 60, com uma linha sob a aba ativa;
  - fechar (CONTINUE) no canto inferior direito.
- **Custo de cada elemento:**

  | Elemento | Custo |
  |---|---|
  | Texto em qualquer das fontes, cores sólidas, caixas `Fill` | barato |
  | Botões e ícones dos atlas | barato |
  | Abas como as das Opções | barato |
  | Linha de 2 colunas de tecla | médio |
  | Rodapé fixo | médio |
  | Barra de rolagem visível | médio (aparência ND) |
  | Fundo / moldura / papel novos | médio (textura nova, item 9) |
  | Ícone desenhado para cada tecla | médio a caro (folha nova de ícones, item 9) |
  | Cantos arredondados, moldura ornamentada | médio com textura (`Box`, item 9) |
  | Diagrama do controle | ND até decodificar `gamepad.pvr` |
  | Sombra suave, desfoque do fundo, animações além de abrir/fechar/pressionar | caro (exigiria shader ou desenho do carregador) |
  | Som de clique | impossível por ora (áudio silencioso, G10) |

## 8. Recomendação e ordem

- **Melhoria de uso** (resolve o "difícil de usar"; barata, dentro do motor):
  - título;
  - botão de fechar visível;
  - recorte da lista;
  - subtítulos de grupo (`addSubHeader`: MOVEMENT, COMBAT, AMMO, LOADER);
  - rodapé com APPLY / CANCEL / DEFAULT.
- **Melhoria de estilo** (resolve o "feio"): a alternativa (a) só iguala o painel às Opções, e o fundo `gradiant` das
  Opções foi achado simplista. **A (a) sozinha não resolve o visual.** O estilo depende da etapa 3 (mockups) e
  provavelmente de texturas novas fornecidas pelo carregador (item 9): fundo, moldura, peças de tecla.
- **Ordem proposta:**
  1. G9.7 etapas 2 e 3.
  2. Implementar o design escolhido como base visual, com (b) e texturas próprias se o mockup pedir.
  3. G9.6d passo 3 (captura, conflito, APPLY/CANCEL), já no layout novo.
  4. Gamepad depois: decodificar `gamepad.pvr` e avaliar `GamePadMap`.

## 9. Como o jogo carrega texturas e se o carregador pode fornecer texturas novas

- **Por nome de arquivo (C):** `Sprite(nome, l, a)` e as peças pedem a textura por nome.
  `TextureManager::getDataLoadIfNeeded` (0xbae6f0) procura o nome em `texturesMap`; se não acha, cria um
  `TextureData` e lê o arquivo do pacote com esse nome (G9.4e). Exemplo: `Sprite("gradiant.pvr")` nas Opções.
- **Por atlas (C/M):** `TextureManager::addTextureId(nome, folha, l, a, x, y, escala)` (0xbaf670, GOT 0x16e85b0) só
  registra nome → folha + retângulo + escala em `textureSkinsMap`, sem pixels. A folha é carregada por nome quando a
  peça é usada (G9.4c). As 637 peças são registradas assim em `Application::Application`.
- **Por container (C/M):** os arquivos vêm do `main.obb` / `patch.obb`, lidos direto do APK do usuário por intervalo
  de bytes (`vobb_register` em `src/shims.cpp`, G3, M). O carregador não altera o pacote.
- **Textura nova vinda do carregador (M):**
  - `TextureManager::cache(nome, bytes, tamanho, formato, l, a)` (0xbae980) cria um `TextureData` a partir de bytes em
    memória; `loadRawData` (0xbb3f70) aceita PNG (C);
  - **já foi feito na G9.4e (M):** o ícone de presente embutido no executável foi registrado com `cache` e
    `addTextureId`, e apareceu nos 4 botões;
  - a mesma via serve para papel, moldura, peças de tecla ou ícones, inclusive uma folha nova com várias peças (C/I).
- **Limites:**
  - restauração da GPU: `TextureData::onRestoreGpuResources` recarrega pelo nome; para textura que só existe em
    memória, isso é ND. A G9.4e mantém um fallback e verifica a cada 600 quadros (M); no carregador o contexto não foi
    perdido ao minimizar (M, G9.4e);
  - formato e escala seguem a regra das folhas, 2× nesta resolução (M, G9.4c/e);
  - arte nova não é peça do original: é adaptação, a registrar como tal (política de fidelidade);
  - tamanho do executável cresce com as imagens embutidas.
- **Resposta:** o carregador **pode fornecer texturas novas** (M), não fica limitado às 637 peças do pacote.

## Integridade
Só leitura do binário e dos inventários. Protegidos (115) antes e depois em `logs/g9/g97/PROTECTED_BEFORE.txt` /
`PROTECTED_AFTER.txt`. Sem build, jogo, rede, commit, push ou upload.
