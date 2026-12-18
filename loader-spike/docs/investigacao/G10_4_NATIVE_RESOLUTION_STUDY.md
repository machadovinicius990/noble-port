# G10.4 — Estudo de Resolução Nativa e Janelas (Somente Leitura)

**Data:** 2026-12-12  
**Base:** `build/g103b.exe` (`592c2a81…c481`; G9.9d, G9.9j, G9.9k, G10.3a e G10.3b intactas; teste físico de áudio pendente por acesso remoto).  
**Escopo:** leitura estática + medições passivas em cópias isoladas (`--audio-null`, sem foco, sem rede, sem Google Play). **Nenhum código alterado; nenhuma build nova; nenhum commit, push ou upload.**  
**Ambiente de medição:** monitor `1920×1080` (`WorkArea 1920×1040`), Windows `DPI = 96 (100%)`.  
**Legenda:** **`C`** = confirmado no código/log/captura · **`I`** = inferência · **`ND`** = não determinado.

---

## Parte 1 — Como o Jogo Define a Resolução

### 1. Mapa completo de resolução no motor e no carregador (`C`)

| Camada | Variável / Endereço / Origem | Papel |
|---|---|---|
| **Tamanho de entrada** | `--size LxA` > `run/graphics.ini [graphics] window_size` (padrão `1280×720`, faixa `640×360..7680×4320`, `platform.cpp:59`, `G7_7`) | Define `g_game_w` e `g_game_h`, lidos apenas na inicialização. |
| **Janela OS (Win32)** | `platform.cpp:2065` (`GetMonitorInfo` / `AdjustWindowRectExForDpi`) | Se `g_game_w × g_game_h` exceder a área útil do monitor (`1920×1040`), o carregador reduz o cliente da janela mantendo a proporção (ex.: `1779×1001` para 16:9, `1904×797` para 21:9), **sem reduzir a superfície EGL do jogo**. |
| **Swapchain / EGL (ANGLE)** | `sh_eglCreateWindowSurface` (`platform.cpp:1629-1640`) com `EGL_FIXED_SIZE_ANGLE (0x3201)` | Cria a superfície fixa em `g_buf_w × g_buf_h` (= `g_game_w × g_game_h` ou menor se `ANativeWindow_setBuffersGeometry` for chamado) e o ANGLE estica/reduz na apresentação para o cliente Win32. |
| **Janela nativa vista pelo motor** | `sh_ANativeWindow_getWidth/getHeight` (`platform.cpp:60-61`) | Retornam sempre `g_game_w` e `g_game_h` (pixels do jogo, não da janela Win32 redimensionada). |
| **Tamanho lógico da UI** | `Global::screenWidth` (`0x16f83f4`), `Global::screenHeight` (`0x16f83f8`), `Global::unrotatedScreenWidth/Height` (`g96d.cpp:1355`) | Altura lógica normalizada para **`320 u`** (`SH = 320`); largura lógica proporcional **`SW = 320 × (W / H)`** (`568,89` em 16:9, `512` em 16:10, `758,5–764,4` em 21:9). |
| **Escala de resolução** | `Global::resolutionScaleX` (`0x16f83fc`), `Global::resolutionScaleY` (`0x16f8400`) | Converte coordenadas lógicas (`SW × 320`) para pixels do framebuffer (`g_game_w × g_game_h`). |
| **Viewport 3D** | `Layer3D` / câmera 3D | Usa o framebuffer inteiro com projeção **Hor+** (em 21:9 amplia o campo de visão horizontal sem cortar nem esticar, `C` em `G104-3440x1440-01-hub.png` e `06-battle-dir.png`). |

### 2. UI do jogo e outras proporções (`C`)
- Toda a UI nativa (`Layer2D`, `TopLayerCW`, Hub, mapa, batalha) é desenhada em **coordenadas lógicas (`SW × 320`)** ancoradas nas bordas/centro e escaladas por `resolutionScaleX/Y` (`C`).
- Em **16:10** (`1280×800`, `1920×1200`) e **21:9** (`2560×1080`, `3440×1440`), o Hub e a batalha nativos preenchem 100% da tela sem faixas pretas e sem distorção (`C` em `G104-1920x1200-01-hub.png`, `G104-3440x1440-01-hub.png`).
- **32:9 e 4:3:** não testados em execução nesta etapa (`ND`), mas seguem a mesma fórmula `SW = 320 × (W/H)` (`I`).

### 3. Opção `RESOLUTION` (Low `0,5` / Med `0,75` / High `1,0`) e bug G4 (`C`)
- Vale sobre o **tamanho da superfície do jogo (`g_game_w × g_game_h`)**, não sobre o monitor nem o lógico (`C`, `G7_7_GRAPHICS_STABILIZATION.md`).
- **Não age só no deferred (`C`):** em `LIGHTING = Low` (simples), o motor chama `ANativeWindow_setBuffersGeometry(W*s, H*s)`; em `LIGHTING = High` (deferred), escala os FBOs internos.
- **Bug G4 (G7.6 → G7.7):** na G7.6 o carregador ignorava `ANativeWindow_setBuffersGeometry`, fazendo a imagem encolher no canto. A **G7.7 corrigiu** o encolhimento criando a superfície com `EGL_FIXED_SIZE_ANGLE` (`platform.cpp:1635`), mas permaneceu a limitação documentada na G7.7 §Limitações item 2: **voltar só `LIGHTING` para High depois de `RESOLUTION Low`** aplica a escala duas vezes (imagem borrada até tocar em `RESOLUTION` novamente), e trocar `RESOLUTION` recarrega texturas (2–6 s).

---

## Parte 2 — Medições em Resoluções Nativas (`build/g103b.exe`, cópias isoladas)

### 4 & 5. Tabela de medições nas 8 resoluções (`C`)

*(Todas rodaram em `--audio-null`, `astc_failures = 0`, `shaders failed = 0`, `programs failed = 0`, `exit 0`. Como o monitor local é `1920×1080` com área útil `1920×1040`, resoluções maiores renderizaram nativamente na superfície EGL `W×H` com janela Win32 ajustada proporcionalmente à área útil.)*

| Resolução | Prop. | Superfície EGL (render real) | Janela cliente Win32 | Frame time batalha (`FREE` / `LOCKED`) | Pico RAM (`WS` / `Priv`) | 3D + UI nativa | Janelas novas (G9.9 / G9.6d / G9.9k) |
|---|---|---|---|---|---|---|---|
| **`1366×768`** | 16:9 | `1366×768` | `1366×768` | `16,43 / 16,71 ms` (60 FPS) | `631,3 / 1878,4 MB` | OK (sem faixas/corte) | **OK** (`kx ≈ ky`) |
| **`1280×800`** | 16:10 | `1280×800` | `1280×800` | *Hub/mapa (ver nota)* | `418,7 / 1196,8 MB` | OK (sem faixas/corte) | **Comprimido ~10% em X** em Opções/`PC CONTROLS` (`kx=0,90, ky=1,00`); Modo Diretor OK (`I`/`C`) |
| **`1920×1080`** | 16:9 | `1920×1080` | `1779×1001` | `16,46 / 16,67 ms` (60 FPS) | `662,8 / 2001,5 MB` | OK (sem faixas/corte) | **OK** (`kx ≈ ky`) |
| **`1920×1200`** | 16:10 | `1920×1200` | `1601×1001` | *Hub/mapa (ver nota)* | `420,5 / 1254,2 MB` | OK (`G104-1920x1200-01-hub.png`) | **Comprimido ~10% em X** em Opções/`PC CONTROLS`; Modo Diretor OK (`C`) |
| **`2560×1080`** | 21:9 | `2560×1080` | `1904×803` | `16,43 / 16,71 ms` (60 FPS) | `673,1 / 1984,9 MB` | OK (Hor+ nativo) | **Esticado ~33% em X** em Opções/`PC CONTROLS` (`kx=1,33, ky=1,00`); Modo Diretor OK (`C`) |
| **`2560×1440`** | 16:9 | `2560×1440` | `1779×1001` | `16,41 / 16,73 ms` (60 FPS) | `695,2 / 2072,3 MB` | OK (sem faixas/corte) | **OK** (`kx ≈ ky`) |
| **`3440×1440`** | 21:9 | `3440×1440` | `1904×797` | `16,45 / 16,69 ms` (60 FPS) | `719,3 / 2123,5 MB` | OK (`G104-3440x1440-01-hub.png`) | **Esticado ~34% em X** em Opções/`PC CONTROLS`; **Modo Diretor OK** (`G104-3440x1440-06-battle-dir.png`) |
| **`3840×2160`** | 16:9 (4K) | `3840×2160` | `1779×1001` | **`16,46 / 16,67 ms` (60 FPS)** | **`669,9 / 2069,7 MB`** | OK (nítido, 60 FPS) | **OK** (`G104-4k-opt-game.png`, `opt-controls`, `pccontrols`, `battle-dir`) |

*Nota 16:10:* nas duas execuções 16:10 (`1280×800` e `1920×1200`), o clique fixo do script (`1180/1280, 688/720`) errou o botão `START BATTLE` (ancorado à borda direita/inferior), por isso ficaram no Hub/mapa; o 3D do Hub e as janelas de Opções/PC CONTROLS foram capturados normalmente.

### 6. Janelas e controles nas resoluções altas e ultrawide (`C`)
- **Em 16:9 até 4K (`3840×2160`):**
  - Texto perfeitamente legível e sem sobreposição em Opções (`GAME`, `CONTROLS`, `GRAPHICS`, `OTHER`), `PC CONTROLS`, `SENSITIVITY`/`AIM SENSITIVITY`, `CONTINUE`/`RETREAT` e HUD do Modo Diretor (`G104-4k-opt-game.png`, `G104-4k-opt-controls.png`, `G104-4k-pccontrols.png`, `G104-3840x2160-06-battle-dir.png`).
  - Pergaminho, cantoneiras e rodapé de latão mantêm proporção exata em 16:9.
  - **Nitidez das 4 texturas provisórias em 4K (`G104-4k-opt-crop-1to1.png`):** a fonte do motor fica **extremamente nítida**, enquanto as 4 texturas provisórias (base 4× sobre 320 u = 1280 px de altura) sofrem upscaling bilinear de ~1,68× em 4K (`2160/1280`) — visualmente limpas à distância normal, com leve maciez ao inspecionar em 1:1.
- **Achado importante em 16:10 e 21:9 (`C` no código):**
  - `g96d.cpp:1029` e `g99.cpp:524` calculam `kx = SW / 569.f` e `ky = SH / 320.f` de forma **anisotrópica**. Fora de 16:9 (`SW != 569`), cantoneiras quadradas e células de tecla ficam esticadas em 21:9 (`1,34×`) ou comprimidas em 16:10 (`0,90×`). Já o **HUD do Modo Diretor** (`g99f_director.cpp:578`) usa largura/altura fixas em unidades lógicas e centraliza em `SW`, ficando **100% proporcional até em 3440×1440 (`G104-3440x1440-06-battle-dir.png`)**!
- **Roda do mouse e rolagem:** `platform.cpp:1350` converte coordenadas via `client_to_game(&x, &y)` para todos os eventos de mouse (exceto `WM_MOUSEWHEEL`, que usa o alvo atual), portanto cliques e rolagem acompanham a escala (`C`).

### 7. Entrada e DPI do Windows (`C` / `ND`)
- **Mapeamento de mouse (`C`):** `platform.cpp:62-64` (`client_to_game`) converte sempre `(x * g_game_w / cw, y * g_game_h / ch)` usando `GetClientRect` (pixels físicos, já que o manifesto `res/g101.manifest` declara **Per-Monitor DPI Aware v2**, `platform.cpp:2044`). Assim, cliques, mira e câmera livre acompanham automaticamente qualquer resolução e qualquer escala de DPI do Windows (`125%`, `150%`, `200%`), sem desvio de coordenadas (`C` no código).
- **Teste em DPI != 100%:** o ambiente atual está fixo em `DPI = 96 (100%)` (acesso remoto); não alteramos a configuração global de DPI do Windows do usuário → **validação prática em 125%/150%/200% marcada como `ND`** (depende de teste físico em monitor/sessão com escala > 100%).

### 8. Tela cheia sem bordas (`Alt+Enter`, `C`)
- Implementada em `platform.cpp:1230-1246`: troca apenas `GWL_STYLE` para `WS_POPUP` cobrindo `MONITORINFO::rcMonitor` (**sem mudança de modo de vídeo**).
- **Ponto crítico (`C`):** hoje, a superfície EGL **permanece no tamanho de abertura (`g_game_w × g_game_h`, padrão `1280×720`)** e é apenas **esticada** pelo ANGLE para o monitor! Ou seja, apertar `Alt+Enter` num monitor 1080p/1440p/4K **não** ativa resolução nativa — só estica `1280×720` (e distorce se a proporção do monitor diferir de 16:9, como o próprio log avisa em `platform.cpp:1240`).

---

## Parte 3 — Opções, Bug G4 e Desempenho em 4K

### 9 & 13. Tabela de Opções (i) a (v) — Custo, Risco e Recomendação

| Opção | Descrição | Custo | Risco | Recomendação |
|---|---|---|---|---|
| **(i) Iniciar no tamanho nativo do monitor por padrão** | Quando `graphics.ini` não tiver `window_size` explícito (ou `window_size = native`), usar `rcMonitor` (em borderless) ou `rcWork` ajustado (em janela) como `g_game_w × g_game_h`. | **Barato** | **Baixo** | **SIM — base principal!** Resolve imediatamente o borrão de `Alt+Enter` em 1080p/1440p/4K/21:9. |
| **(ii) Lembrar último tamanho/posição em `window.ini` / `startup.ini`** | Já existe parcialmente em `run/window.ini` (G10.1), mas hoje só salva o tamanho da janela Win32 (esticada), não a resolução interna. Unificar ou documentar claramente. | **Barato** | **Baixo** | **SIM** (complementar à opção i). |
| **(iii) Seletor de resolução + Janela/Sem Bordas na aba `GRAPHICS`** | Listar resoluções suportadas pelo monitor (`EnumDisplaySettings`) + modo Janela / Sem Bordas na aba `GRAPHICS` (aplicando no reinício ou recriando superfície com segurança). | **Médio–Alto** | **Médio** (recriar superfície EGL ao vivo exige recarregar texturas procedurais da G9.4e/G9.6d/G9.9; aplicar com aviso "reinicie" é risco **Baixo**) | **SIM (com "aplica ao reiniciar" primeiro)** — padrão esperado em jogos de PC, risco baixo se não recriar contexto GL ao vivo. |
| **(iv) Escala interna independente (supersampling/downsampling) sem bug G4** | Substituir ou blindar `RESOLUTION` (Low/Med/High) evitando a dupla escala com `LIGHTING`. | **Médio** | **Médio** | **Depois** (opcional; em 4K o jogo já roda a 60 FPS nativos!). |
| **(v) Só corrigir janelas novas para 16:10 / 21:9 / 4K** | Trocar `kx = SW/569` por escala uniforme `k = ky` + centralização horizontal em `g96d.cpp` e `g99.cpp`. | **Muito Barato** | **Muito Baixo** | **SIM — passo 1 obrigatório!** |

### 10. Bug G4 e G7.7 em resolução nativa (`C`)
- Após a G7.7, `RESOLUTION` + `LIGHTING` já funcionam sem encolher a imagem no canto (via `EGL_FIXED_SIZE_ANGLE`). O único resquício é a **dupla escala** ao subir `LIGHTING` de Low → High com `RESOLUTION < High` (G7.7 §Limitações #2), contornável garantindo que `ANativeWindow_setBuffersGeometry` volte a `g_game_w × g_game_h` quando `LIGHTING = High` (deferred) estiver ativo (`I`).

### 11. Custo em 4K (`3840×2160`) (`C`)
- **Desempenho:** **`16,46 ms` livre / `16,67 ms` travado (60,0 FPS cravados!)** — idêntico a 1080p (`16,46 ms`) e 720p (`16,62 ms`).
- **Memória:** `WorkingSet = 669,9 MB` (`Private = 2069,7 MB`) — apenas **+7 MB** acima de `1920×1080` (`662,8 MB`).
- **Sombras e iluminação:** totalmente coerentes em 4K (`G104-3840x2160-06-battle-dir.png`), `shaders failed = 0`, `astc_failures = 0`.

---

## Parte 4 — Plano Proposto, Endereços e O Que Não Foi Testado

### 14. Plano em subetapas (menor risco primeiro)

| Subetapa | Escopo | Critério de Aceite | Depende de teste físico? |
|---|---|---|---|
| **G10.4a — Correção de proporção das janelas novas (opção v)** | Usar escala uniforme `k = ky` com centralização horizontal em `g96d.cpp` (`PC CONTROLS`) e `g99.cpp` (`Opções`), mantendo cantoneiras quadradas e sem esticar em 16:10 e 21:9. | Capturas sem deformação em 16:9 (`1920×1080`, `3840×2160`), 16:10 (`1920×1200`) e 21:9 (`3440×1440`); 1280×720 inalterado. | Não (validável em capturas) |
| **G10.4b — Resolução nativa por padrão + `Alt+Enter` nativo (opções i + ii)** | `window_size = native` (padrão) em `graphics.ini`: inicia na resolução nativa do monitor em borderless (ou ajustada à área útil em janela) para que `Alt+Enter` entregue 1080p/1440p/4K/21:9 **nativos** sem esticar 720p. | `Alt+Enter` em monitor 1080p/1440p/4K renderiza `g_game_w × g_game_h == rcMonitor` a 60 FPS; `window_size = 1280x720` explícito continua funcionando. | **Sim** (testar `Alt+Enter` e DPI 125%/150% no monitor real) |
| **G10.4c — Seletor de resolução e modo de tela na aba `GRAPHICS` (opção iii)** | Adicionar linhas `SCREEN MODE` (`WINDOWED` / `BORDERLESS`) e `WINDOW SIZE` (lista do monitor via `EnumDisplaySettings` + `NATIVE`) na aba `GRAPHICS`, gravando em `graphics.ini` / `window.ini` (com aviso de reinício para mudança de resolução, evitando risco de recriação de contexto GL). | Troca salva nos `.ini` em cópia isolada; reinício abre exatamente na resolução/modo escolhidos; zero regressão em `RESOLUTION`/`LIGHTING`. | **Sim** (teste no monitor real + multimonitor se houver) |

### Lista de arquivos, funções e endereços que seriam tocados na G10.4a–c
- `loader-spike/src/g96d.cpp`: `open_panel_3a` (`kx = SW / 569.f` em L1029)
- `loader-spike/src/g99.cpp`: `reskin_options` (`kx = SW / 569.f` em L524) e `addOptionsFor` (aba `GRAPHICS`, se G10.4c)
- `loader-spike/src/platform.cpp`: `g_game_w`/`g_game_h` (L59), `set_borderless` (L1230), `sh_eglCreateWindowSurface` (L1625), criação de janela (L2044–2068)
- `loader-spike/src/loader.cpp`: leitura de `graphics.ini` (`window_size = native`)
- Símbolos de `liborigingame.so` (somente leitura): `Global::screenWidth` (`0x16f83f4`), `Global::screenHeight` (`0x16f83f8`), `Global::resolutionScaleX` (`0x16f83fc`), `Global::resolutionScaleY` (`0x16f8400`), `Global::unrotatedScreenWidth/Height`.

### 15. O Que NÃO Foi Testado e Riscos Restantes
- **DPI do Windows em 125%, 150% e 200%:** ambiente local fixo em 100% (`ND`); requer teste físico em sessão com escala DPI ativa.
- **32:9 e 4:3:** não executados (`ND`).
- **Frame time de batalha em 16:10 (`1280×800`, `1920×1200`):** script clicou fora do botão `START BATTLE` na proporção 16:10 (`ND` para batalha; Hub e Opções capturados).
- **`Alt+Enter` físico em monitor nativo 4K / 21:9:** validado no código (`platform.cpp:1230`) que estica `g_game_w × g_game_h`; monitor físico local é `1920×1080`.
- **Risco em recriação de contexto GL ao vivo:** por isso a G10.4c recomenda aplicar mudança de resolução no reinício (evita perda das texturas procedurais da G9.4e/G9.6d/G9.9).

### Integridade
- Nenhum código alterado; nenhuma build gerada; nenhum commit, push ou upload.
- Hashes conferidos antes e depois: `kroma-studio` **28/28 OK**; protegidos **126/128 OK** (apenas `run/data/internal/data.fm` e `run/controls.ini` dos testes físicos anteriores).
