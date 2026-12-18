# G9.9i — Câmera Lenta Combinada (`callUpdateFromOs` + `gameSpeed`) — Resultado e Encerramento

**Data:** 2026-12-12  
**Base:** `build/g99g.exe` (`390fc548…c54a`)  
**Build de medição (combinada):** `logs/g9/g99i/g99i-T99ic-meas-a7c79083.exe` (`a7c79083…3a5f`)  
**Build final entregue (tecla `V` desativada por padrão):** `build/g99i.exe` (`38ad3cb9…2090`)  
**Legenda:** **`C`** = confirmado em log/memória/captura · **`I`** = inferência · **`ND`** = não determinado.

---

## 1. Veredito

**FALHOU no critério de aceite (`±15%` em `0.5×` e `0.25×`).**  
Seguindo exatamente a regra **SE FALHAR** da etapa:
- Nenhuma nova tentativa de slow-motion foi feita;
- A tecla **`V`** (slow-mo) foi **desativada por padrão** na `build/g99i.exe` final (`38ad3cb9…2090`), mantendo **câmera livre em 3 eixos, pausa real (`F8`/`P`), HUD do Modo Diretor (`H`), ocultação do HUD de batalha e FOV (`7`/`8`/roda)** intactos;
- A câmera lenta para trailers fica registrada como **PÓS-PRODUÇÃO** em `G9_DECISIONS.md` e `ROADMAP.md.txt`.

---

## 2. Tabela de Razões Medidas (`T99ic` — cópia isolada, 1280×720, ~10 s reais por velocidade)

Medição executada na build combinada (`g99i-T99ic-meas-a7c79083.exe`: Time-Slice em `OriginApplication::callUpdateFromOs()` + relógio virtual congelado em `sh_gettimeofday`/`sh_clock_gettime` + `Game3DEnvironment::applyGameSpeed` com `0.5 / 0.25 / 0.1`), lendo 36 modelos vivos em `GameObjects::gameModels` (`Object3D+0x98` para deslocamento e `Model::getAnimationTimeRemaining()` `0xd59540` para fase do clipe):

| Vel. pedida | Tempo real (`real_s`) | Quadros render (`render_frames`) | Ticks `update` (`app_ticks`) | Relógio batalha (`timer_dt` / **razão**) | Desloc. máx (`max_dist`, u/s / **razão vs 1.0×**) | Desloc. médio (`avg_u/s` / **razão vs 1.0×**) | Animação unidades mov. (`mov_anim` / **razão**) | Passos de anim. (`steps` / `render_frames`) | `avg_anim / render_frames` | Aceite (`±15%`) |
|---|---|---|---|---|---|---|---|---|---|---|
| **1.00×** | 10,156 s | 607 | 608 | `10,133 s` (**0,998×**) | `2632,2 u` (`259,2 u/s`, **1,000×**) | `173,30 u/s` (**1,000×**) | `10,152 s` (**0,9996×**) | `603 / 607` (**99,3%**) | `0,01672 s/q` | Base |
| **0.50×** | 10,172 s | 437 | 218 | `3,633 s` (**0,357×**, `-28,6%`) | `981,8 u` (`96,5 u/s`, **0,372×**, `-25,5%`) | `39,66 u/s` (**0,229×**, `-54,2%`) | `6,952 s` (**0,6835×**, `+36,7%`) | `430 / 437` (**98,4%**) | `0,01593 s/q` | **FALHOU** |
| **0.25×** | 10,172 s | 393 | 98 | `1,633 s` (**0,161×**, `-35,8%`) | `441,4 u` (`43,4 u/s`, **0,167×**, `-33,0%`) | `27,00 u/s` (**0,156×**, `-37,7%`) | `6,316 s` (**0,6209×**, `+148,4%`) | `385 / 393` (**98,0%**) | `0,01577 s/q` | **FALHOU** |
| **0.10×** | 10,141 s | 349 | 34 | `0,567 s` (**0,056×**, `-44,1%`) | `153,5 u` (`15,1 u/s`, **0,058×**, `-41,7%`) | `6,65 u/s` (**0,038×**, `-61,6%`) | `5,530 s` (**0,5454×**, `+445,4%`) | `343 / 349` (**98,3%**) | `0,01587 s/q` | **FALHOU** |

- **Desincronia medida entre animação e deslocamento/relógio (`C`):**
  - Em `0.50×`: animação avançou **`1,9×`** mais rápido que o relógio/deslocamento.
  - Em `0.25×`: animação avançou **`3,9×`** mais rápido que o relógio/deslocamento.
  - Em `0.10×`: animação avançou **`9,8×`** mais rápido que o relógio/deslocamento.
- **Chuva / partículas (`ND` na cena noturna da batalha de teste):** a batalha da cópia `T99fc` é noturna com vagalumes/partículas ambientais (sem chuva nessa missão); não houve desaceleração observada nas partículas ambientais (`I`, consistente com o teste físico anterior do usuário em missão chuvosa).

---

## 3. Causa Comprovada pela Evidência Medida (`C`)

Entre as duas causas levantadas no relatório anterior (`G9_9H_SLOWMO_REPORT.md`), a medição `T99ic` **comprova de forma direta (`C`) a Causa 1: passo fixo (`Global::frameTime` ≈ `1/60 s`) avançando no caminho de RENDERIZAÇÃO (`callRenderFromOs()` / `Layer3D::render()`), fora de `callUpdateFromOs()`**:

1. Em `0.10×`, `OriginApplication::callUpdateFromOs()` executou apenas **`34` vezes** (`app_ticks=34`), mas `Model::getAnimationTimeRemaining()` avançou em **`343` dos `349` quadros renderizados** (`98,3%` dos `render_frames` — **10× mais vezes que `app_ticks`**).
2. Em todas as 4 velocidades (`1.00×`, `0.50×`, `0.25×`, `0.10×`), a razão **`avg_anim / render_frames`** ficou cravada em **`0,0158..0,0167 s/quadro` ≈ `1/60 s` (`Global::frameTime`)**, completamente indiferente a `callUpdateFromOs()`, ao relógio virtual congelado (`sh_gettimeofday`/`sh_clock_gettime`) e a `Game3DEnvironment::applyGameSpeed()`.
3. O único motivo pelo qual `mov_anim` caiu de `1,00×` para `0,68× / 0,62× / 0,55×` foi a queda de FPS de renderização (`607 → 437 → 393 → 349` quadros em 10 s) causada pelo frame-pacer ver `elapsed = 0` com `sh_gettimeofday` congelado — o que também derrubou `timer_dt` e deslocamento abaixo da faixa de `±15%`.
4. Além disso, `skel_got_calls=0` em todos os `1.786` quadros medidos confirma que o avanço dos esqueletos dos modelos em batalha não passa pela GOT `0x16e6b70` (`SkeletonBlendPose::advance`).

---

## 4. Verificação Final da `build/g99i.exe` (`T99id`)

Na `build/g99i.exe` final (`38ad3cb9…2090`, tecla `V` desativada por padrão, sem congelar `vclock` nem pular `callUpdateFromOs` em execução normal):
- `T99id` (1280×720, cópia isolada, sem foco, sem rede, sem Google Play): `exit 0`, `astc_failures=0`, `shaders ok=328 failed=0`, `unimplemented imports: (none)`.
- `F8` entra no Modo Diretor pausado (`GamePauseWindow::pause`), HUD de batalha 100% oculto.
- `H` exibe o HUD do Modo Diretor já sem menção a `SLOW-MO` / `V` (`T99id-01-director-v-disabled.png`).
- Pressionar `V` registra `G9.9i slow-mo (V) disabled by default (post-production only)` sem alterar nada.
- `P` roda a batalha em `1.00×` liso (`2,16 s` reais → `2,05 s` no relógio da batalha).
- `F8` restaura câmera, FOV, HUD de batalha e pausa (`T99id-02-restored.png`).

---

## 5. Hashes, Diffs e O Que NÃO Foi Testado

- **Build final:** `build/g99i.exe` — `38ad3cb9dedec2fffa016396cd33f816afc1747c1296f143743b21de73c62090`
- **Builds intermediárias preservadas em `logs/g9/g99i/`:** `g99i-T99ia-52016de4.exe`, `g99i-T99ib-ad24581a.exe`, `g99i-T99ic-meas-a7c79083.exe`.
- **Diff:** `logs/g9/g99i/G9_9I.diff` (apenas `build.sh` e `src/g99f_director.cpp`).
- **Integridade antes/depois:**
  - `kroma-studio`: **28/28 OK** (`logs/g9/g99i/after/KROMA_CHECK.txt`).
  - Protegidos: **125/126 OK** (`logs/g9/g99i/after/PROTECTED_CHECK.txt`, incluindo `build/g99g.exe`, `build/g99f.exe`, `build/g99d.exe`, `run/controls.ini`, `liborigingame.so`). O único arquivo diferente é `run/data/internal/data.fm`, já alterado anteriormente pelo teste físico do próprio usuário.
  - Nenhum dado gravado em `data.fm`; nenhum commit, push ou upload.
- **O que NÃO foi testado nesta etapa:**
  - Missão com chuva ativa (a cópia isolada de batalha `T99fc` é noturna sem chuva);
  - Teste físico pelo usuário na `build/g99i.exe` (aguardando).
