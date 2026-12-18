# G9.8 — Menu de pausa removido: abrir Opções direto + botão `RETREAT` em batalha

Data: 2026-12-11  
Build: `build/g98.exe` (`f1e2b9aebe5349c1cfece576a9cd27bc5f223f7ac53b022396d57ca4fbe64044`, alvo `OUT=g98` com `-DG98` sobre `-DG96D3C`).  
Status: **entregue para aceite da G9.8** (sem reskin visual; G9.9 não iniciada).

## 1. O que entrou na G9.8 (somente acréscimos sob `#ifdef G98`)

- **Novo módulo `loader-spike/src/g98.cpp`** (9 ganchos de vtable conferidos antes da troca):
  - `PauseWindow::onOpen` (`0x16b4fb0`) e `Game3DPauseWindow::onOpen` (`0x1669ef8`): executam o `onOpen` original (que pausa a batalha via `GamePauseWindow::pause()`) e enfileiram a abertura de `OptionsWindow` (`GamePauseWindow::openOptions`, `0x1128fd0`) para o quadro seguinte (`g98_frame()`), garantindo que `OptionsWindow` abra **por cima** de `PauseWindow` com o fundo escuro correto e sem mostrar o menu intermediário.
  - `OptionsWindow::onClose` (`0x16b1008`) / `GameOptionsWindow::onClose` (`0x1683460`): ao fechar `OptionsWindow` por **Esc** ou **`CONTINUE`**, fecha também a `PauseWindow` subjacente (`Window::close`, `0xd7dee0`), disparando `GamePauseWindow::unpause()` e retomando o jogo.
  - `PauseWindow::onClose` (`0x16b4fd8`): quando a própria `PauseWindow` fecha (ex.: após confirmação de **`RETREAT`**), fecha também qualquer `OptionsWindow` aberta para não restar sombra atrás da tela de resultado (`DEFEAT!`).
  - **Botão `RETREAT` somente em batalha (`OptionsWindow::onOpen` `0x16b0fe0` / `0x1683438`):** cria um `LabelButton` (`OptionsList::getButton`, `0x105b4d0`) nomeado `"g98:retreat"`, posicionado no rodapé à esquerda de `CONTINUE` (`x = SW - 175 u`, `y = 4 u`) quando em batalha e oculto fora da tela (`-9999, -9999`) no Hub/mapa. Clicar (`LabelButton::onRelease`, rota B em `g96d.cpp`) chama `GamePauseWindow::quit(cur, nullptr)` (`0x1128e40`), abrindo a janela original de confirmação (`ARE YOU SURE YOU WANT TO RETREAT?`).
  - Limpeza segura de ponteiros nos destrutores `OptionsWindow::~OptionsWindow` (`D2`/`D0`).
- **Acréscimos mínimos:** `src/g96d.cpp` (encaminhamento de `"g98:"` na rota B e chamada de `g98_frame()`), `src/loader.cpp` (`g98_install`), `build.sh` (alvo `OUT=g98`).
- **Ordem do `Esc` e tela tática preservadas:** na tela tática, o 1º `Esc` continua saindo do modo tático; com `PC CONTROLS` aberto por cima de Opções, o `Esc` fecha primeiro `PC CONTROLS` (com `ESC AGAIN TO DISCARD` se houver alterações pendentes), depois `OptionsWindow` e então retoma o jogo. `GENERAL` continua na aba nativa do jogo (nada grava em `data.fm` pela nossa janela).

## 2. Testes na janela real (`T98a` → `T98f`)

Todos rodados sem pedir foco, com aviso prévio ao usuário, em cópias isoladas do perfil e de `controls.ini`, sem rede e sem Google Play:

- **`T98a`** (`g98-T98a-66563d42.exe`, preservada em `logs/g9/g98/`): revelou que abrir `OptionsWindow` dentro de `PauseWindow::onOpen` colocava `OptionsWindow` abaixo de `PauseWindow` na pilha (corrigido adiando `openOptions` para `g98_frame()` no quadro seguinte).
- **`T98d`** (`g98-T98d-9f7d345d.exe`, preservada em `logs/g9/g98/`): revelou que após `RETREAT` confirmado, `OptionsWindow` permanecia visível atrás de `DEFEAT!` (corrigido adicionando `PauseWindow::onClose` para fechar `OptionsWindow`).
- **`T98e` + `T98f`** (`build/g98.exe`, `f1e2b9ae…`, **exit 0** em ambos):
  - **Hub — engrenagem → Opções direto sem `RETREAT`:** `T98e-01-hub-direct-options.png` (`RETREAT` ausente).
  - **Hub — ordem do `Esc` com `PC CONTROLS` aberto:** `T98e-02-hub-after-pccontrols-esc.png` (`RELOAD=Z` → 1º Esc armou `ESC AGAIN TO DISCARD`, 2º Esc fechou só `PC CONTROLS` voltando a `CONTROLS`) → `T98e-03-hub-back-via-esc.png` (3º Esc fechou `OptionsWindow` e retornou ao Hub).
  - **Hub — `CONTINUE`:** `T98e-04-hub-back-via-continue.png` (retornou ao Hub).
  - **Batalha — `Esc` abre Opções direto com `RETREAT` à esquerda de `CONTINUE`:** `T98f-02-battle-options-after-6s.png`.
  - **Batalha realmente pausada com Opções aberta:** relógio em `02:07` antes da pausa (`T98f-01-battle-before-pause.png`), permaneceu **13,5 s** de relógio real com Opções/diálogo abertos (`48,31 s` → `61,85 s` no log) e retomou em **`02:06`** logo após `CONTINUE` (`T98f-05-battle-after-continue.png`).
  - **`RETREAT` confirmação e cancelamento:** `T98f-03-retreat-confirm-dialog.png` (`ARE YOU SURE YOU WANT TO RETREAT?`) → `Esc` cancelou e voltou exatamente para `OptionsWindow` ainda pausada (`T98f-04` idêntico a `T98f-02`).
  - **Batalha — retomada por `CONTINUE` e por `Esc`:** `T98f-05-battle-after-continue.png` e `T98e-10-battle-resumed-esc.png`.
  - **`RETREAT` confirmado voltando ao mapa limpo:** `T98e-11-battle-defeat-clean.png` (`DEFEAT!` limpo, sem sombra de `OptionsWindow`) → `T98e-12-map-after-retreat.png` (retorno ao mapa estratégico).

## 3. Integridade e evidências

- Diff completo: `logs/g9/g98/G9_8.diff` (264 linhas).
- Hashes da entrega: `logs/g9/g98/G9_8_HASHES.sha256`.
- Arquivos protegidos: **119/119 OK** (`logs/g9/g98/after/PROTECTED_CHECK.txt`).
- Pasta de referência `kroma-studio`: **28/28 OK** (`logs/g9/g98/after/KROMA_CHECK.txt`).
- Sem commit, push ou upload. Parado aguardando aceite da G9.8 antes de qualquer reskin visual (G9.9).
