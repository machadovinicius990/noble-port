# G15.8a: tropas de cada lado pelo arquivo

Data: 2026-12-14. Estado: **entregue para teste físico**. Só a build de trailer. Rótulos: C confirmado, I inferido, ND não determinado.

`build/g158a.exe` `a9b7aa0669d567d3bab79a77a2bde382d28bb4439550a3c0a51ddd4deb250ee3` (= `g156b` + `-DG158`).

## Resultado

- As tropas escritas no `trailer_battle.ini` entram na batalha no lugar das sorteadas (C).
- **Os 50 tipos de tropa apareceram em campo** (C, contados no log). Os outros 17 dos 67 não são tropa e são recusados com motivo.
- **A batalha não ficou abaixo de 55 quadros/s em nenhuma quantidade permitida**, até 62 soldados, em 1280x720 e 1920x1080 (C). Em
  1920x1080, com combate pesado, o processador chegou a 98%: não há folga para mais tropas.

## Como usar

Em `profiles/trailer/trailer_battle.ini`, acrescente:

```ini
aliados = infantaria:2, gatling, elefante
inimigos = RANDOM
```

- Formato: `unidade:esquadrões`, separados por vírgula. Sem número, vale 1. Repetidas se somam.
- Chave ausente ou `RANDOM`: sorteio do jogo. Arquivos antigos continuam valendo.
- O arquivo é lido a cada START; não precisa fechar o jogo.
- Aceita também nome em inglês e ID (`infantry`, `1005`), `allies` e `enemies`.
- Todos os nomes estão em `tools/trailer_battle.example.ini`.

### Limites

| Regra | Origem |
|---|---|
| 5 esquadrões por lado; 4 de infantaria, 3 de artilharia, 3 de veículos | Sua decisão |
| 1 dirigível ou barco por lado, sempre com tropa em terra; conta como veículo | Regra do sorteio do jogo, que nunca põe mais de um |
| Barcos só em `porto`, `praia` e `vila_praia` | O jogo também os põe em mapa com rio sorteado; o rio não dá para prever na tela, então ficou de fora |

As duas últimas são escolhas minhas para "combinação impossível"; diga se quer mudar.

### Lista com erro

Só aquele lado volta ao sorteio; o outro mantém a lista. O motivo aparece em vermelho na tela SKIRMISH SCENE e no `logs/trailer.log`.
Se o arquivo mudar com a tela aberta e tiver erro, o primeiro START só mostra o erro; o segundo inicia.

A tela ganhou uma linha que diz de onde vem cada lado: `TROOPS: ALLIES 4 SQUADS FROM THE FILE, ENEMIES RANDOM`.

## FPS por soldados em campo

Pântano, dia, chuva, qualidade ultra. Quadros **desenhados**, em amostras de 5 s do próprio jogo, sem a primeira (carregamento).
"Soldados" inclui heróis e oficiais. CPU é a thread do jogo, em % de um núcleo.

| Soldados | Tropas por lado | 1280x720: média / pior | CPU | 1920x1080: média / pior | CPU |
|---|---|---|---|---|---|
| 6 a 7 | 1 elefante | 59,7 / 58,4 | até 62% | 59,3 / 57,5 | até 59% |
| 16 | 1 infantaria | 59,9 / 59,6 | até 61% | 59,9 / 59,7 | até 60% |
| 30 a 31 | 2 infantarias, 1 Gatling | 59,8 / 59,4 | até 77% | 59,9 / 59,7 | até 68% |
| 48 | 3 milícias, 1 elefante | 59,8 / 59,0 | até 80% | 59,9 / 59,6 | até 76% |
| **62** | 4 milícias, 1 elefante (máximo) | 59,8 / 58,8 | até 88% | 59,8 / 58,9 | **até 98%** |

- A última linha em 1920x1080 durou cerca de 95 s, com combate e baixas. As outras, cerca de 35 s, quase sem combate.
- O jogo é limitado a 60, então o espaço que sobra aparece só na CPU.
- **Acima de 62 soldados: ND.** Com 98% de CPU, deve cair (I).
- A primeira amostra de cada batalha, que inclui o carregamento, ficou entre 48 e 59.

Durante a batalha, o log ganha uma linha a cada 5 s: `G15.8a field: soldiers 62 (allies 32 in 8 squads, …) drawn 60.0/s cpu 88%`, com a
contagem por tipo. "Squads" ali conta também herói e oficiais.

## Testes

Cópias do perfil, monitor 2, sem áudio, sem rede, entrada por roteiro.

| Teste | Resultado |
|---|---|
| 50 tipos em campo, em 7 cenas e mais uma da fragata | PASS |
| Cinco contra cinco na tela TO BATTLE! | PASS: cabem, e o apoio aparece em SUPPORTING UNITS |
| Nome errado, 6 esquadrões, 4 artilharias, quantidade 0, herói na lista, barco no pântano, só dirigível, RANDOM misturado | PASS: motivo certo em todos, no log e na tela |
| Um lado com erro e o outro com lista | PASS: o certo foi mantido, com maiúsculas, espaços e ID |
| Arquivo antigo, sem as chaves | PASS: sorteio do jogo, sem aviso |
| Arquivo alterado com a tela aberta | PASS: primeiro START segurado, segundo iniciou |
| Até 7 batalhas seguidas na mesma sessão | PASS: sem queda do jogo |
| Tela de cena, Modo Diretor, Esc na batalha | PASS |
| Builds `g161b` e `g156b` | PASS: código das partes alteradas idêntico ao de antes, após o pré-processador |

## Achados

1. **A fragata não era alvo do Modo Diretor.** O filtro que esconde portões procura "GATE", e FRIGATE contém essa palavra. Corrigi só na
   build de trailer. A build normal continua com o defeito.
2. **O sorteio do jogo se repete até três vezes por START.** A troca agora acontece uma vez só; mapa e clima RANDOM também passam a ser
   sorteados uma vez, e não a cada repetição.
3. **Diretor ligado durante a preparação do herói:** não travou. Ele desligou, e a batalha começou normalmente.
4. A dificuldade mostrada em TO BATTLE! continua a do sorteio, não a das suas tropas.
5. O total de reposições de cada esquadrão vem do nível da unidade no perfil (milícia: 7 em campo, 26 no total).

## Não visto em tela

- **Cada um dos 50 tipos de perto.** A presença vem da contagem no log; nas imagens só alguns aparecem bem.
- **Cada tipo nos dois lados.** A maioria foi testada em um lado só.
- **Andar com W.** Por roteiro, o herói não saiu do lugar nem na `g156b`, que já é assim; não é efeito desta etapa (I). Confira com o
  teclado físico.
- Batalha até o fim, teclado e mouse físicos, tela cheia, outros mapas com 62 soldados.
- Oficiais inimigos associados às novas tropas: aparecem na lista, comportamento não conferido.

## Integridade

- Protegidos: 166 de 166 iguais, com o perfil real, o perfil do trailer e as builds anteriores. `kroma-studio`: 28 de 28. `E:\noble_portable` ausente.
- `build/g158a-run1-87a59463.exe` é a primeira versão, sem a fragata no contador e com a linha da tela sobreposta; não usar.
- Arquivos: novo `src/g158_troops.inc`; trechos sob `G158` em `src/g152_trailer.cpp`, `src/g156_picker.inc` e `src/g99f_director.cpp`; alvo no
  `build.sh`; exemplo em `tools/`.
- **Incidente meu:** num dos testes simulei a tecla W pelo Windows com outra janela sua em primeiro plano ("Concat"). Ela pode ter recebido
  a letra "w" por uns 3 segundos.
- Sem commit, push ou upload. Nenhuma outra etapa iniciada. Evidências em `logs/g15/g15_8a/` (contêm cópia do perfil: não distribuir).

## Teste físico sugerido

Na pasta `loader-spike`: `.\build\g158a.exe --monitor 1`

1. Sem mexer no arquivo: SKIRMISH deve mostrar `ALLIES RANDOM, ENEMIES RANDOM`.
2. Com as duas linhas de "Como usar": conferir as tropas em TO BATTLE! e em campo.
3. Trocar `infantaria` por `infantria`: aviso em vermelho e sorteio só desse lado.
4. A batalha máxima: `milicia:4, elefante` nos dois lados, em tela cheia.
