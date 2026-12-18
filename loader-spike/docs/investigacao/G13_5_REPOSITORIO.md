# G13.5 — Repositório e documentação (Unlicense + aviso legal)

Data: 2026-12-18. Preparação documental e de `.gitignore` local (sem commit, push, upload, alteração de código do carregador, build ou execução do jogo). Rótulos: **C** confirmado, **I** inferido, **ND** não determinado.
`E:\noble_portable` continua ausente (**C**); `E:\angle_build\angle` e `E:\angle_build\staging` mantidos intactos (**C**).

## 1. Arquivos criados ou alterados (**C**)

| Arquivo | Ação | Finalidade / conteúdo |
|---|---|---|
| [`LICENSE`](../LICENSE) *(novo)* | Criado (`1.212` B, SHA-256 `b5065838…53e6c`) | Texto oficial exato da **Unlicense** obtido de `https://unlicense.org/UNLICENSE`. |
| [`DISCLAIMER.md`](../DISCLAIMER.md) *(novo)* | Criado (`1.098` B) | Aviso legal completo aprovado pelo usuário. |
| [`README.md`](../README.md) *(atualizado)* | Reescrito para público (`4.650` B) | Requisitos (Win 10/11 x64), o que não está incluso, `PUT GAME FILES HERE`, `angle/`, compilação via `build.sh`, estrutura do projeto e seção `## Aviso legal`. |
| [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) | Cabeçalho atualizado (`38.183` B) | Alinhado com `LICENSE` (Unlicense) e `DISCLAIMER.md`, mantendo intactas as seções de terceiros e a Seção 3 do ANGLE da G13.3c. |
| [`.gitignore`](../.gitignore) | Endurecido | Bloqueia arquivos do jogo (`*.apk`, `*.obb`, `*.so`, `*.ktx`, `*.fmb2`), `loader-spike/build/`, `logs/`, `run/`, `profiles/`, `assets/`, `angle/`, `host/tests/`, `inspector/evidence/`, capturas e binários, preservando `!loader-spike/PUT GAME FILES HERE/README.txt`. |

## 2. Separação de autoria (Passo 4)

**(a) Coberto pela Unlicense (código e arte original do projeto, C):**
- `loader-spike/src/*` (incluindo `g94e_icons.h` e `g96d3a_tex.h`, confirmados por cabeçalho como arte nova adaptada por script), `loader-spike/include/noblemen_mod.h`, `loader-spike/res/*`, `loader-spike/build.sh`, `loader-spike/tools/*`, `loader-spike/PUT GAME FILES HERE/README.txt`.
- Raiz e docs próprios: `LICENSE`, `DISCLAIMER.md`, `README.md`, `THIRD_PARTY_NOTICES.md`, `docs/*`, `code/*`, `tests/*`, e `host/src/`, `host/include/`.

**(b) Fora da Unlicense — terceiros ou derivados do jogo (sem cabeçalho Unlicense):**
- `loader-spike/include/miniaudio.h` + `miniaudio.LICENSE.txt` (`Unlicense OR MIT-0`, David Reid; **C**).
- `host/dependencies/astc-encoder-5.4.0/` (`Apache-2.0`, Arm Limited; **C**).
- `ANGLE` (`libEGL.dll`, `libGLESv2.dll` em `E:\angle_build\staging` — `BSD-3-Clause` + 6 dependências `third_party/` em `THIRD_PARTY_NOTICES.md`; **C**).
- **Capturas de tela em `host/tests/` (250 PNGs já rastreados no git legado) e pastas ignoradas** (`original game screenshots/`, `intro/png sequence/`, `remaster/`, `inspector/evidence/`): contêm material visual do jogo original (**I** / **ND** classificação individual).
- **Arquivos do jogo e perfis locais (nunca publicar):** `host/tests/arsenal-2026-10-28/research/liborigingame.so`, `loader-spike/run/data/internal/data.fm`, `profiles/trailer/`, APKs em `E:\Project noble`.

## 3. Verificação do `git ls-files`, links e `.gitignore` (**C**)

- **`git ls-files` atual (legado de outubro, sem novo `git add`):** `3.573` arquivos (`3.567` em `host/`, `4` em `docs/`, `AGENTS.md`, `.gitignore`). **0** arquivos `.so`, `.apk`, `.obb`, `.dll`, `.exe` ou `.fm` rastreados.
  - **Atenção:** os `250` PNGs de `host/tests/` continuam no índice legado de outubro; ao publicar (G13.7), recomenda-se um repositório novo limpo (opção A da G13.1) só com a lista de permissão, ou removê-los do índice.
- **Links internos:** todos os `13` links relativos em `README.md`, `DISCLAIMER.md` e `THIRD_PARTY_NOTICES.md` apontam para arquivos/pastas existentes (`13/13` OK).
- **`git check-ignore`:** `loader-spike/PUT GAME FILES HERE/README.txt` liberado pela exceção `!`; `split_config.x86_64.apk`, `angle/libEGL.dll`, `logs/g13/`, `logs/g18/`, `run/data/internal/data.fm`, `build/g132b.exe` e `host/tests/arsenal-2026-10-28/research/liborigingame.so` todos ignorados.

## 4. Integridade (**C**)

- `238/238` protegidos e `28/28` do `kroma-studio` com SHA-256 idênticos antes e depois; `E:\noble_portable` continua ausente; `E:\angle_build\angle` e `E:\angle_build\staging` intactos; nenhum código do carregador modificado; sem commit, push ou upload.

## 5. Decisões que dependem do usuário

1. Autoriza iniciar a **G13.6** (build de release sem `-DG104D_DEV` / script de build) ou a montagem do pacote (**G13.7**)?
2. Confirma que na publicação futura será usada a **opção A** da G13.1 (repositório novo limpo sem os 250 PNGs antigos de `host/tests/` e sem `AGENTS.md` interno)?
