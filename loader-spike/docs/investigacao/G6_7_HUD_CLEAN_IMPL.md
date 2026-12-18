# G6.7 — HUD limpo no modo PC

Data: 29/11. Build `build/g67loader.exe` = `build/g67loader-fix1-63214cf7.exe`, SHA-256 `63214cf71aa6d782fed546687617456c93b2546c351039fd4958a78f4a5c8841`.
**Situação: testada em janela real com entrada simulada. Sem aceite: falta o teste físico do usuário.**
A tecla é Scroll Lock (G6.6d); o pedido citava F1.

## Causa real da reexibição
- Rastreio em execução (`g67loader-trace-4a207260.exe`, `logs/g67/run-5.log`): `Controls::update` chama `DisplayObject::setVisibility` **todo quadro**, com valor absoluto, e apaga o nosso `decVisibility`. Retornos vistos: `0xef7833` (correr, escudo, mira e tiro) e `0xef7976` (escudo). `0xef7753` grava 0 no segundo botão de correr.
- Nenhuma chamada do jogo a `incVisibility`/`decVisibility` sobre esses botões apareceu no rastreio.
- Na `4fcdf0aa…` (`run-4.log`, 321–324 reescondidas por 5 s, todas antes do update), as capturas não mostraram piscada em correr, mira, escudo e pausa. **O botão de tiro ficou visível**: alfa 0 não o escondia e, em outra partida (run 5), ele não voltou ao desligar o modo PC (`10-build-4fcdf0aa-tiro-visivel.png`).

## O que mudou (só `src/loader.cpp`; diff `logs/g67/g67-loader.diff`)
- Um `decVisibility` por botão ao entrar no modo PC e um `incVisibility` ao sair, na thread do jogo, com `Game::controls` válido.
- O slot de importação de `setVisibility` é desviado **só na memória**. Para chamadas vindas de dentro de `Controls::update` e só para os botões escondidos, o valor gravado é o pedido pelo jogo menos 1.
- Removidos: alfa do `GameAttackStick` e o reescondimento por quadro.
- O tiro usa o mesmo contador: o construtor do próprio `GameAttackStick` chama `decVisibility` num dos layouts do jogo.
- `run_fire`, `src/platform.cpp`, munição, ícone e movimento: iguais (comparados com `src-before`).

## Correção de identidade
`+0xa08` não é pausa: é **Auto Play** (`icon_autobattle`, `autoPlayBtn`; o ↻ da tela). A pausa é `+0x980` (`icon_options`, a engrenagem do modo tático). Os dois ficam escondidos no modo PC, junto com o Command (`+0xa90`, o emblema azul). **Decisão aberta:** o Auto Play não estava na lista e não tem tecla de PC; se for para mantê-lo visível, sai da lista. A engrenagem também some no modo tático com o modo PC ligado; a pausa continua no Esc.

## Resultado (build 63214cf7; capturas em `logs/g67/evidence/`, originais em `shots-run6/` e `shots-run7/`)
| Item | Evidência |
|---|---|
| Antes (toque) / logo após / 5 s | `01`, `02`, `03`: os seis botões da tela somem e não reaparecem |
| Estabilidade | sete capturas seguidas (frames 1315–1332); 1.436 (run 6) e 2.078 (run 7) quadros medidos, **0** reaparições no contador |
| Tiro segurado 2 s | pente **24 → 15** (`04`, `05`); em cobertura, 24 → 19, com a soltura pelo botão |
| Modo PC desligado | `06` (0,6 s) e `09`: todos de volta; contadores iguais aos do início |
| Botões funcionam no toque | tiro 15→10, mira, escudo, correr, joystick, Command (modo tático) e engrenagem (pausa): `shots-run6/shot-14…20` |
| Continuam visíveis | vida, pente, munição, retícula, barra superior, avisos, recarga rápida (`07`), indicador de cobertura (`08`) |
| Movimento | W e mouse na run 6; W levou à cobertura automática na run 7 |

## Não demonstrado
- **QTE:** nenhum apareceu; o objeto não é tocado pela mudança.
- **Auto Play:** voltou à tela, mas não foi apertado, para não deixar o jogo disparar sozinho.
- `--move-touch` não foi rodado nesta build; foi testado o modo toque pelo Scroll Lock.
- Mouse e teclado físicos.

## Limite anterior à G6.7, não alterado
O **primeiro** disparo testado em cada abertura trava o jogo por cerca de 0,4 a 1 s. O prazo de 250 ms do contexto vence, o cursor é solto e o carregador solta o gatilho: sai 1 tiro (25 → 24) e é preciso clicar de novo. A build `g66loader-g66d-09734ba1.exe` fez o mesmo (`run-8-g66d.log`: 25 → 24, depois 24 → 15). Não corrigi porque o pedido proíbe mexer no tiro.

## Correções do que eu disse antes
- O "tiro quebrado" das rodadas 2 e 3 era essa travada. Nem visibilidade nem alfa era a causa; minhas duas explicações estavam erradas.
- "Os botões não voltam" (run 3): a captura foi pedida junto com a tecla que religava o modo PC. Mas o alfa impedia, sim, a volta do botão de tiro (run 5).
- A piscada era só uma suspeita; não apareceu em captura.

## Munição especial e `data.fm`
- Munição selecionada em todas as rodadas (4 a 8): só 500 (comum). HE 84 e AP 35 iguais no início das cinco batalhas; nenhuma troca de tipo no log.
- Cópias: `logs/g67/data.fm-before-run4/5/6.bak`, `-after-run4/6/7/8.bak`. O jogo gravou o próprio progresso em `data.fm`.

## Integridade
Biblioteca e APKs com hash igual ao início (`inputs-after.sha256`). `run/controls.ini` inalterado. Saída 0 nas rodadas 4 a 8; nenhum import sem implementação. AGENTS.md não alterado. Sem commit, push ou upload.
`build/g66loader.exe` (`c0c5fff8…`) não é a G6.6: foi recompilado por engano em sessão anterior. A G6.6d está em `build/g66loader-g66d-09734ba1.exe`.

## Teste físico
`.\build\g67loader.exe --log logs\g67\run-user.log --seconds 3600`
1. Batalha: os botões não aparecem. Segure o botão esquerdo (no primeiro disparo, clique de novo).
2. Scroll Lock: todos voltam e respondem ao clique. Scroll Lock de novo: somem.
