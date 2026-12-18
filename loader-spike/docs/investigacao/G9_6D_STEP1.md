# G9.6d — passo 1: linha "PC CONTROLS | EDIT" na aba CONTROLS (clique só no log)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Status: **entregue para aceite, sem aceite.** Passo 2 não iniciado.

**M** = medido em janela/log; **C** = lido no código; **I** = inferência; **ND** = não determinado.

## 1. Build

- `build/g96d1.exe` `b3f1af03…c0da` (hash completo em `G9_6D_STEP1_HASHES.sha256`) = `g96` + `-DG96D`.
- **Não recompilado nesta retomada.** O executável é de 20:12; o último fonte (`src/g96d.cpp`) é de 20:11. As datas
  são coerentes, mas a identidade byte a byte com os fontes atuais **não foi provada** (o PE leva carimbo de data,
  como já visto na G9.6).
- Builds intermediárias preservadas: `g96d1-run1-06585ca9.exe` e `g96d1-run2-79120b28.exe`.

## 2. Código (só acréscimos sob `#ifdef G96D`; diff `logs/g9/g96d1/G9_6D_STEP1.diff`, 0 linhas removidas)

- `src/g96d.cpp` (novo) envolve, pela tabela virtual de `OptionsList` (alvo conferido antes da troca):
  - `addOptionsFor` (entrada image+0x162c610 → 0x1057970): depois do original, na aba "Controls" e fora da batalha,
    acrescenta a linha pela função do próprio jogo `GameOptionsList::addButtonOption` (0x10e2710);
  - `optionChanged` (entrada image+0x162c578 → 0x105a210): se o botão tocado tem o nome "PC controls" em +0x50
    (`std::string` gravado por `addButtonOption`, 0x10e2a83), só registra e não passa ao jogo.
  - Nenhum ponteiro de lista ou botão fica guardado.
- `src/loader.cpp` +3 linhas (chamada da instalação); `src/platform.cpp` +3 (`platform_in_battle`, sinal de batalha
  da G6.2); `build.sh` +5 (alvo `OUT=g96d1`).
- **Endereços novos, fora do plano** (lidos no código, **C**, e testados em janela, **M**, na T1b):
  - `Game::environment` em image+0x183c8d0 (ponteiro lido com `ReadProcessMemory`);
  - tabela virtual de `Environment` em image+0x15c0a10 (o objeto guarda image+0x15c0a20, início + 0x10).
  - Batalha = sinal de batalha (Environment::update nos últimos 300 ms) **ou** `Game::environment` com essa tabela.

## 3. As três tentativas e as correções

| Execução | Build | Resultado | Correção |
|---|---|---|---|
| T1 attempt1 | `06585ca9` | Linha **nunca apareceu**. A proteção contra duplicar usava `OptionsList::getButton(nome)`, que não procura: cria um `LabelButton` novo (0x105b4d0). Logo, "já existe" sempre (contradiz o plano §2). | Proteção retirada. Sem duplicar porque o jogo limpa a lista antes de remontar a aba e o Hub reaproveita a lista sem chamar `addOptionsFor` (medido de novo na T1b). |
| T1 attempt2 | `79120b28` | Linha apareceu e o clique foi registrado. **Defeito:** nas Opções da pausa aberta durante o carregamento da batalha, a linha foi acrescentada (sinal de batalha ainda 0). | Teste de batalha passa a usar também `Game::environment` + tabela do `Environment`. |
| T1 (final) | `b3f1af03` | Linha acrescentada no Hub, mas **sem prova**: o comando `drag` tinha 4 números (o carregador exige 5) e foi ignorado, então as capturas mostravam o topo da lista, iguais entre si. Clique e batalha não exercitados. | `step.sh` do lote corrigido (§4); nova T1b. |

- **Fechamento aos 574 s da T1 final (M):** não foi o roteiro (sem "quit requested"). Antes do `WM_CLOSE` o primeiro
  plano passou por VS Code (511 s), Brave (572 s) e `TaskListThumbnailWnd` (573,8 s): a janela foi fechada pela
  miniatura da barra de tarefas, por uma pessoa (I forte). Houve também mouse real e um clique real no jogo aos 120–122 s.
  Na T1b o encerramento foi pelo comando `quit`, registrado: `script t=288.8: quit requested`, exit 0.

## 4. `step.sh` corrigido (só na pasta do lote; o anterior em `step.sh.orig-run3`)

- usa a captura de número seguinte ao passo (não a última do log);
- recusa sobrescrever PNG;
- registra o hash de cada captura em `shots/T1b-SHOTS.sha256` e marca **DUPLICATE STATE** quando o quadro é igual a
  uma captura anterior;
- comentário sobre o `drag` de 5 números.

## 5. T1b (janela sem foco pedido; cópia do perfil `logs/g9/g96d1/run-copy-T1b`; sem rede e sem Google Play)

- A janela veio para a frente ao abrir (`foreground window -> GAME`, uma vez) e não houve outra troca de primeiro
  plano. Toda a entrada foi `PostMessage` do canal de teste. 23 capturas, só da janela do jogo, em
  `logs/g9/g96d1/shots/T1b-*.png`.
- Capturas repetidas (DUPLICATE STATE) são intencionais quando a prova é "nada mudou": fim da lista confirmado,
  clique sem efeito visível, mesma lista ao reabrir no Hub.

| # | Prova | Capturas | Log |
|---|---|---|---|
| 1 | Linha **uma vez**, no fim da aba, após montar a aba, 4 trocas de aba (DATA, OTHER, APP, CONTROLS, DATA, CONTROLS) e reabrir as Opções no Hub | 01, 02, 03 (fim confirmado), 05, 06, 07 (= 02), 10, 11 (= 02) | 4 "row added" na mesma lista `…6DB0` (o jogo limpa antes de remontar); reabrir no Hub: nenhuma chamada nova |
| 2 | Clique reconhecido, só no log, sem efeito visível | 04 (= 02) | `'PC controls \| Edit' tapped (list …6DB0, button …E1A0)` |
| 3 | Linha recriada uma vez em **lista nova** (Opções abertas no mapa depois da batalha) | 22, 23 (clique, = 22) | lista `…E040` "row added" ×2 (montagem e aba); clique reconhecido na lista nova |
| 4 | Batalha: Opções da pausa **sem a linha** | 14 (pausa no carregamento), 15, 16, 17 (fim da lista sem "PC CONTROLS") | `built in battle … heartbeat 0, env …2BF0 vtable image+0x15c0a20` (caso do defeito da attempt2) e `heartbeat 1 … image+0x15c0a20`: linha não acrescentada |
| 5 | Encerramento registrado | — | `quit requested`, `END after quit`, exit 0 |

- **Não testado:** a linha não é recriada depois de uma batalha **no Hub** propriamente dito (o retorno foi ao mapa
  estratégico; o Hub não foi reaberto depois da batalha). Abrir as Opções de **outros** lugares (tela de título,
  preparação) não foi testado.
- A batalha foi perdida por RETREAT na cópia do perfil (derrota e "bonus casualties" só na cópia).

## 6. Integridade

- Protegidos (115: perfil real `data.fm` `f4d06867…`, `run/controls.ini`, `graphics.ini`, `mods.ini`, biblioteca
  `51ab41be…`, 9 APKs, executáveis anteriores incluindo `g96.exe` `a7101a65…`): **115/115 iguais** antes e depois da
  T1b (`logs/g9/g96d1/PROTECTED_BEFORE_T1b.txt`, `PROTECTED_AFTER_T1b.txt`). A lista anterior
  (`PROTECTED_BEFORE.txt`, de antes da attempt1) difere só no `g96d1.exe`, recompilado entre as tentativas.
- `run/` real só lido (copiado para a cópia); sem `window.ini`, `startup.ini` ou `.bak` novos.
- Compras, vídeos e anúncios: nenhuma chamada. Única consulta: `IronSource.isRewardedVideoAvailable -> false` aos 0,3 s
  (consulta de disponibilidade feita pelo jogo na abertura, como nas builds anteriores; não mostra vídeo).
- Nenhum processo do jogo aberto ao fim. Sem commit, push ou upload.

## 7. Para o teste físico do usuário

- Opções → CONTROLS → rolar até o fim → clicar em **EDIT** na linha "PC CONTROLS": nada deve acontecer na tela (o
  painel é do passo 2); a linha deve aparecer uma vez só, inclusive depois de trocar de aba e reabrir.
- Em batalha, Esc → OPTIONS → CONTROLS: a linha não deve aparecer.
