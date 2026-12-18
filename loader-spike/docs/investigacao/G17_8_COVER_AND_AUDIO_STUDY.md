# G17.8 — Estudo: cobertura sem colisão e armas sem som (build de trailer)

Data: 2026-12-15. Só estudo e diagnóstico: nenhum código do carregador alterado, nenhuma build nova.
Testes em cópias isoladas (`logs/g18/g178/`), offline, `--monitor 2`. Rótulos: **C** medido/visto, **I** inferido, **ND** não determinado.

## 1. Resultado em uma frase

Os dois defeitos só existem no **modo MACHINIMA** (a partir da `g175`). A build normal e a build de trailer fora do MACHINIMA atiram, têm som e entram na cobertura (C). A causa é a mesma: a G17.5 passou a congelar também o esquadrão do herói no MACHINIMA (C pelo código; o elo com a cobertura é I forte).

## 2. Ponto exato

Diff `g174` → `g175` (C):

```cpp
// src/g174_scene.cpp:290 (antes)
return s && s != g_player && !g_asq.count(s);
// src/g175_scene.cpp:299 (depois)
return s && (s != g_player || g_mach_on) && !g_asq.count(s);
// idem na guarda do Squad::gameUpdate, g175_scene.cpp:303
if (g_on && (g_asq.count(s) || (g_s.freeze && (s != g_player || g_mach_on))) && !melee_squad(s)) { ... return; }
```

Antes, o esquadrão do herói (`g_player`) era sempre poupado. Com `|| g_mach_on`, no MACHINIMA ele cai em `frozen()` como qualquer outro.
A `g175b` (`src/g175b_scene.cpp:316–321`) estendeu o bloqueio para antes do F6: `if (g_mach_on && !g_on) return squad_of(m) != nullptr;`. Assim o herói fica congelado desde o primeiro quadro da batalha.
A `g176` herdou o mesmo código. Nela, `h_can`/`h_use`/`h_ai` recusam qualquer modelo que esteja em `frozen()`.

Efeito por gancho no herói, no MACHINIMA:

| Gancho (endereço) | Efeito no herói | Rótulo |
|---|---|---|
| `canAttack` / `useWeapon` (`h_can`, `h_use`) | arma recusada: sem tiro, sem som de tiro | C (código + munição 60/60 com 9 cliques) |
| `CWModel::updateAI` (slot 0x16a6c08, `h_ai`) | update do modelo bloqueado | C (código) |
| `Squad::gameUpdate` (0xf07b50, `h_squad`) | update do esquadrão bloqueado | C (código) |
| cobertura (`Squad::getClosestCoverNodeTo`, nós por esquadrão; `CWModel::setCoverTo`) | não roda | I forte |

## 3. Parte A — cobertura

**A1. Modos.**

| Corrida | Build | Modo | Tiros (munição) | Sacos de areia |
|---|---|---|---|---|
| N1 | g161b (normal) | — | 60 → 54 | parou e agachou (C) |
| T1 | g161t | trailer, sem MACHINIMA | 54/60 | agachou (C) |
| T2 | g174 | trailer, sem MACHINIMA | 54/60 | agachou (C) |
| T3 | g176 | trailer, sem MACHINIMA | 54/60 | agachou (C) |
| T4 | g176 | MACHINIMA | 60/60 (9 cliques no log) | não agachou (C); posição inicial diferente |
| T5 | g175 | MACHINIMA | 60/60 | não agachou, parece atravessar (C visual, inconclusivo) |
| W1 | g176 | MACHINIMA, andando | — | **atravessa os sacos sem parar** (C visual: `W1-w0` sacos logo à frente, `W1-w3` já para trás) |
| W2 | g176 | MACHINIMA, andando | — | inconclusivo (não havia sacos no caminho) |
| T6 | g173c | trailer | 60/60 | inconclusivo: os cliques não chegaram ao tiro (0 "attack stick") |

Capturas: `logs/g18/g178/shots/` (`T1T6.png`, `T2.png`, `*-a0..a4`, `W1-w0..w7`, `W2-w0..w7`).

**A2. Bisseção.** A `g156b`, a `g161b` e a `g172` não foram rodadas no MACHINIMA porque esse modo só existe a partir da `g175`. Fora do MACHINIMA, `g161t`, `g174` e `g176` estão corretas. O defeito aparece na `g175`, que é a primeira build com o modo, e o diff está acima (C).

**A3. Agacha? Só colisão ou também proteção?**
- No MACHINIMA o herói não agacha e atravessa os sacos (C visual em W1).
- O jogo não tem colisão física do herói com a cobertura: o que faz ele "bater" no saco é a cobertura automática (`CWModel::endAutoRunForCover`), que roda no update do herói (I forte). Com o update bloqueado, os sacos viram cenário atravessável.
- Proteção: durante a cena (`g_on`) a G17.6 recusa todo dano (`h_dmg`), então a proteção da cobertura não faz diferença enquanto a cena roda (C pelo código). Fora da cena, no MACHINIMA, sem IA ninguém atira (I).

**A4. Mapas e objetos.** O defeito não depende do mapa (I): é toda cobertura (sacos, muros baixos, cercas com zona de cobertura) em qualquer mapa, porque o bloqueio é no herói, não no objeto. Testado só em planície.

**A5. Quem é afetado.**
- No MACHINIMA: o herói (C) e todos os outros esquadrões, aliados e inimigos (C pelo código), porque nenhum tem IA, e a cobertura das unidades comuns é decisão da IA.
- Os atores da cena andam pela navegação, sem cobertura (C, comportamento da G17.2).
- Fora do MACHINIMA: nada muda (C, T1–T3).

## 4. Parte B — som das armas

**B1. Só no trailer?** Só no MACHINIMA (C pela ausência de tiro).
- Com áudio ligado (WASAPI, `--audio-stems` em cópia), N1 (normal) e T3 (trailer sem MACHINIMA) têm som de batalha contínuo e o tiro do herói gastou munição.
- Contagem de players de áudio criados: N1 ≥ 300 em 127 s; T3 ≥ 200 em 76 s; T4 ≥ 50 em 61 s (herói andando, sem tiro) (C, log G10.3a).
- O que dá para verificar sem ouvir: contagem de players e de vozes, nomes notados no log da cena e o WAV gravado. O detector de início de tiro no WAV **não passou na validação**: não achou nem os tiros da N1, que comprovadamente aconteceram. Nenhuma conclusão sobre o som foi tirada dele.

**B2. Como o jogo toca o tiro (C).** `Game3DModel::playAttackSound(bool)` (0x109a470) sorteia um nome da lista do modelo (`+0xf30..+0xf38`, `MathUtility::randInt`) e chama `SoundManager::play(nome, x, y, z)` (plt 0x151b8e0) ou `SoundManager::play(nome)` (plt 0x1514db0). O log da cena só vê as sobrecargas com 7 argumentos e `playDelayed`, por isso os tiros nunca aparecem nele.

**B3. Por que não toca.**
- Tiro do herói: a arma é recusada (`h_can`/`h_use`), então não há tiro nem som (C).
- Tiro encenado da G17.6 (S1, g176 MACHINIMA, 8 salvas de 6 tiros, 12 projéteis por salva, C):
  - só **4 players de áudio** foram criados na sessão inteira de 66 s, contra centenas nas batalhas normais (C);
  - durante as salvas (47,1–52,0 s) tocam só vozes longas já existentes (22050 Hz, até 11 s de vida), sem voz nova curta de tiro (C, log G10.3b).
  - Conclusão: o tiro encenado está mudo (I forte).
- Causa exata do silêncio: **ND**. Hipóteses:
  - `playAttackSound(false)` não chega ao `SoundManager` (lista vazia no modelo ou guarda interna);
  - o som exige um estado do modelo que a cena não monta (arma ativa, `useWeapon` real).

**B4. Outros sons.** Nos logs do usuário (sessões de 14:30 e 14:44, g176, MACHINIMA, áudio WASAPI) tocam vozes (`voice_fire1-4`), som de surgimento e motor do zepelim (C). O motor de som funciona; falta só o tiro.

**B5. Tiro encenado da G17.6.** Também mudo (I forte, ver B3). No relatório da G17.6 eu descrevi o tiro como "visível: clarão, fumaça, traçante". O som não foi verificado lá, e isso devia ter sido dito.

## 5. Parte C — plano (não implementado)

| Defeito | Correção mínima | Custo | Risco | Precisa de sonda? |
|---|---|---|---|---|
| Herói sem tiro e sem cobertura no MACHINIMA | Voltar a poupar o herói e seu esquadrão: no MACHINIMA, `frozen()` e as guardas de `h_squad`/`h_can`/`h_use`/`h_ai`/`h_model` não se aplicam a `g_player`. Só numa build nova (`-DG178`), sem mudar a `g176`. | baixo (poucas linhas) | baixo: o esquadrão do herói costuma ter só o herói; se tiver soldados, eles voltam a ter IA (ver abaixo) | não; confirmar em janela |
| Soldados do esquadrão do herói | Poupar só o **modelo** do herói, mantendo o resto do esquadrão congelado | baixo | médio: a cobertura é por esquadrão (I) e pode não funcionar sem o update do esquadrão | sim |
| Tiro encenado mudo | Sonda: registrar as duas sobrecargas `SoundManager::play` (0x151b8e0, 0x1514db0) e o retorno de `playAttackSound`. Se não chegar, a cena chama o `play` com 7 argumentos, com o nome do som da arma e a posição do ator. | médio | baixo (só som) | sim |
| Moradores sem cobertura no MACHINIMA | Nada: é efeito esperado de "sem IA". A cobertura dos atores fica para a ordem "cobre" abaixo. | — | — | — |

**Teste físico pedido ao usuário (depois da correção):**
1. No MACHINIMA, atirar com o herói: a munição cai e o tiro tem som.
2. Andar até os sacos de areia: o herói para e agacha.
3. Rodar uma cena com `dispara`/`atira` e confirmar se se ouve o tiro.
4. Repetir 1 e 2 fora do MACHINIMA, para conferir que nada mudou.

**Proposta da ordem `cobre` (machinima, não implementada):**
- `cobre ATOR [objeto|ponto]`:
  - o ator anda até o nó de cobertura mais próximo, por `Squad::getClosestCoverNodeTo`, ou até o nó do objeto indicado;
  - chama `CWModel::setCoverTo` em cada soldado e agacha.
- `dispara`/`atira` logo depois saem da posição coberta (o jogo já tem a pose de tiro em cobertura: I).
- Reinício: sair da cobertura e liberar o nó (`disableCoverNode` / `setCoverTo(nulo)`).
- Precisa de sonda:
  - se `setCoverTo` funciona sem a IA do esquadrão;
  - o formato do nó;
  - o reinício limpo em 50 tomadas.
- Custo médio, risco médio.

## 6. Limites e o que não foi verificado

- Nenhuma escuta humana. O som é avaliado por contagem de players e vozes no log, não pelo WAV.
- Colisão: vista atravessando em uma única corrida (W1). W2 e T5 são inconclusivos.
- T6 (`g173c`): os cliques não chegaram ao tiro, então nada se conclui dessa build.
- Só o mapa planície e só infantaria.
- O caminho exato do silêncio do tiro encenado é ND.

## 7. Integridade

- Perfis e `run/`: 27/27 iguais a `logs/g18/g178/protected_before.sha256` (perfil real intocado).
- `kroma-studio`: 28/28.
- `E:\noble_portable`: ausente.
- Nenhum processo do jogo aberto ao fim.
- Builds `g176` e anteriores e fontes sem mudança.
- Sem commit, push ou upload.
