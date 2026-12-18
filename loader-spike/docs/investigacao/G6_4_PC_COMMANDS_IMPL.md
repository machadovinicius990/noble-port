# G6.4 — Tabela de ações, despacho na thread do jogo e primeiras teclas de PC

Data: 29/11. Base: build validada `da4395064c1789ba6492004d2e256a8866d963b985a191dc9877b1e57648b1e4`, preservada como `build/g62loader-pre-g64-da439506.exe`.

**Situação: implementado e testado em janela real com entrada simulada pelo sistema (`SendInput`/`keybd_event`). Sem aceite: falta o teste do usuário com mouse e teclado físicos.**

## 1. Resumo

| Tecla | Ação | Caminho no jogo original | Resultado em janela (simulada) |
|---|---|---|---|
| R | recarga | `Controls::onReloadWeapon` | recarga iniciada (aviso 3,4 s na tela) |
| R durante a recarga | recarga rápida | `Controls::onFastReload`, só com o aviso visível (alfa > 0 em `Controls+0xb58`, `+0x2b8`) | chamada com alfa 1,0; recarga terminou em ~3 s; R sem o aviso foi ignorado |
| Shift | corrida | `Controls::onRun` (ação 0xc8) | corrida automática ligada (ícone aceso, herói correndo); Shift duplo parado não girou |
| C | cobertura explícita | `Controls::onTakeCover` (ação 0xce) | chamado; **sem efeito para este herói** (ver §4.1); a cobertura automática segue funcionando |
| Espaço | pular cobertura | `TPSEnvironment::turnAround` original com evento nulo → ação 0x6e → `CWModel::tryToJumpOverCurrentCover(true)` | em cobertura: o herói pulou os sacos de areia e virou; fora da cobertura: ignorado |
| Mouse2 (segurar) | mira precisa | `Controls::onAimPress` / `onAimRelease` | mira por cima do ombro enquanto segura; soltar volta |
| Tab | modo tático | `Controls::onCommand` | abre (rótulos dos esquadrões, barra de ordens, cursor livre) e fecha (cursor preso de novo) |
| Esc | pausa | `Game3DControls::onPauseButtonTap` (ação 0x70) | menu de pausa original (RESUME / OPTIONS / RETREAT) sem sair do modo PC; no modo tático, Esc fecha o modo tático |
| F1 | modo PC | carregador | desliga (cursor solto, cliques viram toques) e liga de novo |
| Alt+Tab | sistema | Tab ignorado com Alt | só soltou o cursor; o modo tático não abriu; ao voltar, cursor preso de novo |

Nenhuma dessas ações usa coordenada do HUD. Tiro, movimento (WASD) e munição (Q) continuam como toques falsos, como previsto (G6.5/G6.6).

## 2. Arquitetura

- **(a) Entrada física** (`src/platform.cpp`, thread da janela): tecla ou botão → `ActionId`.
- **(b) Tabela de ações**: 15 `ActionId` carregadas de `run/controls.ini` formato 2, com várias teclas por ação:
  - batalha: `move_forward`, `move_back`, `move_left`, `move_right`, `fire`, `aim`, `reload`, `take_cover`, `jump_cover`, `run`, `ammo`, `command`, `pause`;
  - carregador: `pc_mode`, `screenshot`.
- **(c) Despacho**: as ações de jogo entram numa fila (mutex) e são executadas no gancho de `Environment::update` (`src/loader.cpp`, `run_pc_commands`), na thread do jogo, antes do `update` original. Comandos com mais de 500 ms sem `update` de batalha são descartados com registro no log.
- **Ponteiros usados** (lidos a cada comando):
  - `Game::controls` (instância de `Controls`);
  - herói = `Controls+0x930` (o mesmo ponteiro de `env+0x8d0`, conferido no log);
  - mira ativa = `herói+0x1370`;
  - objeto de cobertura atual = `(*(herói+0x13e8))+0x7e0` (o mesmo campo que `tryToJumpOverCurrentCover` exige);
  - modo tático = `env+0xa98` (o byte que `onCommand` inverte).
- **Mira:** na 1ª batalha o carregador confere que o slot `0xc60` da vtable de `Controls` é `Controls::onAim`. Só então usa press/release (segurar), que repassam o evento nulo a esse slot; caso contrário usaria `onAim` como alternador. Na janela o slot conferiu.
- **Estado publicado pelo gancho** para a janela: batalha viva e modo tático. Isso decide:
  - o cursor: o modo tático solta o cursor e desliga o olhar pelo mouse;
  - o Tab: só age com o herói sob controle ou no modo tático;
  - o Esc: pausa com o herói sob controle; fecha o modo tático no modo tático; vira Voltar (Android BACK) nos menus.
- **Cursor livre no modo PC:** com o cursor livre (pausa, tutorial, modo tático, menus), o clique esquerdo vira toque na posição do cursor. Assim os menus e o modo tático continuam usáveis sem sair do modo PC. O joystick virtual só é pressionado com o herói sob controle e os dedos virtuais são soltos quando o cursor é liberado.
- O bloqueio da meia-volta da G6.2 (`turnAround` desviado no modo PC) continua igual. O Espaço chama o `turnAround` original direto, sem o detector de toque duplo, e só em cobertura.

## 3. `run/controls.ini` formato 2

```ini
version = 2

[battle]
move_forward = W, UP
move_back = S, DOWN
move_left = A, LEFT
move_right = D, RIGHT
fire = MOUSE1
aim = MOUSE2
reload = R
take_cover = C
jump_cover = SPACE
run = SHIFT
ammo = Q
command = TAB
pause = ESC

[loader]
pc_mode = F1
screenshot = F12
look_sensitivity = 1.00
```

- **Migração automática do formato 1:**
  - `cover` → `take_cover` e `jump` → `jump_cover`;
  - `pc_mode = TAB` → F1, com aviso no log;
  - os padrões ganharam as setas.
- `mouse_look_sensitivity` e `invert_look_y` saíram do arquivo; o olhar segue o menu nativo, como na G6.2.
- O arquivo foi reescrito uma vez, na 1ª execução (`logs/g64/g64-controls-ini.diff`).
- `bind ação TECLA[,TECLA]` ou `NONE` no canal de teste persiste no arquivo.

## 4. Achados novos no binário (leitura estática, `llvm-objdump`)

### 4.1 C (`onTakeCover`) não age para este herói

- `Controls::onTakeCover` (0xefd7b0) só enfileira 0xce se `CWModel` slot `0x1468`(23000) devolver um objeto e o slot `0x428` dele for verdadeiro.
- Na janela, com o herói em cobertura automática, o log registrou "data 23000 on the hero: ABSENT"; a chamada não teve efeito.
- No original, a ação "data 23000" é um botão próprio (D-Right no controle), não a cobertura comum do herói.
- **Para decidir:** manter C = `onTakeCover`, que é fiel mas inerte para este herói, ou dar outro uso ao C. A cobertura do herói continua automática, como no original.

### 4.2 Vtable do `CWModel`

- O ponto de endereço é `_ZTV7CWModel+0x38`, por causa das bases virtuais (entrada da VTT), e não `+0x10`.
- Com isso:
  - `0x15a0` = `toggleCover`;
  - `0x15a8` = `setCoverTo`;
  - `0x15d0` = `tryToJumpOverCurrentCover`.
- Isso corrige a G6.3 §1.3, que tinha `0x15d0` = `setCoverTo` e `0x15f8` = pulo.
- A ação 0x6e chama `tryToJumpOverCurrentCover(true)`: se retornar verdadeiro, pula (`+0x1359`); senão, meia-volta. Isso fecha o ND da G6.3 sobre o elo 0x6e → pulo.

### 4.3 Estado de cobertura

- `CWModel+0x1374` é um modo à parte: ficou 1 em cobertura e às vezes 0.
- O teste certo é o objeto de cobertura atual no controlador `+0x13e8`, campo `+0x7e0`. O log registra cada mudança ("hero cover object").

### 4.4 Recarga rápida

- `onFastReload` não lê o alfa do aviso; ele o anima.
- A regra de tempo fica no slot `0x4c0` da arma, que o próprio manipulador consulta.
- O carregador só chama `onFastReload` com o aviso visível, como faria um toque no aviso.

## 5. Testes

| Janela | Executável | Log / capturas | Resultado |
|---|---|---|---|
| 1 | `g64loader-run1-4d2e02dc.exe` | `logs/g64/run-1.log`, `shots-run1/` (20) | R, recarga rápida, Shift, mira, C; Espaço ignorado (condição antiga `+0x1374` sem cobertura). A batalha terminou antes do Tab; Tab foi ignorado e Esc virou Voltar fora da batalha, como previsto. Código de saída 0. |
| 2 | `g64loader-run2-8a19e899.exe` (= `g64loader.exe` final) | `logs/g64/run-2.log`, `shots-run2/` (33) | Tab abre e fecha, Esc pausa, F1 alterna, tutorial avançado por clique com o modo PC ligado, cobertura automática, C (diagnóstico 23000), Espaço pulou em cobertura e foi ignorado fora dela, Shift duplo sem giro, olhar pelo mouse, mira segurada, Alt+Tab, Esc fecha o modo tático. Código de saída 0. |

- **Mudança entre as janelas:** a condição do Espaço passou a ser o objeto de cobertura, e foi acrescentado o diagnóstico do C (`logs/g64/g64-loader.diff`).
- Nenhuma meia-volta disparou nas duas janelas: 0 registros "quick turn: ignored", nenhum caminho chegou a ela.
- Nenhum `CRASH`; nenhum import sem implementação chamado.

**Não demonstrado:**
- uso com mouse e teclado físicos (aceite do usuário pendente);
- segundo Esc na pausa: vira Voltar, mas o jogo não fecha a pausa com Voltar (`handled=0`). Retoma-se clicando em RESUME;
- C com um herói que tenha o dado 23000;
- corrida desligada pelo Shift com o herói andando: foi vista ligada e o ícone aceso; o desligar não foi conferido em captura;
- recarga rápida "falhada" (fora da janela de tempo): o próprio jogo decide, não foi forçada.

## 6. Integridade

- Biblioteca `51ab41be…d43b` e os dois APKs com hash igual antes e depois (`logs/g64/inputs-before/after.sha256`).
- `data.fm` foi gravado pelo próprio jogo (`482d1f37…` no fim).
- Mudanças só em `loader-spike/`: `src/platform.cpp`, `src/loader.cpp`, `build.sh` (saída `g64loader.exe`), `run/controls.ini`, este relatório, `HASHES-G6.4.sha256` e `logs/g64/`.
- Fontes de antes em `logs/g64/src-before/`.
- APK, biblioteca, host, NobleEngine e L1–L4 não foram tocados. AGENTS.md não foi alterado (restrição desta etapa).
- Sem commit, push ou upload.

## 7. Para o teste físico do usuário

Comando (PowerShell, na pasta `loader-spike`):

```
.\build\g64loader.exe --log logs\g64\run-user.log --seconds 3600
```

1. Entre numa batalha e aperte **F1** (o modo PC não vem mais no Tab).
2. **R** recarrega; durante a recarga, quando aparecer o aviso da recarga rápida, **R** de novo.
3. **Shift** liga/desliga a corrida; a câmera não pode girar.
4. Ande até um saco de areia (cobertura automática) e aperte **Espaço**: o herói pula. Longe da cobertura, Espaço não faz nada.
5. Segure o **botão direito** para mirar.
6. **Tab** abre o modo tático com cursor livre; Tab ou Esc fecham.
7. **Esc** pausa sem sair do modo PC; clique em RESUME para voltar.
8. **Alt+Tab** não deve abrir o modo tático.

Sucesso: tudo acima sem giro inesperado, sem a câmera saltar e sem cursor preso fora do controle do herói. Falha: qualquer item que não responda ou gire a câmera; mande o `logs\g64\run-user.log`.
