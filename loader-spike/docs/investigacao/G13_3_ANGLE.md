# G13.3 — ANGLE próprio na pasta `angle/`, origem e licença, teste sem o Steam

Data: 2026-12-17. Rótulos: **C** confirmado, **I** inferido, **ND** não determinado.
Base usada: `build/g132b.exe` (`154b58e7b253933f097ff9f7083b96b6e3de543e5f9a13c67b1a2328dd21aeb2`, `-DG132B`). **Nenhum código precisou mudar** (não foi criado build `-DG133`; **C**).
Nenhum binário foi baixado; rede usada apenas para leitura de páginas públicas de licença/documentação. Sem commit, push ou upload. `E:\noble_portable` continua ausente (**C**).

## 1. DLLs de referência (Passo 1)

`loader-spike/angle/` não existe hoje no repositório (**C**). As DLLs usadas até aqui vêm de `C:\Program Files (x86)\Steam\bin\cef\cef.win64` (CEF do cliente Steam; **C**).

| Arquivo | Tamanho (B) | SHA-256 (**C**) | Versão / metadados (**C**) | Origem (**C**) |
|---|---|---|---|---|
| `libEGL.dll` | `483.992` | `df1ed6611b3176f95c8e89f8513d9c9d160bc4b8a1963bfda45e888d154afa10` | `2.1.23105 git hash: 5d4df51d1d7d` \| `ANGLE libEGL Dynamic Link Library` \| `Copyright (C) 2015 Google Inc.` \| `CompanyName` vazio | Steam CEF (`cef.win64`) |
| `libGLESv2.dll` | `8.089.752` | `c4e1ac9ef48d3bb19a59cf762eb449961e6e7600c53d00c8cf7679f260e55afe` | `2.1.23105 git hash: 5d4df51d1d7d` \| `ANGLE libGLESv2 Dynamic Link Library` \| `Copyright (C) 2015 Google Inc.` \| `CompanyName` vazio | Steam CEF (`cef.win64`) |
| `d3dcompiler_47.dll` | `4.918.424` | `d2cc10bab2fd1b9c9dacfe84c00f1d5ca0de64bc17f3f6348ab256fd986677b6` | `10.0.22621.2428 (WinBuild.160101.0800)` \| `Microsoft Corporation` \| `Direct3D HLSL Compiler for Redistribution` | Steam CEF (`cef.win64`) |
| `d3dcompiler_47.dll` *(sistema)* | `4.517.376` | — | `10.0.19041.3636 (WinBuild.160101.0800)` \| `Direct3D HLSL Compiler` | Windows (`System32`) |

## 2. Licença e opções de origem (Passo 2)

- **ANGLE (C, páginas públicas):** licença **BSD-3-Clause** (`The ANGLE Project Authors` / `Google Inc.` / `TransGaming Inc.` / `3DLabs Inc.`). Permite uso, modificação e redistribuição em binário, exigindo reproduzir o aviso de copyright, a lista de condições e a isenção de garantia na documentação/pacote, e proibindo usar os nomes dos detentores para endosso sem permissão escrita.
- **Pacote do Steam CEF:** a pasta raiz do Steam contém `ThirdPartyLegalNotices.html`, `ThirdPartyLegalNotices.doc` e `ThirdPartyLegalNotices-Chromium.html`; a pasta `cef.win64` não traz arquivo de licença próprio (**C**). Se os binários extraídos da instalação local do Steam podem ser redistribuídos diretamente em outro projeto: **ND** (documentação pública recomenda obter binários oficiais do CEF/ANGLE ou compilar do fonte em vez de copiar de uma instalação do Steam).

| Opção de origem para o pacote | Vantagens | Riscos / exigências |
|---|---|---|
| **A. Compilar ANGLE do código-fonte** (`chromium.googlesource.com/angle/angle`) | Origem limpa e reproduzível; controle total de versão e licença (BSD-3 + avisos de terceiros do próprio build) | Exige `depot_tools` (GN/Ninja) e cadeia de build do Chromium; manutenção contínua |
| **B. DLLs do Chrome ou Edge** (usuário copia ou extrai do navegador instalado) | Projeto não redistribui binários de terceiros; sempre assinado e atualizado | **ND** se versões bem mais novas do Chrome/Edge mantêm compatibilidade 100% com o loader; passo manual para o usuário |
| **C. Usuário fornece `angle/`** (de Chrome, Edge, Steam ou build próprio) | Zero risco de redistribuição no repositório/release; flexível | Exige guia claro no README e aumenta chance de dúvida na primeira instalação |

## 3. Resultados dos testes (Passos 3 a 5 — cópia isolada, `--monitor 2`, `--audio-null`)

Evidências em `loader-spike/logs/g13/g13_3/` (pasta temporária `w_step3` removida ao final; restam apenas logs e capturas PNG).

- **Busca no código (Passo 3, C):** zero caminhos do Steam ou de CEF compilados em `g132b.exe` (`loader.cpp:1446` está isolado em `#ifndef G132B`; nenhum `SetDllDirectory`/`AddDllDirectory` ou leitura de `PATH` no código).
- **Passo 3 (`run-step3.log`, `PATH=C:\Windows\System32;C:\Windows`, sem Steam/Chrome, com as 3 DLLs em `angle/`):**
  - Módulos carregados no processo em execução (**C**, `Process.Modules`):
    - `libEGL.dll` → `w_step3\angle\libEGL.dll`
    - `libGLESv2.dll` → `w_step3\angle\libGLESv2.dll`
    - `d3dcompiler_47.dll` → `C:\WINDOWS\SYSTEM32\d3dcompiler_47.dll` (mesmo com a DLL presente em `angle/`, o ANGLE carregou a do Windows!)
    - `dxgi.dll` e `d3d11.dll` → `C:\WINDOWS\SYSTEM32\`
  - Menu (`frame531`) e batalha curta (`frame2693`, `battle context ON` em `46,3 s`, `0` imports não implementados chamados, `exit=0`).
- **Passo 4 (`run-step4.log`, `PATH` limpo, SEM `d3dcompiler_47.dll` em `angle/` — só `libEGL.dll` e `libGLESv2.dll`):**
  - Carregou `w_step3\angle\libEGL.dll`, `w_step3\angle\libGLESv2.dll` e `C:\WINDOWS\SYSTEM32\d3dcompiler_47.dll` (**C**).
  - Compilou `shaders ok=268 failed=0` e `programs ok=134 failed=0`, rodou `2915` quadros do menu (`frame587`) até a batalha curta (`frame2764`, `0` imports faltantes, `exit=0`).
- **Passo 5 (`run-step5a.log`, `run-step5b.log`, sem `libEGL.dll` e sem `libGLESv2.dll`):**
  - Em ambos os casos, o preflight da G13.2b lista exatamente a DLL do ANGLE ausente e o caminho da pasta `angle` na mensagem única, saindo com **`exit=9`** (**C**).

## 4. Integridade e pendências

- **Protegidos:** `238/238` SHA-256 idênticos antes e depois; **`kroma-studio`:** `28/28` idênticos; **`E:\noble_portable`:** continua ausente; zero arquivos residuais de jogo/DLL em `logs/g13/g13_3/` (**C**).
- **Pendente:** teste físico no monitor 1 com áudio real; escolha do usuário sobre a origem oficial do ANGLE para empacotamento; consolidação de licenças (G13.4) e documentação/release (G13.5–G13.6).

## 5. Decisões que dependem do usuário

1. Qual origem adotar para o ANGLE na distribuição: **(A)** compilar ANGLE do fonte para embarcar no release (com aviso BSD-3), **(B)** orientar o usuário a copiar `libEGL.dll` e `libGLESv2.dll` do próprio Chrome/Edge/Steam (sem redistribuirmos), ou **(C)** outra fonte?
2. Confirmado que `d3dcompiler_47.dll` do Windows 10/11 atende o carregamento direto — concorda em não embarcar `d3dcompiler_47.dll` em `angle/` (exigindo apenas `libEGL.dll` e `libGLESv2.dll`)?
3. Autoriza iniciar a **G13.4** na próxima etapa?
