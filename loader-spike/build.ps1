<#
.SYNOPSIS
  External release build script for Noble Port (port nao oficial de PC para Noblemen: 1896).
.DESCRIPTION
  Compiles the standalone Windows x64 executable (build/NoblePort.exe) using
  llvm-mingw (UCRT x86_64) without any hardcoded developer paths.
.PARAMETER LlvmMingwBin
  Optional path to the llvm-mingw bin directory (e.g. C:\tools\llvm-mingw\bin).
  Can also be set via $env:LLVM_MINGW_BIN or by adding llvm-mingw\bin to PATH.
.PARAMETER Version
  Version string embedded in the window title (default: 0.1.0-rc1).
#>
param(
    [string]$LlvmMingwBin = $env:LLVM_MINGW_BIN,
    [string]$Version = "0.1.0-rc1"
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $Root

function Resolve-Tool([string]$exeName, [string]$hintDir) {
    if ($hintDir) {
        $cand = Join-Path $hintDir $exeName
        if (Test-Path -LiteralPath $cand) { return (Resolve-Path -LiteralPath $cand).Path }
        return $null
    }
    $cmd = Get-Command $exeName -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    return $null
}

$cxx     = Resolve-Tool "x86_64-w64-mingw32-clang++.exe" $LlvmMingwBin
$windres = Resolve-Tool "x86_64-w64-mingw32-windres.exe" $LlvmMingwBin

if (-not $cxx -or -not $windres) {
    Write-Error (@(
        "Compilador llvm-mingw (x86_64 UCRT) nao encontrado.",
        "Ferramentas necessarias: x86_64-w64-mingw32-clang++.exe e x86_64-w64-mingw32-windres.exe.",
        "Como resolver:",
        "  1. Baixe llvm-mingw (ucrt-x86_64) em https://github.com/mstorsjo/llvm-mingw/releases",
        "  2. Adicione a pasta bin\ ao PATH, ou defina `$env:LLVM_MINGW_BIN, ou passe -LlvmMingwBin <caminho\bin>."
    ) -join "`n")
    exit 2
}

$astcDir = Join-Path $Root "..\host\dependencies\astc-encoder-5.4.0\Source"
if (-not (Test-Path -LiteralPath $astcDir)) {
    Write-Error "Fonte do astc-encoder 5.4.0 nao encontrado em: $astcDir"
    exit 3
}

$buildDir = Join-Path $Root "build"
$astcObjDir = Join-Path $buildDir "astc"
New-Item -ItemType Directory -Force -Path $buildDir, $astcObjDir | Out-Null

# Compile astc-encoder objects once
$astcSrcs = Get-ChildItem -LiteralPath $astcDir -Filter "astcenc_*.cpp" | Sort-Object Name
$astcObjs = @()
foreach ($f in $astcSrcs) {
    $obj = Join-Path $astcObjDir ($f.BaseName + ".o")
    $astcObjs += $obj
    if (-not (Test-Path -LiteralPath $obj)) {
        & $cxx -std=c++17 -O2 -DASTCENC_SSE=41 -DASTCENC_AVX=0 -DASTCENC_POPCNT=1 -DASTCENC_F16C=0 -DASTCENC_NEON=0 `
               -msse4.1 -mpopcnt "-I$astcDir" -c $f.FullName -o $obj
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
}

# Compile Win32 resources (icon + DPI manifest)
$resObj = Join-Path $buildDir "releaseres.o"
& $windres -I res res/g101.rc -O coff -o $resObj
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$defines = @(
    "-DG9TEXT","-DG93E","-DG93F","-DG101","-DG1011",
    "-DG94","-DG94B","-DG94C","-DG94D","-DG94E",
    "-DG91","-DG91B","-DG92B","-DG92C",
    "-DG95","-DG95B","-DG96","-DG96D","-DG96D2","-DG96D3A","-DG96D3B","-DG96D3C",
    "-DG98","-DG99","-DG99B","-DG99C","-DG99D","-DG99F","-DG99G","-DG99I","-DG99J","-DG99K",
    "-DG103A","-DG103B","-DG104A","-DG104B","-DG104C","-DG104D",
    "-DG111","-DG111D","-DG121","-DG122","-DG122C",
    "-DG161","-DG157","-DG141","-DG132A","-DG132B",
    "-DNM_VERSION=$Version"
)

$srcs = @(
    "src/loader.cpp","src/shims.cpp","src/platform.cpp","src/mods.cpp","src/sysv_asm.S",
    "src/g9text.cpp","src/g93e.cpp","src/g93f.cpp","src/g94.cpp","src/g91.cpp","src/g92b.cpp",
    "src/g95.cpp","src/g96d.cpp","src/g98.cpp","src/g99.cpp","src/g99f_director.cpp",
    "src/audio_opensl.cpp","src/g111_tactical.cpp","src/g121_saves.cpp","src/g122_strategic.cpp",
    "src/g141_assets.cpp","src/g132a_apk_so.cpp"
)

$outExe = Join-Path $buildDir "NoblePort.exe"
$compileArgs = @("-std=c++20","-O1","-g","-Wall","-Wno-unused-function","-static","-I$astcDir","-o",$outExe) +
               $defines + $srcs + @($resObj) + $astcObjs + @("-lgdi32","-luser32","-lwinmm","-lbcrypt")

& $cxx @compileArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$hash = (Get-FileHash -LiteralPath $outExe -Algorithm SHA256).Hash.ToLower()
Write-Output ("Built: $outExe ($((Get-Item $outExe).Length) bytes)")
Write-Output ("SHA-256: $hash")
