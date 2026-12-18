# Estudo Técnico — Entrada Direta Nativa e Remoção do HUD Mobile (`loader-spike`)

Data: 2026-11-25. Etapa **somente leitura** (nenhum arquivo de código, build, APK ou biblioteca original foi alterado, compilado ou executado).

> **Nota sobre Ghidra:** Não executei o Ghidra nem criei projeto de análise nesta etapa (conforme restrição de aprovação prévia). Todo o estudo foi feito a partir dos relatórios existentes, dos artefatos Ghidra já extraídos no repositório (sobre a cópia ARM64 `3B7799E3…9E2F`) e de inspeção direta somente leitura do binário x86-64 (`E:\Project noble\analysys\x86_64\liborigingame.so`, SHA-256 `51AB41BE…D43B`) via `llvm-nm` e `llvm-objdump`.

---

## 1. O que já é conhecido

### 1.1 Arquitetura atual do `loader-spike/` vs. `host/` (NobleEngine)
- **`host/` (NobleEngine):** É uma reimplementação *clean-room* em C++/SDL2 (`host/src/FlowApp.cpp`, `host/src/AssetLoader.cpp`). Ela **não carrega `liborigingame.so`**; lê apenas assets (`.fmb2`, `.ktx`, texturas) do APK via `ModelLoader`/`TextureLoader` e trata entrada diretamente via `SDL_PollEvent` + `InputMap`.
- **`loader-spike/`:** É o carregador ELF64 isolado que mapeia o `liborigingame.so` x86-64 original na memória do processo Windows, aplica 210.491 relocações, resolve 420 imports para *shims* `SYSV`, reescreve em memória as 12.618 leituras de canário `%fs:0x28`, lê `main.obb`/`patch.obb` diretamente por faixa de bytes dentro dos APKs (`vobb_register` em `loader-spike/src/loader.cpp`), e fornece janela Win32 + ANGLE (EGL/GLES) + descompressão ASTC (`loader-spike/src/platform.cpp`).

### 1.2 Caminho atual de entrada no `loader-spike/` (G3–G6)
1. O Win32 `wndproc` (`loader-spike/src/platform.cpp:242-278`) captura teclado, cliques e `WM_INPUT` (Raw Input relativo do mouse).
2. A camada `set_pc_mode` / `platform_tick` (`loader-spike/src/platform.cpp:129-239`) converte essas ações em **toques virtuais multitoque** (`finger_down` / `finger_move` / `finger_up`, até 8 ponteiros) com coordenadas fixas medidas em 1280×720 (`g_pt_joy`, `g_pt_look`, `g_pt_fire`, `g_pt_aim`, `g_pt_reload`, `g_pt_quickreload`, `g_pt_run`, `g_pt_ammo`).
3. Os toques entram na fila `FakeQueue` e disparam o descritor `pipe` ligado ao `ALooper` via `AInputQueue_attachLooper` (`loader-spike/src/platform.cpp:68-105`, `loader-spike/src/shims.cpp:1037-1050`).
4. O jogo consome a fila pelo `native_app_glue` e despacha para `InputEvent` / `Controls` / `TPSEnvironment`.

**Limitações conhecidas (G6):**
- Depende das posições fixas do HUD em 1280×720; se o jogador reposicionar botões nas opções do jogo, as teclas erram o alvo (`loader-spike/G6_PLAYER_CONTROL_REPORT.md:74`).
- O olhar por mouse (`F_LOOK`) arrasta um dedo virtual em `g_pt_look` e precisa "recentralizar" (`finger_up`) quando passa de ±260×220 px (`platform.cpp:225`), causando truncamento/descontinuidade.
- Cobertura é automática por proximidade no original (sem botão dedicado), e pulo sobre cobertura é toque duplo na tela (`platform.cpp:208-213`).

### 1.3 Recursos de PC/Gamepad já presentes dentro do próprio `liborigingame.so`
A tabela de símbolos do `liborigingame.so` x86-64 e a decompilação de `Controls::update` (`host/tests/pc-input-active-reload-plan-2026-10-31/native/f3459c-bounded.c`) mostram que o motor original (Foursaken) **já contém infraestrutura de entrada não-toque**:
- `GamePad::obj` / `IGamePad` (`addPendingInput`, `buttonIsPressedForPlayer`, `isConnected`) e `AndroidOSPlugin::addGamePadEvent(int, int, float, float)` + `addGamePadJoystickHoldEvents()`.
- `Mouse` (`Mouse::addMouseEvent`, `Mouse::handleMouseEvents`, `Mouse::hideCustomCursor`, `Mouse::freeze`, etc.).
- `Keyboard` (`Keyboard::onKeyDown`, `Keyboard::onKeyUp`, `Keyboard::onUpdateKeyStatus`).
- `Player::forceTouchEnabled` e `Device::obj` consultados em `Controls::update` para decidir se o HUD de toque deve ser deslocado para fora da tela.

---

## 2. Pontos de entrada com evidência

Todos os endereços abaixo sem indicação contrária são endereços virtuais ELF do `liborigingame.so` **x86-64** (`llvm-nm -D` / `llvm-objdump -d`). Endereços ARM64 vêm dos relatórios/decompilações existentes e estão marcados como `(ARM64)`.

### 2.1 Movimento do jogador (vetor, velocidade, corrida)
| Achado | Evidência | Classificação |
|---|---|---|
| `TPSEnvironment::characterMoveAction(Game3DModel*, float, float)` | Símbolo x86-64 `0x01188a40` (ARM64 `0x108f59c`) | **COMPROVADO** (assinatura e endereço) |
| `TPSEnvironment::processAction(PendingGameAction*)` lê deltas do analógico via `AnalogStick::getUncompressedDeltaX/Y` e chama vtable `+0xa88` de `TPSEnvironment` passando os dois floats e o `Game3DModel*` (`plVar8[5]`) | x86-64 `0x0118878f–0x011887ba`; ARM64 `118f298-bounded.c:30-34` | **COMPROVADO** |
| Ação de corrida: `Controls::onRun(Event*)` enfileira ação **`0xc8` (200)** via `GameAction::queueActionWithOwner(200, true, ownerId, 0,0,0,0,0)` | Desmontagem x86-64 `0x00efd490–0x00efd4ec` | **COMPROVADO** |
| Velocidade base de caminhada/corrida e seleção de clipe (`walk` vs `run`) ficam dentro da lógica de `TPSEnvironment::characterMoveAction` / `CWModel` | Presença de `characterMoveAction`; valores internos exatos na x86-64 ainda não inspecionados | **HIPÓTESE** (mecanismo interno exato precisa de leitura de `0x01188a40`) |

### 2.2 Mira e rotação da câmera
| Achado | Evidência | Classificação |
|---|---|---|
| `TPSEnvironment::processAction(PendingGameAction*)` extrai dois `int16_t` de `PendingGameAction` nos offsets **`+0x62`** (horizontal/yaw) e **`+0x64`** (vertical/pitch) e divide ambos por **`300.0f`** | x86-64 `0x011887dd`, `0x011887fc`; ARM64 `118f298-bounded.c:38-42` | **COMPROVADO** |
| Rotação horizontal (yaw): se `dx != 0` e o ator for o jogador (`this + 0x8d0 == actor` em x86-64; `param_1[0x11a]` em ARM64), multiplica `dx` pelo retorno de vtable `+0xc08` (`getRotationSpeedMultiplierForCharacter`) e chama vtable `+0xbb8` (`TPSEnvironment::rotateCharacterX(float, float, float, float)` em `0x011896c0`) | x86-64 `0x0118882a–0x01188860`; ARM64 `118f298-bounded.c:43-48` | **COMPROVADO** |
| `TPSEnvironment::rotateCharacterX(float delta, float min, float max, float duration)` soma `delta` a `*(float*)(this + 0x974)`, faz *clamp* entre `[min, max]` (`minss`/`maxss`) e, se `duration <= 0.0f`, grava diretamente em `*(float*)(this + 0x974)` (caso contrário anima via `Animator::to<float>`) | Desmontagem x86-64 `0x011896c0–0x01189728` | **COMPROVADO** |
| Rotação vertical (pitch): multiplica `dy` pelo multiplicador de rotação (`vtable +0xc08`) e soma diretamente ao `float` em **`*(float*)(actor + 0xc4)`**, marcando dirty flags de rotação em `Object3D::rotationInvalidatedObjects` | x86-64 `0x01188866–0x0118888e`; ARM64 `118f298-bounded.c:49-65` | **COMPROVADO** |
| Ponteiro global da instância ativa de ambiente: `Game::environment` | Símbolo x86-64 `_ZN4Game11environmentE` em `0x0183c8d0` | **COMPROVADO** |
| Modo de mira (ADS / zoom): `Controls::onAim(Event*)` grava `1` em `*(byte*)(cam + 0xa97)` e enfileira ação **`0xcb` (203)** via `GameAction::queueActionWithOwner`; `Controls::onAimPress` (`0x00efd670`) e `Controls::onAimRelease` (`0x00efd6f0`) despacham via vtable `+0xc60` | Desmontagem x86-64 `0x00efd610–0x00efd71c` | **COMPROVADO** |
| Existe também `TPSEnvironment::setCharacterViewAt(float, float, float)` (`0x01187980`), `setView(int, float)` (`0x01187b20`) e `syncView()` (`0x01188030`) | Símbolos x86-64 (`llvm-nm`) | **COMPROVADO** (assinaturas; comportamento interno não lido) |

### 2.3 Tiro, recarga, pulo e cobertura
| Ação | Evidência | Classificação |
|---|---|---|
| **Recarga normal:** `Controls::onReloadWeapon(Event*)` (`0x00efe1e0`) valida arma (`actor + 0xfb8`) e enfileira ação **`0xd3` (211)** via `GameAction::queueActionWithOwner` | Desmontagem x86-64 `0x00efe1e0–0x00efe22d`; `CONSOLIDATED_PLAN.md:34` | **COMPROVADO** |
| **Recarga rápida (ativa):** `Controls::onFastReload(Event*)` (`0x00efe090`) dispara ação **`0xd2` (210)** em `ActionController::doGameAction` (`0x01011090`), reduzindo o tempo restante pela metade (`r * 0.5`) | `CONSOLIDATED_PLAN.md:39-40`; símbolo x86-64 `0x00efe090` | **COMPROVADO** |
| **Cobertura:** no original é automática por proximidade (`tutorial_early_cover`), mas existe `Controls::onTakeCover(Event*)` (`0x00efd7b0`) que testa `vtable +0x1468` (`0x59d8`) e enfileira ação **`0xce` (206)** via `GameAction::queueActionWithOwner` | Desmontagem x86-64 `0x00efd7b0–0x00efd826` | **COMPROVADO** |
| **Pulo sobre cobertura:** `CWModel::tryToJumpOverCurrentCover(bool)` (`0x01219730` x86-64; ARM64 `0x111542c`), acionado no toque duplo em cobertura | `G1_X86_64_REPORT.md:86`, `HERO_LOCOMOTION_REPORT.md:29` | **COMPROVADO** |
| **Agachar / Escudo:** `Controls::onCrouch` (`0x00efd500`) enfileira **`0xc9` (201)**; `Controls::onShield` (`0x00efd540`) | Desmontagem x86-64 `0x00efd500–0x00efd575` | **COMPROVADO** |
| **Tiro:** `TPSEnvironment::queueProjectileShotActions(Game3DModel*, GameWeapon*)` (`0x01189680`) e flag `*(char*)(PendingGameAction + 0x5c)` que chama `vtable +0xa98` em `TPSEnvironment::processAction` | Símbolo x86-64 `0x01189680`; `118f298-bounded.c:35-37` | **HIPÓTESE** (o ID exato da ação de disparo em `GameAction` / `Controls::update` para toque no stick de tiro precisa de inspeção de `Controls::update` / `ActionController::doGameAction`) |

### 2.4 Como os eventos chegam hoje
1. **Caminho atual ativo no `loader-spike`:**
   - `AInputQueue_getEvent` (fornecido por `platform.cpp:73`) entrega `InEv` (`type=2` toque, `type=1` tecla) ao `ALooper` (`shims.cpp:1045`), anexado via `AndroidOSPlugin::attachInputQueueToLooper` (`0x00cdb100`, `ident=2`).
   - O motor converte toques em `InputEvent` (`0x00ac88c0`) e os entrega a `Game3DControls::onInput(InputEvent*)` (`0x010c42b0`) e `TPSEnvironment::onInput(InputEvent*)` (`0x01186ea0`).
   - `TPSEnvironment::onInput` / `Controls::update` empacotam movimento, mira e ações em `PendingGameAction` (`GameAction::addPendingPlayerAction` `0x0113ecd0` ou `GameAction::queueActionWithOwner` `0x0113f200`), que são consumidos no passo de simulação por `ActionController::doGameAction` (`0x01011090`) e `TPSEnvironment::processAction` (`0x01188710`).
2. **Caminhos nativos de Gamepad / Mouse / Teclado existentes no binário:**
   - `AndroidOSPlugin::addGamePadEvent(int, int, float, float)` (`0x00cdb160`) e `addGamePadJoystickHoldEvents()` (`0x00cdb2c0`) alimentam `IGamePad` (`0x00ac7340`).
   - `Mouse::addMouseEvent` (`0x00ac5c60`) e `Keyboard::onKeyDown` (`0x00ac97b0`) / `onKeyUp` (`0x00ac9ab0`) existem no binário, mas **não são alimentados** pelo `loader-spike` hoje.

---

## 3. Hipóteses

1. **Rota pelo `PendingGameAction` vs. chamada direta a `TPSEnvironment`:**
   - Como `TPSEnvironment::processAction` (`0x01188710`) já aceita deltas `int16_t` de olhar (`+0x62`, `+0x64`) e movimento sem passar por hit-test de tela, injetar valores diretamente ali (ou simular um `IGamePad` conectado via `GamePad::setInterface` / `AndroidOSPlugin::addGamePadEvent`) pode entregar entrada analógica limpa **sem** precisar de coordenadas de HUD.
2. **Ligação de `Mouse` / `Keyboard` ao `TPSEnvironment`:**
   - Hipótese a verificar: `Controls::update` / `TPSEnvironment::onInput` podem já consultar `Keyboard::newKeysPressed` ou `Mouse::obj` quando `GamePad` ou desktop está ativo, ou essas classes podem ser resquício do motor Foursaken usado apenas no editor/iOS/desktop interno.
3. **Limites de `rotateCharacterX`:**
   - Os parâmetros `min` e `max` (`xmm1`, `xmm2`) passados para `rotateCharacterX` em `0x01188860` provavelmente vêm de `TPSEnvironment` (por exemplo, arco limitado em cobertura vs. 360° livre). Não verificamos os valores exatos de `min`/`max` antes da chamada em `0x01188840`.

---

## 4. Lacunas (Desconhecido)

- **Qual função exata consome `AInputQueue_getEvent` dentro de `liborigingame.so`:** o callback registrado em `ALooper_addFd` por `AndroidOSPlugin::attachInputQueueToLooper` (`0x00cdb11d`, offset `+0x38` de `this+0x330`) não foi desmontado.
- **ID exato da ação de disparo (`PendingGameAction` / `GameAction`):** não inspecionamos o trecho de `Controls::update` (`0x00ef47a0`) que lê o stick direito de ataque nem o `switch` de `ActionController::doGameAction` (`0x01011090`) para confirmar o ID do tiro contínuo/único.
- **Limites de pitch (`actor + 0xc4`) e flags de `rotationInvalidatedObjects`:** em `TPSEnvironment::processAction` (`0x01188886`), o pitch é somado a `actor + 0xc4` e a rotação é invalidada, mas não lemos o código completo de *clamp* vertical nem a assinatura exata do callback de rotação em `Object3D`.
- **Comportamento completo de `IGamePad` no jogo:** não verificamos se conectar um `IGamePad` via `GamePad::setInterface` habilita mira analógica livre no `TPSEnvironment` ou ativa auto-aim de controle.

---

## 5. Protótipo mínimo proposto (UMA ação direta: olhar com o mouse)

**Objetivo:** Provar rotação direta de câmera/personagem com `WM_INPUT` (mouse relativo), **sem** simular toque/arrasto `F_LOOK` e **sem** remover o HUD.

### Desenho mínimo (menor superfície possível)
1. **Ponto de gancho:** Ao carregar `liborigingame.so` em `loader-spike/src/loader.cpp`, resolver via `find_symbol`:
   - `_ZN4Game11environmentE` (`0x0183c8d0`, ponteiro `TPSEnvironment*`)
   - `_ZN14TPSEnvironment16rotateCharacterXEffff` (`0x011896c0`)
   - `_ZN14TPSEnvironment6updateEv` (`0x011853b0`) — gancho no slot da vtable ou desvio na entrada, para executar **na thread do jogo** (`FM_UpdateRender` / GameThread), nunca na thread da janela Win32.
2. **Fluxo de dados:**
   - Na thread da janela (`platform.cpp`, `WM_INPUT`), acumular `dx` e `dy` em variáveis atômicas (`g_direct_look_dx`, `g_direct_look_dy`) quando `g_pc_mode` estiver ativo, **sem** chamar `finger_down(F_LOOK)` / `finger_move(F_LOOK)`.
   - No início de `TPSEnvironment::update` (na thread do jogo, com `Game::environment != nullptr` e `*(void**)(env + 0x8d0) != nullptr`):
     - Ler e zerar `dx`, `dy` atomicamente.
     - Se `dx != 0`: chamar `rotateCharacterX(env, dx * sens, -1e6f, 1e6f, 0.0f)` usando convenção `__attribute__((sysv_abi))` (ou respeitando os limites reais lidos de `0x01188840` na etapa de implementação).
     - Se `dy != 0`: ajustar `*(float*)(player + 0xc4)` (se o pitch estiver diretamente ali e após validar em estudo focado o *clamp* e a marcação em `Object3D::rotationInvalidatedObjects`).
3. **Alternativa ainda mais segura (se o pitch direto exigir invalidar `Object3D`):**
   - Testar primeiro **apenas yaw horizontal** chamando `TPSEnvironment::rotateCharacterX` com `duration = 0.0f` (`xmm3 = 0.0f`), que já faz *clamp* e atualiza `env + 0x974` internamente sem precisar tocar `Object3D::rotationInvalidatedObjects` à mão.
4. **Critério de prova:** Em uma batalha Skirmish, ativar modo PC (`Tab`), mover o mouse continuamente por >1000 px sem pausas e confirmar no log e em capturas que a câmera gira 360° continuamente sem `F_LOOK` e sem o salto de recentralização.

---

## 6. Riscos

| Categoria | Risco específico | Mitigação |
|---|---|---|
| **Threads (Crítico)** | `wndproc` roda na thread principal Win32; `TPSEnvironment` e `Game3DModel` pertencem à thread do jogo (`FM_UpdateRender`). Chamar funções do jogo direto de `wndproc` gera *data race* / corrupção de árvore red-black. | Acumular deltas em `std::atomic` no `wndproc` e consumir apenas dentro de um hook na thread do jogo (`TPSEnvironment::update`). |
| **ABI** | `liborigingame.so` usa **System V AMD64 ABI** (`rdi, rsi, rdx, rcx, r8, r9`, `xmm0..xmm7`); Windows usa Microsoft x64 ABI. | Todo ponteiro de função chamado pelo carregador deve usar `SYSV` (`__attribute__((sysv_abi))`), já usado em `loader.cpp`. |
| **Estado interno** | `Game::environment` é nulo no Hub e no mapa estratégico; `env + 0x8d0` (`playerCharacter`) pode ser nulo em transição, morte ou câmera espectador (`onSpectate`). | Verificar `env != nullptr`, `player != nullptr` e checar se há modal/pausa antes de aplicar rotação. |
| **Dependência da UI / Tutoriais** | Em tutoriais (`GameTutorialCue`), o jogo pode travar ou aguardar que um controle específico seja tocado (`endCue` visto em `Controls::onRun` e `Controls::onTakeCover`). | No protótipo mínimo, manter o HUD visível; ao remover o HUD no futuro, tratar `GameTutorialCue` separadamente. |
| **Anti-adulteração / Integridade** | G1 (`G1_X86_64_REPORT.md:66`) não encontrou verificação de checksum do próprio binário (apenas checksum de rede/multiplayer). | Manter `liborigingame.so` e APKs intactos no disco; qualquer desvio de vtable ou trampolim ocorre só na cópia em memória. |

---

## 7. Viabilidade de ocultar o HUD mobile

**É viável**, e há **três mecanismos nativos** já comprovados no binário:

1. **Mecanismo nativo automático em `Controls::update` (`0x00ef47a0` x86-64 / `f3459c-bounded.c:163-191`):**
   - `Controls::update` consulta `GamePad::obj->vtable[+0x28]` (controle conectado) e `Device::obj->vtable[+0x48]` junto com `Player::forceTouchEnabled`.
   - Quando o jogo entende que está usando controle físico (e não toque forçado), ele grava **`10000.0f` (`0x461c4000`)** no deslocamento do container de controles (`*(float*)(param_1[0x184] + 0x98)`) e seta a flag `0x1000` em `+0xb0`, **jogando os botões de toque para fora da tela automaticamente** sem destruir a hierarquia nem quebrar `Controls`.
2. **Toggle nativo de ocultar controles (`Controls::onHideControls` `0x00f00a10` / `Controls::controlsAreHidden` `0x00f01a80`):**
   - Alterna a flag `*(byte*)(controls + 0x9af)` e notifica via `vtable +0xc10`.
3. **Ocultação explícita em `Game3DControls::hideUI()` (`0x010c4450`):**
   - Percorre a árvore em `this + 0x760` e zera `*(uint32_t*)(widget + 0x2b8) = 0`, enfileirando atualização visual.

**Caminho recomendado:** Usar o próprio mecanismo de `GamePad` / deslocamento `10000.0f` (ou `Controls::onHideControls`) **somente após** substituir as ações de toque por entrada direta, para não ocultar o HUD enquanto o jogador ainda depende dele (e preservando menus/Hub/estratégico, que usam `Controls` apenas em batalha).

---

## 8. Fontes lidas nesta etapa

- **Relatórios e documentos:**
  - `AGENTS.md` (entradas G1–G6.1, linhas 2409–2429)
  - `loader-spike/G2_REPORT.md`, `loader-spike/G3_REPORT.md`, `loader-spike/G4_REPORT.md`, `loader-spike/G5_REPORT.md`, `loader-spike/G6_PLAYER_CONTROL_REPORT.md`
  - `host/tests/retrospective-2026-11-24/RELATORIO.md`
  - `host/tests/retrospective-2026-11-24/g1/G1_X86_64_REPORT.md`
  - `host/tests/pc-input-active-reload-plan-2026-10-31/CONSOLIDATED_PLAN.md`
  - `host/tests/pc-input-active-reload-plan-2026-10-31/DELIVERY_REPORT_2026-11-01.md`
  - `host/tests/pc-input-active-reload-plan-2026-10-31/native-candidates.txt`
  - `host/tests/hero-locomotion-2026-11-01/HERO_LOCOMOTION_REPORT.md`
  - `host/tests/hero-cover-controls-2026-11-01/HERO_COVER_CONTROLS_REPORT.md`
  - `docs/03_platform_api_boundary.md`
- **Código do `loader-spike/` e `host/` (somente leitura):**
  - `loader-spike/build.sh`
  - `loader-spike/src/loader.cpp`
  - `loader-spike/src/platform.cpp`
  - `loader-spike/src/shims.cpp`
  - `host/src/FlowApp.cpp`, `host/src/AssetLoader.cpp`, `host/include/AssetLoader.hpp`
- **Original / Análises estáticas (somente leitura):**
  - `E:\Project noble\analysys\x86_64\liborigingame.so` (via `llvm-nm -D` e `llvm-objdump -d`)
  - `host/tests/native-static-analysis-2026-11-01/catalog/function_catalog-cat5.csv`
  - `host/tests/pc-input-active-reload-plan-2026-10-31/native/f3459c-bounded.c` (`Controls::update`)
  - `host/tests/pc-input-active-reload-plan-2026-10-31/native/118f298-bounded.c` (`TPSEnvironment::processAction`)
  - `host/tests/pc-input-active-reload-plan-2026-10-31/native/ff27cc-bounded.c` (`Usable<...>::onReload`)
