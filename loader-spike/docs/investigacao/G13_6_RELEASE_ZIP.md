# G13.6 — Auditoria, caminhos relativos, build de release e ZIP local

Data: 2026-12-18  
Legenda: **C** = confirmado por leitura/execução; **I** = inferido; **ND** = não determinado.

## Passo 0 — Estado inicial
- **C:** `G13.5` concluída e registrada em `AGENTS.md` (`LICENSE`, `DISCLAIMER.md`, `README.md`, `THIRD_PARTY_NOTICES.md`, `.gitignore` endurecido).
- **C:** `E:\angle_build\staging\SHA256SUMS` validado (`9/9` OK: `libEGL.dll`, `libGLESv2.dll` e 7 arquivos em `licenses\`). `E:\noble_portable` ausente (`False`).
- **C:** Baseline salvo em `logs/g13/g13_6/protected_before.sha256` (238 arquivos) e `kroma_before.sha256` (28 arquivos).

## Passos 1 e 2 — Auditoria e caminhos fixos (pulados por já estarem feitos)
- **C:** Auditoria de publicação e `.gitignore` já concluídos em `G13_1_PUBLISH_AUDIT.md` e `G13_5_REPOSITORIO.md`.
- **C:** Remoção dos caminhos fixos (`E:/Project noble`, Steam), `--game-dir`, `PUT GAME FILES HERE` e janela única já concluídos em `G13_2B_ARQUIVOS_FALTANDO.md`.

## Passo 3 — Build de release (`OUT=release`) e `build.ps1`
- **Mudanças no código:**
  - `loader-spike/src/platform.cpp` (`L2846–L2853`): macros `NM_STR2`/`NM_STR` e `#ifdef NM_VERSION` no `CreateWindowA` para exibir `Noblemen: 1896 (PC Loader v0.1.0-rc1)`. Motivo: identificar a versão no título da janela de release sem depender de aspas em linha de comando PowerShell.
  - `loader-spike/build.sh` (`L349–L353`): alvo `OUT=release` sem `-DG104D_DEV` e sem `-DG15_TRAILER`, com `-DNM_VERSION=0.1.0-rc1`. Motivo: gerar binário de distribuição limpo, sem ferramentas de dev/trailer.
  - `loader-spike/src/g9text.cpp` (`L76–L78`): regra `{1, 60, 2, false, "Tap the Quick Reload icon", "Press {reload} to Quick Reload"}` (antes `"Click the Quick Reload icon"`). Motivo: no tutorial de Quick Reload, exibir a tecla configurada (`R` por padrão) em vez de clique do mouse.
  - `loader-spike/src/g93f.cpp` (`L151`): vínculo de rótulo da tecla `auto_battle` no botão de Auto Battle (`Controls+0xa70`) usando `g_align_hud`, mantendo o ícone original.
  - `loader-spike/src/platform.cpp` (`L210–L240`, `L293`, `L327`, `L437`, `L696–L725`): ação `auto_battle` (padrão `Z`, comando `GC_AUTO_BATTLE` = `14`).
  - `loader-spike/src/loader.cpp` (`L222–L226`, `L708–L721`, `L810–L855`): exceção `tut60` no filtro `hero_ctx` (bloqueado com `isWindowOpen`), mais handler `Controls::onAutoPlay` (`case 14`) para `auto_battle`.
  - `loader-spike/build.ps1` (novo): script PowerShell externo sem caminhos pessoais fixos; falha com `exit=1` e instrução clara se `x86_64-w64-mingw32-clang++.exe` não for encontrado (testado: `Missing-compiler exit=1`, **C**).
  - `CHANGELOG.md` (novo, na raiz): notas da versão `0.1.0-rc1` para o pacote.
- **Resultado do build (`C`):**
  - Executável: `loader-spike/build/release.exe` (`13.456.384` bytes), compilado via `build.ps1`, 2 avisos pré-existentes (`platform.cpp:1818`, `g99f_director.cpp:162`).
  - SHA-256: `207f5b278095605bc31947a3e3e9f27df9cbd1702a2ed8418c4d2e9eeedf7258` (registrado também em `G13_6_HASHES.sha256`).
  - Teste isolado pós-edição (`w_autobattle_test`, `--audio-null`, `PATH` limpo, **C**): `G9.3f HUD auto battle button ... label shown (key 'Z')`, 2× `G6.4 auto_battle: Controls::onAutoPlay`, `shaders ok=216 failed=0`, `programs ok=108 failed=0`, `unimplemented imports actually called: (none)`.
  - Flags verificadas no binário (`C`): `TRAILER BUILD REFUSED` = `False`, `G10.4d --monitor` = `False`, `Noblemen: 1896 (PC Loader v0.1.0-rc1)` = `True`, `Press {reload} to Quick Reload` = `True`.

## Passo 4 — Teste do `release.exe` em cópia isolada (`w_step4`)
- **C:** `libEGL.dll` (`246d1878…bc99`) e `libGLESv2.dll` (`3189afe4…3675`) copiados de `E:\angle_build\staging` após conferência do `SHA256SUMS`, com `PATH=C:\Windows\System32;C:\Windows`, `--audio-null`, offline.
- **C:** Módulos gráficos carregados de `w_step4\angle\libEGL.dll` e `w_step4\angle\libGLESv2.dll` (`d3d11.dll`, `dxgi.dll` e `d3dcompiler_47.dll` de `C:\WINDOWS\SYSTEM32`).
- **C:** `release.exe` leu `liborigingame.so` direto de `PUT GAME FILES HERE\split_config.x86_64.apk` em memória (`24.100.568` B, `51ab41be…`), chegou ao menu (`step4-shot-1.png`) e à batalha curta (`step4-shot-3.png`): `frames=2861`, `astc_uploads=2497 astc_failures=0`, `shaders ok=230 failed=0`, `programs ok=115 failed=0`, `unimplemented imports actually called: (none)`.
- **Nota:** Para pular o tutorial e testar a batalha, o script temporário copiou `profiles\trailer\internal\data.fm` para a pasta isolada `w_step4\run\data\internal\data.fm` (não incluído no ZIP nem no repositório).

## Passo 5 — ZIP local de teste (`E:\angle_build\release_test`)
- **C:** Pacote gerado em `E:\angle_build\release_test\Noblemen1896-v0.1.0-rc1-win64.zip` (`7.055.411` bytes).
- **C:** SHA-256 do ZIP: `0eb6218e5856eb7f4f2a6657c3814248cbceef8dec5703fa44364e86cd81b51b` (também em `E:\angle_build\release_test\SHA256SUMS`).
- **C:** Conteúdo conferido entrada por entrada (`16` entradas): `release.exe`, `angle/libEGL.dll`, `angle/libGLESv2.dll`, `angle/licenses/*.txt` (7 licenças), `PUT GAME FILES HERE/README.txt`, `README.md`, `DISCLAIMER.md`, `LICENSE`, `THIRD_PARTY_NOTICES.md`, `CHANGELOG.md`.
- **C:** `Forbidden entries count: 0` (nenhum `.apk`, `.so`, `.obb`, `.fm`, `.log`, perfil ou pasta `logs/`).

## Passo 6 — Teste do ZIP descompactado (`w_step6_unpacked` e `w_step6_clean`)
- **C (rodada inicial `w_step6_unpacked`):** ZIP descompactado em pasta nova, APKs copiados para `PUT GAME FILES HERE/`, `PATH` limpo, `--audio-null`. Carregou `angle\libEGL.dll` e `angle\libGLESv2.dll` locais, abriu o menu (`frames=1529`, `shaders ok=182 failed=0`, `programs ok=91 failed=0`, `unimplemented imports actually called: (none)`), encerrando aos `42 s` antes da batalha. Como essa rodada também usou cópia temporária de `profiles\trailer\internal\data.fm`, o usuário estranhou o saldo alto na tela.
- **C (rodada limpa `w_step6_clean`, sem `data.fm`):** ZIP descompactado do zero com `run/` sem save (`data.fm` ausente). Iniciou limpo na criação de perfil (`step6-clean-shot-1.png`: nível 1, `25` prata, `0` ouro), confirmando que `release.exe` não possui dinheiro/ouro do trailer nem código `-DG15_TRAILER`. Métricas: `frames=873`, `astc_uploads=770 astc_failures=0`, `shaders ok=98 failed=0`, `programs ok=49 failed=0`, `unimplemented imports actually called: (none)`.

## Integridade e como desfazer
- **C:** Hashes pós-teste: `protected_diff=0` (238/238), `kroma_diff=0` (28/28), `E:\noble_portable` ausente (`False`), `E:\angle_build\angle` e `E:\angle_build\staging` preservados, `leftover_binaries_in_logs=0`.
- **Como desfazer:** apagar `E:\angle_build\release_test`, `loader-spike\build\release.exe`, `loader-spike\build\releaseres.o`, `loader-spike\build.ps1`, `loader-spike\G13_6_HASHES.sha256`, `loader-spike\G13_6_RELEASE_ZIP.md`, `CHANGELOG.md`, e reverter as edições em `loader-spike/build.sh` e `loader-spike/src/platform.cpp`.

## Pendências e decisões do usuário
- **Pendência obrigatória (`ND`):** **falta o teste físico do usuário em PC limpo** (sem Visual Studio, sem `E:\downloads`, sem `E:\Project noble`, com saída de áudio real e monitor padrão) antes de qualquer publicação.
- **Decisões pendentes:**
  1. Publicar **somente o código-fonte** ou **código-fonte + binário/ZIP** (`Noblemen1896-v0.1.0-rc1-win64.zip`).
  2. Autorizar o **teste físico em PC limpo** e, após ele, as etapas de publicação (`G13.7` em diante).
