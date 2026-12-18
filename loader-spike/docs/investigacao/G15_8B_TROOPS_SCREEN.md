# G15.8b: tela TROOPS

Data: 2026-12-14. Estado: **entregue para teste físico**. Só a build de trailer. Rótulos: C confirmado, I inferido, ND não determinado.

`build/g158b.exe` `9b0cf06f580201d6b38ee63ee1093364b48f8a03a111f32390c42c8d7bc45888` (= `g158a` + `-DG158B`).

## Resultado

- As tropas dos dois lados são escolhidas na tela, por mouse ou teclado. O START grava o `trailer_battle.ini` e a batalha usa essas tropas (C).
- Três batalhas conferidas: o que a tela mostrou, o que o arquivo gravou e o que o log contou em campo são iguais (C).
- Os limites e as regras são os da G15.8a, pelo mesmo código. A página não tem regra própria nem cria tropas.

## Como usar

Clique em SKIRMISH e depois em **TROOPS**.

| Página | O que tem |
|---|---|
| SCENE | A de antes, mais o botão TROOPS e uma linha com o resumo das tropas |
| TROOPS | Uma coluna por lado: RANDOM ou CHOOSE, e por unidade `-`, quantidade, `+` e `X`. Contadores embaixo |
| Lista de unidades | As 50 unidades aceitas, por classe. Cada clique soma 1 esquadrão; as apagadas não cabem, e clicar nelas diz por quê |

| Tecla | Na TROOPS | Na lista |
|---|---|---|
| Setas | Andam entre os botões | Andam entre as unidades |
| Tab | Troca de lado | Troca de classe |
| Espaço | Aciona o botão em foco | Soma 1 esquadrão |
| Enter | START | Volta para TROOPS |
| Esc | Volta para SCENE | Volta para TROOPS |

Na SCENE, o botão TROOPS é a quinta parada do Tab. A primeira seta ou Espaço só mostra onde está o foco.

### O que convém saber

- **Tirar a última unidade devolve o lado a RANDOM.** Não existe lista vazia.
- **RANDOM não apaga a lista:** CHOOSE a traz de volta enquanto a tela estiver aberta. Já `+ ADD A UNIT` em um lado RANDOM começa do zero.
- **Barco escolhido e mapa trocado depois:** a troca é aceita, aparece o aviso, e o START é recusado até você mudar o mapa ou tirar o barco.
- **Lista inválida no arquivo:** aquele lado abre em RANDOM, com o motivo. **Se você der START assim, a linha errada é trocada por `RANDOM`**; o
  texto antigo fica só no log.
- **Arquivo editado com a tela aberta:** agora vale a tela; o START grava por cima das tropas. Na `g158a` valia o arquivo.
- O START reescreve os nomes no padrão em português (`infantry` vira `infantaria`). Comentários e chaves desconhecidas ficam.

## Testes

Cópias do perfil, monitor 2, sem áudio, sem rede. Teclas enviadas só com a janela do jogo em primeiro plano.

| Teste | Resultado |
|---|---|
| Abrir, alternar páginas, voltar ao mapa com Esc | PASS: arquivo igual byte a byte |
| Trocar o mapa e voltar a TROOPS | PASS: tropas mantidas |
| Praia: Agar, 3 elefantes contra 2 infantarias e 1 barco, por mouse | PASS: mesma lista no arquivo e em campo (21 soldados) |
| Cidade: aliados RANDOM contra 3 infantarias, por teclado | PASS: aliados sorteados pelo jogo, 18 de infantaria inimigos |
| 5ª infantaria, 4ª artilharia, 4º veículo, 6º esquadrão | PASS: recusados, com motivo na tela |
| Só dirigível; 2º dirigível ou barco; tirar a única tropa em terra | PASS: recusados, com motivo na tela |
| Barco com mapa planície, campo aberto e cidade | PASS: aviso na tela; START recusado na planície, única em que foi pedido |
| Arquivo ausente | PASS: padrões e aviso; BACK não cria, START cria |
| Nome errado no arquivo | PASS: só aquele lado em RANDOM, com motivo |
| Arquivo sem permissão de escrita | PASS: START recusado, com motivo |
| Como na G15.8a: arquivo à mão (inglês, ID) e START direto na SCENE | PASS: 2 atiradores e Gatling contra 4 milícias e brigue (42 soldados) |
| 1280x720, 1280x800 (16:10) e 1680x720 (21:9) | PASS: sem barras pretas e sem texto cortado |
| Modo Diretor com F3, Esc na batalha e no mapa | PASS |
| `g161b`, `g156b` e `g158a` | PASS: código idêntico ao de antes, após o pré-processador, sem contar espaços |

Abrir a tela leva até 16 ms. Três builds intermediárias minhas tiveram textos sobrepostos e foram substituídas. Rodaram nelas, e não na final:
o arquivo igual após Esc, a 5ª infantaria, o 6º esquadrão e o START recusado na planície. Depois disso mudei só posição e tamanho de textos e
a frase `CANNOT START`.

## Não visto em tela (ND)

- Teclado e mouse físicos; tela cheia; DPI diferente de 100%.
- Shift+Tab nas páginas novas; CHOOSE trazendo de volta a lista depois de RANDOM.
- Mapa RANDOM com barco (a regra recusa; não foi pedido na tela).
- WASD no mapa estratégico e na batalha: código não alterado, não repetido.
- Cada uma das 50 unidades escolhida pela tela: usei 8. As 50 já foram conferidas em campo na G15.8a, pelo arquivo.
- Batalha até o fim.

## Integridade

- Protegidos: 168 de 168 iguais, com o perfil real, o do trailer e as builds anteriores. `kroma-studio`: 28 de 28. `E:\noble_portable` ausente.
- O perfil do trailer e o seu `trailer_battle.ini` tinham mudado desde a G15.8a, por uso; a referência foi refeita antes de eu começar.
- Arquivos: novo `src/g158b_page.inc`; trechos sob `G158B` em `src/g156_picker.inc`, `src/g158_troops.inc` e `src/g152_trailer.cpp`; alvo no `build.sh`.
- Nenhum endereço novo do jogo. Sem commit, push ou upload. Nenhuma outra etapa iniciada. Evidências em `logs/g15/g15_8b/` (contêm cópia do
  perfil: não distribuir).

## Teste físico sugerido

Na pasta `loader-spike`: `.\build\g158b.exe --monitor 1`

1. SKIRMISH, TROOPS, `+ ADD A UNIT` nos aliados: some unidades até uma ser recusada e leia o motivo.
2. Deixe os inimigos em RANDOM, dê START e confira TO BATTLE! e o campo.
3. Abra de novo: as tropas devem estar lá. Troque tudo só pelo teclado.
4. Ponha um barco na praia, mude o mapa para PLAINS e tente START.
