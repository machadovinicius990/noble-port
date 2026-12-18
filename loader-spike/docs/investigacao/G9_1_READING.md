# G9.1 — abertura rápida: leitura antes de editar

Data: 2026-12-06. Responsável: Claude (Opus 5.5). Só leitura estática da cópia x86-64
(`E:\Project noble\analysys\x86_64\liborigingame.so`, `51ab41be…`, igual antes e depois) e dos logs já existentes.
Nenhum código alterado, nenhum build, nenhuma janela. Plano: `G9_DECISIONS.md`, seção G9.1.

## 1. Conclusão

- **Nenhum caminho sobe o save nem apaga dado local** no estado em que o jogo roda no loader. A parada do plano não
  foi acionada. Há um ramo de envio à nuvem em `onFirebaseLoadResolved`, mas ele fica desligado (§3.2).
- A correção do plano continua válida (chamar `Profile::onFirebaseLoadResolved(false)` uma vez, quando o login
  falha sem rede), mas **a explicação da demora estava errada em parte** (§2). O alvo de ~3–4 s ainda depende da
  autenticação do Google Play, que não foi medida.
- Ponto de gancho proposto: troca de ponteiro no slot 0x3d0 da tabela virtual de `Player` (só memória), em vez de
  gancho no prólogo (§4).

## 2. Onde está a espera (correção do plano)

O plano dizia que `TopLayerCW::update` deixa a barra 5× mais lenta enquanto `Profile::firebaseLoadResolved` é falso.
A leitura mostra outra coisa:

- `TopLayerCW::update` (0x11d14ca): o valor 1,0 ou 5,0 é o **intervalo entre tentativas de login**
  (`Profile::logInToFirebase(false, intervalo, true)`, slot 0x3b0): 1 s enquanto o estado não está resolvido e
  menos de 30 s se passaram; 5 s depois. Confere com `bug_report.txt` (uma tentativa por segundo; o plano dizia ~7 s).
- A espera real está em `TopLayerCW::onLoadFinished` (0x11d12c0). Ele se chama de novo a cada 0,25 s
  (`Delay::call`) enquanto qualquer uma destas condições valer:
  1. há janela aberta (`Window::numWindowsOpen > 0`);
  2. a autenticação do Google Play não terminou (`GameNetwork::obj`, slot 0x2f8 = `IGameNetwork::isAuthenticationResolved`);
  3. `firebaseLoadResolved` é falso **e** passaram menos de 15 s (`OriginApplication::getTimeElapsed`, constante 15,0).
  Depois fecha a tela de carga e manda o estado −100 (Hub). Isso explica os ~15,5 s.
- Com o estado resolvido, a condição 3 cai; o Hub abre assim que 1 e 2 permitirem. O tempo da condição 2 não foi
  medido (falta um registro passivo numa janela).

## 3. Leituras pedidas

### 3.1 `Profile::onFirebaseLoginFail` (0xb75e30) e `Profile::onFirebaseLoadResolved(bool)` (0xb771c0)

`onFirebaseLoginFail`: só age se `this+0x6a` e `this+0x6c <= 1`; grava o passo 3, registra
"Error logging in! (internet connection = %d)" com `Reachability::obj` slot 0x260 (`isConnected`), dispara os
eventos 0x7ca e 0x7c8 e termina em `checkFirebaseLoginComplete` (slot 0x3b8).

`onFirebaseLoadResolved(false)`, em ordem:
1. `firebaseLoadResolved = 1`; registra uma linha no `bug_report.txt`.
2. Com o argumento `false` não zera `firebaseFailedLoadCount` nem mexe em `GameServer::player`.
3. **`Profile::singleton->save()`** (slot 0x308 do Profile = `Profile::save`): grava o save local.
4. **Ramo da nuvem:** `Cloud::obj` (`AndroidOSPluginCloud`): se `automaticAvailable` (slot 0x288, sempre 1)
   e `getAutoSave` (slot 0x270, campo `+0x69`) e `getAutomaticSyncInterval` (slot 0x290) ≤ 0, chama
   `syncDataToCloud` (slot 0x2d0).
5. Se `isLoggingIntoFirebase` (slot 0x3d8) e passo 2: `doFirebaseLoginNextStep` (slot 0x268).

### 3.2 Envio à nuvem: por que não roda

- `syncDataToCloud` lê o save (`DataManager::getData`) e chama o método Java `saveToCloud([BZ)V` via JNI.
  É envio à nuvem.
- O campo `+0x69` (`getAutoSave`) nasce 0 no construtor de `AndroidOSPluginCloud`, e `Player::load` (0xf37580,
  a carga usada por este jogo, G8.2; não chama `Profile::load`) chama `setAutoSave(false)` e `setAutoLoad(false)`.
  Por isso o passo 4 não chama `syncDataToCloud`. Outros chamadores de `setAutoSave` além dos três `load` não foram
  encontrados nesta leitura (busca por padrão, não exaustiva).
- Mesmo que fosse chamado, no loader o JNI é falso: nenhum log do projeto tem `JNI call … saveToCloud`,
  `loadFromCloud` ou `getCloudDate` (busca em todos os `logs/`), e o loader não tem rede.

### 3.3 `Profile::save` (0xb6fdd0)

O estado só decide se as informações do `GameServer::player` (que offline não existe) vão para
`OriginApplication::dataObject`. A gravação local (`DataManager::write("data")`) acontece sempre. O mesmo ramo já roda
hoje depois de 30 s (`isFirebaseInitTimedOut`). O save local já é carregado em 0,38 s e o próprio jogo já grava em
1,02 s (log F6); a chamada do passo 3 grava o perfil já carregado, não um perfil vazio.

### 3.4 Demais usuários do estado (`Profile::firebaseLoadResolved`, 0x180533a; 11 funções)

| Função | Com o estado resolvido | Risco |
|---|---|---|
| `Profile::saveGameToFirebase` | usa o estado na decisão de enviar ao Firebase; o login falha antes (sem rede) | nenhum novo; leitura só do trecho |
| `Profile::doFirebaseLoginNextStep` | **pula** o passo que chamaria `loadGameFromFirebase` (slot 0x400, baixar da nuvem) | menos tentativas de rede |
| `Player::requestProducts` | roda se estado resolvido ou `GameServerConfig::loaded`; já roda hoje em 1,74 s (consulta de produtos, JNI falso, sem resposta) | nenhum novo |
| `TopLayerCW::update` (2 usos) | tentativas de login a cada 5 s em vez de 1 s; chama `hasUnhandledPurchases`/`dispatchAndClearUnhandledPurchases` do `AndroidOSPluginStore` (lista vazia no loader: nenhuma resposta da loja chega) | nenhum |
| `TopLayerCW::onLoadFinished` | deixa de esperar os 15 s | é a correção |
| `Application::doStateChange` | no estado −100 com o estado resolvido: `Game::top->closeAllWindows()` (`Layer2D`, slot 0xa38). `onLoadFinished` só chega lá sem janela aberta | comportamento novo, provavelmente sem efeito; observar na janela |
| `Profile::onFirebaseGameLoaded`, `MPServer::onLoadGameData*`, `MPServer::onGameDataRetrievedForLoad` | só com resposta da nuvem ou ação do jogador no multijogador | não alcançáveis offline |

## 4. Proposta de implementação (não feita)

- `onFirebaseLoginFail` só é chamado por tabela virtual (slot 0x3d0 de `Profile`, `Player` e `GamePlayer`), nunca
  direto. O prólogo começa com um salto curto (`je` a 8 bytes), ruim para gancho de prólogo.
- Proposta: trocar o ponteiro do slot 0x3d0 na tabela de `Player` (0x15bf680), conferindo antes que contém
  `Profile::onFirebaseLoginFail` e que `Profile::singleton` usa essa tabela. O gancho chama a original e, se
  `isConnected` for falso e `firebaseLoadResolved` ainda for 0, chama `onFirebaseLoadResolved(false)` (slot 0x290)
  uma vez, com uma linha de log.
- Arquivos: `src/g91.cpp` novo, `#ifdef G91` em `src/loader.cpp`, alvo em `build.sh`, `build/g9loader.exe` (nome do
  plano). Executáveis anteriores preservados.
- Teste proposto, em cópia do perfil: tempo até "Hub" antes/depois; conferir que nenhum `JNI call` de nuvem aparece;
  hash do `data.fm` da cópia antes/depois e conteúdo decodificado (o passo 3 grava o save local, como o jogo já faz).

## 5. Observação: seu `data.fm` real mudou

Durante esta leitura o `data.fm` real passou de `001c6f96…` para `a44c9b73…` (gravado às 13:40:14). Causa: o seu
teste físico em andamento, `build\g93f.exe --log logs\meu-teste.log --seconds 3600`, iniciado às 13:35:28 sem
`--run-dir` (usa o perfil real). É o salvamento normal do jogo. Não toquei nesse processo. Os testes F1–F6 usaram
cópias e estão encerrados. No fim desta leitura o arquivo já estava em `32e246f2…` (o teste continua gravando). Daqui em diante a referência do perfil real deve ser o hash depois do seu teste.

## 6. Hashes

`logs/g9/g91/G9_1_READING_HASHES.sha256`.
