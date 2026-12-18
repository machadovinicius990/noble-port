# BUILDING — Noble Port

> **Não testado em um clone limpo.** Estes passos refletem o ambiente real usado para gerar o pacote `v0.1.0-rc1` no Windows 10/11 x64.

## 1. Compilar o `NoblePort.exe`

### Pré-requisitos
- **PowerShell** (Windows PowerShell 5.1 ou superior).
- **llvm-mingw (`ucrt-x86_64`)**: `x86_64-w64-mingw32-clang++.exe` e `x86_64-w64-mingw32-windres.exe` (versão usada localmente: `llvm-mingw-20250613-ucrt-x86_64`).
- **astc-encoder `5.4.0`**: código-fonte posicionado em:
  `host/dependencies/astc-encoder-5.4.0/Source/` (relativo à raiz do repositório; `build.ps1` compila `astcenc_*.cpp` automaticamente para `loader-spike/build/astc/`).

### Comando
Dentro de `loader-spike/`:

```powershell
.\build.ps1 -LlvmMingwBin "<caminho>\llvm-mingw-20250613-ucrt-x86_64\bin"
```

Se a pasta `bin` do `llvm-mingw` já estiver no `PATH` (ou em `$env:LLVM_MINGW_BIN`), basta executar `.\build.ps1`.  
Saída: `loader-spike\build\NoblePort.exe`.

## 2. Compilar o ANGLE (`libEGL.dll` e `libGLESv2.dll`) — opcional

As DLLs pré-compiladas já acompanham o pacote de lançamento (`angle/`). Caso queira recompilá-las do fonte (commit `5d4df51d1d7d`, versão `2.1.23105`, branch M126):

### Pré-requisitos usados localmente
- `depot_tools` (com `DEPOT_TOOLS_WIN_TOOLCHAIN=0` na sessão).
- **Visual Studio Build Tools** (carga de trabalho Desktop development with C++) e **Windows 11 SDK** `10.0.22621` (incluindo o componente `OptionId.WindowsDesktopDebuggers`, exigido pelo `vs_toolchain.py` do ANGLE para `dbghelp.dll`).

### Passos usados localmente
```powershell
# 1. Obter o código do ANGLE e posicionar no commit 5d4df51d1d7d (2.1.23105)
fetch angle
cd angle
git checkout 5d4df51d1d7d
gclient sync -D

# 2. Gerar configuração Release x64 (D3D11)
$env:DEPOT_TOOLS_WIN_TOOLCHAIN = "0"
gn gen out\Release --args='is_debug=false target_cpu="x64" is_component_build=false angle_enable_d3d11=true'

# 3. Compilar apenas libEGL e libGLESv2
autoninja -C out\Release libEGL libGLESv2
```

Saída: `out\Release\libEGL.dll` e `out\Release\libGLESv2.dll` (copiar para `angle\` ao lado do `NoblePort.exe`, junto com as licenças em `angle\licenses\`).
