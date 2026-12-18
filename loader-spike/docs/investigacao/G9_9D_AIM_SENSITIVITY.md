# G9.9d — Barra `AIM SENSITIVITY` (Sensibilidade Separada ao Mirar / ADS)

- **Build entregue:** `build/g99d.exe` (`cb533d018b4f75d1ff27c9d71775509853af8f312880fe58c9b7a48c2ccc3672`, `-DG99D` sobre `-DG99C`).
- **Diff:** `logs/g9/g99d/G9_9D.diff` · **Hashes:** `logs/g9/g99d/G9_9D_HASHES.sha256`.

## 1. O que mudou

- Na aba **`CONTROLS`** (tanto no Hub quanto na pausa da batalha), adicionada a barra nativa **`AIM SENSITIVITY`** logo abaixo de **`SENSITIVITY`** (índice `tab_start + 3`), via `GameOptionsList::addOption(float*)` (`0x10e3ba0`):
  - Faixa: **`0.10` a `1.00`** (`10%` a `100%`, padrão `50%`).
  - Persistência: seção `[controls]` (`aim_sensitivity = 10..100`) do `startup.ini` (sem mexer no `data.fm`).
- No olhar direto com mouse (`src/loader.cpp`, `hook_tps_update`):
  - Lê o estado de mira do herói (`*(int32_t*)(hero + 0x1370)`):
    - Fora da mira (`aiming == 0`): multiplicador `1.00×` (usa só `SENSITIVITY`).
    - Mirando (`aiming != 0`): aplica `g99d_aim_sens()` (`0.10×`..`1.00×`) sobre `SENSITIVITY`, permitindo deixar a mira até **10× mais lenta** que o mínimo nativo.

## 2. Teste (`T99da`, 1280×720)

- **Ambiente:** janela sem foco com aviso prévio, cópia isolada do perfil, `startup.ini` e `controls.ini`, sem rede e sem Google Play (`logs/g9/g99d/run-T99da.log`).
- **Resultados:** `exit 0`, `astc_failures=0`, `shaders failed=0`, `unimplemented imports: (none)`.
  - Hub: `AIM SENSITIVITY` abriu logo abaixo de `SENSITIVITY` em `50%` → clique atualizou ao vivo para `29%` (`0.29×`) → `Esc` salvou `[controls] aim_sensitivity = 29` em `logs/g9/g99d/run-copy-T99da/startup.ini`.
  - Batalha 3D: Opções → `CONTROLS` (via `E`) abriu com `AIM SENSITIVITY` preservada em `29%`, mantendo `RETREAT`, `CONTINUE` e `Q / E: SWITCH TABS`.

## 3. Integridade

- **Protegidos:** `123 / 123 OK` (`logs/g9/g99d/after/PROTECTED_CHECK.txt`).
- **Referência `kroma-studio`:** `28 / 28 OK` (`logs/g9/g99d/after/KROMA_CHECK.txt`).
- Sem commit, push ou upload. Aguarda aceite (e teste físico da mira) pelo usuário.
