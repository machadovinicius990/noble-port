# G9.2b — Aba GOLD e "+" do ouro removidos (opção B)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Plano aprovado (`G9_2_GOLD_READING.md`, passo 1). Falta de ouro: opção
(b), o caminho do próprio jogo. Entregue para aceite, sem aceite. Sem commit, push ou upload. **Testes sem rede e sem
Google Play**, em cópias do perfil (`logs/g9/g92b/run-copy-*`).

## 1. Leitura antes de implementar: caminho "You can't afford it." (C)

- `Game::cantAfford` (0x132c790) só mostra a janela do ouro ("Not Enough Resources! / Get more gold!" → loja GOLD)
  quando:
  - falta ouro (`jle` em 0x132c8e0); e
  - não vale ao mesmo tempo `Game::environment != 0` e a outra flag de 0x16e25e8. É o que acontece em batalha.
- Fora disso, a função segue para o caso da prata (oferta de gastar ouro para completar a prata). Se não falta prata,
  segue para o caminho genérico: texto 1088 "You can't afford it." mais um som (0x132cca4).
- **(b) é viável e segura:** trocar o `jle` de 0x132c8e0 por desvio direto (6 bytes conferidos) faz o jogo pular só a
  janela do ouro e usar o próprio caminho genérico. O caso da prata é o mesmo código, que não muda. Nenhum texto trocado.

## 2. O que mudou

Build nova `build/g92b.exe` `417559a1cb84f244f0e37dd0cfa32eefc65e1526e66497baf3ef1e1989bee625` = `g91b` + `-DG92B`.
Diff `logs/g9/g92b/G9_2B.diff` (só acréscimos):
- `src/g92b.cpp` (novo);
- `src/loader.cpp` (+3 linhas);
- `src/g91.cpp`: acessor do caminho do `startup.ini`, sob `G92B`;
- `build.sh`.

Chave: `run/startup.ini`, `[startup]`, `hide_gold_tab = on/off`, padrão `on`. O arquivo não foi criado. Com `off`, nada
é trocado.

| Parte | Ponto | Efeito |
|---|---|---|
| 1 | `CWStoreList::addCategory` (entrada 0x16c48e8, só da loja; a lista da preparação, `CWTechList`, tem a sua e não muda) | aba 4 (GOLD) não é criada |
| 2 | `StorePanel` (construtor, slot de importação 0x16ef220) e `StorePanel::selectCategoryId` (0x16b5b60) | pedido da aba 4 → 0 (WAR SHOP) |
| 3 | `TopMenuBar::onUpdate` (0x15f2460) | esconde o "+" do ouro (filho `+0x960` da caixa do ouro) |
| 4 | `TopMenuBar::onAddCurrency` (0x15f2490) | toque na caixa do ouro ignorado (a da prata segue igual) |
| 5 | `Game::cantAfford` 0x132c8e0 | falta de ouro → "You can't afford it." do jogo |

**Confirmação do `+0x638` pelo log (M, abertura C1, com o "+" ainda visível pela chave de teste
`NOBLEMEN_G92B_NO_HIDE=1`):**
- toque no "+" → `sender = +0x638 (gold)`;
- `+0x638` e `+0x640` são `CWCurrencyBox`, as caixas inteiras de ouro e prata (ícone, valor e "+").

Por isso não escondo a caixa (o valor do ouro sumiria), só o "+" dentro dela: o filho `+0x960`, um `LabelButton`
(M, log; C, construtor `CWCurrencyBox` 0xfd9255). O toque na caixa do ouro é ignorado no tratador. O executável dessa
abertura foi recompilado depois (só o modo de esconder mudou); o log C1 vale como confirmação do `+0x638`.

## 3. Testes (abertura R1, chave padrão `on`; abertura O1, `off`)

| Caso | Resultado | Captura |
|---|---|---|
| "+" do ouro no Hub | sumiu; o valor 27 continua | `R1-hub` |
| Toque onde ficava o "+" | ignorado (log: "tap on the gold box ignored"); nada abre | `R1-plustap` |
| Loja | sem GOLD; 5 abas centralizadas | `R1-store` |
| WAR SHOP, AMMO, SPECIAL OFFERS, BATTLE PACKS, SILVER | respondem (SPECIAL OFFERS com o "LOADING…" de ~3 s de antes) | `R1-store`, `-ammo`, `-special`, `-packs`, `-silver` |
| Falta de ouro (Handful of Silver por 50 com 27 de ouro) | aviso do jogo "YOU CAN'T AFFORD IT."; nenhuma janela, nenhuma loja | `R1-nogold1`, `-nogold2` |
| Compra com ouro do jogo (HE por 5) | ouro 27 → 22, HE 40 → 75 | `R1-buyhe` |
| Free Silver | prata 1789 → 1989 | `R1-freesilver` |
| Preparação: 1 ouro → +2 tech points | ouro 22 → 21, tech points 3 → 5 | `R1-prep`, `-prepgold` |
| Tech points pagos ("GET MORE") | aba TECH POINTS só com "+3" (presente) e "1 ouro → +2"; nenhum pacote pago | `R1-getmore` |
| "+" no Armory e no mapa da campanha | sem "+" | `R1-armory`, `R1-map` |
| Presente na loja | sim | `R1-store` |
| Esc na pausa | abre e retoma | `R1-esc1`, `-esc2` |
| Chave `off` | GOLD e "+" de volta; falta de ouro abre "Not Enough Resources! / Get more gold! / Get [ouro]" como hoje | `O1-store`, `O1-nogold` |
| Chamadas de compra, vídeo ou anúncio | nenhuma (M, `run-R1.log`) | — |

**Não demonstrado em janela:** compra com prata e falta de prata (completar com ouro). Não achei, nesta cópia, item
cobrado em prata sem gastar recursos (Armory, Barracks e Battle Cards não mostraram preço em prata). O código desse caso
não foi alterado (C: o desvio trocado é só o do ouro, antes do ramo da prata).

**Anotado para a regressão final (não mexido):**
- restaurar compras;
- fast track;
- o texto "Watch a video ad to instantly get +3" da aba TECH POINTS, que ainda fala de vídeo;
- compra e falta de prata.

## 4. Integridade

Perfil real (`data.fm` `f4d06867…`), biblioteca, os 9 APKs, `run/*.ini` e executáveis anteriores iguais antes e depois
(`logs/g9/g92b/PROTECTED_*.txt`, `before/EXE_BEFORE.sha256`). `run/startup.ini` não criado. Hashes em
`G9_2B_HASHES.sha256`. Sem commit, push ou upload.
