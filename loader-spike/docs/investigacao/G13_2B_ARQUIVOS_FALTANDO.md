# G13.2b — Janela de "faltam arquivos", pasta `PUT GAME FILES HERE`, `--game-dir` e remoção dos caminhos fixos

Data: 2026-12-17. Base: `g132a` (aceita pelo usuário sem teste físico). Rótulos: **C** confirmado, **I** inferido, **ND** não determinado.
Sem extração de arquivos do jogo para disco, sem trechos do jogo copiados, sem commit, push ou upload. `E:\noble_portable` continua ausente (**C**).

## 1. Build entregue

- **Arquivo:** `loader-spike/build/g132b.exe` (**C**, alvo `OUT=g132b` sobre `g132a` com `-DG132B`, mantendo `-DG104D_DEV` para `--monitor`).
- **SHA-256:** `154b58e7b253933f097ff9f7083b96b6e3de543e5f9a13c67b1a2328dd21aeb2` (**C**).
- **Hashes do entregável:** `loader-spike/G13_2B_HASHES.sha256`.

## 2. O que mudou (arquivos e funções)

| Arquivo | Alteração (**C**) |
|---|---|
| `src/g132a_apk_so.hpp/.cpp` (`#ifdef G132B`) | `g132b_exe_dir`, `g132b_ensure_dir_tree`, `g132b_ensure_parent_dirs`; resolução da pasta do jogo (`PUT GAME FILES HERE` ao lado do `.exe`, ou raiz `--game-dir <pasta>`, com aceitação da pasta legada `assets/` registrada no log) e de `angle/` sem nenhum recuo fixo; checagem pré-janela reunindo tudo que falta (`split_config.x86_64.apk`/`.so`, `split_assets_main.config.astc.apk`, `split_assets_patch.config.astc.apk`, `libEGL.dll`, `libGLESv2.dll`) e todas as divergências de tamanho/hash da v1.04.10; `show_unified_startup_error` (única `MessageBoxW` em português, centralizada no `--monitor N` via hook local `WH_CBT` `cbt_center_msgbox`; aberta por padrão para o usuário comum e suprimida com `--audio-null`/`--no-dialog`, exceto quando `--show-dialog` é passado). |
| `src/loader.cpp` (`#ifdef G132B`) | Removidos os padrões fixos de `lib` e `angle_dir`; opções `--game-dir`, `--no-dialog` e `--show-dialog`; `--audio-null` suprime diálogo modal; ancoragem de `run/` e `logs/` na pasta do `.exe` quando executado de outro diretório sem flags explícitas; criação automática das pastas `logs/` e `run/data/{internal,external,obb}` em instalação limpa. |
| `src/platform.cpp` (`#if defined(G104D_DEV) && defined(G132B)`) | `platform_get_dev_monitor_work(RECT*)` expondo a área útil do monitor escolhido por `--monitor N` para centralizar a `MessageBoxW` antes da janela do jogo existir. |
| `tools/nm_shader_patch.py` | Removido o recuo fixo `E:/Project noble`; ordem padrão passa a ser `PUT GAME FILES HERE`, depois `assets`. |
| `PUT GAME FILES HERE/README.txt` *(novo)* | Instruções em 2 passos para descompactar o pacote v1.04.10 (`versionCode 104100`) e copiar os 3 APKs para a pasta. |
| `build.sh` | Bloco `OUT=g132b` (`g132a` + `-DG132B`). Alvos anteriores intocados. |

## 3. Recuos fixos removidos

| Arquivo e linha (antes → com `-DG132B`) | Recuo fixo removido (**C**) |
|---|---|
| `src/loader.cpp:1426` (agora sob `#ifndef G132B`) | `"E:/Project noble/analysys/x86_64/liborigingame.so"` |
| `src/loader.cpp:1433` (agora sob `#ifndef G132B`) | `"C:/Program Files (x86)/Steam/bin/cef/cef.win64"` |
| `src/loader.cpp:1673-1674` (ramo legado pré-`G132A`) | `"E:/Project noble/split_assets_main.config.astc.apk"` e `"E:/Project noble/split_assets_patch.config.astc.apk"` |
| `src/g132a_apk_so.cpp` (ramo G13.2a em `:535`, `:560-562`; ausente no ramo `#ifdef G132B`) | `"E:/Project noble"` e `"E:/Project noble/analysys/x86_64/liborigingame.so"` |
| `tools/nm_shader_patch.py:8, 27` | `'E:/Project noble'` |

*Nota:* `build.sh` ainda aponta o compilador para `/e/downloads/llvm-mingw-20250613-ucrt-x86_64` (escopo de script de build da G13.4, fora da G13.2b; **C**).

## 4. Códigos de saída documentados

| Código | Significado (**C**) |
|---|---|
| `0` | Encerramento normal |
| `2` | Arquivo/APK corrompido, erro de leitura, ZIP sem entrada esperada ou ELF inválido |
| `3` | Falha de alocação/mapeamento (`VirtualAlloc`, `PT_TLS`) ou hash BCrypt |
| `4` | Tipo de relocação ELF não suportado |
| `5` | Contagem de canários diferente do esperado |
| `6` | Falha ao iniciar janela ou contexto EGL (`platform_init`) |
| `7` | **Versão não suportada** (tamanho ou SHA-256 diferente da v1.04.10, sem `--skip-version-check`) |
| `8` | **Pasta do jogo ausente** (`PUT GAME FILES HERE` / `--game-dir` inexistente) |
| `9` | **Arquivos obrigatórios faltando** (um ou mais APKs, `.so` ou DLLs do ANGLE ausentes) |
| `15` | Recusa de segurança da build de trailer (`G15_TRAILER`) |

## 5. Resultados dos testes (cópia isolada, offline, `--monitor 2`, `--audio-null`)

Evidências em `loader-spike/logs/g13/g13_2b/` (cópias temporárias de `.exe`, APKs, DLLs, `.so` e `data.fm` removidas após cada teste; restam só logs e capturas PNG).

| Teste | Cenário | Resultado (**C**) |
|---|---|---|
| **T1a / T1b** | Pasta do jogo ausente (executável isolado sem `PUT GAME FILES HERE` nem `angle/`, lançado de outro CWD; e `--game-dir` inexistente com `--no-dialog`) | **PASS:** zero recuo para `E:/Project noble` ou Steam; lista pasta e todos os arquivos faltantes numa única mensagem; `exit=8`. |
| **T2a / T2b / T2c / T2d** | APK principal ausente (`T2a`, pego antes da janela em vez de `shims.cpp:583`), `.so` ausente (`T2b`), DLLs do ANGLE ausentes (`T2c`) e múltiplos ausentes juntos (`T2d`: `split_config`, `split_assets_main` e `libGLESv2.dll`) | **PASS:** mensagem consolidada única listando todos os itens faltantes de uma vez; `exit=9`. |
| **T3a / T3b / T3c** | `MessageBoxW` real no monitor 2 para múltiplos arquivos faltantes (`T3a`, `shots/T3a-msgbox-missing-mon2.png`) e para hash/tamanho errado (`T3b`, `shots/T3b-msgbox-version-mon2.png`, `Left=2667 Top=313`, centralizada no monitor 2 `SGT2400`); modo sem janela + `--skip-version-check` (`T3c`) | **PASS:** diálogos reais abertos e capturados somente no monitor 2, fechados limpos; sem `--skip-version-check` retorna `exit=7`, e com `--skip-version-check` prossegue e retorna `exit=0`. |
| **T4a** | Cópia portátil em outra pasta (`PUT GAME FILES HERE/` + `angle/` ao lado do `.exe`), lançada de um CWD vazio diferente, sem `--game-dir`/`--angle-dir`/`--run-dir`/`--log` | **PASS:** resolve pastas ao lado do `.exe`, verifica v1.04.10, abre no monitor 2 (`(2072,50)`), chega ao menu principal (`frame560`, `52.714.914` B de OBB), `exit=0`. |
| **T4b** | `--game-dir` apontando para outra pasta usando o nome legado `assets/` + `angle/` | **PASS:** registra aceitação do nome legado `assets`, abre no monitor 2, chega ao mesmo menu (`frame599`, `52.714.914` B de OBB), `exit=0`. |
| **T5 (A/B)** | Batalha curta na mesma missão de campanha (`1280x720`, monitor 2, `--audio-null`): `g132a.exe` vs `g132b.exe` | **PASS:** ambos entram em batalha em `t=46,3 s` (`frame2455` em `52,35 s`), movimentam e disparam, `12618` canários, `G11.1d 4/4`, 0 imports faltantes chamados, taxa de quadros desenhados idêntica (**59,5 q/s** na `g132a` vs **59,9 q/s** na `g132b`), `exit=0`. |

## 6. Integridade e pendências

- **Protegidos antes e depois:** `237/237` SHA-256 idênticos (incluindo `build/g132a.exe`, todos os 167 builds anteriores, perfil real `run/*`, `profiles/trailer/*`, APKs e `.so` em `E:\Project noble`) (**C**).
- **`kroma-studio` antes e depois:** `28/28` SHA-256 idênticos (**C**).
- **`E:\noble_portable`:** continua ausente (**C**). Nenhum processo do jogo aberto ao final; sem commit, push ou upload (**C**).
- **Pendente para etapas seguintes (fora do escopo da G13.2b):**
  - **G13.3:** origem, licença e empacotamento/obtenção do ANGLE (`libEGL.dll` / `libGLESv2.dll`) e verificação sem `d3dcompiler_47.dll` local (**ND** se o Windows limpo sem `d3dcompiler_47.dll` na pasta `angle/` basta em todas as GPUs).
  - **G13.4–G13.5:** alvo único de distribuição (sem `-DG104D_DEV`), `build.ps1`/toolchain desacoplado de `/e/downloads`, licenças e documentação pública.
