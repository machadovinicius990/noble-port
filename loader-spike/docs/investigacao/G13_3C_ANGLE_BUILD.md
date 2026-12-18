# G13.3c — Compilação própria do ANGLE a partir do fonte (`5d4df51d1d7d`)

Data: 2026-12-18. Base do jogo: `build/g132b.exe` (`154b58e7…aeb2`, sem alteração no código do carregador). Rótulos: **C** confirmado, **I** inferido, **ND** não determinado.
Sem commit, push ou upload; `E:\noble_portable` continua ausente (**C**).

## 1. Ferramentas instaladas e diretórios (**C**)

| Item | Versão / detalhe | Diretório |
|---|---|---|
| **`depot_tools`** | Zip oficial (`32.236.351` B, SHA-256 `a2f03cf6…`), git `b821a287c`, `552,6 MB` | `E:\angle_build\depot_tools` |
| **Visual Studio Build Tools 2022** | `17.14.47+38010.16` (`VCTools` + `VC.Tools.x86.x64` + `Windows11SDK.22621`) | `E:\BuildTools` |
| **Windows 11 SDK + Debuggers** | `10.0.22621.5040` (`winsdksetup.exe` SHA-256 `007085e9…100c5`, apenas `OptionId.WindowsDesktopDebuggers` para `dbghelp.dll`) | `C:\Program Files (x86)\Windows Kits\10\` |
| **Fonte do ANGLE** | Commit `5d4df51d1d7d6a290d54111527a4798f10c7ca3c` (**M126**, versão `2.1.23105`) | `E:\angle_build\angle` (`20,39 GB` após sync) |
| **Staging (fora do repo)** | `libEGL.dll`, `libGLESv2.dll`, 7 licenças e `SHA256SUMS` | `E:\angle_build\staging` |

## 2. Espaço em disco antes e depois (**C**)

| Momento | `C:` livre | `E:` livre | Observação |
|---|---|---|---|
| **Início (Passo 1)** | `13,83 GB` | `275,49 GB` | Antes do `depot_tools` e Build Tools |
| **Após Build Tools (`E:\BuildTools`)** | `9,64 GB` | `272,06 GB` | ~3,98 GB no `C:` (SDK/caches) e ~2,88 GB em `E:\BuildTools` |
| **Após liberação pelo usuário (Passo 5a)** | `28,04 GB` | `300,39 GB` | Espaço liberado pelo usuário antes do SDK Debuggers |
| **Após `WindowsDesktopDebuggers` (Passo 5b)** | `27,17 GB` | `300,39 GB` | ~0,87 GB usados no `C:` |
| **Final após compilação + staging** | `27,15 GB` | `299,46 GB` | `out\Release` = `0,92 GB` |

## 3. Comandos, ajustes e tempos (**C**)

- Variáveis usadas **apenas na sessão** (nada gravado no PATH/registro global): `DEPOT_TOOLS_WIN_TOOLCHAIN=0`, `vs2022_install=E:\BuildTools`, `GYP_MSVS_OVERRIDE_PATH=E:\BuildTools`, `WINDOWSSDKDIR=C:\Program Files (x86)\Windows Kits\10`, `HOME`/`USERPROFILE`/`BOTO_CONFIG=E:\angle_build\home\.boto` (para evitar falha de permissão em `C:\Users\vinic\.gsutil`).
- `fetch.bat --nohooks angle` → `git checkout 5d4df51d1d7d` → `gclient.bat sync -D` (`rc=0`, `472,4 s`).
- Primeira tentativa do `autoninja` falhou em `third_party/dawn/third_party/dxc` por falta de `atlbase.h` (não usamos Dawn/WebGPU). Como `gni/angle.gni` liga `angle_enable_wgpu` por padrão em builds não-oficiais com Clang, foi adicionado `angle_enable_wgpu=false`:
  - `gn gen out\Release --args="is_debug=false target_cpu=\"x64\" is_component_build=false angle_enable_d3d11=true angle_enable_wgpu=false"` → `739` alvos em `4,26 s` (`rc=0`).
  - `autoninja -C out\Release libEGL libGLESv2` → `637/637` alvos em **`320,5 s`**, **`0` avisos**, `rc=0`.

## 4. DLLs compiladas vs referência Steam (**C**)

| Arquivo | Tamanho (B) | SHA-256 | Versão / metadados |
|---|---|---|---|
| **`libEGL.dll` (compilada)** | `511.488` | `246d1878d3041262dcea401a81f2f0690f1f811954a171b836bf0a478165bc99` | `2.1.23105 git hash: 5d4df51d1d7d` \| `ANGLE libEGL Dynamic Link Library` \| `Copyright (C) 2015 Google Inc.` |
| `libEGL.dll` *(Steam ref.)* | `483.992` | `df1ed6611b3176f95c8e89f8513d9c9d160bc4b8a1963bfda45e888d154afa10` | `2.1.23105 git hash: 5d4df51d1d7d` |
| **`libGLESv2.dll` (compilada)** | `8.336.384` | `3189afe410df20569b5ce9625afe2a643960244c6e515c53c3ce9adc11613675` | `2.1.23105 git hash: 5d4df51d1d7d` \| `ANGLE libGLESv2 Dynamic Link Library` \| `Copyright (C) 2015 Google Inc.` |
| `libGLESv2.dll` *(Steam ref.)* | `8.089.752` | `c4e1ac9ef48d3bb19a59cf762eb449961e6e7600c53d00c8cf7679f260e55afe` | `2.1.23105 git hash: 5d4df51d1d7d` |

## 5. Teste no jogo (Passo 7 — cópia isolada, `PATH` limpo, `--monitor 2 --audio-null`, **C**)

- Evidências: `loader-spike/logs/g13/g13_3c/run-step7.log` e `shots/step7-shot-{1,2,3}.png` (`w_step7` apagada ao final).
- Módulos carregados no processo: `w_step7\angle\libEGL.dll`, `w_step7\angle\libGLESv2.dll` e `C:\WINDOWS\SYSTEM32\d3dcompiler_47.dll` (sem `d3dcompiler_47.dll` na pasta `angle/`).
- Menu (`frame559` em `14,08 s`) → `battle context ON` (`46,34 s`) → batalha curta (`frame2397` em `52,39 s` → `frame2759` em `58,44 s`): **59,9 q/s** em batalha (`2911` quadros totais; idêntico aos `59,9 q/s` da G13.2b/G13.3).
- `shaders ok=240 failed=0`, `programs ok=120 failed=0`, `0` imports não implementados chamados, `exit=0`.

## 6. Avisos de licença e staging (Passos 8 e 9 — **C**)

- `gn desc out\Release //:libEGL deps --all` + `//:libGLESv2 deps --all` confirmou 6 dependências `third_party/` no grafo compilado: `abseil-cpp` (`Apache-2.0`), `astc-encoder` (`Apache-2.0`), `SwiftShader` (`Apache-2.0`), `vulkan_memory_allocator` (`MIT`), `vulkan-deps` (`BSD-3-Clause`/`Apache-2.0`) e `zlib` (`1.3.0.1`, `Zlib`).
- Seção 3 (`ND, preencher`) de [THIRD_PARTY_NOTICES.md](file:///E:/noblemen_pc_research/loader-spike/THIRD_PARTY_NOTICES.md) preenchida com o texto exato de `E:\angle_build\angle\LICENSE` e das 6 dependências lidas do checkout.
- DLLs e 7 arquivos de licença copiados para `E:\angle_build\staging` com `SHA256SUMS` (fora do repositório).

## 7. Integridade e como desfazer (**C**)

- `238/238` protegidos e `28/28` do `kroma-studio` verificados sem alteração antes e depois; `E:\noble_portable` continua ausente; nenhum código do loader modificado.
- **Como desfazer tudo:**
  1. Desinstalar `Ferramentas de Build do Visual Studio 2022` (`E:\BuildTools`) pelo *Instalador do Visual Studio* e `Windows Software Development Kit (10.0.22621)` (ou só *Debugging Tools for Windows*) em *Configurações → Aplicativos*.
  2. Apagar a pasta `E:\angle_build` (remove `depot_tools`, checkout, `out\Release`, `winsdksetup.exe`, `vs_BuildTools.exe`, `home` e `staging`).

## 8. Decisões que dependem do usuário

1. Confirma manter `E:\angle_build\staging` pronto para a **G13.6/G13.7** (ou deseja apagar `E:\angle_build\angle` depois para liberar os `20 GB` em `E:`)?
2. Autoriza iniciar a **G13.5** (documentação pública de usuário / README) na próxima etapa?
