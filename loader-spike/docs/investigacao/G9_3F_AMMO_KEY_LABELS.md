# G9.3f — rótulos de tecla na munição (modo PC)

Data: 2026-12-06. Responsável: Claude (Opus 5.5). Base aceita: G9.3e (`build/g93e.exe` `0d12c118…`).
Status: **entregue para aceite, sem aceite.** Sem commit, push ou upload.

## 1. Resumo

| Item | Resultado | Evidência |
|---|---|---|
| Rótulo da tecla no botão de munição do HUD | "Q" no canto superior esquerdo do botão, sem cobrir o ícone nem a contagem (x70) | F4-06, F4-09, F4-11, F6-08 |
| Rótulos nas 4 cartas da janela de munição | "1" "2" "3" "4" no canto inferior esquerdo de cada carta, sem cobrir título nem descrição | F3-16, F6-11 |
| Texto 2/76 | "… devastate an entire enemy squad! Press Q to open ammo or 2 for HE." | F4-08 |
| Tecla remapeada (ammo = Z, ammo_2 = 7) | HUD "Z", cartas 1 / **7** / 3 / 4, texto "Press Z … or 7 for HE.", Z abriu a janela e 7 escolheu HE | F5-07, F5-09, F5-10 |
| Modo toque (Scroll Lock) | rótulo some; volta ao religar o modo PC | F6-09, F6-10 |

Executável final: `build/g93f.exe` `f023e242065cc5566cb4d27b7fb34818e2cb76c74135e2f4008f83d7ff0371d7`.
Tentativas intermediárias preservadas: `g93f-try1-5d6ad83a.exe` (posição padrão), `g93f-try2-1f9df72b.exe`
(mesma posição para HUD e cartas), `g93f-try3-f64c4fc3.exe` (log repetido a cada quadro no modo toque, §5).
`g82loader.exe`, `g9diag*`, `g9text.exe` e `g93e.exe` com hash igual (§7).

## 2. Leitura antes de editar

Pedida pela tarefa: o botão e as cartas já têm um campo de rótulo aproveitável? **Sim, sem criar elemento novo.**

- O `Button` do jogo tem o sistema de rótulo de tecla da versão desktop: `Button::bindHotKey` (slot 0xc30) grava o
  código da tecla em `+0x6c4`; `Button::updateHotKeyLabel` (slot 0xc78) copia a caixa-modelo `Button::hotKeyLabelBox`
  (criada sempre em `Application::Application`, estilo de texto "hotKeys") e escreve o nome
  `Keyboard::keyNames[código]`. O rótulo só aparece com `Keyboard::isAvailable` ligado (o carregador liga no modo PC,
  G6.6).
- O botão de munição do HUD (`Controls+0xa28`) já é ligado pelo jogo à ação "Ammo Select" (`bindToInputAction`,
  `Controls::init` 0xeee31f). No perfil essa ação tem tecla −1, por isso o rótulo nunca aparecia.
- As cartas da `AmmoWindow` são `CWUIButton` (subclasse de `Button`), guardadas em `std::map<tipo, botão>` em
  `AmmoWindow+0xf08`; o tipo (500–503) também fica em `botão+0x880`.
- Posição (`Button::alignHotKey`, lido em `Button::draw`): h 2 = borda esquerda, 3 = direita, 6 = centro; v 0/1 = as
  duas bordas verticais, 6 = centro; com "registro" a caixa se alinha pelo mesmo canto.

Decisões de segurança:
- `Profile::inputActions` **não é alterado** (são dados do perfil, podem ir para o `data.fm`). O rótulo é posto
  direto nos objetos dos botões.
- `bindHotKey` também faz o motor apertar o botão quando o teclado do motor recebe aquela tecla. O carregador só
  envia ao motor W/A/S/D (G6.6); uma tecla de munição remapeada para uma delas não recebe rótulo (verificado só por
  leitura do código, não em janela).

## 3. O que mudou

Só memória do processo; todas as mudanças sob `#ifdef G93F` (build `g93f`). Diff `logs/g9/g93f/G9_3F.diff`
(157 linhas acrescentadas, 0 removidas), contra as cópias em `logs/g9/g93f/before/`. `platform.cpp` não mudou.

| Arquivo | Mudança |
|---|---|
| `src/g93f.cpp` (novo) | código da tecla = posição em `Keyboard::keyNames` do texto de `platform_action_key_text()`; `bindHotKey` + `alignHotKey` + `updateHotKeyLabel`; estado por botão (uma chamada e uma linha de log por mudança) |
| `src/loader.cpp` | chamada por quadro de batalha (botão do HUD) e instalação |
| `src/g93e.cpp` | no `AmmoWindow::onOpen` já ligado pela G9.3e: rótulos das cartas |
| `src/g9text.cpp` | regra 2/76: acrescenta "Press {ammo} to open ammo or {ammo_2} for HE." |
| `build.sh` | alvo `OUT=g93f` |

A ação se chama `ammo` em `controls.ini` (o pedido citou `ammo_menu`).

Posições finais: HUD no canto superior esquerdo (o inferior esquerdo cobria o ícone, F3-15/F3-17); cartas no canto
inferior esquerdo (livre de título e descrição, F3-16). O tamanho é o da caixa original do jogo (pequeno).

## 4. Janelas de teste

Todas em cópias do perfil real (`logs/g9/run-copy-F*`), entrada pelo sistema (`SendInput`), exit 0,
`unimplemented imports actually called: (none)`.

| Janela | Conteúdo |
|---|---|
| F1 | primeira build: rótulo "Q" na posição padrão, fora da borda direita e cortado pela tela (F1-08) |
| F2 | sem resultado: cliques cedo demais na tela de oferta (§6) |
| F3 | Skirmish: HUD no canto inferior esquerdo (cobre o ícone), janela de munição com 1–4, tecla 2 → HE |
| F4 | missão 2 (treino) com `tutorial76 = 0` na cópia: texto 2/76 com Q e 2, destaque do botão com rótulo, tecla 2 na pausa → HE |
| F5 | remapeamento numa pasta de teste própria (`logs/g9/g93f/remap/run/`, ammo = Z, ammo_2 = 7): texto, HUD, cartas, Z e 7 |
| F6 | build final: modo PC ligado/desligado/ligado e janela de munição |

O passo 76 só aparece em batalha de treino (`Game::tutorialBattleNum > 0`, lido em `Controls::update` 0xef7879);
por isso foi testado na missão 2, não na Skirmish.

O `run/controls.ini` real não foi tocado: o remapeamento usou uma cópia numa pasta separada (o processo rodou com essa
pasta como diretório atual).

## 5. Defeito achado e corrigido

Na F5, com o modo PC desligado, o rótulo sumia na tela mas a chamada e a linha de log se repetiam a cada quadro.
Causa: `Button::bindHotKey` não faz nada com `Keyboard::isAvailable` = 0. Correção: estado por botão; no modo toque
só `updateHotKeyLabel` (que esconde o rótulo nesse estado). F6: três linhas no total (mostrado, escondido, mostrado).

## 6. Correção do meu relatório anterior

Na primeira tentativa (F2) eu disse que os cliques podiam ter caído na janela do Brave. Estava errado: a consulta que
usei não achou a janela do jogo e olhou o canto (0,0) da tela. A conferência certa (F3) mostrou o jogo em primeiro
plano e nada por cima; os cliques chegaram ao jogo (`handled=1` no log) cedo demais, antes de a tela de oferta aceitar
toques. O roteiro agora espera 8 s antes de recusar a oferta.

## 7. Integridade

Iguais (`G9_3F_HASHES.sha256`, 143 linhas): `data.fm` real `001c6f96…`, `run/controls.ini` `47f81210…`,
`run/mods.ini` `e8157ace…`, biblioteca `51ab41be…`, APKs `da065e15…` e `142ae2b6…`, `g82loader.exe`,
`g9text.exe`, `g93e.exe`, `g9diag*`. Ofertas recusadas com NO THANKS; nenhuma compra, anúncio, AP ou ouro.

## 8. Em aberto

1. Teste com teclado e mouse do usuário.
2. Tecla de munição remapeada para W/A/S/D: sem rótulo por segurança; só leitura de código.
3. Teclas sem nome na tabela do motor (botões do mouse, por exemplo) ficam sem rótulo (registrado no log).
4. Rótulo pequeno (tamanho original da caixa do jogo); não foi ampliado.
5. 2/13 continua pendente.
