# Guia de controles do carregador (Noblemen: 1896 no PC)

Vale para `build/g96.exe` e posteriores. As teclas ficam em `run/controls.ini` (texto simples, formato 2):
`ação = TECLA[, TECLA…]`. Uma linha vazia (`ação =`) deixa a ação sem tecla, exceto as ações protegidas (abaixo).

**Nomes de tecla aceitos:**
- letras A–Z e números 0–9;
- F1–F12;
- SPACE, SHIFT, CTRL, TAB, ESC;
- UP, DOWN, LEFT, RIGHT;
- MOUSE1 (esquerdo), MOUSE2 (direito), MOUSE3 (meio);
- APOSTROPHE (tecla à esquerda do 1 no ABNT);
- SCROLLLOCK.

## 1. As ações e os padrões

| Ação | Padrão | O que faz |
|---|---|---|
| move_forward | W, UP | andar para a frente (protegida) |
| move_back | S, DOWN | andar para trás (protegida) |
| move_left | A, LEFT | andar para a esquerda (protegida) |
| move_right | D, RIGHT | andar para a direita (protegida) |
| fire | MOUSE1 | atirar |
| aim | MOUSE2 | mirar |
| reload | R | recarregar |
| take_cover (TELEPORT no painel) | C | teletransportar; só com o TELEPORTER comprado antes da batalha (a cobertura é automática) |
| shield | X | armar e guardar o escudo da armadura, se ela tiver (builds a partir da G16.1) |
| tesla_shield | G | soltar o Tesla Shield, se comprado antes da batalha (builds a partir da G16.1) |
| jump_cover | SPACE | pular a cobertura |
| run | SHIFT | correr |
| ammo | Q | abrir a janela de munição |
| ammo_1 … ammo_4 | 1 … 4 | munição direta |
| command | TAB | modo tático |
| pause | ESC | pausa da batalha (protegida) |
| melee_critical | E | golpe crítico corpo a corpo |
| melee_block | F | bloqueio corpo a corpo |
| pc_mode (seção `[loader]`) | SCROLLLOCK | liga e desliga o modo PC (protegida) |
| screenshot (seção `[loader]`) | F12 | captura de tela |

`look_sensitivity` (seção `[loader]`) só vale para o toque de reserva. A mira pelo mouse usa as Opções > CONTROLS do
jogo.

## 2. Teclas fixas (nunca mudam e não podem ser usadas por ações)

| Tecla | Uso |
|---|---|
| Ctrl+Shift+F9 | recarregar o `controls.ini` sem reiniciar |
| Ctrl+Shift+F11 | abrir o `controls.ini` no Bloco de Notas |
| Ctrl+Shift+F12 | restaurar os padrões (com cópia de segurança antes) |
| Alt+Enter | tela cheia / janela |
| Alt+Tab, Alt+F4 | do Windows |
| Enter | Enter do jogo |
| Esc | Voltar nos menus; abre e fecha a pausa da batalha |
| ↑/↓, PageUp/PageDown | rolar listas nos menus (fora da batalha) |
| Roda do mouse | rolar listas nos menus (fora da batalha) |

**Teclas reservadas:** ENTER e ALT são recusadas em qualquer ação. As combinações com Ctrl+Shift nunca acionam ações:
por exemplo, Ctrl+Shift+F12 não tira captura. Shift e Ctrl sozinhos continuam valendo para as ações (Shift = correr).

## 3. Como mudar uma tecla

1. Ctrl+Shift+F11 abre o arquivo no Bloco de Notas.
2. Mude a linha (exemplo: `ammo = Z`) e salve.
3. Volte ao jogo e aperte Ctrl+Shift+F9.

A recarga é aplicada assim que todas as teclas e botões forem soltos. Na batalha, ela espera a batalha terminar.

## 4. Regras de validação (ao abrir o jogo e ao recarregar)

- Nome de tecla errado: a ação fica com o padrão.
- Tecla reservada (ENTER, ALT): recusada; se não sobrar tecla, a ação fica com o padrão.
- Ações protegidas (movimento, pause, pc_mode) vazias: voltam ao padrão.
- Conflito (a mesma tecla em duas ações), lendo o arquivo de cima para baixo:
  - a primeira ação fica com a tecla;
  - a segunda volta ao padrão dela;
  - se o padrão também estiver em uso, a segunda fica sem tecla (uma ação protegida fica com o padrão mesmo assim).
- O arquivo nunca é recusado inteiro por um conflito.
- Arquivo ilegível (não é texto): o jogo usa os padrões em memória e não mexe no arquivo.
- Tudo o que foi corrigido aparece no log, com linhas que começam com "G9.6 controls".
- O carregador só regrava o arquivo no restaurar padrão, ou para criá-lo quando ele não existe.

## 5. Restaurar o padrão (Ctrl+Shift+F12)

1. Copia o arquivo atual para `controls.ini.bak`. Se esse já existir, usa `controls.ini.bak.1`, `.2` e assim por
   diante; nenhuma cópia anterior é apagada.
2. Grava os padrões e aplica.

Funciona mesmo com o arquivo todo errado.

## 6. Fora do escopo

- Gamepad.
- Uma tela de remapeamento com captura de tecla dentro do jogo (possível etapa futura, opção b1 da G9.6).
