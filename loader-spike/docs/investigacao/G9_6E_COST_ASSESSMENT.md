# G9.6e — Avaliação de custo (somente leitura): abas verticais de latão, banner, aba GENERAL e outros menus

Data: 2026-12-10  
Status: **somente leitura — nada implementado, sem build, sem abrir o jogo. Aguarda decisão do usuário.**  
Legenda: **M** = medido em janela/log; **C** = lido no binário (`liborigingame.so`) ou no código-fonte; **I** = inferência; **ND** = não determinado.

---

## 1. Verificação específica: como o jogo salva as alavancas/sliders da aba `CONTROLS` (`GENERAL`)?

**Pergunta:** o jogo salva as configurações da aba `CONTROLS` pelo mesmo caminho do perfil (`data.fm`) que a nossa janela usaria?

**Resposta verificada no código (`C`):**
- **SIM — as 7 configurações da aba `CONTROLS` são salvas no perfil do jogo (`data.fm`), e NÃO no `controls.ini`.**
- Cadeia exata confirmada em `liborigingame.so`:
  1. `GameOptionsList::addOption(..., int*)` (`0x10e1da0`) e `addOption(..., float*)` (`0x10e3ba0`) ligam cada linha diretamente a variáveis globais em memória (`M` em `g96d.cpp`, `C`):
     - `Global::gamePadEnabled` (`0x16f8354`)
     - `Game::sensitivity` (`0x16f9f7c`)
     - `Game3DEnvironment::autoAttack` (`0x1832c18`)
     - `Game3DEnvironment::autoAim` (`0x1832c14`)
     - `Game::quickTurn` (`0x16f905c`)
     - `Game3DEnvironment::inverseLookX` (`0x1832c24`)
     - `Game3DEnvironment::inverseLookY` (`0x1832c28`)
  2. Quando o jogador fecha as Opções, `GameOptionsWindow::onClose()` (`0x113b240`) chama `Profile::saveProfile()` (`0xb70c40`), que chama `Profile::save()` (`0xb6fdd0`) → `DataManager::write` → `DataManager::writePendingData`, persistindo tudo no **`data.fm`** do perfil.
  3. **Atenção importante:** o `controls.ini` (gerenciado pelo carregador em `platform.cpp`) e o `data.fm` (gerenciado pelo motor em `Profile::saveProfile`) são **dois arquivos distintos**.
     - Se trouxermos a aba `GENERAL` para dentro da nossa janela, o `APPLY` precisará gravar **em dois destinos** (`controls.ini` para teclas de PC + `Profile::saveProfile()` para as 7 opções do jogo no `data.fm`), e o `CANCEL` / `ESC` precisará restaurar os 7 globais em memória para o valor anterior (caso contrário, ao fechar a `OptionsWindow` por trás, o jogo salvaria no `data.fm` as alavancas que o usuário achou que tinha descartado).
     - Além disso, o `Profile::saveProfile()` salva o perfil inteiro (progresso + opções), não só as alavancas — portanto exige cuidado extra com o arquivo de progresso (`data.fm`).
     - Das 9 linhas do mockup `GENERAL`, 7 são esses globais simples; as outras 2 no jogo original são controles de toque/layout (`LayoutManager` / `EDIT LAYOUT`) ou opções já fora de escopo no PC.

---

## 2. Tabela comparativa de custo, risco e arquivos tocados

| Item | Custo | Risco | O que envolve no motor / carregador | Arquivos tocados |
|---|---|---|---|---|
| **1. Abas verticais de latão (`GENERAL`, `PC CONTROLS`, `GAMEPAD`)** | **Barato** (estrutura visual + troca de painel) | **Baixo** | A faixa esquerda (`PX = 94 u` ≈ 211 px a 1280×720) já está reservada desde o 3a (`M`). 3 botões `LabelButton` filhos da `Window` (`pctab:general`, `pctab:pc`, `pctab:gamepad`) com 1 textura 9-slice de placa de latão (estado ativo/inativo por tingimento `setColor`), clicados pela mesma rota B (`LabelButton::onRelease`, `M`). Trocar de aba apenas alterna visibilidade (`setVisible`) de sub-contêineres dentro da mesma `Window`. *Nota: a aba `GAMEPAD` funcional depende de entrada de controle no carregador (ainda não existe, `C`/`G9.6c`), então entraria inicialmente como resumo/placeholder ou só depois do suporte a gamepad.* | `res/g96d3a/MakeSheet.py` (ou folha 3d), `src/g96d3a_tex.h`, `src/g96d.cpp`, `build.sh` |
| **2. Banner ornamentado no topo** | **Barato** | **Baixo** | 1 textura nova (placa/faixa de latão 9-slice ou sprite fixo centralizado atrás do `TextField` `"PC CONTROLS"` em `FY + 7 * ky`, `M`). Nenhuma lógica nova, nenhum hook novo; apenas 1 peça a mais no atlas + `sprite()` antes do título em `open_panel()`. | `res/g96d3a/MakeTextures.py`, `MakeSheet.py`, `src/g96d3a_tex.h`, `src/g96d.cpp` |
| **3. Aba `GENERAL` dentro da nossa janela** | **Médio** | **Médio** | Criar 7 linhas na aba `GENERAL` (6 toggles ON/OFF + 1 slider de `SENSITIVITY`) lendo os 7 globais verificados (`C`/`M`). Toggles são fáceis (`LabelButton` com 2 estados); o slider de sensibilidade em latão exige ou reaproveitar o `Slider` do jogo (`0xd07b70` / `getSlider` `0x10f0180`) ou uma barra própria de cliques/arraste. **Ponto de risco:** integração com `Profile::saveProfile()` (`data.fm`) no `APPLY` + rollback dos 7 globais no `CANCEL`/`ESC`, além de sincronizar visualmente com a aba `CONTROLS` da `OptionsWindow` por trás (para não ficarem valores divergentes). | `src/g96d.cpp`, `src/platform.cpp` (se houver resumo/log), `res/g96d3a/*`, `build.sh` |
| **4a. Refazer menu de Opções (`OptionsWindow` / `OptionsList`)** | **Médio a Caro** | **Médio** | `OptionsWindow` (`0x1256970`) tem 4 abas (`APP`, `CONTROLS`, `DATA`, `OTHER`) com lógica sensível: gráficos (`GraphicsOption` + `Profile::setGraphicsOption` + FPS/DoF), idioma (`getLanguageSelectWindow`), apagar dados (`tryToEraseData`), nuvem/Firebase (`refreshCloudSaveLabel`, `onGameNetworkLogInChange`), notificações (`resetLocalNotifications`). Trocar só a **pele** (fundo couro/pergaminho + cores dos botões/abas, mantendo `OptionsList` original por baixo) é **médio**; reescrever a janela do zero seria **caro** e arriscado (risco de quebrar gráficos, idioma ou apagar dados). | Novo `src/g97_options.cpp` (ou `g96d.cpp`), texturas novas, `build.sh` |
| **4b. Refazer menu de Pausa (`PauseWindow` / `GamePauseWindow` / `Game3DPauseWindow`)** | **Médio** | **Baixo a Médio** | Há duas pausas: Hub/mapa (`PauseWindow`, 2 botões: `RESUME`, `OPTIONS`) e batalha (`GamePauseWindow` / `Game3DPauseWindow`, 3–4 botões: `RESUME`, `OPTIONS`, `RETRY`, `QUIT` + confirmações `confirmRetry`/`confirmQuit`, `C`). Como o layout é enxuto, aplicar moldura de couro/latão + pergaminho + botões no estilo Kroma Studio por cima dos objetos existentes (via hook em `onOpen`/`init` ou troca de skins) é **médio** e de risco controlado, desde que preserve `GamePauseWindow::pause/unpause`, `G9.4d` (Esc fecha pausa) e os handlers originais de `RETRY`/`QUIT`. | Novo `src/g97_pause.cpp`, texturas novas, `build.sh` |
| **4c. Refazer menu Principal / Título (`GameMainMenu` / Hub)** | **Caro** | **Alto** | `GameMainMenu` (`0x1121ed0`) mistura fluxo de abertura (`firstTime`, `openProfiles`, `goToPlay`, `goToOptions`, `tapSocialMedia`) com cena 3D/fundo animado e o Hub inteiro (mapa de campanha, quartel, loja, cartas, anúncios removidos pela G9.4). Refazer a tela de título/principal inteira exige mapear cada botão, animação de entrada/saída, estado de perfil e regressão contra G9.1 (fast open), G9.2 (loja) e G9.4 (anúncios). Custo alto para ganho menor que Opções/Pausa. | Novo `src/g97_main.cpp`, várias texturas novas, hooks em `GameMainMenu` e possivelmente Hub, `build.sh` |

---

## 3. Ordem proposta (se você decidir seguir)

1. **Primeiro (opcional, barato e baixo risco): Banner + acabamento visual da janela `PC CONTROLS`**
   - Aproveita a build `g96d3c` já estável; zero impacto em `data.fm` ou lógica do jogo.
2. **Segundo (barato, só se for usar abas logo): Abas verticais de latão (`GENERAL` / `PC CONTROLS` / `GAMEPAD`)**
   - Só vale ativar as abas junto com pelo menos uma segunda aba útil (ex.: `GENERAL` ou `GAMEPAD`), para não deixar 2 abas vazias.
3. **Terceiro (médio, com teste rigoroso em cópia do `data.fm`): Aba `GENERAL` dentro da nossa janela**
   - Unifica toda a configuração de controles no visual Kroma Studio; exige teste de `APPLY` (conferir `data.fm` salvo) e `CANCEL`/`ESC` (conferir rollback dos 7 globais sem gravar).
   - *Alternativa mais segura:* manter as 7 linhas na aba `CONTROLS` nativa do jogo (decisão vigente até aqui) e usar as abas verticais apenas para `PC CONTROLS` + `GAMEPAD` quando o suporte a gamepad existir.
4. **Quarto (médio): Pele Kroma Studio no menu de Pausa (`PauseWindow` / `GamePauseWindow`)**
   - Tela pequena, muito vista pelo jogador, risco bem menor que Opções completas ou Menu Principal.
5. **Quinto (médio–caro): Pele Kroma Studio na `OptionsWindow` (mantendo a lógica original da `OptionsList`)**
   - Apenas reskin dos fundos/abas/botões sem reescrever `DATA`/gráficos/idioma.
6. **Por último / não recomendado agora (caro, alto risco): Refazer Menu Principal / Hub (`GameMainMenu`)**
   - Alto esforço de engenharia reversa e risco de regressão em G9.1/G9.2/G9.4; deixar para uma fase futura dedicada de UI se realmente desejado.

---

## 4. Integridade desta etapa (somente leitura)

- Nenhum código-fonte alterado, nenhuma build gerada, jogo não aberto.
- Arquivos protegidos: **119/119 OK** (`logs/g9/g96e/after/PROTECTED_CHECK.txt`).
- Pasta de referência `kroma-studio`: **28/28 OK** (`logs/g9/g96e/after/KROMA_CHECK.txt`).
- Sem commit, push ou upload.
