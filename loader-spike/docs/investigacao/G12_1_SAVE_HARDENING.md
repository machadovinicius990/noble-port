# G12.1 — Blindagem de Saves (`data.fm`)

**Data:** 2026-12-13  
**Base:** `build/g111d.exe` (`2a4ec9c71a09cbb4f0ae027cae701da417191186da1369df9e3550d2742b2b2f`).  
**Build nova (`-DG121` sobre `-DG111D`, sem sobrescrever nenhuma build existente):**
- **`build/g121.exe`** — SHA-256: **`ab82acfb8c6c318e7575c3895de9647816c2734ec31f6c5ac07acd139659968f`**
- **Builds anteriores intocadas:** `build/g111d.exe` (`2a4ec9c7…`), `build/g111.exe` (`8aedec81…`), `E:\noble_portable\Noblemen1896.exe` (`8aedec81…`).

**Legenda:** `C` = confirmado em disassembly/código/teste controlado; `I` = inferência; `ND` = não determinado.

---

## 1. Formato Real de `data.fm` e Arquitetura da Blindagem (`C`)

- **Descoberta do formato (`DataManager::initWithData` `0xb67090`):** `data.fm` é **Base64 estrito de um stream zlib (`0x78 0x9C...` → `"eJz..."`)** contendo pares `key\0value\0` terminados em NUL (`336` pares / `25.801` bytes descomprimidos no perfil atual de `13.196` bytes).
- **Validação estrita (`src/g121_saves.cpp`, `g121_validate_file`):**
  1. Tamanho entre `64 B` e `16 MiB`, múltiplo de 4, decodificação Base64 estrita (rejeita qualquer byte fora do alfabeto ou padding inválido).
  2. Cabeçalho zlib válido (`CM=8`, `(CMF*256+FLG) % 31 == 0`).
  3. Descompressão completa via **`uncompress()` (`0xb915c0`) exportado pelo próprio `liborigingame.so`** (zero dependências externas), que valida o stream deflate **e o checksum Adler-32 de 32 bits** ao final — detectando qualquer truncamento ou flip de 1 bit no início, meio ou fim.
  4. Estrutura descomprimida terminando em `\0` com quantidade par e `>= 8` strings NUL-terminadas (`>= 4` pares `key\0val\0`).
- **Mecanismo `~data.fm` do motor preservado + 3 camadas por cima (`#ifdef G121`):**
  1. **Preflight antes do carregamento (`g121_preflight_recover` em `loader.cpp`, antes de `JNI_OnLoad`/`DataManager::init`):**
     - Se `data.fm` validar → segue normal.
     - Se `data.fm` estiver ausente, vazio ou corrompido: checa `~data.fm` (preservando a recuperação nativa; se `data.fm` tinha bytes corrompidos e `~data.fm` é válido, salva `data.fm.corrupt` e restaura `~data.fm` → `data.fm` atomicamente).
     - Se `~data.fm` também não validar: busca o backup válido mais recente em `data.fm.bak1..bak5`, salva `data.fm.corrupt` (se havia bytes) e restaura atomicamente (`CreateFile` + `FlushFileBuffers` + `MoveFileExA(REPLACE_EXISTING | WRITE_THROUGH)`).
     - Se **nenhum** backup válido existir e `data.fm` tinha bytes corrompidos: preserva em `data.fm.corrupt` e registra `WARNING` no log (nunca apaga silenciosamente dados existentes).
  2. **Rotação de 5 backups antes de cada gravação (`g121_on_fopen_write` em `src/shims.cpp`, acionado ao abrir `internal/~data.fm` em modo `"wb"`):**
     - Só rotaciona se o `data.fm` atual **validar**; se inválido/ausente, pula a rotação (`rotation SKIPPED`).
     - Faz staging atômico em `data.fm.bak1.stage` antes de rotacionar `bak4→bak5`, `bak3→bak4`, `bak2→bak3`, `bak1→bak2`, `stage→bak1`, garantindo que disco cheio ou pasta somente leitura **jamais** apague backups existentes.
  3. **Guarda pré-sobrescrita (`g121_on_fopen_write` ao abrir `internal/data.fm` em modo `"wb"`):**
     - Valida `~data.fm` antes de permitir truncar `data.fm`. Se `~data.fm` estiver ausente ou inválido (disco cheio, erro de I/O ou remoção durante a gravação), **recusa a abertura (`REFUSED by G12.1 guard`)**, preservando o `data.fm` anterior 100% intacto.

### Arquivos tocados (`#ifdef G121`)
- Novo: `src/g121_saves.cpp`
- Ganchos mínimos sob `#ifdef G121`: `src/shims.cpp` (`sh_fopen`), `src/loader.cpp` (`g121_install` + `g121_preflight_recover` + flags de teste), `src/g96d.cpp` (disparo de `--g121-stress-saves` no Hub), `build.sh` (alvo `OUT=g121`).

---

## 2. Resultados dos Testes em Cópias Isoladas (`1280×720`, `--audio-null`, sem rede, sem Google Play) (`C`)

| Teste | Cenário | Resultado (`C`) | Status |
|---|---|---|---|
| **`T1_kill` (`C2b`)** | Fechamento forçado (`Stop-Process -Force`) + reabertura | `reopen_exit=0`, `data.fm = 13.196 B`, `bak1..bak2` criados | **PASS** |
| **`T2_C3a`** | `data.fm` apagado, apenas `~data.fm` válido | Recuperação nativa preservada; `exit=0`, `data.fm = 13.196 B`, `~data.fm` limpo | **PASS** |
| **`T3_C3b`** | `data.fm` truncado (0 bytes) + `~data.fm` válido | Recuperação preservada; `exit=0`, `data.fm = 13.196 B`, `~data.fm` limpo | **PASS** |
| **`T4_C5_bak`** | `data.fm` truncado pela metade (`6.599 B`), sem `~data.fm`, com `bak1` válido | `preflight RECOVERY` (`bad_base64`) restaurou `data.fm = 13.196 B` (`336 pairs`) de `bak1` + preservou `data.fm.corrupt` | **PASS** |
| **`T5_hdr`** | 16 bytes corrompidos no início/header de `data.fm` + `bak1` válido | Detectou `bad_zlib_hdr`, restaurou `13.196 B` de `bak1` | **PASS** |
| **`T6_mid`** | 4 bytes flipados no meio do payload (Base64 válido) + `bak1` válido | Detectou `zlib_adler32_fail`, restaurou `13.196 B` de `bak1` | **PASS** |
| **`T7_tail`** | 2 bytes flipados no Adler-32 final (Base64 válido) + `bak1` válido | Detectou `zlib_adler32_fail`, restaurou `13.196 B` de `bak1` | **PASS** |
| **`T8_nobak`** | `data.fm` truncado pela metade SEM `~data.fm` nem `bak1..bak5` | `preflight WARNING`, preservou `data.fm.corrupt` (`6.599 B`), **`rotation SKIPPED` (`baks=0`)** | **PASS** |
| **`T9_ro`** | Pasta `internal/` somente leitura (ACL `Deny Write`) com `data.fm` + `bak1` | `exit=0` (sem travar), `staging bak1 FAILED (err=5)`, `GUARD: REFUSED`, `data.fm` e `bak1` 100% intactos por SHA-256 | **PASS** |
| **`T10_remtmp`** | Remoção simulada de `~data.fm` durante a gravação (`--g121-sim-remove-tmp`) | `GUARD: REFUSED overwrite of data.fm (~data.fm invalid/missing: missing)`, `data.fm` 100% intacto por SHA-256 | **PASS** |
| **`T11_stress50`** | **50 gravações seguidas** (`--g121-stress-saves 50` + 1 de boot = 51 rotações) | `exit=0`, **exatamente 5 backups (`bak1..bak5`)**, zero arquivos extras/temporários, `astc_failures=0`, `shaders failed=0`, `unimplemented: (none)` | **PASS** |

---

## 3. Medição de Custo de Tempo e de Disco por Gravação (`C` — `T11_stress50`)

- **Custo de tempo (com `FlushFileBuffers` + `MOVEFILE_WRITE_THROUGH`):**
  - 1ª rotação (sem `bak1..bak5` prévios): **`3,18–4,38 ms`**.
  - Regime permanente com 5 backups cheios (51 rotações): média **`11,37 ms/rotação`**, pico **`14,75 ms`**.
  - Tempo total de cada chamada `Profile::saveProfile()` (serialização + validação + rotação 5 backups + escrita `~data.fm` + validação `~data.fm` + escrita `data.fm` + remoção `~data.fm`): **`27,30 ms/save`** (`1.364,92 ms` para 50 gravações).
- **Custo de disco:**
  - Máximo estrito de **5 arquivos** (`data.fm.bak1`..`data.fm.bak5`), sem crescimento indefinido.
  - No perfil atual (`13.140 B`): **`65.700 B` (~64,2 KiB)** totais em backups.
  - Em perfil avançado (~27,5 KB): ~**137,5 KiB** totais em backups.

---

## 4. Integridade e Pendências

- **Hashes antes/depois (`logs/g12/g12_1/`):** protegidos **0 diferenças** (`build/g111d.exe`, `build/g111.exe`, `E:\noble_portable\Noblemen1896.exe`, `run/data/internal/data.fm`, `run/controls.ini`, `run/startup.ini` intocados); `kroma-studio` **28/28 (0 diferenças)**.
- **Sem commit, push ou upload.** Aguardando teste físico do usuário em `build/g121.exe`.
