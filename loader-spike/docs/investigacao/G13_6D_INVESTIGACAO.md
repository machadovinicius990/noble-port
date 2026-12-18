# G13.6d-INV — Investigação pré-implementação (somente leitura)

Data: 2026-12-18  
Legenda: **C** = confirmado por leitura/execução; **I** = inferido; **ND** = não determinado.

## 1. Movimento no Auto Battle (`W, A, S, D` e setas) — `C`
- **Teste isolado (`logs/g13/g13_6d_inv/run-inv1.log`):**
  - Ao ligar Auto Battle (`t=51.2848`, `Controls::onAutoPlay`), o `battle context ON` (`why=0x0`) permanece **ativo** e `G6.9 hero heading` passa a ser controlado pela IA (`-12.1 -> -15.8 -> -3.8 -> 20.9`).
  - Pressionar `W` (`t=53.41..54.41`) e `A` (`t=54.96..55.95`) ainda registra `controls: move_forward/move_left` em `platform.cpp` e envia `Keyboard::onKeyDown/Up` (`27/23/5/8`), **sem** retomar o controle manual enquanto o Auto Battle está ligado; ao desligar (`t=58.0840`), o controle normal retorna.
- **Mecanismo (`I` / `C`):** em `Game3DEnvironment` / `Controls`, o modo `autoPlay` assume a direção/movimento do herói pela IA durante o Auto Battle (a flag interna exata no `.so` que ignora a entrada manual de `0x64` durante `autoPlay` não foi aberta por completo — `ND` do endereço específico, mas o comportamento foi **confirmado por execução**).

## 2. Tecla `SHIFT` hoje e no Auto Battle — `C`
- **Onde está:** `platform.cpp:210, 226, 293, 719` (`A_RUN`, padrão `VK_SHIFT`, enfileira `GC_RUN`); `loader.cpp:713, 838` (`Controls::onRun` at `0xefd490`).
- **O que faz:** alterna a corrida automática (`GameAction 0xc8`) na batalha.
- **No Auto Battle (`run-inv1.log:56.52`):** pressionar `SHIFT` durante o Auto Battle ainda enfileira e chama `G6.4 run: Controls::onRun` (não muda velocidade do jogo nem é bloqueado pelo Auto Battle). **Não** é usado para velocidade do jogo (`1x/2x/3x`).

## 3. Botões de visão (`Controls+0xa98`, `0xaa0`, `0xaa8`) — `C` / `I`
- **a) Quando aparecem e o que fazem (`C`):**
  - `Controls+0xa98` (`leftTargetBtn`, `pos=(54, 160)`), `Controls+0xaa0` (`rightTargetBtn`, `pos=(464, 160)`) e `Controls+0xaa8` (`selfTarget`, `pos=(284, 49)`).
  - Em `Controls::onAutoPlay` (`0xEFD980`) são manipulados diretamente (`+0xB5: 0xAA0`, `+0xD5: 0xAA8`, `+0x10E: 0xAA0`, `+0x12B: 0xAA8`).
  - As setas laterais (`0xa98`, `0xaa0`) chamam o slot de vtable `0xca0` = `Controls::onQuickTarget` (`0xefd8a0`, `G6_9_ARROWS_IMPL.md:7`); no Auto Battle, os 3 botões permitem alternar a unidade/câmera observada (esquerda, direita, próprio herói/abaixo).
- **b) Por que `G6.7` (`loader.cpp:448`) esconde `0xa98` e `0xaa0` no modo PC (`C`):**
  - Em `G6_9_ARROWS_IMPL.md` (`L6–L10`), no modo TPS normal as setas `leftTargetBtn` / `rightTargetBtn` serviam como atalho de toque para girar a câmera para o próximo alvo. Como no PC o jogador usa o mouse para mirar, o `G6.7` (`kHudHide[]`) aplicou `decVisibility` permanente nelas no modo PC. **Efeito colateral:** isso também esconde `0xa98` e `0xaa0` quando o Auto Battle tenta mostrá-las!
- **c) Relação com `G6.9` (`C`):** são exatamente os mesmos objetos (`Controls+0xa98` e `+0xaa0`). Não há função duplicada; no modo TPS normal ficam escondidas intencionalmente, mas **durante o Auto Battle** deveriam ficar visíveis (ou serem restauradas com `incVisibility` ao entrar no Auto Battle e escondidas de novo ao sair).

## 4. Velocidade (`Controls::onGameSpeed`, `Controls+0xa30`) — `C` / `I`
- **Símbolo:** `_ZN8Controls11onGameSpeedEP5Event` (`0xEFDD80`).
- **Botão no HUD:** `Controls+0xa30` (`pos=(23, 297)`, `vis=0` fora do Auto Battle, referenciado em `Controls::onAutoPlay+0x279`). *(Nota: `G6_3_PC_COMMANDS_SPEC.md:255` citava `+0xa20`, mas o dump ao vivo em `run-autobattle.log` confirmou `+0xa30` em `(23, 297)` e `+0xa20` em `(23, 138)`).*
- **Funcionamento (`C`/`I`):** `onGameSpeed` lê o float `Controls+0x9bc` no prólogo (`f3 0f 10 87 bc 09 00 00`) e alterna o multiplicador de velocidade (`1x -> 2x -> 3x -> 1x`) atualizando o texto/ícone do botão; aceita chamada direta (`onGameSpeed(ctl, nullptr)`) ou despacho de evento em `Controls+0xa30`.

## 5. Evento nativo de botão (`Auto Battle` e tutorial) — `C`
- **Fluxo nativo (`run.log` + `.so`):** `Button::onInput` -> `Button::createAndDispatchButtonEvent(int, InputEvent*)` (`0xE17EA0`) -> `EventDispatcher::dispatchEvent(Event&)` (`0xE3A5D0` / `EventDispatcher::dispatchEvent(int, EventDispatcher*)` em `0xE39320`).
- **Por que `Z` não fechava o tutorial (`C`):** `Controls::onAutoPlay(ctl, nullptr)` chama só o handler da `Controls`, pulando os listeners anexados ao próprio `Button` (`Controls+0xa10` / `0xa08`), onde o `GameTutorial` escuta o toque do botão.
- **Uso seguro (`C`):** `g122_strategic.cpp:161–162` já constrói `Event(0, btn)` via `_ZN5EventC1EiP15EventDispatcher` + `_ZN5EventD1Ev` e chama o handler, ou pode-se chamar `EventDispatcher::dispatchEvent(0, btn)` (`0xE39320`) diretamente no `Button*` (`Controls+0xa10`), o que notifica tanto `Controls::onAutoPlay` quanto o `GameTutorial`.
- **Risco:** baixo fora do tutorial; no tutorial, como `Z` já está bloqueado enquanto `isWindowOpen(true)` (`AlertWindow` aberto), não há risco de repetir o crash `0xC0000005` do `GameTutorial::add`. Evitar chamar `onAutoPlay` E `dispatchEvent` juntos (para não ter duplo disparo).

## 6. Menu de editar botões (`G9.6d`) e conflitos por contexto — `C`
- **Como funciona hoje (`g96d.cpp:381–386, 697–708, 780–804`):** já existe `same_conflict_scope(a, b)` separando o escopo **Jogo** (`!is_dir || is_dir_toggle`) do escopo **Director Mode** (`is_dir`). Dentro do mesmo escopo, a detecção é global (não permite duas ações de jogo com a mesma tecla).
- **Esforço para separar contexto Auto Battle (`I`):** **baixo a médio** (~30–50 linhas em `g96d.cpp` + `platform.cpp`): adicionar um flag `is_autobattle` em `PendingRow`, ajustar `same_conflict_scope` para que ações exclusivas de Auto Battle (visão `left/right/down` e `game_speed`) não conflitem com movimento (`move_left/right/back`) ou `run` (`SHIFT`), e em `platform.cpp` rotear `A/S/D` (ou `SHIFT`) para a ação de Auto Battle apenas quando Auto Battle estiver ativo.
- **Arquivos afetados:** `g96d.cpp` (`label_of`, `PendingRow`, `same_conflict_scope`), `platform.cpp` (`Act`, `g_act_name`, `g_bind_default`, `g_cmd_name`, `action()`, `load_bindings()`), `loader.cpp` (`run_pc_commands`, `G6.7` visibilidade de `0xa98`/`0xaa0` durante Auto Battle), `g93f.cpp` (rótulos nos botões).

## 7. `V` do melee (`Squad::showMeleeLabel` e `Squad::onMeleeButton`) — `C` / `I`
- **Por que não funcionou no teste físico (`C`/`I`):**
  1. Em `loader.cpp:851`, exigimos `mvis > 0` lendo `*(int32_t*)(mbtn + 0x570)`. Porém, no scan de `Squad::showMeleeLabel` (`0xF12540`), `+0x570` **não** é usado — o botão `Squad+0x740` controla visibilidade/fade por `alpha` (`+0x2b8` e `+0x2b0`). Se `+0x570` do `mbtn` for `0` (ou se a visibilidade estiver no pai), `loader.cpp` ignora `V` (`vis=0`).
  2. Além disso, `g93f.cpp` só aplicava o hook quando `Squad::showMeleeLabel` era chamado **e** `is_button(btn)` passava (`Squad+0x740` pode não ter vtable de `0xc80` bytes ou `Squad::onMeleeButton(sq, nullptr)` precisar de verificação da instância `sq` / `vtable[0xa30/8]`). Diagnóstico exato do `vis` vs `is_button` só pode ser fechado com log em encontro melee (`ND` até rodar um encontro).

## 8. Gráficos no máximo por padrão — `C`
- **Opções mapeadas em `loader.cpp:1239–1246` e `G7_10_GHIDRA_READING.md`:**
  | Opção | Valores | Máximo | Atual com `start_quality = ultra` | Observação |
  |---|---|---|---|---|
  | `lighting` (LIGHTING) | `0` Low, `1` High | `1` (High) | `1` (quando `device_memory=real`) | Seguro; ativo |
  | `resolution` (RESOLUTION) | `0` Low, `1` Med, `2` High | `2` (High) | `2` (quando `device_memory=real`) | Seguro; ativo |
  | `n_shadows` (SHADOWS) | `0..4` | `4` | `4` (quando `device_memory=real`) | Seguro; ativo |
  | `groundPropLevel` (LEVEL DETAIL) | `0` Off, `1` Half, `2` Full | `2` (Full) | `2` (via `ground_props_start`) | Seguro; ativo |
  | `ssao` (SOFT SHADOWS) | `0` Off, `1` On | `1` (On) | **`0` (Off, travada)** | **Instável/inerte no PC** (`G7_10`: caminho Mali; manter Off) |
- **Onde são lidas/gravadas (`C`):** preferências do jogo/`data.fm` do perfil + `run/graphics.ini` (`start_quality = ultra` ou `saved`, `device_memory = real`).
- **Mudança para perfil novo apenas (`C`):** hoje `g77_apply_options` (`loader.cpp:1242`) força `kMax` em **todo início** se `start_quality = ultra`. Para aplicar apenas a perfis novos/sem configuração sem sobrescrever escolhas salvas, basta aplicar `kMax` somente quando o perfil ainda não tem escolhas gravadas (ou ajustar o padrão ao criar perfil novo).

---

## Recomendação técnica
1. **Teclas:**
   - **Se quiser manter o padrão `A, S, D` (visão) + `SHIFT` (velocidade) no Auto Battle:** funciona bem porque no Auto Battle a IA assume o movimento (`C` pelo `run-inv1.log`), **mas** exige estender `same_conflict_scope` em `g96d.cpp` e roteamento contextual em `platform.cpp` (risco médio: jogador pode querer usar `SHIFT` para corrida fora do Auto Battle; sem conflito no menu se isolado em escopo próprio).
   - **Alternativa sem conflito e sem risco:** **`J` (esquerda), `K` (baixo), `L` (direita)** e **`T` (ou `B`) para velocidade**, ou **ambos** (se você aprovar o escopo contextual para `A/S/D` + `SHIFT`).
2. **Evento do botão (`Z` e novos):** despachar via `EventDispatcher::dispatchEvent(0, btn)` no `Button*` visível (`Controls+0xa10` para Auto Battle, `0xa30` para velocidade, `0xa98/0xaa0/0xaa8` para visão), garantindo que o `GameTutorial` e o `Controls` recebam o toque sem duplo disparo.

## Integridade (`C`)
- `protected_diff=0` (`238/238`), `kroma_diff=0` (`28/28`), `E:\noble_portable` ausente (`False`). Nenhum código ou pacote alterado.
