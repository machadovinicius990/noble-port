# G8.2 — base para mods (com D7 a D12)

01/12/2026. Implementação e testes em cópias do perfil. Sem commit, push ou upload. Nada gasto; anúncio nenhum acionado.
Executável novo: `build/g82loader.exe` `de7b2e59…`. `g711`, `g712` e `g713loader` iguais.

## Resultado

| Teste | Resultado | Evidência (`logs/g82/`) |
|---|---|---|
| 1. Sem `mods.ini` igual ao `g713` | **passou**: 59,99 fps (g713) contra 59,97 e 59,98 (g82, duas medidas); quadros > 20 ms: 6 contra 13 e 12; pior 34 / 44 / 33 ms. Dentro da variação da G7.13 (15 quadros > 20 ms) | `run-F713`, `run-F82`, `run-F82b`, `*-presentmon.csv` |
| 2. Multiplicador 1,0 / 2,0 / 0,5, nos dois lados, sem o herói, sem cartas | **passou** | `run-T2a`, `T2b`, `T2c` |
| 3. Batalha até o fim, volta ao mapa, mod retirado | **passou**: vitória com o mod em 0,1, volta ao mapa; depois, sem o multiplicador, a unidade nova tem 95 de vida, como o original | `run-T3b`, `T3b-shot-13…`, `T3b-h1.png`, `run-T3c` |
| 4. Dois mods (2,0 e 1,5 = 3,0); desligar um | **passou**: 3,0×; só o de 1,5 ligado dá 1,5× | `run-T4a`, `run-T4b` |
| 5. Tabela de validação e queda proposital | **passou**: as 13 situações e a queda | `run-T5a`, `run-T5b`, `run-T5c` |
| 6. LEVEL DETAIL L1 a L6 com `on_save` encadeado | **passou**: L1 2/NORMAL, **L2 1**, **L3 1**, L4 0, L5 0, L6 1. Em L2 e L3 o salvamento foi comprovado pelo `on_save` do mod observador. Sem mods: também 1 | `run-L1…L6`, `run-L3a`, `run-N2`, `run-N3` |
| 7. `run/data/` e perfis-fonte intocados | **passou**: 19 cópias de origem iguais depois; `run/data` igual | `HASHES_BEFORE/AFTER.sha256` |
| 8. Mod compilado fora da árvore, só com o cabeçalho | **passou** com Clang (llvm-mingw). MSVC não está instalado; não testei | `testmods/` |

### Teste 2: valores lidos na memória (missão 1)

| Unidade | Original (1,0) | 2,0 | 0,5 |
|---|---|---|---|
| Infantaria 1004, 7 do inimigo: vida / dano | 95 / 100 | 190 / 200 | 48 / 50 |
| Oficial 18000, aliado (D10) | 1125 / 77,5 | 2250 / 155 | 563 / 38,75 |
| Herói 1000 | 300 / 81 | 300 / 81 | 300 / 81 |

O jogo arredonda a vida: 47,5 vira 48. O dano é exato.

### Teste 5: validação

`Bad-Id`, id repetido, valor diferente de on/off, seção desconhecida, pasta ausente, `mod.ini` ausente, DLL ausente, id diferente da pasta, `api = 2`, DLL inválida (erro 193), `mod_set_api` recusando (7), chave desconhecida e pasta que é um link: todos com o aviso esperado. Os outros mods seguiram ligados. Valores fora da faixa (50) e não finitos foram descartados com aviso.
**Queda:** o log nomeou o mod ("inside its DLL") e gravou `disabled.txt`. Na abertura seguinte ele veio desligado, com o aviso, e o outro mod seguiu ligado.

## O que mudou

| Arquivo | Mudança |
|---|---|
| `include/noblemen_mod.h` | novo: API versão 1 |
| `src/mods.cpp`, `src/mods.hpp` | novos: leitura, validação, carga, API, ganchos, perfil separado, queda |
| `src/loader.cpp` | +11 −3 linhas: chamadas, `--mods-ini` (só para testes), G7.13 movida para o GOT (D11). Diff em `loader.cpp.diff` |
| `build.sh` | compila `mods.cpp`, liga `bcrypt` (hash da biblioteca), gera `g82loader.exe` |
| `run/mods.ini`, `run/mods/unit_multiplier/` | estrutura instalada **com o mod desligado**: o jogo do dia a dia não muda |

`platform.cpp`, `gl_gen.inc`, `shims.*`, `data.fm` e a biblioteca: iguais.

**Endereços:** só os aprovados. Os 5 slots de `initAfterPositioning`, `Player::load` (vtable 0x15bf9a0), GOT 0x16ee650 e `applyStatBonus` 0x11fcea0, mais os campos de D8. Todos são conferidos antes de qualquer gancho; se algum não bater, os mods ficam desligados.

## Pontos para saber

1. **`mod_init` não roda na thread do jogo.** Ele roda na thread de partida do loader, depois dos construtores. Nesse momento a thread do jogo ainda não existe, então não há concorrência. Os outros quatro ganchos rodam na thread do jogo (medido). Está documentado no cabeçalho.
2. **A queda só é atribuída a um mod** se acontece dentro da DLL dele ou enquanto o loader o chama. Um mod que trate as próprias exceções com SEH também é encerrado: o tratador do loader age primeiro.
3. **D9 na prática:** com uma carta de +20%, x2,0 dá x2,2. Os testes foram feitos sem cartas: os valores bateram exatamente com 2,0, 3,0 e 0,5.
4. **Perfil separado (D1):** cada cópia de teste ganhou a sua pasta `-mods`. No uso real, será `run/data-mods/`, criada na primeira vez que um mod for ligado. Uma cópia interrompida deixa `*-mods.tmp`, e o loader se recusa a seguir até que ela seja apagada.
5. **Em aberto, como na G8.2:** `upgrade*WeaponTo` (armas entregues depois) e resolução automática de batalha. Não encontrei nenhum dos dois em uso.
6. O mod observador de teste (`faulty.dll` no modo 0) gera uma linha por unidade no log; isso é proposital.

## Erros meus nesta etapa

- Na primeira tentativa do teste 3, o roteiro girava a câmera para longe dos inimigos. Na segunda, um perfil de campanha (T3) não deixou selecionar o exército. Venci na terceira, só andando e atirando em frente.
- Na verificação final com `run/mods.ini` desligado, abri o loader antes de terminar de copiar a pasta de teste. Só afetou essa pasta (`run-copy-OFF`).

## Integridade

`data.fm` real `001c6f96…` e biblioteca `51ab41be…`: iguais. `run/data` não mudou. Hashes em `G8_2_HASHES.sha256`.
