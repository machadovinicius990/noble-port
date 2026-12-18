# G13.3b — Sonda: o que é preciso para compilar o ANGLE do fonte (somente leitura)

Data: 2026-12-18. Somente leitura (nenhum arquivo baixado, nenhuma ferramenta instalada, `PATH`/registro/ambiente intocados, sem código, build ou execução do jogo, sem commit/push/upload). Rótulos: **C** confirmado, **I** inferido, **ND** não determinado.
`E:\noble_portable` continua ausente (**C**).

## 1. Documentação oficial e versão-alvo (Passo 1)

**Fontes públicas lidas em 2026-12-18:**
- `https://chromium.googlesource.com/angle/angle/+/main/doc/DevSetup.md` (guia oficial de setup e compilação Windows do ANGLE via `depot_tools` / GN / Ninja; **C**).
- `https://chromium.googlesource.com/chromium/src/+/main/docs/windows_build_instructions.md` (requisitos de Visual Studio, Windows SDK e `DEPOT_TOOLS_WIN_TOOLCHAIN=0`; **C**).

**Requisitos oficiais para Windows (`C`):**
- Ferramentas: `depot_tools` (traz `fetch`, `gclient`, `gn`, `autoninja` e Python empacotado), Python 3 no `PATH`, **Visual Studio** (ex.: 2022 com carga *Desktop development with C++*) e **Windows SDK** na versão esperada pelo `build/vs_toolchain.py` do checkout.
- Variável de ambiente obrigatória fora do Google: `DEPOT_TOOLS_WIN_TOOLCHAIN=0` (em sessão local, sem precisar alterar sistema permanentemente).
- Compilação x64 Release D3D11: `gn gen out/Release --args="is_debug=false target_cpu=\"x64\" is_component_build=false angle_enable_d3d11=true"` seguido de `autoninja -C out/Release libEGL libGLESv2` (`angle_enable_d3d11` já é padrão no Windows; `is_component_build=false` evita DLLs auxiliares internas).
- **`llvm-mingw` (C):** **não é suportado** pelo GN/`vs_toolchain.py` oficial do ANGLE (que exige MSVC ou `clang-cl` integrado ao Windows SDK).

**Versão-alvo (`2.1.23105`, git hash `5d4df51d1d7d`):**
- **C** O hash `5d4df51d1d7d` identifica um snapshot real do ANGLE usado no Chromium/CEF (visto nas DLLs do Steam).
- **I** Após `fetch angle`, o checkout pode tentar `git checkout 5d4df51d1d7d` + `gclient sync` para reproduzir exatamente a versão já validada, **ou** usar um branch/tag `chromium/<milestone>` mais recente. **ND** se todas as dependências históricas em `DEPS` do commit `5d4df51d1d7d` continuam acessíveis sem ajuste e se o Windows SDK atual da máquina casa com o `vs_toolchain.py` daquele commit (só testando no checkout).
- **Risco de versão mais nova (I):** versões recentes do ANGLE podem exigir versão mais nova do Windows SDK, alterar comportamento de extensões/shaders D3D11 ou depender de `dxcompiler.dll` em caminhos novos; exige revalidação completa na cópia isolada antes de empacotar.

## 2. Inventário da máquina (Passo 2 — leitura pura)

| Item | Situação encontrada (**C**) | Atende ao ANGLE? |
|---|---|---|
| **Drives / espaço livre** | `C:` **13,83 GB** livres \| `D:` **273,11 GB** \| `E:` **275,49 GB** | **`C:` insuficiente**; usar `D:` ou `E:` |
| **Visual Studio / Build Tools** | `vswhere.exe` retornou `[]`; `C:\Program Files (x86)\Microsoft Visual Studio\2022` está **vazia** (só `Installer` e `Shared` presentes) | **Não** — falta instalar VS Build Tools 2022 (C++ desktop) |
| **Windows SDK** | `C:\Program Files (x86)\Windows Kits\10\Include` **não existe** | **Não** — falta instalar Windows 10/11 SDK |
| **depot_tools** | Ausente (`PATH`, `C:\depot_tools`, `E:\depot_tools`, `E:\downloads\depot_tools` = `False`) | **Não** — falta baixar |
| **llvm-mingw** | `E:\downloads\llvm-mingw-20250613-ucrt-x86_64` (`clang 20.1.7`) | **Não serve** para GN/ANGLE oficial |
| **Git** | `git version 2.56.0.windows.2` | **Sim** |
| **Python 3** | `Python 3.15.0rc3` (`py -3`) | **Sim** |
| **Acesso à rede** | Confirmado ativo (buscas públicas OK; largura não medida) | **Sim** |

## 3. Plano proposto para a G13.3c (não executado)

**Pasta de trabalho proposta (fora do repositório e fora das pastas protegidas):** `E:\angle_build` (com `E:\angle_build\depot_tools` e `E:\angle_build\angle`, aproveitando os `275,49 GB` livres em `E:`; **C**).

**Pré-requisitos a instalar/aprovar antes dos comandos:**
1. **Visual Studio Build Tools 2022** (carga *Desktop development with C++* + **Windows 10/11 SDK** — ~6 a 10 GB em `C:` ou direcionando cache/componentes para `D:`/`E:` devido aos `13,83 GB` livres em `C:`!).
2. **`depot_tools`** (~1–1,5 GB após bootstrap em `E:\angle_build\depot_tools`).

**Ordem exata de comandos (em `cmd.exe` ou PowerShell, sem alterar sistema permanentemente):**
1. *(Rede)* Baixar e extrair `depot_tools` em `E:\angle_build\depot_tools`.
2. *(Sessão local)* `set PATH=E:\angle_build\depot_tools;%PATH%` e `set DEPOT_TOOLS_WIN_TOOLCHAIN=0`.
3. *(Rede)* `mkdir E:\angle_build\angle && cd /d E:\angle_build\angle && fetch angle` *(clona `angle` + `gclient sync` com `third_party/`, `clang-cl` se `is_clang=true`, GN e Ninja)*.
4. *(Opcional — versão exata; rede)* `cd /d E:\angle_build\angle && git checkout 5d4df51d1d7d && gclient sync -D` *(ou permanecer em branch `chromium/*` recente caso `5d4df51d1d7d` falhe por SDK antigo)*.
5. *(Local, offline)* `gn gen out/Release --args="is_debug=false target_cpu=\"x64\" is_component_build=false angle_enable_d3d11=true"`
6. *(Local, offline)* `autoninja -C out/Release libEGL libGLESv2` *(compila apenas as 2 DLLs, sem suíte dEQP/testes)*.
7. *(Validação)* Conferir `out/Release/libEGL.dll` e `out/Release/libGLESv2.dll` (versão, metadados, SHA-256); testar cópia isolada de `g132b.exe` com `PUT GAME FILES HERE/` e `angle/` no monitor 2 com `--audio-null` (sem `d3dcompiler_47.dll` na pasta, menu + batalha curta, idêntico à G13.3); extrair `LICENSE` e os avisos de `third_party/*/README.chromium` que entraram nas DLLs para preencher o campo `ND, preencher` do `THIRD_PARTY_NOTICES.md`.

**Estimativas (`I` pela documentação oficial + perfil standalone):**
- **Download:** ~2 a 5 GB (`depot_tools` + checkout ANGLE + `third_party/` + `clang-cl`).
- **Disco total (fonte + deps + `out/Release` parcial):** ~7 a 20 GB em `E:\angle_build`.
- **Tempo:** ~15 a 45 min de rede/sync + ~15 a 40 min de compilação só de `libEGL libGLESv2` (depende da banda e da CPU Ryzen 5 4500 6c/12t).

**Riscos e reversão:**
- **Espaço em `C:` (13,83 GB livres):** instalar VS Build Tools + Windows SDK no `C:` pode lotar o drive; exige atenção ao caminho de instalação/cache.
- **Falha de rede no `gclient sync`:** reversível com `gclient sync` novamente.
- **Incompatibilidade de versão/SDK (`5d4df51d1d7d` vs VS 2022 + SDK novo):** pode exigir usar `is_clang=true` (clang-cl empacotado pelo próprio ANGLE) ou avançar o commit do ANGLE (e retestar).
- **Como desfazer:** basta apagar `E:\angle_build` (e desinstalar Build Tools se não quiser mantê-los).

## 4. Integridade

- `238/238` protegidos e `28/28` do `kroma-studio` verificados sem alterações (**C**, resultado de `task-389`).
- `E:\noble_portable` continua ausente (**C**).

## 5. Decisões que dependem do usuário

1. **Aprova instalar Visual Studio Build Tools 2022 + Windows 10/11 SDK** (atenção: `C:` só tem `13,83 GB` livres, então convém liberar espaço no `C:` ou configurar instalação/cache no `D:`/`E:`) e baixar `depot_tools` em `E:\angle_build\depot_tools` na **G13.3c**?
2. **Versão do ANGLE:** prefere tentar primeiro o commit exato `5d4df51d1d7d` (`2.1.23105`) já validado, ou compilar direto o `main`/branch estável recente?
3. **Alternativa sem instalar VS:** diante do espaço restrito em `C:` e da ausência do VS/SDK hoje, deseja manter a G13.3c (compilar do fonte) ou prefere reconsiderar a opção B da G13.3 (usuário copiar do próprio Chrome/Edge)?
4. Autoriza iniciar a **G13.3c** (ou liberar outra etapa)?
