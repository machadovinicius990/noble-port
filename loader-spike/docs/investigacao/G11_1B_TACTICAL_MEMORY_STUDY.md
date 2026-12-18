# G11.1b — Verificação do Crescimento de Memória no Modo Tático e Desempenho com Muitas Unidades (Somente Medição)

**Data:** 2026-12-12  
**Builds medidas (intocadas):**
- `build/g111.exe` — SHA-256 em disco: `73871e120e45eca9c707d5028da01c4f87de68b62abb69df668c742f02fd7bbf` *(idêntica à `3b0c5de0…` no código de gameplay/tático; única diferença são as 8 linhas de detecção de pasta portátil adicionadas para `E:\noble_portable`)*
- `build/g104c.exe` (controle, sem `-DG111`) — SHA-256: `86e2194fb654371ee67009a378ae2450d03e13ad63e61ee0f53a5ccf6d186d95`

**Tipo de etapa:** Somente medição e leitura estática. Nenhum código alterado, nenhuma build nova, nenhum log novo, G11.2 não iniciada.  
**Legenda:** `C` = confirmado em medição/log/código; `I` = inferência; `ND` = não determinado.

---

## 1. Descoberta sobre Variação de Unidades (`N`)

- **`C`:** Não existe comando de script, CLI ou tecla em `build/g111.exe` nem em `controls.ini` para spawnar soldados extras (o protótipo `DEBUG_ARENA` foi abandonado e removido antes desta etapa). O mod `unit_multiplier` da G8 altera apenas HP/dano, não a contagem de soldados.
- Conforme a regra 1 do pedido (*"Se não for possível variar a quantidade sem alterar código, dizer isso e PARAR a parte de variação de unidades; medir só o que for possível"*), a variação para `N ≈ 100` e `N ≈ 300` **não foi executada** (marcada como `ND`).
- Todas as medições abaixo foram executadas na batalha de campanha real alcançável pela cópia `logs/g9/g99f/run-copy-T99fc/internal/data.fm` (**`N ≈ 38` modelos vivos / `10` esquadrões**, contagem previamente confirmada na `G9.9k`), em `1920×1080`, cópia isolada, `--audio-null`, sem rede, sem Google Play e sem roubar foco.

---

## 2. Parte 1 — Memória por Troca de Modo Tático

### 2.1. Tabela: Memória por Troca × Configuração × Build (`1920×1080`, `N ≈ 38` unidades)

| Cenário | Build | Configuração | Trocas (`ON`/`OFF`) | `WS` pré-tático | `WS` pico pós-trocas | Delta `WS` total | **`WS` / troca** | `Priv` pré → pós (**`/ troca`**) | `Handles` pré → pós | `astc_uploads` |
|---|---|---|---|---|---|---|---|---|---|---|
| **`M1_g111_tab10`** | `g111.exe` | `LIGHTING=HIGH`, `RES=HIGH`, `SHADOWS=ULTRA` (`ultra`) | `10` / `10` (`TAB`) | `649,2 MB` | `2723,1 MB` | **`+2073,9 MB`** | **`+207,4 MB`** | `1978,5 → 3933,9 MB` (**`+195,5 MB`**) | `337 → 339` (`+2`) | `2648` |
| **`M2_g104c_tab10`** | `g104c.exe` (controle) | `LIGHTING=HIGH`, `RES=HIGH`, `SHADOWS=ULTRA` (`ultra`) | `10` / `10` (`TAB`) | `651,6 MB` | `2624,6 MB` | **`+1973,0 MB`** | **`+197,3 MB`** | `1979,9 → 3833,1 MB` (**`+185,3 MB`**) | `337 → 339` (`+2`) | `2648` |
| **`M5_g111_light_low`** | `g111.exe` | **`LIGHTING=LOW`** (`device_memory=zero`, sem deferred/depth-copy) | `10` / `10` (`TAB`) | `499,9 MB` | `1683,3 MB` | **`+1183,4 MB`** | **`+118,3 MB`** | `1158,8 → 2283,6 MB` (**`+112,5 MB`**) | `336 → 337` (`+1`) | `1679` |
| **`M6_g111_res_low`** | `g111.exe` | `device_memory=real`, `start_quality=saved` (`profile-I-low`: `RES/SHADOWS/DETAIL=LOW`) | `10` / `10` (`TAB`) | `644,4 MB` | `2766,8 MB` | **`+2122,4 MB`** | **`+212,2 MB`** | `1939,4 → 3928,2 MB` (**`+198,9 MB`**) | `337 → 340` (`+3`) | `2612` |
| **`M3_g111_stay60s`** | `g111.exe` | `ultra` — **60 s parado no modo tático** (30 s pausado + 30 s rodando) | `1` / `1` (`TAB`) | `~649 MB` | `709,1 → 709,6 MB` (pausado) → `866,4 MB` (rodando) | **`+0,5 MB`** em 20 s pausado | Não cresce por tempo em pausa | `2047,2 → 2047,5 MB` (20 s pausado) | `336 → 339` | `2648` |
| **`M7a_cmdbtn_real`** | `g111.exe` | `ultra` — **botão `COMMAND` da UI** (modo toque, sem `TAB`) | `1` `ON` (clique em `122,125`) | `647,1 MB` | `689,7 → 764,7 MB` | **`+42,6 → +117,6 MB`** | Mesmo caminho (`Controls::onCommand`) | `1985,8 → 2103,2 MB` (`+117,4 MB`) | `333 → 332` | `2648` |
| `N ≈ 100` / `N ≈ 300` | — | — | — | — | — | — | **`ND`** (sem spawn sem código) | **`ND`** | **`ND`** | — |

### 2.2. Tabela de Liberação (Quando a Memória Cai)

| Momento observado | Cenário | `WS` antes → depois | `Priv` antes → depois | Resultado (`C`/`ND`) |
|---|---|---|---|---|
| **Permanecer 20 s dentro do modo tático (pausado)** | `M3` (`t=60..80s`) | `709,1 → 709,6 MB` (`+0,5 MB`) | `2047,2 → 2047,5 MB` | **`C`:** não cresce por tempo parado no modo tático |
| **Sair do modo tático e esperar 16 s em batalha** | `M1` (`t=88,8..104,9s`) | `2706,0 → 2706,4 MB` (`+0,4 MB`) | `3914,0 → 3915,0 MB` | **`C`:** **NÃO libera** ao sair do modo tático |
| **Sair do modo tático e esperar 16 s (controle `g104c`)** | `M2` (`t=88,7..104,8s`) | `2605,5 → 2605,8 MB` | `3813,4 → 3813,7 MB` | **`C`:** **NÃO libera** na `g104c` tampouco |
| **Sair do modo tático e esperar 16 s (`LIGHTING=LOW`)** | `M5` (`t=92,7..104,8s`) | `1647,3 → 1647,3 MB` | `2247,4 → 2247,4 MB` | **`C`:** **NÃO libera** mesmo sem deferred lighting |
| **Terminar a batalha (`RETREAT`) e voltar ao mapa/Hub após 10 trocas** | `M1`/`M8` | Em `M8` (`Controls::~Controls` sem 10 trocas): `582,8 → 406,9 MB` (`-175,9 MB`); com 10 trocas acumuladas: **`ND`** | **`ND`** | **`ND`:** `RETREAT` não confirmou após as 10 trocas em `M1` (coordenada do `YES` não acertou); queda real ao voltar ao mapa após 10 trocas permanece `ND` |
| **Encerramento do processo (`quit` / `delete OriginApplication`)** | `M1`/`M2`/`M5`/`M6` | `M1`: `2706,4 → 2288,5 MB` no teardown → `0 MB` no exit | `M1`: `3915,0 → 3450,2 MB` → `0 MB` no exit | **`C`:** 100% liberado ao fechar o processo |

### 2.3. Respostas Diretas às Perguntas da Parte 1

1. **O crescimento é por troca, por tempo ou por unidade?**
   - **`C`:** **Estritamente por troca de modo tático** (`Controls::onCommand`, tanto via `TAB` quanto via botão `COMMAND` da interface em `M7a`). Ficar parado no modo tático não vaza (`+0,5 MB` em 20 s em `M3`; `0,0 MB` em 3 min contínuos na `T111_stress5m`). Se o tamanho do salto depende de `N` unidades é **`ND`** sem spawn.
2. **Depende do número de unidades (tabela `N × MB/troca`)?**
   - **`ND`:** Só foi possível medir `N ≈ 38` (`~197–212 MB/troca` em `LIGHTING=HIGH`, `~118 MB/troca` em `LIGHTING=LOW`). Sem ferramenta de spawn na build, `N = 100 / 300` não é alcançável sem alterar código.
3. **Em que momento é liberado?**
   - **`C`:** **Não é liberado ao sair do modo tático** (fica 100% retido enquanto a batalha continua). **É liberado no encerramento do processo.** Se `Controls::~Controls` / fim da batalha libera o acumulado de 10 trocas ao voltar ao mapa/Hub permanece **`ND`** nesta rodada.
4. **Aparece com a mesma intensidade com `LIGHTING = LOW`?**
   - **`C`:** **Continua acontecendo, mas ~43% menor:** caiu de **`+207,4 MB/troca`** (`M1`, `ultra`) para **`+118,3 MB/troca`** (`M5`, `device_memory=zero` / `LIGHTING=LOW`). Já `M6` (`profile-I-low` mantendo `device_memory=real`) manteve **`+212,2 MB/troca`**.
5. **Há indício de a causa estar no carregador (cópia de profundidade, recriação de superfície, cache de texturas) e não no motor?**
   - **`C` (contra causa no carregador):**
     - **G11.1 descartada (`C`):** `g104c.exe` (sem G11.1) reproduz o mesmo crescimento (`+197,3 MB/troca` vs `+207,4 MB/troca`).
     - **Cópia de profundidade (G7.11) descartada como causa raiz (`C`):** em `M5` (`device_memory=zero`), o deferred lighting e a cópia de profundidade ficam desligados e o crescimento ainda é `+118,3 MB/troca` (`+112,5 MB Priv/troca`).
     - **Cache de texturas ASTC descartado (`C`):** `astc_uploads` é idêntico (`2648`) com 1 troca (`M3`) ou 10 trocas (`M1`, `M2`).
     - **Recriação de superfície EGL descartada (`C`):** `Controls::onCommand` nunca chama recriação de superfície (`recreates=0`).
     - **Vazamento de handles Win32 descartado (`C`):** `Handles` variou apenas `+1` a `+3` em 10 trocas (`337 → 339`).
   - **`I` (causa provável):** O crescimento acompanha `PrivateBytes` quase 1:1 (`~94%` de `WS`) e é ~43% menor sem deferred lighting (`M5`), o que aponta para **alocações retidas dentro do próprio `liborigingame.so` (caminho de `Controls::onCommand` `0xefe6d0`, que aloca `new Fill`, `new ParticleSystem` e/ou objetos/FBOs/buffers GL da cena tática) e/ou buffers GPU/D3D11 alocados via ANGLE por objetos GL não destruídos pelo motor**. A separação exata entre heap C++ (`malloc/new`) e buffers GL/ANGLE permanece **`ND`** sem instrumentação de `glGen*`/`malloc`.
6. **Impacto prático:**
   - Em `LIGHTING=HIGH` (`~200 MB/troca`): 10 trocas ≈ `+2,0 GB`; 38 trocas ≈ `9,5 GB` (medido na `T111_stress5m`); em um PC com **16 GB de RAM**, a batalha ficaria em risco de esgotar RAM após **~55–65 alternâncias** na mesma batalha (ou **~25–30 alternâncias** em PC de 8 GB). Em `LIGHTING=LOW` (`~118 MB/troca`), o teto quase dobra (~95–110 trocas em 16 GB).

---

## 3. Parte 2 — Desempenho com Muitas Unidades (Somente Medição)

> **Correção (2026-12-14, G15.7):** os "FPS" e tempos desta parte são **atualizações do jogo, não quadros desenhados**.
> `isNetworkAvailable` é chamada uma vez por atualização, e o jogo repete atualizações quando o desenho atrasa. Os "60 FPS"
> abaixo não provam 60 quadros desenhados por segundo; esse número fica `ND` para a `g111`. Ver `G15_7_HUD_KEY_CACHE.md`.

Medição passiva de tempo de quadro via deltas entre chamadas consecutivas de `isNetworkAvailable` (1 chamada por quadro de jogo em `run.log`, zero log novo), na `build/g111.exe` em `1920×1080`, `N ≈ 38` unidades (`10` esquadrões):

### Tabela: FPS × Configuração × Modo (`1920×1080`, `build/g111.exe`)

| Cenário | `N` unidades | Modo | Configuração | Quadros (`n`) | Tempo médio | `p95` | FPS médio |
|---|---|---|---|---|---|---|---|
| **`M1`** | `~38` (`10` esquadrões) | Herói | `LIGHTING=HIGH`, `RES=HIGH`, `SHADOWS=ULTRA` | `481` | **`16,27 ms`** | **`19,40 ms`** | **`61,5`** |
| **`M3`** | `~38` (`10` esquadrões) | Tático (pausado) | `LIGHTING=HIGH`, `RES=HIGH`, `SHADOWS=ULTRA` | `1555` | **`16,70 ms`** | **`19,50 ms`** | **`59,9`** |
| **`M3`** | `~38` (`10` esquadrões) | Tático (rodando) | `LIGHTING=HIGH`, `RES=HIGH`, `SHADOWS=ULTRA` | `1559` | **`16,66 ms`** | **`23,40 ms`** | **`60,0`** |
| **`M5`** | `~38` (`10` esquadrões) | Herói | **`LIGHTING=LOW`** (`device_memory=zero`) | `485` | **`16,40 ms`** | **`16,90 ms`** | **`61,0`** |
| **`M6`** | `~38` (`10` esquadrões) | Herói | `RES/SHADOWS/DETAIL=LOW` (`profile-I-low`) | `485` | **`16,16 ms`** | **`19,70 ms`** | **`61,9`** |
| `N = 100 / 300` | `100+ / 300+` | Herói / Tático | — | — | **`ND`** | **`ND`** | **`ND`** |

- **Observações (`C`/`I`/`ND`):**
  - Em `N ≈ 38`, o jogo mantém **60 FPS travados** tanto no modo herói quanto no modo tático (pausado ou rodando). `LIGHTING=LOW` reduziu o `p95` de `19,40 ms` para `16,90 ms` (`-2,5 ms`).
  - O ponto exato de `N` onde o jogo cai abaixo de 60 FPS e de 30 FPS permanece **`ND`** (não é possível gerar `N = 100..300` sem alterar código).
  - Contadores de draw calls, triângulos e divisão CPU (simulação vs render) / GPU são **`ND`** (não existem logs passivos para esses contadores no carregador atual).

---

## 4. Conclusão e Recomendação

- **Causa provável (`C` / `I`):**
  - **`C`:** O crescimento de `~118–212 MB` por troca de modo tático **não** foi introduzido pela G11.1, **não** ocorre por tempo parado no modo tático, **não** vem de uploads ASTC, handles Win32 ou recriação de superfície EGL, e persiste (43% menor) com `LIGHTING=LOW` (sem cópia de profundidade).
  - **`I`:** A origem mais provável é **retenção de alocações por entrada/saída em `Controls::onCommand` no motor `liborigingame.so`** (heap C++ e/ou objetos GL/ANGLE não liberados entre trocas, amplificados pelos render targets extras do deferred lighting).
- **Recomendação:**
  - **Para a G11.1 / G11.2 agora (custo zero, risco zero):** **aceitar temporariamente como limitação conhecida do motor** — em jogo normal (algumas trocas por batalha), o impacto é pequeno; o problema só aparece ao alternar dezenas de vezes na mesma batalha.
  - **Se o usuário quiser corrigir depois (etapa própria, custo médio, risco médio):** fazer um diagnóstico curto com contagem de `glGenTextures`/`glGenFramebuffers`/`glGenBuffers` e `malloc`/`free` em torno de `Controls::onCommand` (1 build de diagnóstico) para identificar exatamente qual objeto o motor aloca sem liberar, e corrigir na raiz.

---

## 5. Lista Explícita do que NÃO Foi Determinado (`ND`)

1. Relação `MB/troca × N` para `N ≈ 100` e `N ≈ 300` (não há comando de spawn sem alterar código).
2. Se `Controls::~Controls` (volta da batalha ao mapa/Hub após 10 trocas acumuladas) libera os `+2,0 GB` acumulados ou se ficam retidos até o fim do processo.
3. Separação exata entre heap C++ (`malloc/new`) e buffers GL/ANGLE/D3D11 dentro do crescimento de `PrivateBytes`.
4. Ponto exato de `N` onde o FPS cai abaixo de 60 e abaixo de 30, e gargalo exato (CPU simulação vs CPU desenho vs GPU) em batalhas massivas.

---

## 6. Integridade e Hashes

- `kroma-studio`: **28/28 OK** (antes e depois).
- Arquivos protegidos: **126/128 OK** (antes e depois; únicos 2 divergentes já conhecidos: `run/controls.ini` e `run/data/internal/data.fm` — `data.fm` intocado em `bd8089bfdb3dce25b353be6a6ab26e3423277c725cad94d2746120b567124c32`).
- Nenhuma build existente alterada; nenhum código modificado; nenhum commit, push ou upload.
