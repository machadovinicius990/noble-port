# G9.2 — Loja de dinheiro real (aba GOLD): inventário e opções (leitura, nada implementado)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Só leitura:
- desmontagem da cópia x86-64 da biblioteca (`51ab41be…`);
- smali do `base.apk` decodificado só no scratchpad;
- uma abertura de captura numa cópia do perfil (`logs/g9/g92/run-copy-G1`, `build/g91b.exe` já aceito), sem rede e sem
  Google Play, sem compra.

Sem código nem build. Perfil real, biblioteca, APKs e `run/*.ini` iguais antes e depois.
**M** = medido/visto; **C** = lido no código; **I** = inferência; **ND** = não determinado.

## 1. O que a loja mostra hoje (capturas em `logs/g9/g92/shots/`)

| Aba / botão | O que aparece | Moeda | |
|---|---|---|---|
| WAR SHOP | 3 cartas pagas em ouro do jogo + reciclar (presente) | ouro do jogo | M (`G1-warshop`) |
| AMMO | munição paga em ouro do jogo | ouro do jogo | M (`G1-ammo`) |
| SPECIAL OFFERS | "LOADING…" ao entrar; depois só "Free Silver" (os pacotes de dinheiro real não aparecem) | — | M (`G1-special`, `G1-gold30`) |
| BATTLE PACKS | pacotes pagos em ouro do jogo + "Free Supplies" | ouro do jogo | M (G9.4) |
| **GOLD** | **"LOADING…" por pelo menos 50 s**; depois a aba fica vazia | dinheiro real | M (`G1-goldB3`, `-B23`, `-B53`, `G1-back`) |
| SILVER | prata comprada com ouro do jogo + "Free Silver" | ouro do jogo | M (`G1-silver`) |
| "+" ao lado do ouro (barra do topo) | abre a loja na aba GOLD (vazia) | dinheiro real | M (`G1-plus`) |

Enquanto o "LOADING…" está na tela, os toques nas abas são ignorados (M: o toque em GOLD durante o carregamento de
SPECIAL OFFERS não trocou de aba). Se o "LOADING…" sai por tempo esgotado ou pelo toque na seta de voltar não ficou
claro (ND: a captura seguinte ao toque já mostrava a aba vazia).

## 2. De onde vêm os produtos e os preços

- Os produtos de dinheiro real são cadastrados no jogo por identificador: `IAP_GOLD1`…`IAP_GOLD6`, os `_DISCOUNT`,
  `IAP_STARTER_PACK`, `IAP_OFFICER_PACK`, `IAP_ARMOR_PACK`, `IAP_BOOSTER_PACK`, `IAP_SILVER_PACK`, `IAP_GOLD_PACK`,
  `IAP_AMMO_PACK`, `IAP_FAST_TRACK`, `IAP_TECH_POINT1-3` (C, nomes na biblioteca). A quantidade de ouro de cada pacote
  vem da configuração remota (`GameServerConfigVars::IAP_GOLD*_AMOUNT`), que sem rede não carrega (C/M).
- Ao entrar na aba, `CWStoreList::onCategorySelect` chama `Store::obj->requestProducts()` (slot 0x290, C) →
  `AndroidOSPluginStore::requestProducts` → Java `activity.requestProducts(ids, …)` (C; M: chamada JNI no log ao
  abrir o jogo e ao tocar em GOLD).
- **Preço e nome vêm só do Google Play** (C, smali `FMBilling$4.onSkuDetailsResponse`): para cada produto o Java chama
  `originAddAvailableProduct(id, título, descrição, preço, moeda, valor)` e no fim
  `originOnRequestedProductsInfoChanged(true)`.
- Sem o serviço de cobrança do Google Play (`FMBilling$1.onBillingServiceDisconnected` e o ramo de erro de
  `onSkuDetailsResponse`), o Java responde só `originOnRequestedProductsInfoChanged(false)` (C).
- No nativo, essa resposta vira `Store::obj->dispatchRequestedProductsInfoChanged(bool)` (slot 0x360, C), que avisa a
  loja (`CWStoreList::onStoreEvent`).

## 3. O que o carregador devolve sem Google Play

- O JNI falso registra `requestProducts` e **não responde nada**: nem produtos, nem o "falhou" que o Java mandaria (M/C).
  Por isso a aba fica em "LOADING…".
- `AndroidOSPluginStore::canMakePurchases` responde sempre "sim" (C); só é consultada ao comprar (`CWStoreList::onBuy`,
  `GameIAPWindow::tryToBuy`, restaurar compras), não para esconder abas.
- Nenhuma compra chega a ser pedida: na abertura de hoje só houve `GetMethodID` de `makePurchase`, nenhuma chamada (M).

## 4. O que fica sem função hoje

- Aba GOLD: "LOADING…" longo e depois vazia; o "+" do ouro leva a ela.
- SPECIAL OFFERS: os pacotes pagos não aparecem (só "Free Silver").
- Possíveis entradas de dinheiro real fora da loja (`IAP_FAST_TRACK`, `IAP_TECH_POINT1-3`, botão "GET MORE" da
  preparação, "restaurar compras" nas opções): onde aparecem e o que mostram sem produtos não foi visto (ND).
- O resto da loja (ouro e prata do jogo) funciona.

## 5. Opções para a aba GOLD

| Opção | O que muda | Fidelidade | Trabalho / risco |
|---|---|---|---|
| **A. Responder como um aparelho sem cobrança do Google Play** (recomendada) | depois de cada `requestProducts`, o carregador chama `originOnRequestedProductsInfoChanged(false)`, exatamente o que o Java original faz sem o serviço de cobrança. A aba sai do "LOADING…" na hora e mostra o estado que o próprio jogo usa para "sem produtos" (vazia ou com aviso; o texto exato é ND, a ver na janela) | igual a um aparelho sem Google Play | pequeno: uma chamada no JNI falso, sem mexer em tela; risco baixo |
| B. Esconder a aba GOLD (e o "+") | a aba some; o "+" não leva a ela | adaptação | maior: mexer na montagem das abas (`CWStoreList::addCategory`) e no botão do topo; risco de desalinhar as abas |
| C. A + texto | como A, e a mensagem da aba vazia passa a dizer algo como "Not available in this version" (troca de texto, como a G9.4b) | adaptação leve | pequeno, depois de ver o texto que A mostra |
| D. Deixar como está | "LOADING…" longo | igual ao carregador hoje | nenhum |

Recomendação: **A** primeiro (é o comportamento original sem Google Play e acaba com o "LOADING…" travando os toques).
Depois, se o vazio incomodar, **C**. B só se você quiser que a aba suma.

## 6. Teste proposto para A (quando aprovado)

Build nova a partir da `g91b`, em cópia do perfil, sem rede:
- tocar GOLD, SPECIAL OFFERS e o "+": captura do estado depois da resposta e tempo até sair do "LOADING…";
- os toques nas abas voltam a funcionar logo;
- compra com ouro e prata do jogo continua funcionando;
- nenhuma chamada a `makePurchase` nem de anúncio no log;
- hashes dos arquivos protegidos antes e depois.

---

# Acréscimo de 2026-12-07 — Parte 1 (opção A implementada) e Parte 2 (leitura da opção B)

Testes sem rede e sem Google Play, em cópia do perfil (`logs/g9/g92/run-copy-T1`).

## Parte 1 — Opção A: implementada, mas **não resolve o "LOADING…" da aba GOLD**

**Build:** `build/g92.exe` `4abce3dac4c529e5e72434127332982b08a64740e9077efdf7b1bfa88ce31c7d` = `g91b` + `-DG92`.
Diff `logs/g9/g92/impl/G9_2A.diff`: só acréscimos em `src/shims.cpp` (bloco `G92` no JNI falso) e `build.sh`.

**O que faz:** depois de cada `requestProducts`, o JNI falso manda uma vez `originOnRequestedProductsInfoChanged(false)`,
de outra thread, como o Java original sem o serviço de cobrança. Medido: 3 pedidos, 3 respostas, sem loop, cada resposta
~50 ms depois do pedido (M, `run-T1.log`).

**Resultado na janela (M):** a aba GOLD continua em "LOADING…". Depois da resposta, continuava assim aos 0,5 s, 1,5 s,
3 s, 6 s, 30 s e 80 s (`T1-goldA05`, `-A15`, `-A30`, `-A60`, `-A30s`, `-A60s`). Igual à `g91b`.

**Por quê (C):**
- `IStore::dispatchRequestedProductsInfoChanged(false)` (0xb44070) esvazia a lista de produtos e põe na fila o evento
  **0x4d7**; com `true` seria o 0x4cf.
- `CWStoreList::onStoreEvent` (0x130bb70) só trata os eventos 0x4cf a 0x4d5 (máscara 0x6d). Nesses casos fecha a janela
  "loading" e atualiza a aba. **O 0x4d7 é ignorado.**
- Ou seja, num aparelho sem cobrança do Google Play o original também ficaria em "LOADING…" (I forte). A opção A
  reproduz isso fielmente, mas não muda nada na tela.

**Como o "LOADING…" sai hoje (M):** tocando na seta de voltar. Ela fecha só a janela "loading" e deixa a aba GOLD vazia,
na própria loja (`T1-goldBack`); depois as abas respondem normalmente (`T1-warAfter`). Igual na `g91b` (G1).

**Estado vazio da aba GOLD (M, tamanho real, `T1-goldBack`):** sem nenhum texto, só o fundo da loja. Antes da G9.4b
havia o texto 913 ("Make any purchase to disable all involuntary ads!"), hoje vazio. **Não há mensagem do jogo para
"sem produtos" nesta aba.**

**SPECIAL OFFERS:** "LOADING…" ~3 s e depois só "Free Silver" (M, igual antes).

**Testes não feitos:** como A não muda o comportamento visível, parei antes do resto da bateria (compra com ouro e
prata, presente, Esc). Esperando sua decisão. Nenhuma chamada de compra, vídeo ou anúncio no log (M). Perfil real,
biblioteca, APKs, `run/*.ini` e executáveis anteriores iguais (`logs/g9/g92/impl/PROTECTED_*.txt`).

**Alternativa para decidir (não feita): A2.** Responder `true` com lista vazia, como se a cobrança existisse e não
tivesse nenhum produto. Isso gera o evento 0x4cf, que a loja trata: fecha o "LOADING…" na hora e atualiza a aba, que
fica vazia (C/I). Não é o caminho original sem cobrança (é uma adaptação), mas tira a trava. É uma linha no mesmo ponto.

## Parte 2 — Opção B (remover a aba GOLD e o "+"): leitura

### 1. Onde a aba GOLD e o "+" aparecem

| Ponto | Função (endereço) | O que faz | |
|---|---|---|---|
| Aba GOLD na loja | `CWStoreList::CWStoreList` (0x12f23a0) → `addCategory(texto 0x6ef, 4)` (slot 0x888, em 0x12f3287) | cria a aba de índice 4 | C |
| "+" do ouro (barra do topo) | `TopMenuBar::onAddCurrency` (0xfded30) → `new StorePanel(categoria, false)` (0xfdee78) | abre a loja na aba do ouro (índice vindo de um registrador; I: 4) | C/I |
| Sem ouro suficiente | `Game::cantAffordAction` (0x132dc09) → `new StorePanel(4, true)` | **abre a loja direto na aba GOLD** quando falta ouro | C |
| Preparação da batalha | `ChooseHeroClassWindow::onGoldStore` (0x1002ce0) | muda a lista da preparação para a categoria 4 (ouro); visual não visto (ND) | C/ND |
| Outras aberturas da loja | `TopMenuBar::onAmmo` (cat. 1), `onBuyNewCards` (2, 3), `TopLayerCW::onBuySpecialOffer` (2, 3) | não tocam a GOLD | C |

### 2. Como as abas são montadas

- No construtor da loja, uma chamada por aba, com índice fixo (C):
  - 0 WAR SHOP (texto 0x6ed; só se o argumento do construtor pedir);
  - 1 AMMO (0x61);
  - 2 SPECIAL OFFERS (0x1dc);
  - 3 BATTLE PACKS (0x6ee);
  - **4 GOLD (0x6ef)**;
  - 5 SILVER (0x6f0).
- `isSelectedOnIAPCategory` trata 2 e 4 como abas de dinheiro real; `onCategorySelect` pede os produtos (C).
- Tirar a aba 4 (não chamar `addCategory` com 4): as outras mantêm seus índices (são passados explicitamente) e SILVER
  provavelmente sobe uma posição na barra (I).
- **Risco:** quem pede a categoria 4 depois (o "+", `cantAffordAction`, `StorePanel::selectCategoryId(4)`) passaria a
  pedir uma aba inexistente. O que o jogo faz então não foi lido (ND: nada, a primeira aba ou erro).

### 3. Gancho mínimo por ponto (proposta, não feita)

- **Aba:** na entrada 0x888 da tabela de `CWStoreList`, pular a chamada quando o índice for 4.
- **Pedidos da categoria 4:** gancho em `StorePanel::StorePanel(int, bool)` (0x126c930) e
  `StorePanel::selectCategoryId` (0x126cc80) trocando 4 por outra aba.
  - Sugestão: 5 (SILVER), a moeda que ainda se compra.
  - Alternativa: 0 (WAR SHOP).
- **"+" do ouro:**
  - (a) mantê-lo e deixar o redirecionamento acima levá-lo a SILVER; ou
  - (b) escondê-lo, o que exige achar o botão no `TopMenuBar` (campo não lido, ND).

  Recomendo (a).
- **Sem ouro suficiente:** com o redirecionamento, abre SILVER em vez de GOLD.

### 4. Dinheiro real fora da loja

| Item | Onde | Nesta versão | |
|---|---|---|---|
| `IAP_TECH_POINT1-3` | `Player::getIAPTechPoint`; preparação ("GET MORE") | sem produtos do Google Play, não há preço para mostrar; o "+3" (vídeo, já sem vídeo) e o ouro continuam (G9.4b); a tela exata do "GET MORE" não foi vista (ND) | C/ND |
| Fast track | `Game::setUpFastTrack`, `IAP_FAST_TRACK` | aparece como oferta? não visto (ND) | C/ND |
| Restaurar compras | `GameOptionsList::addRestorePurchasesButton` → `AndroidOSPluginStore::restorePurchases` → Java | botão nas Opções; o JNI falso não responde (I: nada acontece) | C/I |
| Pacotes de SPECIAL OFFERS | `TopLayerCW::onBuySpecialOffer` | não aparecem sem produtos (M) | M |
| Oferta ao abrir | `checkForAdPopUp` | bloqueada (G9.4a, G9.1c) | M |

### 5. Esforço e risco: B × A isolada

- **A** (feita): uma chamada no JNI falso; fiel ao original sem cobrança; **não muda a tela** (o original também trava).
- **A2**: uma linha; tira a trava (aba vazia na hora); pequena adaptação; risco baixo.
- **B**:
  - três ou quatro ganchos (aba, `StorePanel` ×2, talvez o botão);
  - mexe na montagem da barra de abas;
  - o que acontece com a categoria 4 inexistente é ND;
  - precisa de testes de "sem ouro suficiente" e da preparação;
  - risco médio.
- B só compensa se você quiser que a aba suma de vez. Para tirar a trava, A2 basta.

---

# Acréscimo de 2026-12-07 — Opção B, passo 1: leitura e plano (nada implementado)

Decisão do usuário: seguir a B (remover a aba GOLD e o "+" do ouro), em passos pequenos, a partir da `g91b`. A `g92`
não é base; a A2 só entra se a B precisar.

## 1. O que cada ponto faz hoje e sem a aba 4

**"+" da barra do topo — `TopMenuBar::onAddCurrency` (0xfded30) (C).**
- Categoria = 4 (GOLD), ou 5 (SILVER) se o botão tocado for o de `TopMenuBar+0x640`.
- Com a loja já aberta: se a aba atual é a pedida, fecha a loja; senão troca de aba (slot 0x8f0).
- Com a loja fechada: `new StorePanel(categoria)`.
- Há dois "+" no código, ouro e prata; na tela só aparece o do ouro (M).
- **Sem a aba 4:** pediria uma aba inexistente (ND). Precisa ser escondido.

**Falta de ouro — `Game::cantAfford` (0x132c790) + `Game::cantAffordAction` (0x132db60) (C).** O jogo já tem mensagem
própria, numa janela de confirmação (`ConfirmWindowCW`):
- Título: texto 1576 "Not Enough Resources!".
- Ouro: texto 1822 "Get more gold!", botão 1577 "Get [ouro]". Ao confirmar, `cantAffordAction` abre
  `StorePanel(4, true)`, ou seja a aba GOLD.
- Prata: texto 1823 "Instantly get [prata] [[3]]!". Ao confirmar, gasta ouro para comprar a prata que falta
  (`GameCurrency::spend`). Nada de dinheiro real.
- Existe também o texto 1088 "You can't afford it." em outro ramo da mesma função; a condição desse ramo não foi lida
  (ND).
- **Sem a aba 4:** o botão "Get [ouro]" abriria uma aba inexistente (ND).

**Preparação da batalha — `ChooseHeroClassWindow::onGoldStore` (0x1002ce0) (C).**
- Troca a lista interna da preparação (`+0xf38`) para a categoria 4 dessa lista, não da loja.
- Pela captura da preparação (botão dourado "1 → +2 tech points"), é a troca de ouro do jogo por tech points (I forte).
- **Não é a aba GOLD da loja nem dinheiro real.** Não precisa mudar.

## 2. O botão "+"

- Fica no `TopMenuBar`, a barra do topo que aparece no Hub, no mapa da campanha e na loja (M: capturas).
- Prata: `TopMenuBar+0x640` (C, comparação em `onAddCurrency`).
- Ouro: muito provavelmente `TopMenuBar+0x638` (I: criado logo antes, do mesmo jeito; a confirmar no passo 2 pelo log).
- Esconder: ao montar a barra, ou na primeira atualização dela, chamar `DisplayObject::setVisibility(false)` no botão
  `+0x638`. Escondido, ele não recebe toque (I, a confirmar na janela). É uma barra só; não há outra tela com esse botão
  (C: um único `onAddCurrency`).

## 3. Destino da falta de ouro (proposta)

Mandar para SILVER não faz sentido: prata não compra o que custa ouro. As opções coerentes:
- **(a) Recomendada:** manter a janela do próprio jogo ("Not Enough Resources!"), mas o botão de confirmar só fecha a
  janela, sem abrir loja. Gancho: em `cantAffordAction`, no ramo do ouro, não criar o `StorePanel(4)`. O ramo da prata
  continua igual.
  - O texto "Get more gold!" e o botão "Get [ouro]" ficariam enganosos. Trocá-los, por exemplo pelo texto do próprio
    jogo "You can't afford it.", é decisão sua (troca de texto, como a G9.4b).
- (b) Usar o ramo do jogo que mostra só "You can't afford it." Exige ler a condição desse ramo (ND); é o mais limpo se
  for simples.
- (c) Abrir WAR SHOP ou BATTLE PACKS: não resolve a falta de ouro. Não recomendo.

## 4. Dinheiro real fora da loja (não mexer sem decisão)

| Item | Onde | Hoje, sem Google Play | Proposta |
|---|---|---|---|
| Tech points pagos (`IAP_TECH_POINT1-3`) | `Player::getIAPTechPoint`; lista da preparação ("GET MORE") | sem preço do Google Play; na preparação aparecem o "+3" (grátis, 1 por batalha) e "1 ouro → +2" (I: os pagos não aparecem sem produto) | deixar; conferir na janela no passo 2 |
| Fast track (`IAP_FAST_TRACK`) | `Game::setUpFastTrack`, cartas de "fast track" | não visto em tela (ND) | deixar; procurar na regressão final |
| Restaurar compras | Opções, `GameOptionsList::addRestorePurchasesButton` → Java | o JNI falso não responde: nada acontece ou fica esperando (I) | decidir: deixar, ou esconder depois |

## 5. Plano do passo 2 (após o aceite)

1. `build/g92b.exe` a partir da `g91b`, chave `hide_gold_tab` em `run/startup.ini` (padrão `on`, arquivo só se você
   mudar).
2. Ganchos, só na memória e conferidos antes:
   - **(i)** `CWStoreList` slot 0x888 (`addCategory`): pular índice 4.
   - **(ii)** `StorePanel::StorePanel` e `StorePanel::selectCategoryId`: se pedirem 4, usar 0 (WAR SHOP). É uma rede
     de segurança caso algo ainda peça a aba 4.
   - **(iii)** Esconder o "+" do ouro (`TopMenuBar+0x638`, confirmado antes pelo log).
   - **(iv)** Falta de ouro conforme a opção escolhida no §3.
3. Testes:
   - loja sem GOLD e barra de abas;
   - cada aba restante;
   - falta de ouro;
   - preparação;
   - "+" escondido;
   - Free Silver e compras com ouro e prata do jogo;
   - log sem compra, vídeo ou anúncio;
   - presente e Esc na pausa;
   - hashes dos arquivos protegidos.

---

# Acréscimo de 2026-12-07 — Aba SPECIAL OFFERS (índice 2): leitura (nada implementado)

## 1. O que mostra hoje e o que segura o "LOADING…"

**Correção do que eu tinha dito ("~3 s"):**
- O "LOADING…" de SPECIAL OFFERS **não sai sozinho**.
- Na `g92b`, a captura 6 s depois do toque ainda mostrava "LOADING…" (M, `R1-special`). Ele só saiu com o toque
  seguinte, na aba BATTLE PACKS (M, `R1-packs`). Na `g91b` foi igual: o toque em GOLD durante o carregamento de SPECIAL
  OFFERS só fechou o "LOADING…" (M, G1).
- Os "3 s" que eu tinha anotado eram o intervalo até o meu toque seguinte, não um tempo do jogo.

**Por quê (C, `CWStoreList::onCategorySelect` 0x1307360):**
- Ao entrar numa aba de dinheiro real (2 ou 4, `isSelectedOnIAPCategory`) com a lista de produtos vazia, o jogo chama
  `Store::obj->requestProducts()` e abre o aviso "loading" (`OriginApplication::openAlert("loading", 3)`, 0x13079ea–
  0x1307a26).
- Esse aviso só fecha com:
  - um evento de loja 0x4cf–0x4d5 (`onStoreEvent`), que sem Google Play não vem; ou
  - um toque, que fecha o aviso (M).
- É o mesmo mecanismo da aba GOLD.

**Conteúdo:** depois do "LOADING…", só aparece "Free Silver" (M). No log, a aba monta o item 11941 `silverAd` ("Free
Silver"); o 11940 `goldAd` já está bloqueado pela G9.4a (M, `run-R1.log` 31,6 s). Os pacotes pagos (starter, officer,
armor, booster…) dependem dos produtos do Google Play e não aparecem (C/M).

**Dá para encurtar sem mexer em dinheiro real?** Sim, por duas vias:
- **A2:** responder "carregou, sem produtos" ao pedido (evento 0x4cf, que fecha o aviso; C);
- **ou** não abrir o aviso quando não há produtos (desvio em `onCategorySelect`).

Nenhuma das duas mexe em compra.

## 2. "Free Silver" em outro lugar

- Sim: a aba SILVER tem o mesmo "Free Silver" (200 de prata, ícone de presente) e ele funciona (M, `R1-silver`,
  `R1-freesilver`: 1789 → 1989).
- É o mesmo item de anúncio (`silverAd`); o intervalo de uso é o do jogo, um só (I).
- **Se a aba SPECIAL OFFERS sumir, não se perde o Free Silver.**

## 3. Abertura padrão e quem pede a aba 2

- O carrinho abre a loja em WAR SHOP (M, `R1-store`). Não abre em SPECIAL OFFERS.
- Pedem a aba 2 (C, chamadas a `StorePanel(2, …)`):
  - `TopMenuBar::onBuyNewCards` (2 ou 3, conforme o caso);
  - `TopLayerCW::onBuySpecialOffer` (2 ou 3).
- Onde esses botões aparecem na tela não foi visto (ND). Pelo nome: comprar cartas novas e a oferta especial do topo,
  que é a oferta ao abrir, já bloqueada.

## 4. Opções

| Opção | O que muda | Esforço | Risco |
|---|---|---|---|
| (i) deixar como está | "LOADING…" até o toque seguinte; depois só "Free Silver" | nenhum | nenhum; a aba parece travada |
| (ii) encurtar o "LOADING…" | A2 (resposta "sem produtos") ou não abrir o aviso sem produtos; a aba mostra "Free Silver" na hora | pequeno (1 ponto) | baixo; A2 vale também para outros pedidos de produtos (GOLD já não existe; TECH POINTS não mostrou "LOADING…", M) |
| **(iii) remover a aba** | reusar os ganchos da G9.2b: pular o índice 2 e mandar pedidos da aba 2 para BATTLE PACKS (3), que é a aba de pacotes e onde esses botões já mandam no outro caso. Free Silver fica na aba SILVER | pequeno (mais um índice nos ganchos que já existem) | baixo-médio; conferir as telas que pedem a aba 2 (ND) |
| (iv) (iii) + manter a chave | como (iii), governado pela mesma chave `hide_gold_tab` ou por uma chave nova `hide_special_offers` | pequeno | baixo |

**Recomendação: (iii)**, com o pedido da aba 2 indo para BATTLE PACKS:
- a aba não tem nada sem dinheiro real além de um Free Silver que já existe em SILVER;
- tirá-la resolve o "LOADING…" sem tocar na loja de produtos.

A chave fica a seu critério:
- a mesma `hide_gold_tab`, renomeada para algo como `hide_real_money_tabs`; ou
- uma chave nova.
