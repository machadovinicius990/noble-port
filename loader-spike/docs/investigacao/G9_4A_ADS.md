# G9.4a — Anúncios em vídeo removidos

Data: 2026-12-06. Responsável: Claude (Opus 5.5). Plano aprovado pelo usuário (`G9_DECISIONS.md`, G9.4). Entregue
para aceite. Sem commit, push ou upload. Testes só em cópias do perfil (`logs/g9/g94/run-copy-A/B/C`).

## 1. O que mudou

Build nova `build/g94.exe` = `g1011` + `-DG94` (`src/g94.cpp` novo; `src/loader.cpp` +3 linhas; `build.sh` +5 linhas;
diff só com acréscimos, `logs/g9/g94/G9_4A.diff`). Tudo na memória; a biblioteca não é alterada.

| Mudança | Onde | Evidência |
|---|---|---|
| Vídeo vira "concluído" sem vídeo | `AdsPluginIronSource::showRewardedVideo` (vtable 0x153a270, slot 0x2c0): em vez de pedir o vídeo ao Java, chama a conclusão original `IAds::onRewardedVideoAdComplete(1, "", nome do local)` | C |
| Oferta ao abrir ("FREE SUPPLIES") não aparece | `IAds::canView` (slot 0x2e8) responde falso **só** para `"adCrate"` chamado de dentro de `TopLayerCW::checkForAdPopUp` (0x11d3360–0x11d7930; chamada em 0x11d3b43). Os outros avisos dessa função e as outras chamadas de `canView` não mudam | C |
| "Free Gold" escondido, sem ouro | `CWStoreList::addListItem(int, string)` (vtable 0x16c4050, slot 0x8e0) não roda para o item 11940 `goldAd`; os dois chamadores (`CWStoreList::refresh` 0x12f5fcb e 0x12f7665) não usam o retorno | C |
| Textos | **não trocados**: tabela no §4 para sua revisão | — |

Cada ponteiro trocado é conferido antes; se não bater, a troca não é feita e o log diz `NOT installed`.

## 2. Reentrada (leitura antes de editar)

- A conclusão não chama a tela na hora: `onRewardedVideoAdComplete` só põe um `DataEvent` (tipo 0) na fila de
  `Ads::obj`, sob trava; `IAds::onUpdate` despacha a fila num quadro seguinte (C, ARM64 `IAds::onUpdate`). Portanto a
  resposta imediata dentro de `showRewardedVideo` não reentra no botão que pediu o vídeo.
- As telas registram a escuta da conclusão **antes** de chamar `showRewardedVideo` (C: `TopMenuBar::onWatchDoubleSilver`,
  `ConfirmWindowCW::onAd`), então o evento enfileirado sempre encontra o ouvinte.
- O tempo-limite de 10 s do original (`onRewardedVideoTimeOut`) não é mais agendado (quem agendava era a função
  substituída), então não aparece mais "Error! / The connection timed out.".
- Em janela: nenhum travamento, nenhuma recompensa duplicada (uma por clique em todas as telas testadas).

## 3. Testes em janela

Três execuções, todas com saída 0, janela em primeiro plano, entrada simulada pelo sistema operacional:

| Execução | Build | Resultado |
|---|---|---|
| A (cópia do perfil real) | `g94` `2ce1f6d8…` (preservada como `build/g94-runA-2ce1f6d8.exe`) | Hub sem oferta; loja; vídeos; batalha natural vencida; 465 s |
| B (cópia nova) | `g94` final `f8f0288e…` (só o registro da oferta reduzido) | 3/3 trocas instaladas; Hub sem oferta; log com 1 linha da oferta |
| C, controle (cópia nova) | `g1011` anterior | **A oferta FREE SUPPLIES aparece** na mesma situação (`shots/C-hub.png`) |

| Tela | 1º uso | 2º uso seguido | Captura |
|---|---|---|---|
| Oferta ao abrir | não aparece (A, B); aparece no controle (C) | — | `A-hub1`, `B-hub`, `C-hub` |
| Prata grátis (loja, SILVER/SPECIAL OFFERS) | 1789 → 1989, cartão de recompensa do jogo, sem vídeo | **bloqueado pelo jogo**: "AVAILABLE IN 19m", sem botão; clique não faz nada (0 vídeos novos) | `A-fsilver3`, `A-silver3`, `A-fsilver4` |
| Reciclar loja de guerra | itens trocados | **trocados de novo**: o jogo não tem intervalo próprio (§5) | `A-recycle1`, `A-recycle2` |
| Tech points (preparação da batalha, "+3") | 3 → 6 | **6 → 9**, acima do máximo 3: sem intervalo no jogo (§5) | `A-tech1`, `A-tech2` |
| "Free Gold" (aba GOLD/SPECIAL OFFERS) | não criado (log `goldAd ... not added`) | — | `A-gold1`, `A-offers` |
| Dobrar prata (barra do topo), dobrar recompensas (vitória/fim de mapa), confirmação genérica `goldAd/silver` | **não exercitados**: não apareceram nesta cópia (a vitória intermediária da campanha não oferece dobrar) | — | `A-vic2` |

Log: 5 vídeos atendidos (`WarShop` ×2, `Silver` ×1, `TechPoints` ×2); **0** `JNI call` de vídeo ou de compra
(`showRewardedVideo`, `makePurchase`). As chamadas que o jogo já fazia ao abrir seguem iguais (`FMIronsource.init`,
`isRewardedVideoAvailable` → false, `requestProducts`). A aba GOLD continua em "Loading…" (produtos pagos sem
resposta; assunto da G9.2).

## 4. Tabela de textos para revisão (nada trocado ainda)

| Id | Texto original | Onde aparece | Proposta |
|---|---|---|---|
| 913 | Make any purchase to disable all involuntary ads! | aba GOLD da loja (visto, `A-gold1`); janela de compra `IAPConfirmWindow::onOpened` | **esconder** (texto vazio), decisão 4 |
| 1826 | Watch a video ad to recycle war shop | loja de guerra, abaixo do ícone de filme (visto, `A-store1`) | "Click to recycle the war shop" |
| 1680 | Watch an ad to double your Silver? | `IAPConfirmWindow` (não visto nesta cópia) | "Double your Silver?" |
| 1681 | Watch an ad to triple your Silver? | idem (sem chamada direta; I) | "Triple your Silver?" |
| 1682 | Watch an ad to quadruple your Silver? | idem (I) | "Quadruple your Silver?" |
| 1683 | Watch an ad to increase your Silver? | `IAPConfirmWindow` | "Increase your Silver?" |
| 578 | Watch | **não encontrado em uso**: só aparece no registro de textos (`Text::initializeOriginEnglishStrings_v9`); nenhuma tela testada mostrou "Watch" (os botões usam o ícone de filme) | "Collect" (só tem efeito se algum lugar usar) |
| 1028 | Double this reward! | idem, sem uso encontrado (só registro) | sem troca |
| 1030 | No ad required! | idem, sem uso encontrado | sem troca |

O ícone de filme dos botões (loja, preparação, loja de guerra) é imagem e não muda nesta etapa; dá para trocar
depois, se você quiser.

## 5. Para sua decisão

1. **Reciclar a loja de guerra e tech points ficaram ilimitados.** O jogo não tem intervalo próprio para esses dois
   (no celular o limite era a disponibilidade do vídeo e o teto diário da rede de anúncios, fora do jogo). Tech points
   passam do máximo (9/3). Opções: (a) aceitar; (b) limite do carregador (por exemplo, 1 por partida/batalha ou um
   intervalo fixo); (c) esconder esses dois botões.
2. Aprovar ou ajustar a tabela do §4 antes da troca.
3. A oferta ao abrir: também existe o anúncio por imagem ao iniciar (`IAds::enableBootUpAd`) e uma janela de oferta
   especial a cada 6 h (`"specialBootUp"`, também em `checkForAdPopUp`). Esta não é de vídeo e ficou como está (é a
   loja de dinheiro real, G9.2).

## 6. Integridade

Perfil real (`data.fm` `f4d06867…`), biblioteca, APKs e `run/*.ini` iguais antes e depois; executáveis anteriores
iguais. Hashes em `G9_4A_HASHES.sha256`. Nenhuma compra, nenhum ouro gasto, nenhum envio para fora. Sem commit/push.
