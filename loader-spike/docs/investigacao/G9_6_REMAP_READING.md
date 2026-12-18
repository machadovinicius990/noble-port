# G9.6 — Remapeamento de teclas: leitura (nada implementado)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Só leitura:
- fontes do carregador;
- desmontagem da cópia x86-64 (`51ab41be…`);
- uma abertura de medição numa cópia do perfil (`logs/g9/g96/run-copy-R1`, `build/g95.exe`, saída 0, sem rede e sem
  Google Play).

O `controls.ini` continua sendo a fonte das teclas. Sem código, build, commit, push ou upload.
**M** = medido em janela/log; **C** = lido no código; **I** = inferência; **ND** = não determinado.

## 1. Como as teclas são lidas hoje (C, `src/platform.cpp` 147–310)

- **Leitura:** `run/controls.ini` (formato 2), lido **uma vez, na abertura** (`load_bindings`). Não há recarga
  durante o jogo.
- **Arquivo ausente:** é criado com os padrões.
- **Formato:** `ação = TECLA[, TECLA…]`; vazio = sem tecla.
- **Nomes de tecla aceitos:** A–Z, 0–9, F1–F12, SPACE, SHIFT, CTRL, ALT, TAB, ESC, ENTER, setas, MOUSE1–3, APOSTROPHE,
  SCROLLLOCK.
- **Tecla com nome errado:** a ação mantém o padrão (log `unknown key`). Ação desconhecida: ignorada.
- **Mudança de tecla hoje:** só pelo comando `bind` do canal de teste, que grava o arquivo.

| Ação (`controls.ini`) | Padrão | O que faz |
|---|---|---|
| move_forward / back / left / right | W/↑, S/↓, A/←, D/→ | movimento do herói (joystick do jogo) |
| fire | MOUSE1 | atirar |
| aim | MOUSE2 | mirar |
| reload | R | recarregar |
| take_cover | C | sem toque no jogo (a cobertura é automática; G6.1) |
| jump_cover | SPACE | pular a cobertura (toque duplo do original) |
| run | SHIFT | correr |
| ammo | Q | abrir a janela de munição |
| ammo_1 … ammo_4 | 1 … 4 | munição direta |
| command | TAB | modo tático |
| pause | ESC | pausa da batalha |
| melee_critical / melee_block | E / F | botões do corpo a corpo |
| pc_mode (seção `[loader]`) | SCROLLLOCK | liga e desliga o modo PC |
| screenshot (seção `[loader]`) | F12 | captura |
| look_sensitivity (seção `[loader]`) | 1.00 | só para o toque de reserva; a mira pelo mouse usa as Opções do jogo |

Teclas fixas, fora do `controls.ini` (C):

| Tecla | Uso |
|---|---|
| Alt+Enter | tela cheia/janela |
| Alt+Tab, Alt+F4 | do sistema |
| Enter | Enter do Android |
| Esc | Voltar do Android, quando não está associado a uma ação no modo PC; na pausa, fecha a pausa (G9.4d) |
| ↑/↓, PageUp/PageDown | rolagem nos menus (G9.5); fora da batalha, independe do `controls.ini` |

**Riscos atuais (C):**
- Não há checagem de conflito: a mesma tecla pode estar em duas ações.
- Uma ação pode ficar vazia, inclusive `pause` e `pc_mode`.
- Nada impede associar uma tecla fixa (ex.: ENTER) a uma ação.
- Uma tecla ruim só vale a partir da próxima abertura.

## 2. A tela de opções CONTROLS do jogo

- **O que aparece hoje (M):**

  | Aba | Itens |
  |---|---|
  | CONTROLS | CONTROLLER, SENSITIVITY, AUTO ATTACK, AUTO AIM, QUICK TURN, LOOK: INVERSE X/Y |
  | APP | SOUND, MUSIC, GOOGLE PLAY, NOTIFICATIONS, BATTERY SAVER |
  | DATA | SAVE/LOAD SERVER DATA |
  | OTHER | BUG REPORT, PURCHASES, RESTORE CODE, RESET DATA, PRIVACY POLICY |

  Não há nenhuma linha de teclas em nenhuma aba.
- **O jogo tem um editor de teclas próprio (C):**
  - `GameOptionsList::addOptionsFor` (0x10ee5a0) acrescenta, na aba cujo nome é o texto 134 "Controls", a linha
    "Controls / Edit" (texto 27), via `addInputActionsMenu` (0x10e1380, slot 0xc60). Isso só acontece com
    `Keyboard::isAvailable` ligado (o carregador já liga no modo PC; M, log) ou com controle conectado.
  - Esse menu edita as ações do **próprio jogo** em `Profile::inputActions`, que são gravadas no `data.fm`.
  - Ações desse menu: Move, Look, Pause, Attack, Aim, Run/Retreat, Shield, Ammo Select, Auto Play, Game Speed,
    Melee, Melee Critical, Melee Block, Quick Reload, Command, Reload (G9.4 §5, C).
- **Por que a linha não aparece:** ND. Talvez a aba seja montada por outra classe (`OptionsList::addOptionsFor`,
  0x1057970) ou o nome da aba não seja o texto 134. Achar isso exigiria uma sonda.
- **Mesmo que apareça, o menu do jogo não serve como está (C/I):**
  - grava em outra fonte (`data.fm`), não no `controls.ini`;
  - não tem nomes para botões do mouse nem para a roda (só os códigos de `Keyboard::keyNames`), então fire e aim pelo
    mouse não cabem nele;
  - não tem as ações do carregador (ammo_1–4, jump_cover, pc_mode, screenshot).
- **Conclusão:** uma tela de remapeamento que grave o `controls.ini` seria **nova**. Para não mexer no pacote, ela
  seria do carregador, não do jogo.
  - Encaixe possível 1: uma janela do Windows por cima do jogo, aberta por uma tecla fixa. É o que a G6.2 fez com o
    painel F10, depois retirado a seu pedido.
  - Encaixe possível 2: reaproveitar a linha "Controls / Edit" do jogo, desviando a ação dela para a tela do
    carregador. Isso depende da sonda acima.

## 3. Opções

| Opção | O que é | Esforço | Risco | Fora |
|---|---|---|---|---|
| **(a)** Só documentar | guia das ações e teclas; o `controls.ini` continua editado à mão, valendo na próxima abertura | mínimo | nenhum novo; continuam os riscos do §1 | tudo o que não é texto |
| **(b1)** Tela nova do carregador (janela do Windows) | lista as ações, captura a tecla ("aperte uma tecla"), avisa conflito, botão "padrão", grava o `controls.ini` e aplica na hora | médio | baixo a médio: foco e teclado entre janela e jogo, e o jogo precisa estar pausado ou fora da batalha | gamepad; aparência fora do estilo do jogo (adaptação) |
| **(b2)** Tela dentro do jogo pela linha "Controls / Edit" | achar por que a linha não aparece, mostrá-la e desviar a ação para a tela do carregador | alto | médio a alto: duas fontes de teclas (perfil × `controls.ini`), depende da sonda (ND), toca a interface do jogo | gamepad; mouse no menu nativo |
| **(c)** Recarregar e abrir o arquivo | uma tecla do carregador recarrega o `controls.ini` sem reiniciar; outra abre o arquivo no Bloco de Notas; o jogo avisa o resultado no log ou com um aviso curto | baixo | baixo | captura de tecla e conflito visual (o arquivo continua sendo o editor) |

**Em todas as opções:**
- gamepad fica fora (não há suporte no carregador);
- as teclas fixas (Alt+Enter, Alt+Tab, Alt+F4, Enter, Esc como Voltar) e as de rolagem da G9.5 continuam reservadas e
  não podem ser associadas a ações;
- conflito de tecla vira aviso, e a tecla mais nova vence ou é recusada (decisão sua).

## 4. Recomendação e garantia de nunca ficar sem controle (I)

**Recomendação:** primeiro **(c) + (a)**, depois (b1) se você quiser uma tela de captura.
- (c) + (a) resolvem "mudar uma tecla sem reabrir o jogo" com pouco código.
- (b1) é a tela de captura, mais trabalho, mas sem tocar no pacote.
- (b2) só depois de uma sonda, pelo risco das duas fontes de teclas.

**Garantias propostas, valendo em qualquer opção:**
1. **Validação ao carregar e ao recarregar:**
   - `pause`, `pc_mode` e o movimento nunca ficam vazios; se ficarem, a ação volta ao padrão, com aviso;
   - tecla fixa nunca é aceita;
   - conflito: a ação mais nova perde a tecla repetida, com aviso.
2. **Arquivo ruim:**
   - se nada for válido, o carregador usa os padrões em memória e **não** sobrescreve o arquivo do usuário;
   - antes de qualquer regravação, guarda `controls.ini.bak`.
3. **Restaurar padrão:** uma combinação fixa (proposta: Ctrl+Shift+F12) restaura os padrões em memória e grava o
   arquivo (com o `.bak` antes). Como é fixa, funciona mesmo com tudo mal configurado.
4. **Caminhos que nunca dependem do `controls.ini`:**
   - Esc continua fechando a pausa (G9.4d);
   - Alt+Enter, Alt+Tab e Alt+F4 sempre funcionam;
   - o mouse continua clicando nos menus.

## 5. Integridade

Perfil real (`data.fm` `f4d06867…`), `run/*.ini` (incluindo `controls.ini`), biblioteca, 9 APKs e executáveis iguais
antes e depois (`logs/g9/g96/PROTECTED_BEFORE.txt` / `_AFTER.txt`). Na abertura de medição: 0 travamentos, nenhuma
chamada de compra, vídeo ou anúncio. Capturas `logs/g9/g96/shots/R1-*`. Sem commit/push.
