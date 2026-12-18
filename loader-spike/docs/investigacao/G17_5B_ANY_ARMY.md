# G17.5b — O modo MACHINIMA funciona com qualquer exército

Data: 2026-12-15. Build de trailer, sob `-DG15_TRAILER`.

**Entregue para teste físico, sem aceite.**

Rótulos: C = medido ou lido no binário; I = inferido; ND = não determinado.

## 0. Resumo

- **Build:** `build/g175b.exe`, SHA-256 `7844b398625bc65afb1d50eefc2e8861c5ca811d6d86a764f7cc34cd1e1ee363`. É a `g175` + `-DG175B`, com o arquivo novo `src/g175b_scene.cpp` no lugar de `src/g175_scene.cpp`.
- **Sem mudança em builds anteriores:**
  - nenhum outro fonte foi alterado; o `build.sh` só ganhou o bloco `OUT=g175b`;
  - por isso as builds anteriores ficam idênticas após o pré-processador;
  - `build/g175.exe` continua `7af9237e…`.
- **Sem IA desde o primeiro quadro (C):**
  - no modo MACHINIMA a IA fica desligada antes da cena e sem ela;
  - vale com ou sem arquivo de cena, com arquivo vazio, velho ou cheio de erros;
  - em todas as 13 sessões de teste: 0 decisões de IA de esquadrão e 0 de soldado por segundo, inclusive antes da cena começar (estado "off").
- **A cena não é mais recusada (C):**
  - ator sem esquadrão em campo, tropa desconhecida, chave ou seção desconhecida, ação inválida, alvo inválido, "apos" sem nome e ator repetido viram avisos com a linha do arquivo;
  - a linha (ou o ator e suas ordens) é pulada e a cena roda com o resto.
- **Avisos na tela (C):**
  - faixa âmbar na barra: "AVISO: LINHA n: motivo (+N AVISOS NO LOG)", com os botões LIMPAR ROTEIRO e IGNORAR;
  - LIMPAR pede um segundo clique (CONFIRMAR), guarda o arquivo em `.bak` e deixa só a parte `[cena]`;
  - IGNORAR esconde a faixa e não toca no arquivo.
- **O arquivo do seu teste físico** (`profiles/trailer/cena_g172.ini`, copiado, com as suas tropas):
  - antes: cena recusada e IA rodando;
  - agora: cena ligada com 57 atores, sem IA, dois avisos (`a_cavalaria_1` e `a_antiaereo_1` ausentes).
- **Correção de um erro meu na G17.5:**
  - a tela SCENE **aceita** clique simulado;
  - eu clicava nas coordenadas da captura (superfície do jogo), não nas da janela, que nesta montagem é ~7,9% menor;
  - com a conversão certa, DESERT, MACHINIMA, TROOPS e START funcionaram por clique (C, sessão D2 e configurações C01 e C09).

## 1. Correções

| # | Pedido | Feito (C, pelo código e pelo log) |
|---|---|---|
| 1 | IA desligada desde o 1º quadro, independente da cena | Nos ganchos `Squad::gameUpdate`, `CWModel::updateAI`, `canAttack`/`useWeapon`, atualização do soldado, reforços, reservas, aniquilação e moral, a condição passou de "cena ligada" para "modo MACHINIMA nesta batalha". Os contadores zeram ao entrar na batalha. A cena tenta começar sozinha aos 20 quadros e de novo a cada 2 s, se não conseguir. |
| 2 | Cena nunca recusada por ator ausente | Antes de montar a cena, cada ator do roteiro é procurado em campo. Ausente, repetido ou com esquadrão morto e sem `posicao`: aviso e o ator sai com suas ordens. Os esquadrões de campo viram atores automáticos (`a_tropa_n`, `i_tropa_n`). Ordens com ligação quebrada são puladas uma a uma, com aviso. |
| 3 | Erros em tela, com linha e motivo | Faixa de aviso na barra, mais o log `G17.5b WARNING: linha n: motivo`. Recusas que restam (sem Nobleman em campo, batalha já terminada) vão para a linha de estado da barra. |
| 4 | Arquivo velho: limpar ou ignorar, sem apagar sem confirmação, `.bak` antes | LIMPAR ROTEIRO em dois cliques; `.bak` numerado (`.bak`, `.bak.1`…) feito antes, recusa se não conseguir; troca atômica do arquivo. IGNORAR não toca no arquivo. |
| 6 | Manter o resto da g175 | Mantido: marcadores, linhas, régua, gravação e navegação, RESET, H. Medido em §3. |

## 2. Configurações testadas

Todas em cópia isolada do perfil, offline, `--audio-null`, monitor 2, 1920×1080, mapa *campo aberto* salvo onde indicado. Entrada simulada pelo canal de teste (cliques e teclas postados na janela).

Em todas as configurações, sem exceção:
- `SCENE ON` (a cena ligou);
- barra, linha do tempo e marcadores presentes;
- IA = 0 de esquadrão e 0 de soldado em todos os segundos, ao vivo e antes da cena.

| # | Configuração | Arquivo de cena | Atores em cena | Avisos | Marcadores | Quadros/s, CPU |
|---|---|---|---|---|---|---|
| C01 | Só infantaria (4 × 4); MACHINIMA ligado **por clique** na SCENE | nenhum | 52 | 0 | 0,0 px | 49–60, 57–69% |
| C02 | Só cavalaria (3 × 3) | vazio (`[cena]`) | 34 | 0 | 0,0 px | 49–60, 61–77% |
| C03 | Só gatling (3 × 3) | nenhum | 10 | 0 | 0,0 px | 52–60, 51–67% |
| C04 | Mistura (infantaria, cavalaria, gatling, landship × prisioneiro, elefante, agar) | nenhum | 39 | 0 | 0,0 px | 47–60, 68–82% |
| C05 | Só um lado: inimigos removidos no início do roteiro (`some`) | `noenemy.ini` | 36 (fica 1 inimigo: o herói) | 0 | 0,0 px | 49–58, 57–59% |
| C06 | Zero tropas aliadas: aliados removidos (`some`) | `noally.ini` | 37 (ficam 4 aliados: heróis/oficiais) | 0 | 0,0 px | 49–60, 54–67% |
| C07 | Barcos, mapa *porto* (brigue 1038 × barco batedor 1037) | nenhum | 30 (barcos no campo, C) | 0 | 0,0 px | 50–60, 61–69% |
| C08 | Sem nenhuma tropa: os dois lados removidos | `notroops.ini` | 30 (ficam 5: heróis) | 0 | 0,0 px | 50–60, 60–64% |
| C09 | **O arquivo do seu teste**, com as suas tropas (`infantaria:4, agar` × `prisioneiro:4`); MACHINIMA por clique | cópia de `profiles/trailer/cena_g172.ini` | 57 | 2: linhas 32 e 62, atores ausentes | 0,0 px | 48–60, 66–77% |
| C10 | Arquivo cheio de erros (chave, seção, tropa, ação, alvo, "apos", ator repetido, ator ausente) | `bad.ini` | 35 | 9, cada um com a linha; faixa visível (captura `C10-run-bar.png`) | — (sem `teste_ui`) | 50–60, 63–68% |
| W1 | Arquivo do seu teste: LIMPAR ROTEIRO, CONFIRMAR | idem C09 | 56 depois de limpar | 0 depois | — | — |
| W2 | Arquivo do seu teste: IGNORAR | idem C09 | 57 | faixa escondida; arquivo igual, sem `.bak` | — | — |
| M1 | 80 atores (77 soldados), 50 tomadas, câmera andando (`camera_teste`) | `m80.ini` | 76 + herói | 0 | 0,0 px em 170 s | 53–57, 96–99% |

Limites declarados:
- **"Só um lado" e "zero tropas de um lado":** a TROOPS não aceita lista vazia; vira sorteio, regra da G15.8a (C). Por isso esses casos foram montados removendo os esquadrões no começo do roteiro. Os heróis e oficiais de cada lado ficam, porque são postos pelo jogo.
- **"Sem nenhuma tropa":** do mesmo jeito, ficam só os heróis.
- **W1 (C):**
  - `.bak` idêntico ao arquivo original (comparação byte a byte);
  - o arquivo novo contém só `[cena]` e `origem`;
  - 99 linhas de `[ator]` saíram;
  - a cena recomeçou sozinha.

## 3. Medições

- **a. IA por segundo:** 0 execuções de esquadrão e de soldado em todos os segundos das 13 sessões (cerca de 250 linhas de contagem). Ordens 0; reforços 0.
- **b. 80 atores, 1080p (M1, 77 soldados):**
  - 53,2–56,5 quadros desenhados/s, CPU 96–99%;
  - 50 tomadas, todas com desvio de posição 0,000 em relação à tomada 1 e 76/76 vivos;
  - reinício: mínimo 94 ms, mediana 101 ms, máximo 127 ms;
  - modelos (77), "other" (250) e entradas de esquadrão (152) iguais em todas as tomadas;
  - efeitos +1 por tomada (18 → 67): defeito anterior, igual na G17.3c, G17.4 e G17.5, não corrigido;
  - memória +14,2 MB da tomada 2 à 50.
- **c. Marcadores com a câmera andando:**
  - M1: 170 janelas de 1 s, todas com 0,0 px de erro médio e máximo e 0,0 saltos/s;
  - C01–C09: idem nas janelas medidas.

Comparação com a g175 na mesma cena de 77 soldados: 51–59 quadros/s e CPU 95–100% na G17.5. Não há diferença visível.

## 4. Como testar fisicamente

```powershell
cd E:\noblemen_pc_research\loader-spike
.\build\g175b.exe --monitor 1
```

1. No mapa, SKIRMISH abre a tela SCENE. Escolha qualquer exército em TROOPS e clique em "MACHINIMA (M)" até ficar dourado (SIM). START.
2. Ao entrar na batalha, **ninguém deve se mexer sozinho**, nem antes de abrir o Diretor.
3. F3 abre o Diretor: a barra, a linha do tempo e os marcadores aparecem.
4. Com o seu `cena_g172.ini` antigo (já está no perfil de trailer), aparece uma faixa laranja na barra: "AVISO: LINHA 32: ATOR A_CAVALARIA_1…".
   - IGNORAR esconde a faixa.
   - LIMPAR ROTEIRO pede CONFIRMAR, guarda `cena_g172.ini.bak` e recomeça a cena só com as tropas em campo.
5. Dê ordens (marcador → ANDAR → chão), RODAR, e use a régua como na G17.5.

Falha seria:
- algum soldado agindo sozinho;
- nada aparecer depois do F3;
- a faixa não aparecer com o arquivo antigo;
- o `.bak` não ser criado.

## 5. Riscos

- **A IA fica desligada a batalha inteira no modo MACHINIMA**, mesmo se a cena não começar. É o pedido. Se não houver Nobleman em campo (nunca visto), aparece "A CENA NAO COMECOU" e ninguém age até sair da batalha.
- **LIMPAR reescreve o arquivo da cena:**
  - faz `.bak` antes e recusa se não conseguir;
  - comentários e linhas fora de `[ator]` ficam;
  - os atores com ordens dadas pelos botões também saem: a escolha de limpar é sua, com confirmação.
- **Ordens puladas:** uma ordem dependente ("apos") de uma ordem pulada também é pulada, com aviso próprio.
- **Barcos:** não testei ordens de movimento para eles.

## 6. O que não foi verificado

- **Teste físico:** mouse e teclado reais, tela cheia, som.
- **Proporções:** 16:10 e outras resoluções.
- **Ordens:** ordens dadas nos botões nas configurações novas (C02–C08 só ligaram a cena e rodaram).
- **Reprodução:** régua, gravação e navegação não foram repetidas em todas as configurações. Medidas na G17.5 com o mesmo código, e sem mudança nesse caminho (C, pelo diff).
- **Elefante e landship:** ordens de movimento.

## 7. Parte C da G18.0 — leitura (sem implementar)

Leitura estática do binário x86-64 (`llvm-objdump`), sem executar.

**O que a derrota de uma missão custa nesta versão (C):**

- **`WorldMap::finishMap(venceu = false, mostrar)`** (0xf6ce70):
  - marca o mapa como encerrado (`+0x84 = 1`) e grava a hora da derrota;
  - abre a janela de derrota (`GameGUI::showEndMapWindow` → `MapDefeatWindow`);
  - **na primeira vez**, soma 1 em `Player::mapLosses[número do mapa]` e registra o evento "MapDefeat" no Analytics (que, sem rede, não sai do aparelho; I);
  - não dá recompensa: só a vitória chama `completeMapOnDifficulty`;
  - **não apaga o progresso por si**.
- **Botões da janela de derrota:**
  - **RETREAT** (`onRetreat`, 0x118bfd0): chama `Player::eraseMapProgress`, que **apaga o progresso do mapa** (volta ao início na próxima vez);
  - **REINFORCE** (`onReinforce`, 0x118c6b0): gasta a moeda `cardPoints`, que é a **Energy do mapa estratégico, não ouro**, e salva o perfil. A loja de ouro removida na G9.2 não está envolvida. Valor cobrado: ND.
  - **RESTART** (`onRestart`): abre o painel de escolha de exército (`ArmyPanel`) para recomeçar o mapa. Custo: ND.
  - **onBack** e **onReappear**: ND.

**Proposta do botão (não implementado):**

- **Onde:** "DESISTIR DA MISSÃO" no rodapé das Opções quando abertas no mapa estratégico (hoje `battle=0`, sem RETREAT), no lugar do RETREAT da G9.8.
- **Confirmação** (janela nativa da G9.8), texto proposto:

  > **DESISTIR DA MISSÃO?**
  > Você perde esta missão: conta uma derrota no mapa e não ganha recompensa.
  > Em seguida, escolha RETREAT (apaga o progresso deste mapa), RESTART (recomeça) ou REINFORCE (gasta Energy).
  > **[DESISTIR] [CONTINUAR JOGANDO]**

- **Ação:** chamar `finishMap(false, true)` do mapa atual, o mesmo caminho da derrota normal.
- **Batalha rápida:** o RETREAT da G9.8 já sai sem custo de campanha. Vale o mesmo cuidado só no texto, por exemplo "SAIR DA BATALHA? A batalha conta como derrota" (se contar: ND) ou só "SAIR DA BATALHA?". Proposta: só texto, sem mudar o comportamento.
- **Batalha tática dentro da campanha:** o efeito do RETREAT atual (G9.8) continua ND. Pelo código, sai sem passar por `finishMap` (I). Deve ser lido antes de pôr o aviso nela.

## 8. Conferências

- **Builds:** `build/g175.exe` inalterado (`7af9237e…`); `src/g175_scene.cpp` igual ao de antes (byte a byte); nenhum outro fonte alterado; diff em `logs/g18/g175b/G17_5B.diff`.
- **Perfis e protegidos:** perfis protegidos (`run/`, `profiles/`, 27 arquivos) iguais; o `profiles/trailer/cena_g172.ini` foi só copiado.
- **`kroma-studio`:** 28/28.
- **`E:\noble_portable`:** continua ausente.
- **Processos:** nenhum processo do jogo ficou aberto. Na primeira tentativa do lote, rodaram dois lotes ao mesmo tempo, por erro meu (um `&` que não morreu com o shell). Encerrei só os meus processos, descartei esses resultados e refiz o lote uma vez só; os números acima são dessa rodada.
- **Evidências:** `logs/g18/g175b/` (roteiros, arquivos de cena de teste, logs `run-*.log`, saídas `*.out`, capturas `shots/`). Contém cópia do perfil: não distribuir.
- Sem commit, push ou upload.
