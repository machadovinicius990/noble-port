# G17.0 — Ferramenta de machinima na build de trailer (estudo)

2026-12-14. Somente leitura: nenhum código alterado, nenhuma build nova. O jogo só foi aberto em cópia isolada, para medir.
Rótulos: **C** = lido no código ou medido; **I** = inferido; **ND** = não determinado.
Endereços x86-64 de `liborigingame.so` (`51ab41be…`). O comportamento foi lido no pseudocódigo da versão ARM64 da mesma biblioteca.

## Resposta curta

**Parece viável, com risco médio (I).** Dá para usar os soldados que a tela TROOPS já põe em campo, suspender só a IA deles e mandar cada um
andar, virar, atirar e morrer pelas funções do próprio jogo. SCENE e TROOPS ficam como estão.

Três pontos mudam o plano:

1. **Tirar a IA quase não libera CPU.** A IA custa de 1 a 4 pontos de um núcleo com cerca de 50 a 60 soldados; desenhar custa 53 a 58 (C). Estimo até
   **~80 atores** andando ou parados e **~60** em tiroteio, em 1920x1080 a 60 quadros/s (I). Não há "sem limite".
2. **Cada soldado pode ser um ator, e não só cada esquadrão** (I). Quatro esquadrões de milícia dão 28 atores por lado sem criar nada novo.
3. **"Mesmo resultado" vale para a coreografia:** quem faz o quê, onde e quando. Fumaça, sangue e vozes usam outro sorteio e vão variar (C/I).

## 1. Ações de um ator sem IA

Todas as funções existem no jogo (C). O uso fora da IA, em sequência nossa, é o que a sonda precisa provar.

| Ação | Função do jogo | Animação | O que falta |
|---|---|---|---|
| Andar até um ponto | `Game3DMovement::moveTo` 0x10ccd20, com desvio de obstáculos | `walk`, automática | detectar chegada e caminho impossível |
| Correr | a mesma, com `CWModel::setRunTo` 0x12165f0 | `run` | ver a velocidade por tipo |
| Seguir ponto | igual a andar | — | — |
| Seguir ator | `moveTo` com outro boneco (0x10ccc60) | `walk` / `run` | distância mínima, para não empurrar |
| Parar | `Game3DMovement::stopMoving` 0x10cec30 | `idle` | — |
| Olhar numa direção | `Game3DMovement::rotateToFace` 0x10cb960 | nenhuma: gira no lugar | ver se o pé desliza |
| Atirar num ator | `setTarget` 0x109ea50; o soldado dispara sozinho, com clarão, som e recarga | `shoot`, `reload_idle` | contar tiros; alcance e linha de visada valem |
| Atirar num ponto | `pushProjectileEnd` 0x120ed80 + `shootProjectile` 0x120b740 | `shoot` | ND: nunca vi em uso num soldado comum |
| Golpear | tocar o golpe no atacante e a reação na vítima, com horário combinado | `melee1–3` ou `bayonet1–3`, `hit1–3` | o acerto é encenado; o duelo do jogo é automático e não obedece |
| Morrer | `CWModel::die` 0x1212fc0 | `death1`, `death2`, `crouch_death` | o corpo é jogado 40–80 unidades, por sorteio |
| Aparecer, sumir | `DisplayObject::setVisibility` 0xd339f0 | corte seco | arma e acessórios junto: ND |
| Tocar uma animação | `setCustomAnimation` 0x10b3380 | qualquer clipe do modelo | ao terminar volta a `idle`; segurar a pose final: ND |
| Teleportar | `Game3DModel::teleportTo` 0x10abeb0 | corte seco | — |

**Clipes existentes** (C, nomes lidos do pacote): infantaria 36, com baioneta, agachado, cobertura e `grenade_throw`; tropas de sabre 27; cavalaria 12 a 14;
elefante 11; artilharia e carruagens 4 a 7; avião e balão 3. Não vi conversa, aceno ou continência em nenhuma tropa.
`binoculars_idle` só existe no herói.

## 2. Ator sem IA, e batalha que não termina

**Onde a IA mora (C).** Alvo, cobertura, recuo, formação e reposição são decididos em `Squad::gameUpdate` (0xf07b50), uma vez por quadro e por esquadrão.
O soldado tem atualização própria (`CWModel::gameUpdate`, 0x12010d0), que cuida de movimento, animação e arma.

**Proposta:** nos esquadrões marcados como atores, pular `Squad::gameUpdate` e `CWModel::updateAI` (0x12007f0), e manter a atualização do soldado.
A troca é em memória, como nas etapas anteriores. Os outros esquadrões continuam normais.

| Alternativa | Por que não |
|---|---|
| Soldado sem esquadrão | o jogo lê o esquadrão sem conferir em vários pontos: risco de queda |
| Ordem de manter posição | a IA continua escolhendo alvo e atirando |

| Interferência | Como impedir |
|---|---|
| Vitória por aniquilação | `Environment::getAnnihilatedTeam` (0xf60ab0) responde "ninguém" durante a cena |
| Fim pelo relógio e morte súbita | zerar `battleTimeLimit` (0x183ca38) e `battleSuddenDeathTimeLimit` (0x183ca3c): o jogo trata zero como sem limite (C) |
| Moral | sem morte súbita, não encerra a batalha (C) |
| Reposição de soldados mortos | é do esquadrão: some com a IA dele (C) |
| Dano fora do roteiro | `setInvincibility` (0x10992b0); ator só morre por instrução |
| Nobleman | precisa existir (C). Fica invencível e parado, fora do quadro; escondê-lo: ND |
| Avisos e vozes de "unidade destruída" | vêm da morte do último do esquadrão (C). O texto some com o HUD; silenciar a voz é etapa posterior |

## 3. Onde está o custo de CPU

`g158b` sem alteração, pântano, 1779x1001 na janela (imagem interna 1920x1080), qualidade ultra, `--audio-null`, duas sessões.
CPU é a thread do jogo, em % de um núcleo; amostragem da pilha, 1.600 amostras por trecho.

| Soldados | Situação | Quadros desenhados/s | CPU |
|---|---|---|---|
| 18 | batalha, quase sem combate | 59–60 | 54–63% |
| 18 | congelada no Diretor | 60 | 47–51% |
| 31 | batalha | 60 | 62–71% |
| 31 | congelada | 60 | 56–59% |
| 62–63 | batalha, até o começo do combate | 58–60 | 73–89% |
| 40–58 | combate pesado | 59–60 | **91–97%** |
| 47–51 | congelada | 60 | 62–69% |

**Divisão com ~57–63 soldados, em pontos de um núcleo** (total 81–85):

| Parte | Pontos |
|---|---|
| Desenho: cenário, soldados, interface, placa | 53–58 |
| Partículas e chuva | ~4 |
| Tiros e colisão | 3–4 |
| Carregador | 4–5 |
| Outra lógica do jogo | ~3 |
| **IA dos esquadrões + caminhos** | **3–3,5** (1,5–2 em combate) |
| Atualização dos soldados | 2–3 |
| HUD | ~2 |
| Sombras | ~1 |

- A animação não aparece separada: é calculada dentro do desenho, porque os soldados são animados vértice a vértice (C).
- Chuva ligada ou desligada não mudou o resultado de forma visível.
- A soma das linhas é aproximada; há margem de 1 a 2 pontos por linha.

**Estimativa sem IA (I).** As cenas congeladas crescem ~0,5 ponto por soldado, a partir de ~41. Somando a lógica que continua, dá:

| Cena | Atores com 90% de CPU |
|---|---|
| Parados ou andando, HUD escondido | ~80 |
| Tiroteio contínuo | ~60 |

Não medi acima de 63. Proponho **limite inicial de 62**, já medido, e subir só depois de medir a sonda. Soldados fora do quadro podem custar menos: ND.

## 4. Modelo das instruções

- **Uma lista por ator**, executada em ordem, e **um relógio da cena**, contado em atualizações do jogo, não em segundos reais. Se o PC engasgar, a cena
  atrasa inteira, mas não sai de sincronia. A pausa do Diretor também para o relógio.
- **Gatilhos:** `t=4.5` (tempo da cena), `apos 1.0` (depois da anterior), `perto A2 150` (distância de outro ator), `quando A2 morre` / `chega` / `marca nome`.
- **Repetição:** `repete 3` ou `repete sempre` num bloco.
- **Arquivo próprio**, `profiles/trailer/cenas/<nome>.ini`, no estilo do `trailer_battle.ini`:

```ini
mapa = pantano

[ator A1]
origem = aliados infantaria 1      ; 1º soldado de infantaria dos aliados
ponto = 120, -340                  ; onde começa
olha = 90
t=0      anda 300, -340
chega    olha 180
apos 1   atira B1 3
quando B1 morre   corre 500, -200

[ator B1]
origem = inimigos milicia 1
ponto = 400, -340
olha = 270
t=6      morre death2

[camera]
t=0      corta 100, 60, -500  giro 20, 5  zoom 1.0
t=3      vai   200, 60, -500  em 4
```

O `trailer_battle.ini` ganharia só a linha `cena = nome`. A `g158b` ignora chave desconhecida, com aviso, e a preserva ao gravar (C): nada quebra nas builds atuais.

## 5. SCENE, TROOPS e ACTORS

| Página | Papel |
|---|---|
| SCENE | mapa e clima, sem mudança; ganha um botão ACTORS |
| TROOPS | **elenco**: que unidades existem. Mesmas regras e limites |
| ACTORS (nova) | escolhe o arquivo da cena e mostra o elenco: quem tem instruções, quem fica parado, quem fica escondido |

- **Posições não se escolhem antes da batalha:** o mapa só existe depois do START. Pontos e instruções são editados em campo.
- **Sem cena escolhida, tudo funciona como na G15.8b.** O modo ator só liga com a cena.
- **RANDOM com cena:** mapa RANDOM recusado, porque os pontos são daquele mapa; tropa RANDOM recusada, porque o elenco mudaria. Período, chuva e chão podem ser
  RANDOM: sorteados no START e mantidos a cada reinício.
- **Tropa ou mapa trocado depois:** a cena abre com aviso e lista os atores sem soldado correspondente. Não apaga instruções.

## 6. UI mínima

Dentro do Modo Diretor, com a cena parada. É onde a câmera livre já existe.

1. **Escolher ator:** E e Q, que já trocam de alvo no Diretor.
2. **Escolher ponto:** uma mira no centro da tela; aponta a câmera para o chão e aperta uma tecla. Não exige soltar o cursor nem tela nova. O ponto é
   ajustado ao lugar caminhável mais próximo (`NavMesh::getClosestPoint` 0xc50240). Clique com o mouse fica para depois.
3. **Painel do ator:** lista das instruções com ADD, EDIT, DELETE, UP e DOWN, nas mesmas peças da TROOPS.
4. **Iniciar, parar, reiniciar:** três botões e as teclas do item 7.
5. **Ver o caminho:** marcas numeradas nos pontos, projetadas na tela (`Camera::worldToScreen` 0xaf6610), só na edição. Mostram a ordem, não o desvio real.

O jogo não tem função pronta de traçado: `Squad::drawPath` está vazia (C).

## 7. Reinício

**Sequência proposta:** parar o relógio → parar sons → refazer mortos e devolver vivos ao ponto inicial → limpar ordens, alvos e animação → vida e munição cheias
→ semente do sorteio de volta ao valor inicial → câmera do Diretor no ponto inicial → relógio em zero.

| Item | Base | Estado |
|---|---|---|
| Recriar um soldado em campo | o jogo já faz isso com reposições e com o renascimento do herói: destrói o modelo e chama `Squad::addUnit` (0xf06840) (C) | repetir dezenas de vezes: ND |
| Corpos | saem junto com o modelo destruído (C/I) | a ver |
| Projéteis | somem sozinhos em poucos segundos (I) | risco de atingir quem acabou de voltar; invencibilidade cobre |
| Fumaça, sangue | não achei função geral de limpeza | esperar sumirem, ou filmar a partir de 2–3 s: ND |
| Sons | `SoundManager::stopAllExcept` 0xc3dc80 | efeito na música: ND |
| Câmera | é nossa (C) | guardar e devolver |
| Batalha rodando | item 2 | — |
| Mesmo resultado | semente em `MathUtility::sRandomSeed` (0x16f8570) (C) | governa, por exemplo, para onde o corpo cai. Outro sorteio cuida de vozes e efeitos |

**Apagar todos ou só os mortos?** Você pediu apagar e recriar todos. A sonda mede as duas formas em 50 reinícios. Se recriar todos acumular memória ou travar a
imagem, proponho recriar só os mortos: na tela, o resultado deve ser o mesmo (I).

**Teclas:** F6 inicia e para; BACKSPACE reinicia. As duas estão livres no `controls.ini` do trailer (C) e seriam remapeáveis.

## 8. Diretor, câmera, tático, Esc e HUD

| Onde | Comportamento proposto |
|---|---|
| Modo Diretor (F3) | é o lugar da ferramenta. A pausa dele para a cena inteira |
| Câmera como instrução | **viável** (I): a câmera do Diretor já é escrita por nós a cada quadro. `corta`, `vai`, `segue ator`, `zoom`. Com câmera roteirizada, o mouse não a move |
| Câmera lenta | não: já falhou nas medições da G9.9i |
| Modo tático (TAB) | recusado durante a cena: as ordens não chegariam aos atores |
| Esc e Opções | pausam a cena, como pausam a batalha |
| HUD | a tecla H já o esconde. Etiquetas dos esquadrões saem junto (C) |
| RETREAT e fim de batalha | desligam a cena e esquecem os atores antes de o jogo limpar o campo |

## 9. Riscos

| Risco | Proteção |
|---|---|
| Ator preso | prazo por trecho; ao estourar, para, avisa no painel e segue a lista |
| Ponto fora do mapa ou inalcançável | ajustar ao ponto caminhável; recusar se ficar longe demais |
| Animação sem fim | prazo pela duração do clipe; nome inexistente é recusado ao carregar |
| Ordem das instruções | um ator faz uma ação por vez, mais uma de tiro; conflito é mostrado ao carregar |
| Gatilhos em círculo | detectar ao carregar; no meio da cena, prazo |
| Atores se empurram | o jogo empurra quem está perto (C): afastar pontos; desligar o empurrão: ND |
| Ponteiro de soldado apagado | conferir a cada quadro, como na G10.1.1 |
| Salvar e carregar | gravar em arquivo temporário e trocar, como a G15.6a; formato com versão |
| Perfil | remover a cena antes do fim da batalha; conferir numa cópia que o `data.fm` não muda por causa dela |

## 10. Etapas propostas

Todas só com `-DG15_TRAILER`, build nova e parada para o seu teste.

| Etapa | O que entrega | Custo | Risco |
|---|---|---|---|
| **G17.1 — sonda** | um soldado da TROOPS vira ator: anda até um ponto, olha, morre; BACKSPACE devolve ao começo. Roteiro fixo, sem tela. Mede 50 reinícios, memória e CPU | pequeno | médio |
| G17.2 — cena por arquivo | `cenas/<nome>.ini`, vários atores, tempo, `apos`, `chega`; andar, correr, olhar, parar, animação, morrer, sumir | médio | médio |
| G17.3 — combate encenado | atirar em ator, golpe combinado, gatilhos entre atores, repetição | médio | médio a alto |
| G17.4 — câmera no roteiro | cortes e movimentos | pequeno a médio | baixo |
| G17.5 — edição em campo | pontos pela mira, painel do ator, marcas do caminho, salvar | grande | médio |
| G17.6 — página ACTORS | escolher a cena antes do START e ver o elenco | médio | baixo |
| G17.7 — limites e acabamento | medir até quantos atores, atirar num ponto, sons, clique no chão | médio | médio |

Você já poderia filmar com a G17.2, escrevendo o arquivo à mão. Se a sonda falhar, paro e relato.

## Decisões pedidas

1. Autorizar só a **G17.1**?
2. **Cada soldado como ator**, com o elenco vindo da TROOPS? A alternativa é cada esquadrão agir em bloco.
3. Limite inicial de **62 soldados**, revisto depois da medição?
4. Golpes **encenados**, com atacante e vítima combinados no roteiro?
5. Primeiro o **arquivo de texto**, e a edição em campo só na G17.5?
6. Teclas **F6** (iniciar/parar) e **BACKSPACE** (reiniciar)?

## O que não foi verificado

Nenhuma ação foi executada fora da IA. Seguem ND: soldado com a IA do esquadrão suspensa, 50 reinícios, limpeza de efeitos, tiro num ponto, pose final
segurada, Nobleman escondido e qualquer número acima de 63 soldados. As medições são de um só mapa, com a câmera atrás do herói.

Uma primeira sessão minha (`A1`) clicou fora do botão e não mediu nada; foi preservada. A G15.9 foi registrada como cancelada.
Hashes de 203 arquivos (perfis, builds, fontes) e dos 28 do `kroma-studio` iguais antes e depois. `E:\noble_portable` continua ausente.
Evidências: `logs/g17/g17_0/` (contém cópia do perfil: não distribuir); hashes em `G17_0_HASHES.sha256`.
