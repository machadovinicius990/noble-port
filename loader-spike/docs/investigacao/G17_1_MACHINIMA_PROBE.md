# G17.1 — Sonda de machinima: ator sem IA e reinício

2026-12-14. Estado: **entregue para teste físico**. Só a build de trailer. Rótulos: **C** = medido ou lido no código; **I** = inferido; **ND** = não determinado.

`build/g171.exe` `4ea8cbfb5424269a84d27cc39ad7718b01ef6b409270e2b54d07aee371738f95` (= `g158b` + `-DG171`).

## Resultado

**Funciona.** Um soldado da TROOPS fica sem IA, anda, corre, olha e morre pelo roteiro, e a cena volta ao começo (C).

- **50 reinícios seguidos, sem travar.** Na build final, as 50 tomadas foram idênticas: mesma posição, mesma ação, mesmo instante (C).
- **Cada reinício leva 1,6 ms** em média, 1,9 ms no pior caso. Não dá para ver na tela (C).
- **O tempo segue o relógio real mesmo com o jogo pesado:** com 401 soldados e só 14 quadros/s, a cena de 17 s durou 17 s (C).
- **A infantaria morre em silêncio.** Não há grito nem queda nos sons do jogo (C). Se quiser grito, será som novo ou reaproveitado.

## Como testar

Na pasta `loader-spike`:

1. `Copy-Item tools\cena_sonda.example.ini profiles\trailer\cena_sonda.ini`
2. `.\build\g171.exe --monitor 1`
3. SKIRMISH, TROOPS, ponha **infantaria** nos aliados e START.
4. Na batalha: **F6** começa, **BACKSPACE** volta ao começo, **F6** de novo para. O título da janela mostra o estado.
5. Para filmar de fora, ligue o Modo Diretor (F3) e tire a pausa (ESPAÇO). As duas teclas funcionam nele.

O roteiro é lido a cada F6: mude o arquivo e aperte de novo, sem fechar o jogo. Sem o arquivo, vale um roteiro embutido, quase igual, com o ator sem proteção.

**Rodada de som, para você ouvir:** use `tools\cena_sonda_som.example.ini` no passo 1 e ponha também uma **gatling** nos aliados. Ela explode três vezes, com o
narrador depois. Compare com a infantaria, que morre calada. Escute também se o reinício corta a explosão de forma brusca.
Uma gravação minha da mesma cena está em `logs/g17/g17_1/som.wav` (explosões perto de 49, 57 e 64 s).

## Respostas

### a. Um ator sem IA sofre dano ou morre sozinho?

Sozinho, não. Mas os outros soldados continuam podendo matá-lo, então a proteção é uma escolha do roteiro:

| `protecao` | Tiro inimigo | Sangue e reação |
|---|---|---|
| `nao` | machuca e mata | aparecem |
| `invencivel` | recusado pelo jogo (lido, não visto) | **não aparecem** (lido, não visto) |
| `blindado` | aceito; a vida é reposta a cada quadro | **aparecem**, e ele não morre |

Visto em batalha (C): sem proteção, um elefante levou 16 tiros e a vida caiu a cada um, com sangue em todos; `blindado` levou 5 tiros, sangrou nos 5 e seguiu
vivo. `invencivel` foi **lido no código** e não visto: em três sessões nenhum tiro acertou o ator.

Para cena, `blindado` é o melhor: o ator leva tiro na tela e só cai quando o roteiro manda.

### b. A morte toca som? O que sobrevive ao reinício?

| Ator | Andar | Parar e virar | Morrer |
|---|---|---|---|
| Infantaria, cavalaria | nada | nada | **nada** |
| Elefante | passos (`big_footsteps`) | às vezes berra | aviso e narrador |
| Gatling | nada | nada | 3 explosões, aviso e narrador |

- Aviso (`notification1`) e narrador (`Other Battle Notifications`) só tocam quando morre o **último** do esquadrão. Por isso o elefante e a gatling, que são
  esquadrões de um só, sempre os tocam.
- **O que sobrou no reinício:** só explosões longas da gatling, 1 ou 2 por vez. A sonda as para, e o jogo confirmou que pararam (C).
- Para-se pelo nome do som: se outro canhão estiver tocando o mesmo arquivo naquele instante, ele também se cala.
- O narrador atrasado em 1 s não é cancelado se você reiniciar antes desse segundo (I, não testado).

### c. O tempo segue o relógio real quando o FPS cai?

**Sim, até 14 quadros/s (C).** O jogo faz sempre 60 atualizações por segundo e deixa de desenhar quadros. Nada fica em câmera lenta; a imagem só pula.

| Soldados com IA | Quadros/s | Duração da cena | Duração real |
|---|---|---|---|
| 57–61 | 59–60 | 17,18 s | 17,24 s |
| 81–96 | 58–60 | 18,23 s | 18,29 s |
| 149–153 | 48–55 | 17,18 s | 17,20 s |
| 244–250 | 31–42 | 17,18 s | 16,83 s |
| 399–401 | 14–26 | 17,22 s | 16,70 s |

Abaixo de 14 quadros/s: ND. Nas duas últimas linhas o real saiu menor porque o jogo recuperou o engasgo da criação dos soldados.

**Isso melhora a previsão da G17.0.** Eu tinha estimado ~80 atores; medi 96 com IA a ~58–60 quadros/s. Sua meta de 80 parece folgada (I). Ressalva: um mapa só
(pântano), câmera atrás do herói e boa parte das tropas longe. Com todos perto da câmera pode pesar mais.

### d. Os outros soldados continuam normais?

**Sim (C).** Enquanto o ator cumpria o roteiro, os colegas do mesmo esquadrão andaram, miraram, atiraram e foram embora sem ele. Os outros esquadrões também.

Duas mudanças durante a cena: o esquadrão do ator não recebe reposição de mortos, e os colegas **não** voltam ao começo no reinício. Só o ator volta.

### e. A câmera do Diretor aceita posição por código sem tremer?

**Sim (C).** Movi a câmera em linha reta, 1 unidade por quadro. O jogo não alterou nem a posição nem a rotação em nenhum quadro (diferença 0,00000). Quando um
quadro se perde, o passo dobra naquele quadro, porque a câmera segue o relógio da cena.

### f. Escolher um soldado com o mouse

**O jogo já tem o que é preciso (C).**

- `Model::hitTest` diz se um ponto da tela está em cima de um soldado. Testei 12 de uma vez em 0,02 ms: achou o ator no centro do corpo e ninguém ao lado.
- O mesmo teste no terreno devolve o ponto do chão. Com o ator em pé, bateu com os pés dele.
- O teste usa a forma exata do corpo: **em 1 de 7 tentativas com ele em pé, o ponto caiu num vão e não achou ninguém**. Um clique de verdade precisa de folga em volta.
- Falta, para a etapa da tela: soltar o cursor no Modo Diretor. Hoje ele fica preso.

## 50 reinícios

| | Primeira bateria | Build final |
|---|---|---|
| Travamentos | 0 | 0 |
| Tempo do reinício, médio / pior | 1,59 / 2,20 ms | 1,58 / 1,88 ms |
| Memória depois de 50 | +14,7 MB | +17,5 MB, parada desde a 30ª |
| Objetos do jogo | sem acúmulo | sem acúmulo |
| Diferença entre tomadas | 1ª diferente; 2ª a 50ª idênticas | nenhuma |

**Por que a 1ª tomada saiu diferente numa bateria:** os colegas estavam colados no ator e o empurraram. Ele chegou 0,05 s antes e até 12 unidades fora. O mesmo
efeito apareceu num teste curto, com 2,4 unidades. Com mais atores, ou todos são atores, ou precisam de espaço entre si.

A memória cresce enquanto a batalha corre em volta; não vi crescimento por reinício.

## Como foi feito

- O jogo pula posições vazias na lista do esquadrão. A sonda esconde o ator dessa lista só enquanto o esquadrão pensa, e depois o devolve.
- O ator não enxerga as ordens do esquadrão e não pode usar a arma. Sem essa segunda parte ele **atirava sozinho, mesmo sem alvo**, e ficava 4,5 s parado.
- Para reiniciar, o soldado é apagado e o jogo cria outro pelo caminho do renascimento. Projéteis, sangue, fumaça e sons dele são limpos antes.
- A morte usa um sorteio fixo, para o corpo cair sempre no mesmo lugar.
- Vitória por aniquilação e limite de tempo ficam desligados durante a cena e voltam no F6.

Código novo: `src/g171_scene.cpp`. Mais 31 linhas em cinco arquivos, só acréscimos. Sem `-DG171`, o código da `g158b` e da `g161b` é idêntico ao de antes, após o
pré-processador.

**Acrescentei por conta própria:** o Nobleman fica invencível durante a cena, para a batalha não acabar com a morte dele. Desliga-se com `nobleman_invencivel = nao`.

## Riscos para a G17.2

| Risco | O que fazer |
|---|---|
| Atores se empurram | espaço entre eles, ou desligar o empurrão: ND |
| Ponto inalcançável | o ator para antes e segue o roteiro, com aviso no log. Vi isso na borda do mapa e com a cavalaria, que parou 39 unidades antes |
| Corpo some sozinho | o da cavalaria sumiu 2,6 s depois de morrer. Segurar o corpo: ND |
| Esquadrão inteiro morto | se o esquadrão do ator deixar de existir, a cena acaba |
| Explosões variam | posição e tempo se repetem, mas o jogo sorteia qual som de explosão toca |
| Fim da batalha com a cena ligada | RETREAT funcionou; a cena se desliga sozinha (C) |

## Proposta da G17.2

Um roteiro em arquivo, com o **esquadrão** como unidade de comando, como você decidiu:

1. Vários esquadrões-atores. Cada um com sua lista: andar, correr, olhar, esperar e morrer (todos ou alguns), em formação.
2. Relógio da cena e gatilhos simples: `t=`, `apos`, `chega`.
3. Reinício de **todos** os atores, não só de um.
4. `carga` vira limite configurável, com aviso acima de 80 e sem bloqueio.
5. Medir 80 atores perto da câmera, parados e andando.

Ficam para depois: tiro encenado, câmera no roteiro, tela de edição e esquadrões anexados.

## Decisões pedidas

1. Autorizar a **G17.2** nesse recorte?
2. `blindado` como proteção padrão dos atores?
3. **Grito de morte:** deixar em silêncio, como o jogo, ou incluir som numa etapa futura?
4. Soldados fora do roteiro: continuam com IA, como agora, ou ficam parados durante a cena?

## O que não foi verificado

Teclado e áudio físicos; mais de um ator; unidades além de infantaria, milícia, cavalaria, elefante e gatling; narrador pendente no reinício; batalha só de
atores; gravação com OBS. Os testes foram por roteiro, em cópia do perfil, no monitor 2, sem rede e com `--audio-null`.

**Sessões que não valeram, preservadas:** `B3` (pedi infantaria onde só havia milícia), `C1` e parte de `C2` e `D1` (o ator não levou tiro, as Opções abriram ou a
batalha acabou antes), `Einvencivel` (a janela perdeu o foco e a batalha pausou). Na `B2`, `blindado` matava o ator no primeiro tiro, por erro meu na vida mínima; corrigido.

Perfis, builds anteriores e `kroma-studio` com hash igual antes e depois; só mudaram os cinco arquivos de código previstos. `E:\noble_portable` continua ausente.
Evidências em `logs/g17/g17_1/` (têm cópias do perfil e som do jogo: não distribuir; a pasta `logs/g17/` **não está** no `.gitignore`). Hashes em
`G17_1_HASHES.sha256`.
