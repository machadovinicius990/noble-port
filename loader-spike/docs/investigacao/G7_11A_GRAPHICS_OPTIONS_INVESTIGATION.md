# G7.11-A — Investigação das opções gráficas (documentos + Ghidra)

2026-12-01. Somente leitura; nada corrigido, jogo não aberto. **Entregue para revisão, sem aceite.**

**[C]** lido no código, log, documento ou imagem · **[I]** inferência · **[ND]** não determinado. Endereços do ELF x86-64 (`51ab41be…`); no Ghidra, some 0x100000.

## Conclusão

1. **Corrijo um erro meu do plano anterior:** `+0x3a4` não é "janela redimensionada", é **mudança de orientação do aparelho**. [C]
2. **Chamar `handleOsCommand` não liga a marca no PC como ele está.** O comando certo (8) depende da orientação informada pelo Java, e o carregador responde 0. [C, com a condição da seção 2]
3. **O caminho de "só superfície" existe e mantém o contexto.** Não libera nem restaura texturas e modelos. [C] Funcionar no PC: [ND].
4. **Segundo erro corrigido (G7.10 e planos):** quem recria o contexto **não escuta o 0x1b**. Escuta o **evento 4 de `IGraphics`**, enviado logo depois dele. Disparar só o 0x1b não chamaria `_onChangeResolution`. [C]
5. **Borrado:** o caminho o resolveria, mas só se for chamado ao trocar LIGHTING, o que hoje não acontece. [I, base no código] **Materiais:** evita o gatilho da troca de RESOLUTION, não o defeito. [I]
6. **Há um segundo caminho de "só superfície", mais simples:** `+0x377`, consultado a cada quadro. [C]
7. `host/docs` **não trata** das opções gráficas do jogo no carregador: descreve o host próprio. [C] O que serve está em `host/tests`.

Perguntas 1 a 4 respondidas com [C]. A 5 e a 6 também, com partes [I] e [ND].

## 1. Relatórios em `host/docs`

Busca por `applyOptions`, `lightingSystem`, `deferred`, `setResolutionScale`, `_onChangeResolution`, `handleOsCommand` e `AndroidOSPlugin` na pasta: só `PHASE67_FACTORY_REPORT.md` casou, pelo campo `deferredState` da máquina de estados, sem relação com gráficos. **Nenhum relatório de `host/docs` trata dessas funções.** [C] Busca por termos, não leitura integral dos quase 100 arquivos; li cabeçalhos e trechos de gráficos. Critério de "gráfico": textura, material, malha, luz, câmera ou desenho.

| Relatório | Já investigado [C] | Aberto [C] |
|---|---|---|
| `ARCHITECTURE` | Host genérico em OpenGL desktop, shaders próprios | Não é o renderizador original |
| `PHASE2B_CAMERA_MINIMAL` | Câmera livre mínima; aceite geral | Critérios individuais não confirmados |
| `PHASE3_ASSET_LOADER` | Um PNG como placa 2D, shader próprio | Sem FMB2, KTX ou shader original |
| `PHASE4_MODEL_LOADER`, `_INVESTIGATION`, `_ALTERNATIVE_MODEL` | Leitura limitada de `bunker2` e `detail_brick_stone`; KTX/ASTC identificado | Layout completo, canais e shader de cada mapa |
| `PHASE4_BRICK_STONE_VALIDATION`, `_MODEL_LOADER_IMPLEMENTATION` | Buffers, normais e dois UVs validados; carregador de um modelo | Semântica de campos; aceite visual |
| `PHASE45_TEXTURE_LOADER`, `PHASE4_STOP` | Textura difusa ASTC descomprimida e enviada | Sem mapa de luz, normal, brilho ou reflexo |
| `PHASE5_SCENE_LOADER` | Três modelos com difusa, só o mip 0 | Sem outros mapas; aceite visual pendente |
| `PHASE63_OPTIMIZATION`, `PHASE64_LOADER` | 13 a 15 modelos texturizados | Trata mais de física e carga |
| `PHASE92_FMB2_FORMAT` | Formato FMB2 e infantaria na batalha | Alguns campos, fechados depois na 10.2b |
| `PHASE94_TEXTURES` | Texturas da infantaria e do inimigo | Normal, brilho, oclusão, especular e reflexo |
| `PHASE102_FLAT_TERRAIN` | Terreno plano de teste | Não é mapa original |
| `PHASE102B_REAL_MAP` | Leitor do `plains`, terreno e mistura de 4 texturas | Atribuição a `FL_PBR` retirada em 12/10 |
| `PHASE102C_MAP_OBJECTS` | 61 malhas e 3 modelos, só a cor | Sem normal, brilho, reflexo, mapa de luz ou céu |
| `PHASE106_HERO_ANIMATION` | Modelo e corrida do herói | Revisão visual do usuário |
| `PHASE130_CONTENT_INVENTORY` | Inventário; 118 céus; propõe a 13.5 (materiais e luz) | Materiais, luz, céu e shaders |
| `PHASE131`, `132`, `133` | Corpos, malhas extras e armas | Materiais completos |
| `PHASE134_MAPS`, `_PLAINS_OPEN`, `_PLAINS_FARM`, `_TOWN` | Primeira tentativa descartada; três pilotos aprovados | Normais, mapa de luz, reflexo, céu e água |

Os demais arquivos da pasta (física, unidades, armas, regras, saves) não tratam de gráficos pelo título e pela busca. Trechos não lidos: [ND].

**Fora de `host/docs`, os que realmente ajudam:**

| Relatório | O que traz [C] | Aberto [C] |
|---|---|---|
| `host/tests/ui-title-f7-2026-10-26/options/OPTIONS_CONTROLS_PLAN.md` | Inventário das opções; o original tem ramo de computador (`formFactor` 2: Tela cheia no lugar de Resolução) | Escolhas de `shadows_mode` e `fps`, fatores de resolução (fechados depois, exceto `fps`) |
| `host/tests/vs1-lot3a…/LOT3A_NATIVE_SHADER_REPORT.md` e `LOT3A_CLOSURE.md` | Cadeia Universal → shader; `_lightingSystem` só muda nas opções | Sistema de luz do aparelho; céu de cada variante |
| `host/tests/ui-title-f7…/graphics/GRAPHICS_RESEARCH_REVIEW.md` | Revisão do que já se sabia de variantes e AO | Estado efetivo das passadas |
| `inspector/NI04`, `NI05`, `NI06` | Fórmulas de luz e mapa de luz | Nenhuma variante reproduz o conjunto |
| `host/tests/strategic-visual-original-deep-2026-11-11/` | Luz, sombra e câmera do mapa estratégico original | Perfil do aparelho |
| `GRAPHICS_DIAGNOSIS`, `SKY_REPORT`, `LIGHT_REPORT`, `G_TEST_REPORT`, `vs1-graphics-audit` | Gráficos do host próprio (só cabeçalho lido aqui) | Não se aplicam ao carregador |

**Dado útil:** o `OPTIONS_CONTROLS_PLAN` já pedia confirmar se as fotos antigas foram feitas com tudo em Baixo e sem sombras. Ele não resolve a troca ao vivo. [C]

## 2. `+0x3a4` no PC

**Quem escreve** [C], busca de `0x3a4(` na faixa do `AndroidOSPlugin` (0xcd0000–0xcf8000):

| Onde | Valor |
|---|---|
| construtor, 0xcd9c12 | 0 |
| `handleOsCommand`, 0xcdae49 | resultado do teste de orientação |
| `resizeWindowIfNecessary`, 0xcdbb82 | 0, depois de usada |

- **`handleOsCommand` começa em 0xcdaa80**; 0xcdae49 é só o ponto da escrita, dentro do **comando 8 (`APP_CMD_CONFIG_CHANGED`)**. O comando 3 (`WINDOW_RESIZED`) apenas escreve no log. [C]
- **É chamado no PC:** sim. Os logs mostram INIT_WINDOW, GAINED_FOCUS, START, RESUME e, no fim, TERM_WINDOW etc. **O comando 8 não aparece em nenhum log** de `logs/` e `logs/g7*/`. [C] O motivo está no carregador: ele chama 11 das entradas do `ANativeActivity` (`f[0]` a `f[7]`, `f[10]`, `f[11]`, `f[12]`) e **não a `f[14]`**, `onConfigurationChanged` (`src/loader.cpp` 933–964). [C]
- **Como o carregador poderia chamar:** `g_cb.f[14](&g_act)`. A biblioteca preenche essa entrada (0xcd1710); a função (0xcd1bc0) lê a configuração e chama `onAppCmd(app, 8)` **na mesma thread**. [C] As três funções `AConfiguration_*` usadas já existem no carregador. [C]
- **Mas isso não liga a marca hoje.** O teste é (orientação atual & permitidas) ≠ 0, ou permitidas = 7 (`ANY`). `getCurrentOrientation()` responde **0** no carregador (log). [C] Com 0, só passaria se "permitidas" fosse 7. O carregador informa 6 (paisagem) no início; o valor guardado em execução é [ND]. Resultado provável: marca 0. [I]
- **E mais um obstáculo:** `resizeWindowIfNecessary`, com orientação 0, exige janela **mais alta que larga**. Numa janela larga ela só escreve "pending resize" e **não age**; a marca continuaria em 1. [C]
- Para esse caminho funcionar, o carregador teria de responder 2 ou 4 em `getCurrentOrientation` (esquerda 4, direita 2). [C os valores; I o efeito] Há ainda espera de 0,05 s e um aviso ao controlador de orientação.

**Como ligar sem `handleOsCommand`:** escrever o byte na memória e chamar `_onChangeResolution`, com a marca de volta a 0 em seguida. O ponto mais limpo é o GOT 0x16e0ca8, que guarda o endereço de `_onChangeResolution` e é lido quando o jogo registra o ouvinte (0xcda265). [C o endereço; I o uso]

**Thread:** no PC, jogo e desenho são uma thread só (`gameThreadAndRenderThread`). No M7, `applyOptions` e a nova superfície saem da mesma (t11972). [C] Já `f[14]` seria chamada pela thread da interface; a marca passaria de uma thread a outra. [C]

## 3. Caminho de "só superfície" por `+0x3a4`

| Passo, com a marca em 1 | Endereço | Rótulo |
|---|---|---|
| Não sai cedo quando a escala é igual | 0xcda43f, 0xcda46f | [C] |
| Passa `false` a `_terminateContextDisplayAndSurface` | 0xcda4ba–0xcda4cd | [C] |
| Não chama `freeGpuResources` nem `eglDestroyContext`; desliga o contexto atual e destrói a superfície; `+0x348` (contexto) fica, `+0x340` zera | 0xcda710–0xcda7c7 | [C] |
| `_createGraphicsContextDisplayAndSurface` só cria contexto se `+0x348` = 0 | 0xcda395 | [C] |
| `_queryGraphicsCapabilities` (que tem `eglTerminate`) só roda uma vez | 0xcdb5a0 | [C] |
| Nova superfície com a escala `+0x3a0` | 0xcdb8b0 | [C] |
| `_restoreGraphics(false)` não chama `restoreGpuResources` | 0xcda870 | [C] |
| Se o tamanho mudou, atualiza métricas, os alvos do passo de luz (slot 0xb8), avisa os objetos (slot 0x4e8) e manda 0x1a | 0xe885b0, 0xe881c0 | [C] |

- **Contexto mantido, sem recarga de texturas e modelos nesse caminho: [C] no código.** O que cada ouvinte de 0x1a e cada objeto faz (telas, leiaute) não segui: [ND].
- **No ANGLE:** destruir e recriar a superfície da mesma janela com o contexto vivo é [ND]. É o mesmo tipo de operação que o Android faz ao perder a janela (`+0x377`, abaixo). [C]

**Segundo caminho, `+0x377`** [C]:
- `TERM_WINDOW` o põe em 1. `createGraphicsSurfaceIfNecessary` (0xcda5c0), chamada a cada volta do laço (slot 0xa0, 0xcc6696), vê a marca, destrói **só a superfície**, cria outra e chama `_restoreGraphics(false)`.
- Usa a escala já guardada em `+0x3a0`; não consulta orientação. Exige `+0x374`, `+0x375` e `+0x376` = 1, que o PC tem depois do início (só mudam no fechamento).
- O carregador escreveria `+0x3a0` (escala nova) e `+0x377` = 1. **Vantagem:** ocorre no ponto do laço em que o jogo já espera trocar a superfície. [I] **Limite:** se `+0x3a0` ainda estiver velho quando o evento 4 chegar, o jogo recria o contexto antes; e a escala precisa ser calculada. [C]

## 4. Efeito no borrado e nos materiais

**Correção importante** [C]: `AndroidOSPlugin` registra `_onChangeResolution` no **evento 4 de `Graphics::gl`** (0xcda212–0xcda28c). `applyOptions` manda o 0x1b e **depois** o evento 4 (0xe73af1–0xe73b07), ambos só se RESOLUTION mudou. Na faixa lida não há outro chamador de `_onChangeResolution` além de `resizeWindowIfNecessary`. Quem escuta o 0x1b: [ND].

**Borrado**
- Causa [C]: em Low a janela é de 640×360 (`+0x3a0` = 0,5); ao voltar só LIGHTING, o passo deferred aplica a escala de novo, e o evento 4 não sai.
- Se `_onChangeResolution` rodar depois da troca, a escala da janela passa a 1,0 (em deferred é fixa) e a superfície volta ao tamanho cheio. [C] O passo novo refaz os alvos no próximo `prequel` (`+0x84` = 1). [C]
- Conclusão: **resolveria**. [I] Vale para os dois caminhos de "só superfície". A marca sozinha não basta: alguém precisa chamar a função.
- O inverso também existe: High → Low só por LIGHTING, com RESOLUTION já em Low, deixa a janela cheia. [C pela mesma lógica]

**Materiais**
- O gatilho ligado à troca é a recarga dos modelos do arquivo ao recriar o contexto (0xbc1550, 0xbc15d0). [C] M7 e M10 têm essa recriação em Low (3,6 a 4,1 s entre a nova superfície e "screen size"). [C]
- Com "só superfície", nada disso roda. [C] Logo **evitaria esse gatilho**. [I]
- **Não corrige o defeito:** um modelo carregado em Low por outro motivo (por exemplo, entrar numa batalha em Low) e depois levado a High continua sob o mesmo código (trecho que nunca executa, G7.10 seção 5). Se isso produz o defeito: [ND]. M8 e M11 só testaram modelos carregados em High.

## 5. Alternativa: o evento comum

- **O que é** [C]: evento 4 com a marca em 0. Libera recursos, destrói contexto e superfície, cria outros e restaura tudo. Disparar só o 0x1b **não** faz isso.
- **Custo** [C]: 2–6 s parado (G7.9; nos logs, 3,6–4,1 s).
- **Riscos:** expõe o defeito dos materiais quando ocorre em Low [I]; invalida todos os objetos de GL, inclusive a cópia de profundidade [C].
- **Para usar com segurança** [I, salvo indicação]:
  1. Chamar só quando a escala mudar mesmo; a função já sai cedo se a diferença for menor que 0,01. [C]
  2. Chamar **depois** da troca de LIGHTING: a escala depende dela. [C]
  3. Chamar na thread do jogo, nunca na da interface.
  4. Descartar a cópia de profundidade em `eglDestroyContext`.
  5. Em Low → High, o contexto seria recriado **já em High**, então os modelos recarregam em High. Isso pode até corrigir os materiais. Não testado: [ND].
- O item 5 é uma hipótese barata que os planos anteriores não viram: o risco é recriar **em Low**, não ao voltar.

## 6. Outras opções pendentes

| Item | Resolvido [C] | Aberto |
|---|---|---|
| SOFT SHADOWS / `ssao` | Só é desenhado com fetch; On é inerte no PC. Travada na G7.7 | Efeito real no celular [ND] |
| `reflections` | Off não compila (`irradiance`); Low ≈ High no passo de luz; escondida | Por que congela [ND] |
| `ambient_occlusion` | Lida (`+0x7e4`); Off clareia a imagem (G7.9) | Sem linha no menu |
| `shadowmap_resolution` | 512/1024/1536/2048; vem de SHADOWS | Listras em SHADOWS Low (G7.9); causa [ND] |
| `shadowmap_proj` | Muda um parâmetro da cascata | Sem efeito visível; motivo [ND] |
| `shadowmap_cascaded` | 1, 2 e 3 iguais; listras no metal com 1 e 3 | Causa [ND] |
| `shadowmap_blur1`/`blur2` | Só na luz por objeto | Ver em Low corrigido [ND] |
| `formFactor` 2 | Ramo de computador: Tela cheia no lugar de Resolução, escala 1,0, blit de profundidade | Efeitos no PC [ND] |
| Chuva | +0,35 no brilho causa os riscos; partículas, raio e trovão existem | Igual ao celular? [ND], faltam as fotos |
| Sombras no High | Causa e cópia provadas (G7.8, G7.9) | Implementar |
| Sombras no Low | Causa provada; correção de uma linha | Decisão sua |
| Luzes pontuais na troca | Causa lida | Somem ao trocar de cena? [ND] |
| LEVEL DETAIL | Lido; aceito ao vivo (G7.6) | Imagem e FPS [ND] |
| BATTERY SAVER | Lido: força 30 fps, detalhe 0, gráficos no mínimo | Ao vivo [ND] |
| High com `zero` | Azulado mesmo com a cópia (G7.9, M4) | Causa [ND] |
| `window_size` em 1920×1080 | Não cabe (G7.7) | Tela cheia sem bordas é outra etapa |
| Queda ao fechar (G7.8) | Vista uma vez em `Object::getSaveString` | Causa [ND] |
| Bloom e profundidade de campo da deferred | Só no caminho com fetch | Efeito no celular [ND] |

## O que o carregador precisa fazer, por causa

| Causa | O que seria necessário | Risco |
|---|---|---|
| Recarga e contexto destruído ao mudar RESOLUTION | Trocar, no GOT 0x16e0ca8, `_onChangeResolution` por uma função que ponha `+0x3a4` = 1, chame a original e volte a 0 | médio: [ND] no ANGLE |
| Borrado ao trocar só LIGHTING | Depois de `applyOptions`, se a escala mudou, chamar a mesma função, na thread do jogo | médio |
| Alternativa às duas | `+0x3a0` + `+0x377` = 1 | médio: ordem e cálculo da escala |
| Via `f[14]` e comando 8 | Responder orientação 2 ou 4; a marca passa entre threads | **maior; não recomendo avaliar primeiro** |
| Materiais | Evitar a recarga em Low; se for preciso recriar, fazê-lo já em High | [ND] |
| Profundidade no High | Cópia no primeiro desenho de luz (G7.10) | baixo |
| SHADOWS recusada | Parar de alterar os três testes de RAM | baixo |
| Luzes pontuais | Observar se somem na próxima cena | baixo |
| SOFT SHADOWS, `reflections` | Manter como estão | baixo |

## Ordem proposta para a G7.11 (nada implementado; nada decidido)

1. Cópia de profundidade e liberação de SHADOWS em `real`, com o padrão máximo pedido. Não depende desta investigação.
2. Experimento curto, em build de diagnóstico: desvio no GOT 0x16e0ca8 com a marca em 1, repetindo M7, M10 e Low → High só por LIGHTING. Critérios: sem borrado, sem 2–6 s, materiais iguais, mouse e HUD no lugar, 0 erros GL.
3. Se falhar no ANGLE: testar `+0x377`; depois, o evento comum recriando **já em High**.
4. Teste separado: carregar uma batalha em Low e ir a High, para saber se o defeito dos materiais é independente do contexto.
5. Luzes pontuais e `real` como padrão, por último.

## Não lido

Leitura integral de `host/docs`; ouvintes de 0x1a e 0x1b; slots 0x4e8 e 0x2a0; "permitidas" em execução; `ModelData::load` até os vértices; o efeito real de destruir a superfície no ANGLE; as fotos do celular; chamadas virtuais não seguidas. A busca de escritores de `+0x3a4` cobre a faixa do plugin, não ponteiros indiretos.

## Integridade

- `logs/g711a/hashes-before.sha256` e `hashes-after.sha256`: **iguais** (22 arquivos, `data.fm` `e25e4b51…`), e iguais aos da G7.10.
- Jogo não aberto; nada gasto; nenhum arquivo do carregador alterado. Plano anterior não executado.
- **Usados:** Ghidra (servidor local, programa x86-64 já aberto; nada salvo, renomeado ou comentado), `llvm-objdump`, Python só de leitura, relatórios e logs existentes. **Não usados:** REA, Universal Modder, fal e qualquer envio externo.
- Decompilações em `logs/g711a/dec/`. A desmontagem completa ficou no diretório temporário da sessão, fora do projeto. Sem commit, push ou upload.
- **Rodadas:** a leitura durou cerca de 5 minutos, menos que uma rodada; este é o único relatório gravado.
