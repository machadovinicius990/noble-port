# G10.4a — Escala Uniforme das Janelas Opções e PC CONTROLS (`-DG104A`)

**Data:** 2026-12-12  
**Base:** `build/g103b.exe` (`592c2a81…c481`)  
**Build entregue:** **`build/g104a.exe`** (`ca1f506316b5a6b697d36da5937fce8662219c6a55815e9107c74db926e8934a`)  
**Referência:** `G10_4_NATIVE_RESOLUTION_STUDY.md`.  
**G9.9d, G9.9j, G9.9k, G10.3a e G10.3b:** intactas (teste físico de áudio segue pendente por acesso remoto); todas as alterações desta etapa estão isoladas sob **`-DG104A`**.

---

## 1. O Que Mudou (`-DG104A`)

- **Arquivos tocados:** `loader-spike/src/g99.cpp` (`OptionsWindow::initAssets`, `h_opt_init`), `loader-spike/src/g96d.cpp` (`open_panel_3a`, `PC CONTROLS`) e `loader-spike/build.sh` (`OUT=g104a`). Nenhuma outra sub-janela usa `kx`/`ky` separados (`g98.cpp` e `g99f_director.cpp` já usam unidades lógicas fixas).
- **Transformação única (desenho + hit-test):**
  - Em 16:9 (`|SW/SH - 569/320| < 0,01`), mantém exatamente `kx = SW/569`, `ky = SH/320`, `FX = 0`, `FY = 0` → **identidade bit-a-bit com a `g103b.exe`**.
  - Fora de 16:9 (`16:10`, `21:9`, `4:3`, `32:9`), usa escala uniforme **`uk = min(SW/569, SH/320)`**:
    - **Fundo de couro (`skin 1000`) e 4 cantoneiras quadradas (`40×40`)**: cobrem a tela inteira (`SW × SH`) sem faixas pretas inadequadas e sem deformação.
    - **Opções (`g99.cpp`):** pergaminho + `OptionsList` centrados em `PW = 521·uk`, `PH = 240·uk`, `PX = (SW - PW)/2`, `PY = 38·ky + ((SH - 80·ky) - PH)/2`.
    - **`PC CONTROLS` (`g96d.cpp`):** quadro lógico `FW = 569·uk`, `FH = 320·uk` centrado em `(FX, FY)`, com `ls = uk` na `GameOptionsList` e escalas uniformes nos títulos, dicas e botões `DEFAULT ALL` / `CANCEL` / `APPLY`.
  - **Par desenho / hit-test:** todos os botões, toggles, sliders e linhas são filhos nativos da árvore `DisplayObject` (`Window` / `OptionsList` / `GameOptionsList`), posicionados e dimensionados pela **mesma** transformação `(PX, PY, PW, PH, LX, LY, LW, LH, ls)`; o clique direito em `PC CONTROLS` (`g96d3b_right_click`) consulta `Sprite::hitTest` diretamente nesses mesmos objetos.

---

## 2. Tabela de Aceite e Medições (Cópias Isoladas, `--audio-null`, Sem Rede/Google Play)

### 2.1 Identidade 16:9 (`g103b.exe` vs `g104a.exe` — comparação SHA-256 dos BMPs)

| Resolução 16:9 | Tela | SHA-256 `g103b` | SHA-256 `g104a` | Resultado |
|---|---|---|---|---|
| `1280×720` | Opções (`GAME`) | `3C2AE7FF3A6C` | `3C2AE7FF3A6C` | **IDÊNTICA (0 pixels diferentes)** |
| `1280×720` | `PC CONTROLS` | `7845DB5D0E80` | `7845DB5D0E80` | **IDÊNTICA (0 pixels diferentes)** |
| `1920×1080` | Opções (`GAME`) | `C67E525894B1` | `C67E525894B1` | **IDÊNTICA (0 pixels diferentes)** |
| `1920×1080` | `PC CONTROLS` | `13CF46B1BC2D` | `13CF46B1BC2D` | **IDÊNTICA (0 pixels diferentes)** |
| `3840×2160` | Opções (`GAME`) | `4781F95CF2D0` | `4781F95CF2D0` | **IDÊNTICA (0 pixels diferentes)** |
| `3840×2160` | `PC CONTROLS` | `5E034BE48065` | `5E034BE48065` | **IDÊNTICA (0 pixels diferentes)** |

### 2.2 Proporção do Pergaminho Antes (`g103b`) vs. Depois (`g104a`) — Tolerância < 1%

| Resolução | Proporção | Opções pergaminho (`g103b` → `g104a`) | Razão `PW/PH` (`g104a` vs 16:9 `2,1708`) | `PC CONTROLS` pergaminho (`g103b` → `g104a`) | Razão `PW/PH` (`g104a` vs 16:9 `1,9868`) |
|---|---|---|---|---|---|
| `1280×800` | 16:10 | `469×240` (`-10,0%`) → **`469×216`** | **`2,1713` (`+0,02%`)** | `408×228` (`-9,9%`) → **`408×205`** | **`1,9902` (`+0,17%`)** |
| `1920×1200` | 16:10 | `469×240` (`-10,0%`) → **`469×216`** | **`2,1713` (`+0,02%`)** | `408×228` (`-9,9%`) → **`408×205`** | **`1,9902` (`+0,17%`)** |
| `2560×1080` | 21:9 | `695×240` (`+33,4%`) → **`521×240`** | **`2,1708` (`0,00%`)** | `604×228` (`+33,3%`) → **`453×228`** | **`1,9868` (`0,00%`)** |
| `3440×1440` | 21:9 | `700×240` (`+34,4%`) → **`521×240`** | **`2,1708` (`0,00%`)** | `609×228` (`+34,4%`) → **`453×228`** | **`1,9868` (`0,00%`)** |

- As 4 cantoneiras (`40×40` em unidades lógicas) mantêm razão **`1,000`** em todas as resoluções.
- *Observação visual em 21:9 (`G104a-after-3440x1440-opt-game.png`):* o conteúdo interno nativo da `OptionsList` (rótulos + controles) fica levemente deslocado à direita dentro do pergaminho centrado (pelo recuo interno fixo da lista nativa do motor), permanecendo 100% dentro do pergaminho, legível e clicável.

### 2.3 Cliques, Slider, Rolagem, Redimensionamento ao Vivo e Desempenho

- **Critério 1 (integridade de execução):** `exit 0`, `astc_failures = 0`, `shaders failed = 0`, `unimplemented imports: (none)` em todas as 10 execuções.
- **Critério 4 (cliques, slider e rolagem):**
  - Em `1280×800` e `1920×1200`, clique direto no slider `MUSIC VOLUME` registrou `G9.9c audio live update: sound_volume=100% music_volume=12%`; troca de abas (`GAME`/`CONTROLS`/`GRAPHICS`/`OTHER`), clique em `PC CONTROLS | EDIT` e rolagem da lista (`G104a-after-3440x1440-pccontrols-scrolled.png`) funcionaram normalmente.
- **Critério 5 (redimensionamento ao vivo com Opções abertas):** `winsize 1024×640 → 1600×900 → 1280×720` em execução sem deformar nem travar (`exit 0`).
- **Critérios 6 e 7 (batalha + Modo Diretor + tempo de quadro):**
  - `g103b` (`1920×1080`): `FREE 16,46 ms / LOCKED 16,67 ms`
  - **`g104a` (`resize-battle`):** **`FREE 16,42 ms / LOCKED 16,67 ms`** — diferença `-0,04 ms / 0,00 ms` (bem abaixo de `0,5 ms`).

---

## 3. O Que NÃO Foi Testado e Integridade

- **Não testado nesta etapa:** DPI do Windows em `125%`, `150%` e `200%` (ambiente local em 100%); proporções `32:9` e `4:3`; e teste físico do usuário em janela redimensionada / monitor ultrawide ou 16:10 (usuário em acesso remoto).
- **Diff:** `logs/g10/g10_4a/G10_4A.diff` · **Hashes:** `logs/g10/g10_4a/G10_4A_HASHES.sha256` · **Capturas:** `logs/g10/g10_4a/shots/`.
- **Integridade antes/depois:** `kroma-studio` **28/28 OK**; protegidos **126/128 OK** (apenas `run/data/internal/data.fm` e `run/controls.ini` dos testes físicos anteriores). Nenhum dado novo no `data.fm`; nenhum commit, push ou upload.
