# G7.5 — Recarga a 60 fps

2026-11-30. Somente investigação; nenhum código foi alterado.

## Conclusão

1. **Não há diferença real de recarga entre 30 fps corrigido e 60 fps.** Normal: 4,945 s contra 4,988 s (60 fps foi 0,04 s **mais lento**, dentro do sorteio do próprio jogo). Rápida: 2,765 s nas duas.
2. **A janela da recarga rápida não muda:** 1,065 s nas duas builds.
3. **O arredondamento não explica a sensação.** Para a recarga ele vale no máximo 0,017 s a 30 fps e 0,008 s a 60 fps. O jogo sorteia ±0,1 s em cada recarga, bem mais que isso.
4. **Não há um segundo relógio** para a recarga rápida: ela usa o mesmo `DelayObject`, com a metade do tempo que falta.
5. **O que mudou de verdade:**
   - contra as builds sem a correção do sono, a recarga caiu de cerca de **7,1 s para 5,0 s** (1,4x). A diferença aparece tanto a 30 quanto a 60 fps;
   - a cadência da sua arma é 11% maior a 60 (0,150 s contra 0,167 s, G7.4). O pente esvazia antes e o ciclo tiro + recarga fica mais curto, sem a recarga mudar.

A causa da sua sensação é [inferência]: ou a comparação com a build antiga, ou o ciclo mais curto. Ainda não achei registro seu na `g69hudsleep.exe`.

## Medições (5 de cada, munição básica, modo PC, parado em campo aberto)

Início e fim da recarga lidos da memória da arma do herói (sinalizador `recarregando`), só leitura, sondagem de cerca de 1 ms. Na recarga rápida, o segundo R saiu dentro da janela nas 5 vezes (aviso com alfa 1,0 no registro).

| Tipo | Build | 1 | 2 | 3 | 4 | 5 | **Média** | Desvio |
|---|---|---|---|---|---|---|---|---|
| Normal | 30 fps | 4,932 | 4,999 | 4,965 | 4,898 | 4,932 | **4,945 s** | 0,038 |
| Normal | 60 fps | 4,931 | 5,099 | 4,949 | 4,998 | 4,965 | **4,988 s** | 0,067 |
| Rápida | 30 fps | 2,799 | 2,730 | 2,798 | 2,732 | 2,766 | **2,765 s** | 0,034 |
| Rápida | 60 fps | 2,765 | 2,716 | 2,782 | 2,799 | 2,765 | **2,765 s** | 0,031 |

| Janela da recarga rápida (aviso visível, sem apertar) | 1 | 2 | 3 | 4 | 5 | **Média** |
|---|---|---|---|---|---|---|
| 30 fps | 1,064 | 1,065 | 1,065 | 1,065 | 1,065 | **1,065 s** |
| 60 fps | 1,064 | 1,065 | 1,065 | 1,064 | 1,065 | **1,065 s** |

- Duração em quadros: 147 a 150 a 30 fps e 296 a 306 a 60 fps, isto é, o dobro de quadros para o mesmo tempo.
- Para comparar (G7.4, `g69loader.exe`, sem a correção do sono): recarga 7,11 e 7,05 s; aviso visível 1,526 s.
- Com 5 repetições não dá para separar diferenças menores que cerca de 0,05 s; o arredondamento é menor que isso.

## Mecanismo (x86-64, `llvm-objdump`, só leitura)

| Endereço | Função | O que faz |
|---|---|---|
| 0xefe1e0 | `Controls::onReloadWeapon` | pedido da recarga normal |
| 0xfc08b0 | `CWWeapon::reload` | calcula a duração, em segundos |
| 0xfc0d02–0xfc0d25 | idem | soma um sorteio de −0,1 a +0,1 s quando a duração passa de 0,1 s |
| 0xfc0ea0 | `Usable::reload` | agenda o fim da recarga |
| 0xfc10ef | idem | `Delay::call(fim da recarga, duração)` |
| 0xb9b311–0xb9b322 | `DelayObject::call` | `roundf(segundos × fps)`: vira quadros inteiros |
| 0xb9bf30 | `DelayObject::_onUpdate` | desconta 1 por quadro × velocidade do jogo (1,0) |
| 0xefcd30 | `Controls::showFastReload` | cria o aviso (campo `Controls+0xb58`) |
| 0xefe090 | `Controls::onFastReload` | envia a ação 0xd2 |
| 0x1011e51–0x1011ef0 | `ActionController::doGameAction` | aplica a recarga rápida |

**Recarga rápida** (0x1011e51):

```
1011e8b: call *0x4d8          ; tempo que falta
1011e9d: call *0x4c8          ; encerra a recarga atual
1011eb0: addss -1.0           ; tira 1 do pente (a recarga nova não é recusada por "pente cheio")
1011ebe: mulss 0.5            ; metade do que faltava
1011ede: call Usable::reload  ; mesma rotina, mesmo DelayObject
1011eea: restaura a duração original da arma
```

- Por isso o total depende de quando você aperta: cerca de (5 + instante) ÷ 2. Apertar mais cedo termina antes: 0,3 s dá 2,65 s; 1,0 s dá 3,0 s. Vale igual a 30 e a 60.
- Esta segunda recarga chama `Usable::reload` direto, sem passar por `CWWeapon::reload`: não há novo sorteio.
- A constante 0,5 está em 0x8211c4; o sorteio usa 0x82171c (−0,1) e 0x820cac (+0,1). Nenhuma depende do FPS.

**O que muda com o FPS:**

| | 30 fps | 60 fps |
|---|---|---|
| Quadros de uma recarga de 5,0 s | 150 | 300 |
| Passo do arredondamento | 0,0333 s | 0,0167 s |
| Erro máximo | ±0,017 s | ±0,008 s |

## Outros fatores da duração (valem nas duas builds)

`CWWeapon::reload` multiplica a duração por valores da unidade, da moral e do suprimento. Dois que li:

- moral da equipe no nível 0: duração ×2 (0xfc09b4), quando o esquadrão não está isento;
- falta de suprimento do exército: ×(1 + 4 × falta) (0xfc0ad4).

Há outros (×0,5 em 0xfc0b89 e ×3 em 0xfc0bcc) cujas condições não identifiquei. Entre duas batalhas em condições diferentes, a recarga pode mudar bastante sem relação com os fps. A arma tem 10 s na tabela e recarregou em cerca de 5 s; não determinei qual fator aplica essa metade.

## Não medido

- Outras armas e munições (AP e HE não usadas), recarga automática com o pente vazio e recarga em cobertura.
- Teclado e mouse físicos; os toques foram por roteiro.
- Segundo R repetido na mesma recarga. O `onFastReload` do jogo não verifica no código se já foi usado; o aviso some em 0,1 s. Se dois toques couberem nesse intervalo, a recarga pode cair pela metade duas vezes. Nos seus registros da `g73` cada recarga tem um só R rápido, então não foi isso.
- Nenhuma medição do aparelho.

## Para separar as hipóteses

Recarregue 3 vezes em cada build e conte os segundos. Aperte **1** (básica) antes.

```
.\build\g69hudsleep.exe --run-dir logs\g75\run-copy-N30 --log logs\g75\run-user-30.log --seconds 1800
.\build\g73loader.exe --run-dir logs\g75\run-copy-N60 --log logs\g75\run-user-60.log --seconds 1800
```

Se a de 60 ainda parecer recarregar mais rápido, me diga a arma, a munição e se estava em cobertura. É o que eu não medi.

## Integridade

- `hashes-before.sha256` e `hashes-after.sha256` **iguais** (inclui `data.fm` `e25e4b517a14eee47d0753c819329b9f246d6e54b0fe9938e124cc50c25d36ef`, `controls.ini`, `src/*`, as duas builds, a biblioteca e AGENTS.md).
- Execuções em cópias do perfil, com munição básica; AP 22 e HE 80 no início das quatro partidas. Nenhuma chamada de compra ou de exibir anúncio; loja não aberta; saída 0 nas quatro.
- Registros e medições: `logs/g75/` (`run-*.log`, `N30/N60/Q30/Q60.pkl`, `probe.py`, `rep.sh`, `an.py`). Leitura: `py -I logs/g75/an.py N30 N60 Q30 Q60`.
- `g67loader.exe` e `build/g66loader.exe` não foram usados. Sem commit, push ou upload.
