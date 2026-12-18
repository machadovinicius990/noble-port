# G7.6 — Auditoria de gráficos e opções gráficas nativas

2026-12-01. Somente investigação; entregue para revisão, **sem aceite**. Nenhum código, build do carregador ou perfil real foi alterado.

## Conclusão

1. **O menu gráfico já existe no jogo.** OPTIONS > APP tem LIGHTING, RESOLUTION, SHADOWS, SOFT SHADOWS e LEVEL DETAIL, e aplica ao sair da tela, sem reiniciar. A G7.7 pode usar esse menu em vez de criar outro.
2. **A `g73loader` (RAM 0) tem defeito de imagem com LIGHTING HIGH**, que é o valor atual: árvores com manchas azuis e roxas e faces pretas e vermelhas em construções. Em LIGHTING LOW esses defeitos somem.
3. **A `g73loader-ram` (RAM real) não mostra esse defeito** e usa a luz deferred. Mas tem quatro problemas próprios (seção 3).
4. **As sombras não aparecem em nenhum nível** com a luz deferred, embora o jogo grave `shadows_mode|2`.
5. **0 erros de shader, programa, ASTC e GL/FBO nas duas builds.** Os problemas da seção 3 não geram erro de GL: são de imagem.
6. **60 fps nas duas.** Na variante com RAM: 59,98 fps e GPU em 2,6 ms por quadro.

**Recomendação:** não adotar a variante `-ram` ainda. Enquanto isso, LIGHTING LOW na `g73loader` remove o defeito das árvores e construções (há perda do realce dos materiais).

Marcas: **[C]** lido no código, no log ou na imagem; **[I]** inferência; **[ND]** não determinado.

## 1. Opções gráficas do motor

Endereços do ELF x86-64 (`51ab41be…`), por `llvm-objdump`/`llvm-nm`. Lista de símbolos: `logs/g76/symbols-graphics.txt`. "prefs" é `bootup_graphics_prefs.dat`; "perfil" é `data.fm`.

### 1.1 No menu do jogo (valores vistos na tela)

| Linha do menu | Opção interna | Valores | Onde é lida | Onde é salva | Depende de |
|---|---|---|---|---|---|
| LIGHTING | `lighting` | Low / High | `IGraphics::applyOptions` (0xe72660). High carrega normal maps e, se possível, liga a deferred | prefs + perfil (`Profile::graphicsOptions`) | normal maps: não. Deferred (0xe77490): RAM ≥ 600, GLES ≥ 3.0, potência da GPU, sem texturas ETC alfa |
| RESOLUTION | `resolution` | Low / Med / High | `applyOptions` → `setResolutionScale` (0xe6a800). Escala 0,5 / 0,75 / 1,0 da janela | idem | só age com a deferred ligada |
| SHADOWS | `n_shadows` → `shadows_mode`, `shadowmap_resolution` | Off / Low / Med / High / Ultra (mapa até 2048) | `applyOptions`; `RenderPassShadowMap` | idem | RAM > 300 e textura de profundidade; com RAM 0 fica em Off |
| SOFT SHADOWS | `ssao` | Off / On | `applyOptions` (passo deferred) | idem | só age com a deferred [I] |
| LEVEL DETAIL | `groundPropLevel` | Off / Low / Normal | `Game3DEnvironment::updateGroundProps` | perfil | não |
| BATTERY SAVER | `batterySaverOption` | Off / On | `OptionsList::optionChanged` (0x105a210): 30 fps, LEVEL DETAIL 0, gráficos no mínimo, sem profundidade de campo | perfil | não |

O clique só muda a tela. O CONTINUE aplica e grava o arquivo [C].

### 1.2 Existem, mas escondidas ou sem efeito

| Opção | Valores | Lida em | Salva em | Situação |
|---|---|---|---|---|
| `shadowmap_proj`, `_cascaded`, `_blur1`, `_blur2` | 0/1; 0–3; 0/1; 0/1 | `applyOptions` | prefs | escondidas. A build com RAM grava `blur1` = 1 |
| `reflections` | Off / Low / High | `applyOptions` | prefs | escondida; valor 2 |
| `ambient_occlusion` | Off / On | `applyOptions` | prefs | escondida; valor 1 |
| `highFpsSetting` | 30 / 60 | `Player::load` | perfil | sem linha no menu; o carregador força 60 |
| `fullscreen` | Off / On | `applyOptions` | prefs | `changeFullScreenMode` é vazia |
| `OPTION_FPS` | — | `applyOptions` | — | vazia |
| `graphicsQuality` | Low / High | `Profile::updateGraphicsQuality` | perfil | muda `lighting`; não aparece |
| `effectsQuality` | [ND] | luzes de explosão, fogo e tiro; poeira | perfil | sem linha vista no menu |
| `model_quality` | [ND] | nenhuma referência a `OPTION_MODEL_QUALITY` encontrada | — | sem efeito encontrado |
| `shadowQuality` | — | `updateShadowQuality`, vazia (G7.1) | perfil | sem efeito |

### 1.3 Recursos do motor sem opção

| Recurso | O que o código tem | Depende de |
|---|---|---|
| MSAA | `RenderPassForwardLighting::enableAntiAlias` (0xe692e0), só na luz simples; a deferred herda função vazia. Sem chamada direta; chamada por vtable [ND] | GLES ≥ 3.0 |
| Bloom | `enableBloom` nos dois passos; chamador [ND] | [ND] |
| Profundidade de campo | `enableDepthOfField`; chamada direta só em `OptionsList::optionChanged` (economia de bateria) | deferred |
| LOD | `Fmb2Model::convertToLod`, `Model::setModelQuality`: sem chamada direta encontrada | [ND] |
| Partículas | `ParticleSystem::MAX_PARTICLES`; `construct` lê RAM e `_onInitStaticGpuResources` lê a GPU | RAM e GPU |
| Efeitos novos, fumaça | `Game::useNewEffects`, `TopLayerCW::updateSmoke` | potência da GPU |
| Escala da interface | `Global::resolutionScaleX/Y` | tamanho da tela |
| VSync | não há: a biblioteca não importa `eglSwapInterval` | — |
| Tamanho da janela | fora do jogo: `--size LxA` do carregador | — |

## 2. Comparação das duas builds

### 2.1 Pares na mesma cena (esquerda `g73loader`, direita `g73loader-ram`)

| Cena | Arquivo | Mesma cena? | O que se vê |
|---|---|---|---|
| Menu principal | `PAIR-1-menu.png` | sim | RAM 0: névoa lavada, manchas coloridas. RAM real: limpo, contraste e distância nítidos |
| Mapa estratégico | `PAIR-2-estrategico.png` | sim: RAM 0 abriu a missão salva na cópia da RAM real | RAM 0 mais escura (70 contra 94 de brilho médio) |
| Batalha, chuva | `PAIR-3-batalha-chuva.png` | mesmo mapa e câmera; a vegetação muda | RAM 0: árvore com manchas. RAM real: riscos brancos no chão |
| Batalha, dia | `PAIR-4-batalha-dia.png` | mesmo mapa e câmera; nuvens e vegetação mudam | RAM real mais clara e colorida |
| Menu de opções | `PAIR-5-opcoes.png` | sim | SHADOWS: Off contra High |

Mais pares: 6 e 7 (LIGHTING High contra Low com RAM 0), 8 (sombras Off contra Ultra), 9 (LIGHTING High contra Low com RAM real), 10 (defeito da tela) e 11 (RESOLUTION High contra Low). Diferenças numéricas: `logs/g76/diff.txt`.

Os pares 3 e 4 usam a missão 1, porque o mapa dela é fixo. O clima é sorteado; repeti até coincidir.

### 2.2 Erros

| | `g73loader` | `g73loader-ram` |
|---|---|---|
| Execuções | A, C, E, F, K | B, D, G, H, I, J |
| Shaders com falha / compilados (soma) | 0 / 1.488 | 0 / 2.230 |
| Programas com falha / ligados | 0 / 744 | 0 / 1.115 |
| Falhas ASTC / texturas | 0 / 11.969 | 0 / 15.152 |
| Erros GL e de FBO (KHR_debug) | 0 (execução K, 3.782 quadros) | 0 (H e I, 14.626 quadros) |
| Erros nas saídas do ANGLE | 0 | 0 |

- **Como o GL foi medido:** o carregador não chama `glGetError`. Usei um proxy de `libEGL` só de diagnóstico (`logs/g76/gldiag/egl_proxy.c`, via `--angle-dir`) que liga o `KHR_debug` do mesmo ANGLE. Um erro proposital (`0xDEAD`) provou que ele registra nas execuções I e K; a H, sem esse controle, foi a primeira.
- Cobertura: menu, missão 1, e na I também as trocas de sombra, luz e resolução. O mapa estratégico **não** foi rodado com o proxy.
- **0 erros não significa imagem correta** (seção 3).

### 2.3 FPS (PresentMon 2.6.0, uma janela de 10 s por execução, batalha)

| Build | Execução | FPS | Maior intervalo | GPU média | Ciclos por quadro | Jogo ÷ real |
|---|---|---|---|---|---|---|
| **`-ram`** | D, missão 2, com combate | **59,98** | 19,1 ms | 2,63 ms | 47,2 M | 1,001 |
| `-ram` | G, missão 1 | 59,36 | 81,5 ms | 2,22 ms | 28,9 M | 0,998 |
| `g73loader` | E, missão 2, outro cenário | 59,49 | 98,4 ms | 1,72 ms | 32,9 M | 0,998 |
| `g73loader` | F, missão 1 | 59,92 | 46,8 ms | 1,17 ms | 21,8 M | 1,000 |

O jogo limita a 60, então a comparação útil é o custo: na missão 1, a variante usa cerca de 1,9x a GPU e 1,3x a CPU. Os intervalos longos (47–98 ms) aparecem nas duas builds; a causa é [ND]. Janelas sem o proxy.

### 2.4 Estado lido da memória

| | `g73loader` | `g73loader-ram` |
|---|---|---|
| `ram` | 0 | 16273 |
| potência da GPU em execução | 999 | 999 |
| `lightingSystem` | 0 | 1 com LIGHTING High, 0 com Low |
| `shadows_mode` gravado | 0 | 2 |

- Corrige a tabela da G7.3: a potência em execução é 999 **nas duas**; o 1 era só o valor inicial.
- Abrir na `g73loader` um perfil que passou pela `-ram` **regrava** `shadows_mode` para 0. As builds sobrescrevem as preferências uma da outra.

## 3. Defeitos encontrados

| # | Defeito | Build | Evidência | Causa |
|---|---|---|---|---|
| G1 | LIGHTING High com luz simples: manchas coloridas, faces pretas e vermelhas, mochila azulada | `g73loader` | pares 1, 3, 4, 6, 7; some em Low | normal maps na luz simples [I]; mecanismo [ND] |
| G2 | SHADOWS sem efeito visível com a deferred. Mapa estratégico, High contra Off: 0,1% dos pontos diferentes, igual a uma repetição sem mudança. Batalha: nenhuma sombra no chão em Off, High e Ultra | `-ram` | `B-st-base`, `B-st-shadowoff`, par 8 | [ND]. `Game::setUpEnvironment` pede sombra à luz |
| G3 | LIGHTING Low com SHADOWS ligada: a área próxima inteira escurece | `-ram` | par 9 (Ultra); `B-st-lightlow` (High) | parece tudo em sombra [I] |
| G4 | RESOLUTION e LIGHTING High→Low no **mesmo** CONTINUE: a imagem encolhe para 75% ou 50% da janela, no canto. Religar LIGHTING não corrige. Reiniciar corrige | `-ram` | `D-bt-lightlow`, `D-bt-detailnormal`, par 10; `J-hub-restart-low` | troca de escala seguida do descarte do passo deferred [I] |
| G5 | Riscos brancos horizontais no chão molhado, em RESOLUTION Med e High | `-ram` | par 3, `I-a-high`, `I-d-high` | [ND]; não sei se o original faz igual |

- G4 ocorreu nas 2 vezes em que mudei as duas juntas. Mudar uma de cada vez (execução I) não o provocou.
- `I-shoff.png` está muito clara. Parece um relâmpago da tempestade [I]; não a usei para comparar sombras.
- SOFT SHADOWS On: sem mudança que eu conseguisse distinguir (`G-soft-on`).
- Não há captura do celular na mesma cena. "Correto" aqui quer dizer sem defeito visível, não fiel ao aparelho.

## 4. Proposta para a G7.7

**Ideia:** manter o menu nativo, corrigir o que está quebrado e pôr no `.ini` só o que o jogo não oferece.

### 4.1 Menu do jogo

| Opção | Expor? | Quando aplica |
|---|---|---|
| LIGHTING | sim, com a proteção do G4 | ao vivo (CONTINUE) [C] |
| RESOLUTION | sim, com RAM real; com RAM 0 não faz nada | ao vivo [C] |
| LEVEL DETAIL | sim | aceito ao vivo; efeito visual [ND], a captura veio depois do G4 |
| BATTERY SAVER | com aviso: desfaz os 60 fps e reduz o resto | ao vivo no código; não testado |
| SHADOWS | **não ainda**: travar em Off até resolver G2 e G3 | a gravação é ao vivo [C] |
| SOFT SHADOWS | **não ainda**: sem efeito visto e nome enganoso | a gravação é ao vivo [C] |

### 4.2 Arquivo `.ini` do carregador (nova seção `[graphics]`)

| Chave | Valores | Reinício? | Observação |
|---|---|---|---|
| `device_memory` | `zero` / `real` | **sim** | une as duas builds em uma; padrão `zero` |
| `fps` | 30 / 60 | **sim** | hoje fixo em 60 |
| `window_size` | LxA | **sim** | já existe como `--size` |

Não expor: tela cheia do jogo, `OPTION_FPS`, `shadowQuality`, `model_quality` (vazias ou sem efeito encontrado); `shadowmap_*`, reflexos e oclusão (não testadas); MSAA, bloom e VSync (sem caminho pronto).

### 4.3 Ordem sugerida
1. Proteger o G4: aplicar LIGHTING e RESOLUTION em separado.
2. Investigar G2 e G3 juntos; sem isso, SHADOWS fica em Off.
3. Investigar G5 e, se possível, comparar com o celular na chuva.
4. Só então decidir se `real` vira o padrão. Até lá, com `zero`, usar LIGHTING Low como padrão (G1).

**Decisões do usuário:** (a) corrigir G2–G5 antes do menu, ou entregar o menu sem sombras; (b) LIGHTING Low como padrão provisório; (c) as três chaves do `.ini`.

## 5. Não testado
- Mouse e teclado físicos, telas maiores, sessão longa, recarga do contexto.
- Skirmish e Survival na mesma cena; efeito de explosões e tiros; nível Off/Normal de detalhe em batalha nova.
- As opções escondidas da seção 1.2.

## 6. Integridade
- `hashes-before.sha256` e `hashes-after.sha256` **iguais**: `data.fm` `e25e4b517a14eee47d0753c819329b9f246d6e54b0fe9938e124cc50c25d36ef`, preferências, `controls.ini`, `src/*`, `build.sh`, as duas builds, a biblioteca, os dois APKs e AGENTS.md.
- 11 execuções, todas em cópias (`logs/g76/run-copy-*`), todas com saída 0. 0 tiros (pente 27/27), AP 22 e HE 80. Anúncio recusado com NO THANKS; loja não aberta; 0 chamadas de compra ou de exibir anúncio. As consultas que o jogo já fazia ao abrir (`requestProducts`, `networkRequest`) seguem sem resposta.
- **Só nas cópias:** na cópia A o jogo creditou a recompensa do QG (prata 751→916, ouro 10→20) durante a navegação; a missão 6 foi iniciada em A e B, e as missões 1 e 2 foram reabertas. Nada foi gasto.
- Uma tentativa de rolar a lista falhou e o clique caiu na área da linha GOOGLE PLAY. O log não mostra chamada de login.
- Copiei ANGLE e `d3dcompiler` do Steam para `logs/g76/gldiag/angle` durante o diagnóstico e apaguei depois; ficou o proxy compilado. É a única coisa compilada, e não faz parte do carregador.
- `g67loader.exe` e `build/g66loader.exe` não usados. Sem commit, push ou upload.
- Roteiros: `launch.sh`, `step.sh`, `seq1.sh`, `mission1.sh`, `opt*.sh`, `fps.sh`, `an.py`, `diff.py`, `pairs.py`. Hashes das evidências: `G7_6_HASHES.sha256`.
