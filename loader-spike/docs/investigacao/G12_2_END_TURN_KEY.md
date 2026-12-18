# G12.2 — Atalho de fim de turno no mapa estratégico

Data: 2026-12-13. Iniciada pelo Gemini (Antigravity), auditada e concluída pelo Claude.
Situação: **entregue para teste físico, sem aceite.** Rótulos: `C` confirmado, `I` inferência, `ND` não determinado.

**Executável para o teste: `build/g122b.exe`** — SHA-256 `af9fb9c935862d52ba59fd2938426040df532ca4bc0cd54aa80a7f248459a451`.

A `build/g122.exe` (`432ae74c…24d5`) não foi tocada e **não serve**: nela o Enter nunca encerra o turno (seção 2).

## 1. O que foi implementado

- Enter (ou a tecla de `[strategic] end_turn`) chama `WorldMapScreen::onEndTurn` (`0x12c24c0`), o mesmo caminho do toque, com um `Event(0, botão)` válido. Nunca passa nulo. Roda na thread do jogo.
- O botão mostra a tecla: `END TURN [ENTER]` e `TO BATTLE! [ENTER]`.
- `controls.ini`: `[strategic] end_turn = ENTER`, só leitura. Sem a seção, ou com valor inválido, vale ENTER.
- Código: `src/g122_strategic.cpp` e trechos `#ifdef G122` em `src/platform.cpp`, `src/g9text.cpp`, `src/g96d.cpp`, `src/loader.cpp`; alvo `OUT=g122b` no `build.sh`.

## 2. Por que existe a `g122b.exe`

Defeitos da `g122.exe`, cada um ligado a uma das 7 condições. Diff: `logs/g12/g12_2/claude/G12_2B.diff`.

| # | Cond. | Defeito | Prova | Correção |
|---|---|---|---|---|
| 1 | 1 | Enter nunca encerrava o turno. A guarda exigia `WorldMap+0xc4 == 0`, mas as equipes começam em 1. | `C`: `run-A1.log`, turno do jogador, `BLOCKED (reason=ai_turn)` | Mesmo teste do jogo (`0x12c2ddb`): `+0xc0 == +0xc4` e fase `+0xbc != 2` |
| 2 | 2 | O rótulo da fase de ataque não recebia `[ENTER]`: vem de `Text::getUpper(1687)`, não dos ids 495–497. | `C`: `0x12bd36e` | Gancho também em `Text::getUpper`, só para o id 1687 |
| 3 | 3 | Com a loja aberta sobre o mapa, Enter encerrava o turno (loja e Quartel são painéis, não janelas). | `C`: `run-B1.log`, `B1-04` | Guarda com `TopMenuBar::getOpenPanel` |
| 4 | 3 | Com uma carta da mão aberta, Enter encerrava o turno (`selectedCard` ainda é nulo). | `C`: `run-B2.log`, `B2-03/04` | Guarda lê a lista da mão (`+0x990`) e `carta+0x93a` |
| 5 | 6 | O APPLY do `PC CONTROLS` regrava o `controls.ini` e apagaria `[strategic]`. | `C` (código) | O APPLY preserva a seção |

Os defeitos 3 e 4 ficavam escondidos pelo defeito 1. O campo `+0x70`, que o log chamava de "fase", é o número do mapa; a fase é `+0xbc`.

## 3. Testes por condição (`g122b.exe`)

Cópias isoladas, `--audio-null`, sem rede e sem Google Play. Teclas e cliques simulados por mensagens à janela; **nenhum teclado físico**. Pasta: `logs/g12/g12_2/claude/`.

| Cond. | Teste | Resultado | Evidência | |
|---|---|---|---|---|
| 1 | Enter no turno do jogador | passa o turno; inimigo joga; turno volta | `run-B4.log`, `B4-06` | C |
| 2 | Exército em contato: botão vira `TO BATTLE! [ENTER]`; Enter | fase 1 → 2; a janela TO BATTLE! abre sozinha | `B4-14…16` | C |
| 2 | Depois da batalha (recuo) | **o turno acaba sozinho; não há 2º Enter** (seção 4) | `B4-22…24` | C |
| 3 | Janela TO BATTLE! | bloqueado (`native_window_open`) | `run-B4.log` | C |
| 3 | Loja; Quartel | bloqueado (`menu_panel_open`) | `B2-01`, `B4-01` | C |
| 3 | Carta aberta | bloqueado (`card_open`) | `B3-01` | C |
| 3 | Turno do inimigo | bloqueado (`ai_turn`) | `run-B1.log` (1ª versão da `g122b`) | C |
| 3 | Janela de vitória ou derrota | não aberta; mesma guarda das janelas nativas | — | I |
| 3 | Dica de tutorial sobre o mapa | guarda existe (`tutorialObj`), não exercitada | — | ND |
| 4 | Caixa de texto (renomear herói) | Enter confirma o texto, não o turno | `B4-02/03` | C |
| 4 | Alt+Enter, ida e volta | troca tela cheia/janela, não o turno | `run-B4.log` | C |
| 4 | Modal KEEP DISPLAY | Enter = KEEP, não o turno | `B3-06/07` | C |
| 4 | Opções; PC CONTROLS | não dispara | `B3-03/04` | C |
| 4 | Tecla segurada | 8 repetições: 0 disparos; 1 toque + 20 repetições: 1 disparo | `run-B4.log` | C |
| 5 | Rótulo em inglês e português, 2 estados, 4 resoluções | 16 de 16 dentro do botão | `shots/LABELS_16.png` | C |
| 6 | Arquivo sem a seção; `end_turn = F6`; valor inválido | ENTER; F6 (Enter não faz nada); ENTER com aviso no log | `run-B4`, `C1`, `C2`, `C3` | C |
| 6 | APPLY no PC CONTROLS | seção mantida, `.bak` criado | `copy-C1/` | C |
| 7 | Fim de turno por toque; arrastar o mapa | funcionam | `C2-03/04` | C |
| 7 | Roda, `WASD` e Esc no mapa | **não fazem nada, nem na `g121.exe`** (seção 4) | `R1-01…03`, `A1-11`, `B1-02` | C |
| 7 | Opções pela engrenagem; Esc na batalha abre Opções | funcionam | `B3-03`, `B4-20` | C |

Nas sessões da `g122b.exe`: 0 falhas de textura e de shader, nenhuma função não implementada chamada.

Capturas completas por resolução: `shots/L-{en,pt}-{turn,attack}-{1280x720,1600x900,1920x1080,3440x1440}-1.png`. Em 1920×1080 e 3440×1440 a imagem do jogo tem essa resolução, mas a janela foi reduzida para caber no monitor.

## 4. Pontos em que a condição escrita difere do jogo

1. **Condição 2, "o 2º Enter encerra o turno":** no original o 1º Enter inicia a batalha e, ao fim dela, o próprio jogo encerra o turno. Na fase 2 `onEndTurn` recusa qualquer chamada, por toque ou por tecla (`C`). Mais de uma batalha no mesmo turno: `ND`.
2. **Condição 2, ids 495–497:** 495 é o botão "Bonuses" (não recebe tecla); 496 é "Enemy Turn"; 497 é "End Turn"; a fase de ataque é 1687.
3. **`Enemy Turn [ENTER]`:** mantido porque a condição cita o id 496, mas o Enter não age no turno do inimigo. Decisão do usuário.
4. **Condição 7, roda, `WASD` e Esc no mapa:** não são regressão; nunca existiram nessa tela. A G12.0 já registrava a falta de zoom e `WASD`. Não implementados.
5. **Português:** hoje inalcançável em qualquer build, porque o carregador informa ao jogo uma lista vazia de idiomas. As capturas usaram um executável só de teste (`TEST_ONLY_g122b_pt.exe`, na pasta de evidências), que difere apenas no código de troca de idioma.

Fora desta etapa: editor da tecla no `PC CONTROLS`, estimado em 30 a 50 linhas (estimativa do plano, não medida).

Observação da G10.4c, não alterada: trocar a janela de 16:9 para 1024×768 com as Opções abertas deixa a tela de Opções deslocada (`B3-06`). Se reabrir corrige: `ND`.

## 5. Verificações que refiz

| Afirmação do Gemini | Situação |
|---|---|
| `g122.exe` existe, `432ae74c…24d5` | confirmado |
| `onEndTurn` em `0x12c24c0`, sem confirmação nativa; botão em `+0x910` | confirmado |
| `canEnterAttackPhase` (`+0x370`) faz o 1º Enter só avançar de fase | confirmado |
| O 2º Enter encerra o turno | **incorreto** |
| Rótulos nos ids 495, 496, 497 | **incompleto** (falta 1687; 495 é outro botão) |
| Bateria final: turno do jogador | **não feito**: nenhum log tem um disparo |
| Bloqueio com Opções | **não feito**: o clique errou a engrenagem (a janela é menor que a imagem) |
| Bloqueio com TO BATTLE! | feito (`run-F2_1920_modal.log`) |
| Capturas em 4 resoluções | **inválidas**: nenhum log da série final tem o rótulo "End Turn"; as do `F1` que abri mostram a tela de seleção da campanha, e o mesmo clique em 3440×1440, repetido por mim, fica no Hub |
| Hashes finais dos protegidos | confirmados e refeitos |

Nenhum processo de jogo da bateria anterior estava aberto. Só encerrei as sessões que abri.

Erros meus, com evidência preservada: primeiros cliques fora de escala (`A1-01…04`); duas rodadas de capturas em português/3440×1440 inválidas (`invalid/`).

## 6. Integridade

| Conjunto | Resultado |
|---|---|
| Protegidos (`g121`, `g111d`, `g111`, `data.fm`, `controls.ini` e `startup.ini` reais) desde o início da etapa (12:40) | 6/6 iguais |
| `kroma-studio` | 28/28 iguais |
| Executáveis anteriores, `run/*.ini` e `data.fm` real, antes e depois do meu trabalho | 141/141 iguais |
| `liborigingame.so` | `51ab41be…d43b`, igual |

Listas: `hashes_before.txt`, `hashes_after.txt`, `kroma_after_claude.csv`, `protected_after_claude.csv`. Versões intermediárias da `g122b` e fontes do Gemini guardados em `logs/g12/g12_2/claude/`. Sem commit, push ou upload.

## 7. Roteiro do teste físico

1. Abrir `build/g122b.exe` e entrar no mapa da campanha.
2. No seu turno, apertar Enter: o turno passa ao inimigo e volta.
3. Segurar Enter: só um turno passa.
4. Abrir a loja, uma carta e as Opções: Enter não passa o turno.
5. Atacar um exército: o botão vira `TO BATTLE! [ENTER]` e o Enter inicia a batalha.
6. Alt+Enter: só alterna tela cheia.

Atenção: o teste usa o perfil real, então os turnos passados contam.
