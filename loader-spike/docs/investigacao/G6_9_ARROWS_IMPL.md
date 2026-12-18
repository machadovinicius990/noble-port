# G6.9 — setas laterais escondidas no modo PC

Data: 29/11. Build `build/g69loader.exe` (cópia `g69loader-5e5b1a57.exe`), SHA-256 `5e5b1a57bda5925ab2975f6c01f84b9489fb70fbcd82237a6607e0b9e7e17e48`. Inclui G6.7b e G6.8.
**Situação: testada em janela real com entrada simulada. Sem aceite: falta o teste físico do usuário.**

## O que são as setas
`Controls+0xa98` e `+0xaa0`. No `Controls::init` a da esquerda se chama `leftTargetBtn`, ícone `icon_next_target`; as duas registram o slot 0xca0, que em execução é `0xefd8a0` = `Controls::onQuickTarget`. **São de trocar de alvo, não de meia-volta.** Nenhum botão de meia-volta foi visto na tela: ela vem de toque duplo ou arrasto (`TPSEnvironment::turnAround`). No teste por toque, giraram o herói para o alvo: 12,9° → 31,3° e depois → 29,0°.

## O que mudou (só `src/loader.cpp`; `logs/g69/g69-loader.diff`)
- As duas entraram na lista de escondidos, pelo mesmo contador de visibilidade.
- Dois registros só de leitura no log: o manipulador das setas e o rumo do herói.
- Alfa, `run_fire`, `src/platform.cpp` e `run/controls.ini`: iguais.

## Resultado (`logs/g69/run-1.log`, capturas em `logs/g69/evidence/`)
| Item | Evidência |
|---|---|
| Modo PC desde o início | `01`: sem setas |
| Scroll Lock desliga | `02`: setas e os outros botões de volta; contadores em 1 |
| Scroll Lock religa; 5 s depois | `03`, `04`: somem e não voltam; 3.399 quadros, 0 reaparições |
| W, A, S, D segurados e em toque duplo; Shift parado, duplo, segurado e com W | o rumo não mudou nem 1° em todo o trecho (log, de 47,7 s a 126,7 s); nenhum pedido de meia-volta no log. `05`, `06` |
| O registro do rumo funciona | mover o mouse 200 px: 0° → 12,9° |

O bloqueio da meia-volta (G6.2) está instalado (2 de 2 slots), mas não foi exercitado: com teclas do motor, WASD e Shift não chegam a pedir meia-volta.

## Munição especial
A partida abriu com **AP (502) selecionada**, x22. Vem da sessão do usuário `logs/g68/run-user.log`: teclas 2 e 3, HE 84 → 80 e AP 35 → 22. Por isso **não atirei nesta build**: 0 disparos no log, pente 27/27 e x22 até o fim. O tiro contínuo e o primeiro tiro não foram refeitos; o código deles não mudou desde a G6.8.
Cópias: `logs/g69/data.fm-before.bak`, `logs/g69/data.fm-after-run1.bak`.

## Integridade
Biblioteca e APKs com hash igual. Saída 0. AGENTS.md não alterado. Sem commit, push ou upload.
