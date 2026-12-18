# G15.0: estudo da build especial de trailer (perfil + batalha customizada)

**Data:** 2026-12-13. **Tipo:** somente leitura. Nenhum código, build ou perfil foi alterado.
**Base lida:** `build/g122c.exe`. **Executável aberto:** `build/g104d.exe` (`77bf5c0c…c7a4`), que é a `g122c` mais o `--monitor 2` da regra dos testes sintéticos.
**Rótulos:** **C** confirmado (código, arquivo ou tela), **I** inferido, **ND** não determinado.
**Fontes:** biblioteca x86-64 (`51ab41be…d43b`, só lida), pseudocódigo ARM64 já exportado, nomes de arquivos do pacote lidos em memória, e uma sessão ao vivo numa cópia intacta do `data.fm`.

## 1. Resposta curta

- **É viável (C/I).** O Skirmish monta a batalha numa única função, `Game::setUpSkirmishBattle`. Ela sorteia o terreno, a hora e os esquadrões, e chama funções simples para cada um. Trocar o sorteio por uma escolha sua dá a batalha customizada sem mexer no motor.
- **Mapas:** 12 campos de batalha terrestres, com rio opcional em parte deles, mais o `ocean`, que não é um campo jogável comprovado.
- **Clima:** 4 períodos do dia, chuva em qualquer um, e neve ou deserto no chão. **A neve existe no pacote e nunca aparece no Skirmish de hoje por escolha do jogador.**
- **Esquadrões:** há um limite de 3 ou 4 por classe e por lado **para reforços em campo**. Uma só função devolve esse número.
- **Quantos soldados o jogo aguenta:** ND acima de uns 38 modelos. Esta é a maior dúvida e precisa de medição antes de prometer batalha grande.
- **Perfil:** quase tudo se desbloqueia editando o arquivo. Nada foi editado nesta etapa, então o efeito de cada edição ainda é **I**.

Duas correções a dados anteriores:
1. **Memória:** os 118–212 MB por troca do modo tático (G11.1b) foram corrigidos na G11.1d, que está na `g122c`. O medido depois é cerca de 0,8 MB por troca, plano no fim (C). Não é mais um limite para o trailer.
2. **Campanha:** são **85** mapas, não 28 como diz a G12.0. O perfil tem 85 posições, o catálogo de 15/11 lista os IDs 0–84 e a tela mostra `L.9/87` (85 + 2 batalhas de tutorial) (C).

## 2. Parte A: perfil com tudo desbloqueado

### 2.1 Formato

`data.fm` = base64 + zlib, com pares `chave\0valor\0`. A chave `Origin.Player.player1::data` guarda um segundo bloco no mesmo formato, e vários valores dele são um terceiro bloco (C). A tabela usa "externo", "interno" e "registro" para esses três níveis. A validação de saves da G12.1 só confere o formato, então um perfil editado corretamente passa por ela (I).

### 2.2 Chaves

| Item | Chave (nível) | Tipo | Valor atual | Máximo do jogo | O jogo revalida ao carregar? |
|---|---|---|---|---|---|
| Prata, ouro | `currencysilver`, `currencygold` (externo) | inteiro | 4128 / 47 | ND. `GameCurrency` tem teto por moeda (`getMax`); valor não lido | O teto é aplicado em `GameCurrency::set` (C) |
| Patente global | `globalRank` (interno) | inteiro | 4 | Nenhum teto visto. **20** já cobre a maior exigência de unidade (C) | Não visto |
| Unidades (67) | `unit.1000`–`unit.1066` (interno → registro: `unlocked`, `upgrade.0`, `experience`) | 0/1, inteiro, real | 10 com `unlocked=1` | Nível: de 1 a 10 conforme o tipo (C, `UnitData::init`) | Não visto. Unidades marcadas como "tecnologia" seguem a patente, não `unlocked` (C) |
| Cartas (129) | `cardUnlocked.ID`, `cardLevel.ID`, `cardExperience.ID` (interno) | 0/1, inteiro, real | 24 das 129 desbloqueadas | Nível: 1, 3 ou 5 conforme a carta, em contagem que começa do 0 (C) | Não visto |
| Especialidade de carta | `cardSpecialty.ID` (interno) | inteiro | 0 | `getTotalCardSpecialtyPoints`; valor ND | ND |
| Classes do herói (5) | `heroClass.19000`–`19004` (interno → registro: `level`, `experience`) | inteiro | nível 2 / 0 / 0 / 0 / 0 | As classes abrem com o herói no nível 0, 2, 4, 6 e 8 (C). Nível máximo ND | Desbloqueio recalculado pelo nível (C) |
| Armas do herói | mesmo registro: `selectedWeaponIndex`, `wUp.arma.atributo` | inteiro | até 10 | Cada arma abre num nível da classe, por exemplo L.4 e L.6 no STANDARD (C, tela). Teto de `wUp` ND | Desbloqueio recalculado pelo nível (C) |
| Skins (4) | `hsk.22000`–`22003` (interno → `unlocked`, `selected`) | 0/1 | só a 22000 | 1. São herói padrão, `noblewoman`, `cyborg_skin` e `gearman_skin` (C) | Não visto |
| Oficiais | `specialCharacter0`… (externo → `level`, `rarity`, `activated`, `baseUnit`…) | vários | 4 | Ativos ao mesmo tempo: 1, 2 (patente 4) ou 3 (patente 8) (C) | O limite de ativos é recalculado pela patente (C) |
| Armaduras e módulos | `heroArmor0`… (externo → `level`, `rarity`, `type`, `randSeed`, `equipped`) | vários | 6 | ND: são itens sorteados por semente, não uma lista fixa | `armorId = -1` recebe um número novo (C) |
| Tecnologias de batalha (9) | sem chave própria | — | patente 4 | Exigem patente de 1 a 10 (C) | Calculado pela patente |
| Pontos de tecnologia | `techPoints` (interno) | inteiro | 1 | O jogo gera até 3 | ND se aceita mais |
| Campanha | `mapDifficulties0`–`84` (externo) | inteiro | 1,1,1,2,2,2 e o resto 0 | 3 (três estrelas) (C) | Não visto. Os mapas 10, 20, 30, 40 e 50 exigem 10, 30, 50, 80 e 100 estrelas |
| Tesouros | `mapTreasures0`–`84` (externo) | bits | um mapa com tesouro | ND | ND |
| Skirmish | `skirmishNum`, `skirmishMultiplier`, `highestSkirmishMultiplier` (interno) | inteiro | 19 / 21 / 21 | Todas as unidades inimigas liberadas a partir de `skirmishNum = 25` (C) | O recorde é corrigido para não ficar abaixo do atual (C) |
| Survival | `survivalMultiplier`, `highestSurvivalMultiplier` (interno) | inteiro | 12 / 12 | ND | Mesma correção (C) |
| Tutoriais (186) | `tutorial0`… (interno) | inteiro | 134 vistos, 52 não | 1 = visto (C) | Não (C, testado na G9.3c) |
| Munição | `ammo.500`–`503` (interno → `playerCount`) | inteiro | 0 / 9 / 589 / 0 | ND | ND |
| Loja | `warShopCards*`, `warShopBuyCounts*`, temporizadores `*TimeStart` | vários | — | Irrelevante para o trailer | — |

"Não visto" quer dizer que não encontrei a correção em `Player::load`. A função é grande e seus comparadores foram conferidos, mas não cada chamada interna.

### 2.3 O que não dá só pelo arquivo, ou fica incerto

- **Todas as armaduras, oficiais e módulos (ND):** são gerados por semente. Dá para subir nível e raridade dos que existem; criar um conjunto completo exige entender o gerador.
- **Unidades sem nome ou estruturas (C):** 1002, 1018, 1022, 1043, 1058 e 1059 não têm conteúdo próprio. As da classe de estrutura (QG, forte, bunker, trilho) não são tropas.
- **`maxGeneratedTechPoints` a partir de 50 (C):** também abre todas as unidades e tecnologias. É o campo que a compra com dinheiro real altera. **Recomendo não usar:** a patente 20 dá o mesmo resultado pelo caminho normal de progresso.
- **`GameCurrency::infinite` (C):** variável interna do jogo, só em memória, que libera classes, armas e unidades comuns e zera custos. Serve de reserva na build de trailer se alguma edição do arquivo falhar.

### 2.4 Script proposto: `tools/make_trailer_profile.py` (não criado)

1. Lê `--from` (uma cópia) e grava só em `profiles/trailer/internal/data.fm`. Recusa qualquer outro destino, links e o caminho `run/data`.
2. Decodifica os três níveis e confere a ida e volta antes de escrever, como o `SetTutorialInCopy.py`.
3. Aplica uma lista declarada num arquivo à parte (`chave = valor`). Chave inexistente dá erro; nada é criado em silêncio.
4. Cobre: patente 20, cartas, unidades, 5 classes em nível 8 ou mais, skins, campanha em 3, tutoriais em 1, prata, ouro e munição.
5. Imprime o antes e o depois de cada chave e o SHA-256 de origem e destino. Mesma entrada, mesma saída.

Conferência na G15.1: abrir a cópia, percorrer Quartel, Armory, cartas, skins e mapa, fechar, e comparar o arquivo salvo com o gerado. Isso mostra o que o jogo corrigiu.

## 3. Parte B: batalha customizada no lugar do Skirmish

### 3.1 Como o Skirmish funciona (C)

1. Botão SKIRMISH → `MapSelectScreen::onSkirmish` (0xf793d0) → `Game::setUpSkirmishBattle(0)` (0x130f8a0) → janela "TO BATTLE!" (`BattleStartWindow`).
2. `setUpSkirmishBattle` usa a semente `skirmishRandSeed + skirmishNum`, sorteia hora e terreno, e cria os exércitos com `new Squad(tipo, equipe)` + `Player::addSquad`.
3. "CONTINUE" abre a preparação do herói (classe, arma, apoio, equipamento) e depois a batalha.

**O jogador não escolhe mapa, hora, clima nem tropas.** Na tela só há os oficiais, CANCEL e CONTINUE. Não há orçamento: a força inimiga sai da dificuldade e do nível do Skirmish. O exército sorteado tem de 2 a 5 esquadrões. O RESET recomeça o nível do modo.

A própria função já traz duas batalhas montadas à mão, as do tutorial, com terreno, hora e tropas fixos. É o modelo exato do que queremos.

### 3.2 Mapas

| ID | Campo | Rio próprio | Observação |
|---|---|---|---|
| 8000 | `plains` | sim, pelo modelo | IDs 8013 e 8014 também caem aqui |
| 8001 | `plains_cemetery` | sim | |
| 8002 | `plains_open` | sim | |
| 8003 | `forest` | sim | Modelos pesados (árvores 8,6 MB, vegetação 5,7 MB) |
| 8005 | `harbor` | complemento | Tem barcos de cenário |
| 8006 | `beach` | complemento | |
| 8007 | `town` | sim | |
| 8008 | `beach_town` | ND | |
| 8009 | `city` | ND | |
| 8010 | `bridge` | já tem rio | |
| 8011 | `plains_farm` | sim | |
| 8015 | `swamp` | sim | |
| 8004, 8012 | `ocean` | — | O Skirmish refaz o sorteio quando cai neles. Uso como campo de batalha: ND |

Tabela: C (`BattlefieldLevel::init` e nomes no pacote).

- **Nenhum campo é exclusivo da campanha (C).** A campanha escolhe entre os mesmos IDs, um por território.
- **Forçar a escolha (C):** `GameLevel::select(id)`. A variante com rio é a variável `Game::riverSkirmish`, hoje 35% de chance em todos os campos, menos `city` e `bridge`.
- Cada campo com o rio ligado: não visto nesta etapa.

### 3.3 Hora do dia e clima

| Controle | Valores | Onde | Rótulo |
|---|---|---|---|
| Período | 15000 manhã, 15001 dia alto, 15002 pôr do sol, 15003 noite | `Player::map + 0xcc` | C (nomes "manhã" e "dia alto": I, pelos céus usados) |
| Variação do céu | 0 a 4, 20% cada | sorteio em `Game::setUpEnvironment` | C |
| **Chuva** | variação **4** de qualquer período, com céu de tempestade e som | idem | C |
| Céu 5 | existe no código e nunca é sorteado | idem | C. Aparência ND; a névoa dele é mais próxima que a dos outros (I) |
| Chão | 0 normal, 1 neve, 2 deserto | `Player::map + 0xf0` | C que existe em todos os campos terrestres; a ordem 1 = neve, 2 = deserto é I |
| **Nevando** | chão 1 + variação 4: a chuva vira outra partícula e perde o som | `setUpEnvironment` | C no código, I que seja neve caindo |

- **Combina com qualquer mapa? Sim no código (C):** hora e céu não consultam o mapa. Nenhuma combinação foi vista na tela.
- **Névoa** não é um clima à parte: cada céu tem sua distância e cor (C).
- Na neve, o chão muda, mas a grama e as árvores têm só um conjunto de texturas (C). **Pode haver grama e árvore verdes sobre a neve.** O jogo já retira parte da grama em `town`, `plains_farm` e semelhantes.
- Raios existem no código (`startLightning`), sem chamada direta encontrada: ND.

### 3.4 Esquadrões e soldados

| Limite | Valor | Onde | Dá para retirar? |
|---|---|---|---|
| Esquadrões por classe e por lado, para **reforços** | 4 de infantaria, 3 de artilharia, 3 de veículos | `Game::getMaxArmyCap` (0x13145a0) | Sim, uma função só (C) |
| Início da batalha | Não vi número de corte. Entra o exército já posicionado e os demais ficam de reserva, verificados a cada 10 s | construtor de `Environment`, `checkReserveArmies` (0xf4d020) | Provável (I) |
| Esquadrões por exército | 2 a 5, só no sorteio | `setUpSkirmishBattle` | Sim: montagem nossa |
| Soldados ao mesmo tempo por esquadrão | 1 a 6 conforme a unidade (milícia 6, infantaria 5, elite 4 ou 5, canhão e veículo 1) | `UnitData + 0x78` | Sim (C que é lido; efeito acima do normal ND) |
| Soldados totais, com reposição | milícia 7 até 56, infantaria 6 até 25 | `UnitData + 0x7c` | Sim (C) |
| Total de modelos em campo | nenhum teto encontrado | — | ND |

Pelas regras originais, o máximo natural é de **uns 60 modelos no total** (4 de infantaria × 6 mais 3 canhões e 3 veículos, por lado) (I).

**Tropas para escolher:** os 67 tipos pelo ID. Cerca de 50 são tropas reais, incluindo Vampire, Ghoul, War Elephant, Landship, Steam Carriage, Tesla e cavalaria. Dirigíveis e navios entram como apoio. War Balloon e Wright Plane como esquadrão: ND. O herói inimigo é o tipo 1001. Classe, arma e skin do seu herói continuam na tela de preparação.

### 3.5 Interface: três opções

| Opção | O que é | Custo | Risco | Parecer |
|---|---|---|---|---|
| **1. Arquivo `trailer.ini`** | Mapa, hora, céu, chão, rio e lista de tropas num texto. O botão SKIRMISH usa o arquivo. A tela "TO BATTLE!" mostra os exércitos escolhidos | Baixo | Baixo | **Recomendada.** Cena repetível, uma por arquivo |
| 2. Reaproveitar a janela do Skirmish | Botões nossos de mapa, hora e clima na própria "TO BATTLE!" | Médio | Médio | Boa segunda fase. Escolher tropas ali fica apertado |
| 3. Tela nova no estilo G9.9/G10.4c | Listas, contadores e retratos das tropas | Alto | Médio | Só se virar função do jogo final, o que está fora desta etapa |

### 3.6 Desempenho e memória

| Dado | Valor | Rótulo |
|---|---|---|
| ~38 modelos, 1920×1080 | 59,9 a 61,9 quadros/s, p95 até 23,4 ms | C (G11.1b) |
| Skirmish desta etapa, 1600×900, 15 alvos do Modo Diretor (heróis, oficiais e esquadrões) | 16,72 ms em média; p95 17,9 a 21,8 ms; pior quadro 75 ms | C |
| Memória nessa batalha | 999 MB em uso, 2.257 MB reservados | C |
| 60, 100, 150 ou mais modelos | — | ND |

**Teto proposto:** começar em **60 modelos**, que é o máximo natural do jogo, e subir só com medição.

**Medição necessária (G15.4):** 40, 60, 80, 100, 150 e 200 modelos, em `plains_open` e em `forest`, com dia e com chuva; 3 minutos por caso. Registrar média, p95, pior quadro, memória e queda do jogo.
- **Parar** se o p95 passar de 33 ms, se a memória reservada passar de 4 GB ou se o jogo fechar.
- **Para o trailer**, 30 quadros/s estáveis já podem servir, porque a captura é em vídeo.

O custo deve crescer mais que o número de soldados, por causa da animação por vértice e da busca de alvos (I).

### 3.7 Modo Diretor (G9.9k)

- **Funciona no Skirmish (C):** abriu, pausou, escondeu o HUD e travou no herói, `HERO [1/15]`. No seu `controls.ini` ele está em **F3**, e o alvo seguinte em **E**. Ele não abre dentro do modo tático, como projetado.
- A câmera livre e o WASD da câmera não foram testados de novo nesta batalha; valem os testes da G9.9k.
- **Com muitas unidades (C no código):** a lista de alvos lê no máximo **256** modelos. Acima disso, parte das tropas não aparece como alvo. A câmera livre não depende dessa lista.
- A câmera vai até 6.000 unidades do ponto de partida. Reforços podem nascer perto ou além disso em mapas grandes (I).
- **Para filmar, o fim da batalha atrapalha mais que a câmera:** há cronômetro e moral. Com a moral zerada ou o tempo esgotado, a cena acaba.

## 4. Parte C: riscos e etapas

### 4.1 Riscos

| Risco | Gravidade | Como reduzir |
|---|---|---|
| Gravar no perfil real | Alta | A build recusa abrir se o perfil não for `profiles/trailer/`; script recusa outros destinos; hashes antes e depois |
| Queda com muitas tropas | Alta | Subir em degraus, com critério de parada |
| Perfil incoerente (nível acima do teto, item inválido) | Média | Valores dentro dos tetos lidos; comparar com o que o jogo salva |
| Mapa incompleto (`ocean`, rio em `city` e `bridge`, céu 5) | Média | Testar cada um e publicar uma lista de aprovados |
| Neve com vegetação verde | Média (visual) | Filmar `city`, `harbor`, `town`; ver na G15.2 |
| Tropas sem caminho ou nascendo fora do campo | Média | Testar por mapa; ND hoje |
| Vazar para a versão final | Alta | Só com `-DG15_TRAILER`, executável separado, marca visível no título da janela |

### 4.2 Etapas propostas

| Etapa | O que faz | Custo | Risco | Prioridade | O que você ganha para o trailer |
|---|---|---|---|---|---|
| **G15.1** | Script e perfil `profiles/trailer/` (sem código do jogo) | Baixo | Baixo | 1 | Todas as classes, armas, skins, cartas e campanha, já na build atual |
| **G15.2** | Build `-DG15_TRAILER`: mapa, hora, céu, chão e rio pelo `trailer.ini` | Baixo a médio | Baixo | 2 | Qualquer cenário: noite com chuva na floresta, cidade na neve, deserto ao pôr do sol |
| **G15.3** | Tropas dos dois lados pelo `trailer.ini`, dentro dos limites originais | Médio | Médio | 3 | Elefantes, vampiros, Landships, Tesla, na combinação que quiser |
| **G15.4** | Medição e retirada dos limites, em degraus | Médio | **Alto** | 4 | Batalha grande, até onde a medição permitir |
| **G15.5** | Conveniências de filmagem: sem fim por tempo ou moral, repetir a mesma cena | Baixo a médio | Médio | 3 ou 4 | Tomadas longas e repetidas |
| **G15.6** | Interface (opção 2) | Médio a alto | Médio | Última, opcional | Comodidade; não muda o que se filma |

**Recomendação:** G15.1 e G15.2 primeiro. Juntas já rendem a maior parte do material, com o menor risco. Nenhuma foi iniciada.

## 5. Endereços novos que seriam necessários (imagem x86-64, só leitura até aqui)

| Nome | Endereço | Uso | Etapa |
|---|---|---|---|
| `Game::setUpSkirmishBattle(int)` | 0x130f8a0, GOT 0x16eebb0 | Ponto de entrada da cena | G15.2 |
| `GameLevel::select(int)` / `selectedType` | 0x1135ae0 / 0x16f9ff0 | Mapa | G15.2 |
| `Player::map` + 0xcc / + 0xf0 | 0x18323a8 | Hora / chão | G15.2 |
| `Game::riverSkirmish` | 0x183ca12 | Rio | G15.2 |
| `Game::setUpEnvironment` e `MathUtility::getProbability` | 0x1321970; 0xc27bd0, GOT 0x16ede40 | Fixar a variação do céu | G15.2 |
| `Player::resetMapData(bool)` | 0xf1e540 | Limpar o sorteio antes de montar | G15.3 |
| `Squad::Squad(int,int)` | 0xf044c0, GOT 0x16edc58 | Criar esquadrão | G15.3 |
| `Player::addSquad(Squad*,int,bool,bool)` | 0xf28eb0 | Pôr na batalha | G15.3 |
| `Army::Army(int,bool)` / `Player::addArmy` | 0x11c91d0 ou 0x11c99d0 / 0xf2a720 | Agrupar esquadrões, se preciso | G15.3 |
| `Game::getMaxArmyCap(int)` | 0x13145a0, GOT 0x16ee828 | Limite por classe | G15.4 |
| `Environment::checkReserveArmies()` | 0xf4d020 | Entrada das reservas | G15.4 |
| `UnitData` + 0x78 / + 0x7c, via `Game::getData(int,int)` | 0x132b7a0 | Soldados por esquadrão | G15.4 |
| `Game::battleTimeLimit` | 0x183ca38 | Sem fim por tempo | G15.5 |
| `GameCurrency::infinite` | 0x1832d29 | Reserva, se o perfil não bastar | opcional |

Todos só em memória e só na build de trailer. A biblioteca não muda. Antes de usar, cada um passa pela conferência de prólogo e hash já adotada.

## 6. O que não verifiquei

1. **Nenhuma edição de perfil foi testada.** Todo "desbloqueia" da Parte A vem do código.
2. Tetos de moeda, pontos de tecnologia, especialidade, `wUp` e nível máximo das classes.
3. Como gerar armaduras e oficiais específicos.
4. Nenhum mapa, hora, chuva, neve ou deserto foi forçado. Só vi um campo, sorteado, de dia.
5. `ocean`, rio, céu 5 e raios na tela.
6. Como as tropas nascem em cada mapa com mais esquadrões que o normal.
7. Se o início da batalha tem outro corte além do exército inicial e das reservas.
8. Desempenho e memória acima de ~38 modelos; efeito de mais de 256 modelos no resto do motor.
9. Se War Balloon, Wright Plane, dirigíveis e navios funcionam como escolhas livres.
10. Survival e Co-op como base alternativa.
11. Câmera livre com WASD nesta batalha, e o Modo Diretor com muitas tropas.
12. Abertura da `g122c` em si: a sessão usou a `g104d`, de comportamento igual sem a opção de monitor.

## 7. Integridade

- 286 arquivos de `build/`, `run/`, `src/`, `tools/`, `docs/` e `include/`: iguais antes e depois. `kroma-studio`: 28/28 iguais. `data.fm` real: `4945ba03…2fc0`, igual.
- A pasta `E:\noble_portable`, protegida em etapas anteriores, **não existe mais** no disco. Já não existia no começo desta etapa; não fui eu que a retirei.
- Uma sessão, cópia isolada, monitor 2, `--audio-null`. Nenhuma compra ou anúncio. Jogo fechado no fim.
- Evidências em `logs/g15/g15_0/`. **Contêm uma cópia do seu perfil**; não distribuir. Essa pasta ainda não está no `.gitignore`.
- Sem commit, push ou upload. G12.3 e G13 não iniciadas.
