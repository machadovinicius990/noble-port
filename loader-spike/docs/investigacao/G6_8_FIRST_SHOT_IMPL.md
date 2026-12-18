# G6.7b (↻ visível) e G6.8 (primeiro tiro)

Data: 29/11. Duas builds separadas, uma mudança em cada.
**Situação: testadas em janela real com entrada simulada. Sem aceite: falta o teste físico do usuário.**

| Etapa | Build | SHA-256 | Arquivo mudado |
|---|---|---|---|
| G6.7b | `build/g67loader.exe` (cópia `g67loader-autoplay-5f191c13.exe`) | `5f191c134fcaf2d41c1e3ebd176317567380a80804e70f59c75e28bec06037f7` | `src/loader.cpp`, 1 linha removida |
| G6.8 (inclui a G6.7b) | `build/g68loader.exe` (cópia `g68loader-04e6e1a4.exe`) | `04e6e1a47d89b4b5048bf499f2870bab58b9cbed7d2be5828ff8d8e4da1af11e` | `src/platform.cpp` (e nome da saída no `build.sh`) |

Capturas: `logs/g68/evidence/`. Diffs: `logs/g67b/g67b-loader.diff`, `logs/g68/g68-platform.diff`.

## G6.7b — o ↻ (Auto Play)
- `+0xa08` saiu da lista de botões escondidos. Correr, mira, escudo, tiro, Command e pausa (e o joystick) continuam nela.
- O pedido dizia "aparece no modo PC" e "some/volta junto com os outros": como ele fica visível no modo PC, o Scroll Lock não o altera. Ele está na tela nos dois modos; os **outros** somem e voltam (`01`, `02`, `03`).
- No modo PC o cursor fica preso; o ↻ é visível, mas só se clica com o cursor livre (modo tático ou modo toque). Ele não foi apertado nos testes.
- Nada de alfa nem de código de tiro.

## G6.8 — primeiro tiro
**Causa:** o primeiro disparo trava a thread do jogo. O contexto da batalha passa de 250 ms, o carregador entende "fora da batalha" e solta o gatilho.
**Mudança (só o gatilho):**
- se o contexto apenas envelheceu (o jogo não o declarou inválido), o gatilho fica segurado, por até 3 s;
- o mouse é capturado nesse período, para a soltura do botão sempre chegar;
- solta na hora se o botão for solto, se a captura for perdida, ou em pausa, modo tático, perda de foco, janela minimizada, modo PC desligado ou fechamento;
- cursor, movimento, mira e `run_fire`: sem mudança. Durante a travada o cursor ainda é liberado e preso de novo, como antes. Se W estiver segurado nela, o movimento também é interrompido, como antes.

| Teste (processo novo, primeiro disparo) | Pente | Log |
|---|---|---|
| Segurar 2 s, botão pelo sistema (`SendInput`) | **25 → 15** (antes: 25 → 24) | `run-1.log`: `trigger kept`, solta só no `fire up` |
| Segurar 2 s de novo | 15 → 6 | `run-1.log` |
| Clique de 0,3 s; não houve travada > 250 ms | 25 → 23, parado depois | `run-2.log` |
| Esc dentro da travada | virou "Voltar", como já acontecia fora do contexto; continuou atirando até o botão subir e parou: 7, 7 | `run-3.log` |
| Soltar dentro da travada | 25 → 24, parado depois | `run-4.log` |
| Esc com o gatilho retido | soltou na pausa; depois de RESUME ficou em 19, 19; novo disparo 19 → 10 | `run-5.log` |
| Perder o foco (Bloco de Notas) com o gatilho retido | soltou; 19, 19, 19 | `run-6.log` |
| Botões por toque | tiro 25 → 17, mira, escudo, joystick, correr, Command, engrenagem (pausa) | `run-7.log`, `shots-run7/` |
| Volta ao modo PC e tiro de 2 s | 17 → 8 | `run-7.log` |

HUD na build final: em todas as rodadas, 0 reaparições dos botões escondidos. O pente foi lido nas capturas.

## Munição especial e `data.fm`
Só a munição 500 (comum) foi selecionada; HE 84 e AP 35 iguais no início das sete partidas da G6.8 e na da G6.7b. Cópias antes e depois: `logs/g67b/data.fm-before/after.bak`, `logs/g68/data.fm-before.bak` e `data.fm-after-run1…7.bak`.

## Não demonstrado
- Mouse e teclado físicos.
- Limite de 3 s em si e perda de captura para outra janela.
- Batalha que termina com o gatilho retido.
- QTE e `--move-touch`, como na G6.7.

## Integridade
Biblioteca e APKs com hash igual (`logs/g68/inputs-after.sha256` × `logs/g67/inputs-before.sha256`); só o `data.fm` mudou, gravado pelo jogo. `run/controls.ini` igual. Saída 0 em todas. AGENTS.md não alterado. Sem commit, push ou upload.

## Teste físico
`.\build\g68loader.exe --log logs\g68\run-user.log --seconds 3600`
1. Entre na batalha e, no primeiro disparo, segure o botão esquerdo: deve repetir. Ao soltar, deve parar.
2. Scroll Lock: os botões voltam; de novo: somem, e o ↻ fica.
