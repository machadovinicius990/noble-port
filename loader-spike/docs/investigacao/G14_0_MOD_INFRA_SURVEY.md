# G14.0 — Levantamento para a infraestrutura de mods v2

13/12/2026. Somente leitura e testes em cópia isolada. Nenhum fonte alterado e nenhuma build nova.
Base: `build/g122c.exe` `105ac661…0263`, biblioteca `51ab41be…d43b`.
Rótulos: **C** confirmado (código, documento verificado ou medição), **I** inferido, **ND** não determinado. "Medido" = visto no jogo rodando.

## 1. Resposta curta

- **O jogo já tem o mecanismo de substituição.** Todo conteúdo passa por uma função, que procura primeiro no `patch.obb` e só depois no `main.obb` (C). Se o carregador montar um `patch.obb` virtual com os arquivos dos mods, não é preciso nenhum gancho novo no jogo.
- **Isso foi provado com a `g122c.exe` sem alteração**, trocando só o `patch.obb` numa pasta de teste:

| Tipo | Teste | Resultado |
|---|---|---|
| Textura | PNG xadrez no lugar de `pvrc_hero1_a` (ASTC) | **funcionou**: o motor leu o PNG; aparece na skin Noblewoman |
| Modelo | depósito de suprimentos com o `.fmb2` e o `.xml` do QG | **funcionou**: os dois depósitos viraram QG |
| Shader | `DL_Lighting.vsh` com tom azulado | **funcionou**: o mundo 3D mudou, a interface não; 0 falhas em 192 shaders |
| Texto | `noblemen1_en.csv` com três textos trocados | **não funcionou**: o inglês está dentro da biblioteca (§3.4) |
| ReShade 6.8.0 | ao lado do ANGLE | **funcionou**, com cor e profundidade (§5) |

- **O que trava uma conversão total é a lógica**: unidades, armas, cartas, campanha e número de mapas estão compilados na biblioteca (C).
- **Correção ao roadmap:** os modelos não têm esqueleto nem pesos de pele. A animação é por vértice (§4). A pipeline teórica de heróis precisa ser refeita nesse ponto.

## 2. Carga de arquivos

### 2.1 O caminho (C)

```
carregador: /vobb/main.obb e /vobb/patch.obb = faixas de bytes dos APKs do usuário (shims.cpp, sh_fopen)
jogo:       OriginReadFile::getNewFileHandle (0xbc4d60), por tipo de caminho
              0 recurso   -> patch.obb -> main.obb -> vazio
              1 documento -> pasta internal/
              2 absoluto  -> fopen
              3 asset     -> AAssetManager (run/<perfil>/assets/; nenhum uso visto nos logs)
```

Os dois OBB são ZIPs comuns, com 2.841 e 3 entradas, sem pastas. O motor aceita entradas comprimidas e sem compressão.
Modelos, texturas, sons, fontes, shaders, textos e cenas usam essa função ou a classe que a chama.

### 2.2 Onde dá para substituir

| Ponto | Vantagem | Problema | Parecer |
|---|---|---|---|
| **A. `patch.obb` virtual** montado em memória | nenhum endereço novo; ordem nativa; vale para tudo | refazer o índice do ZIP na abertura | **recomendado** |
| B. Gancho em `getNewFileHandle` | arquivo solto, troca durante o jogo | endereço novo e objetos C++ do jogo | só se A não bastar |
| C. Nas chamadas GL/OpenSL | nenhum contato com o arquivo | o nome do arquivo já se perdeu | não |

### 2.3 O que impede hoje

1. O tamanho do `patch.obb` é fixo no código (35.378 bytes, `loader.cpp:1541`). O teste só coube porque usei arquivos pequenos. (C)
2. **`filelist.txt`**: nomes novos precisam entrar nessa lista. Ela decide se um arquivo "existe" e qual variante é usada. Substituir um nome existente não exige mexer nela. (C)
3. Variantes: `@2x`, `@4x`, `lq_`, `mq_`, `hit_`. O mod tem de trocar a que o jogo escolhe. (C)
4. A API v1 só aceita mod com `mod.dll`; falta o mod só de arquivos. (C)
5. Os arquivos são lidos na abertura ou na entrada da cena. Troca com o jogo aberto: ND.

## 3. Formatos

| Conteúdo | Onde fica | Quem lê | Documentado | Conversor hoje |
|---|---|---|---|---|
| Modelos `.fmb2` (560) | OBB | `Fmb2Collection` | sim, `docs/PHASE92_FMB2_FORMAT.md`; alguns campos ND | só leitor (`host/src/Fmb2.cpp`) |
| Materiais e clipes `.xml` (560) | OBB | `applyMaterialsFromXml` | em parte | editor de texto |
| Texturas `.ktx` ASTC (797) | OBB | `TextureData` | sim, `PHASE94` | `astcenc` lê e grava; falta o invólucro KTX. **PNG é aceito direto** |
| Sons `.wav` (494), músicas `.ogg` (7) | OBB | `ISoundLoader` | sim, G10.2 | qualquer editor |
| Textos `.csv` (320) | OBB **e biblioteca** | `Text` | sim, G9.3c | planilha, só para outros idiomas |
| Cenas, navegação e cobertura | `civilwar.origin` (texto) + `.fmb2` | `SdkData`, `NavMesh`, `ZoneMap` | sim, `PHASE102B` | só leitor |
| Shaders (52) | OBB | `OgShader` | G7.9, G7.10, NI-06 | editor de texto |
| Fontes (16) | OBB | `FontLibrary` | formato comum | — |
| Unidades, armas, cartas, prédios, campanha | **biblioteca** | `UnitData::init`, `WorldMap::init` etc. | em parte | não há arquivo |

### 3.1 Texturas
- PNG funciona quando a entrada ASTC sai do `filelist.txt` e entra a PNG (medido). O carregador pode fazer isso sozinho.
- Nesta máquina o ASTC já é descomprimido no envio, então PNG não deve custar mais memória de vídeo (I). Mipmaps do PNG: ND.
- Ícones da interface ficam em folhas (atlas), com a posição de cada um na biblioteca. Troca-se a folha inteira, sem mudar as posições. (C)
- Relevo, brilho e oclusão vão juntos numa textura, `*_n+g+ao` (C).

### 3.2 Modelos
- O motor também sabe ler **`.fmb2json`**, o mesmo modelo em texto: materiais, faces, posição, normal, tangente e UV (C, pelo código). Nenhum arquivo do pacote usa isso e não testei. Se funcionar, o exportador do Blender fica bem mais simples. É o primeiro experimento da G14.3.
- Existe leitor de animação por ossos (`BoneAnimation`), sem nenhum arquivo no pacote. Se é utilizável: ND.

### 3.3 Áudio
- WAV e OGG passam pelo mesmo caminho (C). **Não testei a troca de um som.** Os que o jogo usa: 22,05 e 44,1 kHz, mono ou estéreo.

### 3.4 Textos
- O inglês é gravado pela própria biblioteca na abertura. O CSV só é lido quando o idioma muda para outro (C: `Text::setLanguage` sai sem fazer nada se o idioma é o mesmo; medido: CSV inglês ignorado).
- Dois caminhos: o gancho em `Text::get`/`getFor` que já existe (G9.3d), lendo uma tabela do mod; ou liberar os outros idiomas, hoje travados porque o carregador devolve a lista de idiomas vazia. O segundo também habilitaria o **português original** (I).

## 4. Heróis novos: o que o motor exige

- **Corpo:** `character1.fmb2`, 11 MB, com 517 poses da malha inteira (C). Um modelo novo pode ter outra contagem de vértices, mas precisa trazer todas as poses (I).
- **Clipes:** 91 nomes com quadro inicial e final, no `.xml` (C). O código chama os clipes pelo nome. Quais são obrigatórios: ND.
- **Pontos de apoio:** 7 (cabeça, tronco, mãos, pés, sabre), em cada pose. A arma se prende neles (C).
- **Hitbox:** arquivos `hit_character1*` (C). Uso exato: ND.
- **Skins:** vi quatro (Nobleman, Noblewoman, Veteran, Gearman). Mudar `pvrc_hero1_a` mudou só a Noblewoman (medido); as outras usam outras texturas do mesmo corpo (I).
- **Armas:** o id define modelo, dano e animação, dentro da biblioteca (C).

| Nível | O que é | Dificuldade |
|---|---|---|
| 1 | Textura nova numa skin existente | baixa; funciona com a G14.1 |
| 2 | Corpo novo no lugar de uma skin, com as mesmas animações | alta; exige exportador |
| 3 | Corpo novo com animações próprias | alta; mesma ferramenta e muito mais arte |
| 4 | Herói **a mais** na lista | muito alta; a lista está na biblioteca (ND) |

Reaproveitável: animações, pontos, hitbox, armas e UV. No Blender pode-se usar um esqueleto para trabalhar; o exportador grava as poses prontas.

## 5. Pós-processamento

### 5.1 ReShade (medido, em cópia)
- **Ao lado do executável não carrega.** O ANGLE procura o `dxgi.dll` na própria pasta, hoje a do Steam.
- **Numa pasta `angle/` própria, com o ReShade como `dxgi.dll`, carrega**, compila o efeito e aplica. A `g122c` já aceita `angle/` ao lado da pasta de execução.
- A profundidade chega ao efeito (as formas aparecem), mas com contraste muito baixo; precisa de ajuste por cena.
- Redimensionar a janela de 1280×720 para 1600×900 não quebrou.

Limitações:
1. **O efeito cobre também a interface.**
2. Exige cópia própria do ANGLE. Isso já é item da G13.
3. A captura interna do carregador não mostra o efeito.
4. Não testei: batalha, Alt+Enter, menu do ReShade, conflito de teclas, desempenho e outras placas de vídeo.

O download foi do site oficial (`ReShade_Setup_6.8.0.exe`, SHA-256 `207aea16…c0b4`). Extraí sem instalar. A assinatura é do próprio autor, e o Windows não a valida. Busca de atualização desligada.

### 5.2 Passo próprio do carregador
- **Cor e clima já são possíveis só com shader** (§1), sem cobrir a interface. O jogo já tem saturação, névoa e desfoque de profundidade nos próprios shaders.
- Para oclusão, contorno ou nitidez, o carregador teria de oferecer: um ponto depois do 3D e antes da interface; cor e profundidade como texturas; tamanho, câmera e tempo; e salvar e restaurar o estado do GL.
- A G7.11 já copia a profundidade, mas só com LIGHTING High, e a cópia existe durante a luz. Teria de ser refeita no fim do 3D. O ponto exato de separação entre 3D e interface foi usado na G9.9f (`Layer2D::render`) (C).

## 6. Conversão total

| Troca por arquivo | Está na biblioteca |
|---|---|
| modelos, texturas, sons, músicas, fontes, shaders | vida, dano, custo e armas das unidades |
| cenário, navegação e cobertura dos 11 campos existentes (I) | quantidade e lista de campos |
| folhas da interface, sem mudar posições | disposição das telas e menus |
| textos, por gancho | cartas, prédios, IA, economia |
| | campanha: 28 mapas, 4 dificuldades, objetivos, tutorial |

- Uma conversão **visual e sonora completa** é possível. Uma com **regras novas** exige uma API de tabelas, campo por campo.
- **Ids novos** (unidade, arma, mapa) não são viáveis sem mudar listas fixas. A regra realista é substituir os existentes (I).

## 7. Manifesto e ordem de carga (proposta)

```ini
[mod]
id = winter_uniforms
name = Uniformes de inverno
version = 1.2
api = 2
type = assets            ; assets | shader | text | code | conversion (pode listar vários)
game = 51ab41be          ; biblioteca aceita; vazio = qualquer uma suportada
requires = base_textures >= 1.0
load_after = outro_mod
conflicts = old_uniforms
save = shared            ; shared | separate | own

[settings]
```

```
mods/<id>/mod.ini
mods/<id>/mod.dll        ; só para type = code
mods/<id>/assets/...     ; nome igual ao do jogo; subpastas só para organizar
mods/<id>/text/en.csv    ; key,translation
```

- **Compatível com a v1:** `mods.ini` não muda; `api = 1` continua exigindo `mod.dll` e funcionando igual. Campos novos só valem com `api = 2`.
- **Ordem:** a do `mods.ini`, ajustada por `requires` e `load_after`. Ciclo ou dependência ausente desliga o mod, com aviso. Para o mesmo arquivo, **o último vence**.
- **Conflitos:** uma linha no log por arquivo disputado, com quem perdeu e quem venceu, e um resumo. `conflicts` desliga o segundo. Textos conflitam por chave, não por arquivo.
- **Desativação:** `off` no `mods.ini`. O `disabled.txt` automático depois de queda só identifica DLL; para arquivos, a proposta é conferi-los antes e recusar o inválido, usando o original.
- **Validação:** nome existente no pacote (ou `new =` declarado), cabeçalho do formato, limite de tamanho e nenhum caminho fora da pasta.

## 8. Riscos

| Risco | Avaliação | Como tratar |
|---|---|---|
| **Legal** | Mod com arquivo do jogo, mesmo editado, distribui material de terceiros. Meus containers de teste contêm arquivos do jogo e são só locais | Só arte própria; ferramentas leem o APK do usuário; shaders como diferença (patch), não arquivo inteiro; verificador que recusa arquivo idêntico ao original. Não é parecer jurídico |
| **Segurança** | DLL tem acesso total ao PC. Arquivos são menos perigosos, mas os leitores do jogo não conferem tudo (I) | Mod sem DLL como padrão; aviso claro em `code`; validar antes de entregar |
| **Desempenho** | PNG grande, modelo pesado e pós-processamento | Limites e medição por mod; modelos são redesenhados nas sombras |
| **Estabilidade** | Clipe ou ponto de apoio ausente pode derrubar o jogo (I) | Validador de modelos comparando com o original |
| **Saves** | Arte não entra no save (I). Regras mudam o progresso | `shared` só para arte, som, texto e shader; o resto em perfil separado. Conversão com perfil próprio |
| **Versão do jogo** | Ganchos dependem desta biblioteca | Arquivos sobrevivem melhor que DLLs |

## 9. Etapas propostas

| Etapa | Conteúdo | Custo | Risco | Prioridade |
|---|---|---|---|---|
| **G14.1** | `patch.obb` virtual, manifesto v2, mod sem DLL, log de conflitos, validação básica | médio | baixo | **1** |
| **G14.2** | Textos por chave (inglês) e liberação dos outros idiomas | baixo a médio | baixo | 2 |
| **G14.3a** | Ferramenta: listar e extrair do APK do usuário, criar e conferir um mod | médio | baixo | 3 |
| **G14.3b** | Experimento `.fmb2json` e exportador/importador para o Blender | alto | médio | 4 |
| **G14.4a** | Guia do ReShade com `angle/` próprio | baixo | baixo | 5 |
| **G14.4b** | Passo próprio de pós-processamento, antes da interface | médio a alto | médio | 6 |
| **G14.5** | API v2 de tabelas: unidades e armas primeiro | alto | médio a alto | 7 |
| **G14.6** | Campos de batalha editáveis e perfil de conversão | alto | alto | 8 |

O que cada mod ganha:

| Tipo | 14.1 | 14.2 | 14.3 | 14.4 | 14.5 | 14.6 |
|---|---|---|---|---|---|---|
| Texturas | **funciona (PNG)** | | extração | | | |
| Áudio | **deve funcionar (I)** | | extração | | | |
| Textos | | **funciona** | | | | |
| Modelos e heróis | troca entre modelos do jogo | nomes | **modelo próprio** | | atributos | |
| Pós-processamento | **cor e clima por shader** | | | **efeitos completos** | | |
| Conversão total | arte e som | história | corpos | visual | regras | mapas e perfil |

A G14.1 sozinha entrega a maior parte do valor, sem endereço novo do jogo.

## 10. Decisões para você

1. Aprovar a G14.1 com o `patch.obb` virtual (opção A)? Recomendo sim.
2. Mods só de arte, som, texto e shader podem usar o perfil normal (`save = shared`)? Recomendo sim. Hoje qualquer mod usa `run/data-mods/`.
3. Shaders distribuídos como diferença, e não arquivo inteiro? Recomendo sim.
4. Corrigir no `ROADMAP.md` a pipeline de heróis (sem esqueleto nem pesos)? Não mexi no arquivo.

## 11. O que não verifiquei

- Troca de som, fonte, cena de batalha e `.fmb2json` no jogo.
- Qualquer substituição dentro de uma batalha.
- Vários mods juntos, arquivos grandes e tempo extra de abertura.
- Se existe herói extra viável e quais clipes são obrigatórios.

## 12. Testes e integridade

- Sete execuções em cópias de perfil (`logs/g14/g14_0/copy-*`), com `--audio-null` e entrada por roteiro: T1 (textura, modelo, texto), T2 a T4 (shaders), R1 a R3 (ReShade). **T2 e T3 não mostraram efeito**: alterei shaders que não eram usados naquela tela (`DL_AdvancedLight3_DDO.fsh` e `IncludeDLFragmentFooter.vsh`).
- Evidências: `logs/g14/g14_0/shots/`, `run-*.log`, `mkpatch.py` (monta o container de teste).
- `cwd-*` guarda arquivos do jogo, do ANGLE do Steam e do ReShade. **Não distribuir.** Podem ser apagadas.
- Iguais antes e depois: 142 arquivos (executáveis, `controls.ini`, `startup.ini`, `graphics.ini`, `mods.ini` e `data.fm` reais) e `kroma-studio` 28/28. Biblioteca e os dois APKs de dados conferem com os hashes registrados. Nenhum processo do jogo aberto. Sem commit, push ou upload.
