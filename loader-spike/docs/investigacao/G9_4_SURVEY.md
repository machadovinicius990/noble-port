# G9.4 — Levantamento das pendências da G9 (só leitura)

Data: 2026-12-06. Responsável: Claude (Opus 5.5). Nenhum código alterado, nenhum build, jogo **não aberto**
(nenhuma cópia de perfil foi necessária; `logs/g9/g94/` só tem hashes). Sem commit, push ou upload.

Legenda: **C** = lido no código, log ou imagem; **I** = inferência; **ND** = não determinado.

## 0. Fontes e uma divergência do pedido

- O Ghidra aberto tem **só o programa ARM64** (`/liborigingame.so`, `E:/Project noble/analysys/liborigingame.so`),
  não o x86-64 (C: `list_open_programs`). Para não mudar o estado do projeto, não abri outro programa:
  - decompilei no ARM64 aberto, pelo nome (mesmos símbolos e mesma lógica; leitura apenas, nada salvo);
  - os **endereços citados abaixo são do x86-64** (`llvm-nm`/`llvm-objdump`/`llvm-readelf` na cópia
    `E:\Project noble\analysys\x86_64\liborigingame.so`, `51ab41be…`), e os pontos decisivos (tabela de saltos do
    `ScrollPane::onInput`, chamadas ao slot 0xc60, `addInputActionsMenu`, `checkForAdPopUp`) foram lidos no x86-64.
- Textos do jogo: registro `Text::add` já extraído na G9.3c (`logs/g9/g93c/all_registered.tsv`, `get_sites.tsv`).
- Logs de todas as execuções anteriores em `logs/` (busca de chamadas JNI).

## 1. Tabela

| Item | Estado | Evidência (C/I/ND) | Risco | Arquivos | Proposta |
|---|---|---|---|---|---|
| **A1** 2/13 corpo a corpo | Pendente desde a G9.3d; o rótulo nunca apareceu em janela | C: `G9_3D_TEXT_SWAP.md` §6, linha 2/13 "teste não feito" | baixo | `src/g9text.cpp` (só texto) | Testar quando o rótulo surgir naturalmente (batalha com inimigo corpo a corpo); se o clique não ativar, ação nova `melee` no `controls.ini` (decisão sua) |
| **A2** escurecimento da tela do nome e da fala | ND; peças diferentes da cue (G9.3b) | C: `G9_3B_OVERLAY_FOUND.md` (brilho 31,7 na fala, cue já descartada) | médio (pode ser fundo de janela comum a outros menus) | `src/g9diag.cpp` só para diagnóstico | Diagnóstico próprio, depois de você decidir a D4 (modo E). Não cabe no recorte de anúncios |
| **A3** modo E (D4) | Não aceito; byte não incluído nas builds | C: `G9_DECISIONS.md` (G9.3d) | baixo | — | Aguarda seu julgamento das capturas C1-4, C1-5, C2-3 |
| **A4** tradução PT dos textos PC | Não feita; só a tabela `en` trocada | C: `G9_DECISIONS.md` | baixo | `src/g9text.cpp` | Etapa curta: mesma tabela com coluna PT, ativa quando o idioma do jogo for PT |
| **A5** cartas AP e G.O.D. | Rótulo implementado, sem teste em janela | C: `G9_3F_AMMO_KEY_LABELS.md` (só HE testado) | baixo (gasta AP/ouro do perfil de teste) | — | Testar em cópia de perfil que já tenha AP (sem comprar); G.O.D. pode não estar disponível no perfil |
| **A6** G10.1: 125%, Esc na pausa, desempenho | 125% é seu; Esc não fecha a pausa (anterior à G10.1) | C: `G10_1_WINDOW_LIFECYCLE.md` §5 | baixo | `src/platform.cpp` | Esc na pausa: tocar o botão "continuar" da própria pausa; etapa curta se você quiser |
| **A7** G10.1.1: treino em perfil novo, perda de foco isolada | Não testados | C: `G10_1_1_HUD_FIX.md` | baixo | — | Entram na regressão final da G9 |
| **A8** dupla chamada `g93f_tick` | Confirmada, inofensiva | C: `src/loader.cpp:759` e `:762`, mesma linha repetida | nenhum funcional | `src/loader.cpp` | Remover uma linha na próxima build que tocar o `loader.cpp` |
| **B1** G9.1 abertura rápida | Leitura feita, implementação não autorizada | C: `G9_1_READING.md` (espera de 15 s em `TopLayerCW::onLoadFinished` 0x11d12c0; correção via slot 0x3d0 de `Player`) | baixo; nenhum caminho sobe save (C, G9.1 §3.2) | `src/g91.cpp` novo, `#ifdef` em `loader.cpp`, `build.sh` | Implementar como planejado; medir também a autenticação do Google Play (condição 2, ND) |
| **B2** G9.2 loja/anúncios | Só o plano; inventário com capturas **não feito** | C: `G9_DECISIONS.md` (G9.2 "parar após o inventário") | — | — | Fundir com a seção C abaixo: anúncios saem por um ponto único; dinheiro real fica para inventário com capturas |
| **C1** todos os anúncios em vídeo | Um ponto único encontrado | C: todos os botões de vídeo chamam `Ads::obj` slot 0x2c0 = `AdsPluginIronSource::showRewardedVideo(int local, float)` (x86 0xb27a20; vtable `AdsPluginIronSource` 0x153a270) | médio (ver §3.3) | `src/g94.cpp` novo, `#ifdef`, `build.sh` | Interceptar esse slot e entregar a recompensa sem vídeo (§3.2) |
| **C2** oferta ao abrir ("FREE SUPPLIES") | Janela `IAPConfirmWindow` aberta por `TopLayerCW::checkForAdPopUp` | C: 0x11d3360 constrói `IAPConfirmWindow` (3 sítios) e usa `Ads::obj`; G4 execução 6 e G10.1 C2 viram a tela | baixo | idem | Opção 1: não abrir (interceptar `checkForAdPopUp`); opção 2: abrir e entregar o baú sem vídeo. Decisão sua |
| **C3** prata diária/"Free Silver" | Item da loja + recompensa por vídeo | C: `CWStoreList::addListItem` usa textos 1620/1621; `CWStoreList::onAdSilver` (0x130cab0) é o tratador de vídeo concluído: `IAds::view("adSilver", 1200)` + `GameCurrency::applyReward("silverAd")` | baixo | idem | Entrega direta pelo próprio tratador (respeita o intervalo de 1200 s do jogo) |
| **C4** rótulos/telas que citam vídeo/anúncio | 18 entradas listadas no §3.1 | C (textos e sítios); I (onde aparece, quando o sítio é genérico) | baixo | `src/g9text.cpp` | Trocar textos "Watch an ad…" por texto sem anúncio (tabela para você revisar) |
| **C5** `requestProducts`, rede, IronSource no início | Já acontecem e ficam sem resposta | C: logs, ~640 execuções: `requestProducts`, `FMIronsource.init`, `isRewardedVideoAvailable` (JNI falso, retorna 0, `src/shims.cpp:925`) | nenhum | — | Manter; não é preciso bloquear (§3.4) |
| **D1** rolagem pela roda | O motor tem rolagem por roda nativa | C: `ScrollPane::onInput` (0xd78d90), entrada tipo 0x1b subtipo **6** → lê `Mouse::obj` e o delta (+0x10/+0x14) e rola; subtipo 5 vai para o padrão | médio (`Mouse::obj` precisa existir) | `src/platform.cpp`, `src/g95.cpp` | Gerar o evento nativo subtipo 6 (§4.2), não arraste simulado |
| **D2** barra de rolagem | Nativa no `ScrollPane` | C: símbolos `setVScrollSlider`, `updateScrollBars`, `scrollBarWidth`; uso por tela ND | baixo | idem | Ligar a barra nativa onde existir; evitar desenhar elemento próprio |
| **E1** menu nativo de remapeamento | **Tem chamador** (corrige a G6.3) | C: `GameOptionsList::addOptionsFor` (0x10ee5a0) chama o slot 0xc60 = `addInputActionsMenu` (0x10e1380) em 0x10eec4b com rótulos 134 "Controls"/27 "Edit", só se `Keyboard::isAvailable` ou controle conectado | médio (grava em `Profile::inputActions` no `data.fm`) | `src/g96.cpp`, `platform.cpp` | Etapa própria (§5); duas fontes de verdade a decidir |

## 2. A — detalhes das pendências da G9.3, G10.1, G10.1.1

Todas registradas como aceitas, sujeitas ao seu teste físico (`G9_DECISIONS.md`, `AGENTS.md`). Nenhuma bloqueia
anúncios, rolagem ou remapeamento. Duas mudam de prioridade se você decidir:
- **2/166** volta quando houver remapeamento no jogo (decisão da G9.3d): o texto "You can change your keys…" passa a
  ser verdadeiro com a §5.
- **A2/A3** (escurecimento) ficam juntos numa etapa só, depois da sua decisão da D4.

## 3. C — anúncios em vídeo

### 3.1 Tudo que cita vídeo ou anúncio (texto em inglês, id do `Text::add`, onde aparece)

| Texto exato | Id | Onde (função que usa) | Evid. |
|---|---|---|---|
| Watch | 578 | botão de assistir (genérico) | I |
| Free Silver | 1621 | item da loja, `CWStoreList::addListItem` | C |
| Free Gold | 1620 | item da loja, `CWStoreList::addListItem` (parede de ofertas) | C |
| Complete offers for Gold! | 1830 | `CWStoreList::addListItem` | C |
| Watch an ad to double your Silver? | 1680 | `IAPConfirmWindow` (construtor) | C |
| Watch an ad to triple your Silver? | 1681 | `IAPConfirmWindow` (sem sítio direto; por índice) | I |
| Watch an ad to quadruple your Silver? | 1682 | idem | I |
| Watch an ad to increase your Silver? | 1683 | `IAPConfirmWindow` | C |
| Double this reward! | 1028 | janela de recompensa (sítio ND) | ND |
| No ad required! | 1030 | sítio ND | ND |
| Double Silver! | 1757 | `MapVictoryWindow::showNext` (fim do mapa) | C |
| Double XP and Silver! | 1758 | `VictoryWindow::showNext` (fim da batalha) | C |
| Watch a video ad to recycle war shop | 1826 | `CWStoreList::onUpdate` (loja de guerra) | C |
| Make any purchase to disable all involuntary ads! | 913 | `IAPConfirmWindow::onOpened`, `CWStoreList::refresh` | C |
| Special ad offer was processed! | 872 | `GameCurrency::completeOfferWall` | C |
| All Offer Wall offers give double [currency]… | 873 | `Profile::getFinalServerMessage` (servidor) | C |
| Your data will be used to deliver personalized ads to you. | 1019 | pedido de rastreamento (iOS) | I |
| Free Supplies | carta 20 / `special_offer_ad_crate` | oferta ao abrir, `CardGenerationOption` | C |
| Error! / The connection timed out. | 1085 / 851 | o que o jogo mostra quando o vídeo expira (`onRewardedVideoTimeOut`) | C |

Botões/tratadores de vídeo encontrados (x86-64; todos chamam `Ads::obj` slot 0x2c0 ou escutam a conclusão):

| Onde | Botão (início) | Tratador de conclusão (entrega) | Evid. |
|---|---|---|---|
| Barra do topo, dobrar prata | `TopMenuBar::onWatchDoubleSilver` 0xfdfa80 (local 0x51c) | mesmo tratador com evento 0x15e1 → slot 0x900 | C |
| Loja: prata grátis | botão do item (ND) | `CWStoreList::onAdSilver` 0x130cab0 | C |
| Loja: ouro grátis | ND | `CWStoreList::onAdGold` 0x130c7d0 | C |
| Loja: abrir baú | ND | `CWStoreList::onAdCrateOpen` 0x130c490 | C |
| Loja de guerra: reciclar | ND | `CWStoreList::onWarShopAdRefresh` 0x130bfe0 | C |
| Confirmação genérica (`goldAd`/`silver`) | `ConfirmWindowCW::onAd` 0x1267550 (locais 0x514/0x515), `setAdOption` 0x1265b60 | `onAdComplete` 0x1267ab0, `onCollectAdRewardFinish` 0x1268000 | C |
| Vitória (dobrar recompensas) | `VictoryWindow::onAdForRewards` 0x12f1ad0 | `onFinishAdForRewards` 0x12f2040 | C |
| Tecnologia/classe do herói | `ChooseHeroClassWindow::onAdForTech` 0x10023e0 | `onFinishAdForTech` 0x1002850; `CWTechList::onFinishAdForTech` 0x1255cf0 | C |
| Botão de melhoria com anúncio | `UpgradeButton::setToAd` 0x12e6ca0 | ND | C (símbolo) |
| Oferta ao abrir | `TopLayerCW::checkForAdPopUp` 0x11d3360 → `IAPConfirmWindow` | ND (dentro da janela) | C |
| Anúncio de imagem ao iniciar | `IAds::enableBootUpAd`/`disableBootUpAd` | — | C (símbolo); uso ND |

Anúncios **involuntários** (intersticiais após batalha): `Application::shouldShowAd` (0x123e5a0) só vale se
`Player::showAdsAfterBattle` > 0, que lê `GameServerConfigVars::AD_STATE` da configuração remota; sem rede a
configuração não carrega ("failed to load remote config", G9.1) e o valor é 0; `GameApplication::shouldShowAd`
retorna 0 sempre (C). Logo **hoje não há intersticial**; só os vídeos voluntários.

### 3.2 Como remover

O fluxo de todo vídeo é (C):
1. botão → `Ads::obj->showRewardedVideo(local, 10 s)` (slot 0x2c0) e registra escuta da conclusão;
2. `showRewardedVideo` agenda `onRewardedVideoTimeOut` em 10 s e pede o vídeo ao Java (slot 0x338);
3. no Android, a conclusão chega por `IAds::onRewardedVideoAdComplete(reward, tipo, local)` (0xb301c0), que põe um
   `DataEvent` na fila; `IAds::onUpdate` o despacha e o tratador da tela entrega a recompensa;
4. no carregador o Java é falso: nada chega, o tempo esgota e aparece "Error! / The connection timed out." (ou fica
   "loading").

Proposta (I, a confirmar em janela): interceptar o slot 0x2c0 do `AdsPluginIronSource` (troca de ponteiro na
vtable, como na G9.1) e, em vez do vídeo, chamar `onRewardedVideoAdComplete` com o local pedido. Cada tela recebe a
conclusão pelo caminho normal e entrega a própria recompensa (inclusive o intervalo 1200 s da prata e o registro
`IAds.view`). Vantagens: um ponto só, sem tocar tela por tela, e a recompensa é a do jogo.

Para a oferta ao abrir: (1) não abrir a janela, ou (2) deixar abrir e o "FREE SUPPLIES" entregar o baú direto.
Para os textos (§3.1): trocar "Watch an ad to…" por texto sem anúncio, pelo mecanismo da G9.3d (tabela para revisão).

### 3.3 Riscos

- Campos do `DataEvent` que cada tratador lê (`reward`, `rewardType`, `location`): ND; um tratador pode recusar
  conclusão com local errado. Mitigação: repassar exatamente o local recebido; testar tela por tela.
- Parede de ofertas (ouro grátis, 1620/1830, `IAds::onOfferWall*`): é ouro por tarefa externa, não vídeo. Pela G9-D2
  sai como "dinheiro real/anúncio"; entregar ouro direto mudaria a economia. **Decisão sua.**
- "Make any purchase to disable all involuntary ads!" (913) aparece na janela de compra: com intersticiais já
  inexistentes, é só texto; propor esconder ou trocar.
- Recompensas de vídeo ficariam grátis e repetíveis no intervalo do próprio jogo; isso muda o ritmo de prata/baús.
  Equivale a assistir sempre. **Decisão sua.**

### 3.4 `requestProducts` e rede

`requestProducts` (Java falso, sem resposta), `FMIronsource.init/setUserId`, `isRewardedVideoAvailable` (retorna
false) e as tentativas de login já acontecem e não travam nada (C, logs). Interceptar o slot 0x2c0 não muda essas
chamadas. Bloqueá-las não é necessário nem recomendado (G9-D1). A loja e as compras não são tocadas: `makePurchase`
continua só procurado, nunca chamado (C, G2–G10).

## 4. D — rolagem nos menus

### 4.1 Telas com lista arrastável

Classes de lista (C, `typeinfo`): `ScrollPane`, `MenuScrollPane`, `DynamicList`, `List`, `SectionList`,
`OptionsList`, `GameOptionsList`, `CWStoreList` (loja), `CWTechList` (tecnologias), `CWUnitList` (unidades),
`CWCardList`, `CWActiveCardList` (cartas), `CWCategoryList`, `CWConstructionList`; também
`NewUnlockWindow::scrollDown`. Quais telas usam cada uma: parcialmente I (pelo nome); a lista final sai do teste em
janela.

### 4.2 Como o jogo recebe o arraste e onde a roda entra

- Toque: evento tipo 0x1b, subtipos 0 (pressionar), 2 (mover), 1/3 (soltar) — mesmo caminho que o carregador já usa (C,
  `Mouse::addMouseEvent` 0xac5c60).
- **Roda nativa:** `ScrollPane::onInput` (0xd78d90) tem uma tabela de 7 casos (C, tabela em 0x920628): o subtipo **6**
  (0xd790a6) lê a posição em `Mouse::obj`, testa se o cursor está sobre a lista (slot 0x690) e rola pelo delta em
  +0x10/+0x14. Nenhuma função lida produz o subtipo 6 (produtor ND; provavelmente da versão desktop).
- Proposta: o carregador põe na fila um evento 0x1b/6 com o delta da roda (via `OriginApplication::osAddPendingInputEvent`
  0xe9eb30, como o `addMouseEvent` faz). Requisito: `Mouse::obj` válido com a posição do cursor em +8/+0xc;
  se é nulo no Android: **ND** (risco de queda se usado sem conferir). Alternativa sem `Mouse::obj`: chamar
  `ScrollPane::scroll`/`setVScroll` na lista sob o cursor (achar a lista: ND).
- **Não usar arraste simulado.** É o que causou o clique na linha GOOGLE PLAY na G7.6: um "pressionar-mover-soltar"
  curto vira toque. O evento 6 não tem pressionar, então não clica.

### 4.3 Barra de rolagem

O `ScrollPane` já tem barra nativa (`setVScrollSlider`, `setVPageButtons`, `updateScrollBars`, `scrollBarWidth`) (C,
símbolos); quais listas a criam: ND. Proposta: primeiro ver em janela se alguma lista já mostra barra; se não,
ligar a barra nativa (`setVScrollSlider`) nas listas maiores. O rótulo de tecla da G9.3f não serve (é texto num
botão).

### 4.4 Conflito com o toque

No modo toque nada muda (a roda só gera evento no modo PC). O arraste com o botão esquerdo continua funcionando
nos dois modos. Mapa estratégico e câmera ficam fora (usam `WorldMapEnvironment::scroll`, outro caminho).

## 5. E — remapeamento dentro do jogo

- **Correção da G6.3:** `addInputActionsMenu` tem chamador. `GameOptionsList::addOptionsFor` (0x10ee5a0) o chama em
  0x10eec4b (slot 0xc60, igual em `OptionsList` e `GameOptionsList`), com os rótulos "Controls"/"Edit", **somente se**
  `Keyboard::isAvailable` for verdadeiro ou houver controle conectado (`GamePad::obj+0x11`) (C). O carregador já liga
  `Keyboard::isAvailable` no modo PC (G9.3f, `src/g93f.cpp:66`), então **a seção pode já aparecer** em OPTIONS no modo
  PC (I; não visto em janela, ND).
- O menu edita `Profile::inputActions` (`addEditableInputAction`, `editInputAction` 0x10ec110,
  `finalizeInputAction`), que vai para o `data.fm` (C, G6.3/G10). Ações do jogo: Move, Look, Pause, Attack, Aim,
  Run/Retreat, Shield, Ammo Select, Auto Play, Game Speed, Melee, Melee Critical, Melee Block, Quick Reload, Command,
  Reload e duas por dado 23000/23005 (C, G6.3 §2.1).
- Comparação com `run/controls.ini` (C):
  - aparecem no menu: fire (Attack), aim, reload, run, ammo (Ammo Select), command, pause, melee_critical,
    melee_block, movimento (Move, direcional);
  - **não aparecem**: take_cover, jump_cover, ammo_1…4, pc_mode, screenshot, look_sensitivity (do carregador);
  - aparecem só no menu: Shield, Auto Play, Game Speed, Melee, Quick Reload.
- Duas fontes de verdade: hoje o carregador traduz teclas pelo `controls.ini`; o menu grava no perfil. Propostas:
  (a) o carregador lê `Profile::inputActions` como fonte e o `controls.ini` vira só padrão/ações extras; (b) o menu
  nativo fica escondido e o carregador ganha tela própria. Decisão sua.
- Testes sem tocar o real: `--run-dir` com cópia (`logs/g9/g96/run-copy-*`, `controls.ini` próprio), como na G9.3f F5.
- Conflitos: W/A/S/D é uma ação direcional (Move) no motor, não quatro; ações com mesma tecla de controle (Y para
  Ammo/Quick Reload/Melee Critical) são normais no controle, mas no teclado o menu pode aceitar teclas iguais
  (validação ND). Teclas sem nome: o motor só nomeia os códigos de `Keyboard::keyNames` (A–Z, 0–9, F1–F19, setas,
  teclado numérico, SHIFT, CTRL, SPACE, TAB, ENTER, ESC); botões do mouse e roda **não têm código** de teclado (C,
  G6.3), então fire/aim pelo mouse não são remapeáveis pelo menu nativo.
- Cabe na G9? Exige etapa própria (G9.6 ou G11): leitura em janela do menu, decisão da fonte de verdade e ligação ao
  carregador. Volta junto o texto 2/166.

## 6. F — ordem proposta e pontos de parada

1. **G9.4a — anúncios** (C1–C4): interceptação do slot 0x2c0 + decisão da oferta ao abrir + textos.
   *Parada:* capturas de cada tela de vídeo entregando recompensa; zero vídeo pedido.
2. **G9.1 — abertura rápida** (B1). *Parada:* tempo até o Hub em 3 aberturas.
3. **G9.2 — inventário da loja de dinheiro real** (B2), só capturas e lista. *Parada antes de editar.*
4. **G9.5 — rolagem** (D): leitura em janela de `Mouse::obj` e da barra, depois evento subtipo 6. *Parada:* listas
   rolando, nenhum clique acidental.
5. **G9.6 — remapeamento** (E), etapa própria. *Parada:* menu aberto e decisão da fonte de verdade.
6. **Regressão final da G9** (inclui A5, A7, A8 e o teste físico seu).

As etapas 1 e 2 podem ir juntas numa build (arquivos diferentes). Etapas de escurecimento (A2/A3) e tradução (A4)
entram quando você decidir.

### Decisões que dependem de você

1. Oferta ao abrir: não mostrar, ou mostrar e entregar o baú sem vídeo?
2. Recompensas de vídeo viram grátis (no intervalo do jogo): aceita a mudança de economia?
3. Parede de ofertas ("Free Gold", "Complete offers for Gold!"): esconder, ou entregar ouro?
4. Texto 913 ("Make any purchase to disable all involuntary ads!"): esconder ou trocar?
5. Remapeamento: fonte de verdade = perfil do jogo (menu nativo) ou `controls.ini` (tela do carregador)?
6. Mouse (fire/aim) fora do menu nativo: aceita, ou quer tela própria?
7. D4/modo E e o escurecimento da fala: quando avaliar as capturas.
8. Esc fecha a pausa (A6): quer a etapa curta?

## 7. Não determinado

- Onde exatamente aparecem 578, 1028, 1030, 1681, 1682 e o botão de cada item da loja.
- Se `Mouse::obj` existe no Android/carregador; quem produz o evento de roda (subtipo 6).
- Quais listas já criam barra de rolagem.
- Campos da conclusão do vídeo que cada tratador confere.
- Conteúdo integral de `checkForAdPopUp` (8 KB; decompilação expirou no Ghidra; lidas só as chamadas no x86-64).
- Se a seção "Controls" já aparece em OPTIONS no modo PC; validação de teclas repetidas no menu.
- Tempo da autenticação do Google Play na abertura (G9.1).
- Como a G9.2 esconderia as entradas de dinheiro real (`IStore::canMakePurchases`, não lido nesta etapa).

## 8. Integridade

Hashes antes em `logs/g9/g94/HASHES_BEFORE.txt`; depois e comparação em `G9_4_HASHES.sha256`. Jogo não aberto;
perfil real, biblioteca, APKs, `run/*.ini` e executáveis conferidos.
