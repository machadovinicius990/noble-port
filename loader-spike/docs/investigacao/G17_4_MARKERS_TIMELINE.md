# G17.4 — Marcadores estáveis, seleção tática, H limpa tudo e linha do tempo

Build de trailer `build/g174.exe`, SHA-256 `a94f45b98cec45a23248eccf2628440726f36d08fd2ee9b0f58680c0bf958707`
(`g173c` + `-DG174`, só com `-DG15_TRAILER`). Entregue para teste físico, sem aceite. Rótulos: C = medido, I = inferido, ND = não determinado.

## Resumo

- **Por que os marcadores piscavam e saíam do lugar (C):**
  - O Modo Diretor move a câmera dentro de `Layer3D::render`, depois da atualização do jogo. A g173c projetava os marcadores na atualização, com a câmera do quadro anterior.
  - A cada quadro, a g173c ainda reordenava os marcadores pela altura na tela; quando dois trocavam de ordem, os dois pulavam.
  - Com a câmera parada, o erro era 0; com ela andando, a média ficava entre 63 e 94 px e havia de 27 a 30 saltos por segundo.
- **Corrigido:**
  - o marcador é posto no próprio quadro que é desenhado, logo antes da camada de cima, já com a câmera nova;
  - ancorado no meio do esquadrão, na altura de uma cabeça;
  - ordem fixa, por esquadrão;
  - histerese no afastamento e nas bordas da tela.

  Com a câmera andando: 0 px de erro e 0 a 0,4 salto por segundo (C).
- **Sistema tático:** não serve no Modo Diretor. Ele só cria rótulos para os esquadrões que o jogador comanda (sem inimigos), pausa o jogo, e os rótulos ficam na camada de HUD que o Diretor esconde (C, leitura do binário). Mantive o marcador, agora corrigido.
- **H esconde tudo:** barra, marcadores, linhas, linha do tempo e painel do Diretor. O H de novo devolve tudo. A cena e as ordens já dadas continuam (C).
- **Linha do tempo (G17.4a e G17.4b):**
  - régua com cabeça de reprodução, tempo atual e duração;
  - uma trilha por esquadrão, com blocos coloridos por tipo de ordem;
  - clique no bloco ou na trilha escolhe o esquadrão; APAGAR (ou DELETE) apaga o bloco;
  - trilhas recolhíveis, gravadas como `#@` no arquivo, e rolagem (C).
- **Medições:**
  - 77 soldados com tudo ligado: 57–60 quadros/s;
  - 50 reinícios com ordens dos botões: 50 de 50 idênticos;
  - a tela não 16:9 não foi verificada.

## Parte A — correções

### 1. Marcadores estáveis

| Hipótese | Resultado |
|---|---|
| Câmera de um quadro atrasado | **Confirmada (C).** O Diretor move a câmera em `Layer3D::render` (`g99f_director.cpp`, `h_l3d_render`); a g173c projetava na atualização, que vem antes |
| Troca de altura pela regra anti-amontoado | **Confirmada (C, código):** reordenação pela altura na tela a cada quadro |
| Projeção com matriz errada | Descartada: com a câmera parada o erro era 0 (C) |
| Soldado mais alto mudando | Contribuía (I): âncora era "a cabeça mais alta"; trocada pela média do esquadrão |

- **Correções:**
  - os marcadores e as linhas são postos em `g174_before_top_render()`, chamado pelo gancho do Diretor em `Layer2D::render` para a camada de cima, depois de `Layer3D::render`;
  - mesma thread da atualização (C, log: thread 2604 nas duas);
  - âncora: média dos soldados vivos, a 45 unidades do chão;
  - o marcador do esquadrão N é sempre a caixa N, com texto fixo;
  - afastamento: sobe rápido quando precisa, só desce depois de 6 unidades de folga e devagar;
  - bordas: aparece a 20 unidades da borda e só some a 60;
  - não é preso na borda: sai da tela com o esquadrão.
- **Medição b** (mesma batalha, a g173c reproduzida na mesma build por `marcador_antigo = sim`, 5 s em cada caso, C):

| Câmera | Antes (g173c): erro médio / pior / saltos / liga-desliga | Agora (g174) |
|---|---|---|
| Parada | 0 px / 0 px / 0 / 0 | 0 px / 0 px / 0 / 0 |
| Andando de lado (D, A) | 63 px / 578 px / 29,5 por s / 0,8 por s | 0 px / 0 px / 0,4 por s / 1,6 por s |
| Andando para a frente (W, S) | 94 px / muito alto / 26,5 por s / 0,4 por s | 0 px / 0 px / 0 / 0,4 por s |

- "Erro" é a distância na tela entre o centro do marcador e o meio do esquadrão.
- "Liga-desliga" de 1,6 por s ao andar de lado: esquadrões entrando e saindo da imagem, esperado.
- Com 77 soldados e a câmera de medição em movimento: 0,34 salto por s (C).

### 2. Seleção pelo sistema tático (leitura do binário, C)

- **Entrada no modo tático:** `Controls::onCommand` alterna `env+0xa98`, pausa o jogo (`GamePauseWindow::pause`) e percorre `Squad::activeSquads`.
- **Quais esquadrões ganham rótulo:** chama `addSquadCommandLabelFor` (vtable `Controls` +0xd68) só para esquadrões que passam pelo teste do slot 0xab0 (I: os que o jogador comanda) e pelo teste do slot 0x920.
- **Rótulo:** `SquadCommandLabel(Squad*)` é um Sprite filho de `Controls`. `Controls` é a própria camada de HUD (`Layer2D`) que o Diretor esconde; no log do Diretor, `layer2D` e `controls` são o mesmo endereço.
- **Clique:** chega por `Environment::onInput` → `SquadCommandLabel::inputTap`.
- **Linha:** `refreshWayPointMarkers` cria um `WayPointPath` (trilha de partículas) a partir dos pontos de passagem do esquadrão.
- **Seta:** `refreshTargetingArrow` usa um modelo 3D.

| Pergunta | Resposta |
|---|---|
| (a) Modo tático com atores sem IA e selecionar? | Só os esquadrões do jogador, e com o jogo pausado. Os inimigos não ganham rótulo. As ordens do tático viram pontos de passagem que a IA do esquadrão executa, e nossos atores não têm IA (C/I) |
| (b) Pontos de passagem só para desenhar? | Possível em princípio, com `Squad::addWayPoint` (I). Mas o rótulo só existe no modo tático, e ao sair da cena os esquadrões voltariam com pontos de passagem sobrando; seria preciso limpar (`Squad::clearWayPoints`) |
| (c) Rótulo e linha do tático no Diretor? | Não: estão na camada de HUD que o Diretor esconde. Mostrá-la traria o HUD do jogo de volta para a imagem (C) |
| (d) Implementar? | Não implementado. Mantido o marcador corrigido, e as linhas no estilo do tático (trilha de pontos) |

### 3. H esconde tudo

| Tecla | Efeito (C) |
|---|---|
| H | Esconde barra, marcadores, linhas, linha do tempo e painel do Diretor; o segundo H devolve tudo |
| F9 | Igual ao H (mantido para quem já usava) |
| F7 | Só a linha do tempo (para ganhar espaço na tela) |
| DELETE | Apaga o bloco escolhido (igual ao botão APAGAR) |

- Escondido, a cena roda e as ordens já dadas continuam. Os cliques não fazem nada, para não dar ordens às cegas durante a gravação.
- O F7 da g173c (barra) deixou de existir. A barra só some com o H, junto com o resto: uma tecla a menos.

### 4. Preservado

`cena_g172.ini` no formato da G17.2, os 80 atores, o RESET, a moral, as ordens e os avisos da barra continuam como na g173c (C, testes R e Q). A fila de ícones da g173c deu lugar à linha do tempo, que mostra as mesmas ordens e também apaga.

## Parte B — linha do tempo (G17.4a e G17.4b)

### Como ficou

- **Painel:** fica embaixo, entre a barra de botões e a linha de avisos. Ocupa cerca de 22% da altura com 6 trilhas abertas.
- **Régua:** marcas de tempo, um tique por ordem, cabeça de reprodução dourada e "tempo / duração" (por exemplo `10.2 / 15 S`). A duração é arredondada para 5 s e cresce com as ordens e com o tempo. A cabeça acompanha START, RODAR/PAUSAR e RESET.
- **Trilhas:** uma por esquadrão, azul aliado e vermelho inimigo, mais clara no escolhido. Nome cortado com `~` acima de 22 letras.
- **Blocos:** um por linha do roteiro, com o tipo escrito quando cabe.

  | Tipo | Cor |
  |---|---|
  | ANDA | Verde |
  | CORRE | Laranja |
  | OLHA | Azul-claro |
  | ESPERA | Cinza |
  | MORRE | Vermelho |
  | SOME | Roxo |
  | FORMA | Amarelo |
  | Escolhido | Dourado |
  | Já terminado | Mais escuro |

- **Onde cada bloco fica no tempo:**
  - início: o `t=`; se a ordem já começou, o instante real;
  - duração: a real; se ainda não aconteceu, a da tomada anterior; senão, estimada (ANDA a 75 por s, CORRE a 150 por s, ESPERA e MORRE pelos números da ordem).
- **Cliques:**

  | Clique | Efeito |
  |---|---|
  | Bloco | Escolhe o esquadrão e o bloco; APAGAR ou DELETE apaga a linha do arquivo |
  | Trilha ou nome | Escolhe o esquadrão; destaca marcador e linhas |
  | `-` / `+` | Recolhe ou abre a trilha |
  | `^` / `V` | Rola quando há mais de 6 trilhas |

- **Arquivo:** trilhas recolhidas ficam em `#@ trilhas_recolhidas = ...` no `[cena]`. As builds anteriores ignoram, porque a linha é comentário (C, leitura do código do parser).
- **Testes (C, cliques simulados na janela):** bloco escolhido; bloco apagado pelo botão APAGAR (`espera 8` saiu do arquivo); trilha escolhida; recolher e abrir; rolagem; H; F7; RESET.
- **Não implementado, como pedido:** arrastar, mudar duração, desfazer, ir ao instante T, trilha de câmera e de eventos.

### Sondas que a G17.4c precisa

- **Arrastar:**
  - hoje o `platform.cpp` só repassa o clique esquerdo (`WM_LBUTTONDOWN`) às cenas;
  - a sonda é repassar o movimento com o botão segurado (`WM_MOUSEMOVE` com `MK_LBUTTON`) e o soltar (`WM_LBUTTONUP`);
  - medir o atraso, o arrasto fora da janela (`SetCapture`) e o conflito com o olhar do botão direito.
- **Ir ao instante T com animação:** o Diretor já intercepta o avanço do esqueleto (`skelAdv`). A sonda chama esse avanço a cada atualização do salto e compara com a tomada normal (o salto da G17.3c errava quem anda).
- **Teclas no canal de teste:** o canal de teste do carregador não conhece DELETE; um nome a mais no `loader.cpp` permitiria testá-la sozinho.

## Medições (`--audio-null`, cópia isolada, monitor 2)

| | Resultado (C) |
|---|---|
| a. 76 atores + Nobleman (77 soldados), sem IA, marcadores, linhas e linha do tempo, 1080p | 57–60 quadros/s; CPU 88–98%; barra e linha do tempo 0,32 ms por atualização em média (pior 17 ms, na gravação do APAGAR); marcadores 0,34 salto/s |
| b. Marcadores antes e depois | Tabela da Parte A |
| c. 50 reinícios com ordens dadas pelos botões (ANDAR gravado e executado; o MORRER gravado caiu depois dos 12 s de cada tomada) | 50 de 50 idênticas (posição 0,000; 0 de 10 eventos diferentes); reinício médio 38 ms, pior 68 ms |
| d. Tela não 16:9 | Não verificada: mudar a janela para 1440 × 900 só estica a imagem de 16:9; a 16:10 de verdade exige abrir o jogo nesse tamanho, e o roteiro de menus só funciona em 16:9. A linha do tempo usa a largura real da tela (código), sem teste (ND) |

## Como testar fisicamente

No PowerShell, no Philips:

```
cd E:\noblemen_pc_research\loader-spike
.\build\g174.exe --monitor 1
```

1. **Ligar e conferir os marcadores:** em SKIRMISH, entre numa batalha, aperte F3 e clique em START. Ande com WASD e mova o mouse: os marcadores devem seguir os esquadrões, sem pular nem piscar.
2. **Dar ordens:** clique num marcador, em ANDAR e no chão. Na linha do tempo aparece um bloco verde na trilha do esquadrão, e a cabeça dourada avança.
3. **Apagar um bloco:** clique no bloco e depois em APAGAR (ou DELETE). O bloco some.
4. **Trilhas:** clique em `-` para recolher uma trilha e em `+` para abrir. Com mais de 6 esquadrões, use `^` e `V`.
5. **Imagem limpa:** aperte H; não pode sobrar nada na tela, e a cena continua. H de novo devolve tudo. F7 esconde só a linha do tempo.
6. **Repetir:** aperte RESET. A cabeça volta ao 0 e os blocos mostram as próximas ordens.

Sucesso: marcadores firmes com a câmera em movimento, e linha do tempo e arquivo iguais. Falha: marcador que pula, H que deixa algo na tela, ou bloco que apaga a ordem errada.

## Riscos e o que não foi verificado

- **Não verificados:** teclado, mouse e áudio físicos; a tecla DELETE (o canal de teste não a conhece; APAGAR funcionou); telas fora de 16:9; muitos esquadrões perto uns dos outros.
- **Custo da linha do tempo:** recalcula as trilhas a cada atualização, 0,3 ms em média; com 20 ou mais esquadrões cheios de ordens pode crescer (I).
- **Blocos sem `t=`** (encadeados, `apos`, `chega`): a posição é estimada até a ordem acontecer na tomada; depois, usa o tempo real.
- **Cliques com tudo escondido:** não fazem nada. É intencional, para não dar ordens às cegas.
- **Painel:** com 6 trilhas abertas, ocupa cerca de 22% da altura da tela. Para filmar, use o H ou o F7.
- **Builds testadas:** T1, B1, Q1, W1 e Q2 rodaram na final `a94f45b9…`; a primeira tentativa do T1 rodou numa build anterior e não entra nas medições.

## Código

- Novo: `src/g174_scene.cpp`, criado da g173c; a `src/g173c_scene.cpp` não mudou.
- Acréscimos sob `#ifdef G174`:
  - `src/g99f_director.cpp`: chamada no desenho da camada de cima;
  - `src/platform.cpp`: tecla DELETE no Diretor.
- `build.sh`: alvo `OUT=g174`.
- Sem `-DG174`, o código de `g173c`, `g173`, `g172`, `g171`, `g158b`, `g161b` e `g141` é idêntico ao de antes após o pré-processador (C).
- `g173c.exe` e builds anteriores, perfis protegidos e `kroma-studio` (28 de 28) com hash igual. O perfil de trailer tinha mudado no seu teste físico da g173c e foi tomado como novo ponto de partida. `E:\noble_portable` continua ausente.
- Evidências em `logs/g17/g17_4/` (contêm cópia do perfil: não distribuir). Sem commit, push ou upload.

## Proposta da G17.4c (não iniciada)

1. **Sonda do arrastar** no `platform.cpp`: movimento com o botão esquerdo segurado e o soltar.
2. **Arrastar bloco no tempo:** muda o `t=`. Bloco encadeado ganha `t=` ao ser arrastado.
3. **Mudar a duração** de ESPERA e do espalhamento de MORRE pela borda do bloco.
4. **Desfazer e refazer:** pilha de cópias do arquivo por edição, com Ctrl+Z e Ctrl+Y.
5. **Zoom do tempo** com Ctrl+roda, porque a roda sozinha é o FOV do Diretor.

Custo médio, risco médio. "Ir ao instante T" fica para depois da sonda da animação no salto.
