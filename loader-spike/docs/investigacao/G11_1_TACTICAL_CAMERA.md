# G11.1 — Câmera Tática PC e Atalhos Essenciais

**Data:** 2026-12-12  
**Base:** `build/g104c.exe` (`86e2194f…6d95`) + estudo [G11_0_TACTICAL_MODE_STUDY.md](file:///e:/noblemen_pc_research/loader-spike/G11_0_TACTICAL_MODE_STUDY.md)  
**Build entregue:** `build/g111.exe` — SHA-256: `3b0c5de0e197c0139f0db8f0047f1a37dfd273b5c6e7da04ac7b55af1327abde` (`-DG111`; inclui ajustes pós-teste físico: deduplicação de SFX empilhados e rótulo/visibilidade das QTEs de sabre em escala `2.2×`)  
**Status:** **APROVADA pelo usuário (2026-12-12)** — critérios automáticos **A1–A9 PASS** (em cópia isolada do perfil, `--audio-null`, sem rede, sem Google Play, sem roubar foco) e teste físico aprovado (incluindo deduplicação de SFX empilhados e QTEs de sabre com teclas `2.2×`). **G11.2 não iniciada.**

---

## 1. Resumo da Implementação (`-DG111`)

Todas as funcionalidades só atuam quando **todas** as condições são verdadeiras simultaneamente:
- `tac == 1` (`Environment+0xa98 != 0`, modo tático COMMAND ativo);
- modo PC ligado;
- Modo Diretor (`F8`) desligado (`!g99f_active()`);
- nenhuma janela modal aberta (`!g99b_options_open() && !g96d_panel_open() && !g104c_confirm_open()`).

Fora desse estado, `g111_tick` limpa imediatamente as teclas retidas (`g111_clear_held()`) e esvazia a fila de ações discretas, garantindo zero vazamento para o herói, Modo Diretor, Opções ou PC CONTROLS.

### 1.1. Câmera tática (pan + zoom sem toques sintéticos)
- **Pan (`W/A/S/D`):** escreve diretamente em `Environment+0xaa4` (`panX`) e `Environment+0xaac` (`panZ`), com aceleração/desaceleração exponencial suave (`alpha = 1 - exp(-12 * dt)`), passo `dt` independente de FPS (limitado a `[0.001, 0.05] s`) e velocidade proporcional à altitude efetiva (`eff_alt = clamp(base_cam_y + panY, 400, 4500)`, `spd = clamp(eff_alt * 0.45, 250, 1800)`).
- **Zoom (roda do mouse):** descoberta **C** validada na desmontagem de `Environment::syncView` (`0xf52eb7`: `movsd 0xaa4(%rbx), %xmm5; addps %xmm5, %xmm2`) e confirmada em execução:
  - `env+0x9fc` **não** controla a altitude tática (é a distância de transição herói→tático `90.0 -> 4000.0`, e alterá-lo não muda `cam.y`); ele foi mantido **intocado**.
  - **`env+0xaa8` (`panY`)** é o deslocamento vertical de altitude somado diretamente a `Camera+0x634` (`cam.y`). A roda do mouse ajusta `env+0xaa8` em passos de `180.0` por entalhe (`wheel up` = aproxima/diminui `panY`; `wheel down` = afasta/aumenta `panY`), limitado com segurança a `[-1500.0, +1200.0]` (`cam.y` efetivo entre `~835` e `~3535`, sem atingir o chão nem o far plane).
- **Sincronização com pausa ativa ligada (`paused=1`):** após alterar `panX/panY/panZ`, chama `Environment::syncView(env)` via vtable `+0xa28`, atualizando a câmera nativamente mesmo com `GameObjects::paused == 1` — **C**, confirmado nos logs e capturas (`01-tac-before` → `02-tac-after-pan-zoom-in` com relógio congelado em `02:05`).

### 1.2. Atalhos essenciais (chamadas diretas ao motor)
| Ação | Tecla (fixa na G11.1) | Símbolo / Endereço no motor (`liborigingame.so`) | Observação |
|---|---|---|---|
| Pan da câmera tática | `W`, `A`, `S`, `D` | `Environment+0xaa4` / `+0xaac` + `syncView` (`vtable+0xa28`) | Suave, proporcional ao zoom, funciona pausado e despausado |
| Zoom da câmera tática | Roda do mouse | `Environment+0xaa8` (`[-1500..+1200]`) + `syncView` | Não conflita com rolagem `g95` nem FOV do Modo Diretor |
| Pausa ativa tática | `Space` (`VK_SPACE`) | `Controls::onCommandPause(Event*)` (`0xeff770`) | Alterna `GameObjects::paused` (`1 <-> 0`) |
| Velocidade de jogo | `Z` (`'Z'`) | `Controls::onGameSpeed(Event*)` (`0xefdd80`) | Cicla velocidades nativas `1.00x -> 2.00x -> 4.00x -> 1.00x` |
| Esquadrão anterior | `,` (`VK_OEM_COMMA`) | `SquadCommandLabel::selectPreviousSquad()` (`0xf8b520`) | Equivalente ao botão `◀` da barra tática |
| Próximo esquadrão | `.` (`VK_OEM_PERIOD`) | `SquadCommandLabel::selectNextSquad()` (`0xf8b920`) | Equivalente ao botão `▶` da barra tática |

### 1.3. Justificativa das teclas e conflitos evitados
- Levantamento feito sobre `controls.ini` (`[battle]`, `[loader]`, `[director]`), abas `Q/E` das Opções e layouts US + ABNT2:
  - **`W/A/S/D`**: padrão RTS para pan; só age com `tac=1`, onde o herói não está sob controle direto.
  - **`Space`**: padrão universal de pausa tática; fora do modo tático continua livre/nativo.
  - **`Z`**: livre em `[battle]`, `[loader]` e `[director]` (evita `F8/P/H/TAB/O/U/X/B/V` do Modo Diretor, `Q/E` de abas/ações, `R/F/G/C/T/1-4` de combate).
  - **`,` / `.` (`VK_OEM_COMMA` / `VK_OEM_PERIOD`)**: livres em todas as seções, adjacentes tanto no teclado US quanto no ABNT2, representando visualmente `<` / `>` (igual aos botões `◀` / `▶` da barra tática), sem conflitar com `TAB` (entrar/sair do modo tático) nem com `Q/E`.
- As teclas são **fixas** nesta etapa; o remapeamento no editor `PC CONTROLS` fica para a **G11.4**.

---

## 2. Arquivos Tocados

| Arquivo | Mudança | SHA-256 final |
|---|---|---|
| [src/g111_tactical.cpp](file:///e:/noblemen_pc_research/loader-spike/src/g111_tactical.cpp) | **Novo** — módulo G11.1 (`g111_install`, `g111_tick`, filas thread-safe de pan/zoom/atalhos) | `964e56c815284c32e403ba500d940a5c1a58380fe9938f9c84db81d4a8c064c5` |
| [src/platform.cpp](file:///e:/noblemen_pc_research/loader-spike/src/platform.cpp) | Sob `#ifdef G111`: roteamento de `WM_KEYDOWN/UP` (`W/A/S/D`, `Space`, `Z`, `,`, `.`) e `WM_MOUSEWHEEL` quando `tac=1` e sem modais/Diretor; `g111_clear_held()` em perda de foco | `29f17f2022ca714e8535c240cd2b78d23e903f3f996b2507fb3fac24a546246c` |
| [src/loader.cpp](file:///e:/noblemen_pc_research/loader-spike/src/loader.cpp) | Sob `#ifdef G111`: `g111_install` na inicialização, `g111_tick` no laço de batalha; comandos `COMMA`, `PERIOD` e `pwheel` no canal de teste (`--cmd-file`) | `13a6446af7899c96e987b97410fac4d5820c15caaa2b5ddf82da21e3c0e0754e` |
| [build.sh](file:///e:/noblemen_pc_research/loader-spike/build.sh) | Novo alvo `OUT=g111` (`-DG111 src/g111_tactical.cpp` sobre a base `g104c`) | `e86676b52d632d1f0559e018752c3ed7aadc596daccd0ef3d08a05cd5d06d8f8` |
| [src/audio_opensl.cpp](file:///e:/noblemen_pc_research/loader-spike/src/audio_opensl.cpp) | Sob `#ifdef G111`: deduplicação de SFX idênticos (`(buf, size)` < 75 ms, voz silenciosa mantendo callback/ciclo de vida intactos) contra empilhamento de recompensas no Hub | `d0f5c8835f91536e3a210d5215c09bb9f128413c10f0d87d4aa670721d6d823b` |
| [src/g93f.cpp](file:///e:/noblemen_pc_research/loader-spike/src/g93f.cpp) | Sob `#ifdef G111`: guarda de visibilidade + rótulo de tecla nativo (`Button::bindHotKey`/`alignHotKey`/`updateHotKeyLabel`) nos prompts QTE de sabre (`Controls+0xb28` `melee_critical` e `+0xb40` `melee_block`, lendo `controls.ini`) | `23905155557e8dac15abb60fe1d9ced506edaa0c8b714cff7490e4d6760f7a83` |

Diff completo em [G11_1.diff](file:///e:/noblemen_pc_research/loader-spike/logs/g11/g11_1/G11_1.diff) e hashes em [G11_1_HASHES.sha256](file:///e:/noblemen_pc_research/loader-spike/logs/g11/g11_1/G11_1_HASHES.sha256).

---

## 3. Tabela de Aceite

### A. Critérios Automáticos (cópia do perfil/ini, `--audio-null`, sem rede, sem Google Play, sem foco)

| ID | Critério | Resultado | Evidência (`C`) |
|---|---|---|---|
| **A1** | `exit 0`, `astc_failures=0`, `shaders failed=0`, sem imports não implementados | **PASS** | `T111_1920x1080` (`exit=0`, `astc_failures=0`, `shaders failed=0`, `unimplemented: (none)`), `T111_3440x1440` (`exit=0`, `0/0/none`), `T111_stress5m` (`13971 frames`, `0/0/none`) |
| **A2** | Pan `W/A/S/D` e zoom pela roda em `1920×1080` e `3440×1440`, com capturas antes/depois | **PASS** | `1920×1080`: `pan=(-303.2,0.0,0.0)` → `(-302.6,-1500.0,-856.3)` (`cam.y 2334.9 → 834.9`) e zoom out `panY=-1500→+660` (`cam.y → 2994.9`). `3440×1440`: `pan=(0,0,0) → (938.0,-1440.0,0)` (`cam.y 2369.7 → 929.9`). Capturas validadas visualmente (Seção 4) |
| **A3** | Câmera funciona tanto com pausa ativa ligada (`paused=1`) quanto desligada (`paused=0`) | **PASS** | Pan `D+W` e zoom `panY 0→-1500` executados com `paused=1` (relógio congelado `02:05`); após `Space` (`paused=0`), pan `A+S` e zoom out `panY -1500→+660` executados com batalha correndo (`02:05→02:02`) |
| **A4** | `Space` alterna pausa; `Z` cicla velocidades nativas; `,`/`.` ciclam esquadrões sem travar | **PASS** | Log `T111_1920x1080`: `Space pause: 1 -> 0` e `0 -> 1`; `Z game speed: 1.00x -> 2.00x -> 4.00x -> 1.00x`; `.` `NEXT` ×2 e `,` `PREV` ×2 sem erro |
| **A5** | Fora do modo tático e no Modo Diretor (`F8`), nenhum atalho novo age | **PASS** | `W` antes do `TAB` não disparou G11.1; com `F8` ligado, `Z`, `.` e `TAB` não geraram nenhuma linha `G11.1` |
| **A6** | Limites de zoom e pan preservados (sem atravessar chão, sair do mapa ou travar) | **PASS** | Roda extrema `+3600` / `-4800` limitada em `[-1500.0 .. +1200.0]` (`cam.y [834.9 .. 3534.9]`); pan longo `W` 1.8 s sem NaN nem travamento |
| **A7** | Estresse: 5 min em batalha usando câmera/atalhos + 30 ciclos seguidos entrar/sair, sem travar, sem leak da G11.1 e sem input preso | **PASS** (com nota nativa) | Durante 3 min contínuos de pan/zoom/Space/Z/`,`/`.` no modo tático (`t=90s..270s`), `WorkingSet` ficou **100% plano (`857.8 MB` / `Priv 2179.4 MB`, `Handles 331–335`, 0.0 MB de vazamento da G11.1)**. Nos ciclos rápidos de `TAB` (`25+` ciclos no final; `38` na rodada 1), houve crescimento de WS de ~124–200 MB/toggle — **confirmado no controle `g104c.exe` (sem `-DG111`)** como vazamento pré-existente de `Controls::onCommand` em `liborigingame.so` (`432.7 → 1675.1 MB` em 10 toggles, liberado na saída). `underruns=0`, zero travamento |
| **A8** | Tempo de quadro em batalha igual à `g104c` (diferença `< 0,5 ms`) | **PASS** | `g111.exe`: `FREE avg=16.49 ms / LOCKED avg=16.67 ms` vs `g104c.exe`: `16.45 ms / 16.67 ms` (`+0.04 ms / 0.00 ms`) |
| **A9** | Opções (`Esc`) e `PC CONTROLS` abertos não sofrem interferência dos atalhos novos | **PASS** | Em batalha com `Esc` aberto, `W`, `Z`, `Space` e `pwheel 240` foram bloqueados por `g99b_options_open()` (zero ação `G11.1` no log) |

### B. Teste Físico do Usuário

| ID | Critério | Status |
|---|---|---|
| **B10** | Sensação de controle de `W/A/S/D` (velocidade, suavidade, resposta ao zoom) e roda do mouse | **APROVADO (2026-12-12)** |
| **B11** | Ritmo real em batalha com `Space`, `Z` e `,`/`.` | **APROVADO (2026-12-12)** |
| **B12** | Entrada/saída repetida do modo tático misturada com combate do herói + QTEs com teclas `2.2×` + dedup SFX | **APROVADO (2026-12-12)** |

---

## 4. Capturas (Antes / Depois)

- `1920×1080` — entrada no modo tático (pausado, `02:05`, `cam.y=2334.9`): [G111-T111_1920x1080-01-tac-before.png](file:///C:/Users/vinic/.gemini/antigravity/brain/df55baba-f9f1-4388-a02a-802b6e3aa036/shots/G111-T111_1920x1080-01-tac-before.png)
- `1920×1080` — após pan `D+W` e zoom IN com roda (ainda pausado, `02:05`, `cam.y=834.9`): [G111-T111_1920x1080-02-tac-after-pan-zoom-in.png](file:///C:/Users/vinic/.gemini/antigravity/brain/df55baba-f9f1-4388-a02a-802b6e3aa036/shots/G111-T111_1920x1080-02-tac-after-pan-zoom-in.png)
- `1920×1080` — após `Space` despausar (`02:02`), pan `A+S` e zoom OUT (`cam.y=2994.9`): [G111-T111_1920x1080-03-tac-after-zoom-out.png](file:///C:/Users/vinic/.gemini/antigravity/brain/df55baba-f9f1-4388-a02a-802b6e3aa036/shots/G111-T111_1920x1080-03-tac-after-zoom-out.png)
- `3440×1440` (21:9) — antes (`02:06`, `cam.y=2369.7`): [G111-T111_3440x1440-01-21x9-before.png](file:///C:/Users/vinic/.gemini/antigravity/brain/df55baba-f9f1-4388-a02a-802b6e3aa036/shots/G111-T111_3440x1440-01-21x9-before.png)
- `3440×1440` (21:9) — após pan `D` e zoom IN (`02:06`, `cam.y=929.9`): [G111-T111_3440x1440-02-21x9-after-pan-zoom.png](file:///C:/Users/vinic/.gemini/antigravity/brain/df55baba-f9f1-4388-a02a-802b6e3aa036/shots/G111-T111_3440x1440-02-21x9-after-pan-zoom.png)

---

## 5. Rótulos de Toque Observados (Apenas Registro, Sem Alteração)

- Na barra tática inferior: os botões `TARGET`, `MOVE TO`, `STOP`, `FOLLOW`, `PROTECT` e setas `◀`/`▶` não exibem ainda legenda das teclas PC (`,`, `.`, `Space`, `Z`); no PC CONTROLS as ações da G11.1 ainda não aparecem (previsto para a **G11.4**).
- Nenhuma string de UI foi alterada nesta etapa, conforme escopo.

---

## 6. O que NÃO foi testado e Riscos Restantes

- **Não testado (pendente do usuário no PC):** sensação ergonômica de velocidade do pan/zoom (B10), ritmo de combate com `Space`/`Z`/`,`/`.` (B11), troca rápida manual entre combate do herói e modo tático (B12), além de testes em DPI 125/150/200% e monitor secundário.
- **Risco conhecido (motor nativo, pré-existente):** `Controls::onCommand` em `liborigingame.so` acumula ~124–200 MB de WorkingSet a cada entrada/saída rápida do modo tático (confirmado em `g104c.exe` sem `-DG111`; liberado no encerramento). Em sessões normais (dezenas de minutos com poucas alternâncias), não compromete, mas convém investigar como item separado caso o jogador alterne o modo tático dezenas de vezes na mesma batalha.

---

## 7. Integridade e Hashes

- `kroma-studio`: **28/28 OK** (intocado).
- Arquivos protegidos: **126/128 OK** (únicos 2 divergentes são os já conhecidos dos testes físicos anteriores do usuário: `run/controls.ini` e `run/data/internal/data.fm` — `data.fm` permaneceu intocado em `bd8089bfdb3dce25b353be6a6ab26e3423277c725cad94d2746120b567124c32`).
- Nenhum commit, push ou upload realizado.
