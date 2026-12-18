# G9.9l — Estudo "Voltar no Tempo" do Modo Diretor (Somente Leitura)

**Data:** 2026-12-12  
**Base:** `build/g99k.exe` (`e015b7fd…b4ec`; G9.9d, G9.9j e G9.9k intactas aguardando aceite).  
**Escopo:** somente leitura estática em `E:\Project noble\analysys\x86_64\liborigingame.so` e medições já existentes da G9.9i/G9.9k. **Nenhum código alterado; nenhuma build nova; nenhum jogo aberto.**  
**Legenda:** **`C`** = confirmado no código/binário/log · **`I`** = inferência · **`ND`** = não determinado.

---

## Parte 1 — O Que Gravar (`B2` / `B2-lite`)

### 1. Inventário por quadro para reproduzir ~10 s visualmente (`C` / `I`)

| Elemento | Classe / Lista no motor | Transformação (leitura direta) | Estado de animação / visual | Visibilidade | Viável gravar e reaplicar? |
|---|---|---|---|---|---|
| **Soldados, cavalos, herói, oficiais, veículos, aeronaves** | `CWModel` / `CWSpecialCharacterModel` em `GameObjects::gameModels` (`0x1833478`, `C`) | `Object3D`: pos `+0x98..+0xa0` (`0xac3fa0`), escala `+0xa4..+0xac` (`0xb08bd0`), rotação `+0xc0..+0xc8` (`0xb08710`), dirty flags `+0xb0` (`C`) | `Model` vtable `+0x8a8` → `BoneController*` (`0xd5955d`): `headPose` em `+0x40` → `SkeletonBlendPose` (`+0x00 fromAnim`, `+0x08 toAnim`, `+0x10 blendDur`, `+0x14 blendTime`, `+0x18/+0x1c animIdx`, `+0x38 curTime`, `+0x3c endTime`, `+0x44 done`) (`C`) | `DisplayObject+0x570` (`int32_t > 0`, `C`) | **Sim (enquanto o objeto não for `delete`d)** |
| **Projéteis / granadas** | `Projectile` / `Game3DProjectile` (`0x10141a0`, `0x10c68f0`) em `GameObjects::gameDisplayObjects` (`0x1833888`, `C`) | `Object3D` (`+0x98`, `+0xc0`, `+0xa4`, `C`) | Sem esqueleto; efeito acoplado via `Projectile::updateEffect()` (`0x1019260`, `C`) | `DisplayObject+0x570` (`C`) | **Frágil:** vida muito curta (0,1–2 s); são destruídos e liberados da memória antes do fim dos 10 s (`I`) |
| **Explosões, fumaça, fogo, partículas** | `Effect` (`0xdd6ab0`..`0xddd0b0`) + `ParticleSystem` (`0xd107c0`..`0xd16c90`, `C`) | Posição do emissor em `Effect::setEmitterPosition` (`0xddbaa0`, `C`) | **Forward-only estocástico:** `Particle`/`AdvancedParticle` são alocados/destruídos a cada quadro (`updateParticle`, `fastForward(int)`, `clearParticles`); não há snapshot nem passo reverso (`C`) | Emissor por `hideEmitter` (`C`) | **Não** (só congelar ou re-disparar do zero sem fidelidade) |
| **Sangue e decalques** | `BloodEffects` (`0xde6d60`..`0xde7090`), `Game3DModel::bloodParticleSystem` (`0x18329e0`), `DisplayObject::setRenderAsDecal` (`0xd36520`, `C`) | Partículas em `ParticleSystem` + malhas marcadas como decalque (`C`) | Sem histórico de tempo; decalques persistem no chão (`C`/`I`) | `DisplayObject+0x570` (`C`) | **Não** (sangue recém-criado durante os 10 s fica congelado no chão durante o replay) |
| **Sombras e luzes** | Cascaded Shadow Map (`ShaderTypeMega::updatedRenderingToCascadedShadowMap`, `0xe83e40`; `DisplayObject::_renderGetShadowMapSingleCascadePlusOneIfPossible`, `0xd3dcb0`, `C`) | **Derivadas automaticamente** da posição/pose atual dos modelos na passagem de render (`C`) | Atualizadas a cada quadro de `Layer3D::render` (`C`) | Seguem `DisplayObject+0x570` (`C`) | **Sim, de graça!** Ao mover `Object3D` via `setPosition`/`setRotation`, as sombras acompanham automaticamente |

---

### 2. Ponto central de leitura e reaplicação (`C`)

- **Sim (`C`):** `GameObjects::update()` (`0x1106870`) é o laço central da simulação de batalha; ele retorna sem atualizar as entidades quando `GameObjects::paused` (`0x16e2610`) está ativo (acionado por `GamePauseWindow::pause()`).
- **Ponto ideal de captura/reaplicação:** no gancho que o carregador já executa em `Layer3D::render()` (mesmo ponto onde a G9.9k já enumera `GameObjects::gameModels` e posiciona a câmera livre/órbita):
  - **Ao vivo (gravando):** lê `pos/rot/scale/vis/SkeletonBlendPose` no fim de cada quadro simulado e grava num buffer circular de N quadros.
  - **Em replay (batalha pausada):** com `GameObjects::paused = 1`, reaplica os campos salvos antes de chamar `Layer3D::render()` original, sem rodar `GameObjects::update()`.

---

### 3. Reexibição com a batalha pausada (`C` / `I`)

- **Animações esqueléticas aceitam tempo/pose forçados? (`C`):**
  - **Sim, parcialmente:** `BoneController::setCurrentAnimationTime(float, float)` (`0xaed6e0`, `C`) percorre `SkeletonBlendPose` (`BoneController+0x40`) e grava diretamente `+0x38` (`curTime`) **sem chamar `BoneController::_executeCallbacks`** (evitando disparar tiros/passos/eventos de gameplay no replay).
  - **Ressalva importante (`C`/`I`):** se a unidade **trocou de clipe** nos 10 s (ex.: `run` → `shoot` → `death`), só ajustar `curTime` não basta — é preciso restaurar também o clipe (`fromAnim`/`toAnim`/`blendTime` via `BoneController::_setCurrentAnimation` ou copiando o bloco `SkeletonBlendPose` com ponteiros `BoneAnimation*` validados). Além disso, durante a gravação ao vivo na G9.9i confirmamos que o render avança a animação quando despausado, mas **com `GamePauseWindow::pause()` ativo, a pose fica congelada** até ser sobrescrita explicitamente pelo nosso replay (`C`).
- **Partículas, fumaça e fogo (`C`):** `Effect::pauseAll` congela todas as partículas existentes no estado do último quadro ao vivo; não aceitam estado forçado nem retrocesso (fumaça/explosões ficam congeladas no ar ou teriam de ser escondidas).
- **Sombras e luzes (`C`):** sombras projetadas por `CWModel` acompanham automaticamente as novas posições/poses no render (`Object3D::setPosition`/`setRotation` marca as flags `+0xb0` e enfileira na lista dirty `0x16d7928`). Luzes transitórias de explosão (`Effect::clearLights`) ficam congeladas no estado da pausa.

---

### 4. Objetos que morrem, nascem ou são reciclados durante os 10 s (`C` / `I`)

Este é o **principal ponto de risco técnico** do `B2` / `B2-lite`:
- **Cadáveres que permanecem em `gameModels`:** se o soldado morreu mas o `CWModel*` ainda está na lista viva/morta de `GameObjects::gameModels`, o replay consegue reexibi-lo vivo (restaurando `visibility`, posição e pose de corrida) e depois devolver o estado de cadáver ao sair do replay (`I`).
- **Objetos destruídos e liberados (`delete`) durante os 10 s (ex.: cadáveres limpos, projéteis, `Wright Plane` após o ataque, reforços que surgiram depois):**
  - Se o `CWModel*` saiu de `GameObjects::gameModels` e foi liberado da memória, **o ponteiro gravado fica inválido (dangling)**; a revalidação por quadro (já usada na G9.9k) **impede crash**, mas **o objeto simplesmente desaparece do replay** nos quadros anteriores à sua morte ou aparece congelado se nasceu depois!
  - **Reciclagem de endereço (ABA):** um `CWModel*` novo pode reutilizar o mesmo endereço de heap de um objeto destruído → exige chave composta `(ptr, vtable, dataType, team)` ou gancho no destrutor `CWModel::~CWModel` para invalidar o ID no buffer circular (`I`).
- **Efeito colateral ao voltar ao "ao vivo":** é obrigatório tirar um **snapshot do "presente" (`T_live`)** no instante em que o replay começa e restaurar 100% dos `Object3D` + `SkeletonBlendPose` + `visibility` de volta para `T_live` antes de despausar — qualquer erro nessa restauração teletransportaria soldados ou quebraria a máquina de estados de `Game3DModel::updateAnimation()`.

---

### 5. Custo de Memória e CPU (`C` / `I`)

- **Tamanho por entidade por quadro (`B2-lite`):** ~**64 bytes** (`ptr` 8 B + `pos` 12 B + `rot` 12 B + `scale` 12 B + `vis/flags` 4 B + `fromAnim/toAnim` ou `animIdx` + `curTime/blendTime` 16 B).
- **Memória para 10 s (buffer circular em RAM):**
  - Batalha pequena (~40 modelos): **30 FPS** = 300 × 40 × 64 B = **~0,75 MB** · **60 FPS** = **~1,5 MB**.
  - Batalha grande (~200 modelos): **30 FPS** = **~3,8 MB** · **60 FPS** = **~7,7 MB**.
  - Memória é **trivial** (irrelevante no PC).
- **Custo de CPU por quadro (leitura passiva medida na G9.9k, `C`):**
  - Em `T99kf` (1280×720), percorrer `GameObjects::gameModels` + ler `Object3D+0x98`, `visibility`, `team`, `squad` e `UnitData` adicionou apenas **`+0,04 ms/quadro`** (`FREE avg = 16,80 ms` vs `LOCKED avg = 16,84 ms`, `C`).
  - Gravar 200 × 64 B = 12,8 KiB/quadro em um vetor contíguo custaria **< 0,10 ms/quadro** (`I`) — impacto desprezível nos 60 FPS.

---

### 6. `B2-lite` — O que o espectador veria de diferente do original (`I`)

Gravando apenas posição, rotação, escala, visibilidade e pose esquelética de soldados, cavalos, herói e veículos (ignorando partículas/projéteis/sangue):
- **O que fica convincente:** cargas de cavalaria, marchas de infantaria, aproximação em plano aberto e rente ao chão, manobras de tanques/artilharia — **desde que** nenhuma unidade do quadro tenha sido `delete`d nos 10 s.
- **O que o espectador nota imediatamente como artificial:**
  1. **Fumaça, explosões, faíscas e tiros congelados no ar** (ou ausentes, se ocultarmos `Effect` durante o replay);
  2. **Sem projéteis / traçantes / granadas voando**;
  3. **Manchas de sangue no chão já aparecem antes do soldado ser atingido**;
  4. **Unidades ou aviões (`Wright Plane`) que já foram destruídos e desalocados nos últimos 10 s somem do replay** (buraco visual).

---

## Parte 2 — Alternativas

### 7. Comparação das 4 Abordagens (`C` / `I`)

| Opção | Como funciona | Custo | Risco | O que entrega para um trailer |
|---|---|---|---|---|
| **(i) `B2-lite` (gravar estado por quadro e reaplicar)** | Buffer circular em RAM (10 s) gravado no fim do quadro; na pausa, reaplica `pos/rot/vis/BoneController` com câmera livre/órbita e restaura `T_live` ao sair. | **Médio–Alto** | **Médio–Alto** (pose/clipe quebrado ao restaurar `T_live`, risco de corrupção em `BoneController` ou crash por `BoneAnimation*` liberado, unidades desalocadas somem, efeitos/explosões congelam) | Permite rever 5–10 s de movimento limpo (ex.: carga de cavalaria sem explosões) de múltiplos ângulos, mas **sem fumaça/tiros/explosões animados**. |
| **(ii) Gravar entradas + re-simular** | Salvar teclas/mouse e reexecutar a batalha. | **Muito Alto** | **Altíssimo / Inviável** (`C`/`I`) | **Não funciona:** o motor não é determinístico localmente (`Global::frameTime` variável por relógio de parede, `MathUtility::randomSeed` compartilhado sem snapshot de estado da IA/física/heap, `GameActionReplay` é apenas lockstep multiplayer sem snapshot). Re-simular diverge em segundos e exige snapshot completo do heap (B1, já descartado na G9.9e). |
| **(iii) OBS Replay Buffer (buffer circular de vídeo) + Modo Diretor atual** | OBS mantém os últimos 15–30 s em RAM (custo GPU mínimo via NVENC/AMF) com atalho "Salvar Replay". No jogo, usa-se `F8` (pausa real), `ORBIT`/`FOLLOW`/`AUTO ORBIT` e câmera livre da G9.9k. | **Zero** (no carregador) | **Zero** | Captura **100% fiel** (com fumaça, explosões, projéteis, sangue, chuva e áudio futuro da G10.3) em 60 FPS sem nenhum risco ao motor. Limitação: grava o ângulo que estava na tela (para ângulos diferentes do mesmo combate, pausa-se no momento chave com `F8` para fazer *bullet-time* / órbita 360°, ou filma-se múltiplas tomadas). |
| **(iv) Câmera livre + Keyframes de câmera (sem rewind)** | No Modo Diretor atual (`F8`/`ORBIT`/`FOLLOW`), salvar 2–6 pontos de câmera `(pos, rot, fov)` e interpolar suavemente (Catmull-Rom / ease) em tempo real ou pausado. | **Barato–Médio** | **Baixo** | Movimentos cinematográficos de grua, *dolly*, *fly-through* e *orbit* perfeitamente lisos com a batalha rodando (com fumaça/tiros/explosões 100% reais) ou congelada em *bullet-time* (`F8`). |

---

## Parte 3 — Integração (caso `B2-lite` seja escolhido)

### 8. Fluxo "Ao Vivo" ↔ "Replay" no Modo Diretor (`I`)
- Gravação circular automática só quando o jogador ativa "REC BUFFER" (ou sempre ativa em batalha com custo < 0,1 ms).
- Comandos remapeáveis na seção `DIRECTOR MODE` (`controls.ini [director]`):
  - `dir_rep_back` (ex.: `[`): pausa, salva `T_live`, entra em modo `REPLAY` voltando `-5 s` (ou `-10 s`).
  - `dir_rep_play` (ex.: `]`): alterna tocar/pausar o replay.
  - `dir_rep_step` (ex.: `,` / `.`): volta/avança 1 quadro.
  - `dir_rep_loop` (ex.: `L`): liga/desliga repetição do trecho `[T_start, T_live]`.
  - Sair do replay (ou `F8`/`Esc`): restaura obrigatoriamente `T_live` em todos os modelos válidos **antes** de despausar, garantindo que herói e batalha sigam intactos.

### 9. Áudio no Replay (`C` / `I`)
- O motor dispara efeitos pontuais via `SoundManager::play*` / `playPitch` / `playDelayed` a partir de eventos da simulação e de `BoneController::_executeCallbacks` (`0xaedd60`, `C`).
- Como o mixer da G10.3 ainda não existe (e `B2-lite` pula a simulação e `_executeCallbacks`), **o replay deve ficar mudo** (ou manter apenas a música de fundo que já segue na pausa). Reemitir SFX por quadro exigiria gravar um log paralelo de chamadas `SoundManager::play` — desnecessário para trailer, pois o áudio de trailer normalmente é mixado na edição (assim como a câmera lenta em pós-produção, G9.9i).

### 10. Interação com `ORBIT` / `FOLLOW` da G9.9k (`C` / `I`)
- Como `ORBIT`/`FOLLOW` lê `Object3D+0x98` e `Squad*` diretamente dos modelos em `GameObjects::gameModels`, **a câmera da G9.9k funciona automaticamente sobre os alvos do replay** (`I`): ao reaplicarmos a posição do quadro gravado em `Object3D+0x98`, o `ORBIT`/`FOLLOW` acompanha a carga de cavalaria normalmente!
- Se o alvo travado foi destruído durante os 10 s (não existe mais na lista), a revalidação existente da G9.9k solta suavemente para `FREE` sem travar (`C`).

---

## Parte 4 — Entrega, Tabela de Decisão e Recomendação Clara

### 11. Tabela Resumo: Custo × Risco × Viabilidade

| Abordagem | Custo | Risco | Viabilidade técnica | Qualidade visual para trailer |
|---|---|---|---|---|
| **B2 completo** (unidades + partículas + projéteis + sangue) | **Muito Alto** | **Alto** | **Baixa** (partículas `Effect`/`ParticleSystem` são *forward-only* sem snapshot; projéteis desalocados) | — (inviável sem reescrever o motor de partículas) |
| **B2-lite** (só `CWModel` pos/rot/vis/esqueleto) | **Médio–Alto** | **Médio–Alto** | **Parcial** (funciona para cargas/marchas se ninguém for desalocado; risco real de desync em `BoneController` ao restaurar `T_live`) | **Média** (unidades se movem bem, mas fumaça/explosões/tiros congelam ou somem) |
| **Re-simulação por entradas** | **Muito Alto** | **Altíssimo** | **Inviável** (não-determinístico) | — |
| **Câmera livre + Keyframes** (sobre a G9.9k) | **Barato–Médio** | **Baixo** | **Alta** (100% fora da simulação; só controla `Camera*`) | **Muito Alta** (tudo real: fumaça, explosões, projéteis, 60 FPS) |
| **OBS Replay Buffer** (fluxo externo + G9.9k atual) | **Zero** | **Zero** | **Imediata** | **Máxima** (captura 100% fiel, zero risco ao jogo) |

---

### 12. Recomendação Honesta (Item 13)

**Recomendação direta: NÃO vale a pena implementar `B2` nem `B2-lite` ("Voltar no Tempo") agora.**

Motivos objetivos (`C`/`I`):
1. **Custo-benefício desfavorável:** `B2-lite` tem custo médio-alto e risco médio-alto de corromper o estado de `BoneController` / `Game3DModel` ao restaurar o ao vivo, **e ainda assim entrega um visual incompleto** (sem projéteis, sem fumaça/explosões animadas, e com buracos se alguma unidade ou `Wright Plane` foi desalocado nos 10 s).
2. **O que o Modo Diretor atual (`build/g99k.exe`) já entrega para o trailer:**
   - Câmera livre 3 eixos + FOV + velocidade ajustável + HUD limpo estilo batalha (ocultável com `H`);
   - Pausa real (`F8`/`P`) com cena 3D congelada para planos *bullet-time* em 360°;
   - `ORBIT` (com `AUTO ORBIT` em 3 velocidades) e `FOLLOW` suave em esquadrões, herói, cavalaria e `Wright Plane`, com nome real e marcador azul/vermelho.
3. **O fluxo prático superior:** usar **OBS Replay Buffer** (15–30 s em RAM) combinado com a **G9.9k atual** resolve a captura sem perder momentos épicos, com 100% de fidelidade visual (explosões, chuva, fumaça, projéteis). Se ainda quiser elevar o nível cinematográfico dentro do jogo com baixo risco, o próximo investimento mais rentável seria **Keyframes de câmera** (opção iv) — e, como prioridade geral do projeto, **G10.3 (Áudio)** traz um impacto infinitamente maior no trailer do que um replay mudo e sem partículas.

---

### 13. Caso Você Ainda Queira Testar `B2-lite` — Plano Mínimo em Subetapas (só sob sua aprovação)

Se mesmo com as limitações acima você decidir experimentar `B2-lite` para planos limpos (ex.: carga de cavalaria):

| Subetapa | Escopo | Critério de Aceite |
|---|---|---|
| **G9.9l-1 (Prova de pose + posição em 1 esquadrão)** | Gravar buffer circular de 5 s (`pos`, `rot`, `vis`, `SkeletonBlendPose::curTime/blendTime/toAnim`) apenas de `CWModel` sem troca de clipe destrutiva; na pausa, reaplicar em loop e restaurar `T_live` ao sair. | Repetir **5 s de uma carga de cavalaria duas vezes** (uma em plano aberto e outra rente ao chão) sem unidades deslizando, sem crash e retomando o ao vivo sem teletransporte. |
| **G9.9l-2 (Controles de scrub + ocultação de `Effect` congelado)** | Comandos remapeáveis (`voltar 5 s`, `tocar/pausar`, `quadro a quadro`, `loop`), opção de ocultar partículas congeladas durante o replay e proteção contra `CWModel` destruídos (gancho em destrutor ou chave composta). | 10 s de batalha com mortes no meio sem crash, alternância `ORBIT`/`FOLLOW` durante o replay e restauração limpa de `T_live`. |

---

## Lista de Funções, Classes e Endereços Confirmados (`C` em `liborigingame.so`)

- `GameObjects::gameModels`: `0x1833478` · `GameObjects::gameDisplayObjects`: `0x1833888` · `GameObjects::gameObjects`: `0x1833270`
- `GameObjects::update()`: `0x1106870` · `GameObjects::paused`: `0x16e2610`
- `Object3D::getPosition()`: `0xac3fa0` (`+0x98`) · `setRotation(fff)`: `0xb08710` (`+0xc0`, dirty `+0xb0 |= 0x1780`) · `setScale(fff)`: `0xb08bd0` (`+0xa4`, dirty `+0xb1 |= 0x10`)
- `Model::getAnimationTimeRemaining()`: `0xd59540` (vtable `+0x8a8` → `BoneController*`)
- `BoneController::setCurrentAnimationTime(float, float)`: `0xaed6e0` · `_advanceWithinStep(float*)`: `0xaedd00` · `_executeCallbacks(...)`: `0xaedd60` · `headPose`: `+0x40`
- `SkeletonBlendPose::advance(float)`: `0xae7230` (`+0x00 fromAnim`, `+0x08 toAnim`, `+0x10 blendDur`, `+0x14 blendTime`, `+0x38 curTime`, `+0x3c endTime`, `+0x44 done`)
- `Game3DModel::updateAnimation()`: `0x10b1f80` · `bloodParticleSystem`: `0x18329e0`
- `Effect` (`0xdd6ab0`..`0xddd0b0`), `ParticleSystem` (`0xd107c0`..`0xd16c90`), `BloodEffects` (`0xde6d60`..`0xde7090`)
- `Projectile` (`0x10141a0`), `Game3DProjectile` (`0x10c68f0`)
- `MathUtility::randomSeed`: `0x18180a4` · `GameActionReplay`: `0x112a420`..`0x112b2e0`

---

## Integridade

- Nenhum código alterado; nenhuma build gerada; nenhum jogo aberto; nenhum commit, push ou upload.
- Hashes conferidos antes e depois: `kroma-studio` **28/28 OK**; protegidos **126/128 OK** (apenas `run/data/internal/data.fm` e `run/controls.ini` dos testes físicos anteriores do usuário).
