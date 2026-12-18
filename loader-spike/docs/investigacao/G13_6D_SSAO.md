# G13.6d — Experimento SSAO (Off vs On)

Data: 2026-12-18  
Executável de teste isolado (fora do repositório e do ZIP): `E:\angle_build\ssao_test\ssao_test.exe` (`13.496.320` bytes, compilado com `-DG136D_SSAO_TEST`).  
Legenda: **C** = confirmado; **I** = inferido; **ND** = não determinado.

## 1. Por que o `ssao` está travado em `0` no release (`C`)
- Em `loader.cpp` (`g77_apply_options`), `g_opt_disable(ssao, 1)` desativa a escolha `On` e força `g_opt_set(ssao, 0)`.
- Conforme já documentado em `G7_10_GHIDRA_READING.md` (`L12, L22–L25`), o passe de SSAO (assim como bloom/DoF da deferred) **só** é executado quando `_supportsFrameBufferFetch` (`GL_EXT_shader_framebuffer_fetch`) está disponível.
- **Prova em tempo de execução no ANGLE/D3D11 (`C`):** tanto em `run-off-1.log` quanto em `run-on-1.log`:
  `ANGLE has GL_EXT_shader_framebuffer_fetch: no`

## 2. Prova de que `ssao=1` chegou ao jogo e é inerte (`C`)
- `run-off-1.log`: `G13.6d SSAO TEST: ssao set to 0`
- `run-on-1.log`: `G13.6d SSAO TEST: ssao set to 1`
- Ocorrências de `ssao` (fora da linha `G13.6d SSAO TEST`) nos logs: **Off = `46`**, **On = `46`** (idêntico).

| Métrica | SSAO Off (`#1`) | SSAO On (`#1`) |
|---|---|---|
| `ANGLE has GL_EXT_shader_framebuffer_fetch` | `no` | `no` |
| `frames` / tempo total | `2527` / `58,565 s` | `2584` / `58,854 s` |
| FPS médio | `43,15` | `43,91` |
| Tempo médio por frame | `23,18 ms` | `22,78 ms` |
| `shaders ok / failed` | `218 / 0` | `232 / 0` |
| `programs ok / failed` | `109 / 0` | `116 / 0` |
| `unimplemented imports actually called` | `(none)` | `(none)` |

## 3. Comparação visual (`C`)
- Menu (`ssao_off_1_1.png` vs `ssao_on_1_1.png`): `MAE = 0,834 / 255`, `changed(>2) = 6,32%` (58.277 / 921.600 px — variação compatível com fumaça/bandeira animadas).
- Batalha (`ssao_off_1_2.png` vs `ssao_on_1_2.png`): `MAE = 60,446 / 255`, `changed(>2) = 97,15%` — **não** causado por SSAO: o jogo sorteou clima/horário diferente entre as duas rodadas (nublado úmido vs céu azul claro).
- Prints salvos em `loader-spike/logs/g13/g13_6d_final/ssao/`.

## 4. Conclusão e recomendação (`C`)
- Sem `GL_EXT_shader_framebuffer_fetch` no ANGLE/D3D11, o SSAO nativo **não executa (é inerte)** mesmo com `ssao=1`. Conforme o critério do Passo 8(b), o experimento foi encerrado com essa prova.
- **Recomendação:** **manter `ssao` (SOFT SHADOWS) travado em `0` (Off) no release** (decisão final do usuário).
