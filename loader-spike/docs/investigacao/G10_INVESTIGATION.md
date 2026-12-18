# G10 — Áudio e acabamento do Windows: investigação

Data: 06/12/2026. **Somente leitura.** Nenhum código alterado, nenhuma build, jogo não aberto, nenhuma entrada simulada.
Base: `build/g93f.exe` (`f023e242…71d7`) e o estado atual de `loader-spike/`. G9.1 e G9.2 não fazem parte desta tarefa.
Entregue para o aceite do usuário; nada decidido nem implementado.

**[C]** lido no código, no binário ou em log · **[I]** inferência · **[ND]** não determinado.
Endereços do ELF x86-64 (`51ab41be…d43b`); no Ghidra, some 0x100000.

## 0. O que li antes de agir

- `G9_DECISIONS.md`: plano G9 (D1–D4); G9.3 fechada em 06/12 com pendências (2/13, escurecimento da tela do nome e da
  fala, modo E, tradução em português, cartas AP/G.O.D.); G9.1 só com leitura (`G9_1_READING.md`), G9.2 não iniciada.
- `AGENTS.md`: entradas G2–G9.1 do `loader-spike` e as regras do projeto (sem commit/push; Ghidra permitido, mas não usado aqui).
- G7 (`G7_1`, `G7_1C`, `G7_3`, `G7_6`, `G7_7`, `G7_10`, `G7_11A`, `G7_12`, `G7_13`) e G6 (`G6_PLAYER_CONTROL`, `G6_2`, `G6_3`,
  `G6_5`, `G6_6B–D`, `G6_7`, `G6_9`): o que interessa à G10 está citado nas linhas da tabela.
- Fontes: `src/shims.cpp`, `src/platform.cpp`, `src/loader.cpp`, `src/mods.cpp`, `build.sh`.
- Logs existentes: o teste físico de hoje (`logs/meu-teste.log`, 485 s, 8 batalhas), `logs/teste-fisico.log` (01/12),
  `logs/g9/run-F1.log` e `run-F6.log`.
- Binário: símbolos dinâmicos e desmontagem de `SoundOpenSL::_platformCreate` (0xc42470), `createPlayer` (0xc410b0),
  `fillAvailableBuffers`/`fillAndQueueBuffers` (0xc414a0–0xc41680), destrutor (0xc41390) e as relocações da GOT
  0x16d9548–0x16d9568, com `llvm-nm`/`llvm-objdump`, só leitura. Saídas no scratchpad, fora do projeto.

**Por que não abri o jogo:** o silêncio vem da construção do carregador (o OpenSL é um stub que descarta tudo), e os
logs já existentes mostram o motor de som do jogo funcionando. Uma janela nova não acrescentaria evidência de áudio, e
os pontos de janela que pedem teste (redimensionar, minimizar, DPI) entram como "a testar" na proposta.

**Perfil real:** o `data.fm` real **não está em `001c6f96…`**. Ele passou para `a44c9b73…` e depois para `a7bd8063…`
durante o seu teste físico de hoje (`meu-teste.log`, PID 17120, fim às 13:43), antes desta tarefa. Esta tarefa só leu
uma **cópia** dele no scratchpad para ver as opções de som. Hash igual antes e depois desta tarefa.

## 1. Resumo

- **Não há som nenhum hoje.** O motor de som do jogo está inteiro e ativo: decodifica OGG, cria um *player* por som e
  alimenta buffers (2.150+ *players* criados em 485 s no seu teste). O carregador responde a tudo com um OpenSL ES
  "silencioso" que aceita e descarta os buffers. Falta só **a saída**: misturar os *players* e mandar para o Windows.
- Ligar o som é a parte grande e arriscada da G10: é um mixador novo, com thread própria chamando de volta o código do
  jogo. O resto do acabamento é pequeno, mas há **dois bloqueadores para rodar em outro PC**:
  1. sem `--seconds`, o carregador **fecha o jogo sozinho após 20 s**;
  2. os APKs estão em caminho fixo no código (`E:/Project noble/…`), sem argumento, e o ANGLE vem da pasta do Steam.
- Minimizar e perder o foco não avisam o jogo: ele continua rodando minimizado. Com som ligado, continuaria tocando.

## 2. Tabela

| Área | Estado hoje | Evidência | Problema | Risco | Proposta |
|---|---|---|---|---|---|
| **A1 Áudio: música, efeitos, voz, menus, batalha** | **Nada toca.** Nenhuma categoria. | `src/shims.cpp:753-819` "Silent OpenSL ES (G3): … buffers are accepted and dropped"; log `slCreateEngine -> silent engine (no audio output in the spike)` [C] | O jogo pede som o tempo todo e o carregador descarta | — | Mixador próprio (A2) |
| A1b Motor de som do jogo | **Ativo.** Threads `FM_SoundStream` e `FM_SoundFx`; um *player* novo por som tocado | `meu-teste.log`: 2.150+ objetos *player* em 485 s, picos de ~20/s em batalha (linhas 3662–186588); `run-F1`, `run-F6` iguais [C] | Os *players* nunca são liberados: `Destroy` do shim não faz nada (`sl_obj_destroy`) e o jogo chama `Destroy` no destrutor (0xc41390, `callq *0x30`) | baixo hoje; **médio** com som real (cada *player* vivo seria uma voz a misturar) | Liberar no `Destroy` |
| **A2 Como o áudio chega ao Windows** | Não chega. Caminho do jogo: OGG decodificado pelo próprio jogo (`ISoundLoader::oggRead` 0xc3e8f0) → `SoundOpenSL` → OpenSL ES (Android) | `_platformCreate` 0xc42470: `CreateAudioPlayer` (fonte em `ISoundData+0x138`, saída em `+0x158`), `Realize`, `GetInterface` de PLAY, VOLUME, PITCH e ANDROIDSIMPLEBUFFERQUEUE, depois `RegisterCallback(bufferqueuePlayerCallback)` (GOT 0x16d9568) [C] | O shim ignora o `RegisterCallback` (slot 3 da fila = `sl_ok`) e `GetState` responde sempre fila vazia. O jogo reabastece a fila pelo *callback*; sem ele, cada som só envia os primeiros buffers [C/I] | — | Substituir só a camada OpenSL do carregador: filas de buffers PCM por *player*, estado tocar/pausar/parar, volume (milibéis), mudo, *pitch* (por mil, 500–2000), chamada do *callback* ao consumir um buffer; mistura e saída por **WASAPI compartilhado** (ou waveOut, mais simples e com mais latência). Nenhuma função do jogo é trocada |
| A2b Formato PCM | Lido pelo jogo de cada arquivo | `SLDataFormat_PCM` em `ISoundData+0x138` [C]; taxa e canais por arquivo **[ND]** | Taxas diferentes por som exigem reamostragem; o *pitch* também | médio | O mixador lê o formato que o jogo passa e reamostra |
| A2c Saída de mixagem | Uma interface pedida à saída é recusada | log `OpenSL GetInterface(kind 1, unknown iid …) -> unsupported` [C] | Qual interface é: **[ND]** (provável reverberação de ambiente) | baixo | Manter recusada, como hoje |
| **A3 Volume e mudo do jogo** | Os valores chegam ao shim e são guardados, sem efeito | Perfil (cópia do real): `soundEnabled=1`, `musicEnabled=1`, `soundVolume=1.0`, `musicVolume=1.0` [C]; `SoundManager::globalSoundVolume`/`globalStreamVolume`, `updateGlobalVolume` (0xc3dee0); `sl_vol_set`/`sl_vol_setmute` só guardam [C] | Tela das opções (aba APP: som, música; G7.1) **nunca capturada**; se são chaves liga/desliga ou barras: **[ND]** | baixo | Aplicar volume e mudo de cada *player* no mixador. Com WASAPI compartilhado o jogo aparece sozinho no mixer do Windows |
| **A4 Foco, minimizar, voltar** | O jogo **não é avisado**: `onWindowFocusChanged` só no início e no fechamento; `onPause` só no fechamento. Minimizado, o jogo segue rodando | `src/loader.cpp:1067-1086`; `WM_SIZE` só solta o cursor (`platform.cpp:682`) [C]; janela minimizada nunca testada (pendente em G7.1C, G6.9, G7.3) [C] | Com som real, continuaria tocando minimizado e em segundo plano | **médio**: o que o jogo faz com `onPause`/perda de foco (pausa de batalha, gravação, *timers*) é **[ND]** | Opção curta: o mixador emudece ao minimizar (sem tocar no jogo). Opção fiel: chamar `SoundManager::pauseSoundManager`/`resumeSoundManager` (0xc3d3a0/0xc3d540), ou o `onMinimize`/`onMaximize` do próprio jogo (0xc37440/0xc37460) |
| **A5 Latência, estalos, sincronia, 60 FPS** | Sem som, nada a medir | — | Latência depende do tamanho dos buffers do jogo (**[ND]**) e do período do WASAPI; o *callback* precisa rodar fora da thread de render. Travada de 0,4–1 s no primeiro tiro (G7.1 E4) tem origem **[ND]**, o som é um dos candidatos | médio | Medir com PresentMon (60 FPS) antes e depois; teste de sessão longa |
| **B1 Título** | "Noblemen: 1896 - G3 loader spike (original x86-64 library)" | `platform.cpp:1118` [C] | Título de desenvolvimento | baixo | Trocar o texto |
| B1b Ícone | Nenhum (ícone padrão do Windows) | `llvm-readobj --coff-resources`: sem recursos [C] | Sem ícone nem manifesto | baixo | Recurso de ícone e manifesto no exe (`build.sh` + arquivo `.rc` novo). Fonte do ícone: o do jogo no APK é **protegido**: decisão sua |
| B1c Redimensionar e maximizar | Permitido (`WS_OVERLAPPEDWINDOW`). A superfície segue a janela ou o *back buffer* fixo é esticado (G7.7) | `platform.cpp:1117-1119`, `:720-731` [C] | Layout do HUD, mira e mapeamento do toque após redimensionar: **nunca testados** (G7.7 item 7). O jogo tem `Graphics::_updateScreenSizeAndProperties` (0xe881c0); quando é chamada: **[ND]** | médio | Testar primeiro; se quebrar, fixar o tamanho (sem borda de redimensionar) |
| B1d Tela cheia sem borda | Não existe. A tela cheia do jogo é vazia (`OSPlugin::changeFullScreenMode` 0xcc7190, G7.6) | G7.6 [C]; G7.7: 1920×1080 numa tela 1920×1080 fica fora da tela (janela começa em 60,60) [C] | O usuário não tem tela cheia | baixo a médio (Alt+Tab, `ClipCursor`, DPI) | Modo "janela sem borda do tamanho do monitor", alternado por tecla (Alt+Enter ou F11) e por `graphics.ini` |
| B1e Posição e tamanho salvos | Não salvos. Tamanho vem de `window_size` no `graphics.ini`, lido só ao abrir; posição fixa (60, 60) | `loader.cpp:749`, `platform.cpp:1118` [C] | Abre sempre no mesmo lugar | baixo | Gravar posição/tamanho no `graphics.ini` ao fechar |
| B1f DPI | Exe sem manifesto e sem `SetProcessDpiAware*` | busca em `src/` sem resultado; sem recursos [C] | Com escala do Windows acima de 100%, o Windows estica a imagem (borrada) e o tamanho real difere do pedido. Escala do seu monitor: **[ND]** | baixo a médio (coordenadas do mouse e do `ClipCursor`) | Declarar *per-monitor DPI aware* no manifesto e conferir mouse, `ClipCursor` e aviso do modo PC |
| B1g Vários monitores | Sempre no monitor principal, em (60, 60) | `platform.cpp:1118` [C] | Não lembra o monitor | baixo | Junto com B1e |
| **B2 Cursor** | Escondido e preso só com herói em 3ª pessoa, janela em foco e não minimizada; livre em menus, pausa, Alt+Tab, minimizar e fechar | G6.2 §22–25; `platform.cpp:395-425` [C] | Teste com mouse físico ainda pendente (G6.2); o clique que perdia o foco: depende do seu teste | baixo | Nada novo na G10; só reconferir com tela cheia e DPI |
| **B3 Fechar (X, Alt+F4)** | Fechamento ordenado: ciclo de saída do Android na thread de UI (G5) | `WM_CLOSE` → `PostQuitMessage` (`platform.cpp:708`); Alt+F4 passa ao `DefWindowProc` (`:700`); `loader.cpp:1078-1088`; G5: fechamento com código 0 [C] | Batalha interrompida no meio: **não testada** (G5). O jogo grava sozinho (`data.fm` atômico) | baixo | Testar fechar no meio de batalha e no mapa estratégico |
| B3b Esc | No modo PC, Esc = pausa do jogo (não fecha); no modo toque, Esc = voltar do Android | `controls.ini` `pause = ESC`; `platform.cpp:698` [C] | Nenhum | — | Manter |
| **B3c Limite de 20 s** | **Sem `--seconds`, o carregador fecha o jogo após 20 s** | `loader.cpp:1099` (`int seconds = 20`) e `:1293` (`if (now >= seconds) break;`) [C]; os roteiros passam `--seconds 1800` | Aberto por duplo clique, o jogo fecha sozinho | **alto para um pacote**, trivial de corrigir | Sem limite por padrão; `--seconds` só para testes |
| **B4 Erros e travamentos** | Travamento: o carregador escreve registradores e pilha no log e sai com 0xC0 (abort 0xC2, canário 0xC1). **A janela some sem mensagem** | `loader.cpp:124-148`, `shims.cpp:287-290` [C] | O usuário não sabe o que houve nem onde está o log | baixo | Caixa de mensagem curta com o caminho do log, depois de gravar o log |
| B4b Log | `logs/run.log`, recriado a cada abertura (`"wb"`), sem limite de tamanho | `shims.cpp:43`; `logs/run.log` 12 MB, `meu-teste.log` 191.844 linhas [C] | Cresce sem limite numa sessão longa; a abertura seguinte apaga o anterior | baixo | Nível de log menor por padrão (sem as linhas JNI/toque), manter o log anterior como `run.prev.log` |
| B4c Relatório do jogo | `run/data/internal/bug_report.txt` cresce com o login que falha a cada 7 s | arquivo de 71 KB [C] | Ruído, não erro | baixo | Some com a G9.1 (abertura rápida) [I] |
| **B5 Pastas e arquivos** | Tudo relativo à **pasta de trabalho**: `run/data/internal/` (perfil `data.fm`, `bootup_graphics_prefs.dat`, `bug_report.txt`), `run/data-mods/` (com mod ligado), `run/controls.ini`, `run/graphics.ini`, `run/mods.ini`, `run/mods/`, `logs/run.log`, `logs/shots/` (F12). Caminhos fixos: biblioteca (`--lib` troca), **APKs sem argumento**, ANGLE na pasta do Steam (`--angle-dir` troca) | `loader.cpp:1097-1108`, `:1196-1197`; `platform.cpp:48`, `:151`, `:1082` [C]. `controls.ini` e `graphics.ini` são criados com o padrão se faltarem; `mods.ini` ausente = sem mods [C] | Fora da pasta do projeto, só roda se a pasta de trabalho tiver `run/` e os APKs estiverem exatamente em `E:/Project noble/` | **alto para outro PC** | Caminhos relativos ao exe; arquivo de configuração com o caminho do APK do usuário; perfil e logs numa pasta do usuário (ex.: `%LOCALAPPDATA%\Noblemen`) ou ao lado do exe (decisão sua) |
| **B6 Empacotamento** | Exe estático, só depende de DLLs do Windows (`GDI32`, `USER32`, `WINMM`, `bcrypt`, `KERNEL32`) e do UCRT (já no Windows 10/11) | `llvm-objdump -p build/g93f.exe` [C] | Depende de: (a) ANGLE `libEGL.dll`, `libGLESv2.dll`, `d3dcompiler_47.dll`, hoje da pasta do Steam/CEF; (b) a biblioteca x86-64 do jogo; (c) os dois APKs de recursos | **alto** (o que pode ir junto) | **Pode ir:** exe, ícone, `.ini` padrão, DLLs do ANGLE de uma fonte própria (licença do ANGLE é BSD; a cópia do Steam/CEF: **[ND]**, não redistribuir). **Não pode ir:** `liborigingame.so`, APKs, `main.obb`/`patch.obb`, texturas, o seu perfil, logs. O pacote pediria ao usuário o próprio APK e extrairia a biblioteca para a pasta dele (como na G1) |
| C1 Resolução numérica | Já existe pelo carregador: `window_size` no `graphics.ini` (640×360 a 7680×4320) e `--size`; o jogo só tem os níveis baixo/médio/alto (G7) | `loader.cpp:735`, `:749` [C] | Só pelo arquivo, com reinício; sem menu | baixo | **G10**, junto com tela cheia (B1d) e salvar tamanho (B1e); menu no jogo seria etapa própria |
| C2 Interface de comandos por tecla (configurações e liberar conteúdo para teste) | Não existe no carregador; o jogo não tem console (nenhum símbolo `Console`/`Cheat`/`DebugMenu`) | `nm`: só `checkClockCheat` [C] | Precisa de caixa de texto própria, analisador de comandos e chamadas a funções do jogo (perfil, prata, níveis). "Liberar conteúdo" mexe no perfil e na progressão | **médio a alto** (perfil; compras com moeda do jogo; gravação no `data.fm`) | **Etapa própria** (G11 ou depois), atrás de opção desligada por padrão. Arquivos: `src/console.cpp` novo, `platform.cpp` (tecla e janela), `build.sh`. Pode reaproveitar a base de mods (G8) para os comandos |
| C3 Remapeamento dentro do jogo | `GameOptionsList::addInputActionsMenu` (0x10e1380) existe sem chamador (G6.3); hoje o remapeamento é só pelo `controls.ini` | G6.3 §176 [C] | O menu nativo usa `Profile::inputActions` (dados do perfil, vai para o `data.fm`), enquanto o carregador usa o `controls.ini`: duas fontes de verdade. Se o menu funciona nesta versão: **[ND]** | médio a alto | **Etapa própria** (G11). Primeiro leitura: chamar o menu numa cópia do perfil e ver se desenha e grava; depois decidir qual das duas fontes vale. Arquivos: `loader.cpp` ou `src/g11.cpp`, `platform.cpp`; volta o 2/166 do tutorial (decisão da G9.3d) |
| C4 Tradução em português | O jogo já tem a tabela `pt` (2.516 chaves `en`/`pt`); só os textos trocados para PC na G9.3 estão só em inglês | G9.3c [C] | Falta o texto `pt` dos ~24 itens trocados; escolher o idioma pelo `language` do perfil (hoje `-1`, automático) | baixo | **Cabe na G10** como etapa curta, ou numa G9.4. Arquivos: `src/g9text.cpp`, `src/g93f.cpp` (texto 2/76). Precisa da sua revisão da tabela `pt` antes |

## 3. O que não foi possível determinar

1. Taxa de amostragem e canais dos sons (vem de cada arquivo, em `ISoundData+0x138`).
2. Quantos buffers e de que tamanho o jogo enfileira por *player*, e portanto a latência mínima.
3. Qual interface da saída de mixagem o jogo pede e o shim recusa.
4. Se as opções de som e música da aba APP são chaves ou barras de volume (a tela nunca foi capturada).
5. O que o jogo faz ao receber `onPause`, `onResume` e `onWindowFocusChanged(0)` no meio da partida.
6. Se a travada de 0,4–1 s no primeiro tiro tem relação com o som.
7. Comportamento do HUD, da mira e do toque depois de redimensionar ou maximizar a janela.
8. Escala de DPI do seu monitor e efeito dela hoje.
9. Se o menu nativo `addInputActionsMenu` funciona nesta versão.
10. Licença de redistribuição das DLLs do ANGLE copiadas do Steam/CEF.
11. Fechar no meio de uma batalha: o que se perde.

## 4. Propostas de escopo para a G10

Todas em cópias do perfil (`logs/g10/run-copy-*`), builds novas preservando as anteriores, sem compra, anúncio, rede,
commit ou push. Cada parada é um aceite seu.

### Mínima: "abre em outro PC e tem som básico"

1. **G10.1 Acabamento sem risco:** sem limite de 20 s por padrão; título; caixa de mensagem no travamento com o
   caminho do log; log anterior preservado. Arquivos: `loader.cpp`, `platform.cpp`.
   *Parada 1:* abrir por duplo clique, jogar mais de 20 s, fechar pelo X e por Alt+F4.
2. **G10.2 Leitura antes do som:** formato PCM, buffers por *player* e *callback* lidos no binário (Ghidra só leitura),
   mais uma janela com registro passivo dos formatos. Sem código novo de áudio.
   *Parada 2:* relatório com o desenho do mixador.
3. **G10.3 Som:** mixador WASAPI no lugar do OpenSL silencioso (fila, *callback*, estado, volume, mudo, *pitch*,
   liberar no `Destroy`); emudecer ao minimizar. Arquivos: `shims.cpp` (camada OpenSL), `src/audio.cpp` novo,
   `build.sh` (`-lole32`, sem DLL nova).
   *Parada 3:* música no menu, efeitos e voz na batalha, opções de som e música do jogo, mixer do Windows,
   minimizar/voltar, combate de 120 s com PresentMon igual à G8.2.

### Média (recomendada): mínima + janela de PC

Etapas 1–3, mais:

4. **G10.4 Janela:** ícone e manifesto (DPI por monitor), tela cheia sem borda por tecla e por `graphics.ini`,
   posição/tamanho/monitor salvos, teste de redimensionar (fixar se quebrar).
   *Parada 4:* capturas em janela, tela cheia, Alt+Tab, DPI 100% e 125%, cursor preso só na 3ª pessoa.
5. **G10.5 Pausa ao minimizar pelo jogo:** depois da leitura do item 5 da §3, usar o próprio `SoundManager` (ou o
   ciclo do Android) para pausar som e jogo ao minimizar. *Parada 5.*

### Completa: média + pacote

Etapas 1–5, mais:

6. **G10.6 Pastas:** caminhos relativos ao exe; caminho do APK do usuário em arquivo de configuração, com mensagem
   clara se faltar; perfil e logs na pasta escolhida por você. *Parada 6:* rodar fora de `E:\noblemen_pc_research`.
7. **G10.7 Pacote:** script que monta uma pasta com exe, `.ini` padrão e ANGLE de fonte própria, e um passo que
   extrai a biblioteca do APK do usuário. Lista de exclusão conferida (nenhum arquivo do jogo, perfil ou log).
   *Parada 7:* pacote testado em outra pasta (ou outro PC seu).

### Pedidos antigos

- Tradução em português (C4): etapa curta, pode entrar em qualquer escopo depois da sua revisão da tabela `pt`.
- Resolução numérica (C1): já existe por arquivo; entra na G10.4 como opção da tela cheia.
- Remapeamento no jogo (C3) e interface de comandos (C2): fora da G10, cada um como etapa própria (G11 e seguinte),
  começando por leitura.

## 5. Integridade

Hashes em `G10_HASHES.sha256`. Iguais antes e depois desta tarefa: biblioteca x86-64, os dois APKs, `g93f.exe`,
`g93e.exe`, `g82loader.exe`, `run/controls.ini`, `run/mods.ini`, `run/graphics.ini` e o `data.fm` real (`a7bd8063…`,
já diferente de `001c6f96…` antes desta tarefa, ver §0). Nenhum arquivo do projeto foi alterado além deste relatório,
do arquivo de hashes e da entrada própria no `AGENTS.md`. Sem build, jogo, rede, compra, anúncio, commit, push ou upload.
