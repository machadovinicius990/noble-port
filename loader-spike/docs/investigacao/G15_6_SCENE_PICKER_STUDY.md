# G15.6: estudo da tela de escolha de cena (mapa + clima)

**Data:** 2026-12-13. **Tipo:** somente leitura e plano. Nenhum código, build ou perfil alterado; o jogo não foi aberto.
**Base:** `build/g152.exe` (`125e5e07…5b22`), tudo sob `-DG15_TRAILER`. **Rótulos:** **C** confirmado no código, log ou captura, **I** inferido, **ND** não determinado.

## 1. Resposta curta

- **É viável, com risco baixo a médio.** As peças já existem: a janela de PC CONTROLS, as texturas, os botões e a escala em 16:9, 16:10 e 21:9.
- **Recomendo uma tela própria no estilo de PC CONTROLS**, aberta ao clicar em SKIRMISH. START grava o `trailer_battle.ini` e chama o mesmo SKIRMISH de hoje. O código da G15.2 que monta a cena não muda.
- **Falta um único endereço novo:** a posição de `onSkirmish` na tabela de `MapSelectScreen`.
- **Miniaturas são possíveis** com capturas do próprio jogo, guardadas só no seu PC. Já há captura de 7 dos 12 mapas.

Desenho da proposta (não é captura): `logs/g15/g15_6/mock-16x9.png`, `mock-16x10.png` e `mock-21x9.png`.

## 2. Como o host fez a batalha customizada

**Fluxo (C):** Hub ou mapa → "Criar batalha", ou F7 → editor → INICIAR BATALHA → batalha → volta ao editor ou ao mapa, com a configuração mantida.

| Item | No host |
|---|---|
| O que se escolhe | Grupos aliados e inimigos, tipo da unidade (52, dos quais parte indisponível), quantidade ou multiplicador x1 a x3, modo de depuração |
| Mapa e clima | **Não existem no editor.** O mapa é fixo (`plains`) e o modo é Aniquilação. Não há nada do host para copiar neste ponto |
| Controles | Botões, seletor em páginas de 10, campo numérico, atalhos 10 a 500 |
| Teclado | Tab e setas movem o foco, Enter ou Espaço aciona, Esc cancela o campo e depois fecha |
| Escala | Medidas em 1280×720, com **faixas** fora de 16:9 |
| Persistência | Só na memória da sessão |

O original também não tem tela parecida: o "Custom" que existe nele é sala de multiplayer (C, pesquisa de 30/10).

**O que foi bom, e aproveito:**
- Mouse e teclado passam pelo mesmo caminho, então não há ação que só funcione em um deles.
- INICIAR desabilitado sempre mostra o motivo.
- A escolha é mantida ao voltar.
- A tela consome toda a entrada; nada vaza para o que está atrás.

**O que foi ruim, e evito:**
- Texto demais e interno: `#1 tipo 1004 | base = final: 1 (S=R)`.
- Dois botões de texto com nomes longos para ligar e desligar, sem mostrar as alternativas.
- Lista longa em páginas. Doze mapas cabem todos na tela.
- Sem nenhuma imagem do que se está escolhendo.
- Linhas se sobrepuseram com 4 grupos e precisaram de correção.

A avaliação de usabilidade é minha, pela captura e pelo código; não há registro de teste de uso com outras pessoas.

**Lidos:** `host/include/BattlePreparation.hpp`, `host/src/FlowApp.cpp` (editor), `host/include/TitleScreen.hpp` (trechos), `LOT_A_REPORT.md`, `F7_UNIT_SIZE_REPORT.md`, `UI_TITLE_F7_REPORT.md`, `CUSTOM_BATTLE_ORIGINAL_REPORT.md` e a captura `J01-four-enemies-edit.png`.

## 3. Onde o seletor entra

**Hoje (C):** clique em SKIRMISH → `MapSelectScreen::onSkirmish` → `Game::setUpSkirmishBattle` (sorteio) → a G15.2 lê o arquivo e troca mapa e período → "TO BATTLE!" → ao criar a batalha, a G15.2 aplica o chão e o céu.

**Proposta:** entrar **antes** do sorteio.

1. O clique em SKIRMISH abre o seletor em vez de chamar `onSkirmish`.
2. **START:** grava o arquivo, fecha a janela e, no quadro seguinte, chama o `onSkirmish` original.
3. **BACK:** fecha, sem gravar nem sortear nada.

Por que antes: voltar não deixa exército sorteado pela metade, e o resto continua lendo o arquivo como hoje. Depois do sorteio, seria preciso desfazer o que o jogo montou.

CANCEL em "TO BATTLE!" volta ao mapa como hoje; o próximo clique em SKIRMISH reabre o seletor com a última escolha.

## 4. Como construir a tela

| Opção | Custo | Risco | Observação |
|---|---|---|---|
| A. Linhas na lista do jogo (`addButtonOption`), cada uma um botão de ciclo, como DISPLAY MODE | Baixo | Baixo | Feia para 12 mapas: até 11 cliques para achar um, e sem miniatura |
| B. Modal da G10.4c | Baixo a médio | **Médio** | **Não serve como está:** usa a lista de Opções já aberta (`OptionsList::current`), que pode não existir no mapa (C) |
| **C. Tela própria no molde de PC CONTROLS** | Médio | Baixo a médio | **Recomendada.** Cria a própria lista como fábrica de botões, como a G9.6d já faz, e tem espaço para a grade |
| D. Janela do Windows | Médio | Médio | Foge do visual do jogo e rouba o foco |

**O que a opção C reaproveita (C):**
- janela do jogo, couro, pergaminho, cantoneiras e botão de tecla (`noble_pc_*`);
- botões e textos com a fonte do jogo (`getButton`, `getLabel`);
- clique reconhecido pelo nome do botão (`LabelButton::onRelease`), com um prefixo novo, `scene:`;
- escala da G10.4a: `uk = min(largura/569, altura/320)`, conteúdo centrado e fundo cobrindo a tela toda.

**O que é novo:** a grade de mapas, os grupos de escolha única, o foco do teclado na grade e as miniaturas. **O cuidado principal** é a ordem de fechar a janela e chamar o SKIRMISH; por isso a chamada fica para o quadro seguinte.

## 5. Layout proposto

- **Esquerda:** 12 mapas em 4 colunas × 3 linhas, com miniatura e nome. O escolhido ganha moldura de latão.
- **Direita:** TIME OF DAY (Morning, Day, Sunset, Night), RAIN (No, Yes) e GROUND (Normal, Snow, Desert). Todas as alternativas visíveis; a escolhida fica em latão.
- **Resumo** abaixo: `FOREST, NIGHT, RAIN`. Com neve e chuva, muda para `SNOWFALL`.
- **Rodapé:** BACK e START.
- **Textos em inglês**, como o resto do jogo. O arquivo continua com os nomes em português.

| Entrada | Ação |
|---|---|
| Clique | Escolhe; clicar no mapa já escolhido não inicia, para evitar partida acidental |
| Setas | Andam na grade ou nos grupos |
| Tab | Alterna entre mapas e clima |
| Espaço | Escolhe o item em foco |
| Enter | START |
| Esc | BACK |

**Proporções:** em 16:10 e 21:9 o quadro fica centrado e o couro ocupa o resto, sem faixa preta nem deformação, como já medido em PC CONTROLS (C para PC CONTROLS, I para esta tela).

### Miniaturas

- **De onde:** capturas do próprio jogo, feitas uma vez e reduzidas para cerca de 320×180. O carregador já entrega PNG ao jogo (C, G9.4e e G14.1).
- **Onde ficam:** `profiles/trailer/thumbs/`, que está no `.gitignore`. Contêm arte do jogo: só para uso local, nunca distribuir.
- **Sem o arquivo:** o cartão mostra só o nome; a tela funciona igual.
- **O que falta:** 5 mapas sem captura, e refazer as 7 existentes sem o herói de costas, na mesma luz.
- As miniaturas mostram o mapa de dia; não mudam com o clima escolhido. Uma prévia 3D ao vivo custaria caro e não é necessária.

## 6. Persistência e arquivo inválido

- **Só o `trailer_battle.ini`**, e só no START. Troca os valores das quatro chaves e mantém comentários e linhas desconhecidas. Grava num arquivo temporário e troca no fim, para nunca ficar pela metade.
- O arquivo continua sendo a fonte: editar à mão segue funcionando, e o seletor abre mostrando o que está nele.

| Situação ao abrir | O que a tela faz |
|---|---|
| Arquivo ausente | Mostra Plains, Day, No, Normal, com o aviso "NEW FILE WILL BE CREATED" |
| Um valor inválido | Mostra o padrão daquele item e avisa qual foi |
| Não dá para gravar | START não inicia e mostra o motivo |
| A tela não pode ser montada | Vai direto ao SKIRMISH de hoje, com aviso no log |

O sorteio do jogo continua disponível para quem apagar a chave do arquivo à mão, mas **o START grava as quatro**. Se quiser sortear pela tela, dá para pôr um item RANDOM em cada grupo; não incluí.

O perfil, o `startup.ini` e os controles não são tocados.

## 7. Interação com o resto

| Com | Comportamento |
|---|---|
| Modo Diretor e modo tático | Sem conflito: só existem dentro da batalha, e o seletor só no mapa (C) |
| Opções (Esc no mapa) | Com o seletor aberto, Esc é BACK. O mapa já sabe que há uma janela por cima (C); falta encaminhar as teclas no carregador |
| Enter no mapa | Não pode chegar ao jogo com o seletor aberto; mesma proteção de PC CONTROLS |
| Alt+Enter | Com o seletor aberto, proponho fechar a tela e manter o mapa; redesenhar ao vivo é possível, mas não vale o custo |
| RESET do Skirmish, campanha, Co-op | Sem mudança |
| Build normal | Sem a opção de trailer, nada disso é compilado |

## 8. Etapas propostas

| Etapa | O que faz | Custo | Risco | Prioridade |
|---|---|---|---|---|
| **G15.6a** | A tela completa, sem miniaturas: grade com nomes, clima, START, BACK, teclado, gravação, 16:9, 16:10 e 21:9 | Médio | Baixo a médio | 1 |
| **G15.6b** | Miniaturas: 12 capturas novas e a carga no cartão | Baixo a médio | Baixo | 2 |
| **G15.6c** | Acabamento: som de clique, transição, RANDOM se quiser | Baixo | Baixo | Opcional |

**Testes da G15.6a, enxutos:** abrir, escolher, START e BACK com mouse e teclado; arquivo ausente e inválido; três proporções; duas cenas completas. Os mapas em si não precisam ser testados de novo.

**Arquivos previstos:** novo `src/g156_picker.cpp`; trechos sob `-DG15_TRAILER` em `src/g96d.cpp` (clique), `src/platform.cpp` (teclas) e `src/g152_trailer.cpp` (ler e gravar); um alvo em `build.sh`.

## 9. Endereços

| Nome | Endereço | Situação |
|---|---|---|
| `MapSelectScreen::onSkirmish(Event*)` | função 0xf793d0, posição na tabela 0x15c44f8 | **Novo.** A posição é C; que o botão passe por ela é I, e será a primeira coisa a conferir |
| `Game::mapSelectScreen` | 0x183c910 | **Novo, só leitura:** confere se o mapa ainda existe antes de chamar |
| Janela, lista, botões, texturas | — | Já usados pela G9.6d, G9.9 e G10.4c |

Se o botão não passar pela tabela, a alternativa é o ponto que a G15.2 já usa (`setUpSkirmishBattle`), com mais trabalho para adiar o sorteio.

## 10. O que não verifiquei

1. O clique do botão SKIRMISH passando pela tabela: só leitura, sem teste.
2. Criar a lista de PC CONTROLS a partir do mapa. Hoje ela abre sobre as Opções; a criação não depende delas no código (I).
3. O foco e as setas numa grade de duas dimensões.
4. Memória e tempo de carga das 12 miniaturas. Estimativa: cerca de 3 MB (I).
5. A legibilidade real: o desenho usa outra fonte e peças simplificadas.
6. Gamepad: fora do escopo.

## 11. Integridade

Perfil real, `profiles/trailer/`, fontes, builds e `kroma-studio` com hashes iguais antes e depois. `E:\noble_portable` continua ausente. Sem commit, push ou upload. G15.3, G15.4, G15.5, G12.3 e G13 não iniciadas.

## Decisões pedidas

1. Aprovar a opção C e a G15.6a?
2. Miniaturas: sim (G15.6b) ou só nomes?
3. Quer o item RANDOM?
