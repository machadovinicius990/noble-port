# G9.3a — Diagnóstico do escurecimento do tutorial

03/12/2026. Só diagnóstico, sem correção. Executável novo `build/g9diag.exe`
`b8d08cb5…2c3abc` (a versão da rodada 1, `9e41c3b9…`, está preservada como
`build/g9diag-r1-9e41c3b9.exe`). `g82loader.exe` e os anteriores estão iguais.
Testes só em perfis novos (pastas vazias `logs/g9/run-copy-R1`, `-RA`, `-RB`,
`-RC`). Nada de AP, ouro, compra ou anúncio. Sem commit, push ou upload.

## Resultado em uma frase

**Critério de aceite não atingido.** Nenhuma das três peças testadas escurece
a tela. Bloquear `addScreenOverlay` (A), esconder o sprite da cue (B) ou zerar
o fundo da `OverlayMessageWindow` (C) deixou a tela exatamente tão escura
quanto sem bloqueio: 35,9 de brilho nos quatro casos, contra 111,9 no Hub
normal. A peça que escurece continua **não determinada**.

O que ficou provado:

1. `addScreenOverlay` **nunca é chamado** no tutorial do Hub nem da primeira
   batalha (0 chamadas em 4 execuções). A hipótese da leitura anterior está
   descartada.
2. O sprite da cue (`cue+0x608`, tipo 0, alfa 0,65) é o **destaque**:
   escondido (B), o círculo claro some e o botão fica tão escuro quanto o
   resto. A tela continua escura.
3. O fundo da janela de fala (`OverlayMessageWindow`, elemento 1000, alfa
   0,65) **não é** o escurecimento: zerado (C), a fala e os passos seguintes
   continuam escuros.
4. O escurecimento já existe **na tela do nome** (antes de qualquer fala ou
   cue) e continua no Hub e no mapa da campanha. **Não existe na batalha.**
5. A conta bate com um preto de alfa ~0,65 a 0,68 sobre a cena e o HUD
   superior (35,9 ≈ 111,9 × 0,32). O botão do Discord e o botão destacado
   ficam acima dele.

## Medição de brilho

Média de luminância (0 a 255) na região x 560–1000, y 420–640 (chão aberto,
longe dos destaques). Script `logs/g9/g9a/lum.py`.

| Captura | Execução | Brilho |
|---|---|---|
| Hub normal, fora do tutorial (`logs/g82/T3-01.png`) | G8.2 | **111,9** |
| Hub, passo do botão de batalha | R1, sem bloqueio | 35,9 |
| idem | RA, A: `addScreenOverlay` bloqueado | 35,9 |
| idem | RB, B: sprite da cue escondido | 35,9 |
| idem | RC, C: fundo da fala com alfa 0 | 35,9 |
| Mapa da campanha, botão da campanha destacado | R1 / RA / RB / RC | 44,9 / 57,5 / 57,5 / 55,3 |

No mapa da campanha a diferença entre as execuções vem do momento da captura
(a tela ainda em transição), não do bloqueio: as quatro continuam escuras.
As capturas das falas não entram na comparação, porque a caixa branca da fala
cai dentro da região medida.

## Rodada 2, uma execução por bloqueio

| Bloqueio | Ação no log | A tela escurece? | O destaque continua? |
|---|---|---|---|
| A: impedir `addScreenOverlay` | nenhuma: a função não foi chamada | **sim** (`RA-5`, `RA-6`) | sim: botão e círculo claro |
| B: "impedir o setFilled da cue" | **premissa não confere**: o construtor e o `construct()` da cue não chamam `setFilled`. Em lugar disso escondi a peça desenhada da cue, o sprite `+0x608` (`DisplayObject::setVisibility(0)`, a mesma função usada desde a G6.7) | **sim** (`RB-5`) | **não**: o círculo some e o botão fica escuro |
| C: impedir o fundo da `OverlayMessageWindow` | alfa 0,65 → 0 (a instrução em `0x105dd7b` trocada só na memória), confirmado no log | **sim** (`RC-2`, `RC-5`) | sim |

Capturas: `logs/g9/shots/` (RA-*, RB-*, RC-*: 1-nome, 2-fala1, 3 e 4-falas
seguintes, 5-botão de batalha, 6-botão da campanha).

## Rodada 1: passos do tutorial observados (perfil novo, R1)

| # | Passo (`GameTutorial::add` id/sub) | O que aparece | Chave de texto | Quem dispara | Interação | Escurece? | Peça que escurece |
|---|---|---|---|---|---|---|---|
| 1 | 0/1 | Tela "What is your name, nobleman?" (caixa de nome do Java falso) | ND | `HubScreen::update` +0x8e | digitar e confirmar (Enter) | **sim** (fumaça escura de tela inteira) | ND |
| 2 | 0/2 | Fala do soldado: "Welcome back to the Capitol, [name]. Unfortunately there is no time to waste - the enemy is at our doorstep! Our armies are at least a day's march away, so for now it will be up to you to stop the enemy!" (`OverlayMessageWindow` #1, via `Game::showOverlayMessage`) | ND | `GameTutorial::onFinishSetName` +0xe9 | tocar (clique) para avançar o texto e fechar | **sim** | ND (não é o fundo da janela, teste C) |
| 3 | 0/3 | Cue no botão de batalha do Hub (círculo claro) | ND | `Window::setAsClosed` +0x261 (ao fechar a fala) | tocar no botão destacado | **sim** | ND (não é a cue, teste B) |
| 4 | 1/1 | Mapa da campanha, cue no botão da campanha | ND | `MapSelectScreen::update` +0x112d | tocar no botão destacado | **sim** | ND |
| 5 | 3/1, 3/2, 3/3 | Batalha de treino: três cues ("Toggle run on/off", setas "Look in the direction you want to run") | ND | `Controls::update` +0x1b89, depois o próprio `add` | arrastar o joystick / olhar | **não** | — |
| 6 | 4/1, 4/2, 4/3 | Batalha: três cues seguintes | ND | `Controls::update` +0x1b89 | andar / olhar | **não** | — |
| 7 | 6/1 | Batalha: cue e mensagem "Take cover near the enemy." | ND | `Controls::update` +0x1f98 | andar até a cobertura | **não** | — |

Contagem: 7 passos observados (12 chamadas de `GameTutorial::add`, 1 janela de
fala com 2 páginas de texto, 10 cues). A rodada 1 parou depois do passo 7, no
começo da batalha de treino: **o resto do tutorial da primeira batalha não foi
percorrido** e não está na tabela.

Os `GameTutorialCue` usados são todos do construtor `(int, int, Vec2)`; o
construtor com `DisplayObject*` não foi chamado.

## Como o jogo marca o tutorial como concluído

**Não determinado.** O gancho em `GamePlayer::doViewTutorial` (0x1103e20)
nunca disparou em nenhuma execução. Os candidatos estão em `Profile`:
`viewTutorial` (0xb71520), `doViewTutorial` (0xb6fb80), `setTutorialAsViewed`
(0xb71550), `hasViewedTutorial` (0xb6fd30) e `addTutorial(s)`. **São endereços
que eu não li; parei antes de usá-los, como pede a regra.**

## O que ficou não determinado

- **A peça que escurece a tela.** Pistas para o próximo passo:
  - ela aparece com `GameTutorial::add(0, 1)` (tela do nome), antes de
    qualquer cue ou fala, e continua do Hub ao mapa da campanha;
  - fica acima da cena 3D e do HUD superior e abaixo do botão destacado e do
    botão do Discord;
  - na captura do B, com o sprite da cue escondido, apareceu um retângulo
    claro de ~200 × 200 no canto inferior esquerdo (sobre o Discord), que não
    aparece nas outras execuções. Isso indica uma peça ligada à ordem de
    desenho do Hub, não explicada.
- A constante 0,65 só aparece em 10 funções do binário (lista em
  `logs/g9/const065_users.txt`); nenhuma é do tutorial do Hub. O escurecimento
  deve usar outro valor ou outro caminho.
- As **chaves de texto** de todas as falas e cues: o log traz só o texto já
  traduzido. Ligar texto e chave exige ler a tabela de textos do pacote ou
  ganchar `Text::get`, o que fica para a G9.3.
- **Slot 0xaf0 de `GameTutorial`: não existe.** A tabela virtual de
  `GameTutorial` termina em 0x8e0; as chamadas `*0xaf0` dentro de
  `GameTutorial::add` são de outros objetos. Nada a registrar.
- O slot 0x888 da cue (`addScreenOverlay`) foi registrado pelo gancho na
  própria função: 0 chamadas.

## Menor próximo passo proposto (não feito)

Leitura estática do ramo `id = 0, sub = 1` de `GameTutorial::add`
(0x12c59b0, função já lida) e da tela do nome, procurando o objeto de tela
inteira criado ali e a camada em que ele é posto. Depois, uma rodada de
bloqueio dessa peça, no mesmo formato desta. Se for preciso olhar uma função
fora das já lidas (por exemplo a da camada do Hub ou os `Profile::*Tutorial*`),
peço antes.

## O que mudou

| Arquivo | Mudança |
|---|---|
| `src/g9diag.cpp` | novo: ganchos de registro (`addScreenOverlay`, os dois construtores da cue, `GameTutorial::add`, `OverlayMessageWindow`, `GamePlayer::doViewTutorial`) e os bloqueios A, B e C, escolhidos pela variável `NOBLEMEN_G9DIAG`. Todos os bytes conferidos antes de qualquer troca; nada no arquivo da biblioteca |
| `src/loader.cpp` | +3 linhas: chamada de instalação, só com `-DG9DIAG` |
| `build.sh` | +2 linhas: com `OUT=g9diag` inclui `src/g9diag.cpp` e `-DG9DIAG`; as outras compilações não mudam |

`platform.cpp`, `gl_gen.inc`, `mods.*`, `shims.*`: iguais. Os endereços usados
são os da leitura anterior e das funções já listadas nela; a única função
nova chamada é `DisplayObject::setVisibility`, já usada pelo carregador.

## Erros e desvios meus

- Na primeira compilação a troca no `build.sh` não casou com o texto
  esperado, e saiu um `g9diag.exe` sem o diagnóstico. Foi sobrescrito pelo
  correto antes de qualquer execução.
- O teste B não é o pedido literal (não há `setFilled` na cue); troquei pelo
  sprite da cue e registrei isso acima.

## Integridade

`data.fm` real `001c6f96…`, biblioteca `51ab41be…` e `g82loader.exe`
`de7b2e59…`: iguais antes e depois. `run/data` não foi usado. Hashes em
`G9_3A_HASHES.sha256`. Logs em `logs/g9/run-R1/RA/RB/RC.log`, roteiros em
`logs/g9/g9a/`, capturas em `logs/g9/shots/` e `logs/g9/shots-*/`.
