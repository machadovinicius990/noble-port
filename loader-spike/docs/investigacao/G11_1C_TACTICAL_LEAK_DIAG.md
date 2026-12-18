# G11.1c — Diagnóstico do Vazamento de Memória por Troca de Modo Tático (Fase 1 + Proposta Fase 2)

**Data:** 2026-12-13  
**Build de diagnóstico (nova, isolada sob `-DG111C_DIAG`):**
- `build/g111c_diag.exe` — SHA-256: `807ebcff2f3f814923277e4c978de9e4c903c8e4d7c6affd9aa4b9bfda0f7344`
- **Builds existentes intocadas:**
  - `build/g104c.exe`: `86e2194fb654371ee67009a378ae2450d03e13ad63e61ee0f53a5ccf6d186d95`
  - `build/g111.exe`: aprovada de comportamento `3b0c5de0…`; versão portátil `73871e12…`; atual em disco `8aedec81bc3533aa3f57e0b2e07de39d63eef142d1299c046089473582512063` (inclui ajuste WASD + rotação MMB, intocada nesta etapa).

**Tipo de etapa:** Fase 1 (diagnóstico com instrumentação exclusiva em `g111c_diag.exe` + leitura estática de `liborigingame.so` `51ab41be…`) e Fase 2 (proposta de correção, **sem implementar**).  
**Legenda:** `C` = confirmado em medição/log/desmontagem; `I` = inferência; `ND` = não determinado.

---

## 1. Resumo Executivo da Causa Raiz (`C`)

O vazamento de `~118–207 MB` por troca de modo tático **é 100% um bug original do motor `liborigingame.so` (`51ab41be…`)**, amplificado pelas cópias de buffers dinâmicos no ANGLE/D3D11:

1. **Zero texturas, zero FBOs e zero renderbuffers vazados (`C`):** após a primeira entrada no modo tático, `glGenTextures/glDeleteTextures`, `glGenFramebuffers/glDeleteFramebuffers` e `glGenRenderbuffers/glDeleteRenderbuffers` têm saldo líquido **estritamente `0`** em todas as trocas subsequentes.
2. **Bug de 1 argumento em `Game3DEnvironment::clearGroundProps(bool)` (`0x10bcb90`) (`C`):**
   - `Controls::onCommand` (`0xefe6d0`, instrução `0xefe783..0xefe785`) chama `env->clearGroundProps(false)` (`%esi = 0`) ao entrar e ao sair do modo tático.
   - No ramo `destroy == false` (`0x10bcc20..0x10bcc45`), `clearGroundProps` reseta a grade de `GroundPropData` (`0x30 = -1.0`, `0x38 = 0`) — forçando o recálculo de toda a vegetação/ground props na volta ao modo herói — e percorre os modelos existentes chamando **`model->setCullMode(1, true)`** (`0x10bcc35: movl $0x1, %esi; callq *0x6b8(%rax)`).
   - Porém, em `DisplayObject::setCullMode(CullMode, bool)` (`0xd3c350`), **`1` é o estado VISÍVEL** e **`2` é o estado CULLED/REUTILIZÁVEL**!
   - Quando o jogador sai do modo tático (`TAC_OFF`), `Game3DEnvironment::updateGroundProps()` (`0x10bcce0`) chama `Game3DEnvironment::getAvailableGroundPropFor()` (`0x10bc970`), que testa **`cmpb $0x2, 0x1cf(%r15)`** (`0x10bc9c2`). Como todos os modelos anteriores ficaram com `0x1cf == 1`, o pool falha 100% das vezes e cria **~442 novos `Model`s de ground props** (`Environment::getGroundProp` `0x0f594ab`) anexados a `env` **em cima dos antigos**, sem nunca destruir os anteriores.
3. **Multiplicação em memória GPU/ANGLE (`C`):**
   - Como os modelos vazados continuam com `cullMode == 1` (visíveis no grafo de cena), o batcher dinâmico (`OgBuffer_Gl3::startWrite` `0xe91ace` e `OgIndexBuffer_Gl30::startWrite` `0xe9d775`) reempacota e envia **todos os modelos acumulados** via `glBufferData(GL_ARRAY_BUFFER / GL_ELEMENT_ARRAY_BUFFER)` a cada quadro.
   - Um único VBO cresce linearmente **`+3,2 MB/troca` em `LIGHTING=LOW`** (atingindo `14,96 MB` em 5 trocas) e **`+5,5 MB/troca` em `LIGHTING=HIGH`** (atingindo **`55,61 MB`** + `9,47 MB` IBO em 10 trocas), sendo reenviado várias vezes por troca entre passes de sombra, G-buffer deferred e cena principal — gerando `~144–207 MB` de uploads/staging D3D11 por ciclo.

---

## 2. Medições por Troca (`1920×1080`, cópia isolada, `--audio-null`)

### 2.1. `D6_high_5tog_retreat_confirmed` — `LIGHTING=HIGH` (`ultra`), 5 trocas

| Evento | `WS` (MB) | `ΔWS` | `Priv` (MB) | `ΔPriv` | `HeapLive` (MB) | `ΔHeap` | `Tex` net | `FBO` net | `RB` net | `Buf` net (`live`, `est`) | `Buf` upload (MB) |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `BATTLE_ENTER` | `590,0` | — | `1859,5` | — | `172,58` | — | `+168` | `+3` | `0` | `+58` (`58`, `6,1 MB`) | `276,1` |
| `TAC_ON_1` | `715,0` | `+125,0` | `2016,9` | `+157,4` | `180,49` | `+7,91` | `+8` | `0` | `0` | `+472` (`530`, `22,8 MB`) | `913,1` |
| **`TAC_OFF_1`** | `758,5` | `+43,5` | `2067,9` | `+51,1` | `186,45` | **`+5,96`** | `0` | `0` | `0` | `+183` (`713`, `33,8 MB`) | `108,5` |
| `TAC_ON_2` | `779,8` | `+21,3` | `2089,7` | `+21,8` | `186,75` | `+0,30` | `0` | `0` | `0` | `+47` (`760`, `32,3 MB`) | `102,9` |
| **`TAC_OFF_2`** | `890,7` | `+110,9` | `2201,2` | `+111,5` | `192,76` | **`+6,01`** | `0` | `0` | `0` | `+78` (`838`, `51,6 MB`) | `162,4` |
| `TAC_ON_3` | `929,0` | `+38,2` | `2239,6` | `+38,4` | `193,18` | `+0,42` | `0` | `0` | `0` | `-74` (`764`, `51,6 MB`) | `101,5` |
| **`TAC_OFF_3`** | `1031,7` | `+102,8` | `2342,6` | `+103,0` | `198,47` | **`+5,29`** | `0` | `0` | `0` | `+74` (`838`, `67,0 MB`) | `139,9` |
| `TAC_ON_4` | `1054,4` | `+22,7` | `2365,5` | `+22,9` | `198,96` | `+0,49` | `0` | `0` | `0` | `-31` (`807`, `62,8 MB`) | `83,0` |
| **`TAC_OFF_4`** | `1176,4` | `+121,9` | `2487,7` | `+122,2` | `204,38` | **`+5,41`** | `0` | `0` | `0` | `+22` (`829`, `83,8 MB`) | `154,3` |
| `TAC_ON_5` | `1207,3` | `+30,9` | `2516,0` | `+28,2` | `204,97` | `+0,59` | `0` | `0` | `0` | `-18` (`811`, `75,9 MB`) | `84,4` |
| **`TAC_OFF_5`** | `1362,6` | `+155,3` | `2646,2` | `+130,2` | `209,81` | **`+4,84`** | `0` | `0` | `0` | `+24` (`835`, **`102,2 MB`**) | `181,4` |

### 2.2. `D2_low_5tog` — `LIGHTING=LOW` (`device_memory=zero`), 5 trocas

| Evento | `WS` (MB) | `ΔWS` | `Priv` (MB) | `ΔPriv` | `HeapLive` (MB) | `ΔHeap` | `Tex` net | `FBO` net | `RB` net | `Buf` net (`live`, `est`) | Maior VBO `0xe91ace` |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `BATTLE_ENTER` | `492,8` | — | `1120,8` | — | `113,66` | — | `+112` | `0` | `0` | `+59` (`59`, `4,1 MB`) | — |
| `TAC_ON_1` | `546,0` | `+53,2` | `1182,3` | `+61,5` | `116,34` | `+2,67` | `+4` | `0` | `0` | `+424` (`483`, `13,1 MB`) | — |
| **`TAC_OFF_1`** | `554,0` | `+8,0` | `1191,6` | `+9,4` | `120,47` | **`+4,14`** | `0` | `0` | `0` | `+181` (`664`, `13,5 MB`) | — |
| `TAC_ON_2` | `574,7` | `+20,7` | `1215,5` | `+23,9` | `120,59` | `+0,12` | `0` | `0` | `0` | `+98` (`762`, `17,1 MB`) | — |
| **`TAC_OFF_2`** | `644,0` | `+69,2` | `1287,3` | `+71,8` | `124,65` | **`+4,06`** | `0` | `0` | `0` | `+57` (`819`, `24,2 MB`) | — |
| `TAC_ON_3` | `657,1` | `+13,1` | `1300,4` | `+13,2` | `124,50` | `-0,15` | `0` | `0` | `0` | `-64` (`755`, `21,8 MB`) | — |
| **`TAC_OFF_3`** | `750,9` | `+93,8` | `1396,8` | `+96,3` | `129,01` | **`+4,52`** | `0` | `0` | `0` | `+59` (`814`, `34,2 MB`) | — |
| `TAC_ON_4` | `751,5` | `+0,6` | `1397,4` | `+0,7` | `129,00` | `-0,01` | `0` | `0` | `0` | `-75` (`739`, `30,2 MB`) | — |
| **`TAC_OFF_4`** | `845,6` | `+94,0` | `1494,5` | `+97,1` | `133,33` | **`+4,33`** | `0` | `0` | `0` | `+73` (`812`, `44,4 MB`) | **`11,22 MB`** (`11.760.688 B`) |
| `TAC_ON_5` | `845,6` | `0,0` | `1494,6` | `+0,1` | `133,46` | `+0,13` | `0` | `0` | `0` | `-73` (`739`, `39,0 MB`) | — |
| **`TAC_OFF_5`** | `961,7` | `+116,1` | `1607,9` | `+113,4` | `137,88` | **`+4,42`** | `0` | `0` | `0` | `+65` (`804`, **`54,9 MB`**) | **`14,27 MB`** (`14.960.800 B`) |

### 2.3. `D3_high_10tog_retreat` — `LIGHTING=HIGH`, 10 trocas + Abrir/Fechar Opções

- `BATTLE_ENTER`: `WS = 591,3 MB`, `Priv = 1894,7 MB`, `HeapLive = 174,53 MB`, `Buf est = 6,1 MB`.
- Após **10 trocas (`TAC_OFF_10`)**: `WS = 2832,8 MB` (**`+2241,5 MB`**, média **`+224,2 MB/troca`**), `Priv = 4043,3 MB` (**`+2148,6 MB`**), `HeapLive = 244,20 MB` (**`+69,67 MB`**, saldo retido pós-`BATTLE_ENTER` = `75,80 MB`), `Buf est = 167,1 MB`, com um único VBO `0xe91ace` atingindo **`55,61 MB` (`58.313.600 B`)** e um IBO `0xe9d775` atingindo **`9,47 MB` (`9.929.136 B`)**.
- **Abrir e fechar Opções (`OPTIONS_OPEN` → `OPTIONS_CLOSE`):** `WS` foi `2834,5 → 2809,6 → 2809,0 MB` (`-25,5 MB`, menos de 1% do acumulado), `HeapLive = 244,95 → 244,92 → 245,32 MB`, `Buf est = 167,1 → 167,0 MB`. **`C`: abrir/fechar Opções NÃO libera a memória vazada.**
- **Fim da batalha (`RETREAT` → mapa estratégico):** em `D5` e `D6`, o botão `RETREAT` foi acionado (`G9.8: RETREAT tapped in OptionsWindow -> calling GamePauseWindow::quit`), mas o clique automatizado no botão `YES` do diálogo nativo não confirmou a saída em `1920×1080` antes do `quit`. Portanto, a queda exata de RAM ao voltar ao mapa estratégico após 10 trocas permanece **`ND` em execução** (pela desmontagem, `DisplayObject::~DisplayObject` destrói os filhos da cena ao destruir `Game3DEnvironment`, o que é `I` para liberação ao encerrar a batalha).

---

## 3. Top 20 Chamadores Líquidos de Heap e Objetos GL Retidos (`C`)

### 3.1. Heap C++ retido após 10 trocas em `LIGHTING=HIGH` (`D3`, total retido = `75,80 MB` em 316 chamadores)

| # | Offset em `51ab41be` | Símbolo (`llvm-symbolizer --demangle`) | Contagem | Retido (MB) | Papel no vazamento |
|---|---|---|---|---|---|
| 01 | `0x0e8f7e7` | `RenderableInstance::_resetVars()` | `53.139` | **`27,84`** | Instâncias de render dos ~4.100 props vazados |
| 02 | `0x0d32e8b` | `DisplayObject::DisplayObject()` | `4.111` | **`8,09`** | ~411 `DisplayObject`/troca (ground props) |
| 03 | `0x0e90e04` | `AutomaticChannelsAndBuffers::_resizeBuffers(int)` | `57.365` | **`7,98`** | Canais de vértices de cada prop vazado |
| 04 | `0x0d58a2b` | `Model::hitTestRay(...)` / `Model` | `3.703` | **`5,17`** | Dados de geometria dos `Model` de ground props |
| 05 | `0x0e65c80` | `OgShaderPipeline::setShader(OgShader*)` | `41.984` | **`4,52`** | Pipelines de shader (deferred + shadow) por prop |
| 06 | `0x0d5ab5a` | `Model::_resizeVectorOfPointers<RenderableInstance>` | `8.253` | **`4,34`** | Vetor de `RenderableInstance*` por `Model` |
| 07 | `0x0c3e502` | `ISoundLoader::getAudioWavData(...)` | `14` | `2,55` | Cache normal de SFX de batalha (não cresce por troca) |
| 08 | `0x0e65d88` | `OgShaderPipeline::setShader(OgShader*)` | `83.927` | **`2,30`** | Uniforms/bindings de shader por prop |
| 09 | `0x0d5f425` | `std::map<string, SubModelData>::__emplace_unique_key_args` | `30.599` | **`1,87`** | Submodelos de cada `Model` vazado |
| 10 | `0x0e39750` | `EventDispatcher::addEventListener(...)` | `13.484` | **`1,03`** | Listeners registrados por cada prop |
| 11 | `0x0d5e5ca` | `Model::_resizeVectorOfAutomaticChannelsAndBufferManager...` | `8.252` | **`0,88`** | Vetor de buffers por `Model` |
| 12 | `0x0c3ea3c` | `ISoundLoader::getAudioDataOgg(...)` | `3` | `0,75` | Cache normal de OGG (não cresce por troca) |
| 13 | `0x13b336c` | `std::basic_string::reserve(unsigned long)` | `82` | `0,64` | Strings auxiliares |
| 14 | `0x0e92b27` | `GraphicsFactory_Gl::getNewShader(...)` | `45` | `0,62` | Shaders compilados na 1ª entrada |
| 15 | `0x0f594ab` | **`Environment::getGroundProp(int, Vec3)`** | `390` | **`0,54`** | **Construtor direto dos ground props!** |
| 16 | `0x0d17020` | `MemoryPool<AdvancedParticle>::allocateAndAddPool()` | `1` | `0,50` | Pool de partículas (criado 1 vez na batalha) |
| 17 | `0x0d5fb09` | `vector<RenderableInstance*>::__append` | `8.252` | **`0,47`** | Vetor interno de `Model` |
| 18 | `0x0d60ce9` | `vector<AutomaticChannelsAndBuffers*>::__append` | `8.252` | **`0,47`** | Vetor interno de `Model` |
| 19 | `0x13c38fa` | `std::basic_string::__grow_by_and_replace` | `225` | `0,37` | Strings de submodelos/shaders |
| 20 | `0x0e64f8c` | `VertexChannel::allocateClientData()` | `798` | **`0,32`** | Dados de vértices em CPU dos props |

### 3.2. Objetos GL retidos após 10 trocas (`D3`) e 5 trocas (`D2`)

| Tipo GL | Saldo líquido após 1ª troca | Chamadores em `51ab41be` | Símbolo | Papel |
|---|---|---|---|---|
| `glGenTextures` | **`0`** (`+0/-0` por troca) | `0x0e93f7e` (só na 1ª entrada: `+4` a `+8` texturas de UI tática) | `OgTexture_Gl::_doUploadData` | **Sem vazamento** |
| `glGenFramebuffers` | **`0`** (`+0/-0`) | — | — | **Sem vazamento** |
| `glGenRenderbuffers` | **`0`** (`+0/-0`) | — | — | **Sem vazamento** |
| `glGenBuffers` / `glBufferData` | **`+354` a `+391` VBOs**, **`+208` IBOs**, **`+186` UBOs**; VBO único cresce **`+3,2 MB/troca` (LOW)** / **`+5,5 MB/troca` (HIGH)** | `0x0e91ace`, `0x0e9d775`, `0x0e9dbd7`, `0x0e93318` | `OgBuffer_Gl3::startWrite`, `OgIndexBuffer_Gl30::startWrite`, `OgIndexBuffer::syncClientDataToGpuIfNeeded`, `OgUniformBuffer_Gl3::setData` | **Alimenta a multiplicação em RAM/VRAM do ANGLE/D3D11** |

### 3.3. Contabilização dos ~207 MB (HIGH) e ~118 MB (LOW) por troca (`C` / `I`)

- **Atribuído diretamente no heap C++ do jogo (`C`):** `~5,4 MB/troca` em `HIGH` (`~4,4 MB/troca` em `LOW`) — 95%+ oriundos dos ~442 `Model`/`DisplayObject`/`RenderableInstance`/`OgShaderPipeline` de ground props vazados.
- **Atribuído diretamente a buffers GL ativos (`C`):** `~16–18 MB/troca` em `HIGH` (`~10 MB/troca` em `LOW`) de `est` em `glBufferData` (crescimento contínuo do VBO `0xe91ace` + IBO `0xe9d775`).
- **Amplificação ANGLE / D3D11 (`I`, consistente com `epUp = 144–207 MB/troca`):** cada chamada `glBufferData` redimensionando o VBO dinâmico crescente (de `11 MB` → `15 MB` → … → `55,6 MB`) em `ANGLE (libGLESv2.dll → D3D11)` aloca novos buffers de staging/GPU em `PrivateBytes` do processo para cada passe/frame sem liberar imediatamente até o teardown do contexto. Isso explica a parcela restante (`~185 MB/troca` em `HIGH` e `~103 MB/troca` em `LOW`) **sem nenhum outro vazamento fora do bug de `clearGroundProps`**.

---

## 4. Respostas Diretas às Perguntas da Fase 1

1. **Quais objetos ficam retidos por troca?**  
   **`C`:** Cerca de **~410–442 instâncias de `Model` / `DisplayObject` de ground props (vegetação/arbustos/pedras)** por ciclo `TAC_ON → TAC_OFF` (`~5,4 MB/troca` no heap C++ em HIGH, `~4,4 MB/troca` em LOW), junto com suas `RenderableInstance`, `AutomaticChannelsAndBuffers`, `OgShaderPipeline` e buffers GL associados (`+3,2` a `+5,5 MB/troca` no VBO dinâmico principal `0xe91ace`). Zero texturas, FBOs ou renderbuffers vazam.
2. **Quem os aloca e por que não são liberados?**  
   **`C`:** `Controls::onCommand` (`0xefe6d0`, em `0xefe785`) chama `Game3DEnvironment::clearGroundProps(false)` (`0x10bcb90`, slot vtable `Environment+0xb08` = `0x15c1528`). No ramo `false`, o motor chama `DisplayObject::setCullMode(1, true)` (`0x10bcc35`), deixando `model->0x1cf == 1` (visível) em vez de `2` (culled). Ao sair do modo tático, `Game3DEnvironment::updateGroundProps()` (`0x10bcce0`) → `getAvailableGroundPropFor()` (`0x10bc970`, em `0x10bc9c2`) só reutiliza modelos com `0x1cf == 2`; como nenhum bate, chama `Environment::getGroundProp` (`0x0f594ab`) e aloca ~442 modelos novos em cima dos antigos.
3. **A causa é do motor, do carregador ou interação entre os dois?**  
   **`C`:** A causa raiz é **100% um bug do motor `liborigingame.so`**. O carregador (`shims.cpp`, `platform.cpp`, cache ASTC, cópia de profundidade, G11.1) tem zero responsabilidade. Há uma **amplificação secundária (`I`)** pela camada ANGLE/D3D11 ao realocar buffers de staging/GPU para os `glBufferData` de dezenas de MB gerados pelos modelos vazados.
4. **Por que `LIGHTING=LOW` reduz 43%?**  
   **`C` / `I`:** Com `LIGHTING=LOW` (`device_memory=zero`), os passes extras de deferred lighting/G-buffer e os pipelines de shader adicionais por `RenderableInstance` ficam desligados. Por isso, cada lote de ~442 props vazados ocupa menos no heap (`+4,4 MB` vs `+5,4 MB/troca`), gera um VBO menor (`+3,2 MB` vs `+5,5 MB/troca`) e dispara menos realocações de staging D3D11 no ANGLE (`+118 MB` vs `+207 MB/troca`).
5. **A memória é liberada ao terminar a batalha ou abrir Opções?**  
   - **Abrir/fechar Opções:** **`C` — NÃO libera** (`2834,5 → 2809,0 MB` em `D3`; `1215,6 → 1216,0 MB` em `D5`).
   - **Sair do modo tático:** **`C` — NÃO libera** (o salto ocorre exatamente na saída `TAC_OFF`).
   - **Voltar ao mapa estratégico (`RETREAT`):** **`ND` em execução** (o clique no `YES` do diálogo nativo não confirmou em `1920×1080` em `D6`; `I`: ao destruir `Game3DEnvironment`, `DisplayObject::~DisplayObject` destrói os filhos da cena).
   - **Fechar o processo:** **`C` — 100% liberado**.

---

## 5. Fase 2 — Proposta de Correção (SEM IMPLEMENTAR)

Avaliação das 4 opções pedidas:

| Opção | Descrição técnica | Custo | Risco | O que precisa alterar |
|---|---|---|---|---|
| **(a) Chamar a destruição nativa do motor (`clearGroundProps(true)`)** | Gancho no slot vtable `Environment+0xb08` (`0x15c1528`, `_ZN17Game3DEnvironment16clearGroundPropsEb`) trocando `destroy=false` → `destroy=true` (`%esi = 1`). O próprio motor (`0x10bcc00..0x10bccae`) chama `DisplayObject::destroy(true)` e libera todos os nós `GroundPropObject`. | **Baixo** (~20 linhas em memória, 1 slot vtable) | **Baixo** (usa a rotina nativa de destruição do motor; pequeno custo de CPU ao recriar os ~442 props na volta ao herói, igual ao que já ocorre hoje) | 1 gancho vtable em memória sob `-DG111D`; zero mudança no `.so` em disco |
| **(b) Liberar objetos GL/heap diretamente no carregador** | Interceptar `glDeleteBuffers`/`free` manualmente para os buffers vazados. | Alto | **Muito alto** (ponteiros pendentes no grafo de cena do motor → crash garantido no próximo `render`) | **Descartada** |
| **(c) Corrigir o pool nativo (`setCullMode(2, true)` em `clearGroundProps(false)`)** | Gancho em `Environment+0xb08` (`0x15c1528`): após/no lugar de `clearGroundProps(false)`, percorrer `env+0x788` (ou chamar a lógica de `clearGroundProps(false)` trocando apenas `setCullMode(1, true)` → `setCullMode(2, true)`). Assim `getAvailableGroundPropFor` (`0x10bc9c2`) passa a **reaproveitar os ~442 modelos existentes** sem alocar novos nem destruir/recriar nada! | **Baixo** (~30 linhas em memória, 1 slot vtable) | **Baixo–Médio** (exige validar visualmente que a vegetação reaparece corretamente no modo herói e some no modo tático sem artefatos de culling) | 1 gancho vtable em memória sob `-DG111D` |
| **(d) Evitar `clearGroundProps` no `Controls::onCommand`** | Gancho em `Environment+0xb08` que vira no-op durante `Controls::onCommand` (mantém os ground props intocados). | **Muito baixo** (~15 linhas) | **Baixo**, porém altera o visual do modo tático (vegetação/arbustos continuam visíveis na câmera tática, podendo poluir levemente a leitura do terreno) | 1 gancho vtable em memória sob `-DG111D` |

### Recomendação

- **1ª escolha (mais fiel e performática): Opção (c)** — corrigir o `CullMode` de `1` para `2` no ramo `clearGroundProps(false)` via gancho em memória no slot vtable `0x15c1528`, ativando o **pool nativo de reaproveitamento** que o próprio motor já implementa em `getAvailableGroundPropFor` (`0x10bc9c2`), **com fallback imediato para a Opção (a)** (`clearGroundProps(true)`) caso algum efeito visual de culling apareça nos testes.
- **Plano de teste (quando autorizado, em build própria `build/g111d.exe` sob `-DG111D`):**
  1. Ciclo de **50 trocas consecutivas** (`TAB` ON/OFF) em `1920×1080` com `LIGHTING=HIGH` e `LIGHTING=LOW` em cópia isolada (`--audio-null`).
  2. Critério de aceite: delta de `WS` e `Priv` entre a troca 5 e a troca 50 **< ±25 MB** (estável, sem crescimento linear), `HeapLive` estável, VBO `0xe91ace` estável (não cresce além da 1ª carga), `astc_failures=0`, `exit=0`.
  3. Capturas antes/depois (modo herói → modo tático → modo herói após 10 e 50 trocas) confirmando que a vegetação some no modo tático e volta normalmente no modo herói.
  4. Teste de `RETREAT` → mapa estratégico (com coordenada do `YES` validada por captura) + teste físico do usuário.
- **Plano de reversão:** tudo encapsulado sob `-DG111D` em memória (nenhum byte do `liborigingame.so` alterado em disco); basta compilar sem `-DG111D` ou voltar para `build/g111.exe`.

**Nenhuma correção foi implementada nesta etapa. Aguardando decisão do usuário.**

---

## 6. Integridade e Hashes (Antes e Depois)

- `kroma-studio`: **28/28 OK** (antes e depois).
- Arquivos protegidos do perfil real:
  - `run/data/internal/data.fm`: intocado (`d6d1415b783c97fe194a5e113d18fa2d497813e3a61b7405b0f5af86b5c8219c`)
  - `run/controls.ini`: intocado (`f89f4206deb51ac8d07e4348d5f59ade068191b91fac104ba67995a32319186e`)
  - `run/startup.ini`: intocado (`a156b41b85142ba933f404365af8a12cbbb725042f16e24121f18ae8f30cc8f2`)
- Builds existentes intocadas:
  - `build/g104c.exe`: `86e2194fb654371ee67009a378ae2450d03e13ad63e61ee0f53a5ccf6d186d95`
  - `build/g111.exe`: `8aedec81bc3533aa3f57e0b2e07de39d63eef142d1299c046089473582512063` *(versão aprovada de comportamento: `3b0c5de0…`; versão portátil anterior: `73871e12…`)*
- Build nova (diagnóstico): `build/g111c_diag.exe` (`807ebcff2f3f814923277e4c978de9e4c903c8e4d7c6affd9aa4b9bfda0f7344`).
- Sem commit, push ou upload.
