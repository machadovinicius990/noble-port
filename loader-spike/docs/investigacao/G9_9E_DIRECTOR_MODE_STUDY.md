# G9.9e — Estudo "Modo Diretor" (Somente Leitura)

**Escopo:** avaliação de custo, risco e viabilidade de um Modo Diretor **apenas em batalha 3D** para gravação de trailer:
- **(A)** câmera livre com a batalha pausada, HUD oculto e FOV ajustável;
- **(B)** replay curto (~10 s de volta no tempo para filmar o mesmo momento em vários ângulos).

**Status:** estudo puramente estático (nenhum código do carregador alterado, nenhuma build nova, `G9.9d` intacta aguardando aceite).  
**Legenda de evidência:** **`C`** = confirmado no código/binário/log/captura · **`I`** = inferência · **`ND`** = não determinado sem teste em execução.

---

## 1. Resumo Executivo (Tabela Barato / Médio / Caro)

| Parte / Opção | Escopo | Custo | Risco | Viabilidade | Recomendação |
|---|---|---|---|---|---|
| **(A) Câmera livre + Pausa + HUD oculto + FOV** | Em batalha: pausar simulação, mover/girar câmera livremente (`WASD`/mouse/`Q`/`E`), ajustar FOV e ocultar HUD 2D | **Barato–Médio** | **Baixo** | **Alta (`C`)** | **Fazer primeiro (G9.9f)** |
| **(A+) Bônus: Câmera lenta nativa + Quadro-a-quadro** | Usar `Game3DEnvironment::setGameSpeed` (`0.05×`..`1.0×`) + passo de 1 quadro + suavização de câmera | **Barato** | **Baixo** | **Alta (`C`)** | **Incluir junto ou logo após (A)** |
| **(B1) Rewind real de simulação (~10 s)** | Snapshot de estado da batalha em memória ou replay determinístico de entradas | **Muito Caro** | **Alto** | **Muito Baixa (`C`/`I`)** | **Não fazer** |
| **(B2) Gravador de cena 3D (~10 s / 300 quadros)** | Buffer circular no GL do loader gravando draw-calls/matrizes/ossos e re-renderizando da câmera livre | **Caro** | **Médio–Alto** | **Média (`I`)** | **Só se (A)+(A+) não bastarem para o trailer** |
| **(B3) Trajetória de câmera (keyframes) + slow-mo** | Pontos de câmera (A→B) com interpolação suave em pausa ou câmera lenta | **Médio** | **Baixo** | **Alta (`I`)** | **Alternativa recomendada a (B1)/(B2) para trailer** |

---

## 2. Análise Técnica — Parte (A): Câmera Livre, Pausa, HUD Oculto e FOV

### 2.1 Pausa da batalha mantendo renderização 3D ativa
- **`GameObjects::paused`** (`_ZN11GameObjects6pausedE`, já resolvido em `src/loader.cpp:1171`) e **`Game3DEnvironment::onPause(int)`** (`0x10b8790`, chama `Delay::pauseDelaysTo` e `Animator::pauseAnimsOf`) congelam a simulação de batalha (`C`).
- Enquanto a batalha está pausada, o laço de renderização **`OriginApplication::renderStart / renderBuildOperations / renderExecuteOperations / renderFinish`** (`0xea32b0..0xea3410`) e **`Layer3D::render()`** (`0xea56d0`) continuam desenhando a cena 3D a cada quadro (`C`, já comprovado visualmente na G9.8 com a batalha congelada no fundo enquanto Opções está aberta).
- **Ponto de atenção (`ND`):** verificar em teste se `GameObjects::paused = 1` sozinho congela partículas, projéteis e animações de esqueletos sem precisar abrir `PauseWindow`, ou se convém chamar `Game3DEnvironment::onPause(1)` junto (e `onPause(0)` ao sair).

### 2.2 Controle direto da Câmera 3D e FOV
- A câmera 3D ativa da cena fica em **`OriginApplication::layer3D` (`0x18290b8`) → `+0x5b8`** (`C`, confirmado em `Layer3D::setCamera` `0xea5380`: `movq %r14, 0x5b8(%r15)`).
- A classe `Camera` expõe toda a API necessária no binário (`C`):
  - Posição: `Camera::moveTo(float, float, float)` (`0xaf5c60`), `Camera::move(float, float, float)` (`0xaf5d30`), `Camera::unboundPosition()` (`0xaf7490`, remove limites da arena aplicados por `boundPosition` `0xaf7440`).
  - Rotação/orientação: `Camera::setRotation(float, float, float)` (`0xaf6ec0`), `Camera::rotate(float, float, float)` (`0xaf6de0`), `Camera::lookAt(Vec3)` (`0xaf70d0`), `Camera::getDirectionVectors(Vec3&, Vec3&, Vec3&)` (`0xaf6150`).
  - Matrizes: `Camera::updateRotationMatrix()` (`0xaf4480`), `Camera::updateTransformMatrix()` (`0xaf47d0`).
  - **FOV:** `Camera::updateFov()` (`0xaf5550`) calcula a projeção perspectiva diretamente a partir do `float` em **`Camera + 0x648`** (`divss 0x648(%rbx), %xmm0` → `tanf`) (`C`). Alterar `*(float*)(cam + 0x648)` e chamar `Camera::updateFov()` ajusta o FOV em tempo real sem tocar em shaders (`C`/`I`).
- **Restauração ao sair (`I`):** ao ativar o Modo Diretor, salvar posição, rotação, `cam + 0x648` (FOV) e estado de limites; ao desativar, restaurar todos antes de despausar.
- **Limitações / riscos de câmera distante (`ND`/`I`):**
  - `Camera::sphereNotInView` (`0xaf76f0`) faz frustum culling pela câmera ativa (logo deve acompanhar a câmera livre automaticamente, `I`), mas `Game3DEnvironment::updateGroundProps()` (`0x10bcce0`) e sombras direcionais (`setShadowMapSingleBounds` `0xaf6130`) podem estar centrados no herói ou na posição anterior (`ND` — só confirmável voando longe na batalha).

### 2.3 Ocultação do HUD
- Camadas nativas confirmadas (`C`):
  - `OriginApplication::layer2D` (`0x18290b0`) — camada 2D principal.
  - `OriginApplication::topLayer` (`0x18290a8`) — janelas/overlays de topo.
  - `Game::controls` (`0x183c8d8`) — controles e HUD de batalha.
- Ocultar `layer2D` (e/ou `Game::controls`) via `DisplayObject::setVisibility(false)` mantém `layer3D` renderizando sem interferir na pausa nem nos menus (`I`, baseado no uso de `setVisibility` já validado em `src/loader.cpp`).
- **Ponto a confirmar em teste (`ND`):** ícones flutuantes de esquadrão, barras de vida sobre unidades e mira 3D podem residir em `layer2D` ou em billboards dentro de `layer3D`; se algum ficar em `layer3D`, exigirá um segundo filtro (ocultar o grupo/pass de billboards).

### 2.4 Bônus já presente no motor: Câmera Lenta Nativa
- O motor já implementa velocidade de jogo nativa em `Game3DEnvironment` (`C`):
  - `Game3DEnvironment::setGameSpeed(float speed, float holdTime, float transitionTime)` (`0x10b87c0`)
  - `Game3DEnvironment::applyGameSpeed()` (`0x10b8840` → `GameObjects::setGameSpeed`, `Delay::setSpeedOfDelaysTo`, `Animator::setSpeedOfAnimsOf`)
  - `Game3DEnvironment::resetGameSpeed()` (`0x10b88a0`)
- Isso permite **câmera lenta real** (ex.: `0.1×` ou `0.25×`) durante o tiroteio enquanto a câmera livre se move — muito útil para trailer, com custo quase zero (`C`/`I`).

---

## 3. Análise Técnica — Parte (B): Replay Curto (~10 s de volta no tempo)

### 3.1 O que o motor original tem (e por que NÃO resolve rewind de 10 s)
1. **`IGameReplay` (`0xb2d160..0xb2d340`) (`C`):** é apenas o wrapper de gravação de vídeo da tela do sistema operacional (ReplayKit / Google Play Games — `startRecording`, `isMicrophoneEnabled`, `showRecording`). Não grava estado 3D nem permite mover câmera.
2. **`GameActionReplay` (`0x112a1a0..0x112b2e0`) (`C`):** é um gravador de **turnos lockstep de multiplayer** ligado a `GameAction::getPendingTurn()`, `turnChecksums` e `syncErrorTurn`.
   - Não possui snapshot de estado nem passo reverso (`C`, conferido em `record`/`stopRecording`/`play`).
   - Mesmo em multiplayer, voltar 10 s exigiria recarregar a batalha do turno 0 e re-simular tudo até `T - 10 s` (`I`).
   - Em batalha single-player, as ações do herói no port (`hook_tps_update`, `Controls::onAim/onReload`, etc.) atuam diretamente no `Environment`/`CWModel` sem passar por `GameAction::queueAction` (`C` em `src/loader.cpp`; cobertura completa de IA/física é `ND`, mas não há determinismo garantido).

### 3.2 Comparação das 3 opções para (B)
- **Opção B1 — Rewind real da simulação (snapshot de memória ou determinismo):**
  - **Custo:** Muito Caro · **Risco:** Alto (`I`).
  - **Por quê:** o estado de batalha é um grafo C++ dinâmico no heap (herói, dezenas de `CWModel`/esquadrões, projéteis, `Delay`, `Animator`, partículas, OpenSL, `rand()`). Snapshot parcial causa corrupção/crash; snapshot total de processo não existe de forma segura dentro do próprio processo Windows sem travar OpenGL/ANGLE. **Desaconselhada.**
- **Opção B2 — Gravador de cena 3D no OpenGL do loader (~10 s / 300 quadros):**
  - **Custo:** Caro · **Risco:** Médio–Alto (`I`).
  - **Como funcionaria:** no interceptador GL do carregador (`src/gl_gen.inc` / `loader.cpp`), gravar em anel circular os últimos 300 quadros de chamadas 3D (shader, VBO/IBO, texturas, uniforms de matriz de modelo e matrizes de ossos/skinning). No playback, pausar a batalha e re-executar o quadro `k` (com slider de tempo `0..10 s`, play/pause, slow-mo) substituindo apenas as matrizes `View`/`Projection` pela câmera livre.
  - **Riscos:** exige mapear os nomes/locais dos uniforms de View/Proj/Shadow em todos os ~160 programas GLSL do jogo (`ND`), lidar com VBOs/texturas liberados durante os 10 s, e sombras/partículas podem ficar com artefatos ou custo alto de RAM (~150–400 MB para 300 quadros, `I`). Só vale se o trailer **exigir** filmar exatamente a mesma explosão de 2+ ângulos diferentes.
- **Opção B3 — Alternativa prática para trailer (Pausa + Câmera Lenta nativa + Keyframes de câmera):**
  - **Custo:** Barato–Médio · **Risco:** Baixo (`C` para slow-mo, `I` para keyframes).
  - Não faz rewind de 10 s, mas permite: (1) pausar no instante exato e orbitar/voar com câmera livre e FOV cinematográfico; (2) rodar em `0.1×`–`0.25×` enquanto grava; (3) opcionalmente gravar 2–4 keyframes de câmera e interpolar um travelling suave.

---

## 4. Arquivos Tocados (se aprovado) e Riscos de Regressão

- **Para Parte (A) (+ slow-mo):** apenas um módulo isolado novo (`src/g99f_director.cpp`, sob `#ifdef G99F`) + ganchos mínimos em `src/platform.cpp` (atalho de ativação só em batalha, captura de WASD/mouse/roda para FOV enquanto o Modo Diretor estiver ativo), `src/loader.cpp` (ponteiro da câmera / bypass de `hook_tps_update` enquanto ativo) e `build.sh`.
- **Sem impacto em:** Hub, menu `Esc` (G9.8), Opções (G9.9/G9.9b/G9.9c/G9.9d), `PC CONTROLS` (G9.6d), loja/anúncios (G9.2/G9.4) ou `data.fm` (`I`, pois só ativa quando `in_battle && !options_open && !tactical_mode`).
- **Ordem proposta de decisão:**
  1. **Fase 1 (Recomendada):** implementar **(A) Câmera livre + Pausa + HUD oculto + FOV + Câmera lenta nativa (`setGameSpeed`)** em build dedicada, só em batalha, com atalho de teclado configurável/discreto (ex.: `F8`).
  2. **Fase 2 (Opcional):** se o trailer ainda exigir repetir exatamente os mesmos 10 s em ângulos diferentes, avaliar protótipo de **B2 (gravador de cena 3D)** ou **B3 (keyframes de trajetória)**.

---

## 5. Integridade desta etapa (somente leitura)
- Nenhum arquivo de código ou build alterado (`G9.9d` preservada aguardando aceite).
- Hashes conferidos antes e depois em `logs/g9/g99e/after/`: **124/124 protegidos OK** e **28/28 `kroma-studio` OK**. Sem commit, push ou upload.
