# G12.0 — Levantamento da Campanha e dos Saves (Somente Leitura e Medição)

**Data:** 2026-12-13  
**Base avaliada:** `build/g111d.exe` (final aprovada, SHA-256 `2a4ec9c71a09cbb4f0ae027cae701da417191186da1369df9e3550d2742b2b2f`).  
**Código alterado:** **nenhum.** **Build nova:** **nenhuma.**  
**Legenda:** `C` = confirmado em disassembly, log, captura ou teste controlado; `I` = inferência fundamentada; `ND` = não determinado em execução nesta rodada.

---

## 1. Ciclo da Campanha no PC — O que já funciona vs. o que depende de toque / pode travar

### 1.1. Fluxo verificado em cópia isolada (`1920×1080`, `--audio-null`, sem rede, sem Google Play)
Testes executados sobre cópias isoladas de `run/data/internal/data.fm` (`13.196` bytes) + cópias de `controls.ini`/`startup.ini` em `logs/g12/g12_0/`:

| Etapa do ciclo | Status | Evidência (`C`/`I`/`ND`) | Dependência de toque / observações PC |
|---|---|---|---|
| **Hub (tela principal)** | **Funciona** | `C` (`C1_cycle`, `C4_flow`, `exit=0`, `astc_failures=0`, `shaders failed=0`, `unimplemented: (none)`) | Navegação por clique de mouse (botões laterais `CAMPAIGN`, `ARMY`, `WAR SHOP`, `OPTIONS`). |
| **Seleção de Mapa (`MapSelectScreen`)** | **Funciona** | `C` (`MapSelectScreen` `0xf71ab0`, `onMapSelect` `0xf78c10`, `onDifficultySelect` `0xf79cf0`, `onPlay` `0xf78c90`) | Seleção de mapa e dificuldade por clique; **timer de espera entre campanhas** (`Player::getCampaignWaitTimeRemaining` `0xf20240`) existe no motor (`C`). |
| **Mapa Estratégico (`WorldMapScreen` / `WorldMapEnvironment`)** | **Funciona parcialmente** | `C` (`C4_flow`: clique `(91,264)` entrou; arrasto `15:960,540→600,540` moveu o mapa; `WorldMapEnvironment::onInput` `0x107bc00`) | **Pinch-to-zoom de 2 dedos** (`0x107c3f6: cmpl $0x2, %ecx`) não existe no mouse de PC (`C`); rolagem/zoom pela roda do mouse e pan por `WASD` **não** estão ligados no mapa estratégico (`C`). |
| **Mover exércitos / emitir ordens no mapa** | **Funciona por clique** | `C` (`WorldMapEnvironment::confirmMove` `0x1082a30`, `confirmAttack` `0x1082be0`, `confirmCapture` `0x1083340`, `confirmHeal/Supply/Overwatch/TierUpgrade`, `isDoubleTapCommand` `0x12c3de0`) | Todas as ações têm botões de confirmação por clique; alguns comandos usam **duplo clique/toque** (`isDoubleTapCommand` `0x12c3de0`, `C`), que funciona com clique duplo do mouse mas não tem atalho de teclado nem botão direito. |
| **Fim de turno (`WorldMapScreen::onEndTurn` `0x12c24c0`)** | **Funciona** | `C` (estático: `WorldMap::endTurn` `0xf6dd00` → `startTurn` `0xf6dd70` → `turnEndedFor`/`turnStartedFor`); `ND` (transição completa de turno da IA não percorrida no script `C4_flow` porque o clique `(1640,956)` na cópia atual de `13.196` bytes não entrou na batalha) | Sem dependência de rede ou Google Play (`C`). |
| **Batalha e volta ao mapa (`RETREAT` / `VictoryWindow` / `DefeatWindow`)** | **Funciona** | `C` (batalha validada em G11.1/G11.1d a 60 FPS; `RETREAT` validado em G9.8; `VictoryWindow::onAdForRewards` `0x12f1ad0` já convertido em conclusão imediata pela G9.4a `src/g94.cpp`) | **Ponto de atenção:** `VictoryWindow` e `MapDefeatWindow` (`onReinforce` `0x118c6b0`) podem oferecer botões ligados a ouro/anúncio; na G9.4a o vídeo recompensado já completa sem rede, mas ofertas de IAP (`CWStoreList`) seguem inativas offline (`C`). |
| **Subir de nível / upgrades (`UnitUpgradePanel`, `MultiUpgradeWindow`, `UpgradeCard`)** | `ND` em execução nesta rodada / **viável** (`I`) | `C` (estático: `Player::levelUpGlobalCardRank` `0xf23ce0`, `Game::upgradeUnitData` `0x132c400`, `UnitUpgradePanel` 28 símbolos; G10.4c Parte 0 já capturou War Shop e Detalhe de Carta em 16:9/16:10/21:9 sem quebra) | Rolagem de listas já funciona pela roda do mouse (G9.5). |
| **Loja de tecnologia / Battle Tech (`CWTechList`, `CWStoreList`, `ChooseHeroClassWindow`)** | **Funciona offline** | `C` (`src/g94.cpp`: `Free Gold` `0x2ea4` oculto; `onAdForTech` `0x10023e0` limitado a 1×/batalha sem vídeo; `onWarShopAdRefresh` `0x130bfe0` limitado a 1×/hora sem vídeo; `IAP_*` não funcionam offline) | **Tech Points** regeneram por relógio real (`Player::techPointTimeStart` `0x16f9070`, `maxGeneratedTechPoints` `0x16f906c`, `C`). Itens de IAP de dinheiro real (`IAP_TECH_POINT1..3`, `IAP_GOLD1..6`, `IAP_STARTER_PACK`, etc.) não completam offline (`C`). |

---

## 2. Sistema de Saves (`data.fm`) — Local, Frequência, Backup e Risco de Corrupção

### 2.1. Onde e como o `data.fm` é gravado (`C`)
- **Caminho real:** `<run_dir>/internal/data.fm` (no projeto: `run/data/internal/data.fm`, tamanho atual `13.196` bytes; perfil avançado anterior tinha `27.564` bytes).
- **Caminho de gravação real no motor (`C` — confirmado em disassembly e nos logs `C1`–`C5`):**
  - O carregador não registra `AndroidOSPluginDataManager`; portanto o motor usa o caminho nativo **`Profile::saveProfile()` (`0xb70c40`) → `Profile::save()` (`0xb6fdd0`) → `DataManager::save(bool)` (`0xb67540`) → `DataManager::saveData(void*, int)` (`0xb672e0`) → `DataManager::writeFile()` (`0xb67da0`)**.
  - Sequência exata observada no log (`C1_cycle`, `t=0.9548–0.9556 s`):
    1. `fopen(".../internal/~data.fm", "wb")` — grava o buffer inteiro num arquivo temporário `~data.fm`.
    2. `fopen(".../internal/data.fm", "wb")` — **trunca e sobrescreve `data.fm` diretamente** (sem `rename`/`MoveFileEx` atômico e sem `FlushFileBuffers`).
    3. `access(".../internal/~data.fm", 0) -> 0` e **`remove(".../internal/~data.fm")`** — apaga o temporário imediatamente após concluir.
- **Frequência (`C`):**
  - Grava 1× logo no boot (`t ≈ 0,95 s`, após carregar e atualizar timers/prefs).
  - Durante a sessão, grava sob demanda via `Profile::saveProfile()` / `DataManager::saveOnInvalidation()` (`0xb6a1a0`, debounced) ao fechar Opções, terminar batalha, encerrar turno, gastar/ganhar recursos ou minimizar.
  - Pode gravar em thread em segundo plano (`DataManager::bgSaveThreadFunction` `0xb67f90`), protegida por `DataManager::threadLock` (`0x1804d08`).
- **Cópia de segurança persistente:** **NÃO EXISTE (`C`).** O `~data.fm` só vive por ~`0,8 ms` durante a gravação e é deletado em seguida. Se `data.fm` corromper após o `remove(~data.fm)`, não há `.bak` nem histórico de turnos.

### 2.2. Testes práticos de fechamento forçado e corrupção (`C` — cópias isoladas)

| Teste | Cenário simulado | Resultado medido (`C`) | Risco |
|---|---|---|---|
| **`C2_kill` / `C2b_kill`** | Fechamento forçado (`Stop-Process -Force`) no meio da sessão/batalha + reabertura | `data.fm` manteve `13.196` bytes íntegros, `~data.fm` ausente; `C2b_reopen` carregou com `exit=0` e `13.196` bytes preservados. | **Baixo** fora do instante exato da escrita (~0,8 ms). Progresso em andamento da batalha não é salvo no meio da batalha (volta ao estado pré-batalha/mapa). |
| **`C3a_missing_main`** | `data.fm` apagado, apenas `~data.fm` válido presente | `DataManager::getData()` (`0xb66e80`) detectou `data.fm` ausente, **leu `~data.fm` automaticamente** e restaurou `data.fm` com `13.196` bytes (`exit=0`). | **Mitigado** pelo motor. |
| **`C3b_trunc_main`** | `data.fm` truncado para `0` bytes + `~data.fm` válido presente (crash/disco cheio logo após `fopen("data.fm","wb")`) | `DataManager::getData()` leu `data.fm` (0 bytes), detectou falha/vazio, **caiu automaticamente para `~data.fm`** e restaurou `data.fm` com `13.196` bytes (`exit=0`). | **Mitigado** quando `~data.fm` ainda existe e `data.fm` tem 0 bytes. |
| **`C5_corrupt_half`** | **`data.fm` truncado pela metade (`6.599` bytes) SEM `~data.fm`** (corrupção em disco ou escrita parcial sem backup) | **`exit=0`, `final_size = 8.604` bytes!** O jogo **silenciosamente descartou todo o progresso do jogador** e **sobrescreveu `data.fm` com um perfil virgem em `t=0,99 s`**, sem aviso e sem backup! | **CRÍTICO (perda total e silenciosa do save).** |

### 2.3. Risco com disco cheio (`I` baseado em `C`)
- Em `DataManager::saveData` (`0xb672e0`), se o disco encher durante a gravação de `~data.fm`, `writeFile` falha; se encher durante a gravação de `data.fm` após `fopen("wb")`, `data.fm` fica truncado. Se ficar com 0 bytes e `~data.fm` sobreviver, `C3b` provou que recupera; se ficar **parcialmente escrito** e `~data.fm` for removido ou corrompido, o jogo zera silenciosamente o perfil no próximo boot (`C5_corrupt`).
- **Conclusão de Saves:** O carregador precisa de **escrita atômica (`MoveFileExA` / `ReplaceFileA`) + rotação de backups persistentes (`.bak.1`..`.bak.5` por sessão/turno) + alerta/recusa antes de sobrescrever um `data.fm` existente com um perfil virgem**.

---

## 3. Conteúdo da Campanha — Missões, Eventos e Dependências Externas

### 3.1. Estrutura e quantidade de conteúdo (`C`)
- **Estrutura:** Campanha por **mapa de regiões (`MapSelectScreen` + `WorldMap`)**, onde cada mapa é gerado proceduralmente por semente (`WorldMap::generate` `0xf67040`, `WorldMap::reseedNum` `0x1832730`) com batalhas táticas/3ª pessoa em cada território (`MapTile`).
- **Mapas da campanha (`C`):** `Player::completedMapDifficulties` (`0x1832530`, `std::vector<int>`) e `Player::completeMapOnDifficulty(int mapId, int diff, bool)` (`0xf20290`):
  - **85 mapas de campanha** (índices `0..84`). *Corrigido em 2026-12-13 (G15.0/G15.1): a versão anterior dizia 28, lendo como fim da campanha a comparação com `0x1b` (índice 27). O perfil tem 85 posições, o catálogo de 15/11 lista os IDs 0–84, e com tudo concluído a tela mostra `L.87/87` (85 + 2 batalhas de tutorial). O índice 27 é só um marco no meio, com uma recompensa especial.*
  - **3 dificuldades** por mapa, Casual, Normal e Hard, gravadas como `1..3`; `0` é mapa não concluído (*corrigido em 2026-12-13*) (valores `0..3`, confirmado em `MapSelectScreen::onDifficultySelect` `0xf79d11: cmpl $0x3, %eax`).
  - **2 modos extras integrados ao seletor:** `Skirmish` (`mapId == -1`, `MapSelectScreen::onSkirmish` `0xf793d0`, escalonamento infinito `Player::skirmishNum`) e `Survival` (`mapId == -2`, `MapSelectScreen::onSurvival` `0xf79300`, `SurvivalData`).
  - **Diário de Guerra (`War Journal`):** `NameGenerator::getWarJournalEntry(int)` (`0x103e610`) acessado via `MapSelectScreen::onJournal` (`0xf79cb0`).
  - **Eventos / objetivos de mapa (`C`):** `WorldMap::checkObjective` (`0xf6d5e0`), `getTeamHqHealth` (`0xf6f8e0`), `getTeamStarCannonPercent` (`0xf6f960`), `getPercentOwnedByTeam` (`0xf6f420`), `generateHiddenTreasures` (`0xf6bfd0`), `WorldMap::init` (`0xf64329..0xf643a3` com faixas `11, 21, 31, 41, 84`).

### 3.2. Dependências de Google Play, anúncios, compras, rede e conquistas (`C`)

| Serviço | Como aparece no código | Bloqueia a campanha offline no PC? |
|---|---|---|
| **Google Play / Conquistas** | `Achievement::initAchievements()` (`0xf8ebb0`) literalmente só chama `GameAchievement::clearAchievements()` (`C`). `GamePlayer::unlockAchievement` (`0x1104310`) grava localmente no `DataManager`. `GooglePlay` / `GameCenter` têm stubs seguros. | **NÃO bloqueia (`C`).** |
| **Firebase Cloud Save** | `Profile::saveGameToFirebase` / `loadGameFromFirebase` (`0xb764a0`/`0xb75fc0`). Opção `SAVE/LOAD: SERVER DATA` já removida do menu Opções na G9.9b (`C`). | **NÃO bloqueia (`C`).** |
| **Anúncios de vídeo (IronSource/Chartboost)** | `VictoryWindow::onAdForRewards`, `ChooseHeroClassWindow::onAdForTech`, `CWStoreList::onWarShopAdRefresh`, `adCrate`. **Todos já tratados pela G9.4a/b (`src/g94.cpp`)**: vídeo recompensado completa imediatamente sem rede, popup inicial suprimido, `Free Gold` oculto. | **NÃO bloqueia (`C`).** |
| **Compras in-app (IAP)** | `IAP_GOLD1..6`, `IAP_TECH_POINT1..3`, `IAP_STARTER_PACK`, `IAP_AMMO_PACK`, `IAP_FAST_TRACK`, etc. (`0x16fb610..0x16fb698`). | **NÃO bloqueia a progressão**, mas itens pagos da loja não podem ser comprados offline (`C`); economia F2P (timers de campanha/revive/tech points) pode desacelerar o ritmo no PC (`I`). |
| **Rede (`isNetworkAvailable`)** | Polling contínuo (`JNI isNetworkAvailable -> false`). Só bloqueia **Multiplayer (`MPServer` / `OriginPhotonListener`)** e **Leaderboard (`SURVIVAL_LEADERBOARD`)**. | **NÃO bloqueia a campanha single-player (`C`).** |
| **Timers F2P em tempo real** | `Player::getCampaignWaitTimeRemaining` (`0xf20240`, `campaignTimerStart`), `WorldMap::getReviveTimeRemaining` (`0xf6ccb0`), `techPointTimeStart`, `dailyCrateTimerStart`, `mapCrateTimerStart`. Usam `Game::getCurrentTime()` (relógio local do PC). | **Não trava, mas gera espera artificial de jogo mobile** entre campanhas / revives / Tech Points (`C`). |

---

## 4. Final da Campanha (`C`)

> **Correção de 2026-12-13:** o trecho abaixo trata o mapa 27 como o último. Ele é um marco intermediário; o último é o mapa de índice **84**, o 85º. O que muda depois do 84 não foi verificado.

- **Existe um marco final da campanha?** **SIM (`C`).**
  - Ao vencer o 28º mapa (índice `27` / `0x1b`), um marco intermediário, `WorldMap::finishMap(true, ...)` (`0xf6ce70`) chama `Player::completeMapOnDifficulty(27, diff, ...)` (`0xf20290`) e `GameGUI::showEndMapWindow` (`0x15223f0` → `MapVictoryWindow` `0xfd56e0`).
  - Em `0xf209ee..0xf20a26`, ao completar o mapa `27` pela primeira vez (`cmpl $0x1b, %r14d`), o motor entrega a recompensa especial de conclusão (`pendingCardPackTypes` item `0x2ea3` = `11939`) e verifica mapas concluídos (`0xf20a37..0xf20a5a`).
- **Pode ser alcançado offline no PC?** **SIM (`C` em código; `ND` em playthrough completo dos 85 mapas).** Não há nenhuma trava de rede, Google Play, IAP ou conquista no caminho de `WorldMap::finishMap` → `Player::completeMapOnDifficulty` → `MapVictoryWindow`. Após concluir o mapa `27`, o jogador pode continuar rejogando mapas em dificuldades maiores (`0..3`), `Skirmish` ou `Survival` (não há tela separada de créditos finais obrigatória bloqueando o jogo).

---

## 5. Lista Priorizada do que Corrigir e Proposta de Subetapas (`G12.1`, `G12.2`, …)

### 5.1. Lista priorizada

| Prioridade | Problema | Impacto | Custo | Risco |
|---|---|---|---|---|
| **P0 — Bloqueia / Perde progresso** | **Perda silenciosa de save (`data.fm`) em corrupção ou falha parcial (`C5_corrupt`):** sem escrita atômica, sem backup persistente (`.bak.1..5`) e sobrescrita silenciosa por perfil virgem em `t=0,99 s`. | Perda total de horas de campanha sem aviso nem recuperação. | **Baixo** | **Baixo** |
| **P1 — Atrapalha muito no PC** | **Mapa estratégico sem zoom de roda do mouse e sem `WASD`:** `WorldMapEnvironment::onInput` exige pinch de 2 dedos (`cmpl $0x2, %ecx`) para zoom; apenas arrasto de 1 botão funciona. | Navegação desconfortável nos 85 mapas estratégicos. | **Baixo–Médio** | **Baixo** |
| **P1 — Atrapalha muito no PC** | **Timers F2P de espera em tempo real** (`campaignTimerStart`, `reviveTime`, `techPointTimeStart`, `dailyCrate`) e **botões de IAP mortos** em lojas/telas de derrota (`MapDefeatWindow`). | Experiência mobile/F2P trava o ritmo no PC (esperas artificiais sem sentido num port offline). | **Baixo–Médio** | **Médio** (exige decisão de design do usuário sobre economia/timers) |
| **P2 — Atrapalha** | **Ausência de múltiplos slots / exportar-importar save** (hoje há apenas um `run/data/internal/data.fm`). | Impossível manter 2 campanhas ou testar sem copiar arquivos à mão. | **Baixo–Médio** | **Baixo** |
| **P2 — Atrapalha** | **Atalhos de teclado no mapa estratégico** (ex.: `Enter`/`Space` para End Turn, `Esc` para cancelar comando pendente, botão direito para cancelar seleção). | Tudo exige clicar em botões espalhados na tela. | **Baixo** | **Baixo** |
| **P3 — Cosmético** | **Textos / badges remanescentes de IAP / loja mobile** em telas da campanha (ex.: ícones de compra ou avisos de rede offline no modo Multiplayer/Leaderboard). | Poluição visual sem afetar gameplay. | **Baixo** | **Baixo** |

### 5.2. Proposta de subetapas (para decisão do usuário)

- **`G12.1` — Blindagem de Saves (`data.fm`)** *(recomendada como 1ª etapa — baixo risco, alto valor)*:
  1. Interceptar a escrita de `data.fm` no shim (`src/shims.cpp` ou módulo `src/g12_saves.cpp` sob `-DG121`): gravar em `data.fm.tmp`, dar `FlushFileBuffers` e trocar atomicamente via `MoveFileExA(..., MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`.
  2. Manter **rotação automática de 5 backups persistentes** (`data.fm.bak.1`..`.bak.5`) na pasta `internal/backups/` antes de cada gravação válida (somente se o arquivo novo for íntegro e não menor que um limiar suspeito).
  3. **Proteção contra reset silencioso:** se `data.fm` existir com tamanho > 0 mas falhar ao carregar (ou o motor tentar sobrescrever um save de progresso com um perfil virgem de ~8,6 KB sem o usuário clicar em `RESET DATA`), recusar a sobrescrita, restaurar automaticamente o último `.bak` válido e avisar no log/tela.
- **`G12.2` — Controles PC no Mapa Estratégico**:
  - Zoom com a roda do mouse em `WorldMapEnvironment`, pan por `WASD`/setas e atalhos essenciais (ex.: cancelar ordem com botão direito/`Esc`), validados em 16:9 e 21:9.
- **`G12.3` — Revisão F2P/Offline da Campanha (opcional, depende da sua decisão de design)**:
  - Decidir se remove/reduz timers de espera (`getCampaignWaitTimeRemaining`, `revive`, `Tech Points`) e oculta botões de IAP mortos na loja/derrota para uma experiência PC offline fluida.

---

## 6. Verificação de Integridade (Hashes Antes e Depois) (`C`)

- **Arquivos protegidos (`protected_before.csv` vs `protected_after.csv`):** **0 diferenças** (`build/g111d.exe` `2a4ec9c7…`, `build/g111.exe` `8aedec81…`, `E:\noble_portable\Noblemen1896.exe`, `run/data/internal/data.fm` `f16aca19…`, `run/controls.ini`, `run/startup.ini`).
- **Pasta de referência `kroma-studio` (`kroma_before.csv` vs `kroma_after.csv`):** **28/28 arquivos idênticos (0 diferenças)**.
- **Sem commit, push ou upload.** Aguardando decisão do usuário.
