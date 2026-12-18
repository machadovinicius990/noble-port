# G9.3e — ajustes do tutorial no modo PC (círculos órfãos, munição pelo teclado, 2/60, 2/97)

Data: 2026-12-06. Responsável: Claude (Opus 5.5). Base aceita: G9.3d (`build/g9text.exe` `3e9f7e6c…`).
Status: **entregue para aceite, sem aceite.** Sem commit, push, upload ou rede.

## 1. Resumo

| Item | Resultado | Evidência |
|---|---|---|
| Círculos brancos órfãos (mirar/atirar) | **corrigido**: o círculo some quando a dica aponta para um controle de toque escondido pela G6.7; o texto fica | E1-05, E1-06; log E1 |
| Munição pelo teclado na pausa do tutorial | **corrigido**: tecla `2` sozinha abriu a janela de munição, escolheu HE e o jogo seguiu | E1-25, E1-26, E1-27 |
| Munição pelo teclado em combate | `1`/`2` diretos e `Q` + número funcionam; `Q`/`1–4` ignorados no modo tático | E1-28…E1-32 |
| 2/60 (recarga rápida) | texto aprovado aplicado | E1-07; log E1 |
| 2/97 (meia-volta) | **suprimido** no modo PC, sem travar; o tutorial seguiu para 166 e 158 e a batalha continuou | E3-07, E3-08, E3-10-p6; log E3 |

Executável novo: `build/g93e.exe` `0d12c1188b73c51e6731f0a2a8e6d429ad7618403ab8468d8f0dfdfdf2d6be71`.
`g82loader.exe`, `g9diag*` e `g9text.exe` preservados (hashes iguais, §7).

## 2. O que mudou no código

Tudo só na memória do processo; o arquivo da biblioteca não é escrito. Cada ponteiro ou byte é conferido antes.
Todas as mudanças estão sob `#ifdef G93E` (só a build `g93e` as liga); as linhas originais ficam no `#else`.
Diff: `logs/g9/g93e/G9_3E.diff` (197 linhas acrescentadas, 0 removidas), contra as cópias de
`logs/g9/g93e/before/` feitas antes de editar.

| Arquivo | Mudança |
|---|---|
| `src/g93e.cpp` (novo) | ganchos nos dois construtores de `GameTutorialCue` (prólogos conferidos em 0x1135cb0 e 0x1136db0); GOT de `GameTutorial::add` (0x16edd70); `AmmoWindow::onOpen/onClose` na tabela virtual (0x15bdd18, slots 0xa28 e 0xa50) |
| `src/loader.cpp` | `g93e_hidden_hud_at()`: diz se uma posição/objeto é um dos controles de toque que a G6.7 esconde; chamada de instalação |
| `src/platform.cpp` | ações `ammo` e `ammo_1…4` com o caminho da janela de munição (§4) |
| `src/g9text.cpp` | regra da 2/60 |
| `build.sh` | alvo `OUT=g93e` |

Funções do jogo usadas (as mesmas registradas no AGENTS.md antes de editar): `GameTutorial::add`,
construtores de `GameTutorialCue` (Vec2 e DisplayObject*), `AmmoWindow::onOpen/onClose`,
`DisplayObject::setVisibility`.

## 3. Círculos órfãos

A dica do tutorial de batalha (`GameTutorialCue`) desenha o círculo branco (sprite em `cue+0x608`) numa posição da
HUD. No modo PC a G6.7 esconde os controles de toque, e o círculo ficava sozinho na tela. Agora, depois do construtor
original, a posição da dica é comparada com as posições dos controles escondidos (tolerância de 3 unidades da HUD,
mesmo espaço de `+0x98/+0x9c`). Se coincidir, só o círculo é escondido (`setVisibility(0)`); o texto continua.
No modo toque nada muda.

Dicas registradas nas três janelas (todas Vec2):

| Posição | Controle | Decisão |
|---|---|---|
| (23,0; 138,0) | botão de correr | **círculo escondido** |
| (499,9; 138,0) | botão de mirar | **círculo escondido** |
| (499,6; 81,2) | alavanca de tiro | **círculo escondido** |
| (29,1; 235,9), (23,0; 230,0) | batalha automática (visível) | mantido |
| (545,9; 230,0) | botão de munição (visível) | mantido |
| (170,7 / 284,4 / 398,2 / 364,4; 160,0), (284,4; 270,0) | setas de arrastar / pontos da tela | mantido |
| (524,0; 54,9) | topo (moral/cronômetro) | mantido |
| (231,9; 142,9) | janela de munição | mantido |
| (0,0; 0,0) | sem alvo | mantido (posição (0,0) nunca é comparada) |

A captura do usuário 12_04_56 (batalha automática destacada) não é órfã: o botão está visível. Continua igual.
O construtor com `DisplayObject*` não foi chamado em nenhuma das janelas; o gancho dele está instalado, mas não
tem prova em janela.

Antes: captura do usuário `12_03_01` e `logs/g9/g93d/shots/D2-08-aim.png`.
Depois: `logs/g9/g93e/shots/E1-05-aim.png` e `E1-06-aim-later.png` (o círculo continua escondido 1,5 s depois).

## 4. Munição pelo teclado

Causa, pelo `logs/g9/run-manual.log` do usuário:
- 150 s: `1`/`2` na pausa do tutorial do HE foram descartados (`G6.4 ammo_1: ignored (hero not under control: paused
  or tactical mode)`). A seleção direta da G6.5 só age com o herói sob controle.
- 188 s: `1` em combate funcionou (o caminho direto estava certo).
- 222 s e 226 s: `Q` foi apertado logo depois de `TAB` / dentro do modo tático, onde o ponto do botão de munição
  é outro controle; o toque não abria nada.

Correção (tudo pela mesma via de toque de um clique):
1. Herói sob controle: `1–4` como antes (G6.5, direto).
2. Modo tático: `Q` e `1–4` ignorados, com linha no log.
3. Janela de munição aberta: `1–4` tocam a carta n.
4. Batalha pausada (dica no botão de munição): `1–4` tocam o botão de munição, esperam a janela abrir
   (`AmmoWindow::onOpen`, pelo menos 300 ms) e tocam a carta n. A seleção pendente é descartada em 3 s.
5. `Q` toca o botão de munição (abre a janela original); depois `1–4` escolhem a carta.

Na janela E1, só teclado:
```
468.4011 G9.3e ammo_2: hero not in control (paused) -> HUD ammo button tapped, card 2 pending
468.4899 G9.3e ammo window OPEN (AmmoWindow::onOpen)
468.8011 G9.3e ammo_2: ammo window opened -> card 2 tapped
468.9169 G9.3e ammo window closed (AmmoWindow::onClose)
468.9178 G6.6 ammo icon: HUD ammo button -> 'card_army_artillery2' (type 501, selected type changed)
```
O cronômetro voltou a correr (02:07 → 02:03) com HE ×70 (E1-27). Em combate: `1` 501→500, `2` 500→501
(G6.5); `Q` abriu a janela (E1-30) e `1` escolheu a carta; no modo tático, `Q` e `2` registrados como ignorados.

Texto: nenhuma mudança. A dica 2/76 ("Special Ammo … use them to quickly eliminate unarmored enemy groups") não
fala em tocar; o destaque do botão de munição não tem texto. Acrescentar "Press 2 / Q" seria texto novo, fora do
aprovado: fica como proposta.

As posições das cartas (x 285/521/758/994, y 400) foram medidas em 1280×720 e escalam com a janela, como os outros
toques. Não testado em outro tamanho de janela nem com munição AP/G.O.D. (o perfil novo só tem HE).

## 5. 2/60 e 2/97

- **2/60**: "Click the Quick Reload icon when it appears to quickly reload your weapon." aplicado (log E1 às 126,9 s
  e 136,5 s; captura E1-07).
- **2/97**: o único chamador é `Controls::update` (0xef6453), que só chega lá com `Game::tutorialBattleNum <= 0`.
  Por isso o passo não aparece em batalhas da campanha de treino (E1, E2: nenhuma chamada) e aparece na Skirmish.
  `Profile::viewTutorial(97)` já contou a visualização antes da chamada, e o retorno de `GameTutorial::add` não é
  usado, então devolver 0 é seguro. Janela E3 (cópia do perfil real com `tutorial97 = 0` e `tutorial166 = 0`, Skirmish):
  ```
  80.2893 G9.3e GameTutorial::add(97, 1) skipped (quick turn is off in the PC mode); caller=image+0xef6738
  80.3061 G9TEXT swap key=2/166/2: ... -> "Mouse sensitivity can be changed in the Options menu."
  ```
  Uma única chamada em 85 s (não repete a cada quadro). Depois veio a 158 e a batalha seguiu, com cronômetro
  correndo e tiros (E3-10-p6). Exit 0, `unimplemented imports actually called: (none)`.
  Ao fechar, a cópia ainda tinha 97 = 0 e 166 = 0: o jogo não grava no meio da batalha (vale para a 166, que não
  tem gancho). A gravação do "visto" depois do salto não foi demonstrada em disco.
- **2/13**: pendente, sem tecla nova (decisão do usuário).

## 6. Janelas de teste

| Janela | Perfil | Conteúdo |
|---|---|---|
| E1 | novo (`logs/g9/run-copy-E1`) | Hub, batalha 1 (círculos), batalha 2 (munição pelo teclado, modo tático), 2/60 |
| E2 | cópia do perfil real, 97 e 166 = 0 | missão da campanha: 97 não é chamado (`tutorialBattleNum > 0`); 166 mostrado |
| E3 | cópia do perfil real, 97 e 166 = 0 | Skirmish: 97 suprimido, 166 e 158 seguem |

Todas com exit 0. Anúncios recusados com NO THANKS (E2, E3); GET MORE, vídeo, ouro e loja não tocados; nenhuma
compra. Entrada pelo sistema (`SendInput`), não pela mão do usuário. Capturas: `logs/g9/g93e/shots/` (51).
Logs: `logs/g9/run-E1.log`, `run-E2.log`, `run-E3.log`.

Regressão de desempenho não repetida: as mudanças estão sob `#ifdef` e só tocam texto, dicas do tutorial e o
caminho das teclas de munição. Os executáveis anteriores não foram recompilados; a igualdade das outras builds foi
conferida pelo diff (só acréscimos sob `#ifdef G93E`), não por recompilação.

## 7. Integridade

Iguais antes e depois (`G9_3E_HASHES.sha256`, 79 linhas):
- `run/data/internal/data.fm` `001c6f96…`
- biblioteca x86-64 `51ab41be…`
- APKs `da065e15…` (main) e `142ae2b6…` (patch)
- `run/controls.ini` `47f81210…` e `run/mods.ini` `e8157ace…`
- `g82loader.exe` `de7b2e59…`, `g9text.exe` `3e9f7e6c…`, `g9diag*` (5 arquivos, iguais ao registro da G9.3d)

## 8. Em aberto

1. Teste com mouse e teclado do usuário.
2. Gancho do construtor `DisplayObject*` sem chamada observada.
3. Cartas de munição AP/G.O.D. e outros tamanhos de janela não testados.
4. Texto de tecla para o tutorial de munição (2/76): proposta, depende de aprovação.
5. 2/13 pendente.
