# G7.10 — Leitura no Ghidra de LIGHTING e SHADOWS

2026-12-01. Somente leitura; nada corrigido, jogo não aberto. **Entregue para revisão, sem aceite.**

**[C]** lido no código, no shader do pacote, em log ou imagem · **[I]** inferência · **[ND]** não determinado. Os endereços são do ELF x86-64 (`51ab41be…`); no Ghidra, some 0x100000. Shaders: cópias já extraídas do pacote, em `host/tests/ui-title-f7-2026-10-26/graphics/light/formula/`.

## Conclusão

1. **High.** A luz é desenhada com a profundidade da cena presa ao alvo e, ao mesmo tempo, ligada como textura. O jogo tem um caminho que copia a profundidade, mas só o usa com escala 1,0; em telefone e tablet a luz deferred fica limitada a 0,9. **Aparelhos Adreno usam o mesmo caminho do PC.** [C]
2. **Low.** A matriz já entrega z em 0..1 e o shader da luz simples converte de novo, sem condição. É erro do próprio jogo e não depende de valor do carregador. [C] O celular provavelmente tem o mesmo erro. [I]
3. **SHADOWS.** Dois valores decidem: textura de profundidade (já é 1) e **RAM > 300 MB**. Basta devolver 301 ou mais e retirar a trava da G7.7. [C] A RAM também escolhe a luz; ver a seção 3.
4. **SOFT SHADOWS não faz nada no PC** porque o efeito (SSAO) só é desenhado no caminho com `framebuffer_fetch`. O mesmo vale para o bloom e a profundidade de campo da deferred. [C]
5. **`reflections = Off`** não compila por erro do shader original. [C]
6. **Materiais errados (RESOLUTION em Low, depois High).** Achei erros no código que religa os materiais, mas nenhum explica sozinho o defeito. **Causa [ND].**

Perguntas 1, 2 e 3 respondidas com [C]. A 4 e a 6 também. A 5, a 7 e a 8, em parte; o bloqueio está em cada seção.

## 1. Profundidade no High

| Fato | Onde | Rótulo |
|---|---|---|
| Dois caminhos, escolhidos por `this+0x13c` = `_supportsFrameBufferFetch` | construtor 0xe69f30 | [C] |
| O fetch é desligado em Adreno (`isAdreno`, 0xe87720) e se `driverNew+9` = 0 | mesmo construtor | [C] |
| A única extensão aceita é `GL_EXT_shader_framebuffer_fetch` | 0xe95ae2–0xe95b0f | [C] |
| Sem fetch: alvo da cena (FB em `+0x1a8`) com três cores e a profundidade `+0x178` | `prequel` 0xe6abd0 | [C] |
| Com escala diferente de 1,0, o alvo da luz (FB em `+0x1b0`) recebe **a mesma** `+0x178`, sem limpar | `prequel` | [C] |
| As luzes recebem a profundidade do FB da cena como `textureDepthMap` | `_renderLights` 0xe6d1b0 → `Light::renderDeferred` 0xb03550 (4ª textura) | [C] |
| Confere com o traço da G7.8: desenho #34, `tex15` na unidade 5 e no FB2 | `logs/g78/trace-E/frame-00.txt` | [C] |
| Com escala 1,0, o jogo desenha na tela e **copia** a profundidade (`glBlitFramebuffer`) | `render` 0xe6b650; `_doActivate` 0xe98570 | [C] |
| Escala da deferred limitada a 0,9; só `formFactor` 2 (computador) dá 1,0 | `getResolutionFromStep` 0xe73ce0 | [C] |

- **Ponto exato:** o desenho de cada luz em `renderDeferred`, com o FB `+0x1b0` ativo. A escrita de profundidade está desligada, mas o estêncil da mesma textura é limpo no mesmo passo (`clearStencil`). A textura não está só em leitura. [C]
- **Outro caminho:** não há formato nem textura de profundidade separada. Há o fetch (ausente no ANGLE) e a cópia para a tela. [C]
- **Comportamento indefinido:** sim, pela regra de *feedback loop* do OpenGL ES; o jogo conta com a tolerância do driver. **[I]**: não reli a especificação nem medi o aparelho.
- Um celular Mali pode ter o fetch e usar o outro caminho, com SSAO e bloom. O chip do seu aparelho é **[ND]**.
- Informar `formFactor` 2 ativaria a cópia do jogo, mas muda também o tratamento de RESOLUTION e exige profundidade de mesmo tamanho na tela. **Não recomendo**; efeito no PC [ND].

## 2. Conversão dupla no Low

1. `Light::_setCascade` (0xafdf30) sempre faz `z = 0,5·z + 0,5·w` na matriz `+0xb8`, sem consultar API nem opção. [C]
2. `DL_Lighting` (deferred), linhas 433–435: só x e y recebem 0,5; z é apenas dividido por w. Certo. [C]
3. `FL_PBR` (luz simples), linha 1012: `xyz·(0,5/w) + 0,5`, inclusive em z. **Segunda conversão.** [C]

- Os dois shaders usam a mesma `shadowMapSingleMatrix`. O único `#if` em volta da linha 1012 escolhe uma ou várias cascatas; nenhum trata de API, extensão ou formato. [C] **Não é causado pelo carregador.**
- No celular, Low com sombras provavelmente escurece igual. **[I]**

**As duas opções (decisão sua):**

| Opção | Risco |
|---|---|
| Não corrigir | Fiel ao código. Com SHADOWS ligado em Low, tudo dentro da área do mapa fica escuro |
| Corrigir só z, ao compilar o shader | Sombras certas em Low. Altera um erro do original; se o celular também escurece, o PC fica diferente. A variante em cascata usa outra conta e precisa ser separada |

## 3. Condição de SHADOWS e SOFT SHADOWS

Fluxo, tudo [C]:

| Passo | Onde | O que faz |
|---|---|---|
| 1 | `_supportsDepthTexture` | 1 com GLES ≥ 3.0. No PC já é 1 |
| 2 | `configureGraphicsOptions` 0x12481b0; testes 0x12488f8 e **0x124890b** | RAM > 300: acrescenta as escolhas. Senão grava a mensagem 0x367 em "Off" (0x124895b) |
| 3 | `initializeAfterBasicInitialize`, 0xe7044a–0xe7047f | Mesma regra para `shadows_mode` (linha escondida). O estêncil só libera o modo 1, volumétrico |
| 4 | `applyOptions`, **0xe733d4** (modo 1) e **0xe73401** (modo 2) | RAM > 300; senão `+0x788` = 0 |
| 5 | `RenderPassShadowMap::prequel` 0xe68030 | Só prepara o mapa se `+0x788` = 2 |
| 6 | `GameOptionsList::optionChanged` 0x10e6060 | Mostra a mensagem gravada na escolha |

- **`disableChoice` (0xe64090) não participa da condição.** Ele retira a escolha da lista. Não achei chamada direta a ele no binário; na G7.7, quem o usa é o carregador, para SOFT SHADOWS. [C]
- **Menor conjunto:** `getRAM()` ≥ 301, com GLES 3.0 como hoje. Os três testes leem o mesmo `Global::ram`; **não é preciso reescrever nenhum**, basta parar de alterá-los. [C]
- **SOFT SHADOWS não tem teste de RAM.** O bit `+0x89` só é usado no ramo com fetch de `render()`. [C] Explica a G7.9: aceita, sem erro e sem efeito.

A RAM decide mais coisas [C], nenhuma testada aqui:

| RAM devolvida (MB) | Efeito |
|---|---|
| até 300 | SHADOWS só Off |
| até 499 | liga os bits 0x18 de `File::defaultFileTags` (0xcf48af; significado [ND]) |
| até 599 | `gpuPower` = 1 e **deferred recusada** (0xe77490) |
| 600–899 | `gpuPower` = 2 |
| 900 ou mais | `gpuPower` = 999 |
| 551 ou mais | opção de motor 3, com uma segunda condição de tela (0xe884a9) |
| acima de 600 / de 800 | valor extra na criação de partículas / nos modelos (0xd104df, 0xd5aca7) |

Um valor entre 500 e 599 daria sombras com a luz simples e sem os bits 0x18. A deferred exige ainda `gpuPower` maior que `Device::_deviceStats+0x60`.

## 4. Troca de LIGHTING

**`applyOptions` (0xe72660) faz** [C]:
- **Low:** `+0x7d8` e `+0x7f0..7f2` = 1, `+0x7e1` = 0 (sem relevo); evento 5; avisa cada objeto (slot 0x860); descarrega os mapas de relevo. **High:** o inverso, carregando-os.
- No fim, High chama `enableDeferredLightingIfPossible` (0xe774f0), se `+0x7f3`; Low chama `disableDeferredLighting` (0xe77680). Cada uma **destrói o passo em `+0x728`, cria o outro**, religa as filas e manda o evento 7.

**Não faz:** esses ramos não recriam o contexto gráfico nem as luzes, e não ligam o 0x1b. [C]

**Luzes que sobram:** `getLevelLight` (0x121b790), `getUnitLight` (0x121b940) e `getArmyBannerLight` (0x121b870) testam `_lightingSystem == 1` **só na criação** e devolvem nulo em Low. `Light::onGlobalGraphicsOptionsChanged` (0xb06000) é **vazia**. [C] Portanto a troca não as cria nem as remove. [I, pelas funções lidas]

**Quando os objetos gráficos morrem**, o que a cópia de profundidade precisa acompanhar [C]:

| Evento | O que morre |
|---|---|
| LIGHTING muda | o passo inteiro, com FBs e texturas |
| RESOLUTION em High (`+0x84` = 1) | os alvos e `+0x178` são refeitos no próximo `prequel` |
| Tela redimensiona | os alvos, em `updatedScreenSizeSetTexturesAndViewports` (0xe6def0) |
| SSAO liga ou desliga | `+0x84` = 1, alvos refeitos |
| Contexto recriado | `freeGpuResources` em todos os passos e depois `eglDestroyContext`: nenhum número de objeto vale mais |

**Regra segura para a cópia [I]:** guardá-la por contexto; esquecê-la em `eglDestroyContext` sem apagar números do contexto antigo; refazê-la se mudar a textura de origem, o tamanho ou o formato.

## 5. Troca de RESOLUTION

- **Por que 0x1b só sai se RESOLUTION mudou:** é uma variável local ligada apenas no ramo de RESOLUTION (que grava `+0x7ec`) e testada em 0xe73aea. O ramo de LIGHTING nunca a liga. [C]
- **O borrado:** em Low a escala encolhe a **janela**; em High encolhe os **alvos**, com a janela em 1,0. Trocar só LIGHTING aplica a segunda sem desfazer a primeira: 0,5 × 0,5. [C]
- **`_onChangeResolution` (0xcda420)** sai cedo se a escala mudou menos de 0,01. Senão: libera os recursos, destrói contexto e superfície, cria outros, ajusta o tamanho e restaura. [C]
  - Modelos: todos descarregados; voltam do arquivo os que estão em uso (0xbc1550, 0xbc15d0). [C]
  - Texturas: só voltam as com contador maior que 0 ou marcadas como permanentes (0xbb4520). [C]
- **Materiais errados: causa [ND].** Em `OriginModelCollection::loadNormalMapAssets` (0xad1260), que roda ao voltar a High:
  - **a)** A textura de **brilho** (posição 0xe) é tirada do material de **relevo**; só a marca "tem brilho" vem do lugar certo (0xad16e5–0xad174b). [C]
  - **b)** O trecho que soltaria o VBO para refazer os vértices **nunca executa**: para entrar, 0x128 ou 0x180 precisa ser zero; em seguida exige os dois diferentes de zero (0xad1383–0xad13e9). [C]
  - **c)** Ida e volta não são simétricas: `unloadNormalMapAssets` (0xad1890) solta só o relevo; a carga mexe em relevo, especular, brilho, reflexo e mais um mapa. [C]
  - (a) sozinha não basta: ela também roda em High → Low → High sem mudar RESOLUTION, que saiu normal (M8, M11). Hipótese: modelos **recarregados em Low** nascem sem os dados de relevo e (b) impede repô-los. **[I]**
  - **Bloqueio:** não segui `ModelData::load` (0xbc1e90) até os materiais e vértices, nem comparei um modelo na memória antes e depois.

## 6. Opções ocultas

Aplicadas em `applyOptions`, criadas em 0xe701d0. Tudo [C].

| Opção | Valores | Grava | Uso encontrado |
|---|---|---|---|
| `reflections` | 0, 1; qualquer outro = 2 | `+0x7e8` | `renderDeferred` só testa se é ≥ 1. Por isso Low ≈ High neste passo |
| `ambient_occlusion` | 1 liga; o resto desliga | `+0x7e4` | bit do shader de luz |
| `ssao` (SOFT SHADOWS) | 1 liga; o resto desliga | `+0x7e5`, passo `+0x89` | só o ramo com fetch |
| `shadowmap_resolution` | 0–3 → 512, 1024, 1536, 2048 | `+0x714` | tamanho do mapa |
| `shadowmap_proj` | 0, 1 | `+0x718` | parâmetro da cascata em `_setCascade` |
| `shadowmap_cascaded` | 0; **1, 2 e 3 são iguais** | `+0x711` | 4 cascatas em vez de 1 |
| `shadowmap_blur1`, `shadowmap_blur2` | 0, 1 | `+0x719`, `+0x71a` | só `ShaderTypeMega::finalizeLights` (luz por objeto). A luz do sol da deferred não os lê |

**`reflections = Off`:** em `DL_AdvancedLight3_DDO`, `irradiance` é declarada só com `DL_INCLUDE_REFLECTIONS` (linhas 335, 388, 418), mas usada com `DL_INCLUDE_REFLECTIONS` **ou** `DL_INCLUDE_GLOBAL_AMBIENT` (513–515). Log da G7.9, execução A: `'irradiance' : undeclared identifier`. [C] Que Off mantenha o segundo macro é [I], pelo erro do log. Por que o jogo congela depois da falha é [ND].

## 7. Chuva

- **Como o +0,35 chega ao shader** [C]: `setUpEnvironment` grava `+0x210` = 1,5 e `+0x214` = 0,35 (0x13245e8 e mais três lugares). `_buildGlobalUniformBuffers` (0xe750d0) os copia para o bloco global, em `+0x68` e `+0x64`: `glossMultiply` e `glossAdd`. O shader faz brilho × 1,5 **+ 0,35** (`IncludeObjectFragmentShaderSetUp`, 418 e 422; `FL_PBR`, 752 e 755). A linha 484 do DDO soma o reflexo forte onde o céu refletido passa do limiar.
- **Há outros efeitos por cima:**
  - `environmentEffects+0x7d8` = 1 é a marca de chuva; a quantidade de partículas é multiplicada por 5 (0x13260f2). [C] As gotas aparecem em `logs/g79/CHUVA-2.png`. [C] A classe também tem `createRippleParticle`; que sejam ondulações da chuva é [I].
  - Sob uma condição do ambiente, a marca vira `+0x7da`. [C] Que seja neve é [I].
  - `startLightning` (0x10bd960): raio agendado a cada 5–10 s. Há `rain.wav` e `thunder1–4.wav`. [C]
  - O pacote tem `rainParticles`, mas o nome não existe no binário. [C] Parece sem uso. [I]
- **As gotas não causam os riscos do chão:** os riscos somem ao zerar o valor somado (R2 e R3) e as gotas continuam. [C]
- **Comparação com `1775.jpg` e `1777.jpg`: não feita [ND].** Procurei os quatro arquivos em C: (pasta do usuário), D: e E: e não os encontrei. Pela sua descrição ("chão molhado e brilhante"), o código é compatível. **[I]** Se o desenho dos riscos é igual, [ND].

## 8. Custo

- O `prequel` do mapa (0xe68030) refaz câmeras e cascatas a cada quadro, sem guardar resultado. [C] A G7.8 mediu 6 a 11 desenhos e 108–270 mil índices por mapa.
- O custo de área cresce com o tamanho: Ultra (2048²) tem 16 vezes os pixels de Low (512²). Com cascatas, 4 mapas; desligadas por padrão. [C]
- A luz do sol da deferred faz **uma** leitura do mapa por ponto, sem desfoque. [C] Nada do que li sugere custo escondido além do medido na G7.9.
- **[ND]:** quanto dos 2,89 ms é só do mapa; exige medir o passo isolado. Não segui `renderQueuesToTarget` (0xe68520).

## O que o carregador precisa devolver ou corrigir

| Causa | Ação mínima | Origem |
|---|---|---|
| High sem sombras e névoa | Copiar `+0x178` antes da primeira luz e ler a cópia | jogo + ANGLE |
| Low escuro | Mudar só z na linha 1012, ao compilar | jogo (decisão sua) |
| SHADOWS recusada | RAM ≥ 301 e retirar a trava | carregador |
| SOFT SHADOWS inerte | Manter travada; funcionar exige o caminho com fetch ou um SSAO próprio | jogo, sem fetch |
| Borrado | Disparar o 0x1b ao trocar LIGHTING | jogo |
| Luzes que sobram | Remover ou recriar na troca, ou exigir reinício | jogo |
| Materiais | Investigar (b) na memória antes de mexer | jogo |
| `reflections = Off` | Não oferecer; já está escondida | jogo |
| Riscos da chuva | Nada até comparar com as fotos | jogo |

## Proposta por ordem de risco (nada implementado)

1. **Baixo:** não mexer em `reflections`, `cascaded` e `blur`; manter SOFT SHADOWS travada.
2. **Baixo:** cópia de profundidade, com a regra da seção 4.
3. **Baixo, depois da 2:** retirar a trava de SHADOWS em `real`.
4. **Médio:** confirmar (b) lendo um modelo na memória, em cópia do perfil.
5. **Médio, depois da 4:** disparar o 0x1b ao trocar LIGHTING. Custa a recarga de 2–6 s e **recria o contexto, o que pode expor o defeito dos materiais**.
6. **Médio:** luzes pontuais.
7. **Decisão de fidelidade:** Low.
8. **Alto, não recomendo:** `formFactor` 2, SSAO próprio, mudar a chuva.

## Não lido

`ModelData::load` até os vértices; `renderQueuesToTarget`; a matemática interna de `_buildCascadeTrapezoidal`; o significado dos bits 0x18; o valor de `_deviceStats+0x60` (a G7.8 indica mínimo 2 para `gpuPower`); quem muda `driverNew+9` (nasce 1); por que o jogo congela depois da falha de compilação; as quatro fotos; várias chamadas virtuais.

## Integridade

- `logs/g710/hashes-before.sha256` e `hashes-after.sha256` **iguais** (22 arquivos): `data.fm` `e25e4b51…`, perfil, `src/*`, `build.sh`, `g77loader.exe`, `graphics.ini`, biblioteca, APKs e AGENTS.md. Iguais também aos da G7.9.
- Jogo não aberto, nenhuma cópia de perfil criada, nada gasto.
- **Ghidra:** usado na sessão já aberta, pelo servidor local. Abri `/x86_64/liborigingame.so` sem analisar; não renomeei, comentei nem salvei nada. Onde o decompilador cortou o corpo em `operator new`, usei o assembly x86-64 ou, como apoio, a mesma função no programa ARM64.
- Também usados: `llvm-objdump`, `llvm-nm` e leitura estática do ELF por Python. Não usados: REA, Universal Modder, fal e qualquer envio externo.
- Decompilações em `logs/g710/dec/`; assembly e scripts em `logs/g710/`. Sem commit, push ou upload.
- **Regra das rodadas:** a leitura durou cerca de 10 minutos; gravei um relatório parcial no meio e este no fim.
