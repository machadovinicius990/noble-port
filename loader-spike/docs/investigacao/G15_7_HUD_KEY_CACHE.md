# G15.7: cache da procura de teclas do HUD

Data: 2026-12-14. Estado: **entregue para teste físico**. Rótulos: C confirmado, I inferido, ND não determinado.

| Build | Base | SHA-256 |
|---|---|---|
| `build/g161b.exe` (normal) | `g161` + `-DG157` | `da44c31e3ddf6b55982d1ae981e193bd1ea6aef024672dedebf5deef92d0827c` |
| `build/g156b.exe` (trailer) | `g156a` + `-DG157` | `914888f6f6e3d6309e3d5e0253c9beb322be11c14906d3dc49c92802ee8a798b` |

As duas mantêm a opção interna `--monitor`. As builds anteriores não mudaram.

## O que mudou

Só `src/g93f.cpp`, mais dois alvos no `build.sh`. A procura da tecla passou a ser feita uma vez e guardada. O resto do HUD não
mudou. Sem a opção `-DG157`, o `g93f.cpp` fica idêntico ao anterior depois do pré-processador (C).

O resultado é guardado pelo nome da tecla, e não por botão. O efeito é o mesmo, e uma tecla nova nunca usa resposta antiga:

| Situação | Como é tratada | Conferido |
|---|---|---|
| Remapeamento | o nome novo é procurado na hora | C, em tela |
| Outro perfil de teclas | igual ao remapeamento | C pelo código |
| Entrada na batalha | tudo é apagado e refeito | C, no log |
| Saída da batalha | nada é consultado fora dela; apaga na entrada seguinte | C pelo código |
| Janela de munição aberta | tudo é apagado | C pelo código |
| Layout do teclado | comparado a cada consulta; apaga se mudar | C pelo código; ND em jogo |
| Idioma | apaga se a tabela de nomes do jogo mudar | C pelo código; ND em jogo |

## Antes e depois

Batalha, qualidade ultra, todas as teclas, uma execução por linha. "Quadros" são os desenhados, entre duas capturas.
CPU é a thread do jogo, em % de um núcleo.

| Build | Tamanho | Cena | Quadros/s | CPU | Tempo em `VirtualQuery` |
|---|---|---|---|---|---|
| `g156a` (antes) | 1280x720 | pântano, dia, chuva | 24,6 | 98% | 70% |
| `g156b` (depois) | 1280x720 | pântano, dia, chuva | **59,8** | 54% | 1% |
| `g156a` (antes) | 1920x1080 | pântano, dia, chuva | 21,3 | 98% | 71% |
| `g156b` (depois) | 1920x1080 | pântano, dia, chuva | **59,6** | 88% | 0,7% |
| `g161b` (depois) | 1280x720 | sorteada, noite com neve | **59,9** | 83% | 0,3% |

- O limite é 60, então a folga aparece só na CPU.
- As tropas são sorteadas em cada batalha; a comparação não é exata de uma linha para outra.
- A build normal não escolhe a cena, então não dá para repetir nela o pântano com chuva.
- Em 1920x1080, o jogo desenhou nesse tamanho numa janela de 1779x1001. Tela cheia: ND.

## Testes

Em cópias, monitor 2, sem áudio real, com entrada por roteiro.

| Teste | Resultado |
|---|---|
| Remapear o escudo de X para J pelo PC CONTROLS, durante a batalha | PASS: o indicador mudou para J e o J levanta o escudo |
| Indicadores de munição e escudo | PASS, em tela, nas duas builds |
| Indicadores de teletransporte e Tesla Shield | PASS só no log: criados e com a tecla certa |
| Tela de escolha de cena (`g156b`) | PASS: abriu e o START iniciou a cena pedida |
| `g161b` sem nada do trailer | PASS: nenhuma linha de cena no log, SKIRMISH direto |
| Modo Diretor, nas duas | PASS: liga, HUD some |
| Esc na batalha, nas duas | PASS: abre Opções |
| Encerramento | PASS: sem imports faltando |

## Não visto em tela

- Sabre: os botões não apareceram nas batalhas. O código deles usa a mesma procura.
- Teletransporte e Tesla Shield: o herói não estava com esses itens.
- Cartas da janela de munição: esta arma não troca munição.
- Troca de layout, de idioma e segunda batalha na mesma sessão.
- Teclado e mouse físicos, tela cheia, outras cenas e batalhas maiores.

## Correção dos "60 FPS" antigos

- **G11.1b:** corrigida como pedido. Eram atualizações do jogo, não quadros desenhados.
- **G9.9k:** aqui o pedido partiu de um erro meu na investigação. Ela mediu quadros desenhados (C). Conferi na `g156a`: fora do
  Modo Diretor, 14,3 quadros/s; com ele ligado, 16,69 ms por quadro, e a contagem de quadros desenhados confirma perto de 60. O Modo
  Diretor suspende a parte lenta do HUD. A nota escrita lá diz isso: os números valem só para o Modo Diretor.
- `G15_PERF_INVESTIGATION.md` e os registros foram corrigidos.

## Integridade

Perfil real, perfil do trailer, builds anteriores e demais protegidos: 155 de 155 iguais. `kroma-studio`: 28 de 28. `E:\noble_portable`
continua ausente. Sem commit, push ou upload. Evidências em `logs/g15/g15_7/` e `logs/g15/g15_perf/` (contêm cópia do perfil: não
distribuir).
