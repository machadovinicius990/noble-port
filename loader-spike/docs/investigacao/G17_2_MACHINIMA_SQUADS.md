# G17.2 — Machinima: vários esquadrões como atores, roteiro em arquivo

2026-12-14. Estado: **entregue para teste físico**. Só a build de trailer. Rótulos: **C** = medido ou lido no código; **I** = inferido; **ND** = não determinado.

`build/g172.exe` `5a298990e33f2834971614e6cb17b04bcec48b009880bbc311978164c229669e` (= `g171` + `-DG172`).

## Resultado

**Funciona.** Esquadrões inteiros andam, correm, olham, esperam e morrem em formação, cada um com sua lista de ordens num arquivo de texto (C).

- **50 tomadas seguidas, 4 esquadrões, 23 atores: todas idênticas** em posição, ação e instante (C).
- **Com 80 atores na tela, a 1080p: 44 a 59 quadros/s.** O reinício leva 0,13 s; com 23 atores, 0,03 s (C).
- **O empurrão da G17.1 está resolvido.** Atores colados não se deslocam mais: 0,00 unidade (C).
- **Os corpos ficam no chão**, inclusive os da cavalaria (C).
- **Limite novo:** com mais de 700 soldados, o jogo cai a 5–8 quadros/s e o tempo da cena deixa de seguir o relógio real (C).

## Como testar

Na pasta `loader-spike`:

1. `Copy-Item tools\cena_g172.example.ini profiles\trailer\cena_g172.ini`
2. `.\build\g172.exe --monitor 1`
3. SKIRMISH. Na TROOPS, nos aliados: **infantaria 3** e **cavalaria 1**. START.
4. Na batalha: **F6** começa, **BACKSPACE** volta tudo ao começo, **F6** de novo desliga. O título da janela mostra o estado e os erros do arquivo.
5. Para filmar de fora: **F3** liga o Modo Diretor e **ESPAÇO** tira a pausa.

O arquivo é lido a cada F6: edite, salve e aperte de novo, sem fechar o jogo.

**Rodada de som:** use `tools\cena_g172_som.example.ini` no passo 1 e ponha **gatling 2** e **infantaria 1** nos aliados. As gatlings explodem aos 2 e 4 s. Aperte
BACKSPACE no meio de uma explosão: o som tem de parar na hora e o narrador não pode falar depois. Diga se o corte soa brusco.

## O roteiro

```ini
[cena]
protecao = blindado          ; padrão; nao e invencivel também valem, e cada ator pode ter a sua
nobleman_invencivel = sim
fora_do_roteiro = ia         ; ou parado

[ator frente]
tropa = aliados infantaria 1
posicao = 250 -120           ; à frente e à direita do Nobleman, no momento do F6
formacao = bloco             ; linha, coluna, bloco ou jogo
anda 250 0 como chegada
olha 90
morre 3 em 1                 ; 3 soldados, espalhados em 1 segundo

[ator linha]
tropa = aliados infantaria 2
t=1.0 corre 300 0
apos chegada olha -90
chega frente 250 0 morre todos em 1.5
```

- Sem gatilho, a ordem espera a anterior acabar. Com gatilho (`t=`, `apos`, `chega`), ela interrompe o movimento.
- `morre` corre ao lado do movimento: os outros continuam andando.
- Arquivo errado não começa a cena. O aviso traz a linha: nome que não existe, gatilhos que esperam um pelo outro, ação desconhecida, valor inválido (C).
- Acima de 80 atores há só um aviso (`limite_atores`).
- Para repetir a cena no mesmo lugar em outra batalha, copie do log a linha `origem = X Z graus`.

## Respostas

### a. 80 atores perto da câmera, a 1080p

74 a 80 dos 80 atores dentro da imagem, entre 200 e 900 unidades da câmera (C):

| Mapa | Resto com IA: parados / andando | Resto parado: parados / andando | CPU | Reinício |
|---|---|---|---|---|
| Pântano | 56–58 / 49–55 | 56–59 / 58–59 | 93 a 99% | 114 a 124 ms |
| Campo aberto | 53–55 / 44–50 | 54–56 / 53–55 | 95 a 100% | 126 a 130 ms |

Os dois mapas têm o mesmo relevo e chão diferente.

Antes da cena, a mesma batalha com 53 soldados já ficava perto de 50 quadros/s. Parar a IA do resto dá até 9 quadros/s a mais: o peso é desenhar os atores. Para gravar
abaixo de 30 quadros/s, sobra folga.

### b. 50 tomadas seguidas

| | Resultado (C) |
|---|---|
| Iguais à primeira | **50 de 50**: diferença 0,000 unidade, 0 eventos diferentes |
| Reinício | 28 ms em média, 34 ms no pior caso |
| Memória | +3 MB da 1ª à 50ª; sem acúmulo de objetos |

Sob combate (C): dois esquadrões atravessando a linha de tiro, com 14 a 22 soldados lutando em volta e até 15 tiros acertando os atores por tomada. **25 de 25
tomadas idênticas.**

Antes da correção do empurrão, 2 de 50 tomadas saíam diferentes, uma delas por 147 unidades. Causa provável: um soldado de fora passando ao lado (I).

### c. Atores colados

O deslocamento vinha só da função em que o soldado abre espaço para os outros. Com ela desligada nos atores, que é o padrão (`empurrao = nao`):

| Teste, 3 tomadas cada | Deslocamento de quem está parado | Tomadas iguais |
|---|---|---|
| Corpos sobrepostos (22 unidades) | **0,00** | sim |
| Dois esquadrões a 9 unidades um do outro | **0,00** | sim |
| O mesmo, com `empurrao = sim` | 33,30 | não: até 78 de diferença |

Os soldados de fora ainda desviam dos atores. O log avisa quando os corpos se sobrepõem, porque aí um atravessa o outro na imagem. Espaço recomendado para
infantaria: 43 unidades, que é o padrão; mínimo sem sobreposição: 36.

### d. Pontos inalcançáveis

Na borda do mapa, os 3 soldados andaram até onde dava, pararam a 4.689 unidades do ponto, e o roteiro seguiu, com aviso no log. As tomadas saíram iguais (C).
Posição inicial fora do mapa ou sobre pedra é movida pelo jogo para o chão livre mais próximo, também com aviso.

**Correção à G17.1:** a cavalaria não parou 39 unidades *antes*; ela *passou* do ponto, por embalo. Agora a chegada conta quando ela cruza o ponto, e o erro caiu
para 1 a 8 unidades (C).

### e. Corpos

Seguros. O jogo tem uma chave própria para não remover o morto, e ela vale também para a cavalaria (C). `corpos = somem` volta ao normal.

### f. Esquadrão-ator morto por tiro de outro

Visto (C): com `protecao = nao`, quatro atores inimigos foram mortos pelos aliados aos 6 s. Regra adotada:

- as ordens que faltavam ao esquadrão são puladas;
- quem esperava por ele (`apos`) segue na hora;
- os outros atores continuam, e o BACKSPACE o traz de volta.

### g. Tempo da cena

| Cena | Quadros/s | Tempo da cena × relógio |
|---|---|---|
| 80 atores | 44 a 59 | igual, até 2% de diferença |
| 80 atores + carga, 329 a 370 soldados | 14 a 21 | 33,8 s × 34,6 s |
| 80 atores + carga, 700 a 743 soldados | 5 a 8 | **33,8 s × 72,2 s** |

O jogo compensa quadros perdidos até certo ponto. Abaixo de mais ou menos 8 quadros/s, tudo vira câmera lenta (C). Com 80 atores não se chega perto disso.

### h. `fora_do_roteiro = parado`

Confirmado: 24 a 25 soldados de fora ficaram imóveis, e os atores chegaram nos mesmos instantes e pontos que com a IA ligada (C).

## Som no reinício

Com BACKSPACE no meio da explosão da gatling, o jogo parou todos os sons da morte (três explosões, a terra caindo, o aviso) e cancelou 3 a 4 sons que ainda iam
tocar, entre eles o narrador (C). Falta você ouvir se o corte soa brusco.

O jogo sorteia qual arquivo de explosão toca. O instante é sempre o mesmo, o timbre pode mudar entre tomadas.

## Como foi feito

- Novo `src/g172_scene.cpp`, no lugar de `src/g171_scene.cpp`, e um alvo no `build.sh`. Nenhum outro código mudou: as builds anteriores partem das mesmas fontes.
- O empurrão é desligado na entrada de `Game3DModel::updatePushBounding`. A chave `+0x997`, que tentei primeiro, é reescrita pelo jogo a cada atualização.
- Vitória por aniquilação e limites de tempo ficam desligados durante a cena. RETREAT desliga a cena.

## Riscos e limites

| Risco | Situação |
|---|---|
| **Moral** | cada morte do roteiro derruba a barra do lado, e o BACKSPACE não a devolve. Depois de 50 tomadas, os dois lados estavam em 0%. Os atores não mudam; o efeito no resto da batalha é ND |
| Avisos do jogo | "has been wiped out" aparece quando morre o último do esquadrão. O Modo Diretor os esconde |
| Soldados de fora | as tomadas dos atores se repetem; a batalha ao redor, não. Use `parado` ou nenhum soldado de fora perto |
| Atores se atravessam | preço de desligar o empurrão; resolve-se com espaço entre eles |
| Morte em fila | só há duas animações, alternadas por soldado |

## Proposta da G17.3

Montar a cena na tela, no estilo The Sims, gravando o **mesmo arquivo**:

1. **G17.3a — botões.** Clicar num esquadrão o seleciona. Barra embaixo com ANDAR, CORRER, OLHAR, ESPERAR, MORRER; o destino é um clique no chão. A fila do ator
   aparece em ícones; clicar num ícone o apaga.
2. **G17.3b — SAVE e LOAD.** Cenas com nome, em `profiles\trailer\cenas\`, com mapa, tropas e `origem`, para abrir sempre no mesmo lugar.
3. Junto: BACKSPACE devolve a moral ao valor do F6.

Gatilhos continuariam só no arquivo na primeira versão. Sem tiro encenado nem câmera no roteiro.

## Decisões pedidas

1. Aceitar a G17.2 depois do teste físico?
2. Autorizar a **G17.3a**, ou a 3a e a 3b juntas?
3. **Moral:** restaurar no BACKSPACE, como proponho, ou deixar como está?

## O que não foi verificado

Teclado e áudio físicos; gravação com OBS; unidades além de infantaria, cavalaria e gatling como atores; mais de 80 atores; `invencivel` sob tiro. Os testes foram
por roteiro, em cópia do perfil, no monitor 2, sem rede e com `--audio-null`.

**Com a versão anterior à correção do empurrão:** só a carga de centenas de soldados (item g). O resto foi medido na build final.

**Sessões que não valeram, preservadas:** `P1` (usava a chave que o jogo reescreve), a vítima da `P2` (não levou tiro) e a segunda parte da `S1` (esqueci de tirar a
pausa do Modo Diretor; refeita na `S2`).

**Só no log:** se você apertar BACKSPACE antes do fim da 1ª tomada, a comparação "versus take 1" das seguintes não vale. A cena não é afetada.

Perfis, fontes e builds anteriores e `kroma-studio` com hash igual antes e depois; dos 213 arquivos vigiados, só o `build.sh` mudou. `E:\noble_portable` continua
ausente. Evidências em `logs/g17/g17_2/` (têm cópias do perfil: não distribuir); `logs/g17/` agora está no `.gitignore`. Hashes em `G17_2_HASHES.sha256`.
