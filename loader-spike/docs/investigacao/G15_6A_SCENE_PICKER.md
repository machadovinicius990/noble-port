# G15.6a: tela de escolha de cena (só nomes)

Data: 2026-12-13. Build: `build/g156a.exe` `1e94e1d0aa22e93ed97bee8c4f21e77038b5c645f4e4ca6ff7cc912ea563326e` (= `g161t` + `-DG156A`, só junto de `-DG15_TRAILER`).
Rótulos: **C** = visto na janela, no log ou no código; **I** = inferido; **ND** = não determinado.

## 1. Primeiro passo: o clique passa pelo ponto previsto? Sim (C)

Uma sonda (`build/g156a-probe.exe`), que só registrava e repassava, mostrou o clique em SKIRMISH entrando em `MapSelectScreen::onSkirmish` pela posição 0x15c44f8 da tabela, com evento 0x793, antes do sorteio do jogo. Só depois disso a tela foi escrita.

## 2. O que foi feito

- Clicar em SKIRMISH abre **SKIRMISH SCENE**: 12 mapas à esquerda, TIME OF DAY, RAIN e GROUND à direita, RANDOM em cada grupo.
- **START** grava o `trailer_battle.ini`, fecha a tela e chama o SKIRMISH original. **BACK** fecha sem gravar nem sortear.
- **RANDOM** grava a palavra `RANDOM`. O valor é sorteado no START, com a mesma chance para cada opção, e fica só na memória e no log. Não são as chances do sorteio original do jogo.
- A gravação troca só os quatro valores. Comentários, chaves desconhecidas e fim de linha ficam. Usa arquivo temporário e troca no fim.

| Entrada | Ação |
|---|---|
| Mouse | escolhe; BACK e START são botões |
| Setas | andam entre as opções; a primeira tecla só mostra onde está o foco |
| Tab, Shift+Tab | trocam de grupo |
| Espaço | escolhe o item em foco (`> NOME <`) |
| Enter, Esc | START, BACK |

Com a tela aberta, nenhuma outra tecla chega ao jogo. Alt+Enter também é ignorado, como em PC CONTROLS (I).

## 3. Arquivos

`src/g156_picker.inc` (novo, incluído por `g96d.cpp`); trechos em `src/g96d.cpp`, `src/platform.cpp`, `src/g152_trailer.cpp`; alvo em `build.sh`. Endereços novos: 0x15c44f8 (trocado só na memória) e `Game::mapSelectScreen` 0x183c910 (só lido).

## 4. Testes (monitor 2, cópias do perfil de trailer, sem som, sem rede, entrada por roteiro)

| Teste | Resultado |
|---|---|
| Abrir e voltar, com Esc e com o botão | PASS: arquivo igual, nenhum sorteio |
| START por mouse: Farm, Sunset, Rain, Snow | PASS: batalha com neve caindo ao entardecer |
| START por Enter: RANDOM nos quatro | PASS: saiu Cemetery, Morning, Rain, Desert; o arquivo ficou com `RANDOM` |
| START com valores padrão e CANCEL em TO BATTLE! | PASS: volta ao mapa e a tela reabre com a última escolha |
| Arquivo ausente | PASS: padrões e aviso vermelho; BACK não cria o arquivo |
| Arquivo inválido | PASS: aviso diz quais itens; o comentário e a chave desconhecida sobreviveram ao START |
| Arquivo sem permissão de escrita | PASS: START não inicia e mostra o motivo |
| 1600×900, 1440×900 (16:10), 1890×790 (21:9) | PASS: quadro centrado, fundo cobrindo tudo, sem barras |
| Clique fora dos botões | PASS em 21:9: nada acontece |
| Esc no mapa depois de fechar a tela | PASS: abre Opções |
| Modo Diretor (F3) e escudo (X) na batalha | PASS |
| Builds `g161` e `g161t` | PASS: código idêntico ao de antes, após o pré-processador, sem contar espaços |

A sessão 16:9 foi feita na primeira versão (`g156a-run1-753ccc6d.exe`). A final difere só no texto do resumo com chuva e neve, que repetia SNOW.

## 5. Não visto em tela

- Teclado e mouse físicos.
- O resumo `SNOWFALL ON SNOW` da versão final.
- O RANDOM isolado em um só grupo; foi testado nos quatro juntos.
- WASD no mapa estratégico nesta build: código não alterado, não repetido.
- Alt+Enter com a tela aberta; tela cheia; DPI diferente de 100%.
- Voltar de uma batalha terminada e reabrir a tela.
- Deserto no cemitério: o jogo recebeu o valor, mas o campo continuou com aparência de grama molhada. A G15.2 já tinha visto efeito fraco em alguns mapas.

## 6. Integridade

Perfil real, `run/*.ini`, perfil de trailer, `kroma-studio` (28) e builds anteriores iguais antes e depois. `E:\noble_portable` não recriada. Sem commit, push ou upload. G15.6b, G15.6c, G15.3 a G15.5, G12.3 e G13 não iniciadas. Evidências em `logs/g15/g15_6a/` (fora do git, contêm cópia de perfil).

## 7. Como testar

Na pasta `loader-spike`: `.\build\g156a.exe --monitor 1`. Abra o mapa e clique em SKIRMISH.
