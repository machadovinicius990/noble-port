# Desempenho ruim na batalha (build do trailer): investigação

Data: 2026-12-14. Somente leitura: nenhum fonte alterado, nenhuma build nova. Build medida: `build/g156a.exe` (`1e94e1d0…`).
Evidências: `logs/g15/g15_perf/` (contém cópia do perfil: não distribuir). Rótulos: C confirmado, I inferido, ND não determinado.

## Causa (C)

É um defeito do carregador, introduzido quase todo pela G16.1 (as teclas do escudo). Não é a placa de vídeo nem as opções gráficas.

A cada atualização da batalha, `g93f_tick` procura de novo qual código do motor corresponde à tecla de cada botão do HUD
(`engine_code`, `src/g93f.cpp:36`). Essa procura chama `VirtualQuery` uma vez por tecla da tabela até achar a certa. A chamada
custa caro quando a memória consultada está num bloco grande (a biblioteca do jogo tem 25 MB): medidos 120 µs num bloco de 24 MB
(`vq.c`).

| Botão | Tecla | Consultas por atualização |
|---|---|---|
| Munição (G9.3f) | Q | até 22 |
| Teletransporte (G16.1) | C | até 8 |
| Escudo (G16.1) | X | até 29 |
| Tesla Shield (G16.1) | G | até 12 |

São até cerca de 71 consultas, 60 vezes por segundo: perto de 8,5 ms de cada 16,7 ms, pela medida acima (I). Com o quadro atrasado, o jogo repete
atualizações para compensar, o que repete o custo.

## Prova: mesma cena, mesmo executável, só o `controls.ini` da cópia mudou

Pântano, dia, chuva, 1280x720, qualidade ultra, uma execução por linha.

| Execução | Teclas | Quadros desenhados/s | Thread do jogo | Tempo em `VirtualQuery` |
|---|---|---|---|---|
| P3 | todas | 24,6 | 98% | 70% |
| A1 | sem escudo, Tesla Shield e teletransporte | 59,6 | 87% | 21% |
| B1 | também sem munição e sabre | 59,9 | 73% | 0,4% |

Antes, com todas as teclas: U720 11,9, P1 12,9 e P2 18,6 quadros/s. A variação entre execuções é grande (causa ND).

## Por que desligar as opções gráficas não ajudou

- O limite é o processador, numa thread só. A GPU estava em 1 a 2% na execução U720 (C).
- `start_quality = ultra` no `graphics.ini` religa luz, resolução e sombras no máximo a cada abertura. O que foi desligado no menu
  volta ligado na abertura seguinte (C).

## O log

O arquivo está completo: `logs/trailer.log`, 17,5 MB, 255.192 linhas. O terminal só guarda as últimas linhas (I).
Na sessão do usuário (798 s): 21.160 quadros desenhados, média de 26,5/s, incluindo menus.

## Quais builds têm o problema

- `g161`, `g161t`, `g156a`: sim, têm as três teclas novas (C pelo código; medido na `g156a`).
- Da `g93f` até a `g152`: só a parte da munição, e da sabre a partir da `g111`. A A1 reproduz esse caso e ficou em 59,6/s (I).

## Correção de relatórios anteriores

Os "60 FPS" da G11.1b contaram atualizações do jogo, não quadros desenhados. Não provam 60 quadros/s. Os números da
G10.1 (PresentMon) continuam válidos. Meu teste da G16.1 também não mediu quadros desenhados, e por isso o defeito passou.

**Correção (2026-12-14, G15.7):** a primeira versão deste texto incluía a G9.9k, e estava errada. A G9.9k mediu quadros
desenhados, só que com o Modo Diretor ligado, que suspende a parte lenta do HUD.

## Correção proposta (não feita)

Guardar o resultado da procura e refazê-la só quando a tecla mudar no `controls.ini`. Uma função, em `src/g93f.cpp`. Custo baixo,
risco baixo. Builds novas `g161b` (normal) e `g156b` (trailer), sem sobrescrever as atuais. Teste: repetir a P3 e conferir os
quatro rótulos e uma troca de tecla. Resultado esperado: o da B1, cerca de 60/s com folga, mantendo todas as teclas (I).

## Não testado

1920x1080 na batalha, batalhas maiores e as outras cenas do trailer.
