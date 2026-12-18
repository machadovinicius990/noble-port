# G9.1c — Espera depois da G9.1b: autenticação do Google Play e tempo mínimo de abertura (leitura, nada implementado)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Só leitura:
- desmontagem da cópia x86-64 da biblioteca (`51ab41be…`), com nomes e tabelas de relocação;
- logs e `bug_report.txt` das aberturas P0–P6 e Q4–Q5 da G9.1b (sem rede);
- smali do `base.apk` decodificado só no scratchpad.

Sem código, build ou janela. Perfil, pacote, APKs, biblioteca e `run/*.ini` não foram tocados.
**M** = medido; **C** = lido no código; **I** = inferência; **ND** = não determinado.

## 1. O que segura o Hub depois da G9.1b

**Achado principal: no perfil existente quem segura os ~10 s não é o Google Play.** São duas esperas diferentes.

### Perfil existente (~10 s): tempo mínimo reservado ao anúncio de abertura

- No fim de `TopLayerCW::doLoad` (0x11d117a–0x11d1236), o jogo agenda `onLoadFinished` para depois de
  `T − tempo já gasto` (C):
  - T = **10 s** se `Ads::obj->bootUpAdIsEnabled()` (slot 0x318 de `AdsPluginIronSource`, função `IAds::bootUpAdIsEnabled`
    0xb2ed80) for verdadeiro;
  - T = **3 s** caso contrário (constantes 10,0 em 0x821420 e 3,0 em 0x821864).
- `bootUpAdIsEnabled` olha a configuração de anúncios e os contadores do perfil (`adsLaunchNum`, C parcial).
- Ou seja, o jogo reserva 10 s para um anúncio de abertura. No carregador não há anúncio (JNI falso, G9.4a), então são
  10 s de espera pura (I forte).
- Confere com o medido: Hub aos 9,85–11,6 s sem nenhuma mensagem de autenticação (M; P4–P6). O Google Play nem é
  chamado nesse perfil: nenhuma chamada JNI `authenticate` nos logs P0–P6 (M).

### Perfil novo (~30 s): autenticação do Google Play

- Em `TopLayerCW::doLoad` (0x11d0d41–0x11d0d72) o jogo chama `GameNetwork::obj->authenticatePlayer(30,0)` (C, constante
  30,0 em 0x821a44) quando:
  - é a primeira abertura (`fm::oapp+0x35`); ou
  - o perfil já entrou no Google Play antes (`Profile::loggedInToGameNetwork`).
- No perfil novo isso acontece: chamada JNI `authenticate` em Q5 (M).
- `authenticatePlayer` (0xb32fb0, C):
  1. marca "pendente" (`_setAuthenticationPendingResults(true)`, campo `+0x3d0`);
  2. pede ao Java (`AndroidOSPluginGameNetwork::platformAuthenticatePlayer` 0xcd3540 → `activity.authenticate()`);
  3. agenda o tempo esgotado em 30 s (`timeOutPendingAuthenticationResults`).
- O JNI falso não responde. Aos 30 s, `_timeOutAuthenticationPendingResults` (0xb37990) registra
  "GameNetwork authentication timed out" e chama `_setAuthenticationPendingResults(false)` (M: linha no `bug_report.txt`
  aos 30 s em Q4 e Q5).
- O tempo mínimo de 3 s ou 10 s também vale aqui, mas fica escondido pelos 30 s.

## 2. Quem chama e quem resolve

- `isAuthenticationResolved` (0xb3b940) é só "não está pendente" (`+0x3d0 == 0`) (C). Quem consulta:
  `TopLayerCW::onLoadFinished` (regra 2) e o laço do jogo (C parcial).
- Quem resolve:
  - o retorno do Java (sucesso ou falha, via `IGameNetwork::onPlatformAuthenticated` e funções parecidas) (C);
  - ou o tempo esgotado.
  Os dois passam por `_setAuthenticationPendingResults(false)`, que zera `+0x3d0` e põe na fila o evento 0x118
  (resultado da autenticação) (C).
- **Estado depois do tempo esgotado:**
  - não autenticado no Google Play (`Profile::loggedInToGameNetwork` continua 0);
  - conquistas, placar e nuvem do Google Play não funcionam;
  - o jogo segue normalmente no Hub (M: Q4/Q5 chegam ao Hub, caixa do nome e tutorial normais).
- **Mesmo caminho de um aparelho sem Google Play?** No Java original, `authenticate()` sem a API do Google só registra
  "authenticate(): trying to log in, but google api is null" e volta, sem chamar o nativo (C, smali
  `OriginNativeActivity.authenticate`). Nesse aparelho o jogo também espera os 30 s (I forte). O carregador hoje
  reproduz isso.
- `Profile::onGameNetworkAuthentication` (0xb712d0) faz `Profile::save` (gravação local) e o ramo de nuvem; este fica
  desligado (`getAutoSave` falso, G9.1 de 06/12) (C). Se ele roda no tempo esgotado ou só no sucesso: ND. Hoje,
  rodando ou não, já acontece aos 30 s (M: Q4/Q5 sem erro).

## 3. Ganchos mínimos (só memória, sem perfil nem pacote)

**H1: tempo esgotado imediato (perfil novo).**
- Onde: a entrada `platformAuthenticatePlayer` da tabela virtual de `AndroidOSPluginGameNetwork` (slot 0x730; entrada em
  0x1559750, conferida antes).
- O que faz: chama a original e logo depois `_timeOutAuthenticationPendingResults` (0xb37990). É o mesmo código do tempo
  esgotado, só que no instante 0 em vez de aos 30 s.
- Depois disso `authenticatePlayer` agenda o tempo esgotado de 30 s normalmente; quando ele vier, encontra "não
  pendente" e não faz nada (C, teste `+0x3d0` em 0xb37994).

**H2: tempo mínimo de 3 s em vez de 10 s (perfil existente).**
- Onde: trocar a entrada `bootUpAdIsEnabled` (slot 0x318, entrada em 0x153a598, conferida antes) por uma função que
  responde "falso".
- O que faz: o jogo usa o seu próprio ramo de 3 s, o mesmo de quando o anúncio de abertura está desligado.
- Também é consultada por `TopLayerCW::checkForAdPopUp` (oferta ao abrir, já bloqueada pela G9.4a por outro ponto). Com
  "falso", a oferta continua sem aparecer (I).

**Esperado com H1 e H2 juntos (I, a medir):** Hub em ~3 s nos dois perfis. Os 3 s são o tempo mínimo que o próprio jogo
usa sem anúncio. Não proponho mexer neles.

**Riscos:**
- **Salvar:** se `onGameNetworkAuthentication` roda na falha, ele grava o save local como o jogo já faz; hoje isso já
  ocorre aos 30 s. Conferir o hash da cópia antes e depois.
- **Nuvem:** ramo desligado (`getAutoSave` falso) e JNI falso; nenhuma chamada nova esperada.
- **Janelas:** o tempo esgotado não abre janela (C, só registro e evento). A caixa do nome do perfil novo é janela; a
  regra 1 continua esperando por ela.
- **Conquistas:** ficam sem Google Play, como hoje depois dos 30 s. As conquistas locais (`GameAchievement`) não
  dependem disso (I).
- **H2:** se a configuração do jogo usa `bootUpAdIsEnabled` em outro lugar além dos dois achados, o efeito seria
  "anúncio de abertura desligado", o que combina com a G9.4 (I). A busca foi só pelas chamadas via `Ads::obj`
  (`doLoad`, `checkForAdPopUp`); pode haver outras (ND).

## 4. Teste e chave

**Teste** (build nova a partir da `g91`, em cópias, sem rede):
- tempo até o Hub com perfil existente (3 aberturas) e perfil novo (2), com a chave ligada e desligada;
- caixa do nome e tutorial do perfil novo;
- "timed out" no log uma vez, no instante 0;
- mesmo conjunto de chamadas JNI;
- hash do `data.fm` da cópia antes e depois (gravação local esperada igual à de hoje);
- presente e Esc na pausa;
- hashes dos arquivos protegidos antes e depois.

**Chave:** proponho que `fast_open` (`run/startup.ini`) governe tudo: regra dos 15 s (G9.1b), H1 e H2. Com `off`, tudo
volta ao original. Alternativa: chaves separadas `skip_boot_ad_wait` e `skip_play_auth_wait`, ambas padrão `on`. Decisão
sua.
