# G9.2c — Aba SPECIAL OFFERS removida (opção iii)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Decisão do usuário em `G9_DECISIONS.md` (opção iii, chave única
`hide_real_money_tabs`, sem alias). Entregue para aceite. Sem commit, push ou upload.
**Todos os testes foram sem rede e sem Google Play**, só em cópias do perfil (`logs/g9/g92c/run-copy-T*`).
**M** = medido em janela/log; **C** = lido no código.

## 1. Leitura antes de compilar: quem pede a aba 2

| Ponto | Onde aparece | O que acontece | Botão sem função? |
|---|---|---|---|
| `TopMenuBar::onBuyNewCards` (0xfdeea0) | é o **carrinho** do topo (botão `TopMenuBar+0x5f0`, ícone `icon_shop`; C, construtor 0xfda1xx–0xfda2c2) | escolhe a aba de abertura: tutorial 181 → 0; tutorial 182 → 3; tutorial 99 → **2**; oferta paga pendente (`Player::hasSpecialOffer` e `showedSpecialOffers == 0`) → **2**; senão WAR SHOP se a loja de guerra renovou, senão `STARTING_STORE_TAB` (padrão **3**, BATTLE PACKS). Com a loja aberta, o carrinho fecha a loja ou vai para essa aba | não: o carrinho continua funcionando; só a aba 2 vira 3 (C) |
| `TopLayerCW::onBuySpecialOffer` (0x11d7930) | botão de compra da janela de oferta paga `IAPConfirmWindow` (ligado em `TopLayerCW::checkForAdPopUp`, 0x11d38cd) | abre a loja na aba 2 ou 3, conforme o produto | não: a janela só existe com produto pago vindo do Google Play, que aqui não vem (C) |

Conclusão: nenhum botão visível ficaria sem função; não foi preciso esconder nada além da aba.

**Correção da leitura anterior (M+C):** a loja **não** abre sempre em WAR SHOP. O padrão do jogo é BATTLE PACKS (3);
abre em WAR SHOP quando a loja de guerra acabou de renovar. Na janela: 1ª abertura WAR SHOP (renovação), 2ª abertura
BATTLE PACKS (`T2-store`, `T2-reopen`). É o comportamento original, igual na G9.2b; não foi alterado.

## 2. O que mudou

Build nova `build/g92c.exe` `f68800cc05c46cb599161242a34c3f1a51230bfd440ecd7709226812bed31b98` = `g92b` + `-DG92C`.
Diff `logs/g9/g92c/G9_2C.diff`: só acréscimos (0 linhas removidas), em `src/g92b.cpp` (sob `#ifdef G92C`) e
`build.sh` (alvo `OUT=g92c`). Sem `G92C`, o `g92b.cpp` pré-processado é idêntico ao de antes (conferido); a
`g92b.exe` não mudou.

| Parte | Ponto | Efeito |
|---|---|---|
| Chave | `run/startup.ini`, `[startup]`, `hide_real_money_tabs = on/off` (padrão on; arquivo não criado) | governa GOLD, SPECIAL OFFERS, "+" do ouro e falta de ouro; `hide_gold_tab` não é mais lida nesta build |
| Aba | `CWStoreList::addCategory` (mesmo gancho da G9.2b) | aba 2 não é criada |
| Pedidos | `StorePanel` (construtor) e `selectCategoryId` (mesmos ganchos) | pedido da aba 2 → 3 (BATTLE PACKS) |
| Selo | `CWStoreList::onUpdate` 0x12f3cb9: `call hasSpecialOffer` → `jmp 0x12f3ce2` (5 bytes, conferidos antes) | pula o selo da aba 2 (`+0x838`), que só existe se a aba for criada |

O selo foi achado em janela: a primeira build (`g92c-run1-crash-eec5aa49.exe`, preservada) travou ao abrir a loja,
`CWStoreList::onUpdate+0x57`, leitura de endereço 0 (`run-T1.log`). `+0x838` é lido só em `onUpdate` (C). A remoção
da aba só liga se esse desvio foi aplicado; se os bytes diferirem, a aba fica (registrado no log).

## 3. Testes (cópias T2 com a chave padrão on, T3 com off; saída 0 nas duas)

| Caso | Resultado | Captura |
|---|---|---|
| Loja | 4 abas centralizadas: WAR SHOP, AMMO, BATTLE PACKS, SILVER | `T2-store` |
| Cada aba | responde, sem "LOADING…" | `T2-ammo`, `-packs`, `-silver`, `-war` |
| Free Silver (aba SILVER) | 1789 → 1989 | `T2-freesilver2` |
| Abertura padrão | WAR SHOP na 1ª (renovação), BATTLE PACKS na 2ª: padrão do jogo (§1) | `T2-store`, `T2-reopen` |
| Carrinho com a loja aberta na aba padrão | fecha a loja (original) | `T2-carttoggle` |
| Os dois pontos que pediam a aba 2 | não alcançáveis aqui: dica 99 do tutorial não ativa e nenhuma oferta paga sem Google Play; o desvio 2 → 3 não disparou (log) | — |
| Falta de ouro (Handful of Silver por 50 com 22) | "YOU CAN'T AFFORD IT." do jogo | `T2-nogold` |
| "+" do ouro | escondido; toque ignorado (log) | `T2-plustap` |
| Compra com ouro (HE por 5) | ouro 27 → 22, HE 40 → 75 | `T2-buyhe2` |
| Preparação: 1 ouro → +2 | ouro 22 → 21, tech points 3 → 5 | `T2-prep`, `-prepgold` |
| Presente na loja | sim (loja de guerra, Free Supplies, Free Silver) | `T2-store`, `-packs`, `-silver` |
| Esc na pausa | abre e retoma | `T2-esc1`, `-esc2` |
| Chave off | 6 abas, "+" do ouro, SPECIAL OFFERS com "LOADING…" até um toque (como hoje); log "hide_real_money_tabs = off" | `T3-store`, `T3-special`, `T3-nogold` |
| Compra, vídeo ou anúncio | nenhuma chamada (M, `run-T2.log`: só consultas de método na abertura) | — |

**Não demonstrado em janela:** o redirecionamento 2 → 3 agindo (os dois pontos não ocorrem sem Google Play; é o mesmo
gancho que trata a aba 4 na G9.2b); a janela "Get more gold!" com a chave off nesta sessão (o toque fechou o
"LOADING…"; com off nada é instalado, e a G9.2b já a mostrou).

## 4. Integridade

Perfil real (`data.fm` `f4d06867…`), `run/*.ini`, biblioteca, 9 APKs e executáveis anteriores iguais antes e depois
(`logs/g9/g92c/PROTECTED_BEFORE.txt` / `_AFTER.txt`; diferença só as duas `g92c` novas). `run/startup.ini` não foi
criado. Hashes em `G9_2C_HASHES.sha256`. Sem compra, sem anúncio, sem rede. Sem commit/push.
