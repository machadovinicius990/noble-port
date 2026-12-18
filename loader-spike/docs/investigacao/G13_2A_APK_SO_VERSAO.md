# G13.2a — Leitura do `liborigingame.so` direto do APK e verificação da versão 1.04.10

Data: 2026-12-17. Rótulos: **C** confirmado, **I** inferido, **ND** não determinado.
Sem extração do `.so` para disco, sem trechos do jogo copiados, sem commit, push ou upload. `E:\noble_portable` continua ausente (**C**).

## 1. Build entregue

- **Arquivo:** `loader-spike/build/g132a.exe` (**C**, alvo `OUT=g132a` sobre `g161b` com `-DG132A`, mantendo `-DG104D_DEV` para `--monitor`).
- **SHA-256:** `0d374155ae4aed104a610a9f9255c8bb80116a96e5f1504a65ec0de8b39d27a8` (**C**).
- **Hashes do entregável:** `loader-spike/G13_2A_HASHES.sha256`.

## 2. O que mudou (arquivos e funções)

| Arquivo | Alteração (**C**) |
|---|---|
| `src/g132a_apk_so.hpp` *(novo)* | Estruturas `G132aInput`, `G132aResolved` e assinatura `g132a_load_and_verify`. |
| `src/g132a_apk_so.cpp` *(novo)* | `zip_locate_stored` (leitor enxuto de EOCD + Diretório Central ZIP, sem extrair para disco, com validação de método `0` e `calc_crc32`), `sha256_chunks_hex` / `sha256_buf_hex` (BCrypt SHA-256 em memória), `report_startup_error` (log + `stderr`; modal só quando aberto sem console pai e fora de roteiro), `g132a_load_and_verify` (seleção `.so` solto vs `split_config.x86_64.apk` + verificação 1.04.10 do `.so`, `patch.obb` e `main.obb`). |
| `src/loader.cpp` (`#ifdef G132A`) | Opções `--config-apk`, `--main-apk`, `--patch-apk`, `--skip-version-check` e `--no-msgbox`; chamada de `g132a_load_and_verify` preenchendo `g_file` em memória e registrando `vobb_register` / `g141_build` com os deslocamentos reais lidos do diretório ZIP dos APKs; chamada de `g111d_apply_groundprops_patch_mem`. Sem `-DG132A`, o código pré-processado não muda. |
| `src/g111_tactical.cpp` (`#ifdef G132A`) | `sha256_mem_hex` e `g111d_apply_groundprops_patch_mem(base, so_data, so_len)` para validar o SHA-256 do `.so` já carregado em `g_file` (sem reabrir caminho em disco, o que falharia quando o `.so` vem do APK). |
| `build.sh` | Bloco `OUT=g132a` (`g161b` + `-DG132A` + `src/g132a_apk_so.cpp`). Nenhum alvo anterior alterado. |

## 3. Tamanhos e hashes verificados na partida (v1.04.10)

| Componente | Entrada / origem | Tamanho esperado (**C**) | Hash esperado (**C**) | Custo medido (**C**) |
|---|---|---|---|---|
| Código nativo | `split_config.x86_64.apk!lib/x86_64/liborigingame.so` (ou `liborigingame.so` solto) | `24.100.568` B (`CRC-32 0x84c37c0a` no APK) | SHA-256 completo: `51ab41be2d13d4381cc3684c755147c31165f8e998400b300dfea8e04c1bd43b` | Já em `g_file` (~13–21 ms de hash em RAM) |
| Patch de dados | `split_assets_patch.config.astc.apk!assets/pack/patch.obb` (`@444`) | `35.378` B | SHA-256 completo: `65450cff2e7157e2c278ad5fadbd05bf86c64d3654ea05f0bd5c5b612e18d5e8` | < 1 ms |
| Dados principais | `split_assets_main.config.astc.apk!assets/pack/main.obb` (`@444`) | `567.171.878` B | SHA-256 da amostra rápida (`64 KB` iniciais + `256 KB` finais contendo EOCD e Diretório Central do `main.obb`): `889fb93663f1192dedb8baf6493b44e7c12c089be603077bdd7edc54b9a3ff33` | ~1 ms (lê 320 KB em vez de 541 MB) |

- Tempo total de carregamento + verificação na partida: **39,6 ms** com cache aquecido e **222–230 ms** lendo o `.so` direto do APK (**C**).
- Códigos de saída: `2` para arquivo/APK obrigatório ausente ou ZIP corrompido; `7` para versão/tamanho/hash incompatível (quando `--skip-version-check` não foi passado) (**C**).

## 4. Resultados dos testes (cópia isolada, offline, `--monitor 2`, `--audio-null`)

Evidências em `loader-spike/logs/g13/g13_2a/` (cópias temporárias de `.so` e `data.fm` removidas logo após cada execução; restaram apenas logs e 6 capturas PNG).

| Teste | Cenário | Resultado (**C**) |
|---|---|---|
| **T1** | `split_config.x86_64.apk` ausente em `assets/` (e sem `.so` solto) | **PASS:** saída imediata (`exit=2`, < 10 ms, sem travar), mensagem clara informando ausência do APK e do `.so` solto. |
| **T2a / T2b** | `split_assets_patch.config.astc.apk` ausente / `split_assets_main.config.astc.apk` ausente | **PASS:** saída imediata (`exit=2`, ~225 ms, sem travar), mensagem clara indicando qual APK obrigatório falta. |
| **T3a / T3b** | Cópia temporária de `.so` com 1 byte alterado (`24.100.568` B, hash `6650b62d…`) e com +4 B (`24.100.572` B, hash `3218404e…`) | **PASS:** saída imediata (`exit=7`, ~22 ms, sem travar), mensagem `VERSÃO NÃO SUPORTADA` exibindo tamanho e SHA-256 esperados vs encontrados. |
| **T3c** | Mesma cópia alterada (`+4` B) com `--skip-version-check` | **PASS:** registra `WARNING (--skip-version-check)` + `BYPASSED`, abre no monitor 2 (`(2072,50)`), `G11.1d` recusa o hook com segurança pelo hash divergente, encerra limpo (`exit=0`). |
| **T4** | Caso normal: `.so` lido direto de `split_config.x86_64.apk` (`@4096 +24100568 B`, em memória, sem extrair para disco) | **PASS:** `v1.04.10 check OK`, janela no monitor 2 (`SGT2400`, `(2072,50)`), áudio `NULL`, `12618` canários, `G11.1d` aplicado (`4/4` slots), menu principal renderizado (`frame600`), saída limpa (`exit=0`, 0 imports faltantes chamados). |
| **T5** | `.so` solto presente em `assets/liborigingame.so` ao lado de `assets/split_config.x86_64.apk` | **PASS:** prioriza o `.so` solto (`loose assets/liborigingame.so found; using it instead of assets/split_config.x86_64.apk`), `v1.04.10 check OK in 39.64 ms`, mesmo menu renderizado no monitor 2 (`frame613`, `52.714.914` B lidos do OBB nos dois casos), `exit=0`. |
| **T6 (A/B)** | Batalha curta na mesma missão de campanha (`1280x720`, monitor 2, `--audio-null`): `g161b.exe` vs `g132a.exe` (lendo `.so` do APK) | **PASS:** ambos entram em batalha em `t=46,3 s` (`direct look: battle context ON`), andam e disparam (`50/50 → 26/50`), `12618` canários, `420` imports resolvidos, `G11.1d 4/4`, 0 imports não implementados chamados, taxa de quadros desenhados idêntica (**58,0 q/s** na `g161b` vs **58,3 q/s** na `g132a`), `exit=0`. |

## 5. Integridade

- **Protegidos:** `236/236` hashes SHA-256 idênticos antes e depois (todos os `build/*.exe` anteriores, `run/*` incluindo `data.fm`, `profiles/trailer/*`, APKs e `.so` em `E:\Project noble`) (**C**).
- **`kroma-studio`:** `28/28` hashes SHA-256 idênticos antes e depois (**C**).
- **`E:\noble_portable`:** continua ausente (**C**).
- Nenhum processo do jogo aberto ao final; sem commit, push ou upload (**C**).

## 6. Pendente / O que ficou para a G13.2b

- **Ficou para a G13.2b (fora do escopo desta etapa):**
  - Remoção dos caminhos de recuo de desenvolvimento (`E:/Project noble` e pasta do Steam).
  - Pasta dedicada visível ao usuário (`PUT GAME FILES HERE` ou equivalente) e opção `--game-dir`.
  - Janela única consolidada de `"faltam arquivos"` listando todos os itens ausentes de uma vez (hoje `g132a` para no primeiro item ausente/inválido; **C**).
- **Limitações conhecidas / ND:**
  - Outras variantes de empacotamento da v1.04.10 (caso alguma loja recomprima `.so` ou `.obb` com `DEFLATE` método `8` em vez de `STORED` método `0`): **ND** (o leitor recusa método `!= 0` com mensagem explícita; **C**).
  - Teste físico com áudio real e no monitor 1 pelo usuário: pendente.
