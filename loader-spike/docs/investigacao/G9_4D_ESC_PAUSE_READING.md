# G9.4d — Esc fecha a pausa da batalha: leitura (nada implementado)

Data: 2026-12-07. Só leitura (`src/platform.cpp`, `src/loader.cpp`, logs da G6.4, desmontagem da cópia x86-64
`51ab41be…`). **C** = lido; **I** = inferência; **ND** = não determinado.

## Hoje
- Esc é a ação `pause` (`controls.ini`). Com o herói sob controle, o carregador chama
  `Game3DControls::onPauseButtonTap` (ação 0x70) e a pausa abre (C, `platform.cpp:523-527`, `loader.cpp:816`).
- Com a pausa aberta, Esc vira AKEYCODE_BACK na fila de entrada; o jogo responde `handled=0` e nada acontece
  (C, `logs/g64/run-2.log:23840`).
- Motivo (C): no Android, o BACK que o nativo não trata vai ao Java (`onBackPressed`), que chama
  `Java_..._originOnBackBtn` (0xcd5d60) → `OriginApplication::osAddPendingBackBtnEvent` (marca um pedido, com trava).
  O carregador nunca chama essa função (C, nenhuma referência em `src/`). Por isso o Voltar não chega ao jogo.
- No jogo (C): `Layer2D::onDeviceBackButton` pega a janela do topo; se `shouldCloseOnDeviceBackButton` (`+0xe8d`, valor 1
  no construtor de `Window`; nenhuma escrita em `GamePauseWindow`/`PauseWindow`) → `onCloseButtonTap` → `close(true)`.
- `PauseWindow::close` = `GameAction` 0x71 (despausar). O botão RESUME (`GamePauseWindow::resume`) chama o mesmo
  `close(true)` (slot 0xa00). Mesmo caminho, sem conflito (C).
- Alt+Enter é tratado antes e nunca chega ao jogo; a pausa por perda de foco usa a mesma ação 0x70 (C).

## Riscos
- Esc com OPTIONS ou a confirmação de sair abertos por cima: o Voltar fecha a janela do topo, não a pausa (como no
  aparelho, I).
- Voltar fora da pausa (outros menus) hoje também não age (I); fica fora desta etapa.
- Leitor de `osAddPendingBackBtnEvent` na thread do jogo não lido (I: atendido no laço do aplicativo).
