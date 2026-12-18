# G17.5 — Modo machinima 100% sem IA e navegação livre no tempo

Data: 2026-12-15. Build de trailer, sob `-DG15_TRAILER`, a partir da `g174` (`-DG174`).

**Entregue para teste físico, sem aceite.**

Rótulos: C = medido ou lido no binário; I = inferido; ND = não determinado.

## 0. Resumo

- **Build:** `build/g175.exe`, SHA-256 `7af9237e8a3abaf18c177e193073a3673e1bad3f918341733dcbed258127c45e` (= `g174` + `-DG175`).
- **Modo MACHINIMA (C):**
  - escolhido na tela SCENE, pelo botão "MACHINIMA (M)" ou pela tecla M;
  - grava `machinima = sim` no `trailer_battle.ini`;
  - a cena começa sozinha e ninguém tem IA.
- **Prova no log, um contador por segundo:**
  - IA de esquadrão: 0 execuções (660 bloqueadas por segundo, com 11 esquadrões);
  - IA de soldado: 0 execuções (420 bloqueadas por segundo);
  - ordens: 0;
  - reforços: 0;
  - exércitos de reserva: bloqueados;
  - moral: travada em 1,000 / 1,000.
- **Linha do tempo de vídeo, por gravação (abordagem b):**
  - a cena ao vivo é gravada quadro a quadro (posição, rotação, quadro de animação, vivo e visível de cada soldado);
  - clicar na régua leva a cena ao instante, e a cabeça arrasta;
  - transporte: ▶, ◀ (para trás), ‖, início, fim e AO VIVO;
  - aplicar um quadro custa 0,003–0,006 ms;
  - 76 soldados por 12,5 s ocupam 4,8 MB.
- **Ir a um instante pela simulação (abordagem a):** a animação fica certa com `salto_anima = sim` (erro médio de 1,3 quadro). Mas no modo machinima ninguém anda durante o salto: erro de 250 unidades, causa ND. Por isso não foi adotada.
- **Programas de referência estudados:**
  - Blender 4.2.23 LTS e Shotcut 26.11.15, com cena de exemplo e capturas;
  - SFM, Unreal, Unity e GMod não foram instalados (conta ou pagamento; §B.1).
- **Defeitos achados e corrigidos durante a etapa:**
  - queda ao gravar: o slot 0x8a8 é `Model::getModel`, não os ossos;
  - a escala da régua encolhia ao entrar na reprodução;
  - o botão MACHINIMA ficava escondido embaixo do TROOPS.
- A `g174` não mudou. As builds anteriores têm código idêntico após o pré-processador.
- Perfis protegidos e `kroma-studio` estão iguais (§7). Sem commit, push ou upload.

## Parte A — Modo 100% sem IA

### A.1 Onde cada IA é ligada e como foi desligada na origem (C)

| IA ou regra | Onde roda no jogo | Como fica no modo MACHINIMA |
|---|---|---|
| Esquadrão (decidir alvo, mover, atacar) | `Squad::gameUpdate` (GOT 0x16ee350 → 0xf07b50), que chama `updateOrders` (slot 0x15bc638), `updateReinforce` (0x15bc490) e `initUnits`/`addUnit` | Nenhum esquadrão roda, inclusive o do jogador. Contador "squad AI ran 0". |
| Soldado (alvo, mira, abrigo) | `CWModel::updateAI` (slot 0x16a6c08), chamado por `Game3DModel::updateAIs` (0x10a74a0) | Bloqueada para todos. Contador "soldier AI ran 0". |
| Ordens de esquadrão | `Squad::updateOrders` (0xf12520), só chamada por `Squad::gameUpdate` | Contada: 0 em todas as sessões. |
| Reforços | `Squad::updateReinforce` (0xf07830) | Bloqueada no modo. Contador 0. |
| Exércitos de reserva | `Environment::checkReserveArmies` (slot 0x15c1638 → 0xf4d020) | Bloqueada no modo. "blocked 1" na sessão N1. |
| Moral | `Game::adjustTeamMorale` (0x1319230) e `adjustTeamMaxMorale` (0x131e360) | Primeira instrução trocada por `ret` só na memória, depois de conferir o byte original `0x55`; volta ao sair. Os chamadores não usam retorno (C: o código após as chamadas não lê `rax`/`xmm0`). Moral 1,000 / 1,000 em todo o teste. |
| Vitória e derrota por aniquilação | `Environment::getAnnihilatedTeam` (slot 0x15c1698) | Devolve "ninguém" enquanto a cena está ligada (gancho da G17.2). |
| IA de comandante | Não existe função própria na batalha (I): os nomes com AI no binário são de modelo (`updateAI`/`updateAIs`) e do mapa estratégico (`WorldMapEnvironment::updateEnemyAi`, fora da batalha). | Coberta pelos dois bloqueios acima (I). |
| Limite de tempo | ND | Não bloqueado por código. Não apareceu em sessões de até ~5 min (N4: 50 tomadas). |

Prova (C), a partir de `logs/g17/g17_5/run-N1.log`, `run-N2.log`, `run-N4.log`, `run-F1.log`:

- uma linha "G17.5 no-AI check (1 s)" por segundo, nas fases off, live e playback;
- em todas as linhas: esquadrão 0, soldado 0, ordens 0;
- N2: 75 segundos ao vivo e 14 em reprodução, todos com zero;
- N4: 171 segundos ao vivo, zero.

### A.2 Elenco (C)

- Todos os esquadrões que a TROOPS põe em campo viram atores parados, aliados e inimigos. N1: 34 atores em 10 esquadrões.
- Esquadrões novos são criados pelo arquivo da cena (`[ator]` com `tropa = …`), como na sonda B1 da G17.3. N2 e N4: 4 esquadrões de 18 criados no modo, 77 soldados em campo.
- Não há botão para criar esquadrão na barra. Fica como proposta.
- No modo, F6 vira "RELER": lê o arquivo de novo e recomeça; a IA nunca volta.

### A.3 O que foi mantido (C)

| Item | Medido |
|---|---|
| 80 atores (77 soldados no campo), 1080p | 51–59 quadros/s; CPU 95–100% (N2, linhas "G15.8a field") |
| Marcadores, câmera andando (`camera_teste`) | 0,0 px de erro médio e máximo; 0,0 saltos/s (8 janelas de 1 s, N2) |
| Barra, linhas, H, RESET | Mantidos. Na reprodução as linhas de ordens ao vivo ficam escondidas. |
| RESET com moral restaurada | "morale 1.000 / 1.000 (6 values restored)" a cada tomada |
| `cena_g172.ini` no formato da G17.2 | Mantido. Chaves novas só para teste: `salto_anima`, `marcador_antigo`. |
| 50 reinícios (N4, 77 soldados) | 50/50 tomadas; reinício 84–105 ms (mediana 87). Contagens de objetos iguais entre tomadas, exceto efeitos +1 por tomada, que já existia na G17.3c e na G17.4 (`g17_3c/run-Q2.log`, `g17_4/run-Q2.log`). Memória +14,5 MB da tomada 2 à 50. |

## Parte B — Navegação livre no tempo

### B.1 Programas de referência

Instalados fora do projeto, em `E:\downloads\ref-tools\`. Hashes em `E:\downloads\ref-tools\downloads.sha256`.

| Programa | Versão / arquivo | SHA-256 | Situação |
|---|---|---|---|
| Blender | 4.2.23 LTS, `blender-4.2.23-windows-x64.zip` | `82e791475779a7342424a480bdde9a20b43710da9264c60346125aa16cd910cb` | Usado |
| Shotcut | 26.11.15, `shotcut-win64-26.11.15.zip` | `d704c12a8ce6d1fbe1a13155578ee5cf36b749a26503500cce38d8e68f900b0d` | Usado |
| Source Filmmaker | — | — | Não instalado: exige conta Steam e o cliente Steam |
| Unreal Engine (Sequencer) | — | — | Não instalado: exige conta Epic e o Launcher (dezenas de GB) |
| Unity (Timeline) | — | — | Não instalado: exige conta Unity ID e licença no Hub |
| Garry's Mod + Stop Motion Helper | — | — | Não instalado: jogo pago |

**Blender.**

- A cena de exemplo foi criada por script porque o Blender não traz cenas de demonstração; as do site exigiriam outro download. Arquivo: `logs/g17/g17_5/ref/blender/exemplo_80_soldados.blend`.
- Conteúdo: 80 "soldados" (cubos) com chaves de posição e giro nos quadros 1, 80, 160 e 240; marcadores INICIO, AVANCO, PARADA e FIM; uma trilha NLA.
- Capturas em `logs/g17/g17_5/ref/blender/`:
  - `01_animation_workspace_f1.png`, `02_scrub_f120.png`, `03_scrub_f200_marcadores.png` (feita antes de redesenhar: mostra o quadro 120);
  - `04_timeline.png`, `05_dopesheet.png`, `06_nla.png`, `07_play_reverso.png`.
- Medições em `medicoes.json`:
  - ir a qualquer quadro (`frame_set`) com 80 objetos custa 0,29–0,51 ms (C);
  - reprodução para trás: do quadro 240 ao 205 em 1,5 s (C), ou seja, no ritmo normal.

Aprendido com o Blender (C, pelas capturas):

- **Régua e cabeça:** a régua no topo mostra os quadros. A cabeça é uma linha azul com o número do quadro numa etiqueta. Clicar ou arrastar na régua muda o quadro na hora, e a cena inteira acompanha.
- **Marcadores:** triângulos com nome numa faixa própria embaixo da régua. Valem para todas as trilhas.
- **Dope sheet:** uma linha por objeto, com as chaves em losangos e barras entre chaves iguais (o "bloco"). Uma linha "Summary" no topo junta tudo.
- **Trilhas:** recolhem e abrem pelo triângulo à esquerda do nome.
- **NLA:** blocos de ação ("strips") arrastáveis sobre trilhas: é o equivalente aos nossos blocos de ordem.
- **Transporte:** fica no rodapé (início, quadro anterior, ◀, ▶, próximo, fim), com o número do quadro e o intervalo de início e fim sempre visíveis.
- **Ir a um quadro é instantâneo:** o Blender calcula o estado a partir das chaves, sem simular. É o modelo da nossa abordagem (b).

**Shotcut.**

- Projeto de exemplo `logs/g17/g17_5/ref/shotcut/exemplo_duas_trilhas.mlt`:
  - duas trilhas, "V1 aliados" e "V2 inimigos";
  - clipes `tomadaA.mp4` e `tomadaB.mp4`, gerados com o `ffmpeg` do próprio Shotcut;
  - um marcador de ponto (INICIO) e um de intervalo (AVANCO, 8–12 s);
  - configuração isolada em `ref/shotcut/appdata`.
- Capturas em `logs/g17/g17_5/ref/shotcut/`:
  - `01_aberto.png`, `02_play_L_2_5s.png`, `03_reverso_J_1_5s.png`;
  - `04_fim_END.png`, `05_passo_3_quadros.png`, `06_L_duas_vezes_2x.png`.
- Entradas só por teclado, na janela do Shotcut, no monitor 2. O processo foi fechado depois.

Aprendido com o Shotcut (C, pelas capturas):

- **J/K/L:** J toca para trás, K pausa, L toca para frente; apertar L de novo dobra a velocidade.
- **Teclas de navegação:** Home e End vão ao início e ao fim; as setas andam um quadro.
- **Régua:** a régua do tempo de cima fica alinhada com as trilhas. A cabeça é um triângulo vermelho com uma linha que atravessa todas as trilhas.
- **Marcadores:** os de intervalo aparecem como uma barra azul sobre a régua.
- **Tempo visível:** o tempo atual aparece em hh:mm:ss.mmm ao lado do total.
- **Trilhas:** cada uma tem cadeado, mudo e olho (esconder) junto ao nome.

### B.2 Estado dos atores no jogo e o que é preciso para ir a T (C)

- **Posição:** `Object3D` +0x98, escrita por `moveTo`.
- **Giro:** +0xc0, escrito por `setRotation(fff)` (0xb08710).
- **Animação:**
  - os modelos daqui são animados por vértice, não por ossos (G14.0);
  - o quadro é um número real em `Model+0x4ac`, o trecho do clipe são dois inteiros curtos em `Model+0x524`/`+0x526` e a velocidade fica em `Model+0x344`;
  - leitura em `Model::getAnimationTimeRemaining` (0xd59540) e `Model::manuallyUpdateAnimationFrame` (0xd59e40);
  - quando há ossos, a coleção fica em `Model+0x338`; o primeiro `BoneController` é `**(coleção+0x90)` e a pose fica em +0x40.
- **Vivo e morto:** `vital(m)+0x24`.
- **Partículas e sons:** objetos de efeito só avançam (`Effect`/`ParticleSystem`) e o som segue o OpenSL da G10.3; nenhum dos dois tem estado salvável (G9.9l).
- **Ir para a frente e para trás:**
  - pela simulação, só para a frente, a partir de um reinício;
  - pela gravação, nos dois sentidos, sem simular.

### B.3 Comparação das abordagens, com medição

| | (a) Reiniciar e avançar a simulação até T | (b) Gravar uma vez e navegar pela gravação |
|---|---|---|
| Custo de ir a T | 720 atualizações em 280–380 ms para 12 s (31–43× mais rápido que o tempo real), com 76 soldados (C, N2/N3) | 0,003–0,006 ms por quadro aplicado, pior 0,041 ms, 34–76 soldados (C) |
| Para trás | Só reiniciando e avançando de novo | Sim, direto (◀ e arrasto) |
| Erro de posição | 250 unidades de média e 264 de máximo: no modo machinima os soldados não andam durante o salto, nem chamando `CWModel::gameUpdate` (C, N3). Causa ND (I: o passo de caminhada roda em outro atualizador por quadro). | 0 por construção: escreve o que foi gravado. Resolução de 1 quadro (1/60 s). |
| Erro de animação | Sem `salto_anima`: 233,7 quadros de média e 632,5 de máximo. Com `salto_anima = sim`: 1,30–1,36 de média, máximo 13–18,5, 2–3 de 76 soldados acima de 1 quadro (C). | 0: grava o quadro do clipe e o trecho. |
| Vivo e morto | 0 divergências (C) | Gravado por quadro |
| Memória | Nenhuma extra | ~88 bytes por soldado por quadro: 80 soldados a 60 quadros/s ≈ 0,42 MB/s ≈ 25 MB/min; teto de 10 min por tomada (C pelo tamanho medido: 4,8 MB para 751 quadros × 76) |
| O que não fica certo | Posição (acima) | Não grava partículas, sons, projéteis nem sorteios: na reprodução eles não aparecem (o jogo está pausado). |

- (c) Outra abordagem encontrada: calcular o estado a partir das ordens, como o Blender calcula a partir das chaves. Exigiria reproduzir a caminhada e a animação do jogo fora dele; não medida, só registrada.
- **Adotada:** (b). Clicar na régua leva a cena ao instante, a cabeça arrasta, há ▶, ◀ e pausa, os marcadores e blocos acompanham, e o som fica mudo enquanto se navega (o jogo está pausado). Ao vivo o som toca normalmente; não ouvido nesta etapa (`--audio-null`).

### B.4 Como funciona (C)

- **O que é gravado:** a tomada ao vivo é gravada a cada atualização: posição, giro, quadro de animação, trecho do clipe e visível de cada soldado.
- **Entrar na reprodução:** clicar ou arrastar na régua, ou usar ◀ ▶ ‖, pausa o jogo e mostra "VENDO t / D S".
- **Aplicar o quadro:** antes de cada desenho 3D, o quadro mais próximo ≤ t é aplicado aos soldados.
- **AO VIVO:** é o RESET. Recomeça a tomada e grava de novo.
- **Régua:**
  - a escala inclui o fim da gravação e não muda ao entrar na reprodução;
  - medido com 25 s de régua: clique a 20% → t=4,98; 45% → 11,23; 10% → 2,49; 80% → limitado ao fim da gravação, 12,52.
- **Testes de transporte (N1, C):**
  - ▶ de 4,84 a 7,85 s em 3 s;
  - ◀ de 8,03 a 5,02 s em 3 s;
  - ‖ parou;
  - arrasto da régua de 10% a 60% registrado.

### B.5 Editar uma ordem depois de gravar

- **Como:** uma ordem dada durante a reprodução entra no `cena_g172.ini` no tempo que está sendo visto, e a gravação fica marcada como velha.
- **Refazer a gravação:** a próxima tomada ao vivo (AO VIVO, RESET ou RELER) grava de novo.
- **Custo:** a duração da cena em tempo real, mais 42–105 ms de reinício. Exemplo: uma cena de 30 s custa 30 s para regravar.
- **Possível no futuro:** regravar a partir do ponto editado exigiria ir a T pela simulação, que hoje erra a posição (B.3).

## Parte C — Interface mais intuitiva

Mudou (baixo custo e risco):

- **Transporte:** fileira |<  <  ||  >  >|  AO VIVO acima da régua (como o rodapé do Blender), com cor por estado: ‖ dourado quando pausado; ▶ e ◀ verdes tocando; AO VIVO vermelho quando ao vivo.
- **Estado visível:** "VENDO t / D S", "PAUSA" ou "AO VIVO" ao lado da régua.
- **Dicas na barra:** "1) CLIQUE NUM MARCADOR 2) ESCOLHA A ORDEM 3) CLIQUE NO CHÃO"; na reprodução, "CLIQUE OU ARRASTE NA RÉGUA. AO VIVO GRAVA DE NOVO".
- **Rótulos:** START vira RELER no modo machinima. O botão "MACHINIMA (M): SIM/NÃO" fica na tela SCENE, dourado quando ligado.
- **Régua:** clique e arrasto em toda a régua (alvo de 11 unidades de altura).

Fica como está:

- a barra de ordens e os grupos ANDAR…REMOVER / LINHA…JOGO / RODAR…APAGAR;
- os marcadores, as trilhas e os blocos da G17.4.

Proposta, não feita:

- J/K/L e Home/End como no Shotcut;
- passo de um quadro;
- repetir um trecho entre marcadores;
- marcadores com nome na régua;
- alvos maiores no transporte;
- barra "Summary" no topo das trilhas, como no dope sheet.

## 5. Como testar fisicamente

Comando (Philips, `--monitor 1`), numa cópia do perfil de trailer:

```powershell
cd E:\noblemen_pc_research\loader-spike
.\build\g175.exe --monitor 1 --run-dir E:\noblemen_pc_research\loader-spike\profiles\trailer --trailer-battle E:\noblemen_pc_research\loader-spike\profiles\trailer\trailer_battle.ini --log E:\noblemen_pc_research\loader-spike\logs\trailer.log
```

1. No mapa, SKIRMISH abre a tela SCENE. Clique em "MACHINIMA (M)" ou aperte M até aparecer SIM (dourado). Escolha as tropas em TROOPS e aperte START.
   - Esperado: a batalha começa e ninguém se mexe sozinho.
   - No log: "G17.5 MACHINIMA battle" e uma linha "no-AI check" por segundo, com "squad AI ran 0" e "soldier AI ran 0".
2. Abra o Diretor (F3). Escolha um marcador, uma ordem (ANDAR) e clique no chão. Aperte RODAR e veja a ordem acontecer.
3. Na régua: clique em vários pontos. A cena deve pular para lá e a cabeça e o tempo "VENDO" acompanham. Arraste a cabeça.
4. Teste ▶, ◀ e ‖. Para trás, os soldados devem andar de costas no caminho.
5. AO VIVO: a tomada recomeça e grava de novo.
6. Mova a câmera (WASD e mouse): os marcadores não podem se mexer em relação aos esquadrões.
7. Esc ou F3 sai do Diretor. Ao sair da batalha, a moral e a IA voltam ao normal na próxima batalha sem MACHINIMA.

Falha seria:

- algum soldado agir sozinho;
- a régua levar a um tempo diferente do clicado;
- marcador tremendo;
- queda (mensagem G10.1).

## 6. Riscos e o que não foi verificado

- **Não verificados com mouse e teclado físicos:**
  - o arrasto da cabeça, o clique na régua e os botões de transporte (só simulados);
  - na tela SCENE os cliques simulados não pegam, nem na `g174` (limitação do harness: as etapas anteriores testaram essa tela pelo teclado); o botão MACHINIMA foi provado pela tecla M.
- **Som:** todos os testes com `--audio-null`; não ouvido.
- **Proporções e janela:** 16:10 e outras proporções não verificadas; só 1920×1080.
- **Limite de tempo da batalha:** ND.
- **Reprodução:**
  - partículas, tiros e sons não aparecem (não gravados);
  - mortes aparecem pela animação gravada; corpos que somem no jogo ficam invisíveis na reprodução.
- **Abordagem (a):** a posição não avança no salto, causa ND. A chave `salto_anima` é só sonda.
- **Ganchos de moral:** a troca por `ret` é feita na memória com conferência de byte e desfeita ao sair. Se outra parte do jogo depender do valor devolvido, ela recebe lixo (I: os chamadores lidos não usam o valor).
- **Memória:** a gravação cresce até 10 min por tomada (≈250 MB com 80 soldados) e é descartada a cada tomada.
- **Efeitos:** +1 por tomada, defeito anterior à etapa e não corrigido.
- **Cenas com `sonda_salto`:** a gravação da tomada que saltou começa no tempo do salto.

## 7. Conferências

- **Identidade após o pré-processador**, sem `-DG175`, para `g152_trailer.cpp`, `g99f_director.cpp`, `platform.cpp` e `g96d.cpp` (que inclui `g156_picker.inc`):
  - código idêntico ao de antes nas builds g174, g173c, g173, g172, g171, g158b, g161b e g141;
  - controle com as flags da `g175`: diferente, como esperado.
- `build/g174.exe` inalterado (`a94f45b9…`).
- Perfis e arquivos protegidos e `kroma-studio`: ver `G17_5_HASHES.sha256` e `logs/g17/g17_5/protected_after.check`.
- Sessões de teste (todas em cópia isolada, monitor 2, `--audio-null`, saída 0):

| Sessão | Build | O que testou |
|---|---|---|
| N1 | 642b95e2… | Queda; preservada como `run-N1-crash.log` |
| N1 (repetida) | 63288592… | Correção da queda, sem IA, reprodução e transporte |
| N2 | 955828cc… | Salto × gravação, quadros/s, marcadores, régua |
| N3 | 7baef577… | Salto com atualização do modelo |
| N4 | 7baef577… | 50 tomadas |
| N5–N9 | — | Tela SCENE e botão MACHINIMA |
| F1 | 7af9237e… | Repetição do N1 na build final |

- Diff em `logs/g17/g17_5/G17_5.diff`.

## 8. Proposta da próxima etapa (G17.5b)

1. Transporte pelo teclado (J/K/L, Home/End, setas de um quadro) e repetir um trecho entre dois marcadores.
2. Gravar eventos de som e de efeito (tiro, morte) com o tempo e tocá-los no ▶ normal.
3. Achar o atualizador da caminhada para corrigir a abordagem (a) e permitir regravar a partir do ponto editado.
4. Guardar a gravação em disco junto do `cena_g172.ini`, para reabrir sem regravar.
5. Botão de criar esquadrão na barra (sonda B1 da G17.3).
