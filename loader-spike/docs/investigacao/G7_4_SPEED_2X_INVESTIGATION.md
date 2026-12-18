# G7.4 — Por que 60 fps parece 2x mais rápido

2026-11-29. Somente investigação; nenhum código foi alterado. Aguarda a sua confirmação do sintoma.

## Conclusão

1. **O 2x não se reproduziu.** Entre 30 fps corrigido (`g69hudsleep.exe`) e 60 fps (`g73loader.exe`), tudo o que medi dura o mesmo: razão **1,00**, com duas exceções de arredondamento de 3% a 11% (cadência de algumas armas).
2. **Não encontrei multiplicador dobrado nem constante por quadro sem escala.** `gameSpeed` vale 1,0 nas duas builds; o passo cai para a metade e a escala por quadro também (0,5).
3. **A diferença grande é contra as builds antigas, sem a correção do sono**, que rodavam a 70% da velocidade. De `g69loader.exe` para `g73loader.exe`: **1,42–1,44x** em movimento e animação (recarga: 1,40x), e **1,59x** na cadência do herói.
4. **Explicação mais provável da sensação [inferência]:** nos registros de sessões suas que encontrei, a última antes da `g73` é a da `g68` (média de 19,7 quadros por segundo). Não achei registro seu com a build de 30 fps corrigida (`g71cloader.exe` ou `g69hudsleep.exe`). Se isso estiver certo, você comparou 0,70 com 1,00, e o dobro da fluidez aumenta a impressão. Só você pode confirmar.

**O que eu não posso afirmar:** que a velocidade 1,00 é idêntica à do celular. Não há medição do aparelho. O valor 1,00 vem do próprio jogo: um segundo de jogo por segundo real.

## Como medi

- Leitor externo só de leitura (`logs/g74/probe.py`, `probe2.py`): a cada atualização do jogo, posição e rumo do herói e das unidades, quadro de animação e estado de cada arma, contra o cronômetro do Windows. Nenhuma instrumentação dentro do jogo.
- Mesma sequência de teclas nas três builds, por roteiro (`seq.sh`, `seq2.sh`, `seq3.sh`), em Skirmish.
- Três builds: 21 fps (`g69loader.exe`, sem correção do sono), 30 fps (`g69hudsleep.exe`), 60 fps (`g73loader.exe`).
- **Munição:** selecionei a básica (tecla 1, infinita) na cópia do perfil antes de atirar; o roteiro recusa atirar se ela não estiver selecionada. AP 22 e HE 80 em todas as partidas.

## Medições

| Ação | 21 fps (sem correção) | 30 fps | 60 fps | **60 ÷ 30** (velocidade) | 60 ÷ 21 |
|---|---|---|---|---|---|
| Relógio da batalha, jogo/real | 0,70 | 1,000 | 1,000 | **1,00** | 1,43 |
| Herói andando | 199 u/s | 285 u/s | 285 u/s | **1,00** | 1,43 |
| Herói recuando | 149 | 214 | 214 | **1,00** | 1,44 |
| Herói correndo (Shift) | 259 | 370 | 370 | **1,00** | 1,43 |
| Unidades, marcha lenta | 52–53 | 75 | 75 | **1,00** | 1,42 |
| Unidades, corrida | 157–158 | 225 | 225 | **1,00** | 1,43 |
| Unidades, outras | 63 / 188 / 272 | 90 / 270 / 390 | 90 / 270 / 390 | **1,00** | 1,43 |
| Animações (quadros-chave por s) | 20,9 | 30,0 | 30,0 | **1,00** | 1,43 |
| Recarga normal do herói | 7,11 / 7,05 s | 5,03 / 4,93 s | 5,07 / 5,06 s | **1,00** | 1,40 |
| Janela da recarga rápida | 1,526 s | 1,067 s | 1,067 s | **1,00** | 1,43 |
| Recarga com a rápida acertada (mesmo instante) | — | 2,77 s | 2,78 s | **1,00** | — |
| Cadência do herói (0,15 s na tabela) | 0,238 s | 0,167 s | 0,150 s | **1,11** | **1,59** |
| Arma de 0,65 s na tabela: pausa entre tiros | 0,904 s | 0,633 s | 0,633 s | **1,00** | 1,43 |
| Arma de 0,80 s: pausa entre tiros | 1,095 s | 0,767 s | 0,783 s | **0,98** | 1,40 |
| Arma de 0,20 s (IA): pausa entre tiros | 0,238 s | 0,167 s | 0,183 s | **0,91** | 1,30 |
| Recarga de 10 s (IA) | 13,45 s | 9,43 s | 9,48 s | **0,99** | 1,42 |
| Recarga de 7 s (IA) | 9,92 s | 6,93 s | 6,98 s | **0,99** | 1,42 |
| Mouse: giro por pixel (200 px em 1 s) | ~13 °/s | ~13 °/s | ~13 °/s | **1,00** | 1,00 |

- As pausas entre tiros são vistas de fora, quadro a quadro, e por isso saem até um quadro menores que o valor real. Isso explica 0,91–0,99 nas linhas da IA: a medida a 60 tem metade do erro.
- O movimento do mouse não depende do quadro em nenhuma build.
- Arquivos: `P21-*.pkl`, `P30-*.pkl`, `P60-*.pkl` (movimento, armas, unidades); `P21x-c`, `Q30-c`, `Q60-c` (animação, janela da recarga); `F30-c`, `F60-c` (recarga rápida). Leitura: `an.py`, `an3.py`, `an4.py`.

## Mecanismo no código (x86-64, só leitura)

`Global::setFps` (0xb9dd60) muda **o limite de quadros e o passo da lógica**. Passo fixo, sem tempo real entre quadros:

| Endereço | Função | O que faz | A 30 | A 60 |
|---|---|---|---|---|
| 0xb9dd60 | `Global::setFps` | `frameTime` = 1/fps | 0,03333 | 0,016667 |
| idem | idem | `fpsFrom30Modifier` = 30/fps | 1,0 | 0,5 |
| idem | idem | `fpsUSec` (limite do laço) | 33.333 | 16.667 |
| 0xf558aa | `Environment::update` | relógio += `frameTime` × `globalGameSpeed` | 1,0 | 1,0 |
| 0x10b8c32 | `Game3DEnvironment::update` | idem | 1,0 | 1,0 |
| 0x1025038 | `Movable::getMoveSpeed` | velocidade × `fpsFrom30Modifier` | ×1 | ×0,5 por quadro, o dobro de quadros |
| 0x10a08df | `Game3DModel::inputMoveAction` | idem | ×1 | ×0,5 |
| 0x10f2080 | `GameProjectile::getSpeedMultiplicative` | idem (projéteis) | ×1 | ×0,5 |
| 0xd3d642 | `DisplayObject::updateAnimationFrame` | avança 1/fps por quadro | 1/30 | 1/60 |
| 0xb9b311 | `DelayObject::call` (todos os atrasos: recarga, pausa, QTE) | `roundf(segundos × fps)` quadros | — | — |
| 0x121da8c, 0x106fca0, 0x1089a0a, 0xf8faf8, 0x12df228 | sujeira, mapa, IA estratégica, Hub, bombardeio | intervalo em quadros = fps × constante | — | — |
| 0xde4d99, 0x10a7856 | clima, efeito de atordoar | `frameModulus30Fps` | 1 | 2 |

Trecho da única diferença que encontrei:

```
b9b311: movq  Global::fps
b9b318: movss (%rax), %xmm0
b9b31c: mulss segundos, %xmm0
b9b322: callq roundf            ; o atraso vira um número inteiro de quadros
```

**Efeito do arredondamento** (não é 2x; é o original funcionando com mais precisão a 60):

| Atraso na tabela | A 30 fps | A 60 fps | Diferença |
|---|---|---|---|
| 0,15 s (arma do herói) | 5 quadros = 0,1667 s | 9 quadros = 0,150 s | 60 fps atira 11% mais rápido |
| 0,65 s | 20 quadros = 0,6667 s | 39 quadros = 0,650 s | 2,6% mais rápido |
| 0,20 / 0,40 / 0,50 / 0,80 / 1,00 s | exato | exato | nenhuma |

**Um ponto ou vários?** Nenhum ponto causa 2x. O fator de 1,43 tem um ponto só, já conhecido: o sono do laço (`OSPlugin::gameThreadAndRenderThread` → `Threads::sleepUSeconds`), corrigido na G7.1c. Ele afeta tudo ao mesmo tempo.

## Não medido

- QTE do sabre, projéteis, câmera e efeitos: só código (usam `DelayObject`, `fpsFrom30Modifier` e `frameTime`), sem cronometrar.
- Modo estratégico e menus.
- Mouse e teclado físicos. Uma tela, uma missão, uma arma do herói.
- Não li função por função as 110 que usam `frameTime`. Uma constante por quadro em algum sistema fora desta lista continua possível.

## O que preciso de você

Para separar as duas hipóteses, compare as duas builds **com a correção**, na mesma batalha:

```
.\build\g69hudsleep.exe --run-dir logs\g74\run-copy-Q30 --log logs\g74\run-user-30.log --seconds 1800
.\build\g73loader.exe --run-dir logs\g74\run-copy-Q60 --log logs\g74\run-user-60.log --seconds 1800
```

- Se as duas parecerem **igualmente rápidas**, a causa é a correção do sono (0,70 → 1,00), não os 60 fps.
- Se só a de 60 parecer mais rápida, diga **qual ação**: eu não a medi, e ela vira o próximo alvo.

São cópias do perfil. Não conferi qual munição ficou salva nelas: aperte **1** (básica) antes de atirar.

## Integridade

- `hashes-before.sha256` e `hashes-after.sha256` **iguais**: `data.fm` (`e25e4b51…`), `controls.ini`, `src/*`, `build.sh`, `g69hudsleep.exe`, `g73loader.exe`, biblioteca e AGENTS.md.
- Nenhuma build nova. Execuções com cópias do perfil; AP 22 e HE 80 nas partidas; loja não aberta, anúncio recusado, 0 chamadas de compra ou de exibir anúncio; saída 0 nas oito execuções.
- PresentMon (30 e 60 fps): `logs/g69/hudsleep/M1-presentmon-w*.csv`, `logs/g73/F1-presentmon-w*.csv`; antes da correção: `logs/g71b/`. Não refiz estas capturas.
- `g67loader.exe` e `build/g66loader.exe` não foram usados. Sem commit, push ou upload.
