# G9.5 fase 2 — Rolagem pela roda (opção A) e pelas teclas (opção D)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Decisões do usuário em `G9_DECISIONS.md`:
- opção A com passo 2;
- teclas D só nos menus;
- sobre SENSITIVITY a lista rola e o valor não muda (aceito; bloqueio anotado como polimento possível);
- câmera do mapa e da batalha fora;
- barra de rolagem depois.

Entregue para aceite. Leitura e sonda em `G9_5_SCROLL_READING.md` (§§1–6).

**Todos os testes foram sem rede e sem Google Play, em cópias do perfil. Roda e teclas foram simuladas pelo Windows
(`SendInput`); roda física e touchpad não foram testados: ficam para o teste físico do usuário.**
**M** = medido em janela/log; **C** = lido no código.

## 1. O que mudou

Build nova `build/g95.exe` `efd4dcd14ce7a082a53685585efdbecdb293765082f11bf13eee5a84fc229f2a` = `g92c` + `-DG95 -DG95B`.
Diff `logs/g9/g95/G9_5.diff`: só acréscimos (0 linhas removidas). Sem `G95`, `platform.cpp` e `loader.cpp`
pré-processados são idênticos aos de antes; a `g92c` não muda.

| Parte | Como |
|---|---|
| Roda (A) | `WM_MOUSEWHEEL` → evento de roda do próprio jogo (0x1b, subtipo 6) na fila do jogo, entregue na thread do jogo. Posição do cursor gravada no mouse do jogo (`Mouse::obj`+8/+0xc) só no instante do giro. A lista sob o cursor rola; a inércia é a do jogo |
| Passo | 2 por volta (≈ 158 px nas listas medidas); no máximo 3 voltas por quadro (touchpad) |
| Teclas (D) | ↑/↓ = 1 volta; PageUp/PageDown = 3 voltas; na posição do cursor (centro da janela se o cursor estiver fora); repetição ao segurar permitida |
| Onde não age | batalha (inclui a preparação e a pausa da batalha), modo toque. Setas e WASD continuam movendo o herói na batalha |
| Chaves | `run/startup.ini`, seção `[scroll]`: `wheel = on/off`, `step = número` (0 a 20; padrão on e 2). O arquivo não foi criado. Com `off`, roda e teclas não fazem nada (como hoje) |
| Teste | comandos só do canal de teste: `oswheel x y delta`, teclas `PAGEUP`/`PAGEDOWN` |

Arquivos tocados:
- `src/g95.cpp` (novo, da sonda; a fase 2 acrescenta sob `G95B`);
- acréscimos sob `#ifdef G95`/`G95B` em `src/platform.cpp` e `src/loader.cpp`;
- alvos `g95probe` e `g95` em `build.sh`.

## 2. Testes (aberturas F1 com a chave padrão, F2 com `wheel = off`; saída 0 nas duas)

| Caso | Resultado | Captura |
|---|---|---|
| Hub | nada muda | `F1-hubwheel` |
| CONTROLS, roda para baixo | rola ≈ 158 px | `F1-ctl-down` |
| Roda sobre SENSITIVITY | a lista rola; o valor não muda | `F1-ctl-up-slider` |
| CONTROLS, PageUp | volta ao topo | `F1-ctl-pgup` |
| Cartas: roda, PageDown, ↑ | rolam: 1 volta, 3 voltas, 1 volta para cima | `F1-cards-w`, `-pgdn`, `-up` |
| Quartel | rola | `F1-barracks-w` |
| Armory | rola | `F1-armory-w` |
| Officer's Tent | rola até o fim (lista curta) | `F1-tent-w` |
| TECH POINTS | não tem o que rolar (dois cartões); a roda é ignorada ali, porque a preparação conta como batalha | `F1-tech`, log |
| Batalha real | roda, PageUp/PageDown e ↓ ignorados (log "ignored (battle)", 8 vezes); câmera igual; ↑ move o herói como antes | `F1-battle`, `-battle-wheel`, `-battle-up` |
| Esc na pausa | abre e retoma; a roda na pausa é ignorada | `F1-esc1`, `-esc2` |
| Arraste | continua funcionando, sem clique acidental | `F1-barracks2-drag` |
| Loja | 4 abas, presente | `F1-store` |
| Chave `wheel = off` | roda, PageDown e ↓ não rolam; o arraste funciona como hoje | `F2-off-cards`, `-off-drag` |
| Compra, vídeo ou anúncio | nenhuma chamada (M) | — |

A captura `F1-barracks-drag` mostra a ficha de um oficial por erro de navegação meu (o voltar saiu da loja para a
tenda, e o clique seguinte abriu o oficial), não por clique do arraste. Foi refeita (`F1-back1`, `F1-barracks2*`).

**Não testado:**
- roda física e touchpad (só simulados);
- a roda na tela de campanha e no mapa estratégico (fora desta etapa: lá o jogo não usa lista).

## 3. Polimento possível (não feito)

- Bloquear a roda sobre controles deslizantes. Hoje ela rola a lista por baixo e o valor não muda.
- Barra de rolagem nativa (opção E).

## 4. Integridade

Perfil real (`data.fm` `f4d06867…`), `run/*.ini`, biblioteca, 9 APKs e executáveis anteriores iguais antes e depois
(`logs/g9/g95/PROTECTED_BEFORE_F.txt` / `_AFTER_F.txt`). `run/startup.ini` não foi criado. Sem compra, anúncio ou
rede. Hashes em `G9_5_HASHES.sha256`. Sem commit/push.
