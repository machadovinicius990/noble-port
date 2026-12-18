# G15.9 — Cavaleiro controlável na build de trailer (estudo)

2026-12-14. Somente leitura: nenhum código alterado, nenhuma build nova, jogo fechado.
Rótulos: **C** = lido no código do jogo ou do carregador; **I** = inferido; **ND** = não determinado sem rodar.
Endereços x86-64 de `liborigingame.so` (`51ab41be…`). O comportamento foi lido no pseudocódigo da versão ARM64 da mesma biblioteca.

## Resposta curta

**Parece viável, com risco médio (I).** O jogo não trata o jogador como "o Nobleman": trata como o boneco que tem o número do jogador.
Existem funções próprias do jogo para trocar esse boneco. Nenhuma foi vista em uso dessa forma, então a troca precisa de uma sonda
antes de qualquer promessa.

Três pontos mudam o que você pediu:

1. **O Saber Knight anda a pé, sem cavalo** (C). Montados são Cavalry (1021, rifle) e Assault Cavalry (1023, sabre e pistola).
2. **O sabre não é um ataque livre.** Quando o corpo a corpo começa, o jogo tira o controle e conduz o duelo sozinho, inclusive com o
   Nobleman (C). Um golpe por clique fora do duelo parece possível (I).
3. **Os outros 3 cavaleiros da unidade não precisam de ordem de seguir.** Eles andam em formação com o líder, que é o controlado (C/I).

## 1. Qual unidade e como é criada

| | Saber Knight | Assault Cavalry (alternativa montada) |
|---|---|---|
| ID / nome no arquivo | 1011, `saber_knight` / `cavaleiro_sabre` | 1023, `assault_cavalry` / `cavalaria_de_assalto` |
| Classe | infantaria pesada de elite | cavalaria de assalto |
| Soldados, vida | 4, 200 cada | 5, 250 cada |
| Velocidade / corrida | 2 / ×3 | 13 / ×1,2 |
| Armas | sabre 2005 (dano 40, alcance 60) e pistola LeMat 2003 | dois sabres 2005 e pistola Colt 2002 |
| Corpo | `noble_assault.fmb2` | `cavalry_assault.fmb2` + `horse.fmb2` |

Tudo C (tabelas extraídas antes). Recomendo começar pelo 1011: é humano a pé, como o Nobleman, e a câmera já serve. Cavalo controlado: ND.

**Criação.** A G15.8a usa `Squad::Squad` (0xf044c0) e `Player::addSquad` (0xf28eb0) antes da batalha. No meio da batalha, o modo Survival
do jogo usa as mesmas duas, depois posiciona (`Object3D::moveTo`) e cria os soldados (`Squad::initUnits`, 0xf06330) (C,
`Environment::addSurvivalSquad` 0xf4e8e0). Fazer isso num Skirmish: ND, mas é a mesma sequência.

## 2. Entrada, câmera, movimento, corrida e ataque

| Parte | A quem está ligada hoje | Vai junto na troca? |
|---|---|---|
| Andar, olhar, atirar | ao boneco com o número do jogador (`+0x9b0`) (C) | sim (C) |
| Câmera | ao boneco em `env+0x8d0` (C) | sim (I) |
| Vida no HUD | aos eventos do boneco atual (C) | sim (C) |
| Correr, escudo, teleporte, mira | a `Controls+0x930`, e o comando leva o ID desse boneco (C) | sim (C) |
| Olhar pelo mouse e teclas do carregador | `env+0x8d0` e `Controls+0x930`, relidos a cada quadro (C) | sim (C) |

O laço principal não muda: só o alvo.

**Função de troca.** A da batalha é `Environment::setCwChar` (0xf4fd50).
- **Armadilha:** no estado normal ela **apaga o boneco anterior**, ou seja, o Nobleman (C). Com o sinal `env+0x7c2` ligado, ela o mantém (C).
- O caminho proposto é ligar o sinal só durante a chamada e desligar logo depois.
- `changeCharacter` (0x10b8770) também mantém o anterior, mas é de uma classe mais antiga e deixa o sinal ligado (C). Não recomendo.
- Nunca foi visto o jogo trocando entre dois bonecos vivos: ND até a sonda.

**Animações do 1011** (C, arquivo do modelo): parado, andar, correr, atirar parado/andando/correndo, 3 golpes de sabre, 3 de ser atingido e
2 de morte. O movimento do jogador é genérico, e o boneco escolhe o clipe pelo estado (C/I). Não há clipes de transposição como os do herói
(C); pular cobertura deve ficar desligado nesse modo. Aparência dos golpes e do ritmo: ND.

**Ataque.**
- **De longe:** o clique deve usar a pistola LeMat, que o cavaleiro também carrega (I).
- **De perto:** quando um inimigo inicia o corpo a corpo, o duelo é automático, e `hasControl` vira falso até ele acabar (C). Os avisos de
  golpe crítico e bloqueio (E e F) são do boneco atual (I).
- **Golpe por clique:** a unidade tem uma preferência de arma (`Squad+0x6fc`; o valor 1 escolhe o sabre) (C). Com ela, o clique deve usar
  o sabre a até 60 unidades (I). Sem inimigo no alcance, dar um golpe no ar é ND.

## 3. IA e Nobleman

**IA do cavaleiro.** Não é preciso desligar nada à mão. A cada quadro, a unidade olha o número do jogador no seu líder: se houver, ela não
move nem mira esse boneco; se não houver, a IA volta (C). A exceção é o duelo, descrita acima.

**Resto na volta.** A troca zera o número do boneco antigo, mas deixa ligada a marca "controlado" (`+0x999`) (C). Ela precisa ser limpa por
nós; senão o boneco fica num meio-termo entre jogador e IA (I).

**Nobleman durante o controle:**

| Opção | Efeito | Avaliação |
|---|---|---|
| **A. Parado, com ordem nativa de manter posição** | fica visível, defende-se e pode ser atacado | **recomendada** para começar |
| B. Segue o cavaleiro | aparece na cena, pela ordem de seguir | boa depois, se você quiser |
| C. Oculto e sem levar dano | some da cena | mais risco: continua existindo para a IA |
| D. Luta sozinho | é o padrão se não fizermos nada | pode morrer longe da câmera |

**Na volta:** mesma função, com o Nobleman como alvo, sem reposicioná-lo. A câmera salta até ele; suavizar é etapa posterior.

## 4. Ordem de seguir

**Existe** (C): `Squad::setFollowSquad` (0xf11740), a mesma do botão do modo tático (`Controls::onCommandFollow`, 0xf002f0).

- **Os 3 da própria unidade:** não precisam dela. A posição da unidade é copiada do líder controlado a cada quadro, e os outros vão para a
  vaga de formação (C). Falta ver se acompanham bem a corrida (ND).
- **Outras unidades:** com a ordem, vão para um ponto sorteado a 100–200 unidades do líder seguido (C). O destino só é recalculado em certos
  momentos, não a cada quadro (C), então podem ficar para trás (I).
- **Em combate:** a escolha de alvo não consulta a ordem de seguir (C). Elas param para lutar, mas a ordem continua guardada (I).
- **Não recomendo forçá-las a largar a luta:** parecem bonecos passivos e levam dano de graça.
- Se ficarem para trás, repetir a ordem a cada 1–2 s, só para quem está a mais de ~400 unidades e fora de combate. Cada repetição recalcula
  caminho, por isso não em todo quadro.

## 5. Morte, repetição, fim de batalha

| Situação | O que acontece no jogo | Proteção proposta |
|---|---|---|
| Cavaleiro controlado morre | não conta como morte do herói (C); outro soldado vira líder e fica com a IA (C) | devolver ao Nobleman no mesmo quadro |
| **Nobleman morre durante o controle** | conta como morte do herói; ao renascer, o jogo troca o boneco e **apagaria o cavaleiro** (C/I). Na 3ª morte, a batalha termina (C; 1ª no Survival) | devolver o controle na hora da morte, antes do renascimento |
| Apertar duas vezes seguidas | — | um estado por vez (criando, controlando, removendo) e espera de 0,5 s |
| Criar de novo | — | no máximo uma unidade nossa viva |
| Remover | `Player::removeSquad` (0xf2ab30) destrói a unidade (C); no meio da batalha é ND | primeiro devolver o controle, remover no quadro seguinte |
| Fim de batalha, RETREAT, mudança de cena | o jogo limpa as unidades e zera o boneco (C) | devolver e remover antes; se o ambiente mudou, só esquecer os ponteiros |
| Gravação do perfil | a unidade criada entra na lista do jogador (C) e poderia ir para o `data.fm` (I) | remover antes do fim; conferir numa cópia do perfil |

Regra geral: tudo na linha de execução do jogo, e os ponteiros conferidos a cada quadro, como na correção G10.1.1.

## 6. Outras telas e tecla

| Onde | Comportamento proposto |
|---|---|
| Modo Diretor (F3) | entra e sai normalmente; mostra o cavaleiro como herói (C). A tecla nova fica inerte com ele ligado |
| Modo tático (TAB) | tecla inerte; a unidade criada pode aparecer na lista de ordens (I) |
| HUD | vida e munição passam a ser do cavaleiro (C/I); retrato e nome: ND |
| Esc e Opções | tecla inerte com qualquer janela aberta ou batalha pausada |
| Escudo (X) | o cavaleiro não tem: o jogo mostra a própria mensagem (I) |
| Teleporte (C) | não tem o item 23000: nada acontece (I) |
| Tesla Shield (G) | ND; desligar na primeira versão |
| Pular cobertura (Espaço) | desligar: faltam os clipes |

**Tecla:** **K**, nova ação `knight_toggle`, remapeável no PC CONTROLS e no `controls.ini`. No arquivo do trailer, K não está em uso (C).
O `controls.ini` atual continua válido: sem a linha, vale o padrão.

## 7. FPS e limite

- Medido na G15.8a, em 1920x1080: 62 soldados, 98% de CPU, pior amostra 58,9 quadros/s. Acima disso: ND.
- Trocar o controle não deve pesar (I). O custo é o dos soldados a mais.
- **Limite sugerido:** 1 unidade criada (4 soldados) e só se a batalha tiver **até 58**; acima disso, recusar com aviso.
- **Seguidores:** os 3 da unidade na primeira versão; depois, no máximo mais 2 unidades já em campo, cerca de 11 soldados seguindo (I, a medir).

## 8. Etapas propostas

Todas só com `-DG15_TRAILER`, cada uma com build nova e parada para o seu teste.

| Etapa | O que faz | Custo | Risco | Prioridade |
|---|---|---|---|---|
| **G15.9a — sonda** | K passa o controle para um Saber Knight **que já está em campo** (posto pela tela TROOPS) e K devolve. Nobleman parado. Não cria nem remove nada | pequeno | médio | 1, decide se o resto vale a pena |
| **G15.9b — segurança** | mortes, duelo, RETREAT, fim de batalha, Diretor, tático e Opções; tecla no PC CONTROLS | médio | médio | 2 |
| **G15.9c — criar e remover** | K cria a unidade ao lado do Nobleman e remove na volta; limite de 58 | médio | médio a alto | 3 |
| **G15.9d — sabre por clique** | preferência pelo sabre e golpe fora do duelo | pequeno a médio | médio | 4 |
| **G15.9e — mais seguidores** | ordem de seguir para até 2 unidades, Nobleman seguindo | médio | médio | 5 |
| G15.9f — acabamento | transição de câmera, retrato; cavalaria montada | médio | alto | 6 |

Se a sonda falhar, paro e relato. A alternativa já existe: gravar o cavaleiro pelo Modo Diretor, com a câmera presa nele e sem controle.

## Decisões pedidas

1. Autorizar só a **G15.9a** (sonda)?
2. Saber Knight **a pé** está certo, ou você quer a Assault Cavalry montada? Recomendo começar a pé.
3. Nobleman **parado e se defendendo** durante o controle (opção A)?
4. Aceita o duelo automático do jogo no corpo a corpo, com golpe por clique só na G15.9d?
5. Tecla **K**?

## O que não foi verificado

Nada foi executado. Seguem ND: a troca entre dois bonecos vivos, a câmera no cavaleiro, a criação e a remoção durante um Skirmish, os
golpes fora do duelo, o retrato do HUD e o custo acima de 62 soldados.

Hashes de 203 arquivos (perfis, builds, fontes) e dos 28 do `kroma-studio` iguais antes e depois. `E:\noble_portable` continua ausente.
Evidências: `logs/g15/g15_9/`; hashes em `G15_9_HASHES.sha256`.
