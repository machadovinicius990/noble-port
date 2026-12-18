# G7.1 — Estudo dos gráficos do jogo original no carregador

Data: 29/11. **Somente leitura.** Nada foi compilado, executado ou alterado. Criados só este relatório, a tabela [G7_1_GRAPHICS_OPTIONS.csv](G7_1_GRAPHICS_OPTIONS.csv) e `G7_1_HASHES.sha256`.

**Base:**
- Biblioteca x86-64 `51ab41be…d43b` e `build/g66loader-g66d-09734ba1.exe` `09734ba1…`, conferidas por hash.
- Ferramentas: Ghidra (programa x86-64, só decompilação), `llvm-nm`, `llvm-objdump`, `llvm-readelf`, `llvm-readobj`, Python só de leitura. Textos do jogo lidos do APK em memória.
- Logs já existentes (G3 a G6.9). Nenhuma execução foi refeita.
- O código-fonte do carregador lido é o atual (G6.9). As partes citadas (sono, GL, JNI) são anteriores.

Endereços são os do ELF; no Ghidra, some 0x100000. **[C]** lido no código ou no log; **[I]** inferência; **[ND]** não determinado.

## 1. Resumo
1. **O jogo não roda a 30 fps: roda a 21,4**, e o relógio da batalha anda a cerca de **71%** da velocidade [C]. Causa provável: o `Sleep` do carregador com o relógio padrão do Windows, de 15,6 ms [I forte].
2. **O 60 fps existe no original** (`Player::highFpsSetting` → `Global::setFps(60)`) [C], mas **nenhuma linha de menu o oferece nesta biblioteca** [C].
3. **A maior perda gráfica vem do carregador:** `getRAM()` responde **0** [C]. Com isso o original proíbe sombras (pede mais de 300) e a luz deferred (pede 600 ou mais).
4. **Shaders e texturas:** 0 falhas de shader, programa e ASTC em todas as estatísticas de log [C].
5. **Noble Inspector:** útil para modelo, textura e fórmulas isoladas. **Não serve** para comparar a luz do carregador com a do original.

## 2. Como o renderizador do carregador funciona hoje
- **API:** o jogo chama GLES3/EGL; o carregador entrega ao ANGLE (pasta do Steam CEF, versão 2.1.23105), que usa Direct3D 11 na RX 580 [C: `logs/g69/run-1.log` linhas 6 e 281].
- **Superfície:** cor 8/8/8, profundidade 24, stencil 8, 1280×720, sem MSAA pedido [C: linha 284, códigos EGL em decimal].
- **Texturas:** o ANGLE não tem ASTC. O carregador anuncia a extensão e descomprime para RGBA8/SRGB8 na CPU, no envio [C: `src/platform.cpp`, caminho ASTC]. Custa CPU na carga e mais memória de vídeo (ASTC 4×4 usa 8 bits por pixel; RGBA8, 32).
- **Thread:** uma só para jogo e render, `OSPlugin::gameThreadAndRenderThread` [C: log].
- **Troca de quadro:** `eglSwapBuffers` direto ao ANGLE. A biblioteca não importa `eglSwapInterval` e o carregador não o chama [C].

## 3. Limite de FPS

### 3.1 Onde está
| Camada | O que faz | Grau |
|---|---|---|
| Jogo | `Global::setFps(int)` (0xb9dd60) grava `fps`, o período em µs e os ajustes 30↔60 | [C] |
| Jogo, partida | 30 em `onBootUpFromMainThread` (0xcc5ceb) e em `configureGlobalGraphicsStates` (0x1249610) | [C] |
| Jogo, perfil | `Player::load` (0xf3a033): `highFpsSetting` diferente de 0 → 60; senão 30 | [C] |
| Laço | Se sobrou tempo, `Threads::sleepUSeconds(período − gasto)` (0xcc6844) → `sleep_for` → `nanosleep` | [C] |
| Vsync do Android | Não usado: `shouldThrottleByGpuRefreshWhenSingleGameAndRenderThread` devolve 0 (0xcc7180) | [C] |
| Carregador | `sh_nanosleep` → `Sleep` em ms arredondados para cima (`src/shims.cpp:410`). O executável não importa `timeBeginPeriod` nem `winmm` | [C] |
| ANGLE | Intervalo de troca padrão (1); monitor a 180 Hz | 180 Hz [C]; efeito [ND] |

### 3.2 Medida nos logs antigos
- **Batalha: 21,4–21,6 fps** em quase todas as janelas de 5 s medidas (G6.8 e G6.9). Quadros a 45–48 ms (G6.7, `run-4.log`). 3 × 15,6 ms = 46,9 ms.
- As 49 execuções com estatística listadas ficaram entre 15,9 e 21,2 fps de média, **inclusive uma de 1 h** (76.254 quadros em 3.600 s).
- 46,9 ms não é múltiplo do passo do monitor (5,56 ms).
- **Relógio da batalha:** G6.7 `run-6`, de 1:42 a 1:26 (16 s) em 22,7 s reais, com 476 quadros (29,8 por segundo do jogo). G6.9, de 2:02 a 1:43 (19 s) em 26,7 s reais. A simulação conta 30 quadros por segundo, então tudo anda a cerca de **71%**.

**Causa [I forte]:** o jogo pede um sono menor que 33 ms e o Windows acorda no passo seguinte de 15,6 ms. Depois de dormir, o laço zera a sobra (0xcc65ee), então o atraso não é compensado. Falta provar com uma execução com relógio de 1 ms.

### 3.3 60 fps pelo caminho original
**Viável em princípio, com duas condições.**
- **Código pronto [C]:** `setFps(60)`, `frameModulus30Fps`, `fpsFrom30Modifier`, `is30FPSFrame`, a opção salva, o rótulo `label_fps` e o aviso `message_60_fps_not_supported` ("This device can't activate 60 FPS!").
- **Condição 1:** corrigir antes a precisão do sono. Com o relógio atual, um pedido de 60 cairia em passos de 15,6 ou 31,2 ms; a 31,2 ms o jogo andaria a cerca de 53% [I].
- **Condição 2:** quadro abaixo de 16,7 ms de custo: **[ND]**. Nenhum log mede o custo sem o sono.

**Armadilhas [C]:**
- `GameOptionsList::optionChanged` (0x10e660f) recusa o 60 se `deviceDefaultFps` for menor que 60. Ele recebe sempre 30 em `configureGlobalGraphicsStates`. Uma linha de menu recolocada seria recusada com o aviso.
- `TopLayerCW::checkForAdPopUp` (0x11d4256) iguala `highFpsSetting` a "`defaultFps` é 60" e salva. Mudar só um dos dois pode ser desfeito.
- Ligar a economia de bateria volta a 30.

## 4. Opções gráficas
Tabela completa: [G7_1_GRAPHICS_OPTIONS.csv](G7_1_GRAPHICS_OPTIONS.csv).

### 4.1 Onde são salvas e lidas
- `Graphics::saveGraphicsOptions` (0xe88660) grava `bootup_graphics_prefs.dat`. O arquivo real, em `run/data/internal/`, tem `lighting|1`, `resolution|1`, `shadows_mode|0`, `reflections|2`, `ambient_occlusion|1`, `ssao|0` e as `shadowmap_*` [C].
- A partida lê o arquivo em `initializeAfterBasicInitialize` (0xe714f7) e aplica [C].
- `Profile::graphicsOptions`, `highFpsSetting`, `batterySaverOption` e `groundPropLevel` são registrados no perfil (`data.fm`) [C]. Os valores atuais são [ND]: o arquivo não é texto legível.

### 4.2 Por que algumas não aparecem
| Opção | Motivo | Grau |
|---|---|---|
| Reflexos, oclusão, `shadows_mode`, `shadowmap_*` (resolução, projeção, cascata, blur 1 e 2), FPS do motor | `configureGraphicsOptions` (0x12481b0) mostra todas (slot 0x288) e esconde essas nove (`hideOption`, slot 0x2b0) | [C] |
| FPS 30/60 | Nenhuma linha é criada: o rótulo 0x8e só é usado em `GameOptionsList::optionChanged`, e `highFpsSetting` não é referenciado em `addOptionsFor` | [C] |
| FPS do motor (`OPTION_FPS`) | Além de escondida, `applyOptions` compara o nome e não faz nada | [C] |
| Tela cheia | Só é criada com `formFactor` 2; o carregador responde `isTablet` falso, e dá 0. `OSPlugin::changeFullScreenMode` é vazia | [C] |
| Níveis de sombra | `n_shadows` aparece, mas só com "Off", porque a RAM informada é menor que 301 | [C] |
| Vsync, MSAA, tamanho da janela | Não há opção correspondente | [C] |

**Aba APP pelo código [C]:** idioma, som, música, login, notificações (condicional), economia de bateria, Iluminação, Resolução, Sombras e Nível de detalhes. **Não há captura da aba APP no carregador**, só de CONTROLS (`logs/g62-shots/run8-shot-01.png`). A tela real é [ND].

**Conflito com a referência:** a captura do celular `WhatsApp Image 2026-10-27 at 18.42.22.jpeg` mostra "QPS 60". A aba CONTROLES do mesmo conjunto tem linhas que esta biblioteca não cria ("Proteja-se", "Aim Atirar"). Provável versão ou jogo diferente [I]; a origem é [ND]. Ela **não** prova que esta versão oferece FPS.

### 4.3 A trava da RAM
- `AndroidOSPluginDevice` chama `getRAM()`; o carregador responde 0 (resposta padrão, `src/shims.cpp:917`). Log: `ram: 0` e `gpu power: 1` [C].
- **O `gpu power: 1` é trocado depois.** `Graphics::setHardwareInfo` (0xe86410) começa com 999 (0xe86706) e mantém esse valor para fabricante não reconhecido. O arquivo salvo combina com isso: `resolution|1` e `lighting|1` são padrões de GPU forte; com potência 1 seriam 0 e 0 [I forte].
- Fica preso o que depende da RAM:

| Precisa de | Recurso | Grau |
|---|---|---|
| RAM > 300 | sombras (`configureGraphicsOptions`, `applyOptions`) | [C] |
| RAM ≥ 600, GLES 3.0, potência > 2, sem texturas ETC alfa | luz deferred (`supportsDeferredLighting`, 0xe77490); dela dependem SSAO, escala de resolução e profundidade de campo | [C] |
| RAM ≥ 500 | abaixo disso, `File::defaultFileTags` recebe 0x18 (seleção de arquivos); sentido exato [ND] | [C] a escrita |
| RAM ≥ 551 | opção de motor 3, com densidade de tela alta; sentido [ND] | [C] a condição |
| — | partículas e profundidade de sombra dos modelos também leem RAM; efeito [ND] | [C] a leitura |

- O shader `DL_AdvancedLight3_DDO` e a macro `JAMIE` dependem só de potência ≥ 5; devem já estar configurados [I].

## 5. Erros e diferenças gráficas
| # | O que | Evidência | Origem | Grau |
|---|---|---|---|---|
| E1 | Jogo a 71% da velocidade, 21,4 fps | §3.2 | relógio do `Sleep` | efeito [C]; causa [I forte] |
| E2 | Sombras dinâmicas desligadas | `shadows_mode` 0 no arquivo; `logs/g67/evidence/08-cobertura.png` | RAM = 0 | [C] |
| E3 | Sem luz deferred | `supportsDeferredLighting` devolve 0 | RAM = 0 | [C] no código; estado em execução não lido |
| E4 | Travada de 0,4–1 s no primeiro disparo | `logs/g67/run-8-g66d.log`; G6.8 | shader, ASTC ou som | origem [ND] |
| E5 | Sem `GL_EXT_shader_framebuffer_fetch` | log, linha 283 | ANGLE | [C]; pelo G1, só `ShadowVolume` usa |
| E6 | CPU e memória extras com ASTC | `src/platform.cpp` | ANGLE sem ASTC | [C]; custo [ND] |
| E7 | Câmera dentro do herói junto a uma pedra | `logs/g69/shots-run1/shot-11-frame2512.bmp` | pode ser do original | [ND] |
| E8 | Vegetação e névoa diferentes do celular | `22.41.14 (3)` e `22.47.30` contra as capturas do carregador | cenas e opções diferentes: **não comparável** | [ND] |

**Nenhum erro de shader, programa ou ASTC foi registrado.** Isso só prova que compilaram e decodificaram, não que a imagem está certa. Não existe par de capturas do original e do carregador na **mesma** cena e com as mesmas opções.

**Comparação com o estudo do host** (`host/tests/ui-title-f7-2026-10-26/graphics/`): lá faltavam céu, luz, reflexo, sombras e grama porque o host é uma reimplementação. Aqui o código é o original; as faltas conhecidas são as travas da tabela. Os dois estudos não medem a mesma coisa.

## 6. Noble Inspector
**O que mostra:**
- modelos, poses, texturas e peças de um catálogo fixo, conferido por hash, lidos dos mesmos arquivos do `main.obb`;
- cenas estáticas com cor de dono e light maps;
- fórmulas isoladas de luz (NI-04 a NI-06), com câmeras fixas e capturas lidas do quadro.

**Dá para comparar host e original?**
- **Sim** para geometria, UV, textura, canais do light map e fórmulas lidas dos shaders.
- **Não** para a imagem final. O Inspector tem renderizador próprio, com leitores e shaders do host, e não lê o estado do carregador (câmera, luzes, macros por desenho). A NI-06 já concluiu que nenhuma variante reproduz o conjunto: a que aproxima os sacos erra as cercas.

**Limitações e riscos:**
- tratar como "original" o que é aproximação do host;
- o vínculo material → macros → passada por desenho continua incompleto (NI-06 §§7–9);
- abrir outro modelo exige mudar o catálogo e compilar;
- **não foi executado** nesta etapa (proibido): a avaliação vem dos relatórios.

**Recomendação:** usar só como bancada de modelo e textura. Para luz, capturar o **próprio original no carregador**, com a opção ligada e desligada, na mesma cena e câmera, e comparar com o celular nas mesmas opções.

## 7. Recomendação

**Antes da G7.2 (etapa nova, sugiro G7.1b): precisão do sono.** Mudar só `sh_nanosleep`/`sh_usleep` (relógio de 1 ms ou temporizador de alta resolução). É pré-requisito do 60 e corrige a velocidade. **Aviso:** o jogo ficará cerca de 40% mais rápido que hoje, se chegar a 30 fps; muda a sensação de mira e inimigos e encurta a janela real da recarga rápida.

**G7.2 (menu de opções):**
1. Guardar `bootup_graphics_prefs.dat` e `data.fm`.
2. Capturar a aba APP como está.
3. Responder a RAM real em `getRAM()` (unidade a confirmar no Java; os limites indicam MB) e capturar de novo. Isso deve liberar os níveis de Sombras e a deferred pelo caminho do próprio jogo.
4. Testar uma coisa por vez: Sombras, Iluminação, Resolução. A deferred nunca rodou neste ANGLE; pode trazer erro novo.
5. Conferir se o `shadows_mode|0` já salvo prende a opção [ND].
6. Reflexos, oclusão e SSAO só depois, com `showOption` (slot 0x2a8).
7. Não expor tela cheia, `OPTION_FPS` e `shadowQuality`: são vazias.

**G7.3 (60 fps):**
1. Só depois de 30 fps estáveis; medir o custo do quadro.
2. Ligar por `highFpsSetting` e `setFps(60)`, tratando `defaultFps` e `deviceDefaultFps` (§3.3).
3. Conferir que o relógio da batalha anda 1:1 e que tiro, recarga rápida e física não mudam.

**G7.4 (erros):** medir o que ocupa a travada do E4; depois E2 e E3, conforme a G7.2.

## 8. Não determinado
- Custo do quadro sem o sono e, portanto, se 60 fps cabe: nenhum log mede.
- Tela real da aba APP e valores salvos no `data.fm`: sem captura e sem leitor do formato.
- Efeito de `defaultFileTags` 0x18 e das opções de motor: consumidores não seguidos.
- Estado real de deferred, sombras e `JAMIE` em execução: nunca lidos da memória.
- Aparência correta: falta par de capturas na mesma cena.
- Se a captura "QPS 60" é desta versão.

## 9. Integridade
- Hashes em `G7_1_HASHES.sha256`.
- O Ghidra só decompilou; não renomeei, comentei nem salvei nada.
- Nenhum código, build, binário, APK ou perfil foi alterado. AGENTS.md não tocado. Sem commit, push ou upload.
- Não usei `g67loader.exe` nem `build/g66loader.exe`.
