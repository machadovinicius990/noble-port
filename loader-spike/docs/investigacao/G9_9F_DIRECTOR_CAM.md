# G9.9f — Modo Diretor, Parte 1 (Câmera Livre + Pausa + HUD Oculto + FOV + Câmera Lenta)

- **Build entregue:** `build/g99f.exe` (`2ea8bd4312ac592b856fe9fa7c96f897265e3146ed10a8efd65732bd62737440`, `-DG99F` sobre `-DG99D`).
- **Base preservada:** `build/g99d.exe` (`cb533d01…3672`) intocada e ainda aguardando aceite do usuário.
- **Intermediárias preservadas em `logs/g9/g99f/`:** `g99f-T99fa-211721f2.exe` e `g99f-T99fb-f0f25d10.exe`.
- **Novo módulo:** `src/g99f_director.cpp` · **Diff:** `logs/g9/g99f/G9_9F.diff` · **Hashes:** `logs/g9/g99f/G9_9F_HASHES.sha256`.

---

## 1. Novas Ações e Teclas Padrão (sem conflito com `controls.ini`)

Todas as ações novas usam o mesmo formato `acao = TECLA` do `controls.ini` (lidas se presentes na seção `[director]`, com padrões em memória caso ausentes — sem alterar o `run/controls.ini` existente nem nenhuma ação anterior):

| Ação (`controls.ini`) | Tecla Padrão | Função (somente em batalha, com Modo PC ligado) |
|---|---|---|
| `director_toggle` | **`F8`** | Liga / desliga o Modo Diretor (pausa sem abrir Opções; restaura tudo ao sair) |
| `director_pause` | **`P`** | Alterna entre batalha **pausada** e **rodando** na velocidade lenta atual |
| `director_slowmo` | **`V`** | Cicla passos de câmera lenta nativa: **`1.0×` → `0.5×` → `0.25×` → `0.1×`** |
| *(reuso de `move_*`)* | **`W / A / S / D`** | Move a câmera livre frente/trás/esquerda/direita (sem mover o herói) |
| `director_up` | **`T`** | Sobe a câmera livre (eixo Y+) |
| `director_down` | **`G`** | Desce a câmera livre (eixo Y-) |
| `director_speed` | **`B`** | Cicla velocidade da câmera livre: **`SLOW (0.35×)` → `NORMAL (1.0×)` → `FAST (3.0×)`** |
| `director_fov_in` | **`7`** (ou roda ↑) | Fecha o campo de visão (aproxima / zoom teleobjetiva) |
| `director_fov_out` | **`8`** (ou roda ↓) | Abre o campo de visão (grande angular) |
| `director_hud` | **`H`** | Alterna HUD oculto / visível dentro do Modo Diretor (inicia sempre oculto) |
| *(segurança)* | **`ESC`** | Se pressionado com o Modo Diretor ligado, sai dele primeiro restaurando HUD e câmera |

- **Olhar com o mouse:** gira livremente yaw/pitch (`pitch` limitado em `[-85°, +85°]`, `roll = 0°`), respeitando `LOOK: INVERSE X/Y` e sem alterar a mira do herói.
- **Limites seguros:** `fovFactor` (`Camera + 0x648`) limitado em **`[0.35, 4.00]`**; posição limitada em **`±6000 u`** em X/Z em torno da posição de entrada e **`Y ∈ [-100, +3000]`** (mapas reais medidos na faixa de ~8000 u).

---

## 2. Resolução dos Pontos `ND` do Estudo G9.9e (em execução)

1. **Ícones e barras sobre unidades (`layer2D` vs billboards `layer3D`):** **Confirmado (`C`)** — 100% do HUD de batalha (barra superior, relógio, HP, munição, banners de moral, mira central, botão de recarga **e todos os ícones/nomes/barras de vida sobre as unidades**, como `ISAAC MOORE`, `JAMES GRAY`, `GUS MOTT`) vive em **`Layer2D`** (`OriginApplication::layer2D == Game::controls`). O hook em `Layer2D::render()` (`0xe55280`, 13 slots) oculta tudo limpo sem sobrar nenhum elemento nem afetar `Layer3D`.
2. **Partículas, fumaça e sombras com a batalha pausada:** **Confirmado (`C`)** nas capturas `T99fc-02-director-on-paused.png` e `T99fc-03-director-paused-4s.png` (4 s reais de intervalo):
   - Herói, tropas, vegetação, sombras e relógio da batalha (`4.02` → `4.02`, `02:05` → `02:05`) ficam **100% congelados**.
   - Partículas ambientais flutuantes (vagalumes/brasas do céu noturno) **continuam se movendo suavemente** mesmo com `GameObjects::paused = 1` (passe ambiental independente; visualmente agradável para trailer).
3. **Culling e distância:** em voo alto/rápido (`T99fc-05-director-high-fast.png`), terreno, árvores e morros ao fundo continuam renderizando limpos; vegetação rasteira (samambaias/grama de `updateGroundProps`) sofre culling natural por distância do motor.

---

## 3. Testes Executados (`T99fc` 1280×720 e `T99fc1600` 1600×900)

- **Ambiente:** janelas sem foco com aviso prévio, cópias isoladas de perfil, `startup.ini` e `controls.ini`, sem rede e sem Google Play.
- **`T99fc` (1280×720, `logs/g9/g99f/run-T99fc.log`):** `exit 0`, `astc_failures=0`, `shaders failed=0`, `unimplemented imports: (none)`.
  - `F8` no Hub: ignorado (`G9.9f toggle ignored in WndProc (pc=1 battle=0)`).
  - Batalha: `F8` pausou (`timer=4.02` congelado por 22 s reais), ocultou 100% do HUD sem abrir Opções; movimento 3D (`T/S/D` + `look`), velocidade `FAST (3.00×)`, FOV wide (`0.592`) e zoom (`1.369`), câmera lenta (`0.50×`, `0.25×`, `0.10×`) + alternância `P` pausa/rodar.
  - Saída (`F8`): câmera restaurada exatamente (`pos=(297.24,55.38,-8197.35) rot=(0.0,-175.6,0.0) fovFactor=0.900 speed=1.00x paused=0`), HUD visível, herói intacto.
  - Estresse: alternâncias rápidas de `F8` + ativação/saída durante recarga (`R`) e mira (`MOUSE2`) sem queda nem entrada presa.
- **`T99fc1600` (1600×900, `logs/g9/g99f/run-T99fc1600.log`):** `exit 0`, entrada/voo/FOV/saída exatos (`pos=(-4676.72,85.22,-3749.31) fovFactor=0.900`).

---

## 4. Integridade, O que NÃO foi testado e Riscos Restantes

- **Hashes conferidos (`logs/g9/g99f/after/`):** protegidos **124 / 124 OK** e `kroma-studio` **28 / 28 OK**. `data.fm` intocado. Sem commit, push ou upload.
- **O que NÃO foi testado (aguarda teste físico do usuário):**
  - Roda do mouse física ajustando FOV com foco real e captura contínua de mouse livre em 360°.
  - Percepção visual em tempo real da câmera lenta (`0.5× / 0.25× / 0.1×`) durante explosões/tiroteio intenso (em automação, `Game3DEnvironment::timer` avança pelo relógio real enquanto `GameObjects::setGameSpeed` desacelera objetos/animações/delays).
  - Fim de batalha (vitória/derrota) enquanto o Modo Diretor está ligado em câmera lenta.
- **Riscos restantes / pontos conhecidos:**
  - `Game3DEnvironment::timer` (cronômetro interno de contagem regressiva da batalha) continua avançando em 1× quando despausado em câmera lenta, enquanto tropas/animações/delays rodam em `0.5× / 0.25× / 0.1×`.
  - Atravessar o chão (`Y` muito negativo) pode mostrar o verso do terreno (esperado nesta etapa sem colisão).
  - As 9 novas ações `[director]` já são lidas do `controls.ini`, mas ainda não aparecem listadas na janela `PC CONTROLS` (mantida intocada conforme regra de não alterar G9.6d/G9.9d).
