# G15.8: estudo da escolha de unidades por lado

Data: 2026-12-14. **Somente leitura e plano.** Nenhum código ou build; o jogo não foi aberto. Rótulos: **C** confirmado em código,
log ou arquivo; **I** inferido; **ND** não determinado.

## 1. Resposta curta

- **É viável, com risco médio (C/I).** O ponto certo já é nosso: logo depois do sorteio original, dentro da função que a G15.2
  intercepta. Ali dá para pôr as suas tropas e tirar as sorteadas, sem tocar no resto.
- **Proposta:** até **5 esquadrões por lado**, com no máximo 4 de infantaria, 3 de artilharia e 3 de veículos. São os números do
  próprio sorteio do jogo.
- **O travamento do Diretor não existe nos registros.** A palavra veio de um relatório meu: "travou no herói" queria dizer "a câmera
  fixou no herói".
- **FPS por quantidade de soldados: ND.** Você pediu o jogo fechado, então só usei logs existentes, e eles não contam soldados. A
  medição fica como primeiro passo da implementação.

## 2. Onde o jogo sorteia (pergunta 1)

Tudo acontece em `Game::setUpSkirmishBattle(0)` (0x130f8a0), chamada pelo botão SKIRMISH (C).

| Item | O que o jogo faz | Rótulo |
|---|---|---|
| Semente | `skirmishRandSeed + skirmishNum`: enquanto o nível não muda, o sorteio se repete | C |
| Hora e mapa | Sorteados primeiro; a G15.2 já troca | C |
| Rio | 35%, menos em cidade e ponte | C |
| Lado do jogador | Herói (1000) + um exército de 2 a 5 esquadrões + às vezes um dirigível ou barco de apoio | C |
| Lado inimigo | Herói (1001), raramente um segundo, + um exército de 2 ou mais, limitado pelo nível do Skirmish | C |
| Tipos possíveis | Toda unidade com nome, menos heróis, estruturas, dirigíveis e barcos. O inimigo ainda depende da sua patente e do nível | C |
| Limite no sorteio | 4 de infantaria, 3 de artilharia, 3 de veículos por exército | C |
| Armadura e oficiais do inimigo | Sorteados em listas à parte | C |

**Detalhe importante (C):** se a dificuldade não serve, a função chama a si mesma. Nos logs, uma entrada no Skirmish mostrou três
sorteios seguidos. A troca precisa acontecer só na chamada de fora, uma vez.

### O ponto de substituição

Depois do sorteio original, para cada lado com lista própria:

1. Achar o exército sorteado daquele lado (`Player::squads` e `Player::armies`).
2. **Primeiro** criar os esquadrões escolhidos nesse exército, com as mesmas duas chamadas que o jogo usa: `Squad::Squad(tipo, lado)` e
   `Player::addSquad`.
3. **Depois** retirar os sorteados com `Player::removeSquad`. Nessa ordem, o exército nunca fica vazio.
4. Retirar também o apoio sorteado (dirigível ou barco), se houver.

Os heróis, a armadura e os oficiais do inimigo ficam como o jogo sorteou. Lado em `RANDOM` não é tocado.

| Alternativa | Por que não |
|---|---|
| Trocar só o tipo, interceptando `Squad::Squad` | Não controla a quantidade |
| Limpar tudo com `resetMapData` e montar do zero, como o tutorial | Apaga também mapa, hora, armadura e oficiais |

O rio pode entrar junto, por uma chave `rio`: é uma variável que a G15.2 já lê.

**Endereços novos (x86-64):** `Player::squads` 0x18323c8, `Player::armies` 0x18323b0, `Player::removeSquad` 0xf2ab30,
`Player::removeArmy` 0xf2a3f0, `Player::addSquad` 0xf28eb0, `Squad::Squad` 0xf044c0. Os dois últimos já constavam da G15.0.

## 3. O que o editor do host oferece (pergunta 2)

O código do host é de outro programa; aproveitam-se as regras e as ideias, não os arquivos (C).

| Peça do host | Aproveitar? |
|---|---|
| Lista de tipos com nome, classe e soldados por esquadrão | **Sim, os dados.** São os do original |
| Uma só função valida botão, teclado e início | **Sim** |
| Mudança inválida não altera nada e diz o motivo | **Sim** |
| START apagado sempre explica por quê | **Sim** |
| Lista mantida ao voltar; botão de remover; `+` e `-` | **Sim** |
| Contagem do total sempre visível | **Sim**, mais curta |
| Quantidade em soldados, digitada, até 500 | **Não.** No original, a unidade de escolha é o esquadrão |
| Seletor em páginas de 10, com ID e texto técnico | **Não.** As 40 unidades cabem em uma tela |
| Recusa de unidades com duas armas e de peças "do turno" | **Não.** São limites do host; o jogo original luta com elas |
| 500 participantes medidos (p95 de 39,6 ms) | **Não vale aqui:** outro motor |

## 4. Limites reais (pergunta 3)

### No jogo

| Limite | Valor | Rótulo |
|---|---|---|
| Esquadrões no início | Nenhum corte encontrado: a batalha põe em campo os esquadrões da lista | C na leitura; não testado acima de 5 |
| Reforços | A cada 10 s, só entra esquadrão novo se a classe tiver menos de 4/3/3 em campo | C |
| Soldados por esquadrão em campo | 1 a 6; milícia, infantaria e prisioneiro ganham 1 no nível máximo | C |
| Reposição de soldados | Separada: o esquadrão repõe baixas até o total dele (infantaria 25, milícia 56 no máximo) | C |
| Herói do jogador | Um, sempre. Classe e arma vêm da preparação | C |
| Herói inimigo | 1 ou 2, pelo sorteio | C |
| Oficiais | Seus: os ativos no perfil. Do inimigo: sorteio | C |
| Lista de alvos do Diretor | Lê até 256 modelos | C |
| Tela "TO BATTLE!" com mais de 5 esquadrões por exército | ND | — |

### Proposta para a primeira versão

- **Por lado:** 5 esquadrões; 4 de infantaria, 3 de artilharia, 3 de veículos.
- **Máximo resultante:** 29 soldados e o herói por lado; **60 em campo** (61 com o segundo herói inimigo). É o teto já proposto na
  G15.0.
- **Mínimo:** 1 esquadrão por lado. Zero deixaria o exército vazio e a batalha poderia acabar na hora (I).

### FPS: o que os logs mostram

Quadros **desenhados**, medidos entre capturas:

| Registro | Em campo | Quadros/s |
|---|---|---|
| G15.7, 1280x720 (`g156b`), pântano com chuva | sorteio normal; soldados não contados | 59,8; CPU 54% |
| G15.7, 1920x1080 (`g156b`), mesma cena | idem | 59,6; CPU **88%** |
| G15.0, 1600x900, antes da correção | 15 alvos (esquadrões e heróis) | 48 a 58 |
| Sua sessão, 1920x1080, antes da correção | até 22 alvos | média de 26,5, com menus |

- **O que funciona sem queda, com prova: só o sorteio original de até 5 esquadrões por lado (C), na cena medida.** Quantos soldados
  havia: ND.
- Em 1920x1080 a folga é pequena. Um lado cheio de infantaria, com outra cena ou mais efeitos, pode cair (I).
- Os logs antigos têm o defeito das teclas e não servem de limite.
- **Medição proposta, na `g156b` ou na build nova:** 5 contra 5 com a composição mais pesada (4 milícias e 1 elefante por lado), em
  pântano e floresta, com chuva, em 1920x1080. Contar soldados no Diretor. Critério: 55 quadros/s; abaixo disso, reduzir o limite.

## 5. O "travamento" do Diretor (pergunta 4)

- **Não há travamento registrado (C).** A G15.0 escreveu "travou no herói, `HERO [1/15]`". É a câmera fixada no alvo. O log mostra o
  jogo desenhando 58 quadros por segundo logo depois e fechando normalmente.
- Nos logs da G15 com o Diretor ligado, ele desliga normalmente em todos, menos nesse, em que fechei o jogo com ele ligado. Nenhum
  terminou em erro. Na sua sessão de 13/12, ele foi usado com vários alvos e saiu com Esc.
- **O que parece travamento e é de projeto:** ao ligar, o Diretor **pausa** a batalha. O herói fica parado até você soltar a pausa
  (Espaço, no seu `controls.ini`).
- **Se você viu outra coisa:** ND. Preciso de saber o que ficou parado (imagem, herói ou câmera) e do `logs/trailer.log` daquela
  sessão, que é apagado na abertura seguinte.
- **Efeito da escolha manual:** nenhum esperado até 60 modelos. Acima de 256, parte das tropas sai da lista de alvos.

## 6. Formato no `trailer_battle.ini` (pergunta 5)

```ini
# esquadroes por lado: unidade:quantidade, separadas por virgula. RANDOM = sorteio do jogo
aliados  = infantaria:2, dragao:1, gatling:1, elefante:1
inimigos = RANDOM
rio = nao            # nao, sim, RANDOM   (opcional; cidade e ponte nunca tem)
```

| Caso | Comportamento |
|---|---|
| Chave ausente | Igual a `RANDOM`: arquivos de hoje continuam valendo |
| `RANDOM` | Sorteio **do jogo**, que já equilibra as classes. É diferente da G15.6a, em que o sorteio é nosso |
| Sem `:n` | Vale 1 |
| Unidade repetida | As quantidades se somam |
| Nome desconhecido, zero, texto inválido ou lista acima do limite | **O lado inteiro volta ao sorteio**, com aviso na tela e no log. Nunca corto a lista em silêncio |
| Nome em inglês ou ID (`infantry`, `1005`) | Aceitos |
| Build antiga lendo o arquivo novo | Ignora as chaves novas, com aviso (C: já faz isso) |

A gravação segue a da G15.6a: só os valores mudam, comentários ficam, arquivo temporário e troca no fim.

## 7. Tela proposta (pergunta 6)

Desenhos (não são capturas): `logs/g15/g15_8/mock-16x9.png`, `mock-16x10.png`, `mock-21x9.png` e `mock-list.png`.

**Uma segunda página na mesma janela.** A tela de cena já está cheia. Um botão `TROOPS >` leva às tropas, `< SCENE` volta, e START
funciona nas duas. Quem não quer escolher tropas nunca precisa abrir a página.

- **Duas colunas:** ALLIES e ENEMIES, cada uma com RANDOM ou CHOOSE e até 5 linhas: unidade, `-`, quantidade, `+`, `X`.
- **Clicar na unidade** abre a lista completa, em três grupos: INFANTRY, ARTILLERY e VEHICLES. São 40 botões numa tela, sem páginas.

**Como mostrar os limites, sem deixar dúvida:**
- Contadores sempre visíveis: `5 / 5 SQUADS`, `17 SOLDIERS + HERO`, `INFANTRY 3/4`, e o total em campo.
- No limite, o `+` apaga. Clicar nele explica em vermelho: `5 SQUADS IS THE LIMIT. REMOVE ONE TO ADD ANOTHER`.
- Na lista, as classes cheias ficam apagadas, com o mesmo aviso.
- START só apaga quando um lado em CHOOSE está vazio, e diz qual.

| Entrada | Ação |
|---|---|
| Setas | Andam entre linhas e botões |
| Tab | Troca de coluna |
| Espaço | Abre a lista ou aciona o botão |
| `+` e `-` | Mudam a quantidade da linha |
| Delete | Remove a linha |
| Enter | START |
| Esc | Da lista para as tropas, das tropas para a cena, da cena para o mapa |

**Proporções:** a mesma regra da G15.6a, já conferida em tela: quadro centrado, couro no resto, sem faixa preta.

**Fora da lista da primeira versão:** Flag Bearer e o Elite 1042 (peças de oficial), o segundo Sergeant, War Balloon e Wright Plane (o sorteio não
os exclui, mas não foram vistos como esquadrão: ND), dirigíveis e barcos (precisam de água ou são apoio), estruturas e heróis.

## 8. Etapas (pergunta 7)

| Etapa | O que faz | Custo | Risco | Prioridade |
|---|---|---|---|---|
| **G15.8a** | Tropas só pelo arquivo, sem tela. Conferir cada unidade uma vez e fazer a medição da seção 4 | Médio | **Médio** | 1 |
| **G15.8b** | A página TROOPS e a lista | Médio a alto | Baixo a médio | 2, só depois da 8a aceita |
| **G15.8c** | Chave `rio` e o botão dela na cena | Baixo | Baixo | Opcional |
| **G15.8d** | Passar de 5 esquadrões por lado | Médio | **Alto** | Só se a medição mostrar folga |

**Recomendação:** começar pela G15.8a. Ela prova a parte arriscada com pouco código, e você já pode filmar com o arquivo. A G15.8a cobre
o que a G15.0 chamava de G15.3; proponho fundir as duas.

### Riscos

| Risco | Gravidade | Como reduzir |
|---|---|---|
| Queda do jogo ao retirar esquadrões sorteados | Alta | Usar a função do próprio jogo; acrescentar antes de retirar; testar as 40 unidades pelo arquivo |
| Troca repetida por causa da chamada recursiva | Média | Aplicar só na chamada de fora |
| Queda de FPS em 1920x1080 | Média | Medir antes da tela; limite ajustável num só lugar |
| A dificuldade mostrada em "TO BATTLE!" não corresponder às tropas | Baixa | É calculada antes da troca (C). Só o número fica errado; aceitar ou esconder |
| O Skirmish avança de nível com a batalha montada | Baixa | Acontece só no perfil do trailer, como hoje |

**Arquivos previstos:** `src/g152_trailer.cpp`, `src/g156_picker.inc`, trechos em `src/g96d.cpp` e `src/platform.cpp`, um alvo no `build.sh`.
Tudo sob `-DG15_TRAILER`; a build normal não muda.

## 9. O que não verifiquei

1. Nenhuma troca de tropas foi executada; tudo acima é leitura.
2. FPS por número de soldados, e qualquer batalha acima do sorteio original.
3. Quantos esquadrões cabem na tela "TO BATTLE!".
4. Comportamento de cada uma das 40 unidades como aliada. Sua sessão de 13/12 mostra 9 delas em campo, sem dizer de que lado.
5. Se unidades bloqueadas no perfil entram do lado aliado. O perfil do trailer tem tudo liberado.
6. Batalha só com artilharia ou só com veículos.
7. Como a IA usa composições que o jogo nunca sorteia.

## 10. Integridade

Fontes, builds, perfil real, perfil do trailer e `kroma-studio` com hashes iguais antes e depois. Sem commit, push ou upload. G15.3 a G15.6b,
G12.3 e G13 não iniciadas. Evidências em `logs/g15/g15_8/` (fora do git).

## Decisões pedidas

1. Aprovar a **G15.8a** (tropas pelo arquivo, com medição)?
2. Limite de **5 esquadrões por lado** e 4/3/3 por classe na primeira versão?
3. Lista inválida devolve o lado inteiro ao sorteio, com aviso. Concorda?
4. O travamento do Diretor: se foi algo que você viu, o que ficou parado?
