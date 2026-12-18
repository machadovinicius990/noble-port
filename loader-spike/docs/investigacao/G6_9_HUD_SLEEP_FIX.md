# HUD limpo no modo PC + correção do sono, numa build só

2026-11-29. Entregue para o teste físico do usuário; **sem aceite**.

**Build:** `build/g69hudsleep.exe` (cópia `build/g69hudsleep-0ed22d73.exe`)
SHA-256 `0ed22d73f5f4c0861aa2e49471d0ae8b199e7203bc5d57f84148b0f1d20f904f`

## Resultado

| Critério | Resultado |
|---|---|
| 30 fps | sim: 30,00 / 30,07 / 30,00 |
| Razão jogo/real | sim: 1,000 nas três janelas |
| HUD limpo no modo PC | sim, capturas e contador do jogo |
| Modo toque intacto | sim para o que foi testado (andar, mirar, botões de volta); ver "Não testado" |
| `data.fm` | hash igual antes e depois |
| Recursos do perfil | nenhum gasto; 0 tiros |

## O que foi juntado

- Código de partida: `src/` da G6.9, que **já contém** o HUD limpo da G6.7. A lógica do HUD não foi reescrita nem alterada.
- Por cima, só a correção do sono da G7.1c (A + B).
- `g71cloader.exe` não serviu como código de partida porque foi feito da G6.6d, sem o HUD. Ele é a referência "antes" das capturas.
- **Consequência:** em relação ao `g71cloader.exe`, esta build traz também o que a G6.8 (primeiro tiro) e a G6.9 (setas laterais escondidas) já tinham no código da G6.9. Em relação ao `g69loader.exe`, muda só o sono.

## Código antes e depois

Arquivos tocados: `src/loader.cpp` e `build.sh` (nome da saída e `-lwinmm`). Diffs completos: `logs/g69/hudsleep/hudsleep-loader.diff` e `hudsleep-build.diff`. No `loader.cpp` só há linhas novas; nenhuma linha anterior foi alterada ou removida.

**Antes** (`src/loader.cpp` da G6.9): o laço do jogo chamava `Threads::sleepUSeconds`, que terminava em `Sleep` com o relógio de 15,6 ms. O quadro de 33,3 ms virava cerca de 47 ms.

```cpp
int main(int argc, char** argv) {
    std::string lib = "E:/Project noble/analysys/x86_64/liborigingame.so";
    ...
    install_direct_look_hook();
    install_set_vis_hook();
    resolve_pc_commands();
```

**Depois:**

```cpp
#include <timeapi.h>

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
static void install_frame_wait() {   // troca só a entrada de importação de Threads::sleepUSeconds, na memória
    uint8_t* st = (uint8_t*)g_image.base + 0x1519380; void* fn = (void*)find_symbol("_ZN7Threads13sleepUSecondsEf");
    void** slot = (st[0] == 0xFF && st[1] == 0x25) ? (void**)(st + 6 + *(int32_t*)(st + 2)) : nullptr;
    if (!slot || !fn || *slot != fn) { slog("G7.1c frame wait: import slot not matched; the original sleep stays"); return; }
    DWORD old; VirtualProtect(slot, 8, PAGE_READWRITE, &old); *slot = (void*)&g71c_frame_wait; VirtualProtect(slot, 8, old, &old);
    slog("G7.1c frame wait: Threads::sleepUSeconds import slot redirected");
}

int main(int argc, char** argv) {
    const MMRESULT g71c_timer = timeBeginPeriod(1);
    std::string lib = "E:/Project noble/analysys/x86_64/liborigingame.so";
    ...
    install_direct_look_hook();
    install_set_vis_hook();
    install_frame_wait();   // G7.1c
    resolve_pc_commands();
    ...
    timeEndPeriod(1);       // no encerramento
```

No registro da execução: `import slot redirected` e `timeBeginPeriod(1) -> 0 (0 = ok)`.

## Medição (PresentMon 2.6.0, batalha no modo PC, HUD escondido)

| Janela | FPS | Intervalo médio | Maior intervalo | Tempo de jogo | Tempo real | Razão |
|---|---|---|---|---|---|---|
| 1 | 30,00 | 33,34 ms | 36,73 ms | 9,967 s | 9,968 s | **1,000** |
| 2 | 30,07 | 33,33 ms | 36,58 ms | 9,967 s | 9,968 s | **1,000** |
| 3 | 30,00 | 33,33 ms | 37,85 ms | 9,967 s | 9,968 s | **1,000** |

- FPS e intervalos: PresentMon. Tempo de jogo: `Global::timer` lido da memória, só leitura (299 atualizações por janela).
- Custo da espera: 35–38 M ciclos da thread do jogo por quadro.
- CSVs: `logs/g69/hudsleep/M1-presentmon-w1.csv`, `-w2.csv`, `-w3.csv`; memória em `M1-frames-w1.csv` a `w3.csv`; resumo em `M1-analysis.txt`.

## HUD

Capturas em `logs/g69/hudsleep/` (BMP originais em `shots-M1/`):

| Modo | Antes (`g71cloader.exe`) | Depois (`g69hudsleep.exe`) |
|---|---|---|
| PC | `before-pc.png` | `M1-battle-pc.png`, `M1-01-pc-after-windows.png` |
| Toque | `before-touch.png` | `M1-02-touch.png` |

- **Escondidos no modo PC:** botão de tiro, correr, escudo, mira, comando, emblema de pausa, setas laterais e joystick.
- **Continuam visíveis:** vida, munição (27/27), munição especial, placar, relógio, retículo, marcadores, avisos e o ↻ do Auto Play.
- **No registro:** 2.648 quadros escondidos até a última marca antes do Scroll Lock e **0** reaparições em toda a execução.
- **Toque:** Scroll Lock devolveu todos os botões, nas mesmas posições de antes. No toque, o arrasto do joystick andou (`M1-03`), o arrasto de olhar virou a câmera (`M1-04`) e o botão de mira ligou e desligou (`M1-05`, `M1-06`).
- **Volta ao modo PC:** botões escondidos de novo (`M1-07`), W andou (`M1-08`), Esc abriu a pausa (`M1-09`).

## Não testado

- **Cobertura:** o herói não entrou em cobertura nesta partida. O código do HUD é o mesmo da G6.7/G6.9, mas o botão/indicador de cobertura não foi capturado aqui.
- **Tiro e recarga,** nos dois modos: AP selecionada, não atirei. Escudo e correr pelo toque também não foram acionados.
- **Primeiro tiro (G6.8)** com o novo ritmo de quadros.
- Mouse e teclado físicos; sessão longa; janela minimizada; modo estratégico.
- As medições foram feitas no modo PC; não medi FPS no modo toque.

## Integridade

- Hashes: `logs/g69/hudsleep/hashes-before.sha256` e `hashes-after.sha256`. Só dois mudaram:

| Arquivo | Antes | Depois |
|---|---|---|
| `src/loader.cpp` | `6c6f0d4ded42cc91e0155eaddfbe6bcfc1c28561bfa0e6a038a9aee1509c86d8` | `e3b4c107140f121800cee68d57a2f5c50d4963caf03f086eaca01e639378be99` |
| `build.sh` | `a0e23734d10a269ac02854f2b7e952f380fd66e6b74cc4852f024fe232e8694b` | `6c0ba4c62d00b2f5f57d01b4f24e3cab9aa6b2d0b2d18df4c52ef7946aa13ca8` |

- `data.fm` igual (`e25e4b517a14eee47d0753c819329b9f246d6e54b0fe9938e124cc50c25d36ef`); `controls.ini`, `shims.cpp`, `platform.cpp`, biblioteca, APKs, builds anteriores e AGENTS.md iguais. Cópias em `src-before/` e `before/`.
- O jogo rodou com uma cópia do perfil (`run-copy-M1`). 0 tiros; munição 27/27 e AP x22 em todas as capturas. O registro não tem chamada de compra nem de exibir anúncio; há as consultas de abertura `requestProducts`, `networkRequest` e `isRewardedVideoAvailable` (respondida com falso). Loja não aberta. Saída 0.
- Gráficos, 60 fps e controles: sem mudança nesta etapa. Sem commit, push ou upload.

## Correção da entrega G7.1c

- O arquivo `G7_1C_SLEEP_FIX_STUDY.md` foi entregue com os comandos de teste danificados (caracteres de controle no lugar das barras). Corrigido agora; a versão anterior está em `logs/g71c/G7_1C_SLEEP_FIX_STUDY-damaged-663f6e20.md` e o `G7_1C_HASHES.sha256` foi refeito.
- A afirmação de que o diff "encaixa" no código da G6.9 estava errada: um dos seis blocos falhava (a chamada `install_frame_wait`). Foi colocado à mão, logo depois de `install_set_vis_hook`.

## Para testar

```
.\build\g69hudsleep.exe --run-dir logs\g69\hudsleep\run-copy-M1 --log logs\g69\hudsleep\run-user.log --seconds 3600
```
Sem `--run-dir`, o jogo usa o perfil real.
