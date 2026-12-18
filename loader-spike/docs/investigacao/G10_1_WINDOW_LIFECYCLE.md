# G10.1 — Acabamento da janela e ciclo de vida

Data: 06/12/2026. **Entregue para aceite, sem aceite.**
Build: `build/g101.exe` `a63dbfd0735ff439744f01c4e51e3a1a3259c6fbf8eba2310943db017661247c` (= g93f + `-DG101`).
Builds intermediárias preservadas: `g101-run1-733f1593.exe` (sessões A e B), `g101-run2-49ab7d1a.exe` (sessão C).
Hashes: `G10_1_HASHES.sha256`. Diff: `logs/g10/G10_1.diff`. Linha de base dos fontes: `logs/g10/src-before/`.

## 1. O que mudou para o jogador

| Item | Antes | Agora |
|---|---|---|
| Limite de tempo | Sem `--seconds`, o jogo fechava sozinho em 20 s | Sem limite; `--seconds` só para roteiros de teste |
| Título | "Noblemen: 1896 - G3 loader spike (original x86-64 library)" | "Noblemen: 1896" |
| Ícone | Padrão do Windows | Ícone neutro desenhado para o carregador ("N" dourado em fundo azul; nenhum arquivo do jogo), na janela e na barra de tarefas |
| DPI | Sem declaração (o Windows esticaria a imagem acima de 100%) | Manifesto *per-monitor v2*: a janela usa pixels reais |
| Redimensionar | Possível, sem teste; imagem e cliques dependiam do tamanho inicial | Ao arrastar a borda, a janela mantém a proporção do jogo; a imagem é esticada e o mouse convertido para as coordenadas do jogo |
| Maximizar | Sem teste | A janela fica com o maior tamanho 16:9 que cabe na área de trabalho, centralizado, com a barra de título visível |
| Tela cheia | Não existia | **Alt+Enter** alterna tela cheia sem borda (monitor inteiro, inclusive a barra de tarefas); `mode = borderless` no `window.ini` abre já em tela cheia |
| Posição e tamanho | Sempre em 60,60, tamanho do `graphics.ini` | Guardados no `window.ini` **só quando algo muda**; posição fora de qualquer monitor volta para o monitor principal; janela maior que a tela é reduzida para caber |
| Minimizar | O jogo não era avisado e continuava desenhando a 60 quadros por segundo | O jogo recebe o ciclo do Android (perde o foco, `onPause`, `onStop`; ao voltar, `onStart`, `onResume`, ganha o foco). Depois do `onStop`, o laço de quadros espera enquanto a janela estiver minimizada |
| Perder o foco (Alt+Tab, outra janela) | Só soltava teclas e cursor | Numa batalha com o herói sob controle, abre a pausa do próprio jogo (o mesmo botão do Esc). Em menus, ofertas, anúncios, pausa, mapa ou modo tático, não faz nada. A pausa fica aberta até o jogador voltar ao jogo |
| Travamento | A janela sumia sem aviso | Uma mensagem (em português) com o código e o caminho completo do log; o log anterior é guardado como `<nome>.prev.log` na abertura seguinte |

### O arquivo `run/window.ini`

É um arquivo **novo**, que **não existe hoje** (conferido no fim). Ele só é criado quando você muda o modo, a posição, o
tamanho ou o maximizado da janela durante o jogo, e é gravado ao fechar. Abrir e fechar sem mexer na janela não cria nem
altera nada em `run/` (sessão A). Campos: `mode` (`windowed`/`borderless`), `position`, `size`, `maximized`,
`pause_on_focus_loss` (`on`/`off`). Apagar o arquivo volta aos padrões. A resolução da imagem do jogo continua sendo a
`window_size` do `graphics.ini`; o `size` do `window.ini` é só o tamanho da janela.

## 2. Arquivos tocados

- `src/platform.cpp`: janela, ícone, DPI, tela cheia, proporção, `window.ini`, mouse convertido, superfície fixa,
  minimizar, pausa ao perder o foco, comandos de teste de janela. Tudo sob `#ifdef G101`.
- `src/loader.cpp`:
  - sem limite de tempo por padrão;
  - `--window-ini`;
  - ciclo do Android ao minimizar e restaurar;
  - espera do laço de quadros minimizado;
  - mensagem de travamento;
  - log anterior preservado;
  - comandos de teste `winsize`, `winmove`, `maximize`, `minimize`, `restore`, `altenter` e `crash`, que só existem via `--cmd-file`.

  Quase tudo sob `#ifdef G101`. Fora dele, só duas mudanças, equivalentes para as builds antigas:
  - o fechamento ganhou uma condição `!backgrounded`, que nelas vale sempre `false`;
  - o limite de tempo passou a ser `seconds > 0 && …`, o que só muda o caso `--seconds 0`.
- `src/shims.cpp`: mensagem também em `abort` e na falha do canário (`#ifdef G101`).
- `build.sh`: alvo `OUT=g101` (compila `res/g101.rc` com o windres do llvm-mingw).
- Novos: `res/g101.rc`, `res/g101.manifest`, `res/noblemen.ico`, `res/src/` (script que desenha o ícone e o empacota).
- Não tocados: biblioteca, APKs, `run/*.ini`, `data.fm` real, executáveis anteriores, `g9text.cpp`, `g93e.cpp`, `g93f.cpp`, `mods.cpp`.

## 3. Testes em janela

Em cópias do perfil real (`logs/g10/run-copy-*`), com `--window-ini` apontando para a cópia. Entradas simuladas sempre
precedidas de `focus`, com primeiro plano conferido no log. Ofertas recusadas (NO THANKS); nenhuma compra ou anúncio.
Arrastar a borda, clicar no X e clicar no OK da mensagem foram feitos por um processo externo (`logs/g10/drag.ps1`,
`mouseup.ps1`), porque o Windows prende a thread do roteiro num laço modal enquanto o botão está pressionado sobre
a moldura.

| # | Teste | Build | Resultado | Evidência |
|---|---|---|---|---|
| A | Abrir sem `--seconds`, passar de 120 s, fechar pelo X real | run1 | Sem fechamento automático; X → ciclo de saída completo, saída 0; `window.ini` **não criado**; `run/` igual | `run-A.log`, `desk/A-01-title-win.png` (título e ícone) |
| B1 | Perder o foco na batalha (Bloco de Notas) e voltar | run1 | Pausa aberta e mantida na volta; RESUME devolve o controle | `run-B.log`, `shots/B-08…B-11` |
| B2 | Minimizar na batalha 10 s | run1 | Ciclo do Android entregue; pausa antes; o jogo **continuou desenhando** (7664→8341 quadros) → motivou a espera do laço (C) | `run-B.log` |
| B3 | `winsize 1600 900` e clique no RESUME convertido | run1 | Imagem inteira esticada; clique (800,328) chegou como (640,262); cursor preso na área nova | `desk/B-15-1600-win.png` |
| B4 | Arrasto real do canto e da borda de baixo | run1 | Proporção mantida: 1328×747 e 1002×564. Na batalha o cursor preso impede alcançar a borda; com a pausa aberta funciona | `run-B.log`, `winrect` |
| B5 | Maximizar | run1 | Proporção certa, mas **barra de título fora da tela (defeito)** → corrigido | `desk/B-20-max-top.png` |
| B6 | Alt+Enter real, RESUME, F12 real, Alt+Tab, volta, Alt+Enter de volta, Alt+F4 real | run1 | Tela cheia 1920×1080; F12 gravou 1280×720; Alt+Tab pausou; voltou à janela 1002×564; Alt+F4 fechou com saída 0; `window.ini` criado | `desk/B-21-borderless.png`, `run-copy-B/window.ini` |
| C1 | Abrir com o `window.ini` da B | run2 | Janela 1002×564 em 60,60 | `run-C.log` |
| C2 | **Perder o foco na tela de oferta (FREE SUPPLIES com vídeo)** | run2 | Sem pausa ("no hero under control"); na volta a oferta continuou respondendo; NO THANKS em janela menor chegou como (515,642); Hub normal | `shots/C-01-offer.png`, `C-03-hub.png` |
| C3 | Minimizar no Hub 6 s | run2 | Laço segurado 5,8 s; 161 quadros em ~7,7 s (seriam ~460); Hub normal ao voltar. Na 1ª tentativa um clique no botão da barra de tarefas restaurou a janela em 1,6 s (não foi o roteiro), o que mostra a restauração pela barra de tarefas | `shots/C-07-restored2.png` |
| C4 | Maximizar com a correção | run2 | 1808×1017 (16:9) centralizada, barra de título visível | `desk/C-08-max-top.png` |
| C5 | Minimizar na batalha, RESUME e câmera | run2 | Pausa → laço segurado 5,8 s → RESUME e giro da câmera normais | `run-C.log` |
| C6 | Sair com o jogo minimizado | run2 | Espera solta pelo pedido de saída; ciclo de saída sem repetir `onPause`/`onStop`; saída 0 | `run-C.log` |
| D1 | Travamento provocado (comando de teste) | final | Mensagem certa (código 0xC0000005, caminho completo do log); saída 192 (0xC0) após o OK | `desk/D-02-now-win.png`, `run-D.prev.log` |
| D2 | Abrir de novo com o mesmo log | final | Log do travamento guardado como `run-D.prev.log`, byte a byte | `run-D.prev.log` |
| E | Abrir em tela cheia pelo `window.ini`, Alt+Enter, minimizar/restaurar no Hub, sair | final | Tela cheia 1920×1080; volta à janela em 200,150 1280×720; laço segurado 4,8 s; saída 0; `window.ini` atualizado | `run-E.log` |

Depois de cada sessão: `run/` (fora de `run/data`) igual ao início (`logs/g10/run-dir-before.sha256`); `data.fm` real
`a7bd8063…`, biblioteca, APKs e executáveis anteriores iguais.

**Mudanças entre as builds:** run1 → run2: posição do maximizado corrigida e espera do laço minimizado (nova).
run2 → final: só deixa de registrar a espera depois do pedido de saída (o log repetia 21 linhas). Os resultados A e B
valem para o que não mudou depois (título, ícone, X, Alt+F4, foco, redimensionar, tela cheia).

## 4. Desempenho (observação separada, não é critério de aceite)

Combate de 120 s com PresentMon, mesmo roteiro da G9.3d (`logs/g10/reg/`), uma execução de cada, no mesmo dia:

| Build | fps | mediana | p95 | p99 | máx. | > 20 ms |
|---|---|---|---|---|---|---|
| `g101` (R101) | 59,87 | 16,67 | 17,45 | 18,76 | 32,8 | 30 |
| `g93f` (R93F) | 59,95 | 16,66 | 17,38 | 18,11 | 32,9 | 14 |

A `g101` ficou um pouco atrás em quadros acima de 20 ms. Com uma execução de cada não dá para separar efeito de ruído.
O candidato a efeito é a superfície sempre fixa e esticada (a mudança que vale em todos os quadros). Não repeti para
buscar número melhor; fica registrado para quando você quiser medir.

## 5. Teste de 125% para você fazer depois

1. Feche o jogo. Em **Configurações > Sistema > Tela > Escala**, escolha **125%**. Saia e entre de novo na conta do Windows se ele pedir.
2. Abra o jogo pelo `build/g101.exe` como de costume.
3. Confira:
   - A janela abre nítida, sem borrão. Ela deve parecer **menor** que antes: 1280×720 pixels reais ocupam menos espaço a 125%.
   - Título "Noblemen: 1896" e o ícone neutro, nítidos.
   - No Hub, clique em botões perto das bordas (engrenagem, carrinho, "+" do ouro) e veja se acertam.
   - Numa batalha, o cursor some e fica preso dentro da janela; o mouse gira a câmera; o aviso do modo PC (Scroll Lock) aparece no canto inferior esquerdo da janela.
   - Arraste a borda e maximize; os cliques devem continuar acertando.
   - Alt+Enter: tela cheia cobre o monitor inteiro; Alt+Enter de novo volta à janela.
4. Feche o jogo e volte a escala para **100%**.
5. Me envie o `logs/run.log` (ou só as linhas com `G10.1`). A linha `G10.1 DPI awareness` deve dizer `per-monitor v2` e o `system DPI` deve ser 120.
   Se algo errar, anote o que fez e uma captura (Win+Shift+S).

## 6. Pontos para sua decisão ou atenção

1. **Maximizar com proporção:** a imagem não é distorcida, mas sobram faixas laterais (~56 px em 1920×1080) onde aparece o que está atrás. Alternativas:
   - (a) manter (recomendo; tela cheia sem bordas cobre tudo);
   - (b) maximizar ocupando a área toda, com a imagem um pouco esticada (~6%).
2. **Esc não fecha a janela de pausa:** no modo PC, o Esc vira "Voltar" do Android, e essa tela não responde a ele; é preciso clicar em RESUME. É comportamento anterior à G10.1, não alterado.
3. **Redimensionar durante a batalha:** com o herói sob controle o cursor fica preso (G6.2), então é preciso pausar antes de arrastar a borda. Alt+Enter funciona a qualquer momento.
4. **Relógios do jogo minimizado:** com o laço parado, a lógica da batalha não avança. O que usa o relógio do sistema (recompensas por tempo, recarga de baús) continua contando, como num celular em segundo plano. Efeito em cada sistema: não determinado.
5. **Enquanto a mensagem de travamento está aberta**, as outras threads do jogo continuam (a imagem por trás segue animada). Se outra thread falhar nesse tempo, ela espera a saída. O log já está gravado antes da mensagem.
6. **Escala diferente de 100%** e **vários monitores**: não testados (só há um monitor, a 100%).

## 7. Integridade

- `data.fm` real `a7bd8063…`, biblioteca `51ab41be…`, APKs `da065e15…` e `142ae2b6…`, `run/controls.ini`,
  `run/graphics.ini`, `run/mods.ini`, `g93f.exe`, `g93e.exe` e `g82loader.exe` iguais antes e depois.
- `run/window.ini` não existe (será arquivo novo quando você mudar a janela).
- As capturas de tela inteira foram recortadas para a área do jogo, sem o conteúdo das suas outras janelas, exceto as
  de tela cheia, que só mostram o jogo.
- Sem commit, push ou upload.
