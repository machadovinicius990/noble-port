# G9.3b — O escurecimento do tutorial encontrado

03/12/2026. Continuação do diagnóstico, sem correção definitiva. Testes só em
perfis novos (`logs/g9/run-copy-RD`, `-RE`, `-RT`), sem AP, ouro, compra ou
anúncio. Sem commit, push ou upload.

Executáveis: `build/g9diag.exe` final `b5970efa…adb78d9` (modos 0, A a E e
registro de textos). Preservados: `g9diag-r1-9e41c3b9.exe` (G9.3a, rodada 1),
`g9diag-g93a-b8d08cb5.exe` (G9.3a, final), `g9diag-modeD-fcc9e300.exe`,
`g9diag-modeE-87a4be11.exe` e `g82loader.exe` `de7b2e59…`.

## Resposta curta

**O escurecimento dos passos com destaque é a própria cue do tutorial, no
estilo de menu.** Fora da batalha (`Game::environment` nulo), o
`GameTutorial::add` configura toda cue nova com:

| Campo (global da classe `GameTutorialCue`) | Menu (Hub, mapa) | Batalha |
|---|---|---|
| `pointerTexture` | `"UI_reverse_circle_mask.png"` | `"attack_button_bg"` |
| `pointerColor` | `0` (preto) | `0xffffff` (branco) |
| `pointerAlpha` | **0,65** (`0x3f266666`) | 0,25 |

Isso fica no início de `GameTutorial::add` (0x12c59b0):
- 0x12c59de–0x12c5a17: grava o estilo de batalha;
- 0x12c5a1d: testa `Game::environment`;
- 0x12c5a28: `jne` que pula o resto quando há batalha;
- 0x12c5a2a–0x12c5a45: sobrescreve com o estilo de menu.

`GameTutorialCue::construct()` aplica esses valores ao sprite da cue
(`cue+0x608`: `setTexture`, `setColor`, alfa em `+0x2b8`).

O resultado é uma **máscara preta invertida**: escura em volta, com um furo
circular sobre o botão. O "círculo claro" que parecia ser o destaque é **o furo
da máscara**. Escurecimento e destaque são a mesma peça.

- **Tipo:** `GameTutorialCue` (o objeto de `GameTutorial`, base `GameTutorialCue`), tipo 0, sprite `+0x608`.
- **Opacidade:** 0,65, preto.
- **Onde fica guardado:** no campo `cue+0x608` da cue; o estilo vem dos globais `GameTutorialCue::pointer*`.
- **Quem remove:** a própria cue ao terminar (`GameTutorialCue::end`/destrutor, lidos na G9.3a); não foi rastreado além disso.

## Evidência do bloqueio

Brilho médio (0 a 255) em duas regiões fixas. A região "baixa" fica no chão
aberto (x 560–1000, y 420–640; referência da G9.3a). A região "alta" fica acima
da caixa de fala (x 140–860, y 100–360). Scripts `logs/g9/g9a/lum.py` e
`lum_top.py`.

| Execução | Bloqueio | Botão de batalha, baixa | Botão de batalha, alta | Fala, alta | Destaque |
|---|---|---|---|---|---|
| Hub normal (G8.2, `T3-01`) | — | **111,9** | **125,9** | — | — |
| R1 / RA / RB / RC (G9.3a) | nenhum / A / B / C | 35,9 | 45,0 (R1) | 31,7 | furo claro (exceto B) |
| **RD** | **D: `pointerAlpha` de menu 0,65 → 0** | **101,6** | **125,9** | 31,7 | **some** (sem escuro, não há furo) |
| **RE** | **E: cue de menu com o estilo da batalha** | **101,6** | **126,1** | 31,7 | **visível**: círculo branco pulsante |

Capturas: `logs/g9/shots/RD-5-battlebutton.png`, `RE-5-battlebutton.png` (sem
escurecimento) contra `RA-5-battlebutton.png` (com). No mapa da campanha:
`RD-6` 80,5 e `RE-6` 72,2, contra 55–57 com escurecimento. Esses números são
mais baixos que no Hub porque a tela ainda estava em transição na hora da
captura.

- **D** (instrução `movl $0x3f266666` em 0x12c5a2a com o valor trocado por 0,
  só na memória): o escurecimento some, e o destaque some junto, porque o furo
  só aparece com o escuro.
- **E** (o `jne` em 0x12c5a28 vira `jmp`, só na memória): os menus usam o
  mesmo estilo da batalha. Não há escurecimento e o botão ganha o círculo
  branco translúcido que pulsa (`growAndShrinkCues`), igual ao da batalha.
  **É o menor candidato para a D4**: usa só peças e valores do próprio jogo.

### Por que o teste B da G9.3a não tirou o escuro (inferência, não provada)

Esconder só o sprite `+0x608` tirou o furo claro, mas a tela continuou escura.
Com D (alfa global 0), tudo some. Então a máscara deve ter mais de uma peça
usando o mesmo `pointerAlpha` e `pointerColor`: o sprite circular `+0x608` e
retângulos que cobrem o resto da tela. Indícios:
- o vetor `cue+0x5d0..0x5e0` é montado no `construct()` com direções ±1;
- na captura do B, um retângulo de ~200 × 200 ficou claro no canto inferior
  esquerdo.

Não li o código desses retângulos.

## Outras peças escuras (não são a da D4)

| Momento | Brilho | Peça | Situação |
|---|---|---|---|
| Tela do nome ("What is your name, Nobleman?") | baixa 36,1–45,0 | tela própria de entrada do nome, com fumaça escura (`GameTutorial::add(0,1)`) | **não determinada**; não muda com A, B, C, D nem E. É um fundo de tela, sem destaque |
| Fala do soldado (`OverlayMessageWindow`) | alta 31,7 | escurecimento modal da janela | **não determinada**: não é o elemento 1000 da janela (C), nem a cue (D, E), nem a animação de abertura (que só leva a janela a opacidade 1,0) |

Funções novas abertas nesta etapa, todas listadas antes de abrir e só lidas:
- `AlertWindowCW::AlertWindowCW` (0xf8d810) e `onOpen` (0xf8d8b0);
- `Window::Window()` (0xd7ca60) e `Window::onOpen` (0xd7dd70);
- `OverlayMessageWindow::animateOpen` (0x105f8b0);
- `GameTutorial::onSetName` e `onFinishSetName` (0x12dd730–0x12dd950);
- `Profile::*Tutorial*` (item 3);
- `Text::getFor` (0xb5a1b0, item 4).

Leitura de `AlertWindowCW`:
- o construtor transforma o elemento 1000 num painel de 200 × 120 em cinza
  0x333333;
- `onOpen` só pausa o jogo em batalha.

## Progresso do tutorial (item 3)

Lidos `Profile::getTutorialViewCount` (0xb714d0), `viewTutorial` (0xb71520),
`setTutorialAsViewed` (0xb71550), `setTutorialAsNotViewed` (0xb715f0),
`setTutorialMaxViewCount` (0xb71640), `doViewTutorial` (0xb6fb80) e
`hasViewedTutorial` (0xb6fd30).

- **Onde fica:** dois `std::map<int,int>` globais.
  - `Profile::tutorials` (GOT 0x16d8928) guarda id → quantas vezes foi visto.
  - `Profile::maxTutorialViewCount` (GOT 0x16d8930) guarda id → limite.
- **Valor que marca concluído:**
  - `hasViewedTutorial(id, n)` é verdadeiro quando a contagem é ≥ n;
  - com n < 0, o limite vem de `maxTutorialViewCount`, que vale 1 quando o id
    não está lá;
  - na prática, **contagem 1 = visto**.
- **No jogo (despejo do mapa, execução RT):** perfil novo com 186 ids, todos
  em 0. Depois de cada `add`:
  - 0, 3, 4 e 6 passaram a 1;
  - o 1 (mapa da campanha) continuava 0 no fim da execução.
- **Recriar "pendente" sem recomeçar do zero:** dá, pelo próprio jogo.
  - `Profile::setTutorialAsNotViewed(id)` zera a contagem de um id.
  - `setTutorialAsViewed(id, n)` grava n.
  - Numa cópia do perfil, o carregador poderia chamar
    `setTutorialAsNotViewed` para os ids desejados (0, 1, 3, 4, 6…) depois do
    carregamento e deixar o jogo salvar.
  - **Não testei**, e falta ler como esse mapa vai para o `data.fm`
    (`Profile::save`, não lida).

## Chaves de texto do tutorial (item 4)

Registradas pelos trampolins no GOT de `Text::get` (0xb580c0) e `Text::getFor`
(0xb5a1b0), só dentro de `GameTutorial::add`. As falas usam
`Text::getFor(2, id, índice)`; os rótulos das cues, `Text::get(chave)`.

| Passo (`add` id/sub) | Chave | Texto (inglês) | Onde aparece |
|---|---|---|---|
| 0/1 | `getFor 2/0/1` | "What is your name, Nobleman?" | tela do nome |
| 0/1 | `get 1795` | "Jackson S. Grant" (nome padrão) | caixa do nome |
| 0/2 | `getFor 2/0/2` | "Welcome back to the Capitol, [name]. Unfortunately there is no time to waste - the enemy is at our doorstep! ‖ Our armies are at least a day's march away, so for now it will be up to you to stop the enemy!" | fala do soldado, 2 páginas |
| 0/3 | — (`getFor 2/0/0` vazio) | sem texto | cue no botão de batalha |
| 1/1 | — (`2/1/0` e `2/1/2` vazios) | sem texto | cue no botão da campanha |
| 3/1 | `get 397` | "Drag to Move" | cue do joystick (batalha) |
| 3/2 | `get 398` | "Drag to Look" | cue do olhar |
| 3/3 | — (`2/3/*` vazios) | sem texto | cue |
| 4/1 | `get 399` | "Toggle Run On/Off" | cue do botão de correr |
| 4/2 | `get 893` | "Look in the direction you want to run" | cue com setas |
| 4/3 | — | sem texto | cue |
| 6/1 | `getFor 2/6/2` | "Take cover near the enemy." | mensagem no topo |

São esses os textos que a G9.3 trocaria: 397, 398, 399, 893 e, eventualmente,
as falas. Os do Hub não falam de toque. Limite dos trampolins: um 7º argumento
inteiro passado na pilha seria lido deslocado; nenhum texto registrado tinha
isso.

## O que ficou não determinado

1. A peça escura da **fala** (`OverlayMessageWindow`, 31,7) e a da **tela do nome**.
2. As peças da máscara além do sprite `+0x608` (inferência acima, não lida).
3. Quando o id 1 (mapa da campanha) é marcado como visto.
4. Como `Profile::tutorials` é gravado no `data.fm` e se a cópia com ids
   zerados volta a mostrar o tutorial (não testado).
5. O resto do tutorial da primeira batalha depois do passo 6 (não percorrido).
6. Português: os textos foram registrados em inglês (idioma em uso); as chaves
   valem para qualquer idioma.

## O que mudou

| Arquivo | Mudança |
|---|---|
| `src/g9diag.cpp` | modos **D** (alfa da cue de menu 0) e **E** (estilo de batalha nos menus); trampolins de `Text::get`/`getFor` no GOT (registro só dentro de `GameTutorial::add`); despejo de `Profile::tutorials` após cada `add`. Bytes conferidos antes de cada troca |
| `src/loader.cpp`, `build.sh` | sem mudança desde a G9.3a |

## Integridade

`data.fm` real `001c6f96…`, biblioteca `51ab41be…`, `g82loader.exe`
`de7b2e59…` e os `g9diag` anteriores: iguais. Nenhuma queda em 7 execuções.
Hashes em `G9_3B_HASHES.sha256`. Logs `logs/g9/run-RD/RE/RT.log`; desmontagens
novas em `logs/g9/*.asm`.

## Para decisão (não feito)

A correção definitiva da D4 pode ser o modo E como está (um byte, só na
memória): menus com o destaque branco da batalha, sem escurecimento. A
alternativa é manter o furo com um preto mais leve (alfa menor em vez de 0).
Os escurecimentos da fala e da tela do nome ficam fora até serem
identificados, se a D4 também os incluir.
