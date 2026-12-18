# G9.9k — Modo Diretor: HUD Ativo por Padrão + Câmera de Órbita / Seguir Alvo

**Data:** 2026-12-12  
**Base:** `build/g99j.exe` (`b230af56…8351`)  
**Build entregue:** `build/g99k.exe` (`e015b7fdfc733b0211bb8977cc2e108e1cfb46432b8410edf11a564dfc71b4ec`)  
**Intermediárias preservadas:** `logs/g9/g99k/g99k-T99kb-25bde40c.exe`, `g99k-T99kc-669a0b17.exe`, `g99k-T99kd-7f76afc9.exe`, `g99k-T99ke-06b49c88.exe`  
**Atualizações pós-testes físicos (`T99ke` + `T99kf`):**
- `T99ke`: filtro estrito de vtable (`CWModel` `0x16a5a10..0x16adcd0` e `CWSpecialCharacterModel` `0x16974b8..0x1699238`, eliminando baús `Game3DInteractiveModel` e props `Game3DModel`); agrupamento por esquadrão via `CWModel+0x13e8` (`Squad*`, centroide vivo, reduzindo de 38 modelos individuais para 10 unidades/esquadrões); suavização vertical dedicada (`alpha_fy = 1-exp(-1.8*dt)`, `alpha_y = 1-exp(-2.2*dt)`) para aeronaves (`AIRCRAFT` / Wright Plane).
- `T99kf`: leitura do nome real da unidade via `Game::getData(int, int)` (`0x132b7a0`) → `UnitData+0x48` (`0x1258e12`, ex.: `INFANTRY (5) [3/10]`, `HERO [1/10]`); filtro de QG/estruturas estáticas (`HEADQUARTERS`, `HQ`, `FORT`, `BUNKER`, `TOWER`, `WALL`, `GATE`, `BARRACKS`, `DEPOT`, `SUPPLY`, `TURRET`, `PILLBOX`, `SANDBAG`, `WIRE`, `BASE`); marcador de time (`Game3DModel+0x9c0`, `ALLY` azul `0x2E74DA` vs `ENEMY` vermelho `0xD13636`, `FREE` dourado `0xC8A96A`); novo HUD do Modo Diretor no estilo nativo da UI de batalha (cartão superior central com barra lateral colorida do time, nome real + estado + barra inferior compacta de teclas dinâmicas em `topLayer`, alternados juntos por `H`).  
**G9.9d:** intacta (aguardando aceite).  
**Legenda:** **`C`** = confirmado no binário/log/captura · **`I`** = inferência · **`ND`** = não determinado.

---

## 1. Parte 1 — HUD do Modo Diretor Ativo por Padrão

- Ao ligar o Modo Diretor (`F8` ou tecla remapeada), o **HUD do Modo Diretor** (barra inferior de estado + atalhos dinâmicos) passa a iniciar **VISÍVEL** por padrão (`C`, `T99kb-04` / `T99kc-04`).
- O **HUD de batalha** (`Layer2D::render`) continua **100% oculto** no Modo Diretor (`C`).
- A tecla **`H`** (remapeável) alterna apenas o HUD do Modo Diretor (`C`, `T99kb-05`).

---

## 2. Parte 2 — Câmera de Órbita (`ORBIT`) e Seguir Alvo (`FOLLOW`)

- **Enumeração e filtragem segura (`C`):** percorre `GameObjects::gameModels` (`0x1833478` / GOT `0x16e3d48`, `DataCollection::begin` `+0x130` → `end` `+0x128`) + ponteiro do herói (`env+0x8d0`), filtrando a cada quadro:
  - vtable válida dentro de `liborigingame.so`;
  - visibilidade `DisplayObject+0x570 > 0` (`DisplayObject::setVisibility` `0xd339f0`, `C`);
  - flag ativo em base virtual `vt[-0x18] + 0x1c != 0` (`GameObjects::setGameSpeed` `0x11063dc`, `C`);
  - flag vivo em base virtual `vt[-0x28] + 0x24 == 0` (`Environment::spectateBattle` `0xf5b841`, `C`);
  - posição finita em `Object3D+0x98` (`Object3D::getPosition` `0xac3fa0`, `C`).
- **Revalidação a cada quadro (`C`):** `g_target_ptr` nunca é desreferenciado sem antes confirmar que o ponteiro ainda está presente na lista viva `GameObjects::gameModels` naquele quadro; se o alvo morrer, sumir ou sair da lista, a câmera solta suavemente para `FREE` na posição atual sem travar.
- **Modos (`C`):**
  - `ORBIT`: gira ao redor do alvo (mouse controla ângulo; `U` alterna auto-órbita `OFF / SLOW 12°/s / NORMAL 28°/s / FAST 55°/s`), funciona com o jogo **pausado** e **rodando**.
  - `FOLLOW`: acompanha o alvo em movimento mantendo o deslocamento orbital, com mouse ajustando ângulo e roda do mouse ajustando distância (`[35, 1800] u`).
  - `FREE`: câmera livre original (roda do mouse volta a ajustar FOV; `7`/`8` sempre ajustam FOV em qualquer modo).
- **Transição suave e limites de segurança (`C`):**
  - Interpolação exponencial suave (`1 - exp(-9·dt)`) em posição e rotação (menor ângulo no yaw) com foco no peito do alvo (`tgt.y + 28 u`; `tgt.y` para aeronaves em altitude).
  - **Altura mínima:** `cam.y >= tgt.y + 5.0 u` (relativa ao alvo), impedindo que a câmera afunde abaixo do chão.
  - **Paredes e árvores:** como na G9.9e/G9.9f, a câmera não faz colisão física com árvores/muros — pode atravessá-los livremente sem travar nem prender o jogador.
- **Referência `Environment::spectateBattle()` (`0xf5b7b0`, `C`):** alterna `env+0xa99`, limpa lista em `env+0xb38` e consulta o estado vivo/morto do herói em `vt[-0x28] + 0x24` — mesma checagem reaproveitada na nossa filtragem de alvos.
- **Câmera lenta (`V`):** continua desativada (G9.9i / PÓS-PRODUÇÃO), sem uso de `setGameSpeed`.

---

## 3. Novas Ações Remapeáveis (`PC CONTROLS` → `DIRECTOR MODE` / `controls.ini [director]`)

| Ação (`controls.ini`) | Rótulo no `PC CONTROLS` | Padrão (`KEY 1`) | Função |
|---|---|---|---|
| `dir_tgt_next` | `NEXT TARGET` | `TAB` | Seleciona próximo alvo vivo (entra em `ORBIT` se em `FREE`) |
| `dir_tgt_prev` | `PREV TARGET` | `Q` | Seleciona alvo vivo anterior |
| `dir_cam_mode` | `ORBIT / FOLLOW` | `O` | Alterna `ORBIT` ↔ `FOLLOW` (ou trava no 1º alvo se em `FREE`) |
| `dir_autoorb` | `AUTO ORBIT` | `U` | Alterna rotação automática (`OFF / SLOW / NORMAL / FAST`) |
| `dir_release` | `RELEASE TARGET` | `X` | Solta o alvo de volta para câmera `FREE` na posição atual |

- **Distância:** roda do mouse quando travado (`ORBIT`/`FOLLOW`); FOV continua em `7`/`8` (e roda do mouse em `FREE`).
- **Conflitos:** mesma regra da G9.9j (conflitos entre ações do Diretor ou envolvendo `dir_toggle` deslocam e bloqueiam `APPLY`; compartilhamento com ações de jogo exibe aviso âmbar sem bloquear `APPLY`).

---

## 4. Aeronaves, Navios e Battle Tech (`C` / `I` / `ND`)

Pesquisa estática em `liborigingame.so`:
- **Classe e lista de modelos (`C`):** o motor não possui lista separada para aeronaves — todas as unidades 3D de combate (soldados, cavalaria, veículos, dirigíveis `airship1.fmb2` / `airship2.fmb2` / `zeppelin` / `UNIT_AIRSHIP`, navios `BOAT_IRONCLAD` / `ironclad.fmb2` e o `Wright Plane`) compartilham a hierarquia `Game3DModel` / `CWModel` / `CWSpecialCharacterModel` em `GameObjects::gameModels` (`0x1833478`).
- **Battle Tech (`C`):** `CWTechList` (`0x124a0d0`), `TechData` (`0xfa8a00`), `TechLoadoutWindow` (`0x100a930`) e `CWModel::applyTech(TechData*)` (`0x11fbeb0`). Itens confirmados em `.rodata`: `TECH_HEALTH_PACK` (cura), `Teleporter` (`tech_teleporter`), `Wright Plane` (`TECH_KAMIKAZE` — ataque aéreo), `TECH_COMBAT_INJECTOR`, `TECH_AMMO_*`, `TECH_SHIELD_*`, `TECH_SEEKER*`, `TECH_TESLA*`, `tech_optics`.
- **Tratamento na câmera (`C` / `I`):** qualquer objeto vivo em `GameObjects::gameModels` com altitude `y > hero_y + 70 u` é rotulado automaticamente como `AIRCRAFT [k/N]`, com distância orbital inicial maior (`220 u`), foco central `y + 0` e **revalidação a cada quadro** (soltura suave para `FREE` no instante em que sair da lista/desaparecer).
- **O que ficou `ND`:** ciclo de vida exato em execução de `Wright Plane` e de dirigíveis/navios em combate (a cópia isolada de batalha `T99fc` é infantaria noturna sem dirigível/navio, e a compra/disparo de `Wright Plane` na preparação não foi acionada nesta automação — requer missão/cenário com Tech Points + Battle Tech habilitado na preparação ou missão com dirigível/navio na campanha).

---

## 5. Resultados dos Testes e Tempo de Quadro

- **`T99kc` (1280×720, cópia isolada, `exit 0`, `astc_failures=0`, `shaders failed=0`):**
  - `PC CONTROLS` mostrou as 5 novas ações; remapeamento `dir_release` (`X` → `K`) + `APPLY` criou `.bak`, gravou `[director]` e recarregou ao vivo (`T99ka-01-hub-pccontrols-g99k.png`).
  - `F8` abriu Modo Diretor com HUD **visível por padrão** (`T99kb-04`), `H` ocultou (`T99kb-05`).
  - `TAB` travou no `HERO [1/36]` centralizado (`T99kc-06-orbit-hero-paused.png`), ciclou para `UNIT [3/36]` com `AUTO: NORMAL` pausado (`T99kc-07-orbit-unit-autoorb.png`), acompanhou soldado marchando em `FOLLOW` rodando (`T99kc-08-follow-running.png`) e soltou limpo com a tecla remapeada `K` (`T99kc-09-released-with-k.png`).
  - Entrar/sair múltiplas vezes (`F8` / `Esc`) com e sem alvo: restauração perfeita, zero travamento.
  - **Nota (2026-12-14, G15.7):** os tempos de quadro deste relatório são de **quadros desenhados** (medidos no desenho da cena,
    `Layer3D::render`), mas só com o Modo Diretor ligado, que suspende a parte lenta do HUD. Não representam a batalha normal.
  - **Tempo de quadro (`T99kc`):** `FREE avg = 16,75 ms` (275 quadros) · `LOCKED avg = 16,93 ms` (641 quadros) — impacto desprezível (`+0,18 ms`, 60 FPS mantidos).
- **`T99ka1600` (1600×900, cópia isolada, `exit 0`, `astc_failures=0`, `shaders failed=0`):**
  - `F8` + `TAB` travou em `HERO [1/38]`, `FREE avg = 16,26 ms`, `LOCKED avg = 16,96 ms`.

---

## 6. Hashes, Diffs e O Que NÃO Foi Testado

- **Build final:** `build/g99k.exe` — `e015b7fdfc733b0211bb8977cc2e108e1cfb46432b8410edf11a564dfc71b4ec` (`T99kf`: `exit 0`, `Game::getData` resolvido, `HERO [1/10]` / `INFANTRY (5) [3/10]`, `FREE avg = 16,80 ms`, `LOCKED avg = 16,84 ms`, novo HUD estilo UI de batalha validado em `T99kf-04..08`)
- **Diff:** `logs/g9/g99k/G9_9K.diff` (`build.sh`, `src/platform.cpp`, `src/g96d.cpp`, `src/g99f_director.cpp`).
- **Integridade antes/depois:** `kroma-studio` **28/28 OK**; protegidos **126/128 OK** (únicos diferentes: `run/data/internal/data.fm` do teste físico anterior e `run/controls.ini` alterado pelo seu teste físico da `g99j.exe`; `build/g99j.exe`, `g99i.exe`, `g99g.exe`, `g99f.exe`, `g99d.exe`, `liborigingame.so` todos `OK`). Nenhum dado gravado em `data.fm`; nenhum commit, push ou upload.
- **O que NÃO foi testado e riscos restantes:**
  - Compra e acompanhamento ao vivo de `Wright Plane` no Battle Tech e de dirigível/navio (cópia `T99fc` é batalha de infantaria noturna; `AIRCRAFT` validado estaticamente via `GameObjects::gameModels`, pendente de teste em batalha com aeronave ativa);
  - Morte de um alvo durante `ORBIT`/`FOLLOW` em batalha prolongada (código revalida a lista viva a cada quadro e solta suavemente para `FREE`, mas o soldado `[3/36]` sobreviveu durante os 3 s de `T99kc`);
  - Teste físico do usuário na `build/g99k.exe` (aguardando).
