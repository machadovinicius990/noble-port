# G7.1c — Correção do sono do carregador

Data: 29/11. Base: `build/g66loader-g66d-09734ba1.exe`. **Build nova: `build/g71cloader.exe`**, SHA-256 `5d7a882933fe9f7e6f43995f0461b6ce4bb0c9e16b70b90850be9805e803d10d` (cópia `g71cloader-AB-5d7a8829.exe`).

**Resultado: alvo atingido.** 30,0 fps e razão 1,000 nas três janelas. Sem aceite: falta o teste físico do usuário.

## De onde foi compilada
- Dos fontes da G6.6d (`logs/g67/src-before/`, hashes iguais aos de `HASHES-G6.6D.sha256`), copiados para `logs/g71c/src/`. **`src/` não foi alterada**, inclusive `src/shims.cpp`.
- Por isso a build **não** tem o HUD limpo, o primeiro tiro e as setas (G6.7–G6.9). O mesmo diff aplica no `src/loader.cpp` atual (conferido em simulação, sem gravar).
- Só o `loader.cpp` da cópia mudou (`logs/g71c/g71c-loader.diff`), mais `-lwinmm` na ligação.

## Antes
```cpp
// src/shims.cpp:410 — usada pelo sono do quadro (Threads::sleepUSeconds -> sleep_for -> nanosleep)
extern "C" SYSV int sh_nanosleep(const ts64* r, ts64* rem) { Sleep((DWORD)(r->sec * 1000 + (r->nsec + 999999) / 1000000)); ... }
// main(): nenhum pedido de relógio; o processo fica no passo de ~15,6 ms
```

## Depois
```cpp
int main(...) { const MMRESULT g71c_timer = timeBeginPeriod(1); ... timeEndPeriod(1); }

static void SYSV g71c_frame_wait(float us) {
    if (!(us > 0.0f)) return;
    if (us > 1000000.0f) us = 1000000.0f;
    LARGE_INTEGER f, t; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t);
    const long long end = t.QuadPart + (long long)((double)us * 1e-6 * (double)f.QuadPart);
    for (;;) {
        QueryPerformanceCounter(&t);
        const double left_ms = (double)(end - t.QuadPart) * 1000.0 / (double)f.QuadPart;
        if (left_ms <= 0.0) return;
        if (left_ms > 3.0) Sleep((DWORD)(left_ms - 2.0)); else YieldProcessor();
    }
}
```
A função entra no lugar de `Threads::sleepUSeconds` só na memória (slot de importação), com conferência antes. O único chamador é o laço de quadros (0xcc6844); as outras esperas do jogo continuam no código original.

### Por que A e B
A opção A sozinha (build `g71cloader-A-62b97889.exe`) deu **29,0–29,2 fps e razão 0,97**: o `Sleep` arredonda para cima em milissegundos inteiros e termina um pouco tarde (34,4 ms). Não atingia o alvo. A build final soma a espera ativa curta da B, de até ~3 ms por quadro.

## Medição (PresentMon 2.6.0 + memória do jogo; batalha, 3 janelas de 10 s)
| Janela | FPS (PresentMon) | Intervalo médio | p5–p95 | Atualizações/s | Tempo de jogo | Tempo real | **Razão** |
|---|---|---|---|---|---|---|---|
| 1 | **30,05** | 33,33 ms | 32,2–34,5 | 30,00 | 9,967 s | 9,968 s | **1,000** |
| 2 | **30,05** | 33,34 ms | 32,5–34,3 | 30,00 | 9,967 s | 9,968 s | **1,000** |
| 3 | **30,03** | 33,33 ms | 32,5–34,1 | 30,00 | 9,967 s | 9,968 s | **1,000** |

Relógio da tela: 2:28 → 1:55 = **33 s em 33,1 s reais** (`logs/g71c/shots-AB/`).

## Antes e depois
| | G6.6d (G7.1b) | A | **G7.1c (A+B)** | Alvo |
|---|---|---|---|---|
| FPS | 21,0 | 29,1 | **30,0** | 30 |
| Intervalo médio | 47,6 ms | 34,4 ms | **33,3 ms** | 33,3 |
| Razão jogo/real | 0,70 | 0,97 | **1,000** | 1,00 |
| Maior intervalo nas janelas | 60,0 ms | 37,8 ms | 43,2 ms | — |

CSVs: `logs/g71c/AB-presentmon-w1…3.csv` e `AB-frames-w1…3.csv`; a opção A, em `A-*.csv`. Resumos: `AB-analysis.txt` e `A-analysis.txt`.

## Custo e efeitos
- Ciclos da thread do jogo por quadro: 39 milhões, contra 32–34 (G7.1b) e 30–32 (A). A espera ativa custa cerca de 2 ms de um núcleo por quadro.
- `timeBeginPeriod(1)` vale para o processo inteiro: outras esperas curtas (som, volta da janela principal, que dorme 5 ms) também ficam mais precisas.
- **O jogo fica cerca de 43% mais rápido que antes**, na velocidade original: inimigos, mira e janela da recarga rápida mudam de ritmo na mão do jogador.

## Controles (`logs/g71c/run-controls.log`, entrada simulada)
W andou e entrou na cobertura; mouse girou; mira com o botão direito; Shift correu; Scroll Lock e Esc (pausa) responderam. Saída 0.

## Não testado
- Tiro e recarga: a partida abriu com AP selecionada; não atirei.
- Mouse e teclado físicos; sessão longa; janela minimizada; modo estratégico.
- 60 fps: não foi ligado.

## Integridade
- `data.fm`, `bootup_graphics_prefs.dat`, `bug_report.txt`, `controls.ini`, `src/*`, a build base, biblioteca, APKs e AGENTS.md: hashes **iguais** antes e depois (`logs/g71c/hashes-before.sha256` e `hashes-after.sha256`).
- O jogo rodou com cópia do perfil. 0 tiros; HE 80 e AP 22 no início das batalhas. Anúncio recusado, nenhuma compra. Saída 0 nas três execuções.
- Sem commit, push ou upload. `g67loader.exe` e `build/g66loader.exe` não foram usados.

## Para testar
```
.\build\g71cloader.exe --log logs\g71c\run-user.log --seconds 3600
```
Esse comando usa o seu perfil real. Para não gravar nele, acrescente `--run-dir logs\g71c\run-copy`.
