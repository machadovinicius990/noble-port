# G12.2c — WASD e Esc no mapa estratégico

Data: 2026-12-13. **Situação: entregue para teste físico, sem aceite.** Rótulos: `C` confirmado, `I` inferência, `ND` não determinado.

**Executável: `build/g122c.exe`** — SHA-256 `105ac661a8a69c51a3fbedb500d49c54bf0ad67305f28053dd0b4007fdce0263` (`g122b` + `-DG122C`). Nenhuma outra build alterada.

A leitura da Fase 1 está em `logs/g12/g12_2c/G12_2C_PHASE1_REPORT.md`.

## 1. O que mudou

- **WASD move o mapa estratégico no seu turno**, com início e parada suaves. As teclas vêm de `[strategic] pan_up`, `pan_left`, `pan_down`, `pan_right` no `controls.ini`, só leitura.
- **Esc abre Opções** no Hub, na tela de seleção da campanha e no mapa, quando não há nada por cima. Com Opções aberta, fecha.
- **Esc fecha a loja e o Quartel** (painéis).
- **"Enemy Turn" não mostra mais `[ENTER]`.** "END TURN" e "TO BATTLE!" continuam com a tecla.

Código: `src/g122_strategic.cpp` e trechos `#ifdef G122C` em `src/platform.cpp`, `src/g9text.cpp` e `src/shims.cpp`. Diff: `logs/g12/g12_2c/G12_2C.diff`.

## 2. Como ficou cada condição

| # | Condição | Resultado |
|---|---|---|
| 1 | Esc só abre Opções sem nada por cima | cumprida em todos os casos testados; **a parte "fecha a janela do topo" só vale para alguns** (seção 3) |
| 2 | Chamada igual ao clique na engrenagem, sem duplicar | mesmo `this` (`TopMenuBar`) e mesmo evento (`0x793`, com o próprio botão como origem). Dois Esc em 60 ms: abriu uma vez e fechou |
| 3 | Pan no turno do inimigo | **brigou com a câmera; ficou só no turno do jogador.** O jogo recentraliza a vista a cada ação inimiga, com saltos de até 386 unidades por quadro (`run-V1.log`) |
| 4 | Limites nas 4 resoluções | iguais em todas (seção 4) |
| 5 | Corrigir a frase da G9.8 | corrigida no `ROADMAP`, `G9_DECISIONS.md` e `AGENTS.md` |
| 6 | Bloqueios | todos testados (seção 5) |

## 3. O que o Esc faz com algo aberto

A condição 1 supunha que o Esc já fechava a janela do topo. **Medido na `g122b`: ele não fechava loja, Quartel, carta nem TO BATTLE!** (`T0-01…05`).

| Aberto | Hoje (`g122b`) | `g122c` | |
|---|---|---|---|
| Opções | fecha | fecha | C |
| Loja; Quartel | nada | **fecha** | C |
| Carta da mão | nada | nada; não abre Opções | C |
| TO BATTLE! | nada | nada; não abre Opções | C |
| Derrota (fim de batalha) | não medido | nada; não abre Opções | C |
| Tutorial no Hub (fala e dica com destaque) | não medido | nada; não abre Opções | C |
| Dica de tutorial sobre o mapa | não medido | mesma guarda do Hub; não consegui provocar uma | I |
| Vitória | não medido | não testada; mesma guarda das janelas nativas | I |

- **TO BATTLE!:** "fechar" essa janela é o mesmo que CONTINUE, ou seja, iniciaria a batalha (`C`, leitura). Por isso o Esc não age ali.
- **Carta:** fechar por Esc exigiria uma função do jogo fora dos três endereços autorizados.

## 4. Limites e velocidade

Posição da vista em unidades do mapa (um tile = 660), no mapa testado (Battle 9):

| Resolução | Esquerda | Direita | Cima | Baixo |
|---|---|---|---|---|
| 1280×720 | -350 | 3650 | 1160 | 3160 |
| 1600×900 | -350 | 3650 | 1160 | 3160 |
| 1920×1080 | -350 | 3650 | 1160 | 3160 |
| 3440×1440 | -350 | 3650 | 1160 | 3160 |

- Arrastar com o mouse até o fim, à direita, para no mesmo valor, 3650 (`run-K1.log`) (`C`).
- Velocidade: 2000 unidades/s no zoom normal, cerca de 3 tiles por segundo, e 2500 quando o jogo afasta a câmera para escolher o destino (zoom 0,80) (`C`). Na diagonal a velocidade total é a mesma.
- Ao soltar a tecla, a vista desliza cerca de 0,2 tile e para.
- Em 1920×1080 e 3440×1440 a imagem tem essa resolução, mas a janela foi reduzida para caber no monitor.

## 5. Testes

Cópias isoladas, `--audio-null`, sem rede e sem Google Play. Entrada simulada por mensagens à janela. Pasta: `logs/g12/g12_2c/`.

| Teste | Resultado | Evidência | |
|---|---|---|---|
| Pan nas 4 direções, diagonal e soltar | ok | `run-V1`, `run-K1`, `R-*` | C |
| Tecla segurada e Opções, loja, Quartel ou carta aberta no meio | para e solta a tecla | `run-V2` | C |
| PC CONTROLS; modal KEEP; caixa de texto | não move | `V2-12…18` | C |
| TO BATTLE!; turno do inimigo | não move | `run-V3`, `run-V2` | C |
| Alt; perda de foco | solta a tecla e para | `run-V2` (mensagens simuladas) | C |
| Esc abre e fecha Opções: Hub, seleção da campanha, mapa, turno do inimigo | ok | `V1-01/02/08/09`, `S1-*`, `V2-20/21` | C |
| Esc no PC CONTROLS fecha só ele; no KEEP reverte; na caixa de texto cancela | como antes | `V2-13/15/18` | C |
| Batalha: Esc abre Opções com RETREAT e fecha | como antes | `V3-04/05` | C |
| Batalha: Esc sai do modo tático; WASD do tático | como antes | `V3-06…08` | C |
| Enter e toque encerram o turno; arrastar com o mouse | ok | `run-R-*`, `K1-11`, `K1-02` | C |
| Teclas trocadas (I, J, K, L) e APPLY no PC CONTROLS | funcionam; seção mantida | `run-K1`, `copy-K1/` | C |
| `controls.ini` sem as chaves novas | vale W, A, S, D | `run-V1` | C |
| "Enemy Turn" sem `[ENTER]` nas 4 resoluções | ok; o botão some no turno do inimigo e só a faixa aparece | `R-*-6-enemy` | C |
| Zoom na roda do mapa | não existe, nada a testar | — | C |

Nas sessões: 0 falhas de textura e de shader, e nenhuma função não implementada chamada.

## 6. O que não verifiquei

- Teclado físico, Alt+Tab real e conforto da velocidade.
- Janela de vitória e dica de tutorial sobre o mapa (tabela da seção 3).
- Outros mapas da campanha: os limites vêm do jogo, mas só medi a Battle 9.
- Valor inválido nas chaves novas: usa o mesmo leitor do `end_turn`, testado na G12.2.
- O pan durante a animação de um exército andando: o código pausa e retoma, mas não provoquei esse caso.

## 7. Integridade

- 142 arquivos (executáveis anteriores, `run/*.ini`, `data.fm` real) iguais antes e depois; protegidos 6/6; `kroma-studio` 28/28.
- A primeira versão da `g122c` (com pan no turno inimigo) está em `logs/g12/g12_2c/g122c-run1-19b615fb.exe`. As sessões `V1` e os Esc do Hub em `V1-01/02` são dessa versão; o Esc no Hub foi repetido na final (`V4`).
- Os testes de tutorial usaram uma cópia do perfil com dicas marcadas como não vistas.
- Sem commit, push ou upload.

## 8. Roteiro do teste físico

1. Abrir `build/g122c.exe`. No Hub, Esc abre Opções; Esc de novo fecha.
2. Entrar no mapa: mover com WASD, na diagonal e até as bordas.
3. Segurar D e abrir a loja: o mapa para. Esc fecha a loja.
4. Segurar D e usar Alt+Tab: ao voltar, o mapa está parado.
5. Esc no mapa abre Opções; Esc fecha.
6. Enter passa o turno; no turno do inimigo o WASD não age.

O teste usa o perfil real: os turnos passados contam.

## 9. Decisão pendente

O Esc deve fechar também a carta aberta? Exige autorizar mais uma função do jogo. Hoje ela fecha clicando fora.
