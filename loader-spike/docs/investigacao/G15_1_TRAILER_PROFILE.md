# G15.1: perfil desbloqueado para o trailer (`profiles/trailer/`)

**Data:** 2026-12-13. **Script:** `tools/make_trailer_profile.py`. **Código do jogo e builds:** nenhum alterado.
**Rótulos:** **C** confirmado na tela ou no arquivo salvo pelo jogo, **I** inferido, **ND** não determinado.

## Resultado

O perfil abre com tudo o que o trailer precisa, e o jogo **não corrigiu nenhum valor editado** depois de jogar, salvar e reabrir (C). O perfil real não foi tocado.

## O que foi desbloqueado

| Item | Antes | Agora | Rótulo |
|---|---|---|---|
| Patente | 4 | 20, a maior que alguma unidade exige | C |
| Prata e ouro | 4128 / 47 | 999.999 cada (o jogo permite até 2.147.483.647) | C |
| Munição especial (HE, AP, GOD) | 9 / 589 / 0 | 999 cada | C |
| Cartas | 24 de 129 | 129 | C no arquivo; a tela foi vista só em parte |
| Unidades | 10 de 67 | 67, incluindo landship, vampiro, tesla, cavalaria, navios e dirigíveis | C |
| Classes do herói | nível L.3, duas abertas | as 5 no nível máximo, L.6 | C |
| Armas | parte bloqueada | todas as das classes STANDARD e TESLA abertas, com melhorias em 10; as outras três classes usam a mesma regra | C para duas, I para três |
| Skins | 1 de 4 | 4: Nobleman, Noblewoman, Veteran, Gearman | C |
| Campanha e território | 6 mapas de 85 | 85 mapas com 3 estrelas; a tela mostra `L.87/87` e `251/251` | C |
| Tutoriais | 134 de 186 | 186 vistos. Nenhuma dica apareceu nas telas do teste | C |
| Armaduras | 6 | 16: um conjunto com os 2 tipos em cada uma das 5 raridades | C |
| Oficiais | 4 | 29: os 5 tipos em cada uma das 5 raridades. Até 3 ativos ao mesmo tempo | C |

**Como armaduras e oficiais foram feitos:** o script grava só a receita (tipo, raridade e semente). O próprio jogo criou nome, aparência, nível, armas e bônus ao carregar (C). As armaduras ficaram entre L.2 e L.46, e os oficiais entre L.4 e L.89.

## O que não foi feito, e por quê

- **Nível das cartas e das unidades:** ficou como estava, quase tudo em L.1. O teto muda por carta, e o nível só altera a força, não a aparência.
- **"Todas" as armaduras e oficiais possíveis:** não existe lista fixa. Cada semente gera um item diferente, então o conjunto cobre os tipos e raridades, não todas as combinações.
- **Campo da compra com dinheiro real** (`maxGeneratedTechPoints`): não usado. A patente 20 já libera tudo pelo caminho normal.
- **Unidades sem conteúdo** (1002, 1018, 1022, 1043, 1058, 1059): marcadas como abertas, mas continuam sem nome nem modelo.
- Três exércitos iniciais, baús e loja: sem mudança.

## O script

- Só escreve em `loader-spike/profiles/trailer/`. Recusou o perfil real, um caminho com `..`, uma pasta que era atalho, um arquivo inválido e a recriação por cima (C).
- Faz uma cópia `data.fm.trailer-N.bak` antes de cada mudança e confere a ida e volta na leitura e na escrita.
- A mesma entrada gera sempre o mesmo arquivo (C). Rodar de novo não duplica itens (C).

```powershell
py -I tools\make_trailer_profile.py create     # cria a partir do perfil real, que é só lido
py -I tools\make_trailer_profile.py unlock     # desbloqueia de novo
py -I tools\make_trailer_profile.py restore    # volta ao último .bak
py -I tools\make_trailer_profile.py show       # lista armaduras e oficiais
```

**Para refazer do zero:** apague a pasta `profiles\trailer` e use `create`. Para voltar ao jogo normal não é preciso nada: o perfil real continua onde estava.

## Testes (cópias do perfil, monitor 2, sem som, sem rede)

| Sessão | O que fez | Resultado |
|---|---|---|
| A | Hub, seleção de mapa, Armory, Officer's Tent, Quartel, cartas, QG e skins, loja, mapa estratégico 87, um turno, volta ao Hub, fechar | Sem erro |
| B | Skirmish com a classe Tesla, andar, atirar, RETREAT, volta ao mapa, fechar | Sem erro |
| C | Reabrir o perfil salvo pela B | Igual; só o contador de aberturas mudou |

## Teste físico (no Philips)

Dentro de `loader-spike`:

```powershell
.\build\g104d.exe --monitor 1 --run-dir profiles/trailer --controls-ini profiles/trailer/controls.ini --startup-ini profiles/trailer/startup.ini --graphics-ini profiles/trailer/graphics.ini
```

Com a `g152.exe` (G15.2) esse comando longo não é necessário: ela já usa essa pasta.

1. **Hub:** patente 20, 999999 de prata e de ouro.
2. **HEADQUARTERS:** as 5 classes em L.6. Clique no herói para ver as 4 skins.
3. **ARMORY e OFFICER'S TENT:** equipe uma armadura e ative oficiais.
4. **Mapa:** `251/251`. Entre num mapa qualquer e jogue um turno.
5. **SKIRMISH:** uma batalha curta e volta.
6. **Abra o jogo normal** (`.\build\g104d.exe --monitor 1`): seu progresso tem de estar como antes.

## O que não verifiquei

- Equipar armadura e skin novas e entrar na batalha com elas.
- Cada carta, unidade e arma em uso, uma por uma.
- Todas as dicas do tutorial em todas as telas; só nas que percorri.
- Vitória em batalha ou em mapa com a campanha já completa.
- Survival e Co-op com este perfil.

## Aviso

`profiles/trailer/` e `logs/g15/` **contêm cópias do seu perfil**. As duas pastas estão no `.gitignore`; não as envie a ninguém. `E:\noble_portable` continua ausente e não foi recriada.
