# G6.6 — Movimento e tiro sem toque falso + ícone de munição no HUD

Data: 29/11.
Base: build da G6.5 `9e50e9c85102c865faf52cd7ab0d60c1351f11bcd9a58b14475d3bb13e22f03b`, preservada antes de compilar como `build/g65loader-pre-g66-9e50e9c8.exe`.
Build final: `build/g66loader.exe` `370aa1d509bfd33201c19db182adf63248d934d42770e1b04ffef27653942220`, com a mesma cópia em `build/g66loader-run3-370aa1d5.exe`.

**Situação: implementado e testado em janela real com entrada simulada pelo sistema (`SendInput`/mensagens). Sem aceite: falta o seu teste com mouse e teclado físicos.**

| Critério | Resultado em janela (simulado), rodada 3 |
|---|---|
| WASD move sem toque | W 2 s e D 1 s viraram teclas do motor (27 e 8); o herói andou; nenhum evento de toque no log da batalha |
| Mouse1 atira sem toque | cada clique pressiona e solta o botão de tiro do próprio jogo; nenhum evento de toque |
| Tiro contínuo segurando | segurado 2 s: munição 25 → 16; soltou e parou (16/25 aos 0,6 s e 1,5 s depois) |
| Ícone muda com 1–4 | padrão → `basic_ammo`, HE → `card_army_artillery2` (x88), de volta à padrão; o número acompanha |

## 1. Movimento: via B, o teclado do próprio motor

Leitura do binário (`llvm-objdump`, só leitura):
- **A camada `Keyboard`** (`isAvailable`, `onKeyDown/onKeyUp` → `onUpdateKeyStatus`, 103 teclas) é a que as versões desktop/iOS alimentam a partir do sistema. No build Android ninguém a chama, e `isAvailable` fica 0.
- **Códigos de tecla do motor** (tabela `Keyboard::keyNames`): A–Z = 5–30, 0–9 = 31–40, F1 = 41, SPACE = 60, TAB = 62, ESC = 75, setas 76–79, SHIFT = 1.
- **O joystick de movimento** (`AnalogStick::getDeltaX/Y/isMoving`), com `isAvailable` ligado e sem controle conectado (`GamePad::obj`, slot `0x28`), lê as teclas direcionais da ação "Move" em `Profile::inputActions` (`+0x60..+0x6c`). Sem tecla nenhuma, volta ao toque.
- **`Profile::inputActions`** tem 18 ações (Move, Attack, Aim, Reload, Run/Retreat, Melee Critical/Block, Command, Pause…). Todas vêm sem tecla de teclado, só com botão de controle.

Implementação:
- **F1 (modo PC):** liga `Keyboard::isAvailable`; desligar solta as teclas e zera o campo.
- **Primeiro quadro de batalha com o modo PC ligado:** `Profile::setInputActionToDirectionalInput("Move", W=27, S=23, A=5, D=8)` na thread do jogo. Nos testes, cada execução nova voltou a mostrar a ação vazia (−1), ou seja não persistiu entre execuções.
- **Enquanto as ações de movimento estão seguradas** e o herói está sob controle, o carregador mantém as teclas do motor W/S/A/D pressionadas (`Keyboard::onKeyDown/onKeyUp`). O dedo do joystick virtual não é mais usado. O remapeamento do `controls.ini` continua valendo: a tecla física é mapeada para a ação, e a ação para a tecla do motor.
- O estado segurado é lido a cada quadro e funcionou: o herói andou e se deslocou na cobertura.

## 2. Tiro: o botão de tiro do jogo acionado na thread do jogo

- **O caminho de tecla do motor não serviu para o tiro.**
  - O botão de tiro (`GameAttackStick`, um `AnalogStick` em `TPSControls+0x948`) aceita pressão e soltura de tecla só no quadro em que foram registradas (`_frameCounter`).
  - Chamadas pela thread da janela, a pressão entrou, mas a soltura se perdeu e o jogo ficou atirando sozinho (rodada 1, §5).
  - Esse caminho foi abandonado; a ação "Attack" não recebe tecla.
- **O que ficou:** na thread do jogo, dentro do gancho de `Environment::update`, o carregador repete exatamente o ramo de tecla de `AnalogStick::onInput`:
  - **pressionar:** `+0x935 = 1`, `+0x930 = 0`, `+0x938 = 1,0`, `+0x670 = 0` e o evento `0x791`;
  - **soltar:** o `releasePress` do próprio botão (slot `0xbd0`, conferido na execução como `AnalogStick::releasePress`) e o evento `0x792`.
- **Segurança:**
  - o carregador só aciona se a vtable for a de `GameAttackStick`;
  - só solta o que ele mesmo pressionou;
  - solta ao perder o controle do herói (pausa, modo tático, cursor solto, perda de foco, PC desligado).
- **Tiro contínuo:** o próprio jogo repete enquanto o botão está pressionado. Segurado 2 s: 25 → 16. Segurado ~1 s e Alt+Tab: 12 → 7 e parou.
- **Três cliques curtos:** a munição foi de 16 para 12, ou seja 4 tiros para 3 cliques. Não investiguei; o jogo pode disparar no toque e repetir uma vez.

## 3. Ícone de munição no HUD

- **No jogo original o ícone do HUD não muda por tipo.**
  - O botão de munição do HUD (`Controls+0xa28`) é um `CWUIButton` criado com o ícone fixo `"icon_ammo"`.
  - `Controls::update` só troca o texto da quantidade (`x%.0f`, vazio para a padrão).
  - Os ícones por tipo existem na janela de munição (`AmmoWindow`), que usa o nome em `AmmoData+0x98`.
  - Portanto, esta troca é uma **adaptação pedida**, não fidelidade ao HUD original.
- **Ícones encontrados:** 500 `basic_ammo`, 501 `card_army_artillery2`, 502 `card_army_anti_armor`, 503 `card_ammo_god`.
- **Implementação:**
  - na thread do jogo, quando `Player::selectedAmmoType` muda (por tecla, pelo seletor original ou pelo próprio jogo), o carregador chama o mesmo `Button::setIcon(nome, escala)` virtual (slot `0xaf0`) que o `CWUIButton` usa;
  - o nome é o `std::string` de `AmmoData+0x98` do tipo;
  - o texto da quantidade não é tocado: o jogo continua escrevendo o número.
- **Tamanho:** os ícones da janela são maiores que o `icon_ammo` (18×18). Na escala 1,0 o da HE vazava do quadro (rodada 1). O carregador mede o ícone original no início da batalha e reduz o novo para caber no mesmo tamanho:
  - `basic_ammo` 34×17 → escala 0,537;
  - `card_army_artillery2` 48×50 → escala 0,364.

## 4. Reserva

- `--move-touch` mantém o caminho da G6.4/G6.5: joystick e botão de tiro por toque falso.
- Conferido: com a opção, o F1 não liga `Keyboard::isAvailable` (`logs/g66/touch-reserve.log`).
- O movimento e o tiro por toque não foram refeitos em batalha nesta etapa; o código desse caminho não mudou.
- Via C (controle virtual): não foi necessária e não foi testada.

## 5. Testes e problemas

| Rodada | Executável | O que mostrou |
|---|---|---|
| probe1 | `g66loader-probe-66c343fb.exe` | Lista das 18 ações; "Move" com W/S/A/D; herói andou por W/D sem toque (`shots-probe/shot-05..07`) |
| run1 | `g66loader-run1-f655866e.exe` | Ícones trocando com 1–3 (escala 1,0, vazando). Tiro pela tecla do motor: a pressão entrou e **a soltura se perdeu, com tiro preso** |
| run2 | `g66loader-run2-304565d3.exe` | Ícones encaixados. Tiro na thread do jogo, mas a piscada do cursor (captura de tela) não limpava o pedido de tiro: **tiro preso de novo**, parado com um clique novo |
| run3 | `g66loader-run3-370aa1d5.exe` (= final) | Todos os critérios da tabela do topo; nenhum toque; tiro para sempre |

- Os executáveis intermediários `8bbc6554…` e `c73c098b…` foram recompilados em seguida, nunca rodados, e não foram preservados.
- **Efeito colateral meu (rodada 1):**
  - o tiro preso gastou toda a munição **AP do perfil do carregador: 180 → 0**, e o jogo gravou isso no `run/data/internal/data.fm`;
  - por causa disso, o tutorial depois forçou a abertura da loja de munição; **não comprei nada**;
  - não havia cópia do `data.fm` anterior à G6.6, só o hash (`logs/g66/inputs-before.sha256`); **não restaurei**;
  - a cópia de antes da rodada 2 está em `logs/g66/data.fm-before-run2.bak`.
- **Interferência externa:** durante a sondagem alguém usou o computador:
  - Brave/YouTube e barra de tarefas;
  - aos 21,6 s chegaram **F1 e F2 no mesmo milissegundo**, o que ligou o modo PC.
- **Seu teste físico da G6.5** (`logs/g65/run-user.log`, 15:34):
  - o F1 ligou o modo PC (logo antes chegou a tecla `VK192`, provavelmente o acento/apóstrofo do teclado ABNT);
  - 1, 2 e 3 trocaram a munição, e a 4 foi recusada;
  - a perda de foco soltou as teclas.
  - É evidência a favor da G6.5, mas o aceite é seu.

## 6. Integridade

- Biblioteca `51ab41be…d43b` e os dois APKs com hash igual antes e depois (`logs/g66/inputs-before/after.sha256`).
- `data.fm` mudou: AP gasta (meu erro, acima), mais progresso e batalhas.
- Mudanças só em `loader-spike/`: `src/platform.cpp`, `src/loader.cpp`, `build.sh` (saída `g66loader.exe`), este relatório, `HASHES-G6.6.sha256` e `logs/g66/`.
- `run/controls.ini` e `src/shims.cpp` sem mudança; fontes de antes em `logs/g66/src-before/`; diffs em `logs/g66/g66-*.diff`.
- Anúncio recusado; loja de munição aberta pelo tutorial sem compra; nenhuma compra, rede ou licença.
- Todas as rodadas fecharam com código 0; nenhum import sem implementação chamado.
- AGENTS.md não alterado. Sem commit, push ou upload.

## 7. Para o seu teste físico

PowerShell, na pasta `loader-spike`:

```
.\build\g66loader.exe --log logs\g66\run-user.log --seconds 3600
```

1. Numa batalha, aperte **F1**.
2. **WASD** anda, inclusive na diagonal, sem o círculo do joystick aparecer.
3. **Botão esquerdo:**
   - um clique dá um tiro;
   - segurando, o tiro repete;
   - **ao soltar, tem de parar na hora.**
4. Segure o botão e faça **Alt+Tab**: o tiro tem de parar.
5. **1, 2, 3:** o ícone de munição no canto direito muda junto com o tipo; o número aparece na HE e na AP (a AP agora está zerada e será recusada).
6. Se algo der errado, a reserva por toque é a opção `--move-touch`.

Sucesso: tudo acima sem tiro preso nem herói andando sozinho. Falha: mande o `logs\g66\run-user.log`.
