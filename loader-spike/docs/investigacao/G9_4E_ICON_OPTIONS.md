# G9.4e — Ícone novo, etapa 1: opções de desenho (nada embutido)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). **Arte nova, adaptação do port, não peça do original.** Brancos sobre
fundo transparente, traço grosso e cortes no estilo dos ícones do jogo (baú, moedas, filme). Gerados por script
(`logs/g9/g94/icon/new/MakeIconOptions.py`, Python puro), 150×150 (4x) e 75×75 (2x).

| Opção | Desenho | Arquivos |
|---|---|---|
| A | check dentro de um anel | `A-check-150.png`, `A-check-75.png` |
| B | seta para baixo entrando numa bandeja ("coletar") | `B-collect-150.png`, `B-collect-75.png` |
| C | caixa de presente (recompensa grátis), fita marcada por cortes | `C-gift-150.png`, `C-gift-75.png` |

- Folha: `logs/g9/g94/icon/new/options-sheet.png` (cada opção em 150 e 75, fundo escuro e dourado do botão).
- Montagens: `logs/g9/g94/icon/new/mockups-all.png` e `mock-*.png`. Botão de reciclar (`E-store`) e "+3" (`E-prep`): o baú
  foi apagado (fundo interpolado) e o desenho colado no tamanho que o filme tinha na tela (62 px e 46 px, medidos em
  `A-store1`/`A-battle2`). **São montagens aproximadas, não capturas do jogo.** As capturas reais vêm depois da escolha.

Nada embutido, nenhum build, jogo não aberto. Próximo, após a escolha: embutir o PNG, `build/g94e.exe`, testes de
minimizar, restaurar, Alt+Enter e 3 batalhas com o ícone na tela, baú como fallback com registro no log, e a nota da
dependência com a futura resolução nativa (recriação de superfície).

## Escolha e ajuste do 75×75 (2026-12-07)

- Escolha do usuário: **C (caixa de presente)**. O 150×150 fica como está (`C-gift-150.png`).
- 75×75 simplificado (`C-gift-75-v2.png`, script `MakeGift75.py`): laço com alças de 7 px e furo pequeno, nó maior,
  corte da fita de 9 px, tampa e caixa um pouco maiores. Antes/depois em tamanho real e ampliado 4x, fundo escuro e
  dourado: `gift75-before-after-1x.png`, `gift75-before-after-4x.png` (esquerda = antes, direita = depois).
- Aguarda aprovação do desenho final antes de embutir.
