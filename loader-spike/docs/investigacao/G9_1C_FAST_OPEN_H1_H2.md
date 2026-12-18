# G9.1c — Abertura rápida: ganchos H1 e H2

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Plano aprovado (`G9_1_AUTH_WAIT_READING.md`, H1 e H2; uma chave só).
Entregue para aceite, sem aceite. Sem commit, push ou upload. **Tudo sem rede e sem Google Play** (o carregador não tem
nenhum dos dois). Testes só em cópias (`logs/g9/g91b/run-copy-*`).

## 1. Conferências pedidas antes de compilar

**Chamadores de `bootUpAdIsEnabled` (C).** A função está em duas tabelas: `AdsPluginIronSource`, que é a do objeto
`Ads::obj`, e `IAds`, a base. As chamadas sobre o objeto de anúncios são três, todas do anúncio de abertura:

| Chamador | O que faz com a resposta |
|---|---|
| `TopLayerCW::doLoad` | tempo mínimo na tela de título: 10 s se verdadeiro, 3 s se falso |
| `TopLayerCW::checkForAdPopUp` | janela de anúncio de abertura; se verdadeiro, consulta `Store::hasPurchasedAnyProduct` (a oferta já está bloqueada pela G9.4a) |
| `AdsPluginIronSource::onMainThread` | se verdadeiro, tenta preparar o intersticial de abertura (`getAdLocationName`, `canShowInterstitial`) |

A outra chamada no slot 0x318 encontrada (`TopLayerCW::update`) é sobre `Store::obj`, outra classe, e não é esta função.
Conclusão: H2 só desliga o anúncio de abertura (C).

**O tempo esgotado grava o save? Não (C + M).**
- `_timeOutAuthenticationPendingResults` só registra a linha, limpa o "pendente" e põe na fila o evento 0x118 (C).
- `Profile::onGameNetworkAuthentication`, que grava (`Profile::save`), está registrado para os eventos 0x119 e 0x11a do
  `GameNetwork`, não para o 0x118 (C, `Profile::setGlobalListeners`).
- Medido: no perfil novo, o "Profile saved" vem antes do tempo esgotado e não se repete depois, com `on` (N1) e com `off`
  (N0) (M).
- A autenticação é pedida em `doLoad` depois de o perfil ser lido e criado (C), aos ~0,9 s (M).

Sem risco encontrado; implementado.

## 2. O que mudou

Build nova `build/g91b.exe` `7929cfb2138dc6313fb855e8615566e14116d2b693cd023f46517ab7310ce171` = `g91` + `-DG91B`.
Diff `logs/g9/g91b/G9_1C.diff` (só acréscimos; antes em `logs/g9/g91b/before/`): `src/g91.cpp` (bloco `G91B`) e o alvo
`OUT=g91b` em `build.sh`.

- **H1:** a entrada `platformAuthenticatePlayer` (0x1559750 em `AndroidOSPluginGameNetwork` e 0x155b958 em
  `GenericOSPluginPhotonGameNetwork`) é conferida e trocada. A nova função chama a original e, logo depois, o tempo
  esgotado do próprio jogo (0xb37990).
- **H2:** a entrada 0x153a598 (`bootUpAdIsEnabled` de `AdsPluginIronSource`) é conferida e passa a responder "falso".
- A chave `fast_open` em `run/startup.ini` governa a regra dos 15 s, H1 e H2. Com `off`, nada é trocado. O arquivo não
  foi criado (padrão `on`).

## 3. Testes (sem rede, sem Google Play)

| Abertura | Perfil | `fast_open` | Hub em | "timed out" |
|---|---|---|---|---|
| E0 | existente | off | 15,47 s | — |
| E1 | existente | on | **2,90 s** | — |
| E2 | existente | on | **3,86 s** | — |
| E3 | existente | on, com Alt+Enter e minimizar | 5,55 s | — |
| N0 | novo | off | 30,84 s | 1, aos 30 s |
| N1 | novo | on | **2,83 s** | 1, aos 0,9 s |
| N2 | novo | on | **2,83 s** | 1, aos 0,9 s |
| N3 | novo | on | 3,85 s | 1 |

Antes destas mudanças: perfil existente 15,5 s (G9.1b: 9,9–11,6 s); perfil novo 30,9 s.

| Caso | Resultado | Evidência |
|---|---|---|
| "timed out" uma vez, no instante do pedido | sim (0,9 s, quando o jogo pede a autenticação; o tempo esgotado original de 30 s chega e não faz nada) | `run-N1/N2.log`, `bug_report.txt` |
| Caixa do nome e tutorial (perfil novo) | aparecem; Enter aceita o nome; tutorial segue | `N3-name`, `N3-tut1`, `N3-tut2` |
| Mesmo conjunto de chamadas ao Java | igual com `on` e `off`: 79 chamadas (perfil existente) e 82 (novo); nenhuma de vídeo ou compra | logs |
| `data.fm` da cópia | perfil existente: igual com `on` e `off` (`4a90ac5d…`, gravação normal do jogo ao abrir); perfil novo: um save na criação do perfil em `on` e em `off`, nenhum depois do tempo esgotado | `run-copy-*/internal` |
| Alt+Enter e minimizar na abertura | sem erro; Hub normal | `E3-hub`, `run-E3.log` |
| Presente na loja | sim | `S1-store` |
| Esc na pausa | abre e retoma | `S1-esc1`, `S1-esc2` |

Capturas em `logs/g9/g91b/shots/`. Todas as aberturas com saída 0, uma de cada vez.

## 4. Estado depois do tempo esgotado

Sem Google Play: conquistas, placar e nuvem do Google Play ficam desligados, como hoje depois dos 30 s e como num
aparelho sem Google Play (C, `G9_1_AUTH_WAIT_READING.md` §2).

## 5. Integridade

Perfil real (`data.fm` `f4d06867…`), biblioteca, os 9 APKs, `run/*.ini` e executáveis anteriores iguais antes e depois
(`logs/g9/g91b/PROTECTED_*.txt`, `before/EXE_BEFORE.sha256`). `run/startup.ini` não criado. Hashes em
`G9_1C_HASHES.sha256`. Sem commit, push ou upload.
