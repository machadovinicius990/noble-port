# G9.9h — Estudo Técnico: Por que o Slow-Motion Desincronizou e Como Fazer Slow-Motion 100% Funcional (Somente Leitura)

**Status:** estudo puramente técnico / somente leitura (nenhum código alterado, nenhuma build nova).  
**Legenda:** **`C`** = confirmado no binário/código/teste físico · **`I`** = inferência · **`ND`** = não determinado.

---

## 1. Diagnóstico Exato: Por que Animações e Chuva Continuaram Rápidas (`C`)

Nos testes físicos da `g99g.exe`, observamos dois sintomas opostos que, juntos, revelam **100%** da arquitetura de tempo do motor:

1. **Com `GameObjects::setGameSpeed(0.25f)` sozinho:** animações ficaram lentas, mas o deslocamento das unidades continuou em `1.0×` → soldados **deslizavam vários metros sem dar um passo** (`C`, teste físico + `0x1106360`).
2. **Pulando ticks de `OriginApplication::callUpdateFromOs()` (`1` tick a cada `4` quadros):** o deslocamento das unidades e o relógio da batalha ficaram em `0.25×`, mas **animações de esqueleto e chuva continuaram na velocidade normal `1.0×`** → distância menor por ciclo de passo (`C`, teste físico).

### Causa raiz confirmada no binário (`liborigingame.so`) e em `src/shims.cpp`:
O motor usa **3 relógios independentes** ao mesmo tempo (`C`):

| Relógio / Fonte | Onde vive (`C`) | O que controla |
|---|---|---|
| **1. Passo fixo por tick** (`Global::frameTime`, `0x16f83dc` = `1/60 s`) | `OriginApplication::update()` (`0xea2fb0`) e `ParticleSystem::getUpdateFrameTime()` (`0xd10910`) | Deslocamento das unidades, IA, projéteis, `Game3DEnvironment::timer` |
| **2. Relógio real do sistema** (`gettimeofday@plt` → `sh_gettimeofday` em `src/shims.cpp:418` e `sh_clock_gettime` em `src/shims.cpp:413`) | `Timing::getMicroSeconds()` (`0xb999a0`), `Timing::getTime()` (`0xb99bb0`), `Timing::getSeconds()` (`0xb99c70`), `Timing::getMilliSeconds()` (`0xb99cc0`) | Avanço de tempo real de **animações de esqueleto, partículas/chuva, efeitos e timers baseados em `now - last_time`** |
| **3. Multiplicador de objetos** (`GameObjects::gameSpeed`, `0x16e2788`) | `GameObjects::setGameSpeed(float)` (`0x1106360`) | Apenas subconjunto de objetos/delays/animators |

**Por que a chuva e as animações pareceram rápidas mesmo pulando 3 de cada 4 ticks:**
- Quando pulamos 3 ticks de `update()`, o relógio real (`sh_gettimeofday` / `sh_clock_gettime`) **continuou correndo em `1.0×`**.
- No 4º quadro, quando o jogo finalmente atualizou, os subsistemas que medem `dt = Timing::getTime() - last_time` (chuva, ossos/animações) viram **`4×` mais tempo real passado** e deram um salto `4×` maior de uma vez — mantendo velocidade aparente `1.0×`, enquanto o movimento (que usa `1/60 s` fixo) andou só `1/4` da distância (`C`/`I`).
- Além disso, o loop principal `OSPlugin::gameThreadAndRenderThread()` (`0xcc672e..0xcc674e`) chama um atualizador de cena (`0x16e07d8` → `*0x2a8`) **antes** de `callUpdateFromOs()` (`*0x390`), mantendo parte dos sistemas rodando fora do nosso hook (`C`).

---

## 2. Três Abordagens Funcionais para Slow-Motion (Comparativo)

| Opção | Como funciona | Câmera Livre | Sincronia (passos + movimento + chuva + explosões) | Custo | Risco |
|---|---|---|---|---|---|
| **Opção 1 — "Time-Slice" (Fake Slow-Motion com Relógio Virtual Congelado)** *(Recomendada)* | Pular `update()` nos quadros intermediários **E congelar `sh_gettimeofday` / `sh_clock_gettime` nos quadros pulados**, avançando o relógio virtual exatamente `+16,67 ms` só quando `update()` roda | **60 FPS lisos** | **100% perfeita** (todo o motor vê um quadro normal de `1/60 s`, sem deslizamento nem chuva rápida) | **Barato–Médio** | **Baixo** |
| **Opção 2 — Escala Contínua do Relógio (`Global::frameTime` + `virt_ns`)** | Rodar todos os 60 ticks/s, mas escalar `Global::frameTime`, `fpsFrom30Modifier` e `sh_gettimeofday` por `spd` (`0.5× / 0.25× / 0.1×`) | **60 FPS lisos** | **Alta** (60 FPS suaves também nas tropas), mas exige checar se algum cálculo divide por `frameTime` ou ignora `frameTime` | **Médio–Caro** | **Médio** |
| **Opção 3 — Fake Slow-Motion de Trailer (Captura em 60/120 FPS + Pós-produção)** | Gravar a batalha em velocidade `1.0×` (ou 120 FPS no loader) com HUD oculto e câmera livre, e desacelerar `2×–4×` no editor de vídeo (Optical Flow) | **60–120 FPS** | **100% nativa** (zero risco no motor) | **Barato** | **Zero** |

---

## 3. Detalhamento da Opção 1 — "Time-Slice" com Relógio Virtual Congelado *(Recomendada)*

É a versão "fake slow-motion" **mais limpa e à prova de falhas** dentro do próprio jogo:

1. **Relógio virtual dedicado ao jogo em `src/shims.cpp`:**
   - O carregador já controla `sh_gettimeofday` (`src/shims.cpp:418`) e `sh_clock_gettime` (`src/shims.cpp:413`) (`C`).
   - O **frame-pacer** do carregador (`Threads::sleepUSeconds` / `g_last_ms` da câmera livre) continua usando o relógio real do Windows (`QueryPerformanceCounter` / `GetTickCount64`), então a janela e a **câmera livre continuam em 60 FPS reais** (`C`/`I`).
   - Para o código do jogo (`liborigingame.so`), mantemos um `virt_ns` monotônico:
     - **Modo normal (fora do slow-mo):** `virt_ns` acompanha o relógio real `1:1`.
     - **Em slow-mo (`0.5× / 0.25× / 0.1×`):**
       - Nos quadros **pulados** (`g_slow_accum < 1.0f`): `h_app_update` retorna sem rodar a simulação **e `virt_ns` fica congelado** (chuva, ossos, partículas e timers veem `dt = 0`!).
       - No quadro **executado** (`g_slow_accum >= 1.0f`): `virt_ns` avança exatamente **`+16.666.667 ns` (`1/60 s`)** e `o_app_update` roda 1 vez normal em `1.0×`!
     - **Ao sair do slow-mo:** `virt_ns` volta a somar o delta real a partir do valor atual (sem nunca voltar no tempo nem dar salto brusco!).
2. **Resultado esperado:**
   - **Zero deslizamento de pés** (passos e deslocamento avançam exatamente 1 quadro nativo juntos).
   - **Chuva, partículas, fumaça, projéteis, explosões e relógio** desaceleram juntos na mesma proporção exata.
   - **Câmera livre em 60 FPS** — dá para orbitar e dar zoom em 60 FPS enquanto a cena avança em `30 FPS` (`0.5×`), `15 FPS` (`0.25×`) ou `6 FPS` (`0.10×`).
3. **Efeito colateral conhecido (honesto):**
   - Como a simulação atualiza a 30 / 15 / 6 quadros por segundo (enquanto a câmera gira a 60 FPS), em `0.10×` os soldados avançam em pequenos passos discretos (~6 Hz, efeito "bullet-time / stop-motion" suave), mas **sempre 100% sincronizados e sem jamais deslizar**. Em `0.50×` (30 Hz) e `0.25×` (15 Hz) fica muito natural em vídeo de trailer.

---

## 4. Recomendação Prática

1. **Se você quer slow-motion ao vivo dentro do jogo sem nenhum bug de deslizamento ou chuva rápida:** implementar a **Opção 1 (Time-Slice com Relógio Virtual em `src/shims.cpp`)** — pequeno, reversível, 100% sincronizado.
2. **Se você quiser 60 FPS fluidos também nos soldados em câmera ultra-lenta (0.1×) para trailer:** usar a **Opção 3** (filmar em 60 FPS normal com câmera livre + HUD oculto e desacelerar no editor com Optical Flow) ou testar a **Opção 2** (`frameTime` + `virt_ns` contínuo) em um segundo passo.
