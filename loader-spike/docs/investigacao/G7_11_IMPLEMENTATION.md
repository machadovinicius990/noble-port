# G7.11 — cópia de profundidade, SHADOWS em `real`, padrão máximo e "só superfície"

01/12/2026, 15:05–15:45. Três rodadas; a primeira passou 2 minutos do limite de 15 antes do relatório parcial. Sem commit, push ou upload.
Rótulos: **[C]** confirmado por teste ou leitura, **[I]** inferência, **[ND]** não determinado.

Executável: `build/g711loader.exe` `4e51ba38…`. `g77loader.exe` `ebadf65b…` preservado. `run/graphics.ini` continua `device_memory = zero`.

## Resultado

| Critério | Resultado |
|---|---|
| Névoa e sombra do sol em `real` High/High/Ultra, batalha e mapa | **passou** [C] |
| Luzes pontuais | clarões do disparo e faíscas visíveis (`N4-b`, `N4-c`); sem par com e sem a cópia [ND] |
| SHADOWS Off a Ultra pelo menu, sem mensagem, em `real` | **passou** [C] |
| `zero` só com Off | **passou**; a mensagem do jogo aparece ao tentar [C] |
| Início no máximo (`ultra`) e volta ao perfil (`saved`) | **passou** [C] |
| Sem borrado em LIGHTING Low → High | **passou** [C] |
| Sem recarga de 2–6 s | **passou**: 0–16 ms na superfície; 170–390 ms no primeiro Low → High (programas) [C] |
| Materiais iguais em M7 e M10 | **passou** [C], com o limite abaixo |
| Toque e mouse no lugar com a superfície em 640×360 | **passou** (cliques por roteiro) [C] |
| Erros GL / shaders | 0 / 0 falhas [C] |
| 60 fps no pior caso | parado: 59,99. **Em combate: 59,32, com dois quadros de 79 ms** (causa [ND]) |
| Batalha de 5 min | sem queda, mas **parada** (meu roteiro não andou). O combate andando e atirando durou cerca de 1 min |
| Fechamento | 1 queda em 4 com o menu aberto; 0 sem o menu |
| Fotos 1771/1773/1775/1777 | **não chegaram** à conversa nem ao disco; fidelidade [ND] |

O fim do prompt chegou cortado em "mouse e HUD"; usei os critérios do ponto 2.2.

## 1. O que foi feito

**Cópia de profundidade** (`src/platform.cpp`, `dcopy`)
- Amostradores por programa guardados no link; a unidade vem do `glUniform1i`. Nenhum `glGetUniform` por desenho.
- Uma cópia por conteúdo: é refeita se houver *clear*, desenho que escreve profundidade, blit ou *invalidate* depois dela. Medido: 22.659 cópias em 23.503 quadros na batalha parada.
- Refeita ao mudar tamanho ou formato (1152×648, 960×540 e 640×360 testados). Descartada em `eglDestroyContext`, sem `glDelete`. Se o blit for recusado, volta ao caminho antigo e registra (recusa não ocorreu).
- Só com `_lightingSystem` = 1 e sem fetch. Formato 0x84f9, erro do blit 0.
- Vale também se LIGHTING for posto em High em `zero`.

**SHADOWS**: `install_g77` não altera mais os três testes de RAM. SOFT SHADOWS continua travada.

**`start_quality`**: `ultra` (padrão) ou `saved`, só em `real`. Nos dois `applyOptions` do início põe LIGHTING 1, RESOLUTION 2, SHADOWS 4.
- Iniciar em `ultra` **não altera o perfil**: depois, `saved` voltou a RESOLUTION Med e SHADOWS High. [C]
- Apertar CONTINUE no menu grava as escolhas da sessão, como sempre. Com `ultra`, isso grava os valores máximos por cima dos antigos. [C]

**"Só superfície"** (`src/loader.cpp`)
- GOT 0x16e0ca8 trocado, como pedido: marca `+0x3a4` = 1, original, marca = 0. Só age se a escala mudou (a marca desliga a saída antecipada do jogo).
- **Acréscimo necessário:** o evento não sai quando só LIGHTING muda. A mesma função é chamada depois de `applyOptions` se o sistema de luz mudou, na thread do jogo. O ponteiro do plugin vem de `createGraphicsSurfaceIfNecessary`, por um desvio de vtable. Sem isso o borrado ficaria.
- Vale em `real` e em `zero`. `+0x377` não foi preciso, nem testado.

## 2. Experimento

| Execução | Caminho | Troca | Materiais |
|---|---|---|---|
| C1 (`real`, M7) | só superfície | 0–16 ms | final igual ao início |
| C1 (Low → High só LIGHTING, RESOLUTION Low) | só superfície | 0–187 ms | nítido, HUD igual |
| C4 (`zero`, M10 começando em High) | só superfície | 0–172 ms | iguais |
| C5 (mesma, original) | contexto recriado | 4,0 e 6,6 s | defeito em a3 |

Três fatos novos [C]:
1. **RESOLUTION em High não recria nada**, nem no original: a escala da janela é fixa em 1,0. A demora só existia em Low.
2. **O defeito dos materiais vem de carregar o modelo em Low e depois subir para High**, com ou sem recriar o contexto (C2 e C3, `zero`). "Só superfície" evita o caso da recarga, mas não este. Em `real` + `ultra` os modelos carregam em High.
3. **Recriar o contexto já em High conserta os materiais** (C5-a4). Custo medido ali: 6,6 s. Não implementado.

## 3. Limites e defeitos que ficam

- **Queda ao fechar com OPTIONS aberto** (N2, `zero`), a mesma da G7.8: 1 em 4 (Q1 com `g77loader`, Q2 e N3 fecharam bem). Mecanismo lido na pilha [C]: no fechamento, `~GameOptionsList` aplica as opções e manda salvar o perfil; `GamePlayer::save` lê uma propriedade ligada a memória inválida. Que ela já tenha sido liberada é [I]. O `data.fm` da cópia manteve tamanho e data. Não corrigido.
- **Low com SHADOWS**: escuro, como decidido (B2-x4).
- **`zero` e LIGHTING High**: herói azul (fato 2).
- **LEVEL DETAIL está em LOW** no menu, nos perfis que abri. O pedido era só conferir; não mexi.
- **SHADOWS Low**: listras finas no metal, como na G7.9 (B2-S1).
- **Luzes pontuais que sobram** (etapa C): não testadas.
- Os dois quadros de 79 ms no combate: primeira compilação de programas é possível [I]; não fiz o par com e sem a cópia.

## 4. Medidas

| Cena, `real` High/High/Ultra | fps | GPU média |
|---|---|---|
| batalha, diagnóstico, cópia ligada / desligada (par 1) | 60,05 / 60,02 | 3,06 / 2,81 ms |
| par 2 | 59,99 / 59,99 | 1,81 / 2,82 ms (a placa mudou de clock; não comparo) |
| entregue, parado (3 janelas de 10 s) | 59,99–60,00 | 1,72–2,87 ms |
| entregue, combate | 59,32 | 3,58 ms |

Custo da cópia no par 1: **0,25 ms**, acima do 0,1 ms da G7.9. Inclui a luz agora calculada com a profundidade certa. [I]

## 5. Erros meus

- Em B1, SHADOWS e a ida e volta rodaram com a cópia desligada. Refiz em B2.
- Em C2 e C3 (M10) esqueci que `zero` começa em Low; refiz em C4 e C5.
- `G79_RAIN=0` não fixou o clima (choveu em C1 a C4); comparo só dentro da mesma execução.
- N3 ficou parada (comandos de tecla errados).
- N1 e N2 ficaram abertas ao mesmo tempo por um minuto.

## 6. Arquivos

- Alterados: `src/platform.cpp`, `src/loader.cpp`, `src/gl_gen.inc` (18 corpos viraram declaração), `build.sh`, `run/graphics.ini`. Diffs em `logs/g711/*.diff`; originais em `logs/g711/before/`.
- `tools/gen_gl.py` **não** foi alterado: gerar `gl_gen.inc` de novo desfaria os 18 itens.
- Build de teste: `logs/g711/g711diag.exe` (controles só em `logs/g711/src-diag`).
- Pares: `PAR-B2.png`, `PAR-mapa.png`, `SURF-C1.png`, `SURF-C1b.png`, `SURF-M10.png`, `SURF-M10b.png`, `MENU-N1.png`, `MENU-N2.png`, `BAT-N4.png`.
- Perfil real: 5 arquivos iguais; `data.fm` `e25e4b51…`. Biblioteca e `g77loader.exe` iguais. Sem AP, ouro, compra ou anúncio.

## 7. Para decidir

1. Teste físico de `g711loader.exe` com `device_memory = real`, e depois `real` como padrão.
2. Recriar o contexto em High ao subir de Low: conserta os materiais em `zero`, custa até 6,6 s.
3. Queda ao fechar com OPTIONS aberto: corrigir no carregador?
4. LEVEL DETAIL: entra no `ultra`?
5. As quatro fotos, numa pasta do projeto.
