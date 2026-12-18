# G13 — Estudo: Release candidate (GitHub) — somente leitura

Data: 2026-12-16. Sem código, build, execução do jogo, commit, push ou upload. Rótulos: **C** confirmado, **I** inferido, **ND** não determinado.

## 1. Escopo da G13

- **C** `ROADMAP.md` (linhas 23 e 134): "G13 (opcional) — Release candidate (GitHub): proposta, a validar em levantamento (preparar para publicar)". Nunca foi detalhada nem iniciada.
- **C** `AGENTS.md` (G10.1): "empacotamento, caminhos relativos e ANGLE próprio ficam para a G13".
- **C** `G14_0_MOD_INFRA_SURVEY.md` §5: o ReShade exige cópia própria do ANGLE, "item da G13".
- **C** Os registros posteriores (G9_DECISIONS) mantêm a G13 "não autorizada".
- **I** Escopo implícito: o pacote que um usuário baixa, roda e atualiza sem a máquina do desenvolvedor.
- **ND** Se o usuário quer publicar só código/ferramentas ou também um executável pronto. Isso muda tudo (§4).

## 2. Mapa do que está envolvido

| Item | Onde | Situação |
|---|---|---|
| Caminhos do jogo | `src/loader.cpp:1423`, `1587`, `1588` | **C** tenta `assets/...` relativo; se não achar, cai em `E:/Project noble/...` (máquina do desenvolvedor) |
| ANGLE | `src/loader.cpp:1430`, `src/platform.cpp:2673-2676` | **C** usa `angle/libEGL.dll` se existir; senão `C:/Program Files (x86)/Steam/bin/cef/cef.win64`. A `angle/` própria já é aceita |
| Compilador | `build.sh` | **C** `/e/downloads/llvm-mingw-20250613...` fixo; é bash e depende de `E:\downloads` |
| Astc | `build.sh` → `../host/dependencies/astc-encoder-5.4.0` | **C** código-fonte dependente de outra pasta do repositório |
| miniaudio | `include/miniaudio.h` + licença | **C** MIT-0/domínio público, sem DLL nova |
| Ícone, manifesto, título | `res/noblemen.ico`, `g101.rc`, `g101.manifest` | **C** prontos (G10.1) |
| Config | `run/*.ini`, `data.fm`, `mods.ini` | **C** `.gitignore` já ignora `*.ini`, `*.exe`, `*.dll`, `.env` |
| Mods | G14.1 `src/g141_assets.cpp` | **C** funcionam sem DLL; manifesto v2 |
| Dados do jogo | `assets/liborigingame.so`, dois `split_assets_*.apk` | **C** são do jogo original (de terceiros). O `.so` é carregado pelo carregador |
| Pasta portátil | `E:\noble_portable` | **C** ausente (regra). Os registros mostram que ela foi usada como destino; não recriar |
| Artefatos sensíveis | `logs/g14`, `g15`, `g16`, `g17`, `g18`, `profiles/` | **C** contêm cópia de perfil, trechos do jogo, ANGLE do Steam e ReShade. Não distribuir |

## 3. Estado

**Já funciona (C):** caminhos relativos com recuo; `angle/` próprio aceito; janela, ícone, DPI, áudio (WASAPI/null), opções de vídeo, mods v2 sem DLL; `.gitignore` bloqueia executáveis, DLLs, `.ini` e `.env`.

**Bloqueia:**
1. **Legal (C/I):** o jogo depende do `liborigingame.so` e dos APKs de terceiros. Não podem ir ao GitHub nem ao release. A G14.0 já adotou a regra "ferramentas leem o APK do usuário". O carregador teria de achar esses arquivos numa pasta do usuário. **ND:** licença do projeto e de uma redistribuição do ANGLE.
2. **Recuos fixos (C):** `E:/Project noble` e o caminho do Steam. Num PC alheio ou erram em silêncio ou dependem do Steam de outro lugar.
3. **ANGLE próprio (C):** não há `angle/` redistribuível versionada. **ND:** origem, versão e licença do ANGLE a embarcar (a cópia atual é do Steam/CEF, de terceiros).
4. **Build (C):** só funciona na máquina do desenvolvedor; não há instalador, nem script em PowerShell, nem versão numerada. Há 167 builds `g***` em `build/`, e nenhuma é "a de distribuição".
5. **Flags (C):** `-DG104D_DEV` (`--monitor`) deve sair da distribuição; as builds de trailer (`-DG15_TRAILER`) são à parte. **ND:** qual conjunto de `-D` forma o "normal" (G141/G161b/G157 são as bases mais recentes de perfil normal).
6. **Documentação (C):** `README.md` tem 118 KB e `AGENTS.md` 683 KB, ambos de uso interno. Não há README de usuário, guia de instalação ou aviso legal.

**Riscos:**
- **Alto:** vazamento de material de terceiros ou de perfil real (`data.fm`, `logs/`, `profiles/`) num commit. **I** O `.gitignore` não cobre `logs/g15` a `g18` nem `profiles/` por completo (só G14 está listado); conferir antes de qualquer publicação.
- **Alto:** o histórico git já existente (`.git`) pode conter arquivos indevidos. **ND** não verificado; só o índice atual foi dimensionado (567 KB).
- **Médio:** o ANGLE do Steam como recuo é comportamento invisível ao usuário.
- **Médio:** testes só em uma máquina (AMD Ryzen 5 4500, Windows 10). **ND** outras placas de vídeo, ANGLE e antivírus (executável com hook de memória pode ser marcado).
- **Baixo:** divergência entre `ROADMAP.md` e `ROADMAP.txt`; manter sincronizados.

## 4. Plano mínimo (etapas pequenas)

Todas dependem da decisão sobre o item "ND" do §1.

| Etapa | O que faz | Sonda antes? |
|---|---|---|
| **G13.0** | Decisões: o que se publica (só fonte/ferramentas, ou também binário); licença do projeto; escolha do ANGLE | Não; é decisão sua |
| **G13.1** | Auditoria de publicação (leitura): lista do que o git rastreia, histórico, padrões de segredo, arquivos do jogo, tamanhos; `.gitignore` completo para `logs/`, `profiles/`, `run/`, `build/` | **Sonda de leitura** (`git ls-files`, `git log --stat`), sem alterar nada |
| **G13.2** | Remover os recuos fixos (`E:/Project noble`, Steam) por um erro claro "pasta do jogo não encontrada", com raiz definida por `--game-dir` ou pela pasta do executável | **Sonda**: confirmar em cópia isolada, `--audio-null`, que o executável roda de outra pasta com `assets/` e `angle/` relativos |
| **G13.3** | ANGLE próprio (pasta `angle/`) com licença registrada | **Sonda**: confirmar fonte e licença (ND); teste em cópia de que não precisa do Steam |
| **G13.4** | Build de distribuição: um alvo único `release` (sem `-DG104D_DEV`, sem `-DG15_TRAILER`), versão no título, `build.ps1` de uso externo e hashes | Nenhuma sonda; build e teste físico seus |
| **G13.5** | Pacote: README de usuário, aviso legal, lista de arquivos que o usuário deve fornecer, `CHANGELOG`, ZIP de teste local | Teste físico em PC limpo (você) |
| **G13.6** | Publicação (commit, tag, release) | **Somente com sua ordem expressa** |

Dependências: G13.2 e G13.3 antes de G13.4; G13.1 antes de qualquer commit.

## 5. Decisões pedidas

1. Publicar só código e ferramentas, ou também um executável `.exe`? **Recomendo só código/ferramentas + executável sem arquivos do jogo** (usuário fornece os APKs e o `.so`). **ND:** a viabilidade legal do `.so`.
2. A G13 continua opcional? Autoriza começar pela G13.1 (leitura)?
3. Licença do projeto (nenhuma definida).

*Nada foi executado fora de leitura. `E:\noble_portable` continua ausente. Parado aguardando sua decisão.*
