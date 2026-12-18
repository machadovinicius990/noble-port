# Correção do sono na base da G6.9

2026-11-29. Entregue para o teste físico do usuário; **sem aceite**.

**Build:** `build/g69hudsleep.exe`, SHA-256 `0ed22d73f5f4c0861aa2e49471d0ae8b199e7203bc5d57f84148b0f1d20f904f`

Esta build foi feita na etapa anterior (`G6_9_HUD_SLEEP_FIX.md`) e já é o que este pedido descreve: código da G6.9 + sono A + B. Não foi recompilada. Nesta etapa ela foi medida e testada outra vez.

## Sobre a base

O pedido cita `g66loader-g66d-09734ba1.exe` como já tendo o HUD limpo. Ela não tem. Conferência por marcadores dentro dos executáveis:

| Executável | HUD limpo | Setas escondidas | Sono A + B |
|---|---|---|---|
| `g66loader-g66d-09734ba1.exe` | não | não | não |
| `g69loader.exe` | sim | sim | não |
| `g71cloader.exe` | não | não | sim |
| **`g69hudsleep.exe`** | **sim** | **sim** | **sim** |

Usar a G6.6d daria só o sono, igual ao `g71cloader.exe`. Por isso a base é o código da G6.9. Em relação ao `g69loader.exe`, a única diferença é o sono.

## Código antes e depois

Tocados (na etapa anterior): `src/loader.cpp` e `build.sh`. Diffs: `logs/g69/hudsleep/hudsleep-loader.diff` e `hudsleep-build.diff`. No `loader.cpp` só há linhas novas.

**Antes:** `Threads::sleepUSeconds` terminava em `Sleep` com o relógio de 15,6 ms; o quadro de 33,3 ms virava cerca de 47 ms.

```cpp
int main(int argc, char** argv) {
    std::string lib = "E:/Project noble/analysys/x86_64/liborigingame.so";
    ...
    install_set_vis_hook();
    resolve_pc_commands();
```

**Depois:**

```cpp
static void SYSV g71c_frame_wait(float us) {
    if (!(us > 0.0f)) return;
    if (us > 1000000.0f) us = 1000000.0f;
    LARGE_INTEGER f, t; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t);
    const long long end = t.QuadPart + (long long)((double)us * 1e-6 * (double)f.QuadPart);
    for (;;) {
        QueryPerformanceCounter(&t);
        const double left_ms = (double)(end - t.QuadPart) * 1000.0 / (double)f.QuadPart;
        if (left_ms <= 0.0) return;
        if (left_ms > 3.0) Sleep((DWORD)(left_ms - 2.0)); else YieldProcessor();   // B: espera ativa no fim
    }
}
// install_frame_wait(): troca, na memória, a entrada de importação de Threads::sleepUSeconds por g71c_frame_wait

int main(int argc, char** argv) {
    const MMRESULT g71c_timer = timeBeginPeriod(1);                                // A: relógio de 1 ms
    std::string lib = "E:/Project noble/analysys/x86_64/liborigingame.so";
    ...
    install_set_vis_hook();
    install_frame_wait();   // G7.1c
    resolve_pc_commands();
    ...
    timeEndPeriod(1);       // no encerramento
```

## Medições (PresentMon 2.6.0, batalha, modo PC)

Nesta etapa (execução M2):

| Janela | FPS | Intervalo médio | Maior intervalo | Tempo de jogo | Tempo real | Razão |
|---|---|---|---|---|---|---|
| 1 | 29,92 | 33,42 ms | 85,10 ms | 9,933 s | 9,960 s | **0,997** |
| 2 | 30,05 | 33,34 ms | 43,52 ms | 9,967 s | 9,968 s | **1,000** |
| 3 | 30,02 | 33,34 ms | 34,91 ms | 9,967 s | 9,968 s | **1,000** |

Etapa anterior, mesmo executável (execução M1): 30,00 / 30,07 / 30,00 fps; razão 1,000 / 1,000 / 1,000.

- **Janela 1 da M2:** um único engasgo, 5,9 s depois do início da janela (85 ms entre dois quadros; GPU 1,4–1,5 ms, então não foi a placa de vídeo). O jogo perdeu cerca de um quadro e voltou ao ritmo. A causa não foi investigada. Sem esse quadro, o ritmo da janela é o mesmo (mediana de 33,32 ms). Não repeti a medição para trocar o número.
- **Alvo:** atingido em 5 das 6 janelas; a outra ficou em 0,997.
- FPS e intervalos: PresentMon. Tempo de jogo: `Global::timer` lido da memória (só leitura), contra o cronômetro do agente.
- CSVs: `logs/g69/merge/M2-presentmon-w1.csv` a `w3.csv`, `M2-frames-w1.csv` a `w3.csv`; resumo em `M2-analysis.txt`. Da M1: `logs/g69/hudsleep/M1-*.csv`.

## HUD

Capturas em `logs/g69/merge/`:

- **PC:** `M2-battle-pc.png`, `M2-01-pc-walk.png`, `M2-03-pc-toward-cover.png`. Botões de toque escondidos; vida, pente 27/27, munição especial x22, placar, relógio, retículo, marcadores, avisos e o ↻ visíveis.
- **Toque:** `M2-04-touch.png` (todos os botões de volta) e `M2-05-touch-move.png` (arrasto do joystick). Volta ao PC: `M2-06-pc.png`.
- **No registro:** 0 reaparições em 5.570 quadros (M2) e 2.958 (M3).
- Toque testado também na M1: olhar e mira (`logs/g69/hudsleep/M1-04` a `M1-06`).

## Não demonstrado

- **Indicador de cobertura nesta build:** tentei levar o herói aos sacos nas execuções M2 e M3 e não consegui; na M3 ele ficou sob fogo e encerrei. A evidência existente é da G6.7 (`G6_7_HUD_CLEAN_IMPL.md`, captura 08); o código do HUD não mudou no sono.
- Tiro e recarga (AP selecionada; não atirei); correr e escudo pelo toque; FPS no modo toque.
- Mouse e teclado físicos, sessão longa, janela minimizada, modo estratégico.

## Integridade

- Nesta etapa nenhum arquivo de código foi tocado: `logs/g69/merge/hashes-before.sha256` e `hashes-after.sha256` são **iguais** (inclui `data.fm`, `controls.ini`, `src/*`, builds, biblioteca, APKs e AGENTS.md).
- Da correção, na etapa anterior:

| Arquivo | Antes | Depois |
|---|---|---|
| `src/loader.cpp` | `6c6f0d4ded42cc91e0155eaddfbe6bcfc1c28561bfa0e6a038a9aee1509c86d8` | `e3b4c107140f121800cee68d57a2f5c50d4963caf03f086eaca01e639378be99` |
| `build.sh` | `a0e23734d10a269ac02854f2b7e952f380fd66e6b74cc4852f024fe232e8694b` | `6c0ba4c62d00b2f5f57d01b4f24e3cab9aa6b2d0b2d18df4c52ef7946aa13ca8` |

- `data.fm`: `e25e4b517a14eee47d0753c819329b9f246d6e54b0fe9938e124cc50c25d36ef` antes e depois. As execuções usaram cópias do perfil.
- 0 tiros; pente 27/27 e AP x22 nas capturas. Nenhuma chamada de compra ou de exibir anúncio no registro; loja não aberta. Saída 0 nas execuções M2 e M3.
- Sem commit, push ou upload.

## Para testar

```
.\build\g69hudsleep.exe --run-dir logs\g69\merge\run-copy-M2 --log logs\g69\merge\run-user.log --seconds 3600
```
Sem `--run-dir`, o jogo usa o perfil real.
