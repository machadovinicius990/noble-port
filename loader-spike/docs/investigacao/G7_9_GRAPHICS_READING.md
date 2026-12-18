# G7.9 — Leitura das opções gráficas (parcial)

2026-12-01. Só leitura e medição; nada corrigido. **Entregue para revisão, sem aceite. Trabalho interrompido pelo usuário: o que não foi feito está na seção 10.**

**[C]** comprovado · **[I]** inferido · **[ND]** não determinado.

## Conclusão

1. **Sombras e névoa no High (`real`) têm correção viável.** Copiar a profundidade antes da luz as restaura, por cerca de **0,1 ms de GPU**. [C]
2. **Riscos brancos na chuva: causa achada.** A chuva soma 0,35 ao brilho das superfícies e dispara o reflexo forte do céu. [C] É valor do próprio jogo; se o telefone mostra igual é [ND].
3. **Defeito novo:** mudar RESOLUTION em Low e voltar a High na mesma sessão estraga os materiais. [C]
4. **`zero` só oferece SHADOWS Off**, com ou sem a trava da G7.7. Sombras exigem `real`. [C]
5. **Desempenho não é obstáculo nesta máquina:** todas as janelas de 10 s deram 59,7–60,1 fps. [C]
6. **O critério de aceite não foi todo cumprido:** LEVEL DETAIL e BATTERY SAVER não foram testados ao vivo, e não tentei reproduzir o travamento ao sair.

## Como foi medido

Cópias do perfil, missão 1, entrada por roteiro, builds de diagnóstico só em `logs/g79/`. Hora e clima fixados na memória. "Cópia" = cópia de profundidade. "FWDZ" = desfaz a conversão repetida de profundidade no Low (G7.8). Tudo sem a trava de SHADOWS, salvo a build entregue.

## 1. Matriz de combinações

A troca usou as funções do jogo (`setCurrentChoiceByIndex` e `applyOptions`), não cliques. As mensagens do menu vêm da G7.8.

Amostra: cada valor de LIGHTING, RESOLUTION, SHADOWS e SOFT SHADOWS ao menos uma vez (as execuções de 15 células cobrem todos). **LEVEL DETAIL ficou fora.**

| Execução | Modo e cena | Células | Imagem | Falhas de shader |
|---|---|---|---|---|
| M1 | `real`, batalha, cópia + FWDZ | 15 | 14 corretas; a última (volta a High) sem névoa e sombra | 0 |
| M2 | `real`, mapa, cópia + FWDZ | 9 | 8 sem defeito visto; última mais escura e contrastada | 0 |
| M3 | `real`, menu, cópia + FWDZ | 9 | 8 sem defeito visto; última mais contrastada | 0 |
| M4 | `zero`, batalha, High permitido | 15 | High azulado e escuro; Low limpo; última com herói branco-azulado | 0 |
| M5 | `zero`, mapa | 9 | sem diferença grosseira vista | 0 |
| M6 | `zero`, menu | 9 | rodou; **não revisada** | não conferido |
| M7 | `real`, batalha, sem cópia/FWDZ | 9 | High sem névoa e sombra; Low escurece; última com chão contrastado | não conferido |
| M8 | `real`, batalha, cópia corrigida | 7 | todas corretas, com ida e volta High/Low | não conferido |
| M9 | `real`, mapa, cópia corrigida | 3 | rodou; **não revisada** | não conferido |
| M10 | `zero`, batalha, sem cópia | 5 | defeito novo (2.6) reproduzido | não conferido |
| M11 | `real`, batalha, sem cópia | 6 | ida e volta sem mudar RESOLUTION em Low: materiais normais | não conferido |

**Erro meu em M1–M4:** a primeira cópia de profundidade guardava objetos de um contexto gráfico já destruído. Por isso a última célula de M1–M3 não prova, sozinha, defeito do jogo. M10 repetiu o defeito de M4 sem a cópia, e M7 mostrou o chão contrastado sem a cópia.

| Opção | `real` sem trava | `zero` sem trava |
|---|---|---|
| LIGHTING Low/High | aceita | aceita; `lightingSystem` continua 0 |
| RESOLUTION Low/Med/High | aceita | aceita |
| SHADOWS Off/Low/Med/High/Ultra | aceita todos | só existe Off; os outros são ignorados |
| SOFT SHADOWS Off/On | aceita | aceita |
| LEVEL DETAIL | não testado | não testado |

Com a trava da G7.7, SHADOWS mostra a mensagem de gráficos não suportados (G7.8).

## 2. Defeitos conhecidos

### 2.1 Riscos brancos na chuva com `real` — causa [C]
- O jogo sorteia um de 5 climas por hora do dia. O clima 4 é chuva e mostrou os riscos nas quatro horas (`CLIMAS.png`).
- Na chuva, `Game::setUpEnvironment` grava o brilho das superfícies como ×1,5 **+ 0,35**. Experimento (`CHUVA-2.png`):

| Brilho na chuva | Riscos |
|---|---|
| ×1,5 + 0,35 (original, R1) | sim |
| ×1 + 0 (R2) | não |
| ×1,5 + 0 (R3) | não |
| ×1 + 0,35 (R4) | sim |

- O termo `reflectionHigh` do shader mostra o mesmo desenho (R5). Ele só age onde o céu refletido passa de um limiar, e depende do ângulo.
- Nem a cópia de profundidade nem `reflections = Low` os removem. [C] Não faltam mipmaps no chão. [C]
- **[ND]:** se é o "chão molhado" original. O mapa de reflexo não foi conferido nível a nível.

### 2.2 Borrado ao voltar só LIGHTING para High após RESOLUTION Low — [C]
O evento de resolução (0x1b) só sai se RESOLUTION mudou (0xe73aea). Sem ele, a janela fica em 640×360 e a escala 0,5 é aplicada de novo (320×180). Código e log da G7.7.

### 2.3 Objetos com brilho estranho no High → Low ao vivo (`real`) — [C] no código
`getLevelLight`, `getUnitLight` e `getArmyBannerLight` só criam luzes pontuais se a luz era High na criação. Elas sobram ao ir para Low; quem nasce em Low fica sem elas.

### 2.4 Recarga de 2 a 6 s ao mudar RESOLUTION — [C]
`_onChangeResolution` recria o contexto gráfico e recarrega todas as texturas; o ASTC é descomprimido na CPU.

### 2.5 Travamento ao sair com o menu aberto — [ND]
Visto uma vez, na G7.8: no fechamento, `GamePlayer::save` → `Object::getSaveString` (+0x150) lê um ponteiro inválido. **Bloqueio:** a tentativa de reproduzir não foi feita. A build de diagnóstico já registra o nome da propriedade.

### 2.6 Novo: RESOLUTION em Low e depois High — efeito [C], causa [I]
- `zero` (M4, M10): herói branco-azulado. `real` (M7): chão contrastado demais.
- Sem mudar RESOLUTION em Low, a volta é normal (M8, M11).
- Hipótese: os mapas de relevo e brilho, descarregados em Low, voltam errados depois que o contexto é recriado.

### 2.7 Sombras (causas da G7.8) — [C]
- High: a profundidade é lida enquanto está em uso e o ANGLE devolve 0. A cópia corrige.
- Low: a posição na sombra é convertida duas vezes e tudo fica em sombra. FWDZ corrige.

## 3. Opções pedidas

- **SOFT SHADOWS On com a cópia:** aceita em `real`, sem erro e **sem efeito visível** acima do ruído. Causa [ND].
- **LEVEL DETAIL:** só código [C]. Off remove a vegetação solta; Low usa metade; Normal, toda. Imagem e FPS não medidos.
- **BATTERY SAVER:** só código [C]. On guarda os valores, põe 30 fps (desfaz os 60), LEVEL DETAIL 0, gráficos no mínimo e desliga a profundidade de campo. Off restaura. Ao vivo não testado.

## 4. Opções ocultas

Lidas em `IGraphics::applyOptions` e gravadas em `bootup_graphics_prefs.dat`. Efeito visto em `real`, High, com cópia (W1, `OCULTAS-1.png`, `OCULTAS-2.png`).

| Opção | Valores (padrão) | Efeito |
|---|---|---|
| `reflections` | Off/Low/High (High) | **Off congela o jogo: o shader não compila** [C]. Low ≈ High no seco |
| `ambient_occlusion` | Off/On (On) | Off clareia: média 118,8 → 122,4 |
| `shadowmap_proj` | 0/1 (1) | sem efeito visível |
| `shadowmap_cascaded` | 0–3 (0) | 1 e 3: listras finas no metal; 2 não foi vista de perto |
| `shadowmap_blur1` | Off/On (On) | sem efeito visível |
| `shadowmap_blur2` | Off/On (Off) | sem efeito visível |

Nos riscos da chuva, só `reflections = Low` foi testado, e não os remove. O escurecimento em Low tem outra causa (2.7). SHADOWS Low também mostra listras; Ultra saiu limpo.

## 5. Desempenho

PresentMon, 10 s, batalha, dia, 1280×720, RX 580. O clock da GPU muda com carga baixa.

| Caso | FPS | Maior intervalo | GPU média | p95 | Ciclos do jogo |
|---|---|---|---|---|---|
| **Pior:** `real`, High, RES High, Ultra, SOFT On, com cópia | 60,05 | 17,8 ms | 2,89 ms | 3,06 | 28,9 M |
| Pior, sem cópia | 60,02 | 20,2 ms | 2,80 ms | 2,94 | 28,7 M |
| Pior, RES Med, com cópia | 59,99 | 17,8 ms | 2,53 ms | 2,61 | 28,8 M |
| Pior, RES Low, com cópia | 60,02 | 19,3 ms | 2,05 ms | 2,12 | 28,7 M |
| Padrão do perfil, com cópia | 59,99 | 19,5 ms | 2,37 ms | 2,50 | 28,8 M |
| Padrão do perfil, sem cópia | 59,99 | 20,2 ms | 2,28 ms | 2,38 | 28,8 M |
| SHADOWS e SOFT Off, com cópia | 60,01 | 23,7 ms | 2,25 ms | 2,33 | 22,0 M |
| SHADOWS e SOFT Off, sem cópia | 60,01 | 18,4 ms | 2,22 ms | 2,40 | 21,7 M |
| `real`, Low, FWDZ, SHADOWS Off | 60,02 | 17,5 ms | 1,17 ms | 1,26 | 21,7 M |
| `real`, Low, FWDZ, SHADOWS Med | 60,00 | 18,1 ms | 1,32 ms | 1,74 | 25,5 M |
| `real`, Low, FWDZ, SHADOWS Ultra | 60,01 | 17,8 ms | 2,06 ms | 2,22 | 25,4 M |
| `zero`, High | 59,74 | 79,8 ms | 1,35 ms | 1,45 | 22,0 M |
| **Melhor:** `zero`, Low, RES Low, sombras Off | 60,04 | 25,1 ms | 0,83 ms | 0,95 | 18,8 M |
| Entregue (`g77loader`), `zero` | 60,07 | 18,3 ms | 1,23 ms | 1,34 | 19,9 M |
| Entregue (`g77loader`), `real` | 60,01 | 19,8 ms | 1,76 ms | 1,87 | 21,5 M |

- **Cópia:** +0,09 ms de GPU no padrão e no pior caso, +0,03 ms sem sombras; CPU sem diferença mensurável.
- Duas outras janelas do pior caso (2,02 ms sem; 1,80 ms com) variaram muito entre média e p95 e não entram na conta.
- O "melhor" não inclui LEVEL DETAIL Off.

## 6. Padrão de `device_memory`

| Build entregue, batalha | `zero` | `real` |
|---|---|---|
| Memória privada | 995 MB | 1.490 MB |
| Memória de vídeo | 556 MB | 1.013 MB |
| GPU média | 1,23 ms | 1,76 ms |
| Sombras | impossíveis | possíveis, com a cópia |

Em `real` restam: sombras e névoa do High (sem a cópia), riscos na chuva, 2.2, 2.3 e 2.6. `zero` força LIGHTING Low; na G7.7, `real` voltou sozinho ao High do perfil. Alternância nova e batalha de 5 min não foram feitas. **Recomendação:** `real` só deve virar padrão depois da cópia e de uma batalha longa.

## 7. Precisa reiniciar?

| Mudança | Ao vivo |
|---|---|
| SHADOWS (`real`) | funciona, com a cópia |
| SOFT SHADOWS | aplica; sem efeito visível |
| RESOLUTION em High | funciona |
| RESOLUTION em Low | funciona; recarrega 2–6 s |
| LIGHTING High → Low | **reiniciar** (2.3) |
| LIGHTING Low → High | funciona se RESOLUTION não mudou; luzes pontuais podem faltar (2.3) |
| RESOLUTION em Low, depois High | **reiniciar** (2.6; se só LIGHTING muda, também 2.2) |
| LEVEL DETAIL, BATTERY SAVER | não testado |

A comparação com "após reiniciar" não foi feita para cada opção.

## 8. Fidelidade ao telefone

[ND]. Não há captura do aparelho em cena equivalente. A foto de 2026-10-27 18.42 mostra Iluminação e Resolução BAIXO, Sombras e Nível de detalhes DESLIGADO, 60 QPS. Duas capturas de 2026-10-26 (22.41.14 (3) e 22.47.30) mostram névoa distante, em outra cena.

## 9. Prioridades (nada implementado)

| # | Correção | Risco | Esforço |
|---|---|---|---|
| 1 | Cópia de profundidade no High, refeita quando o contexto é recriado | baixo | pequeno |
| 2 | Desfazer a conversão repetida no Low | médio | pequeno |
| 3 | Tirar a trava de SHADOWS em `real`, após 1 e 2 | médio | pequeno |
| 4 | Enviar o evento de resolução ao mudar LIGHTING (2.2) | médio | pequeno |
| 5 | Materiais após RESOLUTION em Low (2.6); investigar antes | alto | médio |
| 6 | Luzes pontuais (2.3) | médio | médio |
| 7 | SOFT SHADOWS sem efeito; investigar antes | [ND] | médio |
| 8 | Riscos na chuva: **decidir primeiro** com imagem do telefone | alto para a fidelidade | pequeno |
| 9 | `real` como padrão, após 1–3 e batalha longa | médio | pequeno |

## 10. Não testado

LEVEL DETAIL (imagem, FPS e matriz); BATTERY SAVER ao vivo; batalha de 5 min; alternância `zero`/`real`; travamento ao sair; clique no menu em cada valor; revisão de M6 e M9; falhas de shader de M6–M11; traço R6; chuva em `zero` (R7) e sem ganchos (R8); causa de 2.6 e de SOFT SHADOWS; mouse e teclado físicos; Skirmish e Survival.

## 11. Integridade

- Última conferência, depois do último jogo fechado: hashes **iguais** aos do início, `data.fm` (`e25e4b51…`) incluído (`logs/g79/hashes-before.sha256` e `hashes-partial.sha256`).
- **`G7_9_HASHES.sha256` não foi gerado:** o trabalho foi parado.
- Só cópias do perfil. Roteiros sem compra, anúncio (NO THANKS) ou tiro; a busca por chamadas de compra nos logs não achou nada. AP e ouro não foram comparados um a um.
- Descartados: A-3 a A-9 (um roteiro meu continuou após o fim da execução A); V1–V6 (sem chuva); `G79_RAIN` e `G79_SKY` não controlam a chuva.
- A fila da chuva foi interrompida em R6; fechei essa janela pelo comando `quit`. Na execução A, outras janelas tomaram o foco.
- Usadas: desmontagem (llvm-objdump), PresentMon, leitura de memória, ganchos GL próprios, PowerShell e Python. Não usadas: Ghidra, REA e RenderDoc (não foram necessários) e Universal Modder (proibido pelas regras do projeto).
- Builds g66/g67 não usadas. Sem commit, push ou upload.
