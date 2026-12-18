# G9.3d — Textos do tutorial para PC

06/12/2026. Entregue para aceite. Sem commit, push, upload ou rede.

Executável novo: `build/g9text.exe` (`3e9f7e6c…`). O `g82loader.exe` e os `g9diag*` foram preservados, com hash igual.
Testes só em cópias do perfil. O `data.fm` real (`001c6f96…`), a biblioteca (`51ab41be…`), os APKs, `run/controls.ini` e
`run/mods.ini` estão com hash igual antes e depois (`G9_3D_HASHES.sha256`). Nenhum gasto de AP ou ouro, compra ou anúncio:
duas ofertas recusadas com NO THANKS. A munição HE usada na batalha 2 é a que o próprio tutorial dá e pede.

A pasta antiga `logs/g9/g9c/` foi **descartada como evidência**. Ela foi preservada no disco e nada dela foi usado.

## 1. Leitura e decisões

Foram lidos `G9_3C_TEXT_TABLE.md`, `G9_DECISIONS.md`, `AGENTS.md` e `run/controls.ini`. As decisões do usuário estão em
`G9_DECISIONS.md` e na entrada do AGENTS:
- só inglês;
- 2/166 com texto novo;
- 2/97 suprimido;
- 2/13 a testar;
- modo E não aceito;
- edição do `data.fm` só em cópia.

## 2. Correções pedidas à tabela

1. **Marcadores preservados.** As trocas de falas são por trecho: só a palavra de toque muda e o resto do texto fica
   igual. Em 2/59/2, `[[keyWord:Defense]]` e `[[keyWord:Critical Strike]]` continuam no começo da frase.
2. **`run` alterna.** Em `platform.cpp`, `case A_RUN: if (down) queue_cmd(GC_RUN)`: cada pressão liga ou desliga a
   corrida automática do jogo. O texto "SHIFT: Toggle Run On/Off" está certo.
3. **Onde fica a string composta.** `Text::get` e `Text::getFor` devolvem uma `std::string` por valor, num objeto que
   pertence a quem chamou (`GameTutorial::add`).
   - A troca escreve o texto novo **nesse mesmo objeto**, logo depois que a função original o preencheu e antes de
     voltar para quem chamou.
   - O buffer antigo é liberado e o novo é alocado pelo mesmo alocador que a biblioteca usa (`malloc`/`free` importados
     → `sh_malloc`/`sh_free`).
   - O jogo copia e libera a string normalmente. Os marcadores `[[…]]` são resolvidos depois, pelo próprio jogo.
   - Visto na janela: os rótulos e as falas trocados aparecem inteiros, com o destaque `[[keyWord]]` em cor.
4. **Leitura da tecla centralizada.** A única função é `platform_action_key_text(ação)`, em `platform.cpp`.
   - Devolve a primeira tecla da ação na tabela em memória, com os nomes de `controls.ini`.
   - MOUSE1, MOUSE2 e MOUSE3 viram "Left / Right / Middle Mouse Button".
   - Devolve vazio para ação sem tecla. Nesse caso o `g9text` mantém o texto original e registra um aviso no log.
   - Um mutex protege a leitura contra o comando `bind`.
5. **Releitura de `controls.ini`.** O arquivo é lido **uma vez, ao abrir** o jogo (`load_bindings`).
   - A cada texto composto é lida a tabela em memória, não o arquivo.
   - O comando de teste `bind` muda a tabela e grava o arquivo. Editar o arquivo com o jogo aberto só vale na próxima
     abertura.

## 3. Antes de aplicar

- **A.** A batalha de treino foi repetida com o `g82loader.exe`, sem `g9diag`, num perfil novo (D1). O tutorial avançou
  até a vitória, sem travar. A parada da C1 no "Take cover near the enemy" foi da minha jogada: a cobertura ficou longe
  do inimigo. **Não é regressão.**
- **B.** A primeira batalha foi percorrida até o fim, com vitória e volta ao mapa (D1 e D2). Também foram percorridas a
  batalha 2 (D2) e uma Skirmish numa cópia do perfil real (D4).
  - Falas novas vistas: 2/2, 2/14, 2/16, 2/27, 2/66, 2/76, 2/158.
  - **Nenhuma usa linguagem de toque.** O 2/16 fala em "rotate the camera", sem gesto.
  - Achado: os rótulos 404/405 aparecem na batalha 1, logo depois do 2/9. Eles não são só do tutorial 10, como a tabela
    da G9.3c dizia.

## 4. Implementação

- Novo `src/g9text.cpp`, compilado só com `OUT=g9text` (`-DG9TEXT`).
- Os slots de GOT de `Text::get` (0xb580c0) e `Text::getFor` (0xb5a1b0) são redirecionados **só na memória**.
- **Nenhuma outra função é tocada.**
- A troca só acontece quando as quatro condições valem:
  1. o endereço de retorno da chamada cai em `GameTutorial::add` (0x12c59b0 a 0x12dd721);
  2. a chave está na lista aprovada;
  3. o modo PC está ligado;
  4. o texto original contém as palavras esperadas. Se não contiver, fica o original, com aviso.
- **Sem modo E.**
- A ponte em assembly não desloca a pilha que a função original vê:
  - troca o endereço de retorno por um tratador posterior;
  - salva e restaura os registradores de argumento e xmm0–7;
  - assim, os varargs que vão na pilha chegam intactos.
- `src/loader.cpp`: +3 linhas (`#ifdef G9TEXT`). `src/platform.cpp`: o acessor da tecla e o mutex do `bind`.
  `build.sh`: +2 linhas. Diff em `logs/g9/g93d/G9_3D_TEXT_SWAP.diff`.

## 5. Tabela final

| Chave | Original | Novo (teclas padrão) | Estado |
|---|---|---|---|
| get 397 | Drag to Move | `{move_forward} {move_left} {move_back} {move_right} to Move` → W A S D to Move | **aplicado, visto** (D2-03; remapeado: "I A S D", D3-03) |
| get 398 | Drag to Look | Move the Mouse to Look | **aplicado, visto** (D2-03) |
| get 399 | Toggle Run On/Off | `{run}: Toggle Run On/Off` → SHIFT: Toggle Run On/Off | **aplicado**, só no log (o botão de correr fica escondido no modo PC, G6.7) |
| get 402 | Slight press to Aim | `{aim} to Aim` | aplicado, não apareceu |
| get 403 | Hard press to Shoot | `{fire} to Shoot` | aplicado, não apareceu |
| get 404 | Tap to Aim | `{aim} to Aim` → Right Mouse Button to Aim | **aplicado, visto** (D2-08; remapeado: "Middle Mouse Button", D3-05) |
| get 405 | Press and Hold to Shoot | Hold `{fire}` to Shoot → Hold Left Mouse Button to Shoot | **aplicado, visto** (D2-08) |
| get 893 | Look in the direction you want to run | sem troca (sem linguagem de toque) | não trocado |
| 2/166/2 | You can custom tailor your controls, … during battle. | Mouse sensitivity can be changed in the Options menu. | **aplicado, visto** (D4-07) |
| 2/98/2 | …double tap anywhere to jump over cover and immediately turn around. | …press `{jump_cover}` to jump over cover. | aplicado, não apareceu |
| 2/59/2 | …tap them quickly to block hits… | …press `{melee_block}` (Defense) or `{melee_critical}` (Critical Strike) quickly to block hits… | aplicado, não apareceu |
| 2/39/2 | Tap a unit…, then tap anywhere… / tap an enemy | Click a unit…, then click anywhere… / click an enemy | aplicado, não apareceu |
| 2/25/5 | Tap an army to select it. Tap a tile… | Click an army to select it. Click a tile… | aplicado, não apareceu |
| 2/108/1 | Tap and hold your Army… | Click and hold your Army… | aplicado, não apareceu |
| 2/61/2 | …by pressing the [[keyWord:…]] button (2×) | …by clicking the … (2×) | aplicado, não apareceu |
| 2/135/2 | …by tapping your Nobleman's name… | …by clicking your Nobleman's name… | aplicado, não apareceu |
| 2/60/2 | Tap the Quick Reload icon when it appears… | proposta nova: **Click** the Quick Reload icon when it appears… | **pendente de revisão** (§6) |
| 2/97/2 | Double tap anywhere to quickly turn around. | suprimir no modo PC | **parado** (§6) |
| 2/13/2 | Tap to charge into Melee. | "Click the Melee label to charge into Melee." se o clique funcionar | **pendente**: teste não feito (§6) |
| 2/125, 2/17, 2/167, get 400, get 401 | — | — | pendentes, não aplicados |

"Aplicado, não apareceu" significa que a regra está ativa, mas o passo não surgiu nas batalhas percorridas. Nesses casos,
as palavras esperadas foram conferidas só contra o texto do pacote.

## 6. Paradas e pendências

- **2/97 (meia-volta): parado, como manda o limite.**
  - Evidência estática: em `Controls::update` (0xef6453) a contagem é incrementada por `viewTutorial(0x61)` **antes** de
    `GameTutorial::add(97, 1)`.
  - Evidência na janela (D4-06/07): a dica aparece como mensagem, **um clique a fecha** e o tutorial segue para o
    próximo passo. Ele **não espera** a meia-volta.
  - Então não há passo a "marcar como concluído"; bastaria escondê-lo.
  - Esconder a mensagem exige agir em `GameTutorial::add` (ou em `viewTutorial`), funções além de
    `Text::get`/`getFor`. **Não foi feito.** A decisão é do usuário.
  - Opção sem função nova: trocar o texto por um aviso neutro. Isso **não** é suprimir.
- **2/13 (corpo a corpo): teste não realizado.** O rótulo de corpo a corpo não apareceu em nenhuma das três tentativas:
  - batalha 1 (D2);
  - batalha 2 (D2);
  - Skirmish com Nobleman inimigo (D4, com `tutorial13 = 0` na cópia).

  O gatilho (`Squad::showMeleeLabel`) não foi lido. **Não decidido.** Proposta, se o clique não funcionar: criar a ação
  `melee_charge` em `controls.ini`, sem tecla escolhida por mim.
- **2/60 (recarga rápida): correção da tabela, pendente de revisão.**
  - O texto aprovado na G9.3c era "Press `{reload}` again…".
  - Na janela, com o tutorial pausado, o R é ignorado ("hero not under control"). O **clique** no ícone faz a recarga
    rápida (D1, D2-10/11).
  - Proposta: "**Click** the Quick Reload icon when it appears to quickly reload your weapon."
  - Fica no original até a revisão.

## 7. Testes (todos em cópias)

| # | Teste | Resultado | Evidência |
|---|---|---|---|
| 1 | Capturas de cada passo | feito, Hub e batalhas 1 e 2 | `logs/g9/g93d/shots/D1-*`, `D2-*`, `D4-*`; logs `logs/g9/run-D1…D4.log` |
| 2 | Remapear e ver o texto novo | **passou**: `move_forward` W→I deu "I A S D to Move"; `aim` MOUSE2→MOUSE3 deu "Middle Mouse Button to Aim" | `D3-03`, `D3-05`. O `run/controls.ini` foi restaurado do backup (hash `47f8121…` igual) |
| 3 | 2/97 suprimido sem travar | **não implementado** (§6); o original não trava | `D4-06`, `D4-07` |
| 4 | Clique no rótulo 2/13 | **não realizado**: o rótulo não apareceu | — |
| 5 | Tutorial do Hub e da primeira batalha em perfil novo | **passou** com `g9text` (D2): nome, falas, rótulos trocados, recarga rápida, vitória e volta ao mapa; também a batalha 2 | `D2-01…D2-34`; `exit 0` |
| 6a | Combate de 120 s com PresentMon contra G8.2 | **sem regressão.** `g82loader` R82: 59,99 fps, mediana 16,66, p99 17,69, máx. 25 ms, 14 quadros > 20 ms. `g9text` RTX2: 59,99 fps, 16,67, 17,74, máx. 31 ms, 4 > 20 ms | `logs/g9/g93d/reg/R82-*`, `RTX2-*` |
| 6b | LEVEL DETAIL L2 | **passou**: L1 (ultra, CONTINUE sem tocar) = 2; L2 (saved) = 1, igual à G8.2 | `reg/L1b-state.txt`, `reg/L2b-state.txt` |
| 6c | `mods.ini` ligado e desligado | **passou**. Ligado (`logs/g82/mods-x2`, multiplicador 2): mod carregado, ganchos encadeados, batalha e `exit 0`. Desligado: "no mod on; no hook" em todas as outras execuções | `reg/run-MON.log`, `MON-battle.png` |

Notas:
- Na primeira medição do `g9text` (RTX), a batalha terminou aos 17 s. A parada de 1,25 s é a volta ao mapa, e nenhum
  texto foi trocado nessa execução. A medida não é comparável. Foi repetida uma vez (RTX2) com a batalha inteira.
- No LEVEL DETAIL, a primeira tentativa (L1) usou uma cópia do perfil real, que hoje tem nível 2, e não serve como L2.
  A comparação válida usou a mesma origem da G7.13 (`logs/g713/run-copy-S3`, nível 1).
- O teste de ação vazia (texto original mantido, com aviso) não foi feito em janela. O caminho existe no código.

## 8. Não determinado

1. O gatilho do rótulo de corpo a corpo (2/13), e se clicar nele inicia o corpo a corpo no modo PC.
2. Se a parte "and immediately turn around" do 2/98 ainda acontece com a meia-volta bloqueada. O texto novo omite essa
   parte.
3. 2/98, 2/59, 2/39, 2/25, 2/108, 2/61, 2/135, 402 e 403 não apareceram na janela. Só as palavras esperadas foram
   conferidas contra o pacote.
4. A ponte não trata exceção lançada dentro de `Text::get`/`getFor`. Não se viu nenhuma.
5. Os passos 2/125, 2/17, 2/167, 400 e 401 continuam como na G9.3c.
6. As peças escuras da tela do nome e da fala não foram tratadas (fora do escopo).

## 9. Arquivos

- **Novos:**
  - `src/g9text.cpp` e `build/g9text.exe`;
  - `G9_3D_TEXT_SWAP.md` e `G9_3D_HASHES.sha256`;
  - `logs/g9/g93d/`: diff, `before/`, `HASHES_BEFORE.sha256`, 86 capturas, roteiros `run/`, regressão `reg/`, backups
    de `controls.ini`;
  - logs `logs/g9/run-D1…D4.log`;
  - perfis `logs/g9/run-copy-D1…D4` e cópias em `reg/run-copy-*`.
- **Alterados:**
  - `src/loader.cpp` (+3);
  - `src/platform.cpp` (acessor e mutex);
  - `build.sh` (+2);
  - `G9_DECISIONS.md` (decisões);
  - `AGENTS.md` (entrada própria).
