# G15.2: mapa, hora, clima e chão por arquivo (build de trailer)

**Data:** 2026-12-13. **Build:** `build/g152.exe` (`125e5e073b7361f2dd19c46066c5ee1f6e06720e708db35816a5b7d9a0e05b22`), que é a `g104d` mais `-DG15_TRAILER`.
**Só para gravar o trailer.** Nunca entra na build normal nem na versão final. **Rótulos:** **C** confirmado, **I** inferido, **ND** não determinado.

## Resultado

O botão SKIRMISH abre a cena escrita em `profiles/trailer/trailer_battle.ini` (C). Chuva, neve no chão, neve caindo e deserto funcionam. **16 cenas abertas, nenhum erro.** A matriz pedida (12 mapas × 4 períodos × chuva) **não foi completada**: você pediu para parar os testes. Faltou ver 5 mapas e o entardecer.

## O arquivo

```ini
mapa = floresta      # planicie, cemiterio, campo_aberto, floresta, porto, praia, vila, vila_praia, cidade, ponte, fazenda, pantano
periodo = noite      # manha, dia, entardecer, noite
chuva = sim          # sim, nao   (com chao = neve, "sim" faz nevar)
chao = normal        # normal, neve, deserto
```

- É lido de novo a cada clique em SKIRMISH; não precisa fechar o jogo (C).
- Chave ausente ou valor inválido: aquele item volta ao sorteio do jogo, com aviso no log. Sem arquivo, tudo volta ao sorteio. A leitura foi testada fora do jogo com cinco arquivos (C); o sorteio nativo depois do aviso não foi visto em tela (I).
- O modelo está em `tools/trailer_battle.example.ini`.
- **As tropas continuam sorteadas.** Escolher tropas é a G15.3.
- **O rio continua sorteado** (35%), exceto em `cidade` e `ponte`, que o jogo nunca sorteia.
- O céu seco é sorteado entre 4, então a mesma manhã pode sair clara ou nublada.

## Neve e deserto

| Pergunta | Resposta |
|---|---|
| O chão fica branco? | Sim, muito bem, na `planicie` (C) |
| Nevando? | Sim: céu cinza e flocos (C) |
| A grama continua verde? | **Sim**, tufos verdes sobre a neve (C) |
| As árvores continuam verdes? | Sim, as do campo e as do horizonte (C) |
| É aceitável? | Na `planicie`, sim para planos abertos: há pouca grama. De perto, os tufos verdes aparecem |
| E na cidade e no porto? | O efeito é fraco: muda a terra, mas o calçamento e os prédios ficam iguais (C) |
| E na floresta e na fazenda? | Não vistas. Devem destoar mais, por terem muita vegetação (I) |

**Trabalho extra, se quiser neve perfeita:** trocar a textura da grama e das folhas por versões claras. A G14.1 já permite trocar textura por mod, mas a troca valeria para todas as cenas enquanto o mod estivesse ligado. Não foi feito.

O deserto ficou convincente na `planicie` (chão de areia, com tufos verdes). Na `ponte` com chuva o chão continuou esverdeado.

## Cenas abertas (C)

| Mapa | Cenas |
|---|---|
| planicie | manhã seca, manhã com chuva, dia normal, dia com neve, dia nevando, dia deserto |
| cemiterio | manhã seca, manhã com chuva |
| campo_aberto | manhã seca, manhã com chuva |
| floresta | manhã seca, manhã com chuva, noite com chuva |
| porto | dia nevando |
| cidade | dia com neve |
| ponte | manhã com chuva, deserto |
| **praia, vila, vila_praia, fazenda, pantano** | **não abertos** |

- **Desempenho:** 16,6 ms por quadro em média (60 quadros/s); a pior cena, cemitério com chuva, teve 17,3 ms. Medido por 5 segundos em cada uma de 15 cenas.
- **Memória:** de 543 a 732 MB em uso; ficou estável em 8 batalhas seguidas na mesma sessão.
- **Modo Diretor:** abriu em todas as cenas, com pausa e HUD escondido (C).
- 0 falhas de textura e de shader, 0 quedas.

## Segurança

- A build **recusa abrir** com o perfil, os controles ou as opções de `run/`, e também quando não existe perfil de trailer (C, três recusas testadas).
- Usa só `profiles/trailer/`: perfil, controles, opções e janela. O log vai para `logs/trailer.log`. O título da janela mostra `[TRAILER]`.
- **Build normal:** sem `-DG15_TRAILER`, o código de `g104d` e `g141` depois do pré-processador é **idêntico** ao de antes (C). Só `src/loader.cpp` e `build.sh` mudaram; o resto está em `src/g152_trailer.cpp`. Nenhum executável anterior foi tocado.
- Só memória: 3 ponteiros trocados, com conferência antes (`setUpSkirmishBattle`, `setUpEnvironment`, `getProbability`). A biblioteca não muda.

## Teste físico (no Philips)

Dentro de `loader-spike`:

```powershell
.\build\g152.exe --monitor 1
```

1. O título tem de mostrar `[TRAILER]` e o Hub, patente 20.
2. Mapa → SKIRMISH → CONTINUE → CONTINUE: floresta à noite, com chuva.
3. **F3** abre o Modo Diretor e **H** esconde as legendas.
4. Saia com **Esc → RETREAT → OK**. Edite `profiles\trailer\trailer_battle.ini` para `mapa = planicie`, `periodo = dia`, `chuva = sim`, `chao = neve`, salve e clique em SKIRMISH de novo: tem de estar nevando.
5. Experimente os que não abri: `praia`, `vila`, `vila_praia`, `fazenda`, `pantano`, e `periodo = entardecer`.
6. Escreva um valor errado, como `mapa = lua`: o jogo sorteia o mapa, com aviso em `logs\trailer.log`.
7. Abra o jogo normal (`.\build\g104d.exe --monitor 1`) e confira que seu progresso está intacto.

## O que não verifiquei

1. `praia`, `vila`, `vila_praia`, `fazenda` e `pantano`.
2. O período `entardecer`, e a noite sem chuva pelo arquivo.
3. Neve e deserto fora de planície, cidade, porto e ponte.
4. O jogo em tela depois de um arquivo ausente ou inválido.
5. Batalha até o fim em cada cena; só entrei, capturei e saí.
6. Som da chuva e da neve: tudo rodou sem áudio.
7. A `g104d` e a `g141` não foram recompiladas nem reabertas para comparar; a prova é o código idêntico.

## Avisos

- `profiles/trailer/` e `logs/g15/` contêm cópias do seu perfil e estão no `.gitignore`.
- `E:\noble_portable` continua ausente e não foi recriada.
