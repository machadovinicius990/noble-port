# G7.13 — cache de texturas da metralhadora e LEVEL DETAIL no `ultra`

01/12/2026, 18:46–19:25. Sem commit, push ou upload. Só cópias do perfil.
Rótulos: **[C]** confirmado, **[I]** inferência, **[ND]** não determinado.

Executável: `build/g713loader.exe` `003c354a…`. `g712loader` `e843e1fc…`, `g711loader` e `g77loader` preservados.

| Critério | Resultado |
|---|---|
| Ganho de ~80 ms por rajada | **passou**: os quadros de 80 ms sumiram [C] |
| Nenhum quadro acima de 20 ms em rajadas, 60 fps | **quase**: 59,98 fps em 120 s, 15 quadros entre 20 e 32,7 ms (0,2%) [C] |
| LEVEL DETAIL no máximo com `ultra` | **passou** (2, NORMAL) [C] |
| LEVEL DETAIL volta ao perfil com `saved` | **passou** (1, LOW) [C] |
| Memória | **sem aumento medível** [C] |
| Hashes, perfil, AP e ouro | iguais, nada gasto |

## 1. Texturas

**Correção do enunciado:** os 56 ms da G7.12 eram a soma das três texturas, não de cada uma.

**Onde:** `pvrc_gardner_a`, `_n+g+ao` e `_s`. A descompressão fica em `src/platform.cpp` (`sh_glCompressedTexImage2D` e `SubImage2D`), não em `loader.cpp`; por isso `platform.cpp` também mudou.

**Passo A: cache pedido** (`acache`, `platform.cpp`)
- A chave são os bytes comprimidos, comparados por inteiro, mais formato e tamanho. Conteúdo ou tamanho diferente vira outra entrada. O nome não chega a esse ponto; o conteúdo o substitui.
- Guarda só imagens de quadros com até 96 envios (telas de carga têm centenas). Limite de 256 MB; sai a menos usada.
- Resultado (D1): **56 → 2,2 ms** por rajada. O quadro caiu de 80 para **26 ms**, ainda acima de 20. O resto é o jogo relendo o arquivo (`inflate`) e reenviando a imagem.

**Passo B: não descarregar** (`loader.cpp`, `g713_texture_load`)
- `TextureData::release` (0xbb4450) não descarrega quando o byte `+0xc8` está ligado. É o mesmo byte que `TextureManager::cache(nome)` do jogo liga. [C, Ghidra]
- Depois de `TextureData::load`, o carregador liga esse byte só em `pvrc_gardner_*`. O jogo as carrega já na tela de carga da batalha; antes as largava em seguida.
- Resultado: de 48 cargas em D1 para **3**. A primeira rajada também não descomprime mais.
- Com o passo B, o cache do passo A teve **0 acertos** em jogo (24 imagens, 17,7 MB). Ficou como reserva. Vale para outra arma que se comporte igual, o que não testei [ND].

## 2. Medidas

**Combate de 120 s** (mesmo roteiro da G7.12; `real`, máximo):

| | fps | > 20 ms | > 33 ms | pior |
|---|---|---|---|---|
| G7.12, F1 | 59,52 | 29 | 16 | 88,8 ms |
| só o cache, D1 (diagnóstico) | 59,92 | 39 | 5 | 43,0 ms |
| cache + marca, D2 (diagnóstico) | 59,95 | 16 | 4 | 36,2 ms |
| **entregue, E1, sem capturas de tela** | **59,98** | **15** | **0** | **32,7 ms** |

Em D2 os 4 quadros acima de 33 ms são das minhas capturas de tela. E1 rodou sem elas durante a medida.

**Pior caso, 10 s, quatro rajadas:**

| | Quadros acima de 20 ms | Memória privada / residente |
|---|---|---|
| M1 `g712` | 81,0 e 82,0 | 1.670 / 461 MB |
| M4 `g712` | 20,0; 38,5; 40,2; 42,9; 80,7; 81,1 | 1.665 / 460 MB |
| M2 `g713` | 21,1; 21,9; 42,8; 45,4 | 1.668 / 495 MB |
| M5 `g713` | nenhum | 1.656 / 479 MB |
| M3 `g713`, `saved` | 20,0 (arredondado); 40,4 | 1.606 / 465 MB |

- **Os 80 ms sumiram** em todas as execuções com `g713`.
- Os de 40 ms ocorrem também em `g712` (M4). Em D2 são **compilação de programas no primeiro uso de um efeito** (7–49 ms de link). [C em D2; I nas outras]
- Quadros avulsos de 20–26 ms: o amostrador mostra de 5 a 6 ms da espera normal do quadro e trabalho espalhado. Um deles foi o compilador do D3D. Sem causa única.
- Memória residente: +18 a +34 MB; privada: igual (a diferença fica dentro da variação).
- M2 e M5 já incluem LEVEL DETAIL no máximo. O uso médio da placa em combate foi 4,09 ms (G7.12: 2,95 ms).

## 3. LEVEL DETAIL

- É `Game3DEnvironment::groundPropLevel`, com três valores. **0** desliga os objetos do chão, **1** usa metade da densidade, **2** usa a densidade cheia. Não há teste acima de 2: **o máximo é 2 (NORMAL)**. [C, 0x10bcce0 e 0x10bd600]
- Não é opção de `IGraphics`; o jogo a salva com o perfil. Por isso, além de pôr 2 no início (quando o perfil já foi lido), o carregador grava o valor **do perfil** em `GamePlayer::save` enquanto o menu não a mudar. Se o menu mudar, vale a escolha.
- Só com `real` + `ultra`.

| Teste | Valor |
|---|---|
| L1: `ultra`, perfil em LOW | 2; menu mostra NORMAL |
| L2: `saved` depois de `ultra` e CONTINUE sem tocar nela | 1 |
| L3: `saved` depois de uma batalha inteira do roteiro em `ultra` | 1 |
| L4: `ultra`, toque no menu (NORMAL → OFF) | 0 |
| L5: `saved` depois de L4 | 0 |
| L6: `zero` | 1 |

**Diferença de comportamento:** CONTINUE sem mudar nada grava LIGHTING, RESOLUTION e SHADOWS no máximo (G7.11), mas **não** grava LEVEL DETAIL. Foi o que o critério de voltar ao perfil pediu.

**Limite:** quem tiver NORMAL por causa do `ultra` e quiser gravá-lo precisa dar a volta no menu (OFF, LOW, NORMAL).

## Outras conferências

Fechar com OPTIONS aberto (K1): saída 0. 0 erro GL nas execuções de diagnóstico; 0 shader com falha.

## Erros meus

- Um heredoc falhou e tive de regravar os arquivos. Nada foi aplicado pela metade.
- O amostrador do diagnóstico caiu uma vez (S3), lendo além da pilha. Só a build de diagnóstico.
- S1 e S2 rodaram uma build sem o amostrador, porque a compilação tinha falhado.
- No fim, li ao contrário uma comparação de hashes e achei que `loader.cpp` tinha voltado atrás; não tinha.
- Rodadas: 18:46–19:01, 19:01–19:12, 19:12–19:25.

## Integridade

Perfil real: 5 arquivos iguais; `data.fm` `e25e4b51…`. Biblioteca, executáveis anteriores, `gl_gen.inc`, `shims`, `build.sh`, `graphics.ini` e `controls.ini` iguais. Mudaram `src/loader.cpp` e `src/platform.cpp` (diffs em `logs/g713/`). Nenhum AP, ouro, compra ou anúncio. `device_memory` segue `zero`.

## Para decidir

1. **Compilação de programas no primeiro uso** (travadas de 25 a 100 ms no primeiro contato): guardar os programas compilados entre execuções, se o ANGLE permitir. Não investigado.
2. O cache do passo A: manter como reserva ou retirar (0 acertos depois do passo B)?
3. Seguem abertos: fotos, teste físico e `real` como padrão, recriar o contexto em High.
