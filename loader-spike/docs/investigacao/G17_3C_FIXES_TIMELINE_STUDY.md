# G17.3c — Correção dos botões de machinima e estudo da linha do tempo

Build de trailer `build/g173c.exe`, SHA-256 `0a728d6c6ac75eb67785a97e395b26cc6d324b545ed7198144235f10702fba9e`
(`g173` + `-DG173C`, só com `-DG15_TRAILER`). Entregue para teste físico, sem aceite. Rótulos: C = medido, I = inferido, ND = não determinado.

## Resumo

- **Causa do "mover não fez nada" (C, pelo log do seu teste):** o Modo Diretor entra **pausado**. A cena rodava com o jogo parado: o relógio ficou em 0,016 s, as ordens ficaram na fila e só foram executadas quando você saiu do Diretor. Nos meus testes da G17.3 eu apertava Espaço logo depois do F3, por isso o problema não apareceu.
- **Corrigido:**
  - START (e F6) tira a pausa;
  - novo botão RODAR/PAUSAR;
  - a barra avisa "PAUSADO" e diz se a ordem foi aceita ou recusada, com o motivo.
- **Seleção:** cada esquadrão ganhou um marcador fixo na tela, com o nome do ator, a cor do lado (azul aliado, vermelho inimigo) e dourado no escolhido. Os marcadores não se amontoam e o clique no corpo continua como segunda via (C).
- **Linhas de movimento:**
  - o caminho do esquadrão até o destino, com um ponto no fim;
  - as ordens ainda por vir, em tom mais escuro;
  - por lado, com o escolhido em dourado (C).
- **Barra independente do HUD:** o H só mexe no painel do Diretor. O F7 mostra ou esconde barra, marcadores e linhas; o F9 deixa a imagem limpa, sem barra, marcadores, linhas nem painel do Diretor, e os cliques continuam funcionando (C).
- **Medições:**
  - 77 soldados com marcadores e linhas a 1080p: 58–60 quadros/s;
  - 50 reinícios com ordens dos botões: todos idênticos;
  - ir a um instante T: 8 s em 75 ms, mas quem anda chega ao lugar errado (C). Detalhes na Parte B.

## Parte A — correções

### 1. Seleção por marcador

- O marcador fica acima da cabeça do soldado mais alto, sempre com o mesmo tamanho na tela.
- Mostra o nome do ator; o tipo aparece quando o nome não o contém, por exemplo `FRENTE (INFANTARIA)`.
- Quando dois marcadores se sobrepõem, o de cima sobe até ficar livre.
- O clique testa primeiro os marcadores e depois o corpo, como na g173.
- Os soldados do escolhido continuam com os pontos de destaque.
- Esquadrão fora da tela ou atrás da câmera fica sem marcador.

| Teste (C) | Resultado |
|---|---|
| Cliques em marcador com a câmera parada (R1, R2) | 5 de 5 acertos |
| 77 soldados, câmera de medição em movimento (Q1) | 6 de 6 esquadrões escolhidos: 4 pelo marcador e 2 pelo corpo. O roteiro clicava numa posição de até 1 s antes, e o marcador já tinha se movido |
| Custo | Clique no marcador desprezível; clique no corpo 0,03–0,04 ms |

No seu teste físico com a g173, os cliques no corpo acertaram 10 vezes, e várias tentativas caíram no vazio (C, log).

### 2. Ordens

Todas testadas com cliques simulados na janela, não só por roteiro (C, R2):

| Ordem | Resultado |
|---|---|
| ANDAR + clique no chão | Aceita, gravada e executada; chegou |
| CORRER | Interrompeu o ANDAR e chegou em 4,45 s |
| OLHAR | Virou |
| ESPERAR → 1 S | Terminou em 1 s |
| LINHA | Formação refeita |
| MORRER → UM | Morreu |
| REMOVER | Saiu de cena |
| Clique no céu | "RECUSADA: SEM DESTINO, ESSE PONTO NAO E CHAO" |
| START com o Diretor pausado | A pausa sai: "the Director was paused; the scene runs now" |
| RODAR / PAUSAR | Alterna a pausa do Diretor |
| RESET | Volta ao início, tira a pausa e repete as ordens gravadas |

- **Mensagens na barra:**
  - `ACEITA: <ATOR>: <ORDEM>`;
  - `NA FILA, CENA PAUSADA (ESPACO OU RODAR)`;
  - `RECUSADA:` com o motivo: START, esquadrão, ninguém vivo ou sem destino;
  - `<ATOR>: PONTO INALCANCAVEL, N DE M PARARAM A X DO DESTINO`, quando a tropa para longe do destino.
- Ponto inalcançável: o jogo não avisa antes de andar. O motivo só aparece depois, quando a tropa para (I).

### 3. Linhas de movimento

- **O que o modo tático usa (C, leitura do binário):**
  - `SquadCommandLabel`, um rótulo por esquadrão com `refreshWayPointMarkers` e `refreshTargetingArrow`;
  - `WayPointPath`, uma trilha de partículas entre os pontos de passagem do esquadrão (`Squad+0x8f8`);
  - um modelo 3D de seta.

  Esses objetos só existem no modo tático e dependem dos pontos de passagem do esquadrão, que os atores não usam. Reaproveitamos a ideia: trilha de pontos até o destino e marca no fim, desenhadas na camada da barra (I).
- **Como as linhas aparecem:**
  - o caminho da ordem em execução segue o caminho do próprio jogo para o primeiro soldado; quando o jogo ainda não montou o caminho, vira uma linha reta;
  - as ordens ainda por vir (ANDAR e CORRER) aparecem encadeadas, em tom mais escuro, até 8 por esquadrão;
  - cores: azul aliado, vermelho inimigo e dourado no escolhido.
- **Quando somem:**
  - o caminho some quando a ordem termina;
  - no RESET as linhas voltam a mostrar todas as ordens gravadas que ainda vão acontecer (C, captura R2-reset).

### 4. Barra independente do HUD

| Tecla | Efeito (C) |
|---|---|
| H | Só o painel do Diretor; barra, marcadores e linhas ficam |
| F7 | Mostra ou esconde barra, marcadores e linhas |
| F9 | Imagem limpa: esconde barra, marcadores, linhas e o painel do Diretor; o segundo F9 devolve o painel como estava |

Com F7 ou F9, a cena, as ordens já dadas, F6, BACKSPACE e a escolha pelo clique no corpo continuam funcionando. Os botões, escondidos, não recebem clique.

### 5. Preservado

Ficaram iguais à g173: o arquivo `cena_g172.ini` no formato da G17.2, os atores implícitos, a moral restaurada a cada tomada, as sondas e os 80 atores. A `g173.exe` não mudou (C, hash).

## Medições (`--audio-null`, 1080p, cópia isolada, monitor 2)

| | Resultado (C) |
|---|---|
| a. 76 atores + Nobleman (77 soldados), sem IA, marcadores e linhas ligados (até 113 pontos de linha) | 58–60 quadros/s; CPU 88–96%; barra, marcadores e linhas 0,03–0,05 ms por atualização (pior 0,38 ms); reinício 88–99 ms; 3 tomadas idênticas |
| b. Clique no marcador com 77 soldados | 6 de 6 esquadrões certos (4 pelo marcador); custo desprezível |
| c. 50 reinícios com ordens dadas pelos botões | 50 de 50 idênticas (posição 0,000; 0 de 13 eventos diferentes); reinício médio 35 ms, pior 45 ms |

## Parte B — estudo da linha do tempo

### Como os programas fazem (I, documentação pública desses programas)

| Programa | Trilhas | Blocos | Tempo |
|---|---|---|---|
| Source Filmmaker | Um "animation set" por ator, com canais | Planos (shots) no editor de clipes; chaves no editor de movimento e no de curvas | Cabeça de reprodução, câmeras como objetos da cena |
| Blender | Dope Sheet: chaves por canal; NLA: trilhas por objeto | "Strips" de ações, que se movem, esticam, repetem e misturam | Régua, marcadores, faixa de pré-visualização, loop |
| Unreal Sequencer | Uma trilha por ator ligado à sequência; trilha de cortes de câmera; trilha de eventos | Seções com início e fim, que se arrastam e aparam | Arrastar a cabeça calcula a cena no tempo T, porque tudo é chave |
| Unity Timeline | Trilhas de animação, ativação, áudio, controle e sinais | Clipes que se movem, aparam e misturam | Pré-visualização arrastando a cabeça; marcadores e sinais |
| Garry's Mod (Stop Motion Helper) | Uma linha de quadros por entidade | Chaves por quadro | Arrastar a cabeça entre chaves |

Ponto comum: nesses programas, ir a um instante T é calcular o estado a partir das chaves. No nosso jogo não há chaves. Há ordens para uma simulação, e o estado só sai rodando a simulação.

### B1. Modelo

- **Trilha por esquadrão.** Cada bloco é uma linha do bloco `[ator]`, como `t=6.383 anda 36 -40`. O início do bloco é o `t=`.
- **Duração do bloco:**

  | Ordem | Duração |
  |---|---|
  | `espera`, `morre ... em S` | A própria ordem |
  | `anda`, `corre` | Estimada pela distância dividida pela velocidade (cerca de 75 por segundo andando); a real vem da tomada anterior (I) |
  | `olha`, `forma` | Curta |

- **Linhas sem `t=`** (encadeadas, ou com gatilho `apos` ou `chega`) aparecem presas ao bloco anterior. Ao arrastar uma delas, ela ganha um `t=`.
- **Trilha de eventos:** `cria`, efeito de surgir, tiro e golpe encenados. Já cabem nos blocos `[ator]` como instruções.
- **Trilha de câmera:** pede uma seção nova, por exemplo `[camera]` com `t=X camera x y z giro inclinacao fov`.
- **Compatibilidade:**
  - a g172 e a g173 provavelmente recusariam a seção nova (I);
  - proposta: dados só da interface (cor, trilha recolhida, marcadores) em comentários `#@`, que os leitores antigos ignoram;
  - a câmera, numa seção que só a G17.4 lê, avisando nas builds antigas.

### B2. Interações mínimas

| Interação | Como |
|---|---|
| Cabeça de reprodução | Segue o relógio da cena |
| Play e pausa | Os mesmos START, STOP e RODAR/PAUSAR |
| Arrastar bloco no tempo | Muda o `t=` |
| Mudar duração | Só `espera` e o espalhamento de `morre` |
| Apagar | A fila de ícones já faz |
| Desfazer e refazer | Pilha de cópias do arquivo por edição (o `.bak` atômico já existe) |

O jogo hoje só entrega cliques ao carregador. Arrastar exige repassar o movimento do mouse com o botão segurado, mudança pequena no `platform.cpp`, a sondar (ND).

### B3. Ir para um instante T

Sonda medida (C): `sonda_salto = 8` no `[cena]`, nesta build. A cada tomada, a partir da segunda, ela reinicia e roda a atualização do próprio jogo até t = 8 s, sem desenhar.

| | Resultado (C) |
|---|---|
| Custo | 480 atualizações em 75 ms (0,16 ms cada), 106× mais rápido que o tempo real; memória +0,0 MB |
| Repetição | As 3 tomadas com salto saíram idênticas entre si |
| Fidelidade | Diferentes da tomada normal: até 41 unidades e 3 de 17 eventos (uma chegada às 8,50 s em vez de 7,05 s) |

- **Por quê (C/I):** durante o salto, os soldados andaram a cerca de 1/10 da velocidade. A passada depende da animação, que só avança quando o quadro é desenhado: o mesmo achado da G9.9i (I). Parado e virando, o salto acerta; andando, não.
- **O que não volta ou fica errado:**
  - os sons dos eventos pulados tocam todos juntos no salto; seria preciso silenciar (I, não medido com som);
  - efeitos e partículas já criados, como fumaça e explosões, podem estar no estágio errado (ND);
  - a pose das animações em T (ND);
  - os raios do efeito de surgir usam o sorteio comum, então mudam de forma (I).
- **Aceitável?** Ainda não. Antes é preciso descobrir se dá para avançar a animação junto, chamando o avanço do esqueleto que o Diretor já intercepta (`skelAdv`), em outra sonda. Sem isso, o salto só serve para cenas paradas.
- Não implementado como recurso, e sem promessa de voltar no tempo.

### B4. Convivência

- A linha do tempo fica embaixo, no lugar da fila de ícones.
- Escolher uma trilha escolhe o esquadrão, com marcador e linhas em destaque.
- Marcadores e linhas continuam no 3D; com a cabeça arrastada, mostram o estado em T.
- Câmera do Diretor livre durante a edição. A trilha de câmera só manda quando "câmera do roteiro" estiver ligada, com uma tecla para soltar.
- F7 esconde a linha do tempo junto; F9 esconde tudo para gravar; o H continua só no painel do Diretor.

### B5. Custos e riscos da interface

| Item | Avaliação |
|---|---|
| Desenho | Feito com as peças do jogo (preenchimento e texto). Cada bloco são 2 objetos; com 12 esquadrões e 10 blocos, cerca de 250 objetos. Hoje 1.000 pontos custam 0,03–0,05 ms (C) |
| Tela | 569 × 320 unidades; em 1080p, 1 unidade ≈ 3,4 px. Uma régua de 540 unidades para 60 s dá 0,11 s por unidade; precisa de zoom para cenas longas (I) |
| Fonte | A do jogo, só maiúsculas e de tamanho fixo por escala; nomes longos precisam ser cortados (C) |
| Mouse | Só cliques chegam hoje; arrastar exige o movimento com o botão segurado (sonda); a roda já é do FOV no Diretor, então seria preciso Ctrl+roda para o zoom do tempo (I) |
| Telas fora de 16:9 | Não testadas (ND) |

### B6. Etapas propostas (da menor para a maior)

| Etapa | O que faz | Custo | Risco |
|---|---|---|---|
| G17.4a | Régua com cabeça de reprodução que lê o roteiro, com tiques de cada ordem; toca e para (START/STOP/RESET) | Baixo | Baixo |
| G17.4b | Trilhas por esquadrão com blocos só para ver; clicar no bloco escolhe; apagar | Baixo a médio | Baixo |
| G17.4c | Arrastar no tempo, mudar duração, desfazer e refazer (antes, sonda do arrastar no `platform.cpp`) | Médio | Médio |
| G17.4d | Ir para um instante T (antes, sonda da animação no salto e silêncio dos sons) | Médio | Alto |
| G17.4e | Trilha de câmera (chaves do Diretor, interpolação), com seção nova no arquivo | Médio a alto | Médio |
| G17.4f | Trilha de eventos (criar, surgir, tiro e golpe encenados); depende da etapa de criar e atacar | Médio | Médio |

## G17.3b — SAVE e LOAD (proposta, sem mudança)

- Cenas nomeadas, em vez de um único `cena_g172.ini`.
- O SAVE grava junto a composição de tropas da batalha, e o LOAD confere e recusa com aviso.
- Nomes estáveis para os atores implícitos (lado, tipo e posição inicial).
- Os dados da linha do tempo (`#@`) seguem no mesmo arquivo.

## Como testar fisicamente

No PowerShell, no Philips:

```
cd E:\noblemen_pc_research\loader-spike
.\build\g173c.exe --monitor 1
```

1. **Ligar:** em SKIRMISH, entre numa batalha, aperte F3 e clique em START (não precisa de Espaço). A barra deve dizer que a cena roda.
2. **Escolher:** clique num marcador colorido; ele fica dourado.
3. **Ordens:**
   1. ANDAR e um clique no chão: a linha aparece, o esquadrão anda e a barra diz "ACEITA".
   2. Repita com CORRER, OLHAR, ESPERAR, MORRER e REMOVER.
4. **Teclas de tela:**
   1. Aperte H: o painel do Diretor some e a barra fica.
   2. F7 esconde e mostra a barra.
   3. F9 deixa a imagem limpa, e F9 de novo devolve tudo.
5. **Repetir:** aperte RESET. Tudo volta e as ordens se repetem, com as linhas das próximas ordens.

Sucesso: a ordem anda na hora, e a linha e a barra confirmam. Falha: um marcador que não seleciona, uma ordem sem efeito com a barra dizendo "ACEITA", ou um clique que passa para o jogo por baixo da barra.

## Riscos e o que não foi verificado

- **Não verificados:** mouse e teclado físicos; o olhar com o botão direito; telas fora de 16:9; muitos esquadrões perto uns dos outros (mais de 12 marcadores na mesma área).
- **Esquadrão fora da tela:** não tem marcador. Para escolhê-lo, é preciso trazê-lo à vista.
- **Linhas:** com poucos pontos, um esquadrão muito longe mostra a linha espaçada (I).
- **Modo de destino:** com ANDAR, CORRER ou OLHAR ligado, o clique vai para o chão, mesmo em cima de um marcador. Para escolher outro esquadrão, desligue o modo clicando no botão de novo.
- **F9 ao sair do Diretor:** com F9 ligado, a imagem limpa continua na próxima entrada no Diretor até outro F9 (C, por código).
- **Builds testadas:**
  - R2 rodou em `e53f51f2…`, Q1 e Q2 em `a80f7720…`, R3 e S1 na final `0a728d6c…`;
  - entre elas só mudaram o F9 com o painel do Diretor, o texto "PAUSADO" e a sonda do salto, que fica desligada sem `sonda_salto`.

## Código

- Novo: `src/g173c_scene.cpp`, criado da g173; a `src/g173_scene.cpp` não mudou.
- Acréscimos sob `#ifdef G173C`:
  - `src/platform.cpp`: F7 e F9 no Diretor;
  - `src/g99f_director.cpp`: ler e mudar a pausa e o painel.
- `build.sh`: alvo `OUT=g173c`.
- Só para teste: a variável `NOBLEMEN_G173C_TEST`, que registra a posição dos botões antes do START.
- Sem `-DG173C`, o código de `g173`, `g172`, `g171`, `g158b`, `g161b` e `g141` é idêntico ao de antes após o pré-processador (C).
- `g173.exe` e builds anteriores, perfis protegidos e `kroma-studio` (28 de 28) com hash igual. O perfil de trailer tinha mudado no seu teste físico, antes desta etapa, e foi tomado como novo ponto de partida. `E:\noble_portable` continua ausente.
- Evidências em `logs/g17/g17_3c/` (contêm cópia do perfil: não distribuir). Sem commit, push ou upload.
