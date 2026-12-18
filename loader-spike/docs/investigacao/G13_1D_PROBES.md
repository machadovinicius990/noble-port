# G13.1d — Sondas de incógnitas da publicação (somente leitura)

Data: 2026-12-16. Só leitura: APKs abertos em modo leitura (`ZipFile.OpenRead`), hashes calculados em memória, **nada extraído para disco** (por isso nenhuma pasta temporária foi criada). Rede: só busca de páginas públicas de licença/documentação, **nenhum binário baixado**. Sem build, jogo, commit, push, upload ou `git add/rm`. `E:\noble_portable` continua ausente. Rótulos: **C** confirmado, **I** inferido, **ND** não determinado.

## 1. O `.so` dentro do APK

| Item | Valor |
|---|---|
| Caminho interno (C) | `split_config.x86_64.apk` → `lib/x86_64/liborigingame.so` |
| Tamanho (C) | 24.100.568 bytes, **armazenado sem compressão** (comprimido = descomprimido) |
| SHA-256 (C) | `51ab41be2d13d4381cc3684c755147c31165f8e998400b300dfea8e04c1bd43b` |
| `.so` solto `E:\Project noble\analysys\x86_64\liborigingame.so` (C) | 24.100.568 bytes, **hash idêntico** |
| APK `split_config.x86_64.apk` (C) | 23,0 MB, SHA-256 `7cba61c9…28be` |
| Outros `.so` (C) | `lib/arm64-v8a` (22.817.888 B; no `split_config.arm64_v8a.apk`, em `E:\Project noble\lib\arm64-v8a`, `\analysys\` e na cópia do repositório `host/tests/arsenal-2026-10-28/research/`). O loader usa só o **x86_64** |

**O loader poderia extraí-lo sozinho?**
- **C** Sim: o arquivo é armazenado (método *stored*), então basta localizar a entrada no ZIP e ler os bytes. Nem precisa gravar em disco: o loader já copia o `.so` para memória e o remenda lá (`loader.cpp:1534`, `fopen(lib)`; a correção de `g111d` recebe o caminho).
- **Código que já lê APKs:** `shims.cpp:530-586` (`vobb_register`, leitura de um intervalo de bytes do APK) e `g141_assets.cpp:141-190` (`open_obb`, `rd`, `data_at`: lê o ZIP do OBB **dentro** do APK, com CRC32).
- **Limite (C):** nada hoje lê o **diretório central do APK** para achar uma entrada por nome. Os dois OBBs são encontrados por **deslocamento fixo** (`444`) e **tamanho fixo** (`567171878`, `35378`) em `loader.cpp:1589-1590`. Para o `.so` seria preciso um leitor de ZIP novo (pequeno; **I**: o `g141` já tem o formato de cabeçalho local).
- **Consequência (I):** o usuário forneceria só os 3 APKs (`split_config.x86_64`, `split_assets_main…`, `split_assets_patch…`) e não o `.so`. Menos arquivos a explicar e a esconder, mas continua sendo arquivo de terceiros fornecido por ele.

## 2. APKs: nomes, obrigatoriedade, versão

| APK (C) | Bytes | SHA-256 (início) | Conteúdo | Loader |
|---|---|---|---|---|
| `split_assets_main.config.astc.apk` | 567.185.823 (541 MB) | `da065e15…0c1a` | `assets/pack/main.obb` (567.171.878 B, a partir do byte 444) | **obrigatório** |
| `split_assets_patch.config.astc.apk` | ~36 KB | `142ae2b6…` | `assets/pack/patch.obb` (35.378 B) | **obrigatório** |
| `split_config.x86_64.apk` | 24,1 MB | `7cba61c9…` | `lib/x86_64/liborigingame.so` | só como fonte do `.so` (hoje o `.so` é pedido solto) |
| `split_config.arm64_v8a.apk` / `armeabi_v7a` / `x86` | 21,8 / 13,8 / 19,6 MB | — | `.so` de outras arquiteturas | **não usado** |
| `split_assets_main.apk`, `split_assets_patch.apk` | ~0 | — | só manifesto | não usado |
| `base.apk` | 11,1 MB | `b8e655b5…` | código Java, manifesto (36.756 B) | **não lido em execução**; só estudado |

- **C** Escolha hoje (`loader.cpp:1587-1588`): `assets/<nome>` se existir, senão `E:/Project noble/<nome>`; o nome é fixo. Mesmo para o `.so` (`assets/liborigingame.so`).
- **C** Versão do jogo no projeto: **Noblemen: 1896 1.04.10**, `versioncode 104100`, pacote `com.foursakenmedia.noblemen` (do `info.json` do pacote APKM e do manifesto do `base.apk`; publicado em 2022-11-15). As variantes "(universal) (nodpi) (Android 5.0+)".
- **C** O loader **não verifica a versão, o hash nem o tamanho** dos APKs: confia em `444 / 567171878 / 35378`. O `main.obb` de uma versão diferente (ou um APK reempacotado) mudaria o deslocamento e o jogo leria lixo. A única verificação de integridade existente é o CRC32 por arquivo dentro do OBB (`g141_assets.cpp:189`) e o `canary count == 12618` do `.so` (`loader.cpp:1651`, retorno 5).
- **ND** Se outras versões do jogo (1.04.x anteriores, loja diferente) usam outros nomes ou tamanhos; só existe esta cópia.
- **C** O `.so` tem 12.618 pontos reescritos por canário: um `.so` de outra versão provavelmente faz o loader parar (retorno 5), não corromper.

## 3. Relatórios `G*.md` e `AGENTS.md`: conteúdo derivado do jogo

Varredura por padrão (não copiei nenhum trecho). Total: 151 arquivos `.md` (`AGENTS.md` + 150 em `loader-spike/`).

| Tipo de conteúdo | Arquivos com ocorrência (C) |
|---|---|
| Endereços/offsets do `.so` (`0x` de 5 a 8 dígitos) | **109 de 151** |
| Nomes de símbolos C++ do jogo (`Classe::método`) | **120 de 151** |
| Nomes internos de assets (`.fmb2`, `.ktx`, `.vsh`, `.xml`, `.csv`) | **19 de 151** |
| Instruções de montagem / trechos de código desmontado | **0** |
| Nenhum dos três | 29 |

Mais densos em endereços/símbolos: `AGENTS.md` (118 endereços, 288 símbolos, 85 nomes de asset), `G11_0_TACTICAL_MODE_STUDY.md`, `NATIVE_INPUT_STUDY.md`, `G9_DECISIONS.md`, `G12_0_CAMPAIGN_SURVEY.md`, `G10_2_AUDIO_SURVEY.md`, `G11_1C_TACTICAL_LEAK_DIAG.md`, `G7_10_GHIDRA_READING.md`, `G6_3_PC_COMMANDS_SPEC.md`, `G9_9L_REWIND_STUDY.md`, `G9_4_SURVEY.md`.

- **I** Endereços e nomes de funções são **fatos sobre um binário de terceiros**, mas não são o código dele. É o conteúdo típico de documentação de interoperabilidade/modificação; **ND** o enquadramento jurídico (decisão do usuário/advogado).
- **I** Os `G9_3C_TEXT_TABLE.md`, `G9_6D_STEP3A_*` (protótipo/texturas) e `G14_0` (formatos) podem ter **tabelas de textos, tamanhos e formatos** do jogo; **ND** não os abri (só contei padrões).
- **C** Nenhum relatório contém hashes SHA-256 completos do `.so`/APK em linha cheia de 64 hex nos arquivos G14_0 e G10_2 (0 ocorrências); os relatórios usam início do hash (`51ab41be…`).
- **Recomendação de escopo (I):** publicar relatórios como "documentação de pesquisa" exige revisão; a alternativa conservadora é publicar só os relatórios de usuário (`README`, G10, G14) e manter `AGENTS.md` e os estudos de engenharia reversa fora.

## 4. ANGLE

- **C** Pacote atual: o do **Steam/CEF** em `C:\Program Files (x86)\Steam\bin\cef\cef.win64`. `libGLESv2.dll`: "ANGLE libGLESv2 Dynamic Link Library", **2.1.23105, git `5d4df51d1d7d`** (sem empresa nem arquivo de licença na pasta).
- **C** O loader carrega **só** `libEGL.dll` e `libGLESv2.dll` (`platform.cpp:2673-2677`; se faltar um, `platform_init` retorna falso → saída 6). Nenhum `LoadLibrary` de `d3dcompiler`, `dxcompiler`, `dxil`, `vulkan` ou `vk_swiftshader` no código (busca sem resultados).
- **C** A `libGLESv2.dll` contém referências de texto a `d3dcompiler_43/46/47.dll`, `dxgi.dll`, `vulkan-1.dll` (ANGLE as carrega sozinho).
- **C** Evidência de pacote mínimo: nos testes da G14.0 (`cwd-R2/angle/`) rodou com **`libEGL.dll` + `libGLESv2.dll` + `d3dcompiler_47.dll`** (+ `dxgi.dll` do ReShade), **sem** `dxcompiler`/`dxil`/`vulkan`/`swiftshader`.
- **I** O `dxcompiler.dll`/`dxil.dll` não são necessários (só o caminho Vulkan/DXC do ANGLE moderno; o loader usa D3D11 pelo padrão do ANGLE).
- **ND** Se funciona **sem** `d3dcompiler_47.dll` na pasta `angle/`: **I** sim em Windows 10/11, pois o ANGLE tenta carregá-la do sistema; **não testado** (exigiria rodar).
- **Licença (páginas públicas lidas):** ANGLE é **BSD-3-Clause** (arquivo `LICENSE`, "Copyright The ANGLE Project Authors"); redistribuição em binário exige reproduzir o aviso. Pode haver componentes de terceiros sob outras licenças compatíveis em `README.chromium`. **C**.
- **Builds oficiais:** o projeto ANGLE **não publica binários avulsos** (**C**, via documentação); os binários oficiais vêm embutidos em Chrome/Chromium/Edge (e no CEF do Steam). Para ter um pacote próprio é preciso **compilar do código-fonte** (GN + Ninja) ou **extrair do navegador instalado**. **ND** a licença de redistribuir a cópia do Steam (o arquivo de licença do Steam/CEF não está ao lado).
- **I** Opção de baixo risco: o usuário **copia `libEGL.dll`/`libGLESv2.dll` do próprio Chrome ou Edge** (ou do Steam) para `angle/`; o projeto não redistribui. **ND** se as DLLs do Chrome atual (versão bem mais nova) funcionam com o loader: só testando.

## 5. `d3dcompiler_47.dll`

- **C** (documentação pública resumida) O arquivo faz parte do **Windows 10 e 11** (`System32`/`SysWOW64`); no Windows 7 só chega por atualização.
- **I** A Microsoft permite redistribuir a DLL como **implantação local do aplicativo** (a cópia vem do Windows SDK, em `Redist\D3D\<arq>`), nunca nas pastas do sistema. **ND** o texto exato da licença do SDK (não li a página de termos; a busca devolveu um resumo).
- **I** Como já existe no Windows alvo, **não é preciso redistribuir** `d3dcompiler_47.dll`; basta deixá-la de fora de `angle/`.

## 6. astc-encoder

- **C** Pacote local: `host/dependencies/astc-encoder-5.4.0/`, `LICENSE.txt` = Apache License 2.0; cabeçalhos `SPDX-License-Identifier: Apache-2.0`, "Copyright 2011-2026 Arm Limited". Páginas públicas confirmam: repositório `ARM-software/astc-encoder`, **Apache-2.0**, versão 5.4.0 existe (cabeçalho `astcenc.h` compatível com C, suporte RISC-V).
- **C** O `LICENSE.txt` é escondido **pelo `.gitignore` interno** do pacote: `host/dependencies/astc-encoder-5.4.0/.gitignore:38: /*.txt` (também esconde `CMakeLists.txt`); `Docs/*.md` por `…/.gitignore:23: build*`. O `.gitignore` raiz do projeto **não** é o culpado. `Source/astcenc.h` não é ignorado.
- **Zip local:** `astc-encoder-5.4.0.zip`, 36.081.978 B, SHA-256 `036f35f41c179ecf0048c64551cba0fdd34d0f608cfbce8ee99c0a7c9c428fff`.
- **ND** Comparação com o oficial: a busca pública não trouxe um hash do arquivo de release; **não comparei**. (Um `.zip` de 36 MB provavelmente é o fonte completo com imagens de teste, não o *release* enxuto; **I**.)

## 7. `git-filter-repo`

**C** Não está instalado (`Get-Command git-filter-repo` vazio, `git filter-repo --version` falha). `git 2.56.0.windows.2` e `py` existem; `pip list` não lista `git-filter-repo`. Para a opção B da G13.1 seria preciso instalá-lo (não feito).

## 8. O que o loader faz hoje quando faltam arquivos

| Falta | Comportamento (C) | Saída |
|---|---|---|
| `assets/liborigingame.so` (e o recuo `E:/Project noble/...` ausente) | `fopen` falha → grava `cannot open library` no `logs/run.log` | **retorno 2**, **sem janela**; |
| `.so` inválido (não ELF64 x86-64) | `not an ELF64 x86-64 file` | retorno 2 |
| `PT_TLS` / falha de alocação | log | retorno 3 |
| relocações desconhecidas | log | retorno 4 |
| `canary count differs` (`.so` de outra versão) | log, para para não reescrever bytes errados | retorno 5 |
| `angle/libEGL.dll` **e** pasta do Steam ausentes | `ANGLE from …: libEGL FAILED` → `platform init failed` | **retorno 6**, sem janela |
| APK ausente | o loader **não verifica** na partida; `shims.cpp:583` só registra `cannot open APK` quando o jogo tenta ler o OBB | o jogo falha **depois** (`errno=2`), **ND** o efeito visível (pode travar ou fechar); a janela de erro `fatal_notice` só cobre **falhas em execução** (exceção/queda), com texto em português e o caminho do log |
| APK de outra versão | **sem aviso**, lê deslocamento errado | **ND** (comportamento indefinido) |

- **C** Só há **uma** janela de erro (`loader.cpp:56-69`, `fatal_notice`): "O jogo parou por um erro (…, código 0x…) … detalhes no log … `logs/run.log`".
- **C** A pasta `logs/` é a **relativa ao diretório atual**; o log da execução anterior vira `.prev.log` na abertura seguinte.
- **C** Recuo: `E:/Project noble/...` (máquina do desenvolvedor) e a pasta do Steam; numa máquina alheia esses recuos falham em silêncio e o programa sai com 2 ou 6.
- **Base para a G13.2 (I):**
  1. Verificar antes de abrir a janela: pasta, `.so` (ou APK x86_64), os dois APKs, tamanho e hash dos três e `angle/libEGL.dll`/`libGLESv2.dll`.
  2. Mostrar **uma** janela única "faltam arquivos: …" com os caminhos esperados e o nome de pasta (**ND** o nome exato; o pedido fala em `PUT GAME FILES HERE`), em vez do retorno 2/6 mudo.
  3. Checar versão pelo `versioncode`/tamanho do `main.obb` e recusar com mensagem se for diferente de 1.04.10, em vez de ler lixo.
  4. Remover os recuos para `E:/Project noble` e Steam.
  5. Criar a pasta vazia com um `LEIA-ME.txt` na primeira execução é uma escrita em disco: **ND** se o usuário aprova (a regra atual diz que `run/window.ini` só é criado quando há algo a salvar).

## 9. Resumo das incógnitas

| Incógnita | Resposta |
|---|---|
| O `.so` está no APK? | **Sim (C)**, idêntico por hash, armazenado sem compressão |
| O loader extrai sozinho? | **Não hoje**; **viável (I)** com um leitor de diretório ZIP pequeno |
| Versão do jogo | **1.04.10 (104100)**, sem verificação no loader (C) |
| Relatórios com dados derivados | 109/151 com endereços, 120/151 com símbolos, 19/151 com nomes de asset; 0 com assembly (C) |
| ANGLE mínimo | `libEGL` + `libGLESv2` (+ `d3dcompiler_47` do sistema) (C/I) |
| ANGLE: onde obter | Compilar do código-fonte ou copiar do Chrome/Edge/Steam; sem binário oficial avulso (C); licença BSD-3 (C) |
| `d3dcompiler_47` | Existe no Windows 10/11; não precisa redistribuir (I) |
| `LICENSE.txt` do astc | Escondido pelo `.gitignore` **interno** do pacote (C) |
| Hash do `.zip` do astc vs oficial | ND |
| `git-filter-repo` | Não instalado (C) |
| Falta de arquivos | Sem janela; retorno 2 ou 6; APK ausente sem aviso (C) |

## 10. Decisões pedidas

1. Aprova o loader ler o `.so` direto do `split_config.x86_64.apk` (menos 1 arquivo pedido ao usuário) na G13.2/G13.3?
2. Aprova a verificação da versão 1.04.10 (tamanho/hash) na partida?
3. ANGLE: o usuário fornece as DLLs do próprio Chrome, Edge ou Steam (recomendado, não redistribuímos)?
4. Os relatórios com endereços e símbolos entram na publicação ou só um conjunto reduzido?
5. Nome da pasta do jogo: `assets/` (atual) ou um nome visível como pedido (`PUT GAME FILES HERE`)?

*Nada foi alterado fora deste relatório e do registro no `AGENTS.md`. G13.2 a G13.6 não iniciadas. Parado aguardando decisão.*
