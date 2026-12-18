# G7.7 — Estabilização gráfica e opções no .ini

2026-12-01. Entregue para o teste físico do usuário; **sem aceite**.

## Resultado

Uma build só, **`build/g77loader.exe`** (`ebadf65b81cc694a651cae778a4fc28a7e0edaa849c7cde7c6e3db9363fb9466`), no lugar de `g73loader.exe` e `g73loader-ram.exe` (as duas continuam em `build/`, iguais).

| Critério | Situação | Prova |
|---|---|---|
| Imagem encolhida corrigida | **sim**, a 75% e a 50%, ida e volta, em batalha | `BA-1`, `BA-2`, `D-*-WINDOW.png` (capturas da janela real) |
| SHADOWS e SOFT SHADOWS travadas em Off | **sim**, mesmo com Ultra e On já gravadas; o clique não muda | `BA-5`, log e preferências da execução D |
| Sem escurecimento | **sim**: brilho do mapa 51 → 75 (72 na referência sem sombras) | `BA-4`, `diff.txt` |
| LIGHTING Low como padrão com `zero` | **sim**: sem manchas nem faces pretas/vermelhas no menu e na batalha | `BA-3`, `BA-6` |
| `device_memory`, `fps`, `window_size` após reinício | **sim** | execuções B3, F, G, H, I |
| `device_memory` une as duas builds | **sim** | `real` igual à `-ram` no menu (0,4% dos pontos diferem) |
| `data.fm` inalterado | **sim**: `e25e4b517a14eee47d0753c819329b9f246d6e54b0fe9938e124cc50c25d36ef` antes e depois | `hashes-before/after` |

## O que mudou

Tocados: `src/loader.cpp`, `src/platform.cpp`, `build.sh`. Novo: `run/graphics.ini`. Diffs: `logs/g77/g77-*.diff`. `shims.cpp` e `controls.ini` iguais. Nada no disco da biblioteca ou do perfil: os ajustes do jogo são só na memória.

### 1. Imagem encolhida
- **Causa, confirmada no log:** não era viewport nem projeção. Na luz simples, o jogo muda a resolução pedindo ao Android um buffer menor (`ANativeWindow_setBuffersGeometry(960, 540)`), que o Android estica para a tela. O carregador ignorava o pedido: a superfície ficava em 1280×720 e o jogo desenhava só num canto.
- **Correção:** o carregador cria a superfície no tamanho pedido e o ANGLE a estica (`EGL_ANGLE_window_fixed_size`). Se o tamanho pedido for o da janela, tudo fica como antes.
- **Corrige a G7.6:** eu disse que RESOLUTION não fazia nada com RAM 0. Faz, por este caminho: em `zero`, Low gerou um buffer de 640×360, esticado para a janela inteira (execução A).

### 2. SHADOWS e SOFT SHADOWS
- SHADOWS: três testes de RAM do jogo (0x124890b, 0xe733d4, 0xe73401) passam a recusar sombras. É o mesmo caminho que já as deixava em Off com RAM 0. Os bytes são conferidos antes; se não baterem, nada muda e o log avisa.
- SOFT SHADOWS (`ssao`): a escolha On é desabilitada pela função do próprio jogo (`GraphicsOption::disableChoice`).
- A trava vale em `zero` e em `real`. **As sombras continuam sem funcionar**; isto só as desliga.

### 3. LIGHTING Low em `zero`
- Aplicado a cada início. O menu ainda sobe para High **na sessão**; ao reiniciar volta para Low.
- Em `real`, vale o que está no perfil: depois de usar `zero`, voltou sozinho para High (execução B3).

### 4. `run/graphics.ini`

```
[graphics]
device_memory = zero      # zero ou real
fps = 60                  # 30 ou 60
window_size = 1280x720    # 640x360 a 7680x4320
```

- Lido só no início. Criado com os padrões se não existir. Valor inválido: usa o padrão e avisa no log.
- `--graphics-ini ARQUIVO` usa outro arquivo; `--size` continua valendo mais que `window_size`.
- Separado do `controls.ini` de propósito: o carregador reescreve aquele arquivo e apagaria chaves que não conhece.

## Testes (cópias do perfil; entrada por roteiro)

| Execução | .ini | O que provou |
|---|---|---|
| A (build anterior `95bf757f…`) | zero | Menu limpo; SHADOWS/SOFT travadas; RESOLUTION Low estica. **Achou um erro meu**: LIGHTING ficava presa em Low; corrigido na build final |
| B, B2, B3 | zero, zero, real | High na sessão; volta a Low ao reiniciar; `real` volta ao High do perfil |
| D | real, sombras Ultra e SOFT On gravadas | Em batalha: trava; RESOLUTION + LIGHTING juntas a 75% e 50%; volta a 100%; só LIGHTING |
| E, E2 | real | Mapa estratégico sem escurecimento |
| F | real, 30, 1600×900 | 30,03 fps; janela 1600×900; batalha, W e mouse |
| G | zero, 30, 960×540 | 30 fps e janela 960×540 |
| H | valores inválidos | três avisos e os padrões; chave desconhecida ignorada |
| I | arquivo inexistente, `--size 1024x576` | arquivo criado; `--size` vence |
| J | zero | Batalha limpa, W e mouse |
| K | 1920×1080 | a janela **não cabe** (ver abaixo) |

| FPS (PresentMon, 10 s, batalha) | FPS | Maior intervalo | GPU | Jogo ÷ real |
|---|---|---|---|---|
| `zero`, 60 (J) | 60,01 | 24,8 ms | 1,24 ms | 1,000 |
| `real`, 60 (D) | 59,73 | 80,2 ms | 1,85 ms | 0,999 |
| `real`, 30, 1600×900 (F) | 30,03 | 33,8 ms | 2,20 ms | 1,000 |

Nas 13 execuções da lista: saída 0, 0 falhas de shader e programa, 0 chamadas de compra ou de exibir anúncio.

## Limitações

1. **`window_size` grande demais:** em tela 1920×1080, pedir 1920×1080 dá 1920×1061 e parte da janela fica fora da tela, porque ela mantém bordas e começa em (60, 60). 1600×900 cabe. Tela cheia sem bordas seria outra etapa.
2. **Voltar só LIGHTING para High depois de RESOLUTION Low:** a imagem ocupa a janela, mas fica mais borrada que o normal (a escala vale duas vezes). Mudar RESOLUTION corrige. O código do jogo é assim; não alterei.
3. **Trocar a resolução recarrega as texturas:** 2 a 6 s parado.
4. **LIGHTING High → Low ao vivo, em `real`:** alguns objetos do mapa ficam com brilho estranho até reiniciar (`BA-4`, à direita; limpo em `E2-st-low-restart.png`).
5. **High em `zero`** continua com as manchas, se o usuário escolher.
6. Os riscos brancos na chuva com `real` (G7.6, G5) não foram investigados.
7. Não testado: mouse e teclado físicos, arrastar a borda da janela com resolução reduzida, sessão longa, modo toque com resolução reduzida, Skirmish e Survival.
8. O escopo falava em não depender do menu nativo. As três chaves do .ini não dependem; LIGHTING, RESOLUTION e LEVEL DETAIL continuam só no menu.

## Integridade

- Iguais antes e depois: `data.fm`, preferências, `controls.ini`, `shims.cpp`, `g73loader.exe`, `g73loader-ram.exe`, biblioteca, APKs e AGENTS.md. Mudaram só os três arquivos acima; `run/graphics.ini` é novo.
- Uma tentativa foi descartada (`discarded-C`): usei uma cópia de perfil no meio de um mapa e o roteiro abriu telas erradas. Só cópia.
- AP 22, HE 80 e pente 27/27 nas batalhas; nenhum tiro meu. `g67loader.exe` e `g66loader.exe` não usados. Sem commit, push ou upload.
- Hashes: `G7_7_HASHES.sha256`. Código anterior: `logs/g77/src-before/` e `logs/g77/build.sh`.

## Para testar

```
.\build\g77loader.exe --run-dir logs\g77\run-copy-J --log logs\g77\run-user.log --seconds 3600
```

Para ver a luz deferred, troque `device_memory` para `real` em `run/graphics.ini` e reabra. **Sem `--run-dir`, o jogo usa e grava o perfil real**: como `zero` força Low, a preferência de luz em `bootup_graphics_prefs.dat` muda.
