# G17.3 — Botões de machinima sem IA e sondas de criar e atacar

Build de trailer `build/g173.exe`, SHA-256 `b0edfe70a5bed11f1ea0bdf789c101128f3687011eb6e7acee71ccf289206310`
(`g172` + `-DG173`, só com `-DG15_TRAILER`). Entregue para teste físico, sem aceite. Rótulos: C = medido, I = inferido, ND = não determinado.

## Resumo

- **Parte A pronta.** No Modo Diretor (F3), o cursor fica livre e há uma barra embaixo:
  - comandos: ANDAR, CORRER, OLHAR, ESPERAR, MORRER, REMOVER;
  - formação: LINHA, COLUNA, BLOCO, JOGO;
  - START e RESET.

  Qualquer esquadrão, aliado ou inimigo, é escolhido com um clique. As ordens dadas pelos botões executam na hora e ficam gravadas no `cena_g172.ini`, no formato da G17.2 (C).
- **Ninguém tem IA.** Ao F6, todo esquadrão do campo vira ator (`a_infantaria_1`, `i_cavalaria_1`…) e fica parado sem ordem (C).
- **50 tomadas seguidas com ordens dadas pelos botões, todas idênticas:** posição com diferença 0,000 e nenhum evento diferente (C).
- **Moral:** cada tomada começa com a moral do primeiro F6 da batalha. Em 50 tomadas com mortes, todas começaram em 1,000 / 1,000 (C).
- **80 atores sem IA a 1080p:** 57 a 60 quadros/s, CPU 93 a 97%, reinício de 90 a 122 ms. A barra custa 0,01 a 0,03 ms por atualização e o clique 0,02 a 0,06 ms (C).
- **B1, criar:** funciona no meio da batalha para infantaria, cavalaria e gatling, dos dois lados. O reinício apaga o esquadrão criado e o roteiro o cria de novo (C).
- **B2, atacar:**
  - Os tiros saem com animação e som, mas não mataram nem feriram o alvo em 3 tomadas (C). A causa é ND.
  - O corpo a corpo mata, mas um número diferente a cada tomada: 0, 2 e 1 (C). Não serve para cena repetível.
  - Proposta abaixo: ataque encenado, com o tiro só como efeito e a morte pelo roteiro.

## Parte A — botões

### Como funciona

| Ação | Resultado (C) |
|---|---|
| F3 | Liga o Diretor; o cursor fica livre; a barra aparece com o HUD do Diretor |
| START (ou F6) | Liga a cena; todos os esquadrões viram atores; nada se mexe sem ordem |
| Clique num soldado | Escolhe o esquadrão; marcadores azuis (aliado) ou vermelhos (inimigo) sobre os soldados |
| ANDAR / CORRER + clique no chão | O esquadrão vai até lá; pontos mostram o caminho do jogo e a chegada |
| OLHAR + clique no chão | O esquadrão vira para o ponto |
| ESPERAR → 1 S / 2 S / 5 S | Pausa na fila |
| MORRER → UM / 2 / 3 / 5 / TODOS | Mortes, em silêncio como na G17.2 |
| REMOVER | O esquadrão sai de cena até o reinício |
| LINHA / COLUNA / BLOCO / JOGO | Refaz a formação e anda até o último destino |
| Ícone da fila (até 10) | Clique apaga a ordem, também no arquivo |
| RESET (ou BACKSPACE) | Volta tudo ao início e repete as ordens gravadas |
| Botão direito segurado | Olhar (o cursor some enquanto segura) |

- A ordem é gravada como `t=<instante> <ordem>` no bloco do ator. Quando é a primeira vez, o bloco do ator e a `origem` da cena entram no arquivo. Antes de cada sessão é feita uma cópia `.bak`, e a gravação é atômica.
- Arquivo feito à mão continua valendo: é relido a cada F6, e a posição recriada do arquivo bateu com a original (913,9; −7527,4) (C).
- Esquadrão sem nome na TROOPS (tipo 1001) é gravado pelo número: `tropa = inimigos 1001 1` (C).
- Seleção: 9 de 9 cliques escolheram o esquadrão certo, 6 no corpo e 3 pela folga em volta, inclusive no vão entre soldados (C).

### Conflitos de clique

| Situação | Comportamento |
|---|---|
| Clique esquerdo no Diretor | Vai só para a barra e para a escolha; não chega ao jogo (C) |
| H | Esconde o HUD do Diretor e a barra juntos (C) |
| Esc / F3 | Sai do Diretor; a barra some; a cena continua no estado em que estava (C) |
| Fora do Diretor | Sem barra; F6 e BACKSPACE continuam funcionando (C) |
| E/Q, O, U do Diretor | Inalterados (I, sem teste novo) |
| Opções e modo tático com a barra | ND |

## Parte B — sondas

### B1. Criar no meio da batalha

- **Caminho:** o mesmo de `Environment::Environment`, ou seja `new Squad(tipo, lado)`, `Player::addSquad`, `moveTo` e `Squad::initUnits(nullptr)` (slot 0x938). Só com o construtor, o esquadrão nascia vazio, com regimento −1 (C).
- **Tipos:**

  | Tipo | Aliados | Inimigos |
  |---|---|---|
  | Infantaria | 6 soldados | 6 soldados |
  | Cavalaria | 5 soldados | 5 soldados |
  | Gatling | 1 | 1 |

  Nenhum tipo foi recusado (C). Outros tipos: ND.
- **Limites:** o jogo não recusou a criação com 7 esquadrões aliados, enquanto `Game::getMaxArmyCap` devolve 3 (C). Os limites ficam por nossa conta, como o 4/3/3 da G15.8a (I).
- **Remoção:** do mesmo jeito que `Player::cleanUpSquads`, os soldados e o esquadrão recebem `destroy(true)` e o esquadrão sai da lista. O jogo apaga tudo na atualização seguinte (C).
- **Custo de 50 criações e remoções seguidas** (2 esquadrões por ciclo):
  - média de 31 ms e pior caso de 60 ms (C);
  - na mesma atualização, os objetos se acumulam: 62 → 662 modelos e +167 MB (C);
  - no fim da tomada voltam a 38 modelos e −151 MB (C).
- **Reinício:** apaga o que foi criado com `cria`, e o roteiro o cria de novo em cada tomada (C). Os esquadrões criados ficaram parados por 6 s, sem andar nem atirar (C).

### B2. Atacar sem IA

| Sonda | Funções do jogo | Resultado |
|---|---|---|
| `atira ATOR s` | Alvo por soldado + o uso de arma do próprio jogo | Animação, som de tiro (`alt_musket`, `shotgun`, `mgun_h_01`) e de impacto (`hit_armor`). O alvo, com `protecao = nao`, ficou com 420 de 420 de vida em 3 tomadas (C). Por que não fere: ND |
| `dispara graus n` | `Game3DModel::startAttack` com a arma de fogo | Projéteis no campo e sons (C); sem mortes (C) |
| `golpe ATOR s` | `Squad::forceIntoMelee` | A cavalaria carrega (`horse_gallop`) e mata 0, 2 e 1 nas 3 tomadas (C). Não se repete |

- Infantaria, cavalaria e gatling foram cobertas. O som foi verificado só pelo log; o áudio real fica para o teste físico.
- O corpo a corpo também empurra os atores parados (até 523 unidades) (C).

### B3. Moral

- **Correção feita na G17.3:** a moral é guardada no primeiro F6 da batalha e devolvida em todo F6 seguinte e em todo BACKSPACE. Antes, um segundo F6 guardava a moral já derrubada (inimigo em 0,000) (C).
- **50 tomadas com mortes do roteiro:** todas começaram em 1,000 / 1,000 e terminaram em 1,000 / 0,000. Todas idênticas, e a memória subiu +7,7 MB nas 50 (C).
- A morte do esquadrão inimigo do tipo 1001 zera a moral inimiga (C). Por quê: ND.

## Medições

| | Resultado (C) |
|---|---|
| a. 80 atores (77 + Nobleman), sem IA, 1080p, barra ligada | 57–60 quadros/s; CPU 93–97%; reinício 90–122 ms; 3 tomadas idênticas |
| b. 50 reinícios com ordens dos botões | 50/50 idênticas; reinício médio 41 ms (pior 111 ms) |
| c. Clique e barra | Clique 0,02–0,06 ms com até 33 soldados testados; barra 0,01–0,03 ms por atualização |

## Como testar fisicamente

Execute pelo PowerShell, no Philips:

```
cd E:\noblemen_pc_research\loader-spike
.\build\g173.exe --monitor 1
```

1. **Preparar a batalha:**
   1. Copie `tools/cena_g173.example.ini` para `profiles\trailer\cena_g172.ini`, ou deixe o arquivo sem atores.
   2. Comece uma batalha em SKIRMISH.
2. **Ligar a cena:** aperte F3 e depois START. Nenhum soldado deve se mexer.
3. **Dar ordens a um esquadrão:**
   1. Clique num esquadrão; aparecem marcadores sobre ele.
   2. ANDAR e um clique no chão: ele anda, e a ordem aparece num ícone embaixo e no arquivo.
   3. MORRER e depois UM: um soldado cai.
   4. Clique no ícone da ordem: ela some, também do arquivo.
4. **Repetir:** aperte RESET; tudo volta e as ordens se repetem.
5. **Olhar e esconder:**
   1. Segure o botão direito e mova o mouse: a câmera olha.
   2. Aperte H: a barra some.
   3. Aperte Esc: sai do Diretor.

Sucesso: a ordem repete igual depois do RESET e o arquivo bate com a fila. Falha: um clique que mexe no jogo por baixo da barra, ou uma ordem que não volta depois do RESET.

## Riscos e o que não foi verificado

- **Olhar com o botão direito:** não verificado. Usa o movimento bruto do mouse, que a entrada simulada não gera (ND).
- **Nomes automáticos** (`a_infantaria_2`…): dependem da ordem dos esquadrões no campo. Com outra TROOPS, o mesmo nome pode cair em outro esquadrão (I).
- **Ataque real:** não fere (tiro) ou não se repete (corpo a corpo). Não usar para cena (C).
- **Moral zerada:** depois de sair da cena, a batalha segue com a moral em que a tomada parou (C). O efeito no fim da batalha é ND.
- **Não testados:** teclado, mouse e áudio físicos; telas fora de 16:9; Opções e modo tático com a barra; outros tipos em `cria`; mais de 80 atores.
- **Builds usadas nas medições:**
  - `a` e `b` rodaram em `1fc93ea5…`;
  - B3 e o teste de H e Esc rodaram na final `b0edfe70…`;
  - entre as duas, só mudaram a regra da moral e uma reorganização equivalente de uma linha em `platform.cpp`.

## Código

- Novo: `src/g173_scene.cpp`.
- Acréscimos sob `#ifdef G173`:
  - `src/platform.cpp`: cursor, clique e olhar no Diretor;
  - `src/g99f_director.cpp`: estado do HUD;
  - `src/g152_trailer.cpp`: nome da tropa.
- `build.sh`: alvo `OUT=g173`.
- Exemplo: `tools/cena_g173.example.ini`.
- Sem `-DG173`, o código de `g172`, `g171`, `g158b`, `g161b` e `g141` é idêntico ao de antes após o pré-processador (C).
- A `g172` e as builds anteriores não mudaram (hash); a G17.2 não foi alterada.
- Perfil real, `run/*.ini`, APKs, biblioteca e `kroma-studio` com hash igual (28/28); `E:\noble_portable` ausente.
- Evidências em `logs/g17/g17_3/` (contêm cópia do perfil: não distribuir). Sem commit, push ou upload.

## Propostas

**G17.3b — SAVE e LOAD de cenas:**

- várias cenas nomeadas em vez de um único `cena_g172.ini`;
- SAVE grava a TROOPS da batalha junto, para o LOAD conferir a composição e recusar com aviso;
- nomes estáveis para os atores implícitos, por lado, tipo e posição inicial, no lugar da ordem no campo.

**Criar e atacar com botões (etapa seguinte):**

- **CRIAR:** escolher a unidade numa lista da TROOPS e clicar no chão, pelo caminho da B1. O limite 4/3/3 por lado fica a cargo do carregador, e o reinício apaga o criado.
- **ATACAR encenado:** o atacante mira e atira, só como efeito (animação e som), e o alvo morre pelo roteiro um instante depois. Grava como `atira ALVO` + `t=… morre N`, determinístico.
- **GOLPE encenado:** a mesma ideia com animação de corpo a corpo e mortes do roteiro, sem `forceIntoMelee` (que não se repete e empurra os atores).
- Antes: uma leitura curta de por que o tiro não fere (C/ND hoje).
