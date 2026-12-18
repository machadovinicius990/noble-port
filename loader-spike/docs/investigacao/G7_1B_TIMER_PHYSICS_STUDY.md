# G7.1b — Timer do carregador e passo da física

Data: 29/11. Base: `build/g66loader-g66d-09734ba1.exe` (`09734ba1…`). **Somente leitura e medição:** nenhum código, build ou binário alterado.

**Situação:** as três tarefas respondidas com evidência. A tarefa 3 trocou o RTSS pelo PresentMon, a pedido. Jogo em janela 1280×720, sem atirar.

## Respostas
1. **Por que ~21 fps e não 30:** o laço do jogo pede um sono que completa 33,3 ms e o carregador o converte em `Sleep`. O `Sleep` deste processo só acorda em passos de ~15,6 ms, e o quadro passa a durar 3 passos (~47 ms).
2. **Física:** **passo fixo de 1/30 s por atualização**, não delta time. A velocidade do jogo acompanha o número de atualizações: a 21 por segundo, anda a **0,70**.

## Tarefa 1 — Espera entre quadros

### Onde está
A espera é **do jogo**; o carregador só a traduz.

| Etapa | Local |
|---|---|
| Laço, uma thread para jogo e render | `OSPlugin::gameThreadAndRenderThread`, ELF 0xcc6390 (log: `gameThreadAndRenderThread started`, t07028) |
| Início do cronômetro do quadro | 0xcc662c `Timer::start` |
| Fim do cronômetro | 0xcc67f0 `Timer::endNS` |
| Se sobrou tempo: período − gasto | 0xcc6834–0xcc6844 `Threads::sleepUSeconds` |
| Sobra zerada depois do sono | 0xcc65ee `xorl %eax,%eax` |
| `sleepUSeconds` → `sleep_for` → `nanosleep` | 0xbad2e0, 0x14e29a6 |
| Carregador | `src/shims.cpp:410`: `Sleep(segundos × 1000 + nanossegundos arredondados para cima)` |

```
cc67f0: callq Timer::endNS
cc6803: cvtsi2ss %eax, %xmm1          ; gasto do quadro
cc6807: movq Global::fpsUSec
cc6812: ucomiss %xmm1, %xmm0          ; período > gasto ?
cc6826: callq *0xb8(%rax)             ; shouldThrottleByGpuRefresh... = 0
cc683f: subss (%rsp), %xmm0           ; período - gasto
cc6844: callq Threads::sleepUSeconds
cc6849: jmp   cc65ee                  ; sobra = 0: o atraso do sono não é compensado
```

O executável não importa `timeBeginPeriod` nem `winmm` (`llvm-readobj --coff-imports`).

### Como medi
Um leitor externo (`logs/g71b/frame_reader.py`) lê a memória do processo, sem escrever, e marca a hora de cada mudança de `Global::frameCounter`. `wait_sampler.py` consulta o Windows sobre o motivo de espera da thread do jogo.

### Intervalo real
| Medição | Tempo | Atualizações | Por segundo | Intervalo mediano | p5–p95 | Jogo/real |
|---|---|---|---|---|---|---|
| Batalha, run 1 | 39,96 s | 840 | **21,02** | **47,81 ms** | 46,5–48,2 | **0,701** |
| Batalha, run 2 | 10,00 s | 210 | **21,01** | **47,82 ms** | 46,6–48,2 | **0,700** |
| Hub, run 2 | 7,93 s | 167 | **21,05** | **47,71 ms** | 46,6–48,3 | **0,702** |
| Tela de oferta ao abrir, run 1 | 9,99 s | 300 | 30,03 | pares de ~48 e ~0,9 ms | — | 1,001 |

- Hoje o intervalo foi **~47,6 ms**, e não exatamente 46,5. Nos logs anteriores era 46,5–47 ms.
- A diferença combina com a resolução do sistema no momento (0,9989 ms): um passo vira 15 ou 16 interrupções, isto é, 15–16 ms. O histograma fica em 46–48 ms.
- Nenhum intervalo de batalha ou Hub ficou perto de 33 ms (mínimo 45,0).

### Causa: confirmada
1. **A thread está dormindo, não trabalhando.** Motivo de espera 4 (`DelayExecution`, ou seja, `Sleep`): **84%** das amostras na batalha (4.868 de 5.825) e **92%** no Hub. A GPU ou outra espera quase não aparece.
2. **O trabalho cabe nos 33 ms.** ~29 milhões de ciclos por quadro na batalha (cerca de 8 ms a 3,6 GHz) e ~14 milhões no Hub (cerca de 4 ms).
3. **O `Sleep` desta máquina tem esse passo.** Outro processo, sem mexer no jogo (`logs/g71b/sleep-probe.txt`), com 3 ms de trabalho antes:

| Pedido | Padrão do Windows: período total | Com relógio de 1 ms: período total |
|---|---|---|
| `Sleep(10)` | ~15,5 ms | ~13,2 ms |
| `Sleep(25)` | ~31,0 ms | ~28,1 ms |
| `Sleep(30)` | **~46,5 ms** | **~33,2 ms** |
| `Sleep(33)` | ~46,6 ms | ~36,3 ms |

O mesmo sono que dá 46,5 ms no padrão dá 33,2 ms com o relógio de 1 ms. O sistema já estava a 1 ms (0,9989) e mesmo assim o processo sem pedido próprio foi tratado a ~15,6 ms.

**Limite:** a confirmação no próprio jogo com o relógio trocado exige mudar a build, o que está fora desta etapa.

### Exceção não explicada
Na tela de oferta da run 1 (janela ainda sem foco), o jogo fez 30 atualizações por segundo, em pares (~48 ms e ~0,9 ms). O código tem esse caminho: se o gasto **medido** passa do período, a sobra acumula e o laço faz atualizações sem desenhar (0xcc684e). Isso indica espera dentro do trecho medido naquele momento, mas **não determinei qual**. Na run 2, na mesma tela, não se repetiu. Na batalha não ocorreu nas duas medições.

## Tarefa 2 — Passo fixo ou delta time

### O que `Global::setFps(int)` grava (0xb9dd60)
| Campo | Valor a 30 | Lido em execução | Serve para |
|---|---|---|---|
| `fps` | 30 | 30,0 | converter segundos em quadros |
| `frameTime` | 1/fps | **0,0333333** | **passo da lógica** |
| `fpsUSec` | 1.000.000/fps | 33.333,3 | limite do laço |
| `fpsFrom30Modifier` | 30/fps | 1,0 | escala do movimento por quadro |
| `frameModulus30Fps` | fps/30, mínimo 1 | — | eventos de 30 Hz |
| `fps60OverFps` | 60/fps | — | escala |
| `defaultFps` | só se estava em 0 | 30,0 | padrão |

**Grava os dois:** o limite de quadros e o passo da lógica.

### A lógica usa passo fixo
- `OriginApplication::update` (0xea2fb0): `frameCounter += 1` e `timer += frameTime`. Não lê relógio.
- `GameApplication::update` (0x1124818–0x1124838): o mesmo.
- `Game3DEnvironment::update` (0x10b8c28–0x10b8c53): `timer += frameTime × globalGameSpeed`.
- `Environment::update`, batalha (0xf558aa–0xf558cf): o mesmo; 0xf558e0 subtrai `frameTime` de um contador.
- `Movable::getMoveSpeed`, projéteis, rotação, câmera e partículas multiplicam por `fpsFrom30Modifier`: movimento **por quadro**.
- Armas, squads, IA e animações usam `frameTime` ou `fps`, nunca o tempo real do quadro.
- O único escritor de `frameTime` que encontrei é `setFps`; a busca marcou outros 30 e poucos pontos, e os que conferi escrevem em outra variável. Não conferi todos um por um.
- `Timer::start/endNS` só aparece em laços do `OSPlugin`, perfil, salvamento, loja, GPU e ciclo de vida, não na batalha.
- As atualizações extras de `GameApplication::update` ("catching up") só rodam em partida de rede.

```
f558a0: addl  $1, Game3DEnvironment::frameCounter
f558aa: movq  Global::frameTime
f558c0: mulss globalGameSpeed
f558c8: addss Game3DEnvironment::timer
f558cf: movss %xmm1, Game3DEnvironment::timer
```

### Prova em execução
- `Global::timer` avançou **0,03333 s por atualização** em todas as medições, com intervalos reais de ~47,6 ms (0,9 ms inclusive, na exceção).
- Batalha: 28,00 s de jogo em 39,96 s reais.
- Relógio na tela: 2:30 → 2:06 (24 s) em 34,58 s reais = **0,69** (`logs/g71b/shots-run1/`, leitura com 1 s de resolução).

**Consequências:**
- corrigir o sono leva o jogo de 0,70 a 1,00 (cerca de 43% mais rápido);
- a 60, `frameTime` vira 1/60 e o movimento é escalado por 0,5: o original foi feito para isso;
- pedir 60 **sem** corrigir o sono daria ~31 ms por quadro, isto é, ~32 atualizações por segundo e velocidade de ~0,53 [inferência pelo mesmo passo de 15,6 ms].

## Tarefa 3 — PresentMon
- **PresentMon 2.6.0** (Intel), do repositório oficial `GameTechDev/PresentMon`. SHA-256 `b2a706bc…88f1af`, igual ao publicado na página; assinatura digital da Intel válida. Só o executável avulso, em `logs/g71b/presentmon-2.6.0/`: sem instalador, serviço ou elevação (a conta já está no grupo de log de desempenho). Sessões de captura encerradas.
- Três janelas de 10 s na mesma batalha (`run-3`), com o leitor de memória junto. O cronômetro é o contador de alta resolução do Windows.

| Janela | FPS (PresentMon) | Intervalo médio (PresentMon) | p5–p95 | Atualizações/s (memória) | Tempo de jogo | Tempo real | **Razão** |
|---|---|---|---|---|---|---|---|
| 1 | **21,01** | **47,71 ms** | 46,2–49,1 | 20,96 | 6,967 s | 9,969 s | **0,699** |
| 2 | **21,07** | **47,64 ms** | 46,0–48,9 | 20,98 | 6,933 s | 9,914 s | **0,699** |
| 3 | **21,03** | **47,62 ms** | 45,7–49,2 | 21,00 | 6,967 s | 9,953 s | **0,700** |
| Hipótese | 21,4 | ~46,5 ms | — | — | — | — | 0,70 |

- **Tempo de jogo** é `Global::timer`, o relógio da lógica lido na memória. O relógio da tela só tem segundos: 2:32 → 2:05 (27 s) em 37,3 s reais, do primeiro ao último par de capturas (0,72, com erro de 1 s e as capturas no meio), coerente com 0,70.
- **Comparação:** a razão bate. O FPS ficou em 21,0, um pouco abaixo dos 21,4 dos logs antigos, pela mesma granularidade (passos de 15–16 ms hoje).
- **A GPU não é o limite:** `MsGPUBusy` médio de **1,63–1,69 ms** (máximo 2,05). `MsInPresentAPI` de 0,36 ms: a apresentação não bloqueia.
- Modo de apresentação: `Composed: Copy with GPU GDI`, intervalo de sincronização 1.
- CPU da thread do jogo: 32–34 milhões de ciclos por quadro (cerca de 9 ms a 3,6 GHz).
- **CSVs:** `logs/g71b/presentmon-w1.csv`, `-w2.csv` e `-w3.csv`; do jogo, `pm-frames-w1…3.csv`; resumo em `analysis-pm.txt`.

Os avisos do PresentMon sobre elevação só se referem a processos de outra conta ou de vida curta; o carregador foi reconhecido.

## Também lido em execução (pendências da G7.1)
`ram` = 0, `gpuPower` = **999**, `lightingSystem` = 0, `highFpsSetting` = 0. Confirma a inferência da G7.1: a potência da GPU é corrigida depois da partida e a luz deferred não está em uso.

## Integridade
- Hashes antes e depois **iguais**, nas duas rodadas de medição (`logs/g71b/hashes-before.sha256`, `hashes-after.sha256`, `hashes-before-pm.sha256`, `hashes-after-pm.sha256`): `data.fm`, `bootup_graphics_prefs.dat`, `bug_report.txt`, `controls.ini`, fontes, executável, biblioteca, APKs e AGENTS.md.
- O jogo rodou com **cópia** do perfil (`logs/g71b/run-copy`). Nenhum tiro; HE 80 e AP 22 iguais. Oferta de anúncio recusada; nenhuma compra.
- Saída 0 nas três execuções. A única coisa baixada foi o PresentMon. Sem commit, push ou upload.
- `g67loader.exe` e `build/g66loader.exe` não foram usados.

## Não determinado
- A espera dentro do trecho medido na exceção da run 1.
- Se 60 fps se sustenta: nesta cena, CPU (~9 ms) e GPU (~1,7 ms) cabem em 16,7 ms, mas só foi medida uma batalha, a 1280×720, com sombras e deferred desligadas.
- Confirmação do conserto dentro do jogo.
