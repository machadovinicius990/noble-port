# G13.1 — Auditoria de publicação (somente leitura)

Data: 2026-12-16. Só comandos de leitura (`git ls-files/log/status/grep/check-ignore/rev-list/cat-file`, `Get-ChildItem`). Nada alterado além deste relatório e do registro no `AGENTS.md`. Sem build, jogo, `git add/rm/rebase`, commit, push ou upload. Rótulos: **C** confirmado, **I** inferido, **ND** não determinado.

## Resumo

1. **C** O repositório tem só **6 commits**, sem remoto, e rastreia apenas `host/` (3.567 arquivos, 193 MB), `docs/` (4), `AGENTS.md` e `.gitignore`. **O `loader-spike/` inteiro nunca entrou no git.**
2. **C** O histórico **não contém** arquivos do jogo, ANGLE, ReShade, perfis, `.env` nem tokens. Há **caminhos de usuário** (`C:\Users\vinic`) em 16 arquivos de teste e o **e-mail pessoal nos metadados dos commits**.
3. **C** O risco real está na pasta, não no histórico: **33,7 GB** de arquivos não rastreados e não ignorados (52.175 arquivos), incluindo `liborigingame.so` e capturas do jogo.
4. **I** Publicar um **repositório novo e limpo** é bem mais barato e seguro do que reescrever o histórico.

## 1. O que o git rastreia hoje (C)

| Pasta | Arquivos | MB |
|---|---|---|
| `host/` | 3.567 | 193,3 |
| `AGENTS.md` | 1 (versão do commit; o atual tem alterações) | 0,65 |
| `docs/` | 4 | 0,07 |
| `.gitignore` | 1 | 0 |
| **Total** | **3.573** | **194** |

- Binário rastreado: só **250 PNG (162 MB)**, todos em `host/tests/` (capturas de tela de testes). **I** Muitas mostram arte e HUD do jogo original (material de terceiros), então não são neutras para publicação. **ND** não abri as imagens para classificar.
- **Nenhum** `.exe`, `.dll`, `.so`, `.apk`, `.obb`, `.ktx`, `.fmb2`, ANGLE, ReShade, `data.fm` ou perfil rastreado (C: extensões conferidas na lista e em todo o histórico).
- Maior blob: 1,3 MB.
- `git status`: 68 arquivos rastreados modificados (`host/src`, `host/include`, `host/tests`) e dezenas de milhares não rastreados.
- Base: 167 MiB em 1.512 objetos soltos (sem pack).

## 2. Histórico (C)

Verificação: `git log --all --name-only` (lista única de caminhos), `git rev-list --objects --all` + `git cat-file --batch-check` (blobs por tamanho) e `git grep` nos 6 commits.

- 6 commits (de 2026-10-21 a 2026-10-26, `e8f12a7` a `ae60ad5`), um autor, branch `main`, sem remoto.
- Extensões em todo o histórico: `.txt`, `.png`, `.cpp`, `.ps1`, `.hpp`, `.py`, `.csv`, `.md`, `.diff`, `.json`, `.log` (1), `.gitignore`. **Nenhum** binário de jogo/ANGLE/ReShade/perfil.
- Nenhum blob acima de 1,3 MB.
- O `loader-spike`, as builds `g***`, `profiles/` e `logs/g14` a `g18` **nunca estiveram** no histórico.

| Achado | Onde | Gravidade |
|---|---|---|
| `C:\Users\vinic\AppData\Local\Temp\...` (16 arquivos, 16 ocorrências em `C:\Users\vinic` e 1 em `C:/Users/vinic`) | `host/tests/vs1-lot1-firearms-2026-10-21/*`, `host/tests/vs1-lot2-ui-2026-10-21/impl/*` (saídas de teste) | Baixa (revela nome de usuário do Windows) |
| **E-mail pessoal** `vinicius157machado@gmail.com` e nome em autor e committer dos 6 commits | metadados | Média: ficará público num push |

## 3. Padrões de segredo (C)

- Arquivos rastreados e histórico: **sem** chaves (`AIza…`, `sk-…`, `ghp_…`, blocos `BEGIN … KEY`), sem `api_key=`/`password=`/`secret=`, sem nome de máquina (`DESKTOP-…`).
- E-mails no conteúdo: os acertos eram nomes de textura (`@2x`, `@mm`), falsos positivos. Nenhum e-mail real no conteúdo.
- Árvore atual (`AGENTS.md`, `loader-spike/src`, `docs`, `tools`): sem chaves. `AGENTS.md` atual sem `vinic`.
- `.env/api.md` (68 bytes) existe e está **ignorado** (`.env`, `.env/`). Não foi aberto. `tools/gemini/gemini_client.py` lê esse tipo de arquivo (o código não embute a chave).
- **ND** Pastas não rastreadas (`logs/`, `inspector/evidence`, `host/tests`) não foram varridas por conteúdo: são 33 GB, e as cópias de perfil lá podem conter caminhos de usuário e dados do perfil real.

## 4. `.gitignore`

**Cobre (C, atual, 28 padrões):** `build/`, `host/build/`, `*.log`, `*-run-*/`, `runtime-logs/`, `*.tmp`, `*.temp`, `*~`, `.cache/`, `__pycache__/`, `*.pyc`, `*.ini`, `*.exe`, `*.dll`, `*.obj`, `*.o`, `*.lib`, `*.a`, `*.pdb`, `.env`, `.env/`, `loader-spike/logs/g14/**` (cwd-, mods-, t-, work, `*.apk`, `*.wav`), `loader-spike/profiles/trailer/`, `loader-spike/logs/g15/`, `g16/`, `g17/`.

**NÃO cobre (verificado com `git check-ignore`):**
- `loader-spike/logs/g18/` e demais pastas de `logs/` (g10 a g13, g9...): **12 GB** não ignorados; `loader-spike/run/data.fm` (perfil real); `loader-spike/assets/` (`liborigingame.so`); `*.apk`, `*.obb`, `*.so`, `*.ktx`, `*.fmb2` fora de `logs/g14`; `work-*`.
- Os 5.841 `.bmp` (21,6 GB), 6.144 `.png` (7,9 GB), `.stdout`/`.err`, `.wav` (59, 709 MB), `.gbf` (203 MB), `.pkl`, `.zip`.
- `host/tests/` (34.385 arquivos, 17,6 GB não rastreados) e `inspector/evidence/` (3,3 GB).
- `intro/png sequence`, `remaster/remastered_assets`, `original game screenshots`, `prototypes`, `roguelite mode`.
- **I** `*.ini` e `*.exe` ignorados valem para tudo, o que também esconderia `res/` e `.rc` se tivessem essas extensões (`.rc`, `.ico` e `.manifest` não são afetados).
- **C** Efeito colateral: o `.gitignore` atual **já ignora** arquivos do `astc-encoder` (`LICENSE.txt`, `CMakeLists.txt`, `*.md`) listados como `!!`. **ND** qual padrão causa isso; o `build.sh` depende dessa pasta, então a licença do astcenc precisa ir junto na publicação.

### Proposta de `.gitignore` (não aplicada)

```gitignore
# Build e artefatos
build/
host/build/
host/preserved/
host/arsenal-unit-config-*/
*.exe
*.dll
*.obj
*.o
*.lib
*.a
*.pdb
*.pyc
__pycache__/
.cache/

# Logs, temporários e saídas de execução
*.log
*.tmp
*.temp
*~
*-run-*/
runtime-logs/
work/
work-*/
cwd-*/
mods-*/
t-*/
*.stdout
*.err

# Config e perfil local (nunca publicar)
*.ini
loader-spike/run/
loader-spike/profiles/
**/data.fm*
**/FIREBASE_*

# Segredos e ferramentas locais
.env
.env/
.claude/
.vscode/

# Material de terceiros: jogo original, extraído ou capturado
loader-spike/assets/
loader-spike/angle/
loader-spike/logs/
host/tests/
inspector/evidence/
inspector/assets/
inspector/build-*/
original game screenshots/
intro/png sequence/
remaster/remastered_assets/
remaster/pilot-*/
*.apk
*.obb
*.so
*.ktx
*.fmb2
*.gbf
*.pkl
*.bmp
*.wav
*.ogg
*.zip

# Exceções: o que o projeto quer publicar (documentos curtos e relatórios)
!loader-spike/logs/README.md
!docs/**
```

Observações: é uma lista de bloqueio larga de propósito. Com um repositório novo, o ideal é a **lista de permissão** (`/*` e `!loader-spike/src/` etc.), decidida na G13.0. Os relatórios `G*.md` e `*.sha256` não estão bloqueados.

## 5. Na pasta, mas nem rastreado nem ignorado (C, `git ls-files -o --exclude-standard`)

**52.175 arquivos, 33,7 GB**: `.bmp` 21,6 GB, `.png` 7,9 GB, `.stdout` 1,6 GB, `.wav` 709 MB, `.txt` 395 MB, `.csv` 300 MB, `.err` 229 MB, `.gbf` 203 MB, `.pkl` 129 MB, `.ktx` 65 MB.

| Pasta | Arquivos | MB |
|---|---|---|
| `host/tests` | 34.385 | 17.619 |
| `loader-spike/logs` (fora de g14 a g17) | 14.177 | 12.471 |
| `inspector/evidence` | 1.147 | 3.285 |
| `intro/png sequence` | 188 | 78 |
| `host/dependencies` (`astc-encoder`) | 257 | 75 |
| `inspector/assets` | 92 | 34 |
| `prototypes/strategic-static-map` | 60 | 27 |
| `remaster/remastered_assets` | 106 | 22 |
| `remaster/pilot-sharpshooter-v1` | 43 | 18 |
| `original game screenshots/ui references` | 38 | 12,5 |

Arquivos de jogo/perfil entre eles:
- **`host/tests/arsenal-2026-10-28/research/liborigingame.so`: 21,8 MB, não ignorado** (C). É o binário do jogo.
- Arquivos `*profile*.csv` em `host/tests/cover-*` (C, 0 MB cada): **ND** se são cópias do perfil real.
- Em disco e ignorados, mas que não podem sair: `loader-spike/build` (1,1 GB, 167 `.exe`), `logs/g14` a `g17`, `profiles/trailer`, `.env/`, DLLs do ANGLE.
- `loader-spike/run/` (0,3 MB: `data.fm`, `controls.ini`...) **não** está protegida pelo `.gitignore` para `data.fm` (só os `.ini`).
- O próprio `loader-spike/` (src, docs, `G*.md`, `build.sh`) **não rastreado**: o código do carregador não tem nenhuma versão no git.

Tamanho em disco: `host` 95,5 GB, `loader-spike` 18,2 GB (`logs` 17,1 GB), `inspector` 3,4 GB, `remaster` 42 MB, `intro` 79 MB.

## 6. O que sairia do histórico e opções

**Precisaria sair (C):**
1. O e-mail pessoal e o nome nos 6 commits (se não quiser expô-los).
2. Os 16 arquivos de teste com `C:\Users\vinic` (baixa gravidade).
3. **I** Os 250 PNG de `host/tests` se mostrarem arte do jogo original (162 MB); **ND** classificação.

Não há binário de jogo, ANGLE, ReShade, perfil ou segredo no histórico.

| Opção | O que faz | Custo | Riscos |
|---|---|---|---|
| **A. Repositório novo e limpo (recomendada, I)** | `git init` em pasta de staging só com a lista de permissão; 1 commit inicial, autor/e-mail à escolha (ex.: e-mail `noreply` do GitHub) | Baixo: uma sessão; sem ferramentas extras; o histórico antigo fica local como backup | Perde as 6 commits (valor baixo: sem remoto, só `host/` de outubro). Exige lista de permissão e uma varredura final no staging |
| **B. Reescrever o histórico** (`git filter-repo` ou `filter-branch`) | Remove caminhos e reescreve autor/e-mail nos 6 commits | Médio: instalar `git-filter-repo` (**ND**: não está confirmado na máquina), backup, revisão; só 6 commits, então a operação é curta | Reescreve hashes; não trata o `loader-spike`, que nem está no git; mexe no repositório real (exige autorização) |
| **C. Publicar o histórico como está** | Push direto | Nulo | **Não recomendado:** expõe o e-mail e os caminhos; e a árvore atual (33,7 GB não rastreados) fica a um `git add .` do vazamento |

Em qualquer opção: **(1)** o `loader-spike` precisa de commit inicial próprio; **(2)** conferir o `liborigingame.so` e capturas do jogo antes de qualquer `git add`; **(3)** o `AGENTS.md` (683 KB, interno) e o `host/tests` provavelmente não devem ir ao público.

## 7. Decisões pedidas

1. Opção **A** (repositório novo limpo), **B** ou **C**?
2. O e-mail público: usar o `noreply` do GitHub ou outro?
3. O que entra: só `loader-spike/src`, `res`, `build.sh`, relatórios e `host` (código, sem `tests`)? E o `AGENTS.md` fica fora?
4. Aprova que a G13.2 comece depois? Não iniciada.

*Nada foi alterado fora deste relatório e do registro no `AGENTS.md`. `E:\noble_portable` continua ausente. Parado aguardando decisão.*
