# G7.12 — fechamento das pendências da G7.11

01/12/2026, 15:57–16:33. Sem commit, push ou upload. Só cópias do perfil.
Rótulos: **[C]** confirmado, **[I]** inferência, **[ND]** não determinado.

Executáveis: `build/g712loader.exe` `e843e1fc…` (novo, só a correção da queda); `g711loader.exe` `4e51ba38…` e `g77loader.exe` `ebadf65b…` preservados. Medidas com `logs/g712/g712diag.exe` (fontes em `logs/g712/src-diag`), salvo indicação.

| Tarefa | Critério | Resultado |
|---|---|---|
| 1. 5 min andando | sem queda, sem erro GL, memória estável | **passou** [C] |
| 2. Combate 2 min | 60 fps, nada acima de 20 ms | **não passou**: 59,5 fps, 29–31 quadros acima de 20 ms. Causa achada |
| 3. Fotos | fidelidade ou divergência | **não feita**: as fotos não chegaram |
| 4. Luzes pontuais | igual ou divergência registrada | **divergência registrada**: sem a cópia é que está errado [C] |
| 5. Custo da cópia | perto de 0,1 ms | **passou**: 0,10 ms [C] |
| 6. Queda ao fechar | causa; correção se baixo risco | **causa clara, corrigida** [C] |

## 1. Cinco minutos andando (W1)

`real`, High/High/Ultra, missão 1. O herói andou, girou, recuou e atirou durante cerca de 5 min (`ANDAR-W1.png`). Saída 0, 0 erro GL, 0 shader com falha.
- Memória privada: 1.620 MB no início, pico 1.780 MB aos 171 s, depois 1.656–1.687 MB até o fim. Conjunto residente: 549 MB.
- O último minuto ficou parado: a fila de comandos terminou.

## 2. Combate de 2 min

Duas execuções de 120 s com PresentMon: aproximação, rajadas, movimento e dano recebido (`COMBATE-F1.png`).

| | Executável | fps | mediana / p95 / p99 / máx (ms) | > 20 ms | > 33 ms | GPU |
|---|---|---|---|---|---|---|
| F1 | `g711loader` | 59,52 | 16,67 / 17,20 / 18,17 / 88,8 | 29 | 16 | 2,95 ms |
| F2 | diagnóstico | 59,51 | 16,67 / 17,17 / 17,77 / 82,1 | 31 | 16 | 3,06 ms |

Na execução F1 a moral do inimigo foi de 100% para 65%. Não é uma batalha até o fim.

**Causa dos quadros de 80 ms** [C], pelo tempo gasto em cada quadro:
- **A cada rajada, 32 envios de textura ASTC levam 56–57 ms.** São sempre as mesmas: `pvrc_gardner_a`, `_n+g+ao` e `_s` (a metralhadora do herói). O log mostra o jogo recarregando as três do arquivo toda vez que a arma volta a aparecer. O carregador as descomprime por software, na thread do jogo.
- Que o celular não sinta, por ler ASTC na placa, é [I].
- **Não é a cópia** (0,1 ms nesses quadros) **nem as sombras** (2–3 ms em todos os desenhos).
- Quadros de 30–70 ms no primeiro uso de um efeito: compilação e link de programas (10–40 ms). Somem depois.
- 20–33 ms avulsos: sem causa única (capturas de tela e desenhos de 10–20 ms, talvez compilação adiada pelo ANGLE) [I].

**Saída possível, não feita** (fora do pedido): guardar no carregador as texturas já descomprimidas e reutilizá-las. Custa memória; tira a repetição.

## 3. Fotos

Nenhuma imagem 1771, 1773, 1775 ou 1777 chegou. Procurei nas mensagens desta conversa (nenhuma imagem do usuário) e em Downloads, Imagens, Área de Trabalho, `E:\noblemen_pc_research`, `E:\Project noble` e `E:\downloads`. Só os nomes aparecem, no texto dos prompts. **Fidelidade com o celular: [ND].** Para comparar, elas precisam estar numa pasta do projeto.

## 4. Luzes pontuais (P2)

Noite (TOD 15003), mesma posição, rajadas de 26 capturas, duas com a cópia e duas sem (`LUZES-P2.png`).

| | Brilho do chão perto do herói (média / maior) |
|---|---|
| com a cópia | 34–37 / 38–42 |
| **sem a cópia** | **94 / 101** |

- **Com a cópia:** o clarão ilumina o chão em volta e enfraquece com a distância.
- **Sem a cópia:** o chão fica branco estourado, cortado em linha reta.
- As luzes existem nos dois casos; sem a cópia a distância até o chão está errada. [C]
- As luzes que sobram ao trocar LIGHTING no meio da batalha (G7.9) não foram testadas aqui.

## 5. Custo da cópia isolado

Cronômetro da GPU (`GL_EXT_disjoint_timer_query`) só em volta do `glBlitFramebuffer`, 1152×648, formato 0x84f9:
- **GPU:** média 0,102 ms, mediana 0,104 ms, pior p95 0,123 ms. São 51 janelas de até 600 cópias, em dois jogos.
- **CPU da chamada:** 0,06 ms. Pior quadro: 3,0 ms, uma vez, na criação da cópia [I].
- Os 0,25 ms da G7.11 eram a diferença do quadro inteiro. O que passa de 0,10 ms é a luz calculada com a profundidade certa [I]. Nada a corrigir no blit.

## 6. Queda ao fechar com OPTIONS aberto

**Reprodução** [C]: 3 em 3 (K1–K3) ao **tocar numa opção** e fechar o jogo com a tela aberta. Sem tocar, não cai. Por isso parecia intermitente na G7.8 e na G7.11.

**Causa** [C, Ghidra e execução]:
1. Ao sair, `~OriginApplication` destrói os objetos pendentes, entre eles a lista de opções.
2. `~GameOptionsList` (0x10e0510) vê que algo mudou e chama `Profile::saveProfile` (0x10e064b).
3. `Object::getSaveString` percorre as propriedades ligadas e lê `cardExperience.11002` ou `.11003`. O endereço já não é acessível.
4. Que seja a memória das cartas, liberada antes, é [I]. O endereço inválido e o nome da propriedade são [C].

É um defeito do jogo que o Android não mostra, porque lá o processo é morto [I].

**Correção** (`src/loader.cpp`, 12 linhas; `logs/g712/loader.cpp.diff`): só essa chamada (retorno 0x10e0650) e só com `engineExiting` ligado não grava. Todas as outras gravações seguem iguais.

| Teste com `g712loader` | Resultado |
|---|---|
| L1, L3 (`zero`), L2 (`real`): tocar e fechar | 3 × saída 0 |
| L4: aba CONTROLS, tocar e fechar | saída 0 |
| L5 e L6: mudar RESOLUTION e SHADOWS, CONTINUE, fechar, reiniciar em `saved` | gravou (2 e 4) |

**Consequência:** mudança não confirmada com CONTINUE pode não ir para o perfil ao fechar a janela. Antes ela também se perdia, com a queda.

## Erros meus

- Duas builds de diagnóstico falharam e um roteiro ficou cerca de 3 min esperando um processo que não existia.
- A primeira rodada passou do limite: o relatório parcial saiu por volta de 16:14, 17 min após o início.
- Apaguei restos da tentativa W1 que não chegou a abrir o jogo.
- No primeiro par de luzes (P1) só uma captura pegou o clarão; refiz como P2.

## Integridade

Perfil real: 5 arquivos iguais; `data.fm` `e25e4b51…`. Biblioteca, `g77loader`, `g711loader`, `platform.cpp`, `gl_gen.inc`, `build.sh`, `graphics.ini` e `controls.ini` iguais. Só `src/loader.cpp` mudou, pela tarefa 6. Nenhum AP, ouro, compra ou anúncio; `requestProducts` é a consulta automática de sempre, sem resposta. `device_memory` segue `zero`.

## Para decidir

1. Cache das texturas descomprimidas, para tirar os 80 ms a cada rajada.
2. Pôr as quatro fotos numa pasta do projeto.
3. Seguem da G7.11: `real` como padrão após o teste físico; recriar o contexto em High; LEVEL DETAIL no `ultra`.
