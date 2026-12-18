# G9.9h — Relatório de Falha do Slow-Motion no Modo Diretor (`build/g99g.exe`)

**Data:** 2026-12-12  
**Build testada:** `loader-spike/build/g99g.exe` (`390fc548…c54a`, baseada em `-DG99G` sobre `-DG99F`)  
**Legenda:** **`C`** = confirmado em teste físico / log / binário · **`I`** = inferência · **`ND`** = não determinado.

---

## 1. Resumo Executivo

Todas as 4 tentativas de implementar câmera lenta (`0.5× / 0.25× / 0.1×`) em tempo real dentro do Modo Diretor **falharam na sincronia entre deslocamento e animação** (`C`, testes físicos do usuário).

Mesmo na última tentativa (**Opção 1 — Time-Slice + Relógio Virtual Congelado** em `src/shims.cpp`), em que `OriginApplication::callUpdateFromOs()` foi pulado em 3 de cada 4 quadros **e** `sh_gettimeofday` / `sh_clock_gettime` ficaram congelados nos quadros pulados, **as animações continuaram na mesma velocidade (`1.0×`), enquanto apenas a distância percorrida pelas unidades diminuiu** (`C`, teste físico).

---

## 2. Histórico das 4 Tentativas e Resultados

| # | Abordagem implementada | Build / Log | Comportamento observado no teste físico (`C`) |
|---|---|---|---|
| **1** | `Game3DEnvironment::setGameSpeed` / `GameObjects::setGameSpeed(spd)` nativo (`0x1106360`) | `g99f.exe` (`2ea8bd43…`) / `g99g-T99gf` | **Sintoma A (deslizamento):** animações desaceleraram, mas o deslocamento continuou rápido — soldados deslizavam vários metros sem dar um passo. |
| **2** | Pular ticks em `OriginApplication::callUpdateFromOs()` (`3/3` slots de vtable) mantendo `gameSpeed = 1.0` | `g99g-T99gh` (`8b1dad18…`) | **Sintoma B (oposto):** deslocamento e relógio da batalha desaceleraram, mas a velocidade da animação e da chuva continuaram em `1.0×` (menos distância por ciclo de passo). |
| **3** | Combinar `h_app_update` (Time-Slice) + hook na GOT de `SkeletonBlendPose::advance(float)` (`0x16e6b70` → `0xae7230`) escalando `dt` por `spd` | `g99g-T99gj` (`0d1ae983…`) | **Mesmo Sintoma B:** animação continuou na mesma velocidade `1.0×`, apenas distância menor por ciclo; chuva também seguiu rápida. |
| **4** | **Opção 1 (Time-Slice + Relógio Virtual Congelado):** pular `callUpdateFromOs()` + congelar `sh_gettimeofday` e `sh_clock_gettime` nos quadros pulados, avançando exatamente `+16,667 ms` só nos quadros simulados | `g99g.exe` (`390fc548…`) / `T99gk` | **Mesmo Sintoma B:** no log `T99gk`, o relógio da batalha desacelerou (`4,13 s` reais = `0,64 s` de batalha em `0.25×`), mas no teste físico a **animação continuou na mesma velocidade `1.0×`** e só diminuiu a distância percorrida. |

---

## 3. O que a Tentativa 4 Provou por Eliminação (`C` / `I`)

O resultado da Tentativa 4 é decisivo porque **elimina duas hipóteses inteiras**:

1. **Não é `OriginApplication::callUpdateFromOs()` sozinho (`C`):**  
   Em `T99gk`, `h_app_update` comprovadamente reduziu os ticks de simulação (o `timer` avançou apenas `0,64 s` em `4,13 s` reais), o que reduziu o deslocamento das tropas, mas **não** reduziu a taxa de reprodução das animações.
2. **Não é `sh_gettimeofday` nem `sh_clock_gettime` (`C`):**  
   Ambos os relógios em `src/shims.cpp` ficaram congelados (`dt = 0`) nos quadros pulados e só avançaram `+16,667 ms` quando `o_app_update` executou. Ainda assim, a animação continuou em `1.0×`.

### O que sobra no loop principal (`OSPlugin::gameThreadAndRenderThread`, `0xcc672e..0xcc678b`, `C`)

O disassembly de `OSPlugin::gameThreadAndRenderThread()` confirma que o loop principal só faz 3 chamadas virtuais por quadro (`C`):
1. `OrientationController::obj` (`0x16e07d8` → `*0x2a8`) — orientação de tela.
2. `fm::oapp` (`0x16d7b00` → `*0x390`) — `OriginApplication::callUpdateFromOs()` *(interceptada pelo nosso Time-Slice)*.
3. `fm::oapp` (`0x16d7b00` → `*0x3a0`) — `OriginApplication::callRenderFromOs()` → `renderBuildOperations()` (`0xea32c0`) → `Layer3D::render()` *(executada em **100% dos quadros**, sem pular)*.

Portanto, existem apenas **duas causas possíveis** para a animação seguir em `1.0×` (`I` / `ND`):
- **Causa provável 1 — Avanço de animação dentro do caminho de renderização (`callRenderFromOs` / `Layer3D::render` / `Model`) usando passo fixo (`Global::frameTime` = `1/60 s`):**  
  Se o sistema de esqueletos/efeitos avançar durante o `render()` (que roda a 60 Hz mesmo nos quadros pulados) lendo `Global::frameTime` (`0x16f83dc`) em vez de `gettimeofday`, pular `callUpdateFromOs()` e congelar `gettimeofday` **não altera o `dt` visto no `render()`**. Isso explica exatamente por que o movimento (em `update()`) caiu para `0.25×` enquanto a animação e a chuva (em `render()`) ficaram em `1.0×`.
- **Causa alternativa 2 — Atualização em thread separada ou outro relógio/caminho não interceptado:**  
  `SkeletonBlendPose::advance` (`0xae7230`) foi interceptada apenas na GOT (`0x16e6b70`); chamadas diretas/internas ou outro subsistema de animação (`Animator` / `Model` / `Effect`) podem estar avançando fora dessa GOT ou em outra thread. Note-se que `GamePauseWindow::pause()` (`0x11289a0`) **consegue congelar 100% das animações** (`C`) chamando `Effect::pauseAll`, `GameObjects::pause` e `Animator::pauseAnimsByName("pause")`.

---

## 4. O que Funciona Hoje na `g99g.exe` vs. O que Falha

- **Funcionando (`C`):**
  - `PC CONTROLS | EDIT` na pausa da batalha;
  - Rolagem por roda do mouse e teclas em Opções de batalha e `PC CONTROLS`;
  - `OptionsList` recortada dentro do pergaminho (sem vazamento na borda preta);
  - HUD do Modo Diretor alternável por `H` (inicia oculto ao ligar `F8`);
  - Câmera livre em 3 eixos, mouse look, velocidade da câmera (`B`), FOV (`7/8`/roda), ocultação 100% do HUD de batalha;
  - **Pausa real no Modo Diretor (`F8` / `P`):** congela e retoma animações e batalha corretamente via `GamePauseWindow::pause/unpause`.
- **Com defeito aberto (`C`):**
  - **Câmera lenta (`V`: `0.5× / 0.25× / 0.1×`):** deslocamento desacelera, mas a velocidade das animações (e chuva) permanece em `1.0×`.

---

## 5. Próximos Passos Possíveis (Aguardando Decisão)

Nenhum código novo foi escrito após o teste físico. Opções para decidir como seguir:

1. **Diagnóstico exato no binário (somente leitura / Ghidra):** localizar **quem** chama `BoneController::_advanceWithinStep` (`0xaedd00`) / `SkeletonBlendPose::advance` (`0xae7230`) e **qual função** `GameObjects::pause()` / `Animator::pauseAnimsByName()` desliga — para descobrir o ponto exato que roda em `1.0×` durante `callRenderFromOs()`.
2. **Testar zerar/escalar `Global::frameTime` (`0x16f83dc`) nos quadros pulados:** se as animações dentro do `render()` estiverem lendo `Global::frameTime`, zerar `Global::frameTime = 0.0f` durante `callRenderFromOs()` nos quadros pulados (restaurando `1/60` nos quadros simulados) testaria diretamente a Causa 1.
3. **Encerrar o slow-motion em tempo real por ora:** manter o Modo Diretor com **câmera livre + pausa real + HUD oculto + FOV** (já funcionais) e, para trailers em câmera lenta, capturar em `1.0×` (60 FPS) e desacelerar na edição de vídeo (Optical Flow).

---

## 6. Estado dos Arquivos e Integridade

- **Executável atual:** `loader-spike/build/g99g.exe` (`390fc548…c54a`).
- **Builds anteriores preservadas:** `build/g99d.exe`, `build/g99f.exe`, e intermediárias em `logs/g9/g99g/`.
- **Arquivos de referência e protegidos:** `kroma-studio` `28/28 OK`; protegidos intocados pela automação (apenas `run/data/internal/data.fm` alterado pelo teste físico anterior do próprio usuário).
- **Git:** nenhum commit, push ou upload realizado.
