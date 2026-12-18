# G17.6 — Correr, avião, tiro encenado e estudo de posicionamento

Data: 2026-12-15. Build de trailer, sob `-DG15_TRAILER`.

**Entregue para teste físico, sem aceite.**

Rótulos: C = medido ou lido no binário; I = inferido; ND = não determinado.

## 0. Resumo

- **Build:** `build/g176.exe`, SHA-256 `4f41f28244b4649c4d5f3d1d832f9e46d5151a72eec78407d801a0a956994c39`. É a `g175b` + `-DG176`, com o arquivo novo `src/g176_scene.cpp` no lugar de `src/g175b_scene.cpp`.
  - O `build.sh` só ganhou o bloco `OUT=g176`; nenhum outro fonte mudou, então as builds anteriores ficam idênticas após o pré-processador.
  - `build/g175b.exe` continua `7844b398…`.
- **CORRER (C):** agora usa o clipe de corrida do jogo.
  - Causa: o `CWModel::setRunTo` liga a corrida e a velocidade, mas só reaplica as animações no herói.
  - Correção: a cena chama `CWModel::updateAnimations` (slot 0x15f0) logo depois.
  - Resultado: infantaria `walk` 56 u/s → `run` 193 u/s; elefante tem `run`; cavalaria galopa.
- **AVIÃO (C):**
  - não andava: ficava em ANDAR para sempre, a 0 u/s; a navegação do jogo não move o avião;
  - agora voa guiado pela cena, em linha reta, na altura em que está: ANDAR a 250 u/s, CORRER a 500 u/s, OLHAR gira;
  - o dirigível passou a chegar ao ponto;
  - o balão já andava pela navegação do jogo e continua assim.
- **TIRO ENCENADO (C):**
  - ordens `dispara GRAUS [vezes] [intervalo] [rajada]` e `atira ATOR [segundos] [intervalo] [rajada]`;
  - o tiro chama a sequência do próprio jogo (`startAttack` → `attackEffect` → `shootProjectile` → `playAttackSound`);
  - na captura: pose de mira, clarão no cano, fumaça e projétil traçante;
  - **dano desligado** enquanto a cena roda (`CWModel::takeDamage` recusado; 4 a 11 danos recusados por sessão, 0 mortes); morte só pela ordem `morre`;
  - 50 tomadas idênticas.
- **Barra:** botão ATIRAR (clique no chão = `dispara` naquela direção; clique no marcador de outro esquadrão = `atira`); bloco amarelo na linha do tempo. O formato do arquivo não mudou.
- **Estudo de implantação (Parte B):**
  - o jogo não tem fase de implantação (C);
  - as reservas nascem num ponto-base por lado, com sorteio de ±300 u para a frente e ±1.500 u para o lado (C);
  - proposta: implantação ao vivo no Diretor com clique no marcador e clique no chão, gravando `posicao` e `direcao`, que o RESET já respeita (§B.4).

## Parte A — Correções

### A.1 Correr, por tipo

O que o jogo faz (C, binário x86-64):

- **`CWModel::setRunTo(bool)`** (0x12165f0):
  - grava a flag `+0x1364`;
  - muda o estado para "running";
  - aplica o modificador "runMod" na velocidade;
  - só chama a troca de animações quando o modelo é herói (`+0x1341`).
- **`CWModel::updateAnimations`** (0x121a2c0, slot 0x15f0) escolhe os nomes de clipe por tipo. Com a flag de corrida ligada, o clipe de andar passa a ser `run`.
- **Correção:** chamar `updateAnimations` depois do `setRunTo`. A corrida dos soldados comuns usava a velocidade de correr com o clipe de andar.

Medido na build final (sessão R2: andar 300 u, esperar, correr 300 u de volta; amostra por segundo do primeiro soldado de cada esquadrão):

| Tipo | Andar: clipe, velocidade | Correr: clipe, velocidade | Observação |
|---|---|---|---|
| Infantaria (1005) | `walk`, 56 u/s | `run`, 193 u/s | Corrida verdadeira |
| Milícia (1004) | `run` (I: o jogo já usa corrida no andar deste tipo) | `run`, 224 u/s | — |
| Prisioneiro (1003) | `run` (idem) | `run`, 157 u/s | — |
| Dragão (1009) | `walk`, 60 u/s | `run`, 168–192 u/s | Corrida verdadeira |
| Cavalaria (1021) | `gallop` | `gallop`, 251 u/s | Já galopa no andar; correr é galope mais rápido |
| Cavalaria de assalto (1023) | `gallop`, 159 u/s | `gallop`, 204–305 u/s | Idem |
| Elefante (1055) | `walk`, 60 u/s | `run`, 73 u/s | Tem clipe de corrida |
| Landship (1053) | `walk`, 60 u/s | `walk`, 79 u/s | **Sem clipe de corrida:** passo acelerado |
| Gatling (1026) | `walk`, 45 u/s | `walk`, 74 u/s | Sem clipe de corrida: passo acelerado |
| Parrott, canhão (1029) | `walk`, 60 u/s | `walk`, 52 u/s | Sem clipe de corrida e sem ganho de velocidade |

- **Passada:** acompanha o clipe tocado (`run` ou `gallop`); a velocidade da passada em si é ND.
- **Som de passos:** ND (testes com `--audio-null`).

### A.2 Avião e voadores

- **Diagnóstico (C, sessão F1, build anterior à correção):** com ANDAR, o avião (1061) ficou na ordem 18 s:
  - velocidade 0, `isMoving` = 0;
  - altitude oscilando entre 715 e 775.
- **Causa:**
  - o `moveTo` do componente de navegação não o move (C);
  - o voo do avião no jogo vem de outro atualizador. Não está em `Environment::update` nem nas funções de movimento lidas: ND.
- **Correção:** avião (1061), dirigível (1034) e fragata (1035) são voados pela cena.
  - A posição é escrita a cada quadro, em linha reta, na altura atual: 250 u/s ao andar e 500 u/s ao correr.
  - O giro é aplicado direto no objeto; o sentido do ângulo é aprendido na primeira curva (log "yaw sign learned −1").

| Voador | Antes (C) | Agora (C, build final) |
|---|---|---|
| Avião (1061) | parado em ANDAR | ANDAR 400 u em 1,6 s; OLHAR girou; CORRER 800 u em 1,6 s |
| Dirigível (1034) | destino "não é chão livre", parou a 285 u | ANDAR chegou (0,0 u de erro); OLHAR girou |
| Balão (1060) | andava pela navegação (180 u/s) | igual, sem mudança |
| Fragata (1035) | não testada | mesma regra do dirigível; ND |

- **Limites:**
  - o voo é reto e a altura não muda (sem subir, descer, pousar nem fazer curva suave);
  - o avião tem só a animação parada (`idle`).
- Uma rota de bombardeio ou de rasante exigiria ordens novas (altura, curva) ou ler o voo do próprio jogo.

### A.3 Tiro encenado

- **Ordens:**
  - `dispara GRAUS [vezes] [intervalo] [rajada]`: vira para o ângulo e dá `vezes` saraivadas, a cada `intervalo` s (padrão 1), cada uma com `rajada` tiros a 0,15 s (1 a 10).
  - `atira ATOR [segundos] [intervalo] [rajada]`: cada soldado vira para um soldado do alvo e atira pelo tempo pedido.
- **O tiro:** chama `startAttack`, `attackEffect`, `shootProjectile` e `playAttackSound` do jogo, nessa ordem.
- **Repetição:** sorteio fixo por tiro (`Seed`), então o disparo se repete igual em cada tomada.
- **Tentativas descartadas, preservadas no log:**
  - só `startAttack`: 0 projéteis e nada visível;
  - o uso de arma do soldado: aceito em 31 de 144 tiros, só com alvo.

| Tipo | Arma de longo alcance | Projéteis por soldado e tiro | Visto na captura |
|---|---|---|---|
| Infantaria | sim | 2 (C) | pose de mira, clarão, fumaça, traçante (C, `logs/g18/g176/shots/X3-fire1.png`) |
| Milícia | sim | 2 | ND (fora do quadro) |
| Cavalaria | sim | 2 | ND |
| Gatling | sim | 2 | ND |
| Parrott, canhão | sim | 2 | ND |
| Dragão | sim | 2 | ND |
| Elefante | sim | 2 | ND |
| Avião | sim | 2 | ND |
| Whitworth, canhão | sim | 2 | ND |
| Prisioneiro | **não** (corpo a corpo) | 0 | não atira; anotado no log como "sem arma" |

- **Dano zero (C):** `CWModel::takeDamage` é recusado enquanto a cena está ligada. Sessões X3 e X4: 4 e 11 danos recusados, 39 de 39 vivos em todas as tomadas. A ordem `morre` usa outro caminho (slot 0xad0) e continua matando.
- **Repetição (C, X4):** 50 tomadas, desvio de posição 0,000 e eventos iguais (0 de 34 diferentes).
- **Sorteio do som:** ND (sem áudio nos testes); I: com o sorteio fixo deve repetir.
- **Animação:** o campo lido (`+0x4f8`) marcava `idle`, mas a captura mostra a pose de mira. A leitura do campo não serve para isso: animação de tiro por tipo é ND, exceto na infantaria (C pela captura).
- **Dois projéteis por tiro:** I, um vem do `startAttack` e outro do `shootProjectile`. Pode ficar com um só removendo uma chamada, se preferir.
- **Custo:** com 9 esquadrões atirando sem parar, 41–46 quadros/s, CPU 96–100% (X4). Sem tiros: 56–58.

### A.4 Barra

- **Botão ATIRAR** no primeiro grupo; os botões ficaram um pouco mais estreitos para caber.
- **Modo ATIRAR:**
  - clique no marcador de outro esquadrão = `atira NOME 3 1`;
  - clique no chão = `dispara GRAUS 3 1`;
  - mensagem de recusa se não for chão.
- **Teste por clique (B1):** gravou `t=0.700 dispara -2 3 1` e `t=0.700 atira i_1001_1 3 1` no arquivo. O formato da G17.2 não mudou; `#@` continua só para dados da interface.
- **Linha do tempo:** blocos ATIRA/DISPARA em amarelo (0xD8B41E). Por transparência, aparecem esverdeados sobre trilha azul e laranja sobre vermelha.

### A.5 Mantido

- Medido de novo na build final:
  - sem IA: 0 por segundo em todas as sessões;
  - marcadores: 0,0 px em 169 janelas;
  - 50 reinícios idênticos (M1);
  - LIMPAR e IGNORAR da faixa de aviso.
- Régua e gravação não mudaram no código (C, pelo diff).

## Medições

| Medição | Resultado (C) |
|---|---|
| a. Correr | tabela A.1 |
| b. Voadores | tabela A.2 |
| c. Tiro encenado, 50 tomadas | 50/50 idênticas; 0 mortes; danos recusados; 41–46 quadros/s com tiro contínuo |
| d. 80 atores, 1080p (M1, 77 soldados), 50 tomadas, câmera andando | 56–58 quadros/s, CPU 98–100%; reinício 84–111 ms; desvio 0,000, 76/76 vivos; marcadores 0,0 px; IA 0 |

## Parte B — Estudo: posicionar os soldados antes da batalha

### B.1 O que o jogo tem hoje (C, binário x86-64)

- **Fase de implantação:** não existe.
  - Nenhuma função com deploy, placement ou spawn de esquadrão em batalha.
  - Os únicos textos "deploy" são dicas de escudo.
  - `SpawnPoint` e `GameSpawnPoint` são do modo sobrevivência e de eventos, não da escaramuça.
- **Reservas** (`Environment::checkReserveArmies`, 0xf4d020):
  - a cada verificação, se a classe tem menos que o limite (`getMaxArmyCap`, 4/3/3), um exército de reserva entra;
  - a posição é um ponto-base do lado (um para a equipe local e outro para a adversária), apontado para um ponto central, mais `sRandFloat(−300, 300)` para a frente e, girado 90°, `sRandFloat(−1500, 1500)` para o lado;
  - a origem dos pontos-base: ND (I: do mapa).
- **Exército inicial:** já entra posicionado. Por analogia com as reservas e pelos logs da G17.x, nasce em torno do mesmo ponto-base (I). A G15.8 mostrou que dá para trocar os esquadrões logo depois de `Game::setUpSkirmishBattle` (C).
- **Formação dentro do esquadrão:** `Squad::getUnitPosition` (0xf0efe0) dá o lugar de cada soldado; a cena já desenha as próprias formações (linha, coluna, bloco, jogo).

### B.2 Reaproveitar o modo tático

- **Como ele move (C, G11.0):** cada esquadrão do jogador tem um `SquadCommandLabel`; tocar no chão gera uma ordem (`GameAction`) que o próprio esquadrão executa em `Squad::gameUpdate`.
- **Por que não serve à implantação no MACHINIMA:**
  - esse caminho está desligado: é a IA de esquadrão que bloqueamos;
  - os rótulos só existem para os esquadrões do jogador e ficam na camada de HUD que o Diretor esconde (G17.4).
- **O que se aproveita:** a ideia (rótulo por esquadrão, arrastar até o chão). O mecanismo, não (C/I).
- **O Diretor já tem o necessário (C, G17.3c/G17.4):** marcador por esquadrão (aliado e inimigo), clique no marcador para escolher e clique no chão com o teste de chão do jogo.

### B.3 Entrada e saída

- **Entrada:**
  - tropas da TROOPS (tipo e quantidade por lado, até 5 esquadrões, 4/3/3);
  - área permitida por lado (proposta: um círculo ou retângulo em volta do ponto-base de cada lado, raio configurável);
  - formação e direção.
- **Saída:** por esquadrão, o que o roteiro já grava: `posicao = frente direita` (relativa à `origem`), `direcao = graus` e `formacao`, no bloco `[ator]` do `cena_g172.ini`.
  - O RESET já recoloca cada ator na `posicao` (C, G17.2).
  - Atores automáticos ganham bloco próprio na primeira mudança, como fazem hoje os botões.

### B.4 Opções, da menor para a maior

| Opção | O que é | Custo | Risco | Depende de sonda |
|---|---|---|---|---|
| (a) Arquivo de texto | Já existe: `origem`, `posicao`, `direcao`, `formacao` | 0 (só documentar com exemplos) | nenhum | não |
| (b) Tela de cima, 2D | Mapa visto de cima, ícones por esquadrão, arrastar e girar; sem 3D | médio-alto: o jogo não tem mapa 2D do campo; precisaria do contorno do terreno | médio | sim: como obter a imagem ou os limites do campo (ND) |
| (c) Implantação 3D ao vivo no Diretor (**recomendada**) | Fase "IMPLANTAR" antes do START: câmera alta, clique no marcador, clique (ou arrastar) no chão para mover o esquadrão inteiro; R ou roda gira; a posição vale na hora e vai para o arquivo; START sai da fase | médio: reaproveita marcadores, teste de chão e escrita do arquivo; falta arrastar e mostrar a área | baixo a médio | sim: mover todo o esquadrão "no ar" antes da cena (teleporte por `moveTo` em cada soldado, como o RESET já faz); limites da área por lado (pontos-base, ND) |

### B.5 Convivência

- **Barra:** a fase IMPLANTAR troca os botões de ordem por IMPLANTAR, GIRAR e START; ao sair, volta a barra normal.
- **Linha do tempo:** posições de implantação são o tempo 0; não viram blocos.
- **RESET:** volta às posições escolhidas, porque elas viram `posicao` e `direcao` no arquivo (C, comportamento atual).
- **TROOPS:**
  - trocar as tropas muda os esquadrões;
  - atores sem esquadrão viram aviso com LIMPAR ou IGNORAR (G17.5b);
  - a implantação dos que sobraram continua valendo.

## Como testar fisicamente

```powershell
cd E:\noblemen_pc_research\loader-spike
.\build\g176.exe --monitor 1
```

1. SKIRMISH → SCENE: MACHINIMA (M) em SIM, tropas com infantaria, cavalaria e um avião, START.
2. **Correr:** F3, escolha a infantaria, CORRER e clique no chão. Os soldados devem correr (braços e passada de corrida), não andar depressa.
3. **Avião:** escolha o avião, ANDAR e clique no chão. Ele deve voar até o ponto na mesma altura; OLHAR deve girá-lo.
4. **Tiro:** escolha a infantaria, ATIRAR e clique no marcador de um esquadrão inimigo (ou no chão). RODAR.
   - Deve haver pose de mira, clarão, fumaça e traçante, e o alvo não morre.
   - RESET repete igual.
5. Falha seria: andar depressa no CORRER, avião parado, alguém morrendo por tiro, ou o tiro mudar entre tomadas.

## Riscos

- **Dano desligado na cena inteira:** nem tiro, nem explosão, nem queda ferem ninguém enquanto a cena roda. Era o pedido; a morte fica só no roteiro.
- **Voo pela cena:**
  - passa através de obstáculos (não há colisão no ar);
  - a altura é a que o jogo pôs ao nascer;
  - o sentido do giro foi aprendido uma vez por soldado e funcionou (log), mas só foi medido nos 2 voadores.
- **Dois projéteis por tiro:** mais fumaça e mais custo; os quadros/s caem para 41–46 com tiro contínuo de 9 esquadrões.
- **Parrott:** sem ganho de velocidade ao correr.

## O que não foi verificado

- Teste físico, som (passos, tiros, sorteio do som), 16:10.
- Clarão e fumaça por tipo além da infantaria: só a contagem de projéteis.
- Fragata (1035) em voo.
- Animação de tiro por tipo (o campo lido não reflete a pose).
- Cavalaria atirando em movimento; tiro durante corrida.

## Conferências

- **Builds:**
  - `build/g175b.exe` inalterado;
  - `src/g175b_scene.cpp` igual ao de antes (byte a byte); nenhum outro fonte alterado;
  - diff em `logs/g18/g176/G17_6.diff`.
- **Perfil real (`run/`):** igual.
- **Perfil de trailer (`profiles/trailer/`):** 8 arquivos mudaram (`cena_g172.ini`, `trailer_battle.ini`, `data.fm` e cópias `.bak`) entre 12:59 e 13:22. Foi o seu teste físico da g175b: `logs/trailer.log`, build g175b, terminou às 13:22. Esta etapa começou às 13:39 e usou só cópias em `logs/g18/g176/t-*`. Nova linha de base em `logs/g18/g176/protected_now.sha256`.
- **`kroma-studio`:** 28/28.
- **`E:\noble_portable`:** continua ausente.
- **Processos:** nenhum processo do jogo ficou aberto.
- **Sessões, todas em cópia, monitor 2, `--audio-null`:**
  - R1 e R2: corrida;
  - F1–F4: voadores;
  - X1–X4: tiro;
  - M1: 80 atores;
  - B1: botão.
  - As intermediárias rodaram em builds anteriores à final e foram repetidas na final onde contam: R2, F4, X4, M1, B1.
- Sem commit, push ou upload.

## Proposta da próxima etapa (G17.7)

Implantação 3D ao vivo (opção c):
- fase IMPLANTAR antes do START, com câmera alta;
- clique no marcador e no chão (depois arrastar) para mover o esquadrão inteiro; girar com R ou roda;
- área por lado mostrada no chão;
- posição gravada como `posicao`/`direcao`; RESET volta a ela.

Antes, uma sonda curta para ler de onde vêm os pontos-base das reservas e do exército inicial (para desenhar a área).
