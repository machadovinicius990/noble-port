# G16.0: escudo e teletransporte no PC (levantamento)

Data: 2026-12-13. Somente leitura: nenhum código alterado, nenhuma build nova, nenhum commit, push ou upload.
Rótulos: **C** = confirmado (código do jogo ou visto na janela); **I** = inferido; **ND** = não determinado.
Endereços: biblioteca x86-64 `51ab41be…d43b`, relativos à imagem.

## 1. Resposta curta

- **O teletransporte já funciona no PC, na tecla C.** A ação se chama TAKE COVER no PC CONTROLS, e o `CONTROLS_GUIDE.md` diz, errado, que ela não faz nada. Sem o item comprado, não faz mesmo. Com ele, teletransporta (C, visto na janela).
- **O escudo das costas existe e funciona, mas está sem acesso no modo PC.** O botão é criado pelo jogo, e a limpeza do HUD da G6.7 o esconde. Nenhuma tecla foi criada no lugar (C).
- **Há um terceiro item, o Tesla Shield**, um escudo de energia que fica parado no chão. É comprado na mesma aba do teletransporte. O ícone aparece no modo PC, mas não tem tecla (C).

| | Escudo da armadura | Tesla Shield | Teletransporte |
|---|---|---|---|
| De onde vem | da armadura | aba EQUIPMENT, 2 pontos de tecnologia | aba EQUIPMENT, 1 ponto de tecnologia |
| Tecla hoje | nenhuma | nenhuma | C |
| Ícone no modo PC | escondido (G6.7) | visível, se comprado | visível, se comprado |
| Função do jogo | `Controls::onShield` 0xefd540 | `Controls::onDropShield` 0xefd830 | `Controls::onTakeCover` 0xefd7b0 |

## 2. Escudo da armadura (pergunta 1)

**Quais armaduras têm (C).** `ArmorData::generate` (0x126de50) divide as armaduras em dois tipos. O tipo 1 sempre recebe o modelo `character1_shield_addon.fmb2` e o atributo `shieldStrength` (750 de base). O tipo 2 não recebe esse escudo.

A armadura equipada no seu perfil, **Noble Guard, é do tipo 1 e tem escudo**. War Guard, 1896 Armor, Hunter's Armor e Hawk Armor também são do tipo 1. A 1892 Armor é do tipo 2.

**O que o botão faz (C).** `onShield` enfileira a ação 0xca, que chama `CWModel::toggleShield` (0x1216c40) e `setShieldTo` (0x12171d0):

- **1º uso:** o Nobleman tira o escudo das costas, ajoelha e o apoia no chão à frente. O escudo continua com ele.
- **2º uso:** ele se levanta e o escudo volta às costas. Essa é a ação de "pegar de volta"; não é preciso ir buscar nada.

**Resistência (C, pelo código):**

- ao chegar a zero, o escudo quebra e fica 25 s em conserto, com "Shield Broken!" e a porcentagem no botão;
- ao ser atingido sem quebrar, espera 5 s antes de se recuperar;
- uma barra pequena no centro da tela mostra a resistência enquanto ele está armado.

**No celular (C):** botão na tela, à direita. Não há gesto.

**Em cobertura (C/ND):** a mesma ação não arma o escudo; só inverte um estado interno da cobertura (`+0x1356`). O efeito visível disso não foi verificado.

## 3. Teletransporte (pergunta 2)

**Compra (C).** Aparece na tela EQUIP YOUR NOBLEMAN, antes da batalha (`ChooseHeroClassWindow`, lista `CWTechList`), aba **EQUIPMENT**, com o nome **TELEPORTER**. Custa **1 ponto de tecnologia** (engrenagem), não prata nem ouro. Ouro compra pontos. Vale só para aquela batalha.

**Liberação (C):** Teleporter no ranking 1; Tesla Shield no ranking 5. Seu perfil está no ranking 4 e tem 1 ponto de tecnologia guardado: hoje você pode comprar o Teleporter, e o Tesla Shield ainda está bloqueado.

**Uso (C).** `onTakeCover` confere o item e a recarga e enfileira a ação 0xce:

- o jogo escolhe a cobertura (`Environment::getPlayerTakeCoverNode`, 0xf60dd0) em relação ao inimigo que você está mirando ou, sem alvo, ao mais próximo;
- um ícone fantasma no cenário marca o destino antes do uso;
- recarga de 5 s, com a porcentagem no botão;
- se a mira ou o escudo estiverem ativos, são desligados antes.

O alcance máximo é ND.

**Comparação com o avião (C):**

| | Teleporter | Wright Plane |
|---|---|---|
| Tela e moeda | a mesma, pontos de tecnologia | a mesma, pontos de tecnologia |
| Aba | EQUIPMENT | SUPPORT |
| Custo | 1 | 2 |
| Classe no jogo | `TechData` 23000, vira arma do herói | unidade (`UnitData`), vira esquadrão |
| Em batalha | o jogador aciona, com recarga | age sozinho |

## 4. Modo PC (pergunta 3)

- **Escudo:** criado em `Controls::init`, campo `+0x9d0`. Está na lista `kHudHide` de `src/loader.cpp` (G6.7) e por isso some. A tecla foi prevista na especificação G6.3 (`shield = X`), mas não foi implementada (C).
- **Teletransporte (`+0x9f8`) e Tesla Shield (`+0xa00`):** criados em toda batalha e mostrados pelo próprio jogo só quando o item foi comprado. A G6.7 não os esconde (C).
- **`controls.ini` e PC CONTROLS:** só existe `take_cover = C`. Não há ação para nenhum dos dois escudos (C).
- **Por que você não viu nada:** o botão do escudo está escondido, e os outros dois dependem da compra. O nome TAKE COVER também não sugere teletransporte.

## 5. Como ativar sem o botão (pergunta 4)

O caminho seguro é chamar as três funções da tabela do §1. Elas aceitam evento nulo, e `onTakeCover` já é chamada assim desde a G6.4.

| Situação | O que acontece |
|---|---|
| Armadura sem escudo | o jogo mostra uma mensagem própria (texto 853); nada mais |
| Escudo quebrado | a mesma mensagem, até o conserto terminar |
| Teleporter ou Tesla Shield não comprado | nada |
| Em recarga | nada |
| Jogo em pausa | nada |

**Não enfileirar a ação 0xce diretamente.** No código decompilado, essa ação lê os dados do item antes de conferir se ele existe; sem o Teleporter, o acesso seria inválido (C no código, travamento I). `onTakeCover` faz a conferência antes.

Endereços só listados, nenhum chamado por código novo: `onShield` 0xefd540, `onDropShield` 0xefd830, `CWModel::canShield` 0x11ff260, `shieldIsBroken` 0x11ff2a0, `getAppliedTech` 0x11fbdc0.

## 6. Proposta mínima (pergunta 5)

O jogo já desenha ícone, disponibilidade e recarga, e já esconde o botão de quem não tem o item. A proposta é **usar os três botões originais com rótulo de tecla**, no mesmo método do "Q" da munição (G9.3f), em vez de desenhar um HUD novo.

**G16.1 (única etapa proposta):**

1. ação nova `shield`, padrão **X**, que chama `onShield`;
2. ação nova `tesla_shield`, padrão **G**, que chama `onDropShield`;
3. `take_cover` continua com esse nome no arquivo e continua em C, mas aparece como **TELEPORT** no PC CONTROLS;
4. botão do escudo fora da lista da G6.7, e rótulo de tecla nos três botões;
5. correção da linha do `CONTROLS_GUIDE.md`.

| Item | Custo | Risco | Prioridade |
|---|---|---|---|
| Teclas dos dois escudos | baixo | baixo | alta |
| Nome TELEPORT e guia | muito baixo | muito baixo | alta |
| Botão do escudo visível com rótulo | baixo a médio | baixo | alta |
| Rótulo nos outros dois botões | baixo | baixo | média |

X e G estão livres na batalha no seu `controls.ini`. X também é "subir" no Modo Diretor; esse compartilhamento já é permitido e só gera aviso.

## 7. Interação com os outros modos (pergunta 6)

- **Modo Diretor e modo tático (I, pelo código do carregador):** as ordens do herói são ignoradas quando ele não está sob controle. As duas teclas novas seguiriam a mesma regra de C. Para filmar o escudo ou o teletransporte, acione antes e ligue o Diretor em seguida.
- **Opções e PC CONTROLS:** com o jogo em pausa as teclas não agem (I). As ações novas entrariam na lista, na gravação e na checagem de conflito (I).
- **Perfil de trailer (C):** já basta para testar tudo. Tem a Noble Guard equipada, mais cinco armaduras geradas do tipo 1, ranking 20 e 3 pontos de tecnologia, o preço exato de Teleporter mais Tesla Shield.

## 8. O que foi visto na janela

Uma sessão na `g104d.exe` (`g122c` mais a opção `--monitor`), no monitor 2, com cópia do perfil de trailer, `--audio-null`, sem rede. Entrada por roteiro, não por teclado físico.

| Captura (`logs/g16/g16_0/shots/`) | O que mostra |
|---|---|
| `S-03`, `S-04`, `S-05` | abas EQUIPMENT e SUPPORT; Teleporter e Tesla Shield comprados |
| `S-06` | modo PC: ícones do teletransporte e do Tesla Shield visíveis, sem tecla; escudo ausente |
| `S-07`, `S-08` | C teletransporta; recarga em 14% e 46% |
| `S-09` | Tesla Shield no chão, acionado por clique no ícone |
| `S-10` | modo toque: aparece o botão do escudo |
| `S-11`, `S-12` | escudo armado e guardado pelo botão |
| `S-13`, `S-15` | escudo armado no modo PC, com a barra de resistência; C com o escudo armado teletransporta e o guarda |

A cópia gastou 3 pontos de tecnologia. Nenhuma compra com dinheiro real nem anúncio.

## 9. Não verificado

- Andar com o escudo armado: com W por 2 s o herói não saiu do lugar. O jogo tem animação de andar com escudo; a causa é ND.
- Quebra e conserto do escudo na tela.
- Efeito do botão de escudo dentro de cobertura.
- Se o item comprado continua depois de morrer e voltar na mesma batalha.
- Clique com mouse físico no ícone do Tesla Shield: no modo PC o cursor fica preso, então na prática deve ser inacessível (I).
- `onShield` e `onDropShield` chamadas por tecla: só os botões originais foram usados.

## 10. Integridade

320 arquivos protegidos e 28 do `kroma-studio` iguais antes e depois. `run/data/internal/data.fm` `4945ba03…2fc0`, `g152.exe` e o perfil de trailer também iguais. `logs/g16/` contém cópia de perfil e foi posta no `.gitignore`.

## 11. Decisões pedidas

1. Aprovar a G16.1 como está no §6?
2. Teclas **X** (escudo) e **G** (Tesla Shield), ou outras?
3. A G16.1 entra na versão normal do jogo, e não só na build de trailer? Recomendo a normal: são funções do original que ficaram sem acesso no PC.
