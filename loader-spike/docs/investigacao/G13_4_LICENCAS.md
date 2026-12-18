# G13.4 — Avisos de licenças de terceiros e licença do projeto

Data: 2026-12-17. Somente leitura e documentação (sem alteração de código, sem build, sem execução do jogo, sem baixar binários, sem commit/push/upload). Rótulos: **C** confirmado, **I** inferido, **ND** não determinado.
`E:\noble_portable` continua ausente (**C**).

## 1. Inventário de componentes de terceiros (Passo 1)

| Componente | Versão | Onde está / como entra | No pacote final? | Licença (SPDX) | Evidência |
|---|---|---|---|---|---|
| **miniaudio** | `0.11.26` | `loader-spike/include/miniaudio.h` + `miniaudio.LICENSE.txt` (compilado no `.exe`) | **Sim** (embutido no `.exe`) | `Unlicense OR MIT-0` (**C**) | Leitura de `include/miniaudio.LICENSE.txt` |
| **astc-encoder** | `5.4.0` | `host/dependencies/astc-encoder-5.4.0/Source/` via `-I` e `astcenc_*.cpp` no `build.sh` | **Sim** (ligado estaticamente no `.exe`) | `Apache-2.0` (**C**) | Leitura de `LICENSE.txt` e `Source/astcenc.h` (`Copyright 2011-2026 Arm Limited`) |
| **ANGLE** (`libEGL.dll`, `libGLESv2.dll`) | A compilar na G13.3b (**ND**) | Será compilado do fonte `chromium.googlesource.com/angle/angle` (decisão G13.3 opção A) | **Sim** (`angle/*.dll`) | `BSD-3-Clause` + deps de `third_party/` (**C** base / **ND** deps exatas até compilar) | Páginas públicas do ANGLE (`LICENSE` e arquitetura D3D11) |
| **LLVM / libc++ / libc++abi / libunwind** | `llvm-mingw-20250613-ucrt-x86_64` | Ligado estaticamente (`-static`) no `.exe` | **Sim** (trechos no `.exe`) | `Apache-2.0 WITH LLVM-exception` (**C**) | Leitura de `E:\downloads\llvm-mingw-20250613-ucrt-x86_64\LICENSE.TXT` |
| **MinGW-w64 / winpthreads** | `llvm-mingw-20250613-ucrt-x86_64` | `libmingw32.a`, `libmingwex.a`, `libwinpthread.a` (`-static`) | **Sim** (trechos no `.exe`) | `ZPL-2.1 AND MIT` (**I** via doc pública; texto local **ND**) | Listagem de `.a` em `x86_64-w64-mingw32\lib` + busca pública |
| **`d3dcompiler_47.dll`** | Sistema (Win 10/11) | `C:\Windows\System32\d3dcompiler_47.dll` | **Não** | Proprietária Microsoft | G13.3 Passo 4 (confirmado que não precisa embarcar) |
| **ReShade** (`dxgi.dll`) | `6.8.0` (só guia G14) | Não está no código nem no build | **Não** | `BSD-3-Clause` (**I**) | Relatório `G14_0` (usuário instala por conta própria) |
| **Python 3** (stdlib) | Sistema | `tools/gen_gl.py`, `tools/nm_shader_patch.py` | **Não** | `PSF-2.0` (**I**) | Uso apenas em scripts auxiliares |
| **Arquivos do jogo** (`liborigingame.so`, APKs, OBBs) | `1.04.10` | Fornecidos pelo usuário em `PUT GAME FILES HERE/` | **NUNCA** | Proprietária (Foursaken Media) | Regra do projeto; nunca distribuir |

- **Problema do `.gitignore` do `astc-encoder` (C):** o arquivo `host/dependencies/astc-encoder-5.4.0/.gitignore` linha 38 contém `/*.txt`, o que esconde `LICENSE.txt` no git. Para não violar a Apache-2.0 ao publicar o repositório:
  1. Se usar repositório novo limpo (opção A da G13.1), copiar apenas `Source/` + `LICENSE.txt` (sem o `.gitignore` interno) para `loader-spike/third_party/astc-encoder/`, **ou** baixar na etapa de build;
  2. Se mantiver o submódulo/pasta completa, adicionar `!host/dependencies/astc-encoder-5.4.0/LICENSE.txt` ou usar `git add -f` (e incluir o texto completo em `THIRD_PARTY_NOTICES.md`, já feito).

## 2. Obrigações por licença (Passo 2)

| Componente | O que a licença exige na distribuição (**C** / **I**) | Onde deve aparecer |
|---|---|---|
| **miniaudio** | `Unlicense` (domínio público) ou `MIT-0`: não exige atribuição obrigatória no binário, mas manter `include/miniaudio.LICENSE.txt` e citar em `THIRD_PARTY_NOTICES.md` é boa prática (**C**). | `THIRD_PARTY_NOTICES.md` e `include/miniaudio.LICENSE.txt` |
| **astc-encoder (`Apache-2.0`)** | Seção 4(a): fornecer cópia da licença Apache-2.0; 4(b): marcar arquivos modificados (não modificamos nenhum, **C**); 4(c): manter avisos de copyright/patente; 4(d): reproduzir `NOTICE` se houver (**não há `NOTICE`** na pasta local, **C**). | `THIRD_PARTY_NOTICES.md` junto ao `.exe` e ao código-fonte |
| **ANGLE (`BSD-3-Clause`)** | Reproduzir o copyright (`Copyright 2018 The ANGLE Project Authors` e contribuidores), a lista de 3 condições e a isenção de garantia em documentação/materiais do pacote binário; não usar nomes dos autores/Google para endosso (**C**). As dependências de `third_party/` que entram nas DLLs D3D11 (ex.: parser/utilitários) têm `README.chromium` próprios: **ND** a lista exata até compilar o checkout na G13.3b (preencher a partir do build gerado). | `THIRD_PARTY_NOTICES.md` (e opcionalmente `angle/LICENSE.txt`) |
| **LLVM / libc++ (`Apache-2.0 WITH LLVM-exception`)** | A exceção LLVM **dispensa** cumprir as seções 4(a), 4(b) e 4(d) para trechos embutidos em objeto ao compilar nosso código (**C**, lido em `LICENSE.TXT:208-213`). Incluído mesmo assim em `THIRD_PARTY_NOTICES.md`. | `THIRD_PARTY_NOTICES.md` |
| **MinGW-w64 / winpthreads (`ZPL-2.1 AND MIT`)** | Permite ligação estática sem copyleft, exigindo reproduzir o aviso de copyright e texto da ZPL 2.1 / MIT em distribuição binária (**I**). Como o pacote `llvm-mingw` local não traz arquivo separado do MinGW-w64, o texto exato ficou marcado `ND, preencher`. | `THIRD_PARTY_NOTICES.md` |
| **`d3dcompiler_47.dll`** | Não é embarcada no pacote (vem do Windows 10/11); sem obrigação de redistribuição (**C**). | Documentado em `THIRD_PARTY_NOTICES.md` |
| **Arquivos do jogo** | Proibido distribuir APKs, OBBs ou `.so`; usuário fornece sua cópia v1.04.10. | `THIRD_PARTY_NOTICES.md` e `README` |

## 3. Documentos criados (Passo 3)

- [THIRD_PARTY_NOTICES.md](file:///E:/noblemen_pc_research/loader-spike/THIRD_PARTY_NOTICES.md): contém a regra sobre o jogo original, o **rascunho de aviso legal** em português e inglês (marcado claramente como rascunho sem aconselhamento jurídico), e uma seção por componente com os textos exatos lidos nos arquivos locais (`miniaudio.LICENSE.txt`, `astc-encoder` `LICENSE.txt`, `llvm-mingw` `LICENSE.TXT`) e campos `ND, preencher` para o ANGLE compilado (G13.3b) e o texto literal do MinGW-w64/winpthreads.
- Nenhum arquivo `LICENSE` foi criado para o código do projeto.

## 4. Opções de licença para o código do projeto (Passo 4 — só opções, sem escolher)

| Opção | Compatibilidade com Passo 1 | O que permite | Impacto para autores de mods |
|---|---|---|---|
| **A. MIT** *(permissiva simples)* | Compatível com `BSD-3`, `Apache-2.0`, `MIT-0`/`Unlicense` e `ZPL-2.1` (**C**) | Uso, modificação e redistribuição livre (inclusive fechada), exigindo só manter copyright e texto MIT | Máxima liberdade: mods DLL (`noblemen_mod.h`) ou packs podem usar qualquer licença |
| **B. BSD-3-Clause** *(permissiva, igual ao ANGLE)* | Compatível com todos os componentes (**C**) | Igual à MIT + cláusula explícita proibindo usar nome dos autores para endosso | Igual à MIT, com proteção extra contra endosso |
| **C. Apache-2.0** *(permissiva com patente)* | Compatível com todos os componentes (**C**) | Uso e modificação livres + concessão expressa de licença de patente e registro de alterações | Boa proteção jurídica; exige que redistribuições mantenham `LICENSE` e eventual `NOTICE` |
| **D. GPL-3.0** *(copyleft forte)* | Compatível com `Apache-2.0`, `BSD-3`, `MIT-0`, `ZPL-2.1` e `Apache-2.0 WITH LLVM-exception` (**C**; **I** atenção para não misturar dependências incompatíveis no futuro) | Qualquer modificação redistribuída no carregador precisa ter código-fonte aberto sob GPL-3.0 | Mods que **só** usam `patch.obb` virtual (G14.1, assets/dados) não são afetados; mods **DLL** que se ligam ao cabeçalho/processo podem gerar dúvida de obra derivada se distribuídos juntos |
| **E. Todos os direitos reservados (código fechado / só leitura)** | Compatível para uso interno/binário desde que cumpra os avisos de terceiros (`THIRD_PARTY_NOTICES.md`) (**I**) | Ninguém pode modificar ou redistribuir o código do loader sem permissão | Mods v2 sem DLL continuam possíveis via `PUT GAME FILES HERE`/manifesto; contribuições externas ficam bloqueadas |

## 5. Integridade

- `238/238` protegidos e `28/28` do `kroma-studio`: verificação rodada abaixo após criação dos documentos (**C**).
- `E:\noble_portable` continua ausente (**C**). Nenhum código alterado, nenhuma build nova criada, nenhum jogo aberto, nenhum binário baixado, sem commit/push/upload.

## 6. Decisões que dependem do usuário

1. **Qual licença escolher** para o código do carregador (A: MIT, B: BSD-3, C: Apache-2.0, D: GPL-3.0 ou E: Todos os direitos reservados)?
2. **Aprova o rascunho de aviso legal** em português e inglês no `THIRD_PARTY_NOTICES.md`?
3. **Autoriza iniciar a G13.3b** (compilação do ANGLE do fonte para preencher a seção `ND` do `THIRD_PARTY_NOTICES.md`) ou a **G13.5**?
