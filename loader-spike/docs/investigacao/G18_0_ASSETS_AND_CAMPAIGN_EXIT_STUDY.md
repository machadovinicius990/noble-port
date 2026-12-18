# G18.0 — Estudo: assets da batalha num programa de machinima, diagnóstico da G17.5 e saída da campanha

Data: 2026-12-15. Somente leitura e plano.

- Nenhum código do carregador foi alterado e nenhuma build nova foi feita.
- O jogo esteve fechado durante todo o estudo.

Rótulos: C = medido ou lido no binário ou nos arquivos; I = inferido; ND = não determinado.

## 0. Resumo para decidir

- **B — por que a G17.5 não funcionou (C, pelo `logs/trailer.log` e `trailer.prev.log`):**
  - o arquivo de cena do perfil de trailer (`profiles/trailer/cena_g172.ini`, de 06:13) pede o ator `a_cavalaria_1`;
  - as tropas escolhidas na TROOPS não tinham cavalaria, então a cena foi recusada em toda tentativa (`G17.3 ERROR: o ator a_cavalaria_1 pede o esquadrao 1 desse tipo, e ha 0 em campo`);
  - o aviso só aparece no **título da janela**, que não se vê em tela cheia;
  - o bloqueio de IA da G17.5 só age com a cena ligada, então, com a cena recusada, a IA rodou: "squad AI ran 420–854 por segundo, scene off".
  - O M, o START, o F3 e o F6 funcionaram. Os testes por roteiro passaram porque cada um copiava um arquivo de cena novo, que combinava com as tropas. Foi uma falha de projeto minha, não do canal de entrada.
- **A — assets:**
  - os modelos não têm esqueleto: cada unidade é a malha inteira gravada pose por pose;
  - mesmo assim, entram no Blender como malha com **shape keys** (morph targets);
  - fiz a extração de exemplo: o `infantry` com textura e o clipe `walk` abriram no Blender, renderizaram e saíram em `.glb`, que reimporta com 16 poses e a animação (C);
  - o formato de 325 dos 560 modelos (malhas múltiplas: mapas, veículos, navios) ainda não foi lido;
  - partículas (fumaça, fogo, sangue) e shaders do jogo não passam: precisam ser refeitos no programa.
- **C — saída da campanha:**
  - a hora presa foi no **mapa estratégico** da missão: ali o Esc abre as Opções sem RETREAT (C, `battle=0`);
  - o jogo já tem o caminho de derrota do mapa: `WorldMap::finishMap(perdeu)` → `GameGUI::showEndMapWindow` → `MapDefeatWindow`, com RETREAT (apaga o progresso do mapa), RESTART e REINFORCE;
  - "sair = perder" pode chamar esse caminho atrás de uma confirmação. Custo e risco médios.
- **Recomendação:**
  - primeiro, corrigir a G17.5 (pequeno, a causa está clara) para ter a ferramenta funcionando;
  - depois, o caminho **(c) híbrido**: gravar a tomada no jogo e levá-la ao Blender para câmera, edição e render, com os modelos convertidos como no exemplo.
  - Detalhes no §A.5.

## Parte A — Assets para outro programa

### A.1 Inventário de uma batalha

Fonte: `main.obb`, dentro de `E:\Project noble\split_assets_main.config.astc.apk`, lido por intervalo de bytes. Total: 2.841 arquivos (C). O `patch.obb` traz poucos arquivos a mais (G14.0).

| Tipo | Formato | Quantidade | Exemplos (nomes no pacote) |
|---|---|---|---|
| Unidades e veículos | `.fmb2` (malha + poses por vértice) + `.xml` (clipes por nome, materiais) | 560 + 560 no total | `infantry`, `cavalry_assault`, `hit_horse`, `elephant`, `gatling_gun` + `gatling_gun_crew`, `AA_whitworth_cannon`, `HQ_cannons`, `hit_tank_crew`, `plane`, `airship1` + `airship1_cannons_left`, `boat_brig` + canhões |
| Esqueletos | não existem: bloco `bone` vazio nos 560 (C, `docs/PHASE92_FMB2_FORMAT.md`) | — | 5 "dummies" por unidade (`head`, `torso`, `r_hand`, pés), com posição e giro por pose, onde a arma se prende |
| Animações | poses da malha inteira (`infantry`: 246 poses, linha do tempo de 1.701 quadros); clipes com início e fim no `.xml` | por unidade | `walk` 110–140, `run`, `cover_*`, `crouch_*`, `bayonet1–3` |
| Texturas | `.ktx` ASTC 6×6 (`pvrc_*.pvr.astc.ktx`) | ~693 no `main.obb` | `pvrc_private_a` (1.024²), variantes `a2…a6` |
| Mapas e terrenos | `.fmb2` de cena (várias malhas) + `civilwar.origin` (texto: objetos, navegação, cobertura) | por mapa | `beach.fmb2`, `beach_town*.fmb2`, `hit_plains*.fmb2` (colisão) |
| Vegetação e props | `.fmb2` | dezenas | `beach_grass`, `detail_close_grass1`, `beach_trees`, `bridge_trees`, sacos de areia |
| Céu e clima | texturas de céu em cubo; partículas de chuva | ~118 de céu | `pvrc_Sky_30@ct*`, `pvrc_Sky_Day…`, `pvrc_Sky_Night…`, `rainParticles` |
| Efeitos | folhas de partículas `.ktx` + definição em `effects.origin` (texto, 4,8 KB) | ~15 folhas | `explosionParticles`, `Explosion01_5x5`, `flameParticles`, `bloodParticles`, `groundEffectParticles`, `smokeCloud` |
| Sons e vozes | `.wav` | 379 | `infantry_idle`, `voice_Charge`, `voice_aim1`, `distant_explosion1`, `rain` |
| Música | `.ogg` | 7 | `Noblemen7-2-3`, `Noblemen10-2`, `Battle_Civil_War_Distant` |
| Shaders | GLSL ES em texto (`.vsh`/`.fsh`) | 40+ | só valem no jogo |

Na memória, durante a batalha, estão as mesmas coisas já decodificadas: malha na GPU, texturas descomprimidas pelo carregador e o estado de cada soldado. A gravação da G17.5 lê esse estado (posição, giro, quadro de animação).

### A.2 Como ler e extrair cada formato

| Formato | O que já existe no projeto | Falta |
|---|---|---|
| `.fmb2`, uma malha (235 dos 560) | Formato documentado e verificado (`docs/PHASE92_FMB2_FORMAT.md`). Leitor em C++ do host (`host/src/Fmb2.cpp`). **Leitor de exemplo em Python feito neste estudo**, dentro do Blender (C, §A.7). | Armas presas nos dummies (giro dos dummies: ND, F5 do PHASE92); normais e tangentes por pose (lidas, não aplicadas no exemplo). |
| `.fmb2` com várias malhas (325 dos 560: mapas, veículos, navios, unidades com peças) | O host e o NobleInspector já desenham o mapa *plains* com objetos (NI-05/06, `BattleMap.cpp`). | Disposição dos blocos por malha não documentada para o caso geral (F9 do PHASE92): exigiria um conversor novo. |
| `.xml` | Texto: clipes, materiais e nomes de textura (C). | — |
| `.ktx` ASTC | `decode_ui.exe` do projeto (astcenc) decodificou `pvrc_private_a` neste estudo (C). | Embrulhar em lote. |
| `civilwar.origin` | Lido pelo host para navegação e cobertura (`PHASE102B`). | Posições dos objetos do mapa para montar a cena: parcial. |
| `effects.origin` | Não estudado. | ND: parâmetros das partículas. |
| `.wav` e `.ogg` | Formatos comuns. | Nada. |

Ghidra não foi preciso nesta etapa: tudo saiu dos arquivos e da documentação existente. O `llvm-objdump` foi usado só na Parte C.

### A.3 Importação nos programas

Medido = no Blender, por este estudo. O resto é I, pelo que cada programa documenta; não instalei SFM, Unreal nem Unity (ver G17.5 §B.1).

| Programa | Formato de entrada | Como entra a animação por vértice | O que se perde |
|---|---|---|---|
| **Blender** (medido) | glTF/GLB, Alembic, OBJ, FBX; ou script Python direto do `.fmb2` | Shape keys, uma por pose, trocadas quadro a quadro. Medido: `walk` = 15 poses distintas, montagem em 38 ms; `.glb` de 3,0 MB volta com 16 shape keys e a animação. | Shaders do jogo (vira material PBR simples); partículas; física; sons precisam ser postos à mão. |
| Unreal (Sequencer) | FBX, glTF; **Alembic** (Geometry Cache) | Morph targets ou Geometry Cache: o Alembic é o caminho natural para malhas animadas por vértice (I) | O mesmo; o Niagara precisa refazer as partículas |
| Unity (Timeline) | FBX, glTF (pacote) e Alembic (pacote oficial) | Blend shapes ou Alembic (I) | O mesmo |
| Source Filmmaker | DMX/SMD compilados pelo `studiomdl` | Só com *flex* (VTA), pensado para rosto: centenas de poses de corpo inteiro ficam impraticáveis (I) | Difícil: o SFM espera esqueleto. **Não recomendado.** |
| Garry's Mod | Mesma cadeia do Source | Idem | Não recomendado |

Recomendação de formato: **glTF** para cada unidade (medido); **Alembic** se a cena inteira for gravada como geometria (I).

### A.4 Exportar a cena montada e a tomada animada

| O que | Dá? | Como |
|---|---|---|
| Tropas e posições por quadro | Sim (I forte) | A gravação da G17.5 já guarda, por soldado e por quadro, posição, giro, quadro de animação (`Model+0x4ac`) e trecho do clipe (C). O quadro de animação é o índice da linha do tempo do `.fmb2` ("all" do `.xml`), então a pose exata sai da tabela `anim` (C pelo formato). Basta gravar em arquivo (JSON/CSV) e um script do Blender instanciar o modelo de cada tipo e chavear a pose e a posição. |
| Câmera do Diretor | Sim (I) | Posição, giro e FOV do Diretor por quadro, no mesmo arquivo. |
| Terreno do mapa | Parcial | Só depois do conversor de malhas múltiplas (A.2) e da leitura das posições dos objetos do `civilwar.origin`. |
| Céu e luz | Parcial | Texturas do céu em cubo, sim. A hora do dia vira luz no Blender, à mão (I). |
| Efeitos, tiros e sangue | Não | Não gravados (G17.5) e não convertíveis: refazer no programa. |
| Sons | Parcial | Os arquivos, sim. O tempo de cada som exigiria gravar os eventos (proposta G17.5b). |

Comparação com a gravação da G17.5:
- é o mesmo dado;
- a diferença é onde se vê: no jogo (já funciona, com efeitos ao vivo) ou no Blender (render, câmera livre, edição, sem os efeitos do jogo).

### A.5 Comparação dos caminhos

| | (a) Continuar a ferramenta no jogo (G17.5b em diante) | (b) Extrair os assets e montar tudo no Blender | (c) Híbrido: gravar no jogo, levar a gravação ao Blender |
|---|---|---|---|
| Custo | Baixo para destravar (corrigir a G17.5); médio para cada recurso novo | Alto: conversor de malhas múltiplas, mapas, armas nos dummies, materiais, e refazer a IA e o movimento à mão no Blender | Médio: exportar a gravação + conversor das unidades usadas (o de uma malha já existe) + script de montagem |
| Risco | Médio: cada mudança mexe no jogo em execução (vimos quedas e IA voltando) | Baixo no jogo (não toca nele); alto em tempo | Baixo a médio: o jogo só grava; o resto é fora dele |
| Ganho | A cena tem tudo do jogo: efeitos, sons, luz, terreno, IA se quiser | Liberdade total de câmera, luz e render | Movimento do jogo (inclusive batalha com IA, se gravada) + câmera e render do Blender |
| Perde | Câmera e render limitados ao motor; edição de vídeo fora | Efeitos, luz e terreno do jogo, que precisam ser refeitos | Efeitos e sons do jogo, que exigem refazer ou gravar eventos; terreno até haver o conversor |

**Recomendação (I):** corrigir primeiro a G17.5 (§B, baixo custo) e depois seguir pelo (c) em etapas curtas:
1. exportar a gravação;
2. montar 1 tipo de unidade no Blender;
3. depois os demais tipos e o terreno.

O (b) puro custa mais e joga fora o que o jogo já faz bem: movimento e animação.

### A.6 Aspectos legais e éticos

Não é assessoria jurídica.

- **Termos do jogo:** o binário aponta `http://foursakenmedia.com/terms-of-use/` e `…/privacy-policy/` (C), mas a página de termos devolveu 404 nesta data. O pacote só traz os rótulos "Terms of Use" e "Privacy Policy" (C), sem o texto. O que a licença permite: **ND**.
- **O que o projeto já segue:**
  - uso pessoal, para estudo e machinima;
  - nenhum arquivo do jogo vai para serviço externo nem é redistribuído;
  - extrações ficam fora do projeto.
- **Prática comum (I), a confirmar com os termos quando localizáveis:** publicar vídeos feitos com um jogo costuma ser tolerado, mas assets extraídos não devem ser redistribuídos (nem `.blend` ou `.glb` com eles).

### A.7 Extração de exemplo

Feita, só leitura, em `E:\downloads\ref-tools\work-g18\`, fora do projeto.

1. **Leitura:** `infantry.fmb2` (SHA-256 `189f73c3…`, o mesmo do PHASE92), `infantry.xml` e `pvrc_private_a.pvr.astc.ktx` lidos do `main.obb`, de dentro do APK, por intervalo de bytes. O APK não mudou.
2. **Textura:** decodificada com o `decode_ui.exe` do projeto.
3. **Importação:** script do Blender (`bl_fmb2.py`, no scratchpad da sessão) lê o `.fmb2` pelo formato documentado e cria a malha (602 vértices, 892 triângulos, UV e textura). As 15 poses distintas do clipe `walk` (quadros 110–140) viram shape keys chaveadas quadro a quadro.
4. **Resultado** em `out/`:
   - `infantry_walk.blend`;
   - 3 renders, `walk_f110/125/140.png`, com montagem em `walk_3_quadros.png`: as pernas alternam;
   - `infantry_walk.glb` de 3,0 MB, que, reimportado, volta com 16 shape keys, a animação e o material (C).
5. **O que faltou:** a arma (modelo separado, presa ao dummy `r_hand`); normais por pose; luz mais clara no render.

## Parte B — Diagnóstico da G17.5

Fontes: `logs/trailer.log` (sessão de 10:34), `logs/trailer.prev.log` (sessão anterior, ~70 min) e `profiles/trailer/*.ini`.

Hipóteses:

| Hipótese | Resultado | Evidência |
|---|---|---|
| M não ligou o modo | **Falsa** | `G17.5 picker: MACHINIMA on`; `machinima = sim written`; `trailer_battle.ini` com `machinima = sim`. Na sessão anterior, a 1ª tentativa ficou em NAO porque o M foi apertado duas vezes (on → off); a 2ª ficou em SIM. |
| A batalha não entrou no modo | Falsa | `G17.5 MACHINIMA battle: the scene starts by itself` |
| **A cena foi recusada** | **Verdadeira — causa** | `G17.3 ERROR: o ator a_cavalaria_1 pede o esquadrao 1 desse tipo, e ha 0 em campo`, repetido a cada F6. O `cena_g172.ini` do perfil (06:13) foi gravado numa sessão com cavalaria; as tropas novas (`aliados = infantaria:4, agar`) não tinham. |
| O aviso não aparece | Verdadeira | O erro vai só para o log e para o **título da janela** (`title()`), invisível em tela cheia. |
| A IA rodou | Verdadeira, consequência | Os bloqueios (`h_squad`, `h_ai`, `h_rein`, `h_reserve`) só valem com a cena ligada (`g_on`): "squad AI ran 420–854/s, reinforcements 360–732/s, scene off" enquanto o jogo rodava. Com o Diretor aberto, o jogo pausa e a contagem cai a 0, por pausa, não por bloqueio. |
| F3 não entrou no Diretor | Falsa | `G9.9f DIRECTOR ON` às 36,1 s. A barra foi construída: `G17.3 buttons built`, desenho 0,011 ms por atualização. Na sessão anterior, um botão foi clicado e respondeu `APERTE START (F6) PRIMEIRO`. |
| A barra não apareceu | Parcialmente | A fileira de botões existe. A linha do tempo, os marcadores e as linhas só desenham com a cena ligada (`tl_draw`: `if (!g_on) tl_hide()`), por isso "a barra" de tempo nunca apareceu. |
| F6 vira RELER e não mostra nada | Verdadeira, mesma causa | Cada F6 tentou recomeçar e caiu no mesmo erro (13 vezes em 2 s). |
| Canal real × roteiro | Falsa | As teclas chegaram (`KEYDOWN vk=F3/F6`). Os roteiros passaram porque copiavam um arquivo de cena que combinava com as tropas. |

**Causa mais provável (C):** arquivo de cena antigo, incompatível com as tropas, recusado em silêncio. Somado a isso, a escolha de projeto de prender o "sem IA" à cena ligada, e não ao modo. Não corrigi.

Correção a propor, quando autorizada (pequena):
1. no modo MACHINIMA, bloquear a IA desde o início da batalha, independente da cena;
2. ignorar ou criar implicitamente os atores que não existem no campo, em vez de recusar a cena;
3. mostrar o erro na tela, não só no título;
4. ao trocar as tropas, oferecer começar com um arquivo de cena vazio.

Aviso extra (C): o `trailer_battle.ini` dá o aviso "unknown key 'machinima'" na leitura da G15.2. É inofensivo, mas aparece no log.

## Parte C — Saída da campanha

### C.1 Como o jogo trata a missão e o fim dela (C, leitura do binário x86-64)

- A missão da campanha é o **mapa estratégico** (`WorldMap`), com batalhas táticas dentro.
- Na sessão anterior, a hora presa foi de ~820 s a ~4.060 s, com várias batalhas táticas e o mapa entre elas. Toda vez que o Esc foi usado no mapa, as Opções abriram com `battle=0`, **sem o botão RETREAT** (`G9.8: OptionsWindow::onOpen (…, battle=0): no RETREAT button`). Nas batalhas táticas dessa campanha o Esc não foi usado.
- **Fim do mapa:** `WorldMap::checkObjective` (0xf6d5e0) → `WorldMap::finishMap(bool, bool)` (0xf6ce70):
  - ao vencer: `Player::completeMapOnDifficulty`;
  - nos dois casos: `GameGUI::showEndMapWindow(int, int, bool)` (0x1005ae0);
  - na derrota, essa função cria a `MapDefeatWindow` (chamada em 0x1005b40).
- **`MapDefeatWindow`** tem `onRetreat` (0x118bfd0: grava o estado 0x1762 e chama `Player::eraseMapProgress`, que apaga o progresso do mapa), `onRestart`, `onRestartingMap`, `onReinforce`, `onReappear` e `onBack`. Os textos e custos de cada botão (ex.: REINFORCE pode custar ouro): ND.
- **Voltar do mapa no original:** `WorldMapScreen::onQuit` (0x12c1740) está na tabela virtual da tela do mapa. Na versão Android ele é chamado pelo botão Voltar (I). Despacha o evento 0x1760 e confere dicas de tutorial (0x31, 0xa0, 0x6c). Se sai do mapa mantendo o progresso ou não: ND. No carregador, a G12.2c fez o Esc do mapa abrir as Opções, então esse caminho não é alcançável hoje (C).

### C.2 Botão de retirar ou desistir

- **Na batalha tática:** existe o RETREAT da G9.8 (`battle=1`). Ele chama `GamePauseWindow::quit` (0x1128e40), que abre a confirmação nativa "GamePauseWindow.quitConfirm". Confirmado, chama `GamePauseWindow::confirmQuit` (0x1128f90), que faz `GameNetwork::obj → slot 0x4c0(0x34)` e `Application → mudança de estado (-100)`.
  - Em batalha rápida, isso volta ao mapa e foi testado na G9.8.
  - Em batalha da campanha: **ND**. Pelo código, sai da batalha sem passar por `finishMap`, então provavelmente não marca a missão como perdida (I).
- **No mapa estratégico:** não há botão (C). O caminho de derrota (`finishMap(false, …)` e `MapDefeatWindow`) existe, mas só é disparado pelo objetivo.

### C.3 Como implementar "sair = perder" (proposta)

1. **Onde:** um botão "DESISTIR DA MISSÃO" nas Opções quando aberto no mapa estratégico, no mesmo lugar do RETREAT da G9.8 (rodapé), pela rota B dos botões. Na batalha tática da campanha, o RETREAT existente passa a mostrar o mesmo aviso.
2. **Confirmação:** janela de confirmação nativa (`OriginApplication::openConfirmAlert`, a mesma da G9.8), com texto claro, por exemplo: "SE VOCÊ SAIR, PERDE ESTA MISSÃO. O PROGRESSO DO MAPA SERÁ APAGADO E CONTA UMA DERROTA." O texto exato depende do que a derrota realmente faz (C.4).
3. **Ação:** chamar o caminho de derrota existente, `WorldMap::finishMap(false, …)`. A janela `MapDefeatWindow` original aparece com RETREAT, RESTART e as demais opções, sem inventar um fluxo novo. O segundo `bool` de `finishMap` e o que `showEndMapWindow` faz com seus argumentos: ND, a ler antes.
4. **O que a derrota custa (a confirmar):**
   - o host reproduziu `finishMap` em ARM na N3: derrota = `mapLosses + 1` e progresso apagado;
   - no x86-64 o corpo não foi lido inteiro: ND;
   - recompensas: só na vitória (`completeMapOnDifficulty`);
   - território: o mapa volta ao início se o jogador escolher RETREAT na `MapDefeatWindow`.

### C.4 Riscos e como testar

- **Riscos:**
  - chamar `finishMap` fora da vez ou com janelas abertas (estado inválido, tela de resultado presa);
  - gravar o save no meio da troca;
  - REINFORCE pedir ouro (a G9.2b removeu a loja de ouro: o botão pode levar a uma loja que não existe).
- **Testar só em cópia isolada do perfil, com o jogo offline:**
  1. abrir uma missão de campanha;
  2. sair pelo botão;
  3. conferir a janela de derrota, o `data.fm` da cópia (progresso, contagem de derrotas) e a volta à seleção de mapas;
  4. reabrir o jogo e conferir o save;
  5. repetir com a opção de recomeçar.
- O backup automático da G12.1 (5 cópias) protege contra save corrompido.

### C.5 Etapas propostas

| Etapa | O que | Custo | Risco |
|---|---|---|---|
| C-1 | Leitura: corpo de `finishMap` e `showEndMapWindow` no x86-64; botões e textos da `MapDefeatWindow`; efeito do RETREAT tático na campanha | baixo | nenhum (só leitura) |
| C-2 | Botão "DESISTIR DA MISSÃO" no mapa, com confirmação, chamando `finishMap(false)` | médio | médio |
| C-3 | Aviso no RETREAT da batalha tática da campanha (e decidir se também conta como derrota) | baixo a médio | médio |
| C-4 | Testes em cópia e relatório | baixo | baixo |

Batalha rápida: o RETREAT da G9.8 já existe e já sai sem custo de campanha. Incluir o mesmo aviso nela só muda o texto. Decisão sua.

## Riscos gerais e o que não foi verificado

- **A:**
  - malhas múltiplas (mapas, veículos) não convertidas;
  - armas nos dummies, giro dos dummies e unidade de medida: ND;
  - importação em Unreal, Unity e SFM só por documentação (I);
  - termos de uso: página 404, licença ND.
- **B:** diagnóstico só por log; nada foi corrigido nem testado.
- **C:**
  - nada foi implementado;
  - o efeito do RETREAT tático numa batalha de campanha não foi testado;
  - `WorldMapScreen::onQuit` e o custo exato da derrota no x86-64: ND.

## Conferências

- **Perfis protegidos (`run/`, `profiles/`):** hashes de 27 arquivos antes e depois em `logs/g18/g18_0/`, iguais.
- **`kroma-studio`:** 28/28 iguais.
- **`E:\noble_portable`:** continua ausente.
- **APK e biblioteca:** só lidos.
- **Arquivos fora do projeto:** extrações em `E:\downloads\ref-tools\work-g18\`; scripts do estudo no scratchpad da sessão.
- Sem commit, push ou upload.
