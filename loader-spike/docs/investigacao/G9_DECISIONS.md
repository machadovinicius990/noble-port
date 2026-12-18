# G9 — Menus e estratégia: abertura, loja/anúncios e tutorial

Registro do plano aprovado pelo supervisor em 2026-12-03, transcrito do texto
dele, sem alterações de conteúdo. Este arquivo só registra o plano; não é
aceite de nenhuma etapa.

Contexto: o jogo roda no PC, mas ainda tem três incômodos de celular:
abre devagar, mostra loja e anúncios que não funcionam aqui, e o tutorial
fala de toque. A G9 corrige os três no loader (não como mod), em etapas
com parada para aceite do usuário ao fim de cada uma.

## Decisões

- **G9-D1 (abertura):** a premissa "o jogo espera rede" não se confirmou.
  A demora real é a barra de carga lenta (~14 s). A correção é a G9.1,
  descrita abaixo. Não bloquear chamadas de rede.
- **G9-D2 (loja):** sai só o que é dinheiro real e anúncio. Compras com a
  moeda do jogo ficam, porque fazem parte da progressão.
- **G9-D3 (tutorial):** adaptar os textos para teclado e mouse.
- **G9-D4 (escurecimento):** remover o escurecimento de tela do tutorial e
  manter o destaque do botão (opção B).

## G9.1 — Abertura rápida

Achados (só leitura):
- O login falha no mesmo segundo ("Error logging in! internet connection = 0")
  e é tentado de novo a cada ~7 s, sem travar nada.
- `isNetworkAvailable` roda a cada quadro (`GameServer::checkOnline`): não é espera.
- Entre 1,6 s ("failed to load remote config") e 15,5 s ("Hub: cur time")
  o jogo não carrega nada. Causa: `TopLayerCW::update` (0x11d1490) avança a
  barra 5x mais devagar enquanto `Profile::firebaseLoadResolved` for falso,
  por até 30 s. Sem rede, ninguém marca esse estado como resolvido.
- O jogo tem a função própria `Profile::onFirebaseLoadResolved(bool)`
  (0xb771c0), usada quando o jogador recusa baixar o save da nuvem.

Correção:
- Ganchar `Profile::onFirebaseLoginFail` (0xb75e30), depois da original.
- Se não há rede e o estado ainda não está resolvido, chamar
  `Profile::onFirebaseLoadResolved(false)` uma vez.

Antes de editar, ler: slots 0x308 do Profile e 0x288/0x270/0x2d0 do Cloud;
o uso de `firebaseLoadResolved` em `Profile::save`, `saveGameToFirebase`,
`requestProducts` e `Application::doStateChange`. Se algum tentar subir o save
ou apagar algo local, parar e avisar.

Alvo: Hub em ~3-4 s, em vez de ~15,5 s.
Arquivos: só `src/loader.cpp` (ou `src/g9.cpp` novo) e `build.sh`.
Executável: `build/g9loader.exe`; os anteriores preservados.

## G9.2 — Loja de dinheiro real e anúncios

1. Inventário com capturas, em cópia do perfil. Para cada entrada, anotar
   se é dinheiro real, anúncio ou moeda do jogo (Hub: carrinho, "+" do ouro,
   ofertas; fim de batalha: "assistir vídeo", dobrar recompensa; baús,
   ofertas de tempo, avisos de pacote).
2. Leitura: se o jogo já esconde essas entradas quando loja/anúncios dizem
   "indisponível" (`IStore::canMakePurchases` 0xb47ad0, slots de `Store::obj`
   0x2b8/0x308, interface Ads). Se esconde, responder "indisponível" nesses
   pontos. Se não, esconder entrada por entrada com `hook_set_vis` (G6.7).
3. Regra: nada que use a moeda do jogo é tocado. Na dúvida, a entrada fica
   e vai para a lista de decisões.

Parar após o inventário, antes de editar.

## G9.3 — Tutorial para PC

Quatro pontos:
1. **Textos:** trocar "toque" por "clique"; as teclas vêm de `run/controls.ini`,
   então o texto acompanha o remapeamento. Fonte dos textos: `Text::get`
   (0xb580c0) e a tabela de textos do pacote.
   Entrega: tabela chave -> texto original -> texto PC. O usuário revisa
   a tabela antes da troca.
2. **Escurecimento (D4):** remover o overlay escuro.
3. **Destaque do botão:** manter.
4. **Clique do mouse:** confirmar que funciona como toque no botão destacado.

A troca é só em memória, sem tocar o APK. Se exigir função nova além de
`Text::get`, avisar antes.

## Verificação (por etapa)

Sempre em cópias do perfil (`logs/g9/run-copy-*`), com entrada por roteiro.
Sem AP, ouro, compra ou anúncio. `data.fm` real `001c6f96...` igual antes e
depois. Sem commit, push ou upload.

- **G9.1:** tempo até o Hub, antes e depois, em 3 aberturas; perfil igual
  (prata, ouro, nível); relatório do jogo com "download resolved - success = 0";
  batalha e volta ao mapa normais; `mods.ini` desligado e ligado.
- **G9.2:** capturas antes/depois; compra com prata ainda funciona; nenhuma
  chamada a `makePurchase` ou anúncio no log.
- **G9.3:** capturas do tutorial com texto novo e sem escurecimento; remapear
  uma tecla e ver o texto mudar; tutorial completo do Hub e da primeira
  batalha num perfil novo (cópia).
- **Sem regressão:** combate de 120 s com PresentMon vs G8.2; LEVEL DETAIL (L2)
  e mods (teste 2 da G8.2).

Entregas por etapa: relatório `G9_x_*.md`, hashes, diffs e logs em `logs/g9/`.

## Estado das autorizações (2026-12-03)

- Autorizado: registrar este plano e fazer só a leitura no Ghidra do
  escurecimento e do destaque do tutorial (se são peças separadas). Sem editar
  código, sem build, sem abrir o jogo no perfil real.
- **Não autorizados ainda:** G9.1, G9.2 e a edição da G9.3.
- Resultado da leitura: `G9_3_OVERLAY_READING.md` (quando concluída).

## Decisões do usuário para a G9.3d (2026-12-06)

Transcritas do pedido "G9.3d — Troca dos textos do tutorial para PC".

- **Idioma:** só inglês, o idioma em uso. A tabela `pt` do pacote não é trocada
  nesta etapa. **Pendência futura:** troca equivalente em português.
- **2/166:** usar texto, não suprimir. Texto novo:
  "Mouse sensitivity can be changed in the Options menu."
  **Pendência futura:** quando houver remapeamento de teclas dentro do jogo,
  trocar para "You can change your keys and mouse sensitivity in the Options
  menu." e rever o 2/166 nessa ocasião.
- **2/97 (meia-volta):** suprimir o passo no modo PC. Antes, verificar se o
  tutorial espera essa ação para avançar; se esperar, marcar o passo como
  concluído em vez de só escondê-lo.
- **2/13 (corpo a corpo):** testar se clicar no rótulo ativa o corpo a corpo no
  modo PC. Se ativar, usar "Click the Melee label to charge into Melee." Se não,
  parar e reportar com proposta de ação nova em `controls.ini`, sem decidir.
- **D4 (modo E):** não aceito por enquanto. O build novo não inclui o byte do
  modo E; o escurecimento continua como no original. O modo E fica para etapa
  própria, depois que o usuário julgar as capturas C1-4, C1-5 e C2-3.
- **Passos pendentes nos testes:** editar o `data.fm` de uma cópia com
  `logs/g9/g93c/SetTutorialInCopy.py`. Não usar `setTutorialAsNotViewed`.
- **Pasta `logs/g9/g9c/`:** descartada como evidência (sem registro e com regra
  de id errada); preservada no disco.

## Decisões do usuário após a G9.3d (2026-12-06), para a G9.3e

- G9.3d aceita como base (`build/g9text.exe` `3e9f7e6c…`).
- 2/60 (recarga rápida): aprovado "Click the Quick Reload icon when it appears to quickly reload your weapon."
- 2/97 (meia-volta): autorizado interceptar `GameTutorial::add` para suprimir o passo 97 no modo PC.
- 2/13 (corpo a corpo): continua pendente; nenhuma tecla nova por ora.
- Escopo G9.3e: esconder os círculos de destaque que apontam para botões de toque escondidos no modo PC (G6.7), mantendo o texto; munição pelo teclado (1–4 e Q) sem clique na tela, no tutorial e em combate; aplicar 2/60 e 2/97.

## Fechamento da G9.3 (2026-12-06, decisão do usuário)

- G9.3e (`build/g93e.exe`) e G9.3f (`build/g93f.exe`) aceitas; a G9.3f sujeita ao teste físico de teclado e
  mouse do usuário.
- **G9.3 fechada**, com estas pendências conhecidas:
  - 2/13 (corpo a corpo): sem tecla, pendente;
  - escurecimento da tela do nome e da fala (peças diferentes da cue, ND);
  - modo E (D4): não aceito;
  - tradução em português dos textos PC;
  - cartas de munição AP e G.O.D. sem teste em janela.
- Próxima etapa: **G9.1 (abertura rápida)**. Antes de editar, só a leitura planejada e relatório, sem alterar código.

## Aceite da G10.1 (2026-12-06, decisão do usuário)

- G10.1 (`build/g101.exe` `a63dbfd0…247c`) **aceita, sujeita ao teste físico do usuário**. Relatório `G10_1_WINDOW_LIFECYCLE.md`.
- Pendências conhecidas:
  - teste com escala de 125% (do usuário; passos no §5 do relatório da G10.1);
  - Esc não fecha a janela de pausa da batalha (comportamento anterior à G10.1, não alterado);
  - segunda medição de desempenho (combate de 120 s com PresentMon) somente se o usuário relatar engasgo.
- G10.2 **não iniciada**: aguarda aviso do usuário.
- Próximo passo combinado: **G9.4 (pendências da G9)**, ainda não iniciada.

## Aceite da G10.1.1 e situação de G10.1 + G10.1.1 (2026-12-06, decisão do usuário)

- G10.1.1 (`build/g1011.exe` `dc0c2090…ff60`) **aceita, sujeita ao teste físico de sessão longa do usuário**. Relatório `G10_1_1_HUD_FIX.md`.
- **G10.1 + G10.1.1 aceitas** em conjunto; `build/g1011.exe` é a build de referência.
- Pendências conhecidas:
  - teste com escala de 125% (do usuário; passos no §5 de `G10_1_WINDOW_LIFECYCLE.md`);
  - Esc não fecha a janela de pausa da batalha (anterior à G10.1, não alterado);
  - batalha de treino em perfil novo (não testada na G10.1.1);
  - pausa por perda de foco testada isoladamente (na G10.1.1 a batalha já estava pausada);
  - dupla chamada de `g93f_tick` em `run_pc_commands` (bloco duplicado da G9.3f; inofensivo, não corrigido);
  - segunda medição de desempenho somente se o usuário relatar engasgo (mantida da G10.1).
- G10.2 **não iniciada**: aguarda aviso do usuário.
- Próximo passo: **G9.4 (pendências da G9, incluindo a remoção dos anúncios em vídeo)**, ainda não iniciada.

## Registro consolidado dos aceites e abertura da G9.4 (2026-12-06, pedido do usuário)

Aceitas, todas sujeitas ao teste físico do usuário: **G9.3f** (`build/g93f.exe`), **G10.1** (`build/g101.exe`)
e **G10.1.1** (`build/g1011.exe`, build de referência). Pendências conhecidas, na redação do usuário:

- **G9.3:** 2/13 (corpo a corpo); escurecimento da tela do nome e da fala; modo E (D4); tradução em português;
  cartas AP e G.O.D. sem teste.
- **G10.1:** teste a 125% (do usuário); Esc na pausa; medição de desempenho só se o usuário relatar engasgo.
- **G10.1.1:** batalha de treino em perfil novo; pausa por perda de foco isolada; dupla chamada do rótulo da G9.3f.

**G9.4** aberta como **levantamento só de leitura** (sem código, build, commit, push ou upload): pendências da
G9.3, G9.1, G9.2, remoção de todos os anúncios em vídeo (a loja e as compras ficam), rolagem nos menus e
remapeamento dentro do jogo. Entrega `G9_4_SURVEY.md` e `G9_4_HASHES.sha256`. Ordem proposta e decisões
pendentes no próprio relatório.

## Aceite da G9.4 e decisões do usuário (2026-12-06)

- G9.4 (`G9_4_SURVEY.md`) **aceita**. Ordem aprovada, com parada para aceite em cada etapa: anúncios → G9.1 →
  inventário da G9.2 → G9.5 (rolagem) → G9.6 (remapeamento) → regressão final da G9. Esc fecha a pausa: etapa curta
  logo depois dos anúncios.
- Decisões:
  1. Oferta ao abrir: **não mostrar**.
  2. Recompensas de vídeo **grátis**, dentro do intervalo do próprio jogo.
  3. "Free Gold" e "Complete offers for Gold!": **esconder**, sem dar ouro.
  4. "Make any purchase to disable all involuntary ads!": **esconder**.
  5. Remapeamento: `controls.ini` continua a fonte. Investigar se o menu nativo pode servir de interface gravando
     nele; se não, tela própria.
  6. Tiro e mira pelo mouse fora do menu nativo: aceito por ora.
  7. Capturas do escurecimento (modo E, D4): o usuário avalia antes da regressão final.
  8. Esc fecha a pausa: sim.
- Etapa de anúncios: plano em 5 linhas apresentado antes de editar; aguarda aceite.

## Aceite da G9.4a e decisões para a G9.4b (2026-12-06/07, usuário)

- G9.4a (`build/g94.exe`) **aceita**, sujeita ao teste físico do usuário.
- Vídeos sem intervalo no jogo: opção (b). Tech points: 1 uso por batalha. Reciclar a loja de guerra: intervalo de 1 h
  (escolhido na pergunta; o campo do pedido veio "[PREENCHER]").
- Tabela de textos aprovada como proposta (913 esconder; 1826, 1680–1683 e 578 como sugerido).
- Ícone de filme: só proposta escrita, sem implementar.
- Pendências: "dobrar prata" (barra do topo) e "dobrar recompensas" (fim de mapa) na regressão final; aba GOLD na G9.2.
- G9.4b entregue para aceite: `G9_4B_LIMITS_TEXTS.md`.

## Aceite da G9.4b (2026-12-07, usuário)

- G9.4b (`build/g94b.exe` `ac4fdaf7…`) **aceita, sujeita ao teste físico do usuário**.
- `ad_limits.ini`: arquivo novo do carregador, na pasta do perfil; no perfil real só é criado quando o usuário usar a
  reciclagem da loja de guerra. Limite da reciclagem: 1 h, confirmado.
- Pendências para a regressão final: tech points liberando na batalha seguinte; textos 1680–1683 e 578; "dobrar prata"
  da barra do topo; "dobrar recompensas" do fim de mapa.
- Próximo passo: ícone de filme, só leitura (nome da imagem nos 4 botões, candidatas existentes no pacote com captura,
  proposta de troca só na memória), parada para escolha. Depois G9.1, começando por leitura.

## 2026-12-07 — G9.4c: ícone

- Escolha do usuário: `treasure_chest` no lugar do ícone de filme, pelo ponto único (`addTextureId`).
- Entregue em `build/g94c.exe` para aceite. Pendente de decisão: tamanho na loja (~2/3 do filme); alternativas
  propostas, não aplicadas: ampliar o baú ou `icon_check`.
- Ícone dentro de texto e as telas `UpgradeButton::setToAd`/`ArmyPanel::onUpdate` ficam para a regressão final.
- Próximo: etapa curta "Esc fecha a pausa da batalha", só leitura e plano em 5 linhas.

## 2026-12-07 — G9.4c aceita; G9.4d entregue

- G9.4c (`build/g94c.exe`, baú) aceita como ícone seguro/fallback, sujeita ao teste físico.
- G9.4d entregue em `build/g94d.exe` para aceite (Esc fecha a pausa, mesmo caminho do RESUME; também na pausa do Hub).
- G9.4e aprovada para depois da G9.4d: ícone novo (arte nova, branca, estilo do jogo; adaptação, não peça do original),
  2 ou 3 opções em captura (check, seta de coletar e outra), aceite do desenho antes de embutir o PNG final; teste de
  minimizar, restaurar, Alt+Enter e 3 batalhas; falha → volta ao baú com registro no log; anotar a dependência com a
  futura resolução nativa (recriação de superfície).

## 2026-12-07 — G9.4d aceita

- G9.4d (`build/g94d.exe`) aceita, sujeita ao teste físico (pausa por perda de foco, teclado físico, Esc segurado).
- Esc fechar a pausa do Hub: comportamento aceito.
- G9.4e: etapa 1 = 2 ou 3 desenhos em captura; parar para a escolha antes de embutir o PNG final.

## 2026-12-07 — G9.4e entregue

- Desenho C aprovado (presente; 150×150 original, 75×75 v2). Arte nova: adaptação do port, não peça do original.
- `build/g94e.exe` entregue para aceite: presente nos 4 botões, baú como fallback, dependência com a futura resolução
  nativa registrada em `G9_4E_GIFT_ICON.md` §3.

## 2026-12-07 — G9.4e aceita

- G9.4e (`build/g94e.exe`, `73328d53…`) aceita, sujeita ao teste físico (presente nos 4 botões em uso normal).
- O presente é arte nova, adaptação; o baú (G9.4c) é o fallback.
- Dependência com a G10.1b: recriar a textura com `cache()` depois de qualquer recriação de superfície ou contexto.
- Pendentes na regressão final: ícone dentro de texto, `UpgradeButton::setToAd`, `ArmyPanel::onUpdate`.
- Próxima build: retirar as duas linhas de diagnóstico de textura ou deixá-las só em modo de depuração (sem build agora).
- Próximo: G9.1 (abertura rápida), só leitura e plano.

## 2026-12-07 — G9.1b aceita

- G9.1b (`build/g91.exe`, `a2dcb798…`) aceita, sujeita ao teste físico; `fast_open = on` por padrão em `run/startup.ini`.
- Tempos, sem rede: perfil existente 15,5 s → 9,9–11,6 s; perfil novo 30,9 s sem mudança.
- Aberturas inválidas preservadas: P1–P3, Q0–Q2.
- Próximo: leitura da espera da autenticação do Google Play (sem implementar).

## 2026-12-07 — G9.1c aceita; G9.1 fechada

- G9.1c (`build/g91b.exe`, `7929cfb2…`) aceita, sujeita ao teste físico (perfil real em ~3 s, Alt+Enter e minimizar na
  abertura).
- Tempos (sem rede e sem Google Play): perfil existente 15,5 s → 9,9–11,6 s (G9.1b) → 2,9–3,9 s (G9.1c); perfil novo
  30,8 s → 2,8–3,9 s.
- `fast_open` (`run/startup.ini`, `[startup]`, padrão on, arquivo só se o usuário mudar) governa a regra dos 15 s, H1 e
  H2; off volta ao original.
- Com `fast_open` ligado, o Google Play fica desligado desde a abertura (como num aparelho sem Google Play).
- **G9.1 fechada**, sujeita ao teste físico. Próximo: G9.2 (inventário da aba GOLD), só leitura.

## 2026-12-07 — G9.2: opção B escolhida

- A opção A (`build/g92.exe`, resposta "falhou") não muda nada visível; não é base.
- B: remover a aba GOLD e o "+" do ouro, chave `hide_gold_tab` em `run/startup.ini` (padrão on, arquivo só se o usuário
  mudar). Falta de ouro: opção (b), o caminho "You can't afford it." do próprio jogo, sem troca de texto.
- Pedido da aba 4 → WAR SHOP (rede de segurança). Restaurar compras e fast track: não mexer, regressão final.
- Entregue em `build/g92b.exe` para aceite.

## 2026-12-07 — G9.2b aceita

- G9.2b (`build/g92b.exe`, `417559a1…`) aceita, sujeita ao teste físico.
- Pendentes para a regressão final: compra com prata e falta de prata (achar item cobrado em prata), restaurar compras,
  fast track, texto "Watch a video ad to instantly get +3" da aba TECH POINTS.
- Próximo: leitura da aba SPECIAL OFFERS (índice 2), sem implementar.

## 2026-12-07 — G9.2c: aba SPECIAL OFFERS removida (opção iii)

- Escolha do usuário: opção (iii), na mesma build da G9.2b. Chave única `hide_real_money_tabs` em `run/startup.ini`
  (padrão on; off volta GOLD, SPECIAL OFFERS e o "+" como hoje; arquivo só se o usuário mudar). Sem alias de
  `hide_gold_tab`.
- Pedido da aba 2 → BATTLE PACKS. Free Silver segue na aba SILVER.
- Correção da leitura: a loja abre por padrão em BATTLE PACKS (`STARTING_STORE_TAB` = 3) e em WAR SHOP quando a loja de
  guerra renova; comportamento original, não alterado.
- Entregue em `build/g92c.exe` (`f68800cc…`) para aceite; relatório `G9_2C_SPECIAL_OFFERS_REMOVED.md`.

## 2026-12-07 — G9.2c aceita; G9.2 fechada

- G9.2c (`build/g92c.exe`, `f68800cc…`) aceita, sujeita ao teste físico.
- Abertura padrão da loja fica como no jogo original: BATTLE PACKS, ou WAR SHOP quando a loja de guerra acabou de
  renovar.
- Pendentes para a regressão final:
  - abrir a loja várias vezes e em estados diferentes (o selo da aba 2 em `CWStoreList::onUpdate` pode não ser o único
    ponto que assume a aba 2);
  - redirecionamento da aba 2 → BATTLE PACKS, só lido no código;
  - compra e falta de prata, restaurar compras, fast track e o texto "Watch a video ad to instantly get +3" da aba
    TECH POINTS.
- **G9.2 fechada**, sujeita ao teste físico. Próximo: G9.5 (rolagem), só leitura.

## 2026-12-07 — G9.5 fase 2 aprovada (rolagem)

- Opção A (evento de roda do próprio jogo) com passo 2 como padrão; teclas D (PageUp/PageDown e setas) só nos menus,
  nunca na batalha (lá setas e WASD movem o herói). Posição do mouse gravada só no giro; no máximo 3 voltas por quadro.
- Chaves em `run/startup.ini` `[scroll]`: `wheel = on/off`, `step = número` (padrão on e 2; arquivo só se o usuário
  mudar). `wheel = off` volta ao de hoje.
- Sobre SENSITIVITY a lista rola por baixo e o valor não muda: aceito. Bloquear a roda sobre controles deslizantes fica
  como polimento possível. Câmera do mapa e da batalha fora; barra de rolagem (E) depois.
- Entregue em `build/g95.exe` (`efd4dcd1…`) para aceite; relatório `G9_5_SCROLL.md`.

## 2026-12-07 — G9.5 aceita; G9.5 fechada

- G9.5 (`build/g95.exe`, `efd4dcd1…`) aceita, sujeita ao teste físico (roda física, touchpad e teclas nos menus).
- Polimentos anotados, não feitos: bloquear a roda sobre controles deslizantes; barra de rolagem nativa.
- **G9.5 fechada**, sujeita ao teste físico. Próximo: G9.6 (remapeamento de teclas no jogo), só leitura; o
  `controls.ini` continua sendo a fonte das teclas.

## 2026-12-07 — G9.6: opções (a) + (c) aprovadas

- (a) Guia das 21 ações, padrões e teclas fixas (`CONTROLS_GUIDE.md`), sem mexer no `controls.ini` existente.
- (c) Combinações fixas: Ctrl+Shift+F9 recarregar, Ctrl+Shift+F11 abrir no Bloco de Notas, Ctrl+Shift+F12 restaurar
  padrão.
- Validação ao carregar e ao recarregar:
  - movimento, pause e pc_mode nunca vazios;
  - tecla fixa recusada;
  - nome errado fica com o padrão;
  - conflito: a primeira ação do arquivo fica com a tecla, a segunda volta ao padrão, ou fica vazia se o padrão
    também conflitar (exceto as protegidas);
  - nunca recusar o arquivo inteiro;
  - arquivo ilegível: padrões em memória, sem sobrescrever.
- Regravação só no restaurar padrão, com `controls.ini.bak` numerado antes. Recarregar aplica só com tudo solto e fora
  da batalha.
- (b1) tela de remapeamento com captura fica como possível etapa futura; (b2) e gamepad fora.
- Entregue em `build/g96.exe` (`a7101a65…`) para aceite; relatório `G9_6_CONTROLS.md`.

## 2026-12-07 — G9.6c aceita como estudo; decisão do remapeamento

- Decisão: painel de remapeamento **dentro do jogo**, aberto pela linha "PC CONTROLS | EDIT" na aba CONTROLS.
- G9.6b (janela do Windows) fica parada como reserva; não implementar.
- Próximo: leitura curta, sem build, para o plano da G9.6d.

## 2026-12-07 — G9.6d: plano aprovado, quatro decisões

1. Segunda tecla só para as 4 de movimento; as demais ações com uma tecla.
2. Padrão por ação: clique com o botão direito no botão da ação, com linha de dica no topo ("botão direito =
   padrão"); DEFAULT ALL sempre visível. Se o clique direito não chegar ao botão do jogo, usar a linha DEFAULT depois
   de cada ação e avisar.
3. Pause com Esc fixo, não editável; a linha mostra "ESC (fixo)".
4. T1, T2 e T3 autorizadas sem foco a cada passo, com aviso antes de cada janela; T4 só quando o usuário disser que
   saiu.
- Antes do APPLY (passos seguintes), aviso na tela de que os comentários do `controls.ini` se perdem e que o `.bak`
  guarda o original.
- Implementação em passos com aceite; passo 1 = linha definitiva com clique só no log (`build/g96d1.exe`).

## 2026-12-07 — G9.6d passo 1: entregue para aceite (sem aceite)

- `build/g96d1.exe` `b3f1af03…c0da` (não recompilado na retomada; identidade byte a byte com os fontes não provada).
- Três tentativas da T1: attempt1 (proteção por `getButton`, que cria botão novo: linha nunca apareceu; retirada),
  attempt2 (linha nas Opções da pausa durante o carregamento da batalha; corrigido com `Game::environment` image+0x183c8d0
  e tabela do `Environment` image+0x15c0a10, endereços novos fora do plano), T1 final (sem prova: `drag` de 4 números
  ignorado; janela fechada aos 574 s pela miniatura da barra de tarefas, não pelo roteiro).
- `step.sh` do lote corrigido (captura do próprio passo, hash por captura, aviso de estado repetido).
- T1b: linha uma vez após 4 trocas de aba e reabertura no Hub; clique só no log; lista nova depois da batalha com a
  linha uma vez; pausa da batalha sem a linha (inclusive durante o carregamento); encerramento por `quit`, exit 0.
- Protegidos 115/115 iguais; nenhuma chamada de compra, vídeo ou anúncio. Relatório `G9_6D_STEP1.md`.
- Para o teste físico: clicar em EDIT na linha (nada deve acontecer). Passo 2 aguarda aceite.

## 2026-12-07 — G9.6d: nova ordem da aba CONTROLS e passo 2 (entregue para aceite, sem aceite)

- Leitura da ordem aceita (`G9_6D_ORDER_READING.md`). Aprovado: "PC controls | Edit" no início da aba e AUTO ATTACK /
  AUTO AIM no fim por `List::setItemIndex`, identificadas por `Game3DEnvironment::autoAttack`/`autoAim`; se faltar uma,
  nenhuma é movida; nada é recriado; linhas condicionais ficam no meio.
- Decisão: na pausa da batalha, ordem original do jogo (sem linha PC, sem mover as AUTO). Melhoria futura possível,
  só se pedida: a mesma ordem ali.
- Para quando o gamepad entrar: CONTROLLER fica no meio; pode ir ao grupo do topo com a mesma regra (decisão futura).
- Passo 2 entregue em `build/g96d2.exe` `edbbc63e…352d`: ordem nova + painel só de leitura (25 linhas, Esc fecha).
  Achado: `addOptionsFor` com flag 0 não limpa a lista (todas as abas numa lista), corrigido para o início do bloco da
  aba. T2 com 3 tentativas preservadas. Roda do mouse e teste físico pendentes. Relatório `G9_6D_STEP2.md`.

## 2026-12-08 — G9.7 etapa 3 parte A: aceita; decisões do layout novo

- Aceita a avaliação `G9_7_MOCKUP_REVIEW.md` e o **nível 2**: peças do jogo mais 3 a 5 texturas novas (pergaminho,
  moldura, cantoneira, alavanca, tecla). Arte nova = adaptação, não peça do original.
- Ordem: (1) base da janela junto com o passo 3 da G9.6d; (2) tela PC CONTROLS; (3) barra de rolagem e ornamentos.
- Fora por enquanto: gamepad com diagrama, modo escuro, ícone desenhado por tecla, banner e placas finais, fontes novas.
- **Decisão 1:** as 9 linhas GENERAL ficam na aba CONTROLS do jogo, como hoje (ordem aprovada na G9.6d). A nossa janela
  é só para PC e gamepad. Não ligar alavancas nossas às configurações do jogo. **Possibilidade futura registrada:**
  só depois de verificar que o salvamento no perfil passa pelo mesmo caminho das Opções do jogo.
- **Decisão 2:** Backspace limpa a ligação de uma ação, exceto movimento, pause (ESC fixo) e pc_mode, que nunca ficam
  vazios. Ação vazia aparece como "sem tecla" na linha.
- **Decisão 3:** as capturas do protótipo rodando serão acrescentadas pelo usuário à pasta `kroma-studio`; a avaliação
  não será refeita.
- Próximo: plano do passo 3 da G9.6d no layout novo (`G9_6D_STEP3_PLAN.md`), sem implementar; aguarda aceite.

## 2026-12-08 — G9.6d passo 3: plano aceito (`G9_6D_STEP3_PLAN.md`)

- Divisão aceita: **3a** (base da janela, só leitura), **3b** (edição pendente, sem gravar), **3c** (APPLY, CANCEL,
  gravação). Cada um com build própria, janela de teste própria e parada para aceite.
- Respostas:
  1. Na tela, ação vazia aparece como **"NO KEY"** (inglês, G9.3).
  2. Movimento pode ficar com só uma das duas teclas; pelo menos uma permanece. A captura (ou Backspace) que apagaria a
     última é recusada com aviso.
  3. Com alterações pendentes, o primeiro Esc mostra **"ESC AGAIN TO DISCARD"** e o segundo descarta. Durante a
     captura, Esc cancela só a captura.
  4. 3a, 3b e 3c separados.
  5. Janelas T3a, T3b e T3c autorizadas sem pedir foco, com aviso antes de cada uma; cópias do perfil, sem rede e sem
     Google Play; capturas só da janela do jogo.
- Antes do 3a: leitura da linha de duas colunas dentro da `List` do jogo; se não for viável, descrever a alternativa
  (ex.: linha extra para a segunda tecla) e a perda visual, para decisão do usuário.
- As 4 texturas (moldura, cantoneira, pergaminho, tecla) são entregues para aprovação **antes** de entrar no
  executável; o usuário pode fornecê-las prontas por outro gerador.

## 2026-12-08 — G9.6d passo 3a: leitura da linha de duas colunas aceita

- Aceita a leitura `G9_6D_STEP3A_ROW_READING.md`: linha de duas colunas dentro da `List` do jogo, com o segundo botão
  como filho da linha, sem guardar ponteiro, registrado no `FocusManager` na coluna 1.
- **Ordem das rotas invertida pelo usuário:** primeiro a **rota B** (interceptar `LabelButton::onRelease`, tratar só
  `pcmap:*`, os demais seguem direto ao original); a rota A só se a B falhar, por depender do encadeamento do
  `FunctorWrapper` na lista do dono (+0x8) e da retirada ao sair (risco de vida dos objetos). Sem motivo concreto para
  preferir a A.
- Se nenhuma funcionar na T3a: parar e usar a alternativa 1 (linha extra "(2)", cabeçalho "KEY"). Não usar "W / UP"
  num botão só.
- Prova da T3a: clicar KEY 1 e KEY 2 de uma linha de movimento, rolar e clicar de novo, abrir e fechar a janela várias
  vezes, sem ponteiro pendurado nem queda.
- Antes de qualquer build do 3a: entregar as 4 texturas (moldura, cantoneira, pergaminho, tecla) para aprovação, ou
  usar as fornecidas pelo usuário.

## 2026-12-08 — G9.6d passo 3a: texturas provisórias aprovadas; exportação do protótipo

- As 4 texturas procedurais (`G9_6D_STEP3A_TEXTURES.md`) aprovadas como **provisórias** para a build do 3a.
- Avaliação da exportação aceita (`G9_6D_STEP3A_PROTOTYPE_EXPORT.md`). Decisões: página HTML simples no Edge sem janela,
  sem `npm install` e sem rede, conferindo cores e medidas no código; exportar **só a cantoneira e a tecla**; couro e
  pergaminho ficam os provisórios (costura contínua e textura leve); cantoneira com **40 u**, redesenhada do vetor;
  tecla com cantos de **8 u**.
- Entrega em `G9_6D_STEP3A_PROTOTYPE_PIECES.md`; aguarda escolha entre provisória e protótipo por peça.

## 2026-12-08 — G9.6d passo 3a: peças escolhidas, fonte, início do 3a

- Cantoneira: a **provisória** (chanfro e rebites com brilho). Tecla da lista: a **provisória** (bege, borda de latão,
  9-slice 8 u, tingível no conflito). Rodapé (DEFAULT ALL, CANCEL, APPLY): a tecla provisória opaca em latão.
  Total: **4 texturas** (moldura, cantoneira, pergaminho, tecla).
- As peças exportadas do protótipo ficam arquivadas, sem uso (`logs/g9/g96d3a/export/`). A arte pode ser trocada depois
  por arquivos com os mesmos nomes, tamanhos e desenho de 9-slice.
- Texto: a fonte do próprio menu do jogo (a mesma das linhas de `addButtonOption`); sem fontes novas. Na T3a, conferir a
  legibilidade sobre o pergaminho; se preciso, tentar cor escura nas linhas e dizer se a troca de cor funcionou.
- 3a autorizado: janela base só leitura (moldura, cantoneiras, pergaminho, título, recorte da lista, cabeçalho e rodapé
  fixos, duas colunas de tecla), prova do KEY 2 pela rota B (A só se B falhar; linha "(2)" se nenhuma funcionar),
  build própria, T3a sem pedir foco com aviso antes, cópia do perfil, sem rede e sem Google Play, capturas só da janela.
  A T3a não grava o `controls.ini`. Parar para aceite depois da T3a.

## 2026-12-08 — G9.6d passo 3a: entregue para aceite (sem aceite)

- `build/g96d3a.exe` `fb138428…3057`. Janela no layout novo, só leitura; rota B provada (KEY 1, KEY 2, rodapé,
  depois de rolar; soltar após arrasto chega com flag 0, só flag 1 conta como clique no 3b); rota A não usada; sem
  linha extra "(2)". Texto escuro sobre o pergaminho funcionou. Tentativas 1–3 preservadas (1 caiu). Relatório
  `G9_6D_STEP3A.md`. 3b aguarda aceite.

## 2026-12-10 — G9.6d passo 3a: ajuste visual entregue para aceite (sem aceite)

- 3a aprovado pelo usuário como base funcional; pedido ajuste visual antes do 3b, sem lógica nova.
- `build/g96d3a.exe` `c0033b96…443d` (cópia `g96d3a-T3a6-c0033b96.exe`; anteriores `T3a4-fb138428` e `T3a5-8192f311`
  preservadas).
- Ajustes aplicados: linhas compactas (`16,0 u` + `1,2 u` de espaçamento = `~38,7 px` a 1280×720, ~8–9 ações por tela);
  nomes das ações alinhados à esquerda no recuo de `ACTION`; títulos de grupo em container `Sprite` transparente com
  linha fina (`kInkRule`) embaixo; traço vertical solto à esquerda de `KEY 1` e `KEY 2` eliminado (margem transparente
  >= 8 px em `res/g96d3a/MakeSheet.py` evitando vazamento bilinear da `corner_br` na folha 512×128; as 4 texturas
  aprovadas em `res/g96d3a/approved/` inalteradas); rodapé (`62×19 u`) com ~29 px de margem da borda inferior e linha de
  ajuda sem apertar; título `PC CONTROLS` centralizado em escala `1,35×`; faixa esquerda reservada (`PX = 94 u` ≈
  211 px a 1280×720) para futuras abas verticais, sem implementá-las.
- T3a6 (sem foco, cópia do perfil e do `controls.ini`, sem rede/Google Play): exit 0; capturas topo/meio/fim em
  `logs/g9/g96d3a/shots/T3a6-02-top.png`, `03-mid.png`, `04-end.png`; rota B reconfirmada (`pcmap:move_forward:1/2`,
  `pcf:default_all/cancel/apply`, todos `flag 1`); `controls.ini` inalterado; protegidos 116/116 e `kroma-studio` 28/28
  iguais. Parado aguardando aceite visual antes do 3b.

## 2026-12-10 — G9.6d passo 3a aceito; passo 3b entregue para aceite (sem aceite)

- Visual do 3a (`T3a6`, `build/g96d3a.exe` `c0033b96…`) **aceito** pelo usuário; autorizado início do 3b.
- `build/g96d3b.exe` `42f04b8c…8d4c` (`-DG96D3B` sobre `-DG96D3A`; intermediárias `T3b1-ca2304d0` e `T3b2-050c1df8`
  preservadas em `logs/g9/g96d3b/`).
- Implementado sob `#ifdef G96D3B` em `src/g96d.cpp`, `src/platform.cpp`, `src/loader.cpp` e `build.sh`: lista pendente
  em memória (sem gravar `controls.ini`), captura de tecla e mouse (`MOUSE1–3`), recusas durante captura (`ENTER`, `ALT`,
  setas, `PageUp`/`PageDown`, `Ctrl+Shift+F9..F12`, roda), `Esc` cancela só a captura, auto-cancelamento em perda de
  foco/minimização/batalha, `Backspace` limpa para `"NO KEY"` (exceto `pc_mode`, `pause` e última tecla restante de
  `move_*`), conflito deslocando a ação anterior para `"NO KEY"` vermelho + faixa no topo (ou recusando se deixaria ação
  protegida vazia), clique direito restaurando padrão individual via `Sprite::hitTest`, `DEFAULT ALL` na lista pendente e
  navegação por teclado entre `KEY 1` e `KEY 2` via `FocusManager::moveFocus`.
- T3b3 (sem foco, aviso prévio, cópia do perfil e do `controls.ini`, sem rede/Google Play): exit 0; 8 capturas distintas
  (`logs/g9/g96d3b/shots/T3b3-01-open.png` a `08-default-all.png`); `controls.ini` inalterado; protegidos 117/117 e
  `kroma-studio` 28/28 iguais. Relatório `G9_6D_STEP3B.md`; diff `logs/g9/g96d3b/G9_6D_STEP3B.diff`. Sem commit, push ou
  upload. Parado aguardando aceite do 3b antes de iniciar o 3c.

## 2026-12-10 — G9.6d passo 3b aceito; passo 3c entregue para aceite (sem aceite)

- Passo 3b (`build/g96d3b.exe` `42f04b8c…`) **aceito** pelo usuário; autorizado início do 3c.
- `build/g96d3c.exe` `330e3616…6206` (`-DG96D3C` sobre `-DG96D3B`; intermediária `T3c1-e6ec2e61` preservada em
  `logs/g9/g96d3c/`).
- Implementado sob `#ifdef G96D3C` em `build.sh`, `src/platform.cpp` e `src/g96d.cpp`: `APPLY` com validação estrita
  (movimento nunca sem tecla, `pause`/`pc_mode` nunca vazios, sem teclas duplicadas ou reservadas; em falha não grava
  nada nem cria `.bak` e mostra o motivo), backup `.bak` numerado (`.bak`, `.bak.1`, ...), gravação do `controls.ini`
  (formato 2), recarga imediata em memória (`g_bind` + `release_held_inputs` na thread da janela), fechamento por
  `Window::close` (`0xd7dee0`), `CANCEL` com aviso de alterações não salvas e primeiro `Esc` com alterações pendentes
  mostrando `"ESC AGAIN TO DISCARD"` (segundo `Esc` descarta e fecha).
- T3c2 e T3c2val (sem foco, aviso prévio, cópias isoladas do perfil e do `controls.ini`, sem rede/Google Play): exit 0;
  `ESC AGAIN TO DISCARD`, `CANCEL` com aviso, `.bak` idêntico ao original, `.bak.1` numerado no segundo `APPLY`,
  reabertura na mesma sessão mostrando teclas recarregadas ao vivo e recusa de validação sem gravar nem criar `.bak`
  (`DUPLICATE KEY R (FIRE / RELOAD)`). Protegidos 118/118 (incluindo `run/controls.ini` original e `g96d3b.exe`) e
  `kroma-studio` 28/28 iguais. Relatório `G9_6D_STEP3C.md`; diff `logs/g9/g96d3c/G9_6D_STEP3C.diff`. Sem commit, push ou
  upload. Parado aguardando aceite do 3c antes da avaliação só-leitura dos outros menus.

## 2026-12-10 — G9.6d passo 3c aceito; G9.6e avaliação de custo (somente leitura)

- Passo 3c (`build/g96d3c.exe` `330e3616…`) **aceito** pelo usuário.
- Avaliação só-leitura entregue em `G9_6E_COST_ASSESSMENT.md` (sem código, sem build, sem abrir o jogo):
  - **Caminho de salvamento da aba `GENERAL` (verificado em `liborigingame.so`, `C`):** as 7 opções da aba `CONTROLS`
    são ligadas a globais em memória e salvas no **`data.fm`** do perfil via `GameOptionsWindow::onClose()` (`0x113b240`)
    → `Profile::saveProfile()` (`0xb70c40`) → `Profile::save()` (`0xb6fdd0`) → `DataManager::write`, distinto do
    `controls.ini`. Trazer `GENERAL` para a nossa janela exigiria gravar em ambos no `APPLY` e restaurar os 7 globais no
    `CANCEL`/`ESC`.
  - **Custos:** banner (**barato**, risco baixo); abas verticais de latão (**barato**, risco baixo; faixa esquerda já
    reservada); aba `GENERAL` dentro da janela (**médio**, risco médio); reskin do menu de pausa (**médio**, risco
    baixo–médio); reskin de `OptionsWindow` (**médio–caro**, risco médio); refazer menu principal/Hub (`GameMainMenu`,
    **caro**, risco alto).
  - Protegidos 119/119 e `kroma-studio` 28/28 iguais. Sem commit, push ou upload. Aguarda decisão do usuário.

## 2026-12-10 — Decisões após G9.6e e preparação da T4 (teste físico)

- Avaliação `G9_6E_COST_ASSESSMENT.md` **aceita** pelo usuário.
- Decisões registradas:
  1. **`GENERAL` permanece na aba `CONTROLS` nativa do jogo por enquanto** (nossa janela não grava no `data.fm`).
  2. **Banner e abas verticais de latão** entram apenas junto com a aba `GAMEPAD`, a decidir depois.
  3. **Próximo passo: T4 (teste físico do usuário)** em `build/g96d3c.exe` (`330e3616…`), cobrindo roda do mouse,
     `Alt+Enter` e `Alt+Tab`, em cópia isolada (`logs/g9/g96d3c/run-copy-T4/`). Nada novo implementado antes do
     resultado da T4.
- Roteiro em `G9_6D_T4_GUIDE.md` e lançador em `logs/g9/g96d3c/run-t4-manual.bat`. Protegidos 119/119 e `kroma-studio`
  28/28 iguais. Sem commit, push ou upload.

## 2026-12-10 — T4 (teste físico) e G9.6d aceitos pelo usuário

- Teste físico **T4** em `build/g96d3c.exe` (`330e3616…6206`, `logs/g9/g96d3c/run-T4.log`, cópia isolada
  `logs/g9/g96d3c/run-copy-T4/`) **aceito** pelo usuário ("já testei, parece bom").
- **G9.6d fechada** (janela `PC CONTROLS` completa: 3a visual + 3b captura/conflito/Backspace/botão direito/DEFAULT ALL +
  3c APPLY com validação, `.bak` numerado, gravação, recarga, CANCEL e `ESC AGAIN TO DISCARD`).
- Decisões mantidas: `GENERAL` fica na aba nativa do jogo; banner e abas verticais de latão só junto com a futura aba
  `GAMEPAD`. Sem commit, push ou upload. Aguarda definição da próxima frente.

## 2026-12-11 — G9.8: menu de pausa removido (Opções direto + RETREAT em batalha) — entregue para aceite

- *Correção (2026-12-13): até a G12.2c o `Esc` só abria Opções em batalha. No Hub e no mapa, só a engrenagem abria.*
- Plano da G9.8 **aceito** pelo usuário; decisão sobre `RETREAT`: **opção 1** (botão `RETREAT` no rodapé da
  `OptionsWindow` à esquerda de `CONTINUE` somente em batalha, disparando `GamePauseWindow::quit` com confirmação
  original; oculto no Hub/mapa; cancelar volta a Opções pausado; tela tática preservada).
- `build/g98.exe` `f1e2b9ae…4044` (`-DG98` sobre `-DG96D3C`; intermediárias `T98a-66563d42` e `T98d-9f7d345d` preservadas
  em `logs/g9/g98/`). Novo `src/g98.cpp` + ganchos mínimos em `src/g96d.cpp`, `src/loader.cpp` e `build.sh`.
- T98e + T98f (sem foco, aviso prévio, cópias isoladas, sem rede/Google Play, exit 0): Hub abre Opções direto sem
  `RETREAT`, ordem Esc (`PC CONTROLS` → Opções → Hub) e `CONTINUE` ok; batalha abre Opções direto com `RETREAT`,
  relógio comprovadamente parado (`02:07` → 13,5 s em pausa → `02:06` após `CONTINUE`), diálogo `ARE YOU SURE YOU WANT
  TO RETREAT?` abre e cancela voltando a Opções pausada, retomada por `CONTINUE` e `Esc` ok, e `RETREAT` confirmado
  fecha `OptionsWindow` limpo (`DEFEAT!` sem sobra → retorno ao mapa estratégico).
- Protegidos 119/119 e `kroma-studio` 28/28 iguais. Relatório `G9_8_PAUSE_DIRECT_OPTIONS.md`; diff
  `logs/g9/g98/G9_8.diff`. Sem commit, push ou upload. Parado aguardando aceite antes da G9.9 (reskin visual).

## 2026-12-11 — G9.8 aceita e fechada; G9.9 (reskin visual de Opções) entregue para aceite

- **G9.8 (`build/g98.exe` `f1e2b9ae…4044`) aceita e fechada** pelo usuário.
- Plano da **G9.9** aceito com as 5 condições (4 texturas provisórias; capturas das 4 abas no Hub e batalha em 1280×720
  e 1600×900; legibilidade total sem barras pretas; handlers/salvamento/Esc/RETREAT/PC CONTROLS intactos).
- `build/g99.exe` `1557f8f4…8fdb3` (`-DG99` sobre `-DG98`; intermediárias `T99a-3aa5fbac` e `T99b-937df9ce` preservadas
  em `logs/g9/g99/`). Novo `src/g99.cpp` + ganchos mínimos em `src/g96d.cpp`, `src/g98.cpp`, `src/loader.cpp` e
  `build.sh`: moldura de couro, 4 cantoneiras de latão, pergaminho inserido exatamente atrás da `OptionsList`
  (`getChildIndex` + `addChildAt`), tinta escura (`kInk`), botões/toggles com pele `noble_pc_key`, slider `SENSITIVITY`
  nativo preservado para alto contraste e rodapé `RETREAT`/`CONTINUE` em latão livres da cantoneira.
- `T99c` (1280×720, Hub 4 abas + `PC CONTROLS` + batalha 4 abas com `RETREAT` e retomada) e `T99c1600` (1600×900, 4 abas
  + `PC CONTROLS`): exit 0, todos os itens legíveis, zero barras pretas. Protegidos 120/120 e `kroma-studio` 28/28
  iguais. Relatório `G9_9_OPTIONS_RESKIN.md`; diff `logs/g9/g99/G9_9.diff`. Sem commit, push ou upload. Parado
  aguardando aceite visual da G9.9.

## 2026-12-11 — G9.9 aceita e fechada; G9.10 (Hub) descartada pelo usuário

- **G9.9 (`build/g99.exe` `1557f8f4…8fdb3`) aceita visualmente e fechada** pelo usuário.
- **G9.10 (reskin do Hub / Menu Principal) descartada por decisão do usuário** (o objetivo era apenas o menu do Esc /
  Opções, já coberto pela G9.8 + G9.9). Nenhum código escrito para G9.10. Sem commit, push ou upload. Aguarda próxima
  instrução.

## 2026-12-11 — G9.9b (abas temáticas, troca por Q/E e remoção de redundantes) entregue para aceite

- Decisão do usuário: agrupar as 4 abas de Opções por tema (`GAME`, `CONTROLS`, `GRAPHICS`, `OTHER`), permitir trocar
  de aba com `Q`/`E` e remover opções redundantes/mobile no PC (`GOOGLE PLAY`, `NOTIFICATIONS`, `BATTERY SAVER`,
  `SAVE/LOAD: SERVER DATA`, `BUG REPORT`, `PURCHASES`, `RESTORE CODE`, `PRIVACY POLICY`).
- `build/g99b.exe` `f11f8bf1…1665` (`-DG99B` sobre `-DG99`; intermediárias `T99ba-2ede8669` e `T99bb-9c5f8206`
  preservadas em `logs/g9/g99b/`). Acréscimos sob `#ifdef G99B` em `build.sh`, `src/platform.cpp`, `src/g96d.cpp`,
  `src/g98.cpp` e `src/g99.cpp`.
- `GAME`: `SOUND`, `MUSIC`; `CONTROLS`: inalterada (`PC CONTROLS | EDIT` no topo); `GRAPHICS`: 5 opções gráficas
  nativas (`LIGHTING`, `RESOLUTION`, `SHADOWS`, `SOFT SHADOWS`, `LEVEL DETAIL`); `OTHER`: `RESET DATA`.
- `Q`/`E` navegam entre abas com wrap-around via `ToggleManager::selectPrevious/selectNext` (`+0xf38`), sem atuar com
  `PC CONTROLS` aberto e sem vazar para combate; dica `"Q / E: SWITCH TABS"` no rodapé inferior esquerdo.
- `T99bc` (1280×720, Hub + `PC CONTROLS` + batalha com `RETREAT`) e `T99bc1600` (1600×900): exit 0, tudo validado.
  Protegidos 121/121 e `kroma-studio` 28/28 iguais. Relatório `G9_9B_TABS_QE.md`; diff `logs/g9/g99b/G9_9B.diff`. Sem
  commit, push ou upload. **G9.9b aceita e fechada pelo usuário em 2026-12-11.**

## 2026-12-11 — G9.9c (sliders SOUND VOLUME e MUSIC VOLUME na aba GAME) entregue para aceite

- Decisão do usuário: adicionar barras de volume separadas para som (SFX) e música na aba `GAME`.
- `build/g99c.exe` `60e4736b…211e` (`-DG99C` sobre `-DG99B`; intermediária `T99ca-0e8650f3` preservada em
  `logs/g9/g99c/`). Acréscimos sob `#ifdef G99C` em `build.sh` e `src/g99.cpp`.
- `SOUND VOLUME` (abaixo de `SOUND`) e `MUSIC VOLUME` (abaixo de `MUSIC`) via `GameOptionsList::addOption(float*)`
  (`0x10e3ba0`), ligados a `SoundManager::globalSoundVolume` (`0x16f8654`) e `SoundManager::globalStreamVolume`
  (`0x16f8658`), com `SoundManager::updateGlobalVolume()` (`0xc3dee0`) ao vivo e persistência em `[audio]` do
  `startup.ini` (sem tocar no `data.fm`), protegidos contra reset nativo no `onClose()` e entrada em batalha.
- `T99cb` (1280×720, cópia isolada): `exit 0`; ajuste ao vivo `51%` / `32%`, salvo em `startup.ini` da cópia e mantido
  na batalha com `RETREAT` e `CONTINUE`. Protegidos 122/122 e `kroma-studio` 28/28 iguais. Relatório
  `G9_9C_VOLUME_SLIDERS.md`; diff `logs/g9/g99c/G9_9C.diff`. Sem commit, push ou upload. **G9.9c aceita e fechada pelo
  usuário em 2026-12-11.**

## 2026-12-11 — G9.9d (barra `AIM SENSITIVITY` para sensibilidade ao mirar) entregue para aceite

- Decisão do usuário: adicionar uma segunda barra de sensibilidade exclusiva para quando o herói está mirando (ADS),
  pois o mínimo nativo de `SENSITIVITY` (`0.25`) continuava muito sensível ao mirar.
- `build/g99d.exe` `cb533d01…3672` (`-DG99D` sobre `-DG99C`). Acréscimos sob `#ifdef G99D` em `build.sh`,
  `src/loader.cpp`, `src/g96d.cpp` e `src/g99.cpp`.
- Barra `AIM SENSITIVITY` inserida logo abaixo de `SENSITIVITY` na aba `CONTROLS` (Hub e batalha), faixa `10%..100%`
  (`0.10×..1.00×`, padrão `50%`), aplicada em `hook_tps_update` quando `*(int32_t*)(hero + 0x1370) != 0` e salva em
  `[controls] aim_sensitivity` no `startup.ini` (sem tocar no `data.fm`).
- `T99da` (1280×720, cópia isolada): `exit 0`; ajuste ao vivo `29%`, salvo na cópia do `startup.ini` e preservado na
  batalha com `RETREAT`/`CONTINUE`. Protegidos 123/123 e `kroma-studio` 28/28 iguais. Relatório
  `G9_9D_AIM_SENSITIVITY.md`; diff `logs/g9/g99d/G9_9D.diff`. Sem commit, push ou upload. Parado aguardando aceite.

## 2026-12-11 — G9.9e (estudo "Modo Diretor" em batalha — somente leitura) entregue

- Estudo puramente estático em `G9_9E_DIRECTOR_MODE_STUDY.md` (nenhum código alterado, nenhuma build, `G9.9d` intacta
  aguardando aceite).
- **(A) Câmera livre + Pausa + HUD oculto + FOV:** **barato–médio / risco baixo / alta viabilidade (`C`)** — `Layer3D`
  (`0x18290b8`) expõe `Camera*` em `+0x5b8` (`moveTo`, `setRotation`, `lookAt`, `unboundPosition`, `updateFov` via
  `+0x648`), `Layer3D::render()` segue ativo em `GameObjects::paused`, `layer2D`/`Game::controls` ocultáveis por
  `setVisibility(false)`, e o motor já possui câmera lenta nativa (`Game3DEnvironment::setGameSpeed`, `0x10b87c0`).
- **(B) Replay curto (~10 s):** motor não possui rewind (`IGameReplay` é vídeo de OS; `GameActionReplay` é lockstep
  multiplayer sem snapshot/reverso, `C`). Rewind real de simulação (`B1`) é muito caro/alto risco; gravador de cena 3D
  no GL (`B2`) é caro/médio-alto risco; alternativa recomendada para trailer é `(A)` + câmera lenta nativa + keyframes
  (`B3`). Protegidos 124/124 e `kroma-studio` 28/28 iguais (`logs/g9/g99e/after/`). Sem commit, push ou upload. Aguarda
  decisão do usuário.

## 2026-12-11 — G9.9f (Modo Diretor Parte 1: câmera livre + pausa + HUD oculto + FOV + câmera lenta) entregue

- **Base:** `build/g99d.exe` (`cb533d01…`, ainda aguardando aceite; intocada). Build própria: **`build/g99f.exe`**
  (`2ea8bd43…7440`, `-DG99F` sobre `-DG99D`; intermediárias `T99fa-211721f2` e `T99fb-f0f25d10` preservadas).
- Novo `src/g99f_director.cpp` + ganchos mínimos sob `#ifdef G99F` em `build.sh`, `src/loader.cpp` e `src/platform.cpp`.
- Só em batalha (PC mode ON): `F8` alterna Modo Diretor (pausa sem abrir Opções), `P` pausa/roda, `V` câmera lenta
  nativa (`1.0×/0.5×/0.25×/0.1×` via `env+0x6f8` + `applyGameSpeed`), `WASD+T/G` move nos 3 eixos, mouse gira, `B`
  velocidade da câmera (`0.35×/1.0×/3.0×`), `7/8` ou roda do mouse ajusta FOV (`[0.35, 4.00]`), `H` HUD (inicia 100%
  oculto via hook em `Layer2D::render()`), `Esc` sai limpo. Ações `[director]` lidas do `controls.ini` sem mexer nas
  existentes nem no `data.fm`.
- Pontos `ND` resolvidos: 100% dos ícones/nomes de unidade vivem em `Layer2D` (somem por completo); em pausa, tropas,
  sombras e relógio congelam enquanto partículas ambientais noturnas seguem flutuando suavemente.
- `T99fc` (1280×720, incluindo estresse durante recarga e mira) e `T99fc1600` (1600×900): `exit 0`. Protegidos 124/124
  e `kroma-studio` 28/28 iguais (`logs/g9/g99f/after/`). Relatório `G9_9F_DIRECTOR_CAM.md`; diff
  `logs/g9/g99f/G9_9F.diff`. Sem commit, push ou upload. Parado aguardando teste físico do usuário.

## 2026-12-11 — G9.9g (4 correções do teste físico: `PC CONTROLS` em batalha, rolagem em batalha, recorte no pergaminho e HUD do Modo Diretor via `H`) entregue

- **Build:** `build/g99g.exe` (`0d1ae983…ae40`, `-DG99G` sobre `-DG99F`; intermediárias `T99gf-bd22d4cf`,
  `T99gg-f37dd57a`, `T99gh-8b1dad18` e `T99gi-5d1db0fa` preservadas em `logs/g9/g99g/`). Acréscimos sob `#ifdef G99G`
  em `build.sh`, `src/g95.cpp`, `src/g96d.cpp`, `src/g99.cpp` e `src/g99f_director.cpp` (pausa real via
  `GamePauseWindow::pause/unpause`, simulação sincronizada em `OriginApplication::callUpdateFromOs` e avanço de
  esqueletos 3D escalado diretamente em `SkeletonBlendPose::advance` `0x16e6b70` -> `0xae7230`, validado em `T99gj`).
- **(1) `PC CONTROLS | EDIT` na pausa da batalha:** exibido no topo da aba `CONTROLS` em batalha (com `AIM SENSITIVITY`
  em `tab_start + 4`), abrindo `PC CONTROLS` normalmente e permitindo captura de teclas em pausa.
- **(2) Rolagem em Opções de batalha e `PC CONTROLS`:** `src/g95.cpp` libera roda do mouse e teclas de rolagem sempre
  que `g99b_options_open() || g96d_panel_open()`.
- **(3) Recorte limpo no pergaminho:** `OptionsList` redimensionada/posicionada dentro dos limites internos do
  pergaminho (`UIComponent::setSize` + `moveTo`), eliminando o vazamento de botões sobre a moldura preta inferior.
- **(4) HUD do Modo Diretor via `H`:** barra translúcida dedicada em `topLayer` (independente do HUD de batalha oculto),
  iniciando **oculta** ao ligar `F8`, exibida/ocultada com `H` com status ao vivo (`PAUSED/RUNNING`, `SLOW-MO`,
  `CAM SPEED`, `FOV`) e legenda de teclas.
- `T99ga` + `T99gf` (1280×720, cópias isoladas): `exit 0`, todas as 4 correções confirmadas visualmente e no log.
  Protegidos 125/125 e `kroma-studio` 28/28 iguais (`logs/g9/g99g/after/`). Diff `logs/g9/g99g/G9_9G.diff`. Sem commit,
  push ou upload. Aguarda teste físico do usuário.

## 2026-12-12 — G9.9h + atualização `g99g.exe` (Opção 1: Time-Slice + Relógio Virtual Congelado em `shims.cpp`)

- Estudo `G9_9H_SLOWMO_STUDY.md` (somente leitura) identificou que o motor usa 3 relógios independentes (`Global::frameTime`,
  `gettimeofday`/`clock_gettime` em `src/shims.cpp` e `GameObjects::gameSpeed`), explicando por que animações de esqueleto
  e chuva continuavam a `1.0×` quando só os ticks de `callUpdateFromOs` eram pulados.
- **Opção 1 implementada** (autorizada pelo usuário) na **`build/g99g.exe`** (`390fc548…c54a`; anterior `T99gj-0d1ae983`
  preservada em `logs/g9/g99g/`):
  - `src/shims.cpp` (`#ifdef G99G`): relógio virtual (`g99g_vclock_set_frozen`, `g99g_vclock_step_ns`) aplicado em
    `sh_clock_gettime` e `sh_gettimeofday` (mantendo `sh_pthread_cond_timedwait` no relógio real para não travar threads).
  - `src/g99f_director.cpp`: congela o relógio virtual durante pausa ou câmera lenta (`0.5×`/`0.25×`/`0.1×`); nos quadros
    pulados por `h_app_update`, o relógio virtual fica parado (`dt = 0` para chuva, partículas e esqueletos) enquanto
    `Layer3D::render` desenha a câmera livre suavemente usando `GetTickCount64()`; nos quadros executados, avança
    exatamente `+16,667 ms` (`1` frame de 60 Hz) e roda `o_app_update` a `1.0×` nativo — todos os subsistemas em 1:1.
- `T99gk` (1280×720, cópia isolada): `exit 0`, zero travamentos, `astc_failures=0`, `shaders failed=0`; em `0.25×` por
  `4,13 s` reais, `timer` avançou `0,64 s` (`3,03 -> 3,67`) e `F8` descongelou o relógio e restaurou batalha/HUD/câmera.
  `kroma-studio` 28/28 OK; protegidos OK (exceto `run/data/internal/data.fm` já alterado pelo teste físico anterior do
  próprio usuário). Sem commit, push ou upload. Aguarda teste físico do usuário.

## 2026-12-12 — G9.9i (última tentativa combinada de slow-mo falhou na medição; tecla `V` desativada e câmera lenta movida para PÓS-PRODUÇÃO)

- **Base:** `build/g99g.exe` (`390fc548…c54a`). **Build final entregue:** **`build/g99i.exe`** (`38ad3cb9…2090`,
  `-DG99I` sobre `-DG99G`; build de medição combinada preservada em `logs/g9/g99i/g99i-T99ic-meas-a7c79083.exe`).
- **Medição `T99ic`** (1280×720, cópia isolada, ~10 s reais em `1.0× / 0.5× / 0.25× / 0.1×`, combinando Time-Slice em
  `callUpdateFromOs()` + relógio virtual congelado + `Game3DEnvironment::applyGameSpeed()`):
  - **FALHOU** no critério de `±15%` em `0.5×` e `0.25×`:
    - `0.50×`: relógio `0,357×`, deslocamento `0,372×` (máx) / `0,229×` (médio), animação `0,684×` (`1,9×` mais rápida).
    - `0.25×`: relógio `0,161×`, deslocamento `0,167×` (máx) / `0,156×` (médio), animação `0,621×` (`3,9×` mais rápida).
    - `0.10×`: relógio `0,056×`, deslocamento `0,058×` (máx) / `0,038×` (médio), animação `0,545×` (`9,8×` mais rápida).
- **Causa comprovada (`C`):** `Model::getAnimationTimeRemaining()` avançou em **`98%` dos quadros renderizados**
  (`343/349` em `0.10×` mesmo com apenas `34` `app_ticks`), a **`~0,0159 s/quadro` ≈ `1/60 s` (`Global::frameTime` fixo)**
  dentro do caminho de renderização (`callRenderFromOs()` / `Layer3D::render()`), e `skel_got_calls=0`.
- **Decisão aplicada (regra SE FALHAR):** tecla **`V`** desativada por padrão na `build/g99i.exe` (validada em `T99id`,
  `exit 0`), mantendo câmera livre, pausa real (`F8`/`P`), HUD (`H`) e FOV funcionando. **Câmera lenta de trailer
  registrada como PÓS-PRODUÇÃO** (captura em 60 FPS + desaceleração no editor).
- Protegidos 125/126 OK (único diferente: `run/data/internal/data.fm` do teste físico anterior do usuário); `kroma-studio`
  28/28 OK. Relatório `G9_9I_SLOWMO_COMBINED.md`; diff `logs/g9/g99i/G9_9I.diff`. Sem commit, push ou upload. Aguarda
  teste físico do usuário.

## 2026-12-12 — G9.9j (comandos do Modo Diretor remapeáveis no `PC CONTROLS`) entregue para teste físico

- **Base:** `build/g99i.exe` (`38ad3cb9…2090`). **Build entregue:** **`build/g99j.exe`** (`b230af56…8351`, `-DG99J`
  sobre `-DG99I`). Acréscimos sob `#ifdef G99J` em `build.sh`, `src/platform.cpp`, `src/g96d.cpp` e `src/g99f_director.cpp`.
- **12 ações remapeáveis na seção `DIRECTOR MODE` do `PC CONTROLS`** (ao final da lista, com régua fina): `dir_toggle`
  (`F8`, protegida contra vazio), `dir_pause` (`P`), `dir_hud` (`H`), `dir_forward` (`W`), `dir_back` (`S`), `dir_left`
  (`A`), `dir_right` (`D`), `dir_up` (`T`), `dir_down` (`G`), `dir_speed` (`B`), `dir_fov_in` (`7` + `MOUSE WHEEL` fixo),
  `dir_fov_out` (`8` + `MOUSE WHEEL` fixo). Câmera lenta (`V`) segue desativada; `Esc` segue fixo.
- **Regra de conflito:** conflitos internos (`dir_*` × `dir_*`) e conflitos envolvendo `dir_toggle` deslocam no editor e
  bloqueiam `APPLY`; compartilhamento das 11 ações internas com ações de jogo exibe aviso âmbar
  (`SHARES <KEY> WITH <ACTION> (DIRECTOR ONLY)`) sem bloquear `APPLY` (necessário para `W/A/S/D` funcionarem nos dois
  contextos). Salvas em `[director]` do `controls.ini` (compatível com arquivos antigos sem `[director]`); nada no
  `data.fm`. HUD do `H` atualizado dinamicamente após `APPLY`.
- `T99jc` (1280×720) e `T99ja1600` (1600×900): `exit 0`, cópias isoladas, tudo validado (conflito, remap `dir_left=I`,
  `.bak`, clique direito, `DEFAULT ALL`, `CANCEL`, `ESC AGAIN TO DISCARD`, HUD dinâmico e movimento na batalha, `F8` 3×).
  Protegidos 126/127 OK (único diferente: `run/data/internal/data.fm` do teste físico anterior); `kroma-studio` 28/28 OK.
  Relatório `G9_9J_DIRECTOR_KEYS.md`; diff `logs/g9/g99j/G9_9J.diff`. Sem commit, push ou upload. Aguarda teste físico.

## 2026-12-12 — G9.9k (HUD do Modo Diretor ativo por padrão + câmera de órbita/seguir alvo) entregue para teste físico

- **Base:** `build/g99j.exe` (`b230af56…8351`). **Build entregue:** **`build/g99k.exe`** (`e015b7fd…b4ec`, `-DG99K`
  sobre `-DG99J`; intermediárias `T99kb-25bde40c`, `T99kc-669a0b17`, `T99kd-7f76afc9` e `T99ke-06b49c88` preservadas).
  Pós-testes físicos do usuário (`T99ke` + `T99kf`): filtro estrito `CWModel`/`CWSpecialCharacterModel` (remove
  baús/props), agrupamento por esquadrão via `CWModel+0x13e8` (`38 -> 10` alvos), suavização vertical reforçada para
  `AIRCRAFT`, exclusão de QG/estruturas (`HEADQUARTERS`/`HQ`/`FORT`/etc.), nomes reais das unidades via
  `Game::getData(int,int)` → `UnitData+0x48` (`INFANTRY (5) [3/10]`), marcador de time azul/vermelho
  (`Game3DModel+0x9c0`, `ALLY`/`ENEMY`) e novo HUD do Modo Diretor no estilo nativo da UI de batalha (cartão superior
  com faixa lateral do time + barra inferior de teclas dinâmicas, alternados por `H`, `T99kf` `exit 0`,
  `FREE 16,80 ms` / `LOCKED 16,84 ms`). Acréscimos sob `#ifdef G99K` em
  `build.sh`, `src/platform.cpp`, `src/g96d.cpp` e `src/g99f_director.cpp`.
- **Parte 1:** HUD do Modo Diretor inicia **visível** ao ligar `F8` (`H` alterna; HUD de batalha continua 100% oculto).
- **Parte 2:** enumeração segura de alvos vivos em `GameObjects::gameModels` (`0x1833478`, filtrando visibilidade
  `+0x570 > 0`, ativo `vt[-0x18]+0x1c`, vivo `vt[-0x28]+0x24` de `Environment::spectateBattle`, e posição finita em
  `+0x98`), revalidação por quadro com soltura suave para `FREE`, modos `ORBIT` (pausado/rodando + auto-órbita
  `OFF/SLOW/NORMAL/FAST`) e `FOLLOW`, roda do mouse ajustando distância (`[35, 1800]`), altura mínima `tgt.y + 5 u` e
  transição suave.
- **5 novas ações remapeáveis em `PC CONTROLS` (`DIRECTOR MODE` / `[director]`):** `dir_tgt_next` (`TAB`),
  `dir_tgt_prev` (`Q`), `dir_cam_mode` (`O`), `dir_autoorb` (`U`), `dir_release` (`X`). Câmera lenta (`V`) segue
  desativada.
- **Aeronaves / Battle Tech (`C`/`ND`):** `Wright Plane` (`TECH_KAMIKAZE`), dirigíveis (`airship1`/`2`/`zeppelin`) e
  navios (`BOAT_IRONCLAD`) compartilham `GameObjects::gameModels` (`C`); alvos em altitude (`y > hero_y + 70 u`) são
  rotulados `AIRCRAFT`; teste ao vivo com aeronave pendente de missão com Battle Tech/dirigível ativo (`ND`).
- `T99kc` (1280×720) e `T99ka1600` (1600×900): `exit 0`, alvo centralizado em `ORBIT`/`FOLLOW`, remap `dir_release=K`,
  tempo de quadro `FREE 16,75 ms` vs `LOCKED 16,93 ms`. Protegidos 126/128 OK (`data.fm` e `controls.ini` alterados
  pelos testes físicos do usuário); `kroma-studio` 28/28 OK. Relatório `G9_9K_ORBIT_CAM.md`; diff
  `logs/g9/g99k/G9_9K.diff`. Sem commit, push ou upload. Aguarda teste físico.

## 2026-12-12 — G10.2 (áudio: levantamento técnico, somente leitura) entregue para decisão

- **Base:** `build/g99k.exe` (`e015b7fd…b4ec`; G9.9d, G9.9j e G9.9k intactas aguardando aceite). Relatório completo em
  `loader-spike/G10_2_AUDIO_SURVEY.md` (sem código alterado, sem build, sem abrir o jogo, sem commit/push/upload).
- **Achados principais (`C` em `liborigingame.so` e `src/shims.cpp`):**
  - Imports reais de OpenSL ES: exatamente **6 símbolos** (`slCreateEngine`, `SL_IID_ENGINE`, `SL_IID_PLAY`,
    `SL_IID_VOLUME`, `SL_IID_PITCH`, `SL_IID_ANDROIDSIMPLEBUFFERQUEUE`). Atenuação 3D é feita em software pelo motor.
  - O motor decodifica `.ogg` (`libvorbis` em `ISoundLoader::getAudioDataOgg`, blocos de 65.536 quadros = 128/256 KiB,
    ~1,49 s a 44,1 kHz, anel de 4 buffers, até 8 streams) e `.wav` internamente para PCM cru 8/16-bit mono/estéreo
    (taxa em milliHz). Duas threads nativas: `FM_SoundStream` (500 ms) e `FM_SoundFx`.
  - Volume em millibels: `(vol < 0.01f) ? -9600 : int16_t(2000 * log10f(vol))`; pitch em permille (`pitch * 1000`).
    Sliders da G9.9c (`globalSoundVolume` / `globalStreamVolume`) já chegam direto em `SLVolumeItf::SetVolumeLevel`.
  - `GamePauseWindow::pause()` chama apenas `SoundManager::pauseDelayedSounds(-1)` (música/UI seguem tocando na pausa
    e no Modo Diretor). `SoundManager::onMinimize`/`onMaximize` já ligam ao ciclo de vida da G10.1.
- **Recomendação:** Opção **(iii)** — shim OpenSL ES + mixer software próprio + **`miniaudio.h`** (MIT-0 / Public
  Domain, 1 header) apenas como backend WASAPI shared mode / null + modo `--audio-wav` para verificação automática sem
  som físico. Plano em 3 subetapas (**G10.3a** música/core/WAV, **G10.3b** batalha/SFX/sliders G9.9c, **G10.3c**
  minimizar/foco/troca de dispositivo).
- Hashes conferidos antes/depois: `kroma-studio` **28/28 OK**, protegidos **126/128 OK** (`data.fm` e `controls.ini` dos
  testes físicos anteriores). Aguarda decisão do usuário antes de qualquer código da G10.3.

## 2026-12-12 — G9.9l (estudo "Voltar no Tempo" do Modo Diretor, somente leitura) entregue para decisão

- **Base:** `build/g99k.exe` (`e015b7fd…b4ec`; G9.9d, G9.9j e G9.9k intactas aguardando aceite). Relatório completo em
  `loader-spike/G9_9L_REWIND_STUDY.md` (sem código alterado, sem build, sem abrir o jogo, sem commit/push/upload).
- **Achados principais (`C` em `liborigingame.so`):**
  - `Object3D` (`pos +0x98`, `scale +0xa4`, `rot +0xc0`, dirty `+0xb0`) + `BoneController::setCurrentAnimationTime`
    (`0xaed6e0`, `SkeletonBlendPose` em `+0x40`) permitem forçar posição/rotação/tempo sem disparar `_executeCallbacks`
    e com sombras atualizando automaticamente; leitura passiva custa apenas `~0,04 ms/quadro` e RAM é trivial (~1,5–7,7 MB
    para 10 s a 60 FPS).
  - **Limitações estruturais (`C`/`I`):** `Effect`/`ParticleSystem`/`BloodEffects` são *forward-only* estocásticos (sem
    snapshot/rewind); projéteis (`Projectile`) e unidades/aeronaves desalocadas (`delete`) nos últimos 10 s desaparecem
    do replay; re-simulação por entradas é inviável (não-determinística).
- **Recomendação honesta:** **NÃO vale a pena implementar `B2`/`B2-lite` agora** (custo/risco médio-alto para um replay
  mudo e sem fumaça/explosões/projéteis). O fluxo superior para trailer é **OBS Replay Buffer** (15–30 s em RAM) +
  **G9.9k atual** (pausa real, `ORBIT`/`FOLLOW`/`AUTO ORBIT`), priorizando **G10.3 (Áudio)** e, se desejado depois,
  **Keyframes de câmera** (baixo risco). Caso o usuário queira experimentar `B2-lite` mesmo assim, o relatório traz
  plano mínimo em 2 subetapas (`G9.9l-1` carga de cavalaria 5 s, `G9.9l-2` scrub + proteção).
- Hashes conferidos antes/depois: `kroma-studio` **28/28 OK**, protegidos **126/128 OK** (`data.fm` e `controls.ini` dos
  testes físicos anteriores). Aguarda decisão do usuário.

## 2026-12-12 — Encerramento da G9, abandono do "Voltar no Tempo" (G9.9l) e aprovação da G10.2 → G10.3a

- **G9 ENCERRADA pelo usuário (2026-12-12).** Entregues com hashes finais registrados: `g99d` (`cb533d01…`), `g99f`
  (`2ea8bd43…`), `g99g` (`390fc548…`), `g99i` (`38ad3cb9…`, câmera lenta em tempo real falhou, `V` desativada, câmera
  lenta = pós-produção), `g99j` (`b230af56…`), `g99k` (`e015b7fd…`).
- **G9.9l (voltar no tempo / replay curto): ABANDONADO pelo usuário.** Motivos: o motor não tem rewind; partículas,
  projéteis e sangue são apenas para frente; objetos destruídos somem; re-simulação não é determinística. Subetapas
  `G9.9l-1` e `G9.9l-2` removidas do roadmap; **não propor replay novamente**. Alternativas registradas: OBS Replay
  Buffer e (opcional) keyframes de câmera.
- **G10.2 (levantamento de áudio): CONCLUÍDA e APROVADA.** Opção **(iii)** aprovada (shim OpenSL ES próprio + mixer
  software + `miniaudio.h` só como backend WASAPI/null + `--audio-wav`), com subetapas **G10.3a / b / c** definidas.
- **Itens futuros registrados:** botão de mudo de música/sons no Modo Diretor (depois da G10.3b) e keyframes de câmera
  (opcional). `ROADMAP.md` oficial criado na raiz (mantendo `ROADMAP.txt` sincronizado por compatibilidade).
- **Início da G10.3a pausado antes de código:** `miniaudio.h` não está presente no repositório; aguardando fornecimento
  do arquivo (ou autorização para baixá-lo) conforme regra da etapa.

## 2026-12-12 — G10.3a (Áudio: Core OpenSL ES + Mixer + Backend `miniaudio` WASAPI/null) entregue para teste físico

- **Autorização de download (opção 2):** baixado exclusivamente `miniaudio.h` da tag publicada **`0.11.26`** do
  repositório oficial `mackron/miniaudio`
  (`https://raw.githubusercontent.com/mackron/miniaudio/0.11.26/miniaudio.h`, SHA-256
  `6b376c7fbb1352ba1e0e432ab66069b335ea9405e45cb6c30b97ef0f3c9c3e0e`) para `loader-spike/include/miniaudio.h`, com
  licença MIT-0/Public Domain salva em `loader-spike/include/miniaudio.LICENSE.txt`. Compilado enxuto apenas com
  backends `WASAPI` + `null`; nenhuma DLL nova.
- **Base:** `build/g99k.exe` (`e015b7fd…b4ec`). **Build entregue:** **`build/g103a.exe`** (`e85a644e…9370`, `-DG103A`
  em `src/audio_opensl.cpp`, `src/shims.cpp`, `src/loader.cpp`, `build.sh`).
- **Implementação:** 6 símbolos OpenSL ES (`slCreateEngine`, `SL_IID_ENGINE/PLAY/VOLUME/PITCH/ANDROIDSIMPLEBUFFERQUEUE`),
  mixer software float32 48 kHz estéreo (período 20 ms, resampling linear de qualquer taxa em milliHz × pitch permille,
  8/16-bit mono/estéreo, volume em millibels `10^(mB/2000)` / `<= -9000 mB = 0`, master `0.75` + `tanhf`), despacho de
  callbacks em thread dedicada `FM_AudioCb`, `Destroy()` seguro cancelando callbacks pendentes, `--audio-wav`,
  `--audio-null` e chave `[audio] enabled = 1` em `startup.ini` com fallback silencioso.
- **Testes automatizados (cópias isoladas, sem rede, sem Google Play):**
  - `T103a_hub`: `exit 0`, `21,60 s / 21,61 s` (`0,05%` deriva), `7` callbacks (> 4), `RMS = -16,72 dBFS` (música
    contínua sem cortes), `underruns = 0`;
  - `T103a_mute` (`0%`/`0%`): silêncio exato (`peak = 0`); `T103a_disabled` (`enabled=0`): `mode=silent`, `bq_callbacks=0`;
  - `T103a_battle`: `exit 0`, `60,80 s / 60,80 s`, `40` criados / `35` destruídos, `57` callbacks, pico `11` vozes, `underruns = 0`;
  - **`T103a_long` (10 min 29 s, 35.360 quadros):** `exit 0`, `756` criados / `753` destruídos, `976` callbacks, pico
    `32` vozes, `underruns = 0`, memória estável (`WorkingSet = 814,9 -> 815,0 MB` em 6 min de batalha), frame time
    `16,63 ms` (vs `16,80 ms` na `g99k.exe`).
- Hashes conferidos: `kroma-studio` **28/28 OK**, protegidos **126/128 OK** (`data.fm` e `controls.ini` dos testes
  físicos anteriores). Relatório `G10_3A_AUDIO_CORE.md`; diff `logs/g10/g10_3a/G10_3A.diff`. Sem commit, push ou upload.
  Teste físico (música do menu audível no PC) pendente: usuário em acesso remoto; G10.3b não iniciada.

## 2026-12-12 — G10.3b (Áudio: Batalha, SFX, 3D, Pitch, Loops e Sliders — validação em WAV) entregue para teste físico

- **Base:** `build/g103a.exe` (`e85a644e…9370`). **Build entregue:** **`build/g103b.exe`** (`592c2a81…c481`, `-DG103B`
  em `src/audio_opensl.cpp`, `src/loader.cpp` e `build.sh`). Nenhum defeito encontrado na G10.3a.
- **Implementação (`-DG103B`):** telemetria por voz (stream vs SFX por `numBuffers`, formatos, 3D, pitch, loops, atraso
  evento→som), `--audio-stems <pasta>` (`mix.wav`, `stream.wav`, `sfx.wav`), rampa suave de ganho de 8 ms (384 amostras
  a 48 kHz) contra estalos ao mexer nos sliders ou em atenuação 3D, e limite de 64 vozes simultâneas com descarte seguro
  da voz SFX mais fraca/antiga disparando callbacks em `FM_AudioCb`.
- **Resultados (cópias isoladas, sem rede, sem Google Play):**
  - `T103b_battle` (123,9 s, 65 s batalha + 6 s `F8`): `exit 0`, `305/285` players, pico `43` vozes, `underruns=0`,
    `clipped=0` (`23.714` limiter hits), atraso SFX `avg=29,12 ms` (`p95=76,66 ms`, `max=86,79 ms`), `7` loops (`maxQ=1`),
    `10` vozes com atenuação 3D (até `1.682` mudanças em mB), frame time **`16,62 ms`** (`-0,01 ms` vs `g103a`, `-0,18 ms`
    vs `g99k`).
  - Independência dos sliders nos stems: `SOUND=0% / MUS=100%` (`sfx.wav peak=0`, `stream.wav -16,72 dBFS`);
    `SOUND=100% / MUS=0%` (`stream.wav peak=0`, `sfx.wav -19,02 dBFS`); arrasto ao vivo `100→14→81%` (`T103b_s3_live2`)
    sem estalo (`max_jump=14,52%` < `18,67%` sem arrasto). `T103b_disabled` (`enabled=0`): `mode=silent`.
  - **`T103b_stress` (4 min 25 s, 13.518 quadros):** `exit 0`, `735/732` players, `771` callbacks, pico `31` vozes
    (`evicted=0`), `underruns=0`, `clipped=0`, atraso `avg=20,88 ms`, formatos `22050Hz/1ch/16bit (730)`,
    `22050Hz/2ch/16bit (4)`, `44100Hz/1ch/16bit (1)`, memória estável (`WS 739,3 MB`, `Priv 2025,7 MB` constantes).
  - Não testado organicamente: `pitch != 1.0` (nenhum dos 735 players da batalha de infantaria chamou `SetPitch != 1000`),
    evicção > 64 vozes (pico real `43`), e audição física no PC (usuário em acesso remoto).
- Hashes conferidos: `kroma-studio` **28/28 OK**, protegidos **126/128 OK**. Relatório `G10_3B_AUDIO_BATTLE.md`; diff
  `logs/g10/g10_3b/G10_3B.diff`. Sem commit, push ou upload. Aguarda teste físico; G10.3c não iniciada.

## 2026-12-12 — G10.4 (Estudo de Resolução Nativa e Janelas, somente leitura) entregue para decisão

- **Base:** `build/g103b.exe` (`592c2a81…c481`; nenhum código alterado, nenhuma build nova). Relatório completo em
  `loader-spike/G10_4_NATIVE_RESOLUTION_STUDY.md`.
- **Achados principais (`C` em código, logs e capturas em 8 resoluções):**
  - Motor usa altura lógica fixa `SH = 320 u`, largura `SW = 320 × (W/H)` (`Global::screenWidth/Height` `0x16f83f4/8`,
    `resolutionScaleX/Y` `0x16f83fc/400`) e projeção 3D **Hor+**.
  - **Todas as 8 resoluções** (`1366×768`, `1280×800`, `1920×1080`, `1920×1200`, `2560×1080`, `2560×1440`, `3440×1440`,
    `3840×2160`) renderizaram nativamente na superfície `EGL_FIXED_SIZE_ANGLE` a **60 FPS (`16,41–16,73 ms`)** com
    `astc_failures=0` e `shaders failed=0` — em **4K (`3840×2160`)**: `16,46 ms`, `669,9 MB` (+7 MB vs 1080p), fonte
    nítida e 4 texturas provisórias levemente macias só em 1:1.
  - **Defeito localizado em 16:10 / 21:9:** `g96d.cpp:1029` e `g99.cpp:524` usam `kx = SW/569` separado de `ky = SH/320`,
    esticando (~34% em 21:9) ou comprimindo (~10% em 16:10) cantoneiras/pergaminho; o HUD do Modo Diretor (`g99f_director.cpp`)
    já fica perfeito até em `3440×1440`.
  - **`Alt+Enter` atual (`platform.cpp:1230`):** apenas estica a superfície de abertura (`1280×720`) sem subir para a
    resolução nativa do monitor.
- **Plano proposto (menor risco primeiro):** **G10.4a** corrigir proporção de `g96d`/`g99` (escala uniforme `k=ky`),
  **G10.4b** `window_size = native` por padrão + `Alt+Enter` nativo, **G10.4c** seletor de resolução e modo de tela na
  aba `GRAPHICS` (aplicando no reinício).
- Hashes conferidos antes/depois: `kroma-studio` **28/28 OK**, protegidos **126/128 OK**. Sem commit, push ou upload.
  Aguarda decisão do usuário.

## 2026-12-12 — G10.4a (Escala Uniforme das Janelas Opções e `PC CONTROLS`, `-DG104A`) entregue para teste físico

- **Base:** `build/g103b.exe` (`592c2a81…c481`). **Build entregue:** **`build/g104a.exe`** (`ca1f5063…934a`, `-DG104A`
  em `src/g99.cpp`, `src/g96d.cpp` e `build.sh`).
- **Implementação:** escala uniforme `uk = min(SW/569, SH/320)` com centralização horizontal (e identidade exata em
  16:9 quando `|SW/SH - 569/320| < 0,01`), fundo de couro + 4 cantoneiras `40×40` cobrindo toda a tela (`SW × SH`) e
  mesma árvore de cena `DisplayObject` para desenho e hit-test.
- **Validação automatizada (`--audio-null`, cópias isoladas, sem rede/Google Play):**
  - **Identidade 16:9:** 6/6 capturas (`1280×720`, `1920×1080`, `3840×2160` — Opções + `PC CONTROLS`) **idênticas
    bit-a-bit por SHA-256** às da `g103b.exe`.
  - **16:10 (`1280×800`, `1920×1200`) e 21:9 (`2560×1080`, `3440×1440`):** proporção do pergaminho em Opções
    (`469×216` / `521×240`, diff `<= 0,02%`) e `PC CONTROLS` (`408×205` / `453×228`, diff `<= 0,17%`) dentro de `< 1%`
    da referência 16:9; 4 abas + rolagem de `PC CONTROLS` + clique no slider `MUSIC VOLUME` (`100% → 12%`) validados.
  - Redimensionamento ao vivo (`winsize 1024×640 → 1600×900 → 1280×720`) + batalha/Modo Diretor: `exit 0`,
    `FREE 16,42 ms / LOCKED 16,67 ms` (`-0,04 / 0,00 ms` vs `g103b`).
  - Não testado: DPI 125%/150%/200%, 32:9, 4:3 e teste físico (usuário em acesso remoto).
- Hashes conferidos: `kroma-studio` **28/28 OK**, protegidos **126/128 OK**. Relatório `G10_4A_UNIFORM_UI_SCALE.md`;
  diff `logs/g10/g10_4a/G10_4A.diff`. Sem commit, push ou upload. Aguarda teste físico; G10.4b não iniciada.

## 2026-12-12 — G10.4b (Janela Adequada ao Monitor, Persistência `[window]` e `Alt+Enter` Nativo, `-DG104B`) entregue para teste físico

- **Base:** `build/g104a.exe` (`ca1f5063…934a`). **Build entregue:** **`build/g104b.exe`** (`9a4af39a…6e5e`, `-DG104B`
  em `src/platform.cpp`, `src/loader.cpp` e `build.sh`).
- **Implementação:** padrão adequado ao monitor (`1600×900` centrado em `(152, 50)` num monitor `1920×1080`),
  persistência `[window]` (`width`/`height`/`x`/`y`/`mode`) em `startup.ini` com validação de monitor e prioridade de
  `--size` sem sobrescrever `startup.ini`, e `Alt+Enter` recriando apenas a `EGLSurface` (`EGL_FIXED_SIZE_ANGLE`) na
  resolução nativa do monitor (`MonitorFromWindow`, sem `ChangeDisplaySettings`), preservando 100% do `EGLContext` e
  chamando `Graphics::queueScreenResize(tw, th)` (`0xe88580`) mantendo a razão de `RESOLUTION` ativa.
- **Critérios A1–A9 (automáticos, cópias isoladas, `--audio-null`, sem rede/Google Play):** todos **PASS**:
  - `T104b_default` (`1600×900`), `T104b_persist1/2` (`1280×720` em `120,80`), `T104b_invalid`, `T104b_offmon`,
    `T104b_cli` (`--size 1366×768`, `CLI_INI_UNCHANGED=True`);
  - `T104b_altenter`: 3 ciclos completos `1600×900 ↔ 1920×1080` nativo (`EGLContext preserved`), Opções + slider
    `MUSIC VOLUME` (`100%→14%`) + `PC CONTROLS` durante a troca, batalha + Modo Diretor em `1920×1080` a `16,43 / 16,73 ms`;
  - `T104b_stress5m`: 5 min (`16.245` quadros), 10 trocas `Alt+Enter` (`recreates=10`), sem vazamento de memória/EGL.
- **Critérios B10–B12:** pendentes de teste físico (usuário em acesso remoto).
- Hashes conferidos: `kroma-studio` **28/28 OK**, protegidos **126/128 OK**. Relatório `G10_4B_NATIVE_WINDOW.md`;
  diff `logs/g10/g10_4b/G10_4B.diff`. Sem commit, push ou upload. Aguarda teste físico; G10.4c não iniciada.

## 2026-12-12 — G10.4c (Seletor de Resolução e Modo de Tela na Aba `GRAPHICS` + Modal 10 s, `-DG104C`) entregue para teste físico

- **Base:** `build/g104b.exe` (`9a4af39a…6e5e`). **Build entregue:** **`build/g104c.exe`** (`86e2194f…6d95`, `-DG104C`
  em `src/platform.cpp`, `src/g99.cpp`, `src/g96d.cpp` e `build.sh`).
- **Parte 0 (varredura prévia com `g104b.exe` em 16:9 `1920×1080`, 16:10 `1920×1200` e 21:9 `3440×1440`):** Hub, War
  Shop, Detalhe de Carta, Mapa Estratégico, Opções/`PC CONTROLS` e Batalha+Modo Diretor **OK** nas 3 proporções (zero
  bloqueadores para a G10.4c).
- **Implementação (`-DG104C`):** 3 linhas nativas (`GameOptionsList::addButtonOption`, zero assets novos) no topo da
  aba `GRAPHICS`: **`DISPLAY MODE`** (`WINDOWED`/`BORDERLESS`), **`WINDOW SIZE`** (lista filtrada de
  `EnumDisplaySettingsW` + 16:9 comuns + nativa do monitor marcada com `*`, ex.: `1920X1080*`) e **`APPLY DISPLAY`**
  (`CURRENT`/`APPLY`), com aplicação imediata preservando o `EGLContext` + modal centralizado Kroma Studio
  **`KEEP DISPLAY SETTINGS?`** (contagem de 10 s, `KEEP`/`Enter` grava `[window]`, `REVERT`/`Esc` ou timeout reverte
  para tamanho/posição/modo anteriores) e sincronismo ao vivo com `Alt+Enter`.
- **Critérios A1–A10 (automáticos, cópias isoladas, `--audio-null`, sem rede/Google Play):** todos **PASS**:
  - Identidade `GAME` tab SHA-256 em `1280×720` (`3C2AE7FF3A6C`) e `1920×1080` (`C67E525894B1`) **0 pixels diferentes**;
    `GRAPHICS` proporcional em 16:9, 16:10 e 21:9;
  - `T104c_final`: auto-reversão exata em 10,0 s (`1600×900` → `1760×990` → revertido `1600×900`), 4 tamanhos + 3 ciclos
    janela ↔ sem bordas + sincronismo `Alt+Enter` + clique direto em `KEEP` gravando `[window]` + `T104c_reopen_final`
    restaurando exato + fallback `T104c_invalid`/`T104c_offmon`;
  - `T104c_battle_g4`: `RESOLUTION=LOW` + `LIGHTING=HIGH` + troca para `BORDERLESS` sem bug G4; batalha + Modo Diretor a
    **`16,45 / 16,67 ms`** (`+0,02 / -0,06 ms` vs `g104b`);
  - `T104c_stress5m`: 5 min (`17.557` quadros), **15 trocas pelo menu** (`recreates=15`, `EGLContext preserved`),
    `WS 397,4 → 332,9 MB`, `Handles 335 → 329`, `players 44/42`, `underruns=0`, zero vazamento.
- **Critérios B11–B13:** pendentes de teste físico (usuário em acesso remoto).
- Hashes conferidos: `kroma-studio` **28/28 OK**, protegidos **126/128 OK**. Relatório `G10_4C_DISPLAY_OPTIONS.md`;
  diff `logs/g10/g10_4c/G10_4C.diff`. Sem commit, push ou upload. Aguarda teste físico; próxima etapa não iniciada.

## 2026-12-12 — Expansão futura "Heróis novos (aparência)" (Parte A) e G11.0 Estudo do Modo Tático (Parte B, somente leitura)

- **Parte A (Roadmap — fora do escopo atual, pós-G13, sem prazo/prioridade):** registrado item **"Futuro — Heróis novos
  (aparência)"** (*ideia futura, a validar*) em `ROADMAP.md`/`ROADMAP.txt`: reutilizar esqueleto/animações/hit box
  mudando só aparência (`I`: família `noble5a..9a`/`nobleTesla` com `ngao`/`s`; `ND`: se malha e esqueleto são
  compartilhados; níveis: (1) troca de textura ASTC baixa–média, (2) modelo FMB2 mesmo esqueleto média–alta, (3)
  esqueleto/hit box novos fora do escopo; API G8 atual não troca modelo/textura; primeiro passo = estudo de leitura).
- **Parte B (G11.0 — Estudo do Modo Tático, somente leitura):** entregue em `loader-spike/G11_0_TACTICAL_MODE_STUDY.md`
  (base `build/g104c.exe` `86e2194f…6d95`, nenhum código alterado, nenhuma build nova).
  - **Confirmado (`C`) em `liborigingame.so` e observação passiva (`1920×1080` e `3440×1440`, `exit 0`, `--audio-null`):**
    - `Controls::onCommand` (`0xefe6d0`) inverte `env+0xa98`, ativa `FocusManager::activateMouseMode` e pausa ativa via
      `GamePauseWindow::pause()` (`onCommandPause` `0xeff770` alterna dentro do modo tático).
    - Seleção multi-esquadrão **já existe nativamente** em `SquadCommandLabel::selectedLabels` (`0x1832758`, `std::list`),
      manipulada por `setSelected`/`onToggle` (`0xf8ade0`/`0xf8a500`) e `Squad::activeSquads` (`0x18322d0`).
    - Ordens no mapa passam por `Environment::onInput` (`0xf53d30`) → `SquadCommandLabel::inputTap` (`0xf8b040`) →
      `GameAction::queueAction` (`0x113f040`); botões nativos chamam `Controls::onCommandHoldGround/Retreat/Follow/Defend/Entrench/Untarget/ClearWayPoints/Weapon`.
    - Câmera tática usa campos diretos em `Environment`: pan `env+0xaa4..0xaac`, zoom `env+0x9fc`, pitch `env+0xa00`,
      `scrollToPosition` (`0xf8b7d0`). Modo Diretor (`F8`) já é bloqueado quando `tac=1` (`C`).
    - UI tática nativa é 100% responsiva em `1920×1080` e `3440×1440`. Caixa de seleção (marquee) e grupos de controle
      não existem no motor (`C`).
  - **Recomendação:** Opção **C (híbrida)** — câmera em `env+0xaa4/0xaac` + `env+0x9fc`, botões/pausa via
    `Controls::onCommand*`, botão direito via `SquadCommandLabel::inputTap`, caixa/grupos via `setSelected`/`selectedLabels`/`scrollToPosition`.
  - **Plano proposto (a validar):** `G11.1` (câmera WASD/roda + pausa `Space`/velocidade/ciclo), `G11.2` (botão direito
    + atalhos de ordens), `G11.3` (caixa de seleção + grupos `Ctrl+1..5`), `G11.4` (opcional: remapeamento em `PC CONTROLS`).
- Hashes conferidos: `kroma-studio` **28/28 OK**, protegidos **126/128 OK**. Sem commit, push ou upload. Aguarda decisão
  do usuário; nenhum código proposto.
- **Adendo documental (2026-12-12):** anexada em `ROADMAP.md`/`ROADMAP.txt` (pós-G13, fora do escopo atual) a
  subseção **"Pipeline teórica de arte 3D — Heróis novos (a validar)"** (explicitamente **TEÓRICA**, não validada no
  código nem no Noble Inspector, com etapas `I`, papel do Inspector `I`/`ND`, ordem de construção Passos 1–5 e lacunas
  `ND`). Nenhum código, build ou execução.
- **Correção do Roadmap + abertura da G11.1 (2026-12-12):** atualizado `ROADMAP.md`/`ROADMAP.txt` (tabela G10 para
  estado real, removida nota obsoleta da G10.4a, criada tabela **"Pendências de teste físico"** para
  G10.3a/b/G10.4a/b/c/G11.1, G10.5 mantida como numeração não definida, e G11.1 marcada como iniciada referenciando
  `G11_0_TACTICAL_MODE_STUDY.md`).

## 2026-12-12 — G11.1: Câmera Tática PC e Atalhos Essenciais (`-DG111`)

- **Base:** `build/g104c.exe` (`86e2194f…6d95`) + `G11_0_TACTICAL_MODE_STUDY.md`.
- **Build entregue:** `build/g111.exe` — SHA-256: `3b0c5de0e197c0139f0db8f0047f1a37dfd273b5c6e7da04ac7b55af1327abde`
  (atualizada após feedback do teste físico: adicionada deduplicação de SFX idênticos `< 75 ms` em
  `src/audio_opensl.cpp` contra empilhamento de recompensas no Hub e guarda de visibilidade + rótulo de tecla PC
  ampliado em `2.2×` centralizado nas QTEs de sabre `Controls+0xb28`/`+0xb40` em `src/g93f.cpp`; protótipo
  `DEBUG_ARENA` abandonado e removido por decisão do usuário).
- **Arquivos tocados:** novo `src/g111_tactical.cpp`, além de `#ifdef G111` em `src/platform.cpp`, `src/loader.cpp` e
  alvo `OUT=g111` em `build.sh`.
- **Descoberta técnica (`C`) do zoom tático:** `env+0x9fc` é apenas a distância de transição herói→tático (`90 -> 4000`)
  e não altera `cam.y`; o campo real de altitude/zoom tático é **`env+0xaa8` (`panY`)**, somado diretamente a `cam.y` em
  `Environment::syncView` (`0xf52eb7`). O zoom pela roda ajusta `env+0xaa8` em `[-1500.0 .. +1200.0]` (`cam.y`
  `~835..3535`) deixando `env+0x9fc` intocado, e `syncView` (`vtable+0xa28`) atualiza a câmera mesmo com pausa ativa
  (`GameObjects::paused == 1`).
- **Teclas fixas (remapeamento fica para G11.4):** `W/A/S/D` (pan suave proporcional à altitude), roda do mouse (zoom),
  `Space` (`Controls::onCommandPause` `0xeff770`), `Z` (`Controls::onGameSpeed` `0xefdd80`, `1x/2x/4x`), `,` / `.`
  (`SquadCommandLabel::selectPreviousSquad`/`selectNextSquad` `0xf8b520`/`0xf8b920`). Só atuam com `tac=1`, modo PC,
  Modo Diretor OFF e sem Opções/`PC CONTROLS`/modal abertos.
- **Critérios automáticos A1–A9 PASS** (cópias isoladas, `--audio-null`, sem rede/Google Play, sem foco):
  - `T111_1920x1080` (`exit 0`, `astc_failures=0`, `shaders failed=0`, `unimplemented: (none)`): pan e zoom validados
    pausado (`cam.y 2334.9 → 834.9`, relógio `02:05` congelado) e despausado (`cam.y → 2994.9`, relógio `02:02`),
    `Space` (`1→0→1`), `Z` (`1x→2x→4x→1x`), `,`/`.` (`NEXT`/`PREV`), bloqueio em `F8` e `Esc`, batalha `16,49 / 16,67 ms`.
  - `T111_3440x1440` (`exit 0`): pan + zoom (`cam.y 2369.7 → 929.9`, pausado) e atalhos validados em 21:9.
  - `T111_stress5m` (`13.971` quadros, `underruns=0`): 3 min contínuos de uso G11.1 com **`0,0 MB` de crescimento**
    (`WS 857,8 MB`, `Priv 2179,4 MB`, `Handles 331–335`). Nos 25–38 ciclos rápidos de `TAB`, crescimento de ~124–200 MB/toggle
    comprovado no controle `g104c.exe` (sem `-DG111`) como vazamento pré-existente de `Controls::onCommand` no motor nativo.
- **Aceite do usuário (2026-12-12):** usuário aprovou **`build/g111.exe`** (`3b0c5de0…abde`), encerrando o teste físico de **G10.3a/b** (áudio + deduplicação de SFX empilhados) e **G11.1** (câmera tática PC, atalhos essenciais e QTEs de sabre com teclas `2.2×`). Hashes conferidos: `kroma-studio` **28/28 OK**, protegidos **126/128 OK** (`data.fm` intocado). Relatório `G11_1_TACTICAL_CAMERA.md`; diff `logs/g11/g11_1/G11_1.diff`. Sem commit, push ou upload.

## 2026-12-12 — G11.1b: Estudo de Memória no Modo Tático e Desempenho com Muitas Unidades (somente medição)

- **Relatório:** `loader-spike/G11_1B_TACTICAL_MEMORY_STUDY.md`. Nenhum código alterado, nenhuma build nova (`build/g111.exe` `73871e12…` vs `build/g104c.exe` `86e2194f…`).
- **Achados `C` (memória em `1920×1080`, `N ≈ 38` unidades / `10` esquadrões, cópia isolada, `--audio-null`):**
  - Crescimento é **estritamente por troca de modo tático** (tanto `TAB` quanto botão `COMMAND` da UI): `g111` `+207,4 MB WS / +195,5 MB Priv` por troca (`M1`), `g104c` `+197,3 MB WS / +185,3 MB Priv` (`M2`), `LIGHTING=LOW` (`device_memory=zero`, sem deferred/depth-copy) **`+118,3 MB WS / +112,5 MB Priv`** (`M5`, ~43% menor), `RES/SHADOWS/DETAIL=LOW` (`device_memory=real`) `+212,2 MB/troca` (`M6`).
  - **Não cresce por tempo parado no modo tático** (`M3`: `+0,5 MB` em 20 s pausado), **não libera ao sair do modo tático** (`2706 MB` retidos por 16 s em `M1`), e **descarta** G11.1, ASTC (`2648` constante), handles (`+1..+3`), surface recreate (`0`) e cópia de profundidade como causa raiz. Causa provável (`I`): retenção de alocações no motor `liborigingame.so` (`Controls::onCommand`) e/ou objetos GL/ANGLE.
- **Achados `C`/`ND` (desempenho):** em `N ≈ 38`, `g111` mantém **60 FPS** (Herói `16,27 ms / p95 19,40 ms`; Tático pausado `16,70 / 19,50 ms`; Tático rodando `16,66 / 23,40 ms`; `LIGHTING=LOW` `16,40 / 16,90 ms`). Variação para `N = 100 / 300`, ponto de queda `< 60 / < 30 FPS`, gargalo CPU vs GPU e liberação pós-`RETREAT` após 10 trocas permanecem `ND` (sem spawn na build).
- **Item separado registrado no Roadmap:** **Desempenho com muitas unidades** (a decidir pelo usuário se vira etapa).
- Hashes conferidos antes/depois: `kroma-studio` **28/28 OK**, protegidos **126/128 OK**. Sem commit, push ou upload. Aguarda decisão do usuário.

## 2026-12-13 — G11.1c: Diagnóstico do Vazamento de Memória por Troca de Modo Tático (Fase 1 + Proposta Fase 2, sem implementar)

- **Relatório:** `loader-spike/G11_1C_TACTICAL_LEAK_DIAG.md`.
- **Build de diagnóstico (nova, exclusiva sob `-DG111C_DIAG`):** `build/g111c_diag.exe` (`807ebcff2f3f814923277e4c978de9e4c903c8e4d7c6affd9aa4b9bfda0f7344`). Builds existentes intocadas (`g104c.exe` `86e2194f…6d95`; `g111.exe` em disco `8aedec81…2063` [aprovada de comportamento `3b0c5de0…`, versão portátil anterior `73871e12…`]).
- **Causa raiz confirmada (`C` — 100% bug original do motor `liborigingame.so` `51ab41be…`):**
  - `Tex` net = `0`, `FBO` net = `0`, `RB` net = `0` em todas as trocas após a 1ª entrada (zero vazamento de texturas, FBOs ou renderbuffers; carregador/shims/ASTC/depth-copy inocentes).
  - `Controls::onCommand` (`0xefe6d0`, em `0xefe785`) chama `Game3DEnvironment::clearGroundProps(false)` (`0x10bcb90`, slot vtable `Environment+0xb08` = `0x15c1528`). No ramo `false`, o motor reseta a grade de `GroundPropData` mas chama **`DisplayObject::setCullMode(1, true)`** (`0x10bcc35`, `1` = visível!) em vez de `2` (culled). Na saída do modo tático (`TAC_OFF`), `updateGroundProps()` → `getAvailableGroundPropFor()` (`0x10bc9c2`) só reutiliza modelos com `model->0x1cf == 2`; como todos ficaram em `1`, cria **~410–442 novos `Model`s de ground props** (`Environment::getGroundProp` `0x0f594ab`) em cima dos antigos a cada ciclo (`+4,4 MB/troca` no heap em LOW; `+5,4 MB/troca` em HIGH).
  - Como os modelos vazados seguem visíveis (`cullMode == 1`), o batcher dinâmico (`OgBuffer_Gl3::startWrite` `0xe91ace` / `OgIndexBuffer_Gl30::startWrite` `0xe9d775`) acumula todos eles num VBO que cresce `+3,2 MB/troca` (LOW → `14,96 MB` em 5 trocas) e `+5,5 MB/troca` (HIGH → `55,61 MB` + `9,47 MB` IBO em 10 trocas), amplificado em staging/GPU no ANGLE/D3D11 entre passes de sombra e deferred (`+118 MB/troca` em LOW vs `+207 MB/troca` em HIGH).
  - Abrir/fechar Opções **não libera** (`C`: `2834,5 → 2809,0 MB` em `D3`). Queda pós-`RETREAT` ao mapa após 5–10 trocas permanece `ND` em execução (clique no `YES` nativo não confirmou em 1920×1080).
- **Fase 2 (proposta, SEM implementar):** avaliadas opções (a) `clearGroundProps(true)`, (b) liberar no carregador (descartada), (c) corrigir `setCullMode(2, true)` no gancho de `Environment+0xb08` (`0x15c1528`) ativando o pool nativo de reaproveitamento, e (d) no-op em `clearGroundProps`. Recomendada **(c)** (com fallback para **(a)**), sob `-DG111D` em build própria, com plano de teste de 50 trocas e plano de reversão.
- Hashes conferidos antes/depois: `kroma-studio` **28/28 OK**, perfil real (`data.fm`, `controls.ini`, `startup.ini`) e builds existentes intocados. Sem commit, push ou upload. **Aguardando decisão do usuário.**

## 2026-12-13 — G11.1d: Correção do Vazamento de Ground Props — Opção (a) (`clearGroundProps(true)`) Entregue

- **Build nova (`-DG111D`, Opção a):** `build/g111d.exe` (`088fcbf21a09a12cd0b7bd27b8f641638a84ccd9d39cf29443845d7553c9be84`). *(Tentativa inicial com Opção c `77a62f37…` acionou Regra F com `+68..90 MB/troca` e foi substituída sob autorização do usuário.)* Builds existentes (`g104c.exe`, `g111.exe` `8aedec81…`, `E:\noble_portable\Noblemen1896.exe`, `g111c_diag.exe`) e perfil real intocados. Relatório: `loader-spike/G11_1D_GROUNDPROPS_FIX.md`.
- **Implementação (`C`):** patch de 1 byte em `0x10bcc35` **removido por redundância**; gancho em memória nos 4 slots vtable de `Game3DEnvironment::clearGroundProps(bool)` (`0x15c1528`, `0x16483b0`, `0x1692c58`, `0x16c1498`, gated no SHA-256 `51ab41be…`) forçando `destroy = true`.
- **Validação em 50 trocas (`1920×1080`, cópia isolada, `--audio-null`, sem crash):**
  - `LIGHTING=HIGH` (`50/50` trocas): `WS` estabilizou plano em **`775,1 MB`** (`+0,85 MB/troca` de #10→#50; **`0,0 MB/troca`** de #35→#50, vs `+207,4 MB/troca` na `g111`); `gp_models = 0` em todas as entradas e `402–428` constante em todas as 50 saídas; `max_vbo` estável (`7,84 → 0,36 MB`); `clear_ms = 0,48–1,22 ms`; pior quadro na saída `80,90 ms`.
  - `LIGHTING=LOW` (`50/50` trocas): `WS` plano em **`541,6 MB`** (`0,0 MB/troca` de #35→#50, vs `+118,3 MB/troca` na `g111`); `gp_models = 0` / `287–312`; `clear_ms = 0,45–0,72 ms`; pior quadro na saída `63,58 ms`.
  - Visual (`C`): capturas antes/tático/após 1/após 50 trocas confirmam vegetação 100% íntegra e sem piscar (comparada à `g111`).
  - Regressão G11.1 (`C`): `WASD`, zoom roda, `Space`, `Z`, `,`/`.`, **60,5 FPS**, `astc_failures=0`, `shaders failed=0`, `unimplemented: (none)` OK. Rotação MMB e confirmação de `RETREAT` até o mapa ficam para teste físico.
- `kroma-studio` **28/28 OK**; sem commit, push ou upload.
- **Ajustes pós-teste físico aprovados pelo usuário em 2026-12-13 (`build/g111d.exe` final `2a4ec9c71a09cbb4f0ae027cae701da417191186da1369df9e3550d2742b2b2f`):**
  1. Corrigido o bug de giro contínuo da câmera ao segurar MMB no modo tático (`Environment::syncView` não zera `cam+0x63c/0x640` quando pausado; `src/g111_tactical.cpp` passou a calcular sempre a partir do ângulo base fixo).
  2. Adicionada inclinação vertical (`pitch` `12°..80°`) junto com a rotação horizontal (`yaw`) em órbita esférica ao segurar MMB no modo tático (`src/g111_tactical.cpp`).
  3. Adicionado atalho para esconder/mostrar o HUD de batalha (modo tático e 3ª pessoa) usando a mesma ação `director_hud` do Modo Diretor (padrão `H`), suspendendo automaticamente em Opções/`PC CONTROLS` e restaurando ao sair da batalha (`src/g111_tactical.cpp`, `src/g99f_director.cpp`, `src/platform.cpp`).
  4. Mira imediata ao apertar `MOUSE2` (`-DG111D` em `src/loader.cpp`): chama `Controls::onAim` diretamente quando `aiming == 0`, contornando o bloqueio de `Controls::onAimPress` (`0xefd670`) enquanto andando/correndo (`CWModel::toggleAim` já desliga a corrida).
  5. **G11.1d e G10.4a/b/c marcadas como concluídas/aprovadas pelo usuário em 2026-12-13** (`g111.exe` `8aedec81…` e `E:\noble_portable\Noblemen1896.exe` intocadas; zero pendências de teste físico em aberto no `ROADMAP.md`).

## 2026-12-13 — G12.0: Levantamento da Campanha e dos Saves (somente leitura e medição)

- **Base:** `build/g111d.exe` (`2a4ec9c7…b2f`). Nenhum código alterado, nenhuma build nova. Relatório: `loader-spike/G12_0_CAMPAIGN_SURVEY.md`.
- **Achados principais (`C` em disassembly e testes em cópias isoladas `C1`–`C5`, `--audio-null`, sem rede/Google Play):**
  - **Saves (`data.fm`):** gravado em `<run_dir>/internal/data.fm` via `DataManager::saveData` (`0xb672e0`: `fopen(~data.fm, wb)` → `fopen(data.fm, wb)` truncando direto sem rename atômico → `remove(~data.fm)`). Sem backup persistente após concluir. `C2b_kill` (fechamento forçado) e `C3a`/`C3b` (`data.fm` ausente ou 0 bytes com `~data.fm` válido) recuperaram limpo (`13.196` bytes); **porém `C5_corrupt` (`data.fm` truncado pela metade sem `~data.fm`) provou perda total e silenciosa**: o jogo descartou o perfil e sobrescreveu `data.fm` com perfil virgem (`8.604` bytes) em `t=0,99 s` sem aviso.
  - **Conteúdo e final da campanha (`C`):** **85 mapas de campanha** (corrigido em 2026-12-13; o registro original dizia 28, índices `0..27`, `Player::completedMapDifficulties` `0x1832530`, marco final `cmpl $0x1b` em `0xf20393`/`0xf209ee`/`0xf20a37` entregando pacote `0x2ea3`), **4 níveis de dificuldade** (`0..3`), `Skirmish` (`-1`), `Survival` (`-2`) e `War Journal` (`0x103e610`). **Alcançável 100% offline**: `Achievement::initAchievements()` (`0xf8ebb0`) é no-op, Google Play/Firebase/anúncios não bloqueiam (G9.4a/b já trata vídeos).
  - **Pontos de atenção no PC (`C`):** mapa estratégico (`WorldMapEnvironment::onInput` `0x107bc00`) usa pinch de 2 dedos (`cmpl $0x2, %ecx`) sem zoom por roda nem pan `WASD`; timers F2P em tempo real (`getCampaignWaitTimeRemaining`, `revive`, `techPointTimeStart`) e itens IAP mortos seguem presentes.
- **Subetapas propostas (aguardando decisão):** **G12.1** (blindagem de saves: escrita atômica + 5 backups `.bak` + trava contra reset silencioso), **G12.2** (controles PC no mapa estratégico: roda zoom + `WASD` + atalhos), **G12.3** (opcional: revisão de timers F2P / IAPs offline).
- **Hashes conferidos antes/depois:** protegidos **0 diffs**, `kroma-studio` **28/28 (0 diffs)**, `data.fm` real intocado. Sem commit, push ou upload. **Aguarda decisão do usuário.**

## 2026-12-13 — G12.1: Blindagem de Saves (`data.fm`) Entregue para Teste Físico

- **Base:** `build/g111d.exe` (`2a4ec9c7…b2f`). **Build nova (`-DG121`):** **`build/g121.exe`** (`ab82acfb8c6c318e7575c3895de9647816c2734ec31f6c5ac07acd139659968f`; builds anteriores intocadas). Relatório: `loader-spike/G12_1_SAVE_HARDENING.md`.
- **Implementação (`src/g121_saves.cpp` + `#ifdef G121` em `src/shims.cpp`, `src/loader.cpp`, `src/g96d.cpp`, `build.sh`):**
  - Validação estrita do formato real de `data.fm` (Base64 estrito + cabeçalho zlib + `uncompress()` `0xb915c0` de `liborigingame.so` verificando Adler-32 + estrutura `key\0val\0`, zero dependências externas).
  - Mecanismo `~data.fm` nativo mantido; antes de abrir `~data.fm`, se `data.fm` atual validar, rotaciona atomicamente até 5 backups (`data.fm.bak1..bak5`); se inválido, pula rotação (`rotation SKIPPED`).
  - Preflight antes de `DataManager::init`: se `data.fm` estiver ausente/vazio/corrompido sem `~data.fm` válido, restaura automaticamente o `bak1..bak5` mais recente válido (preservando `data.fm.corrupt` se havia bytes); se não houver backup válido, preserva `data.fm.corrupt` e avisa no log.
  - Guarda pré-sobrescrita: recusa abrir `data.fm` em `"wb"` se `~data.fm` estiver ausente ou inválido.
- **Testes em cópias isoladas (`T1`–`T11`, `--audio-null`, sem rede/Google Play):** **11/11 PASS** (`C2b` kill+reopen, `C3a`, `C3b`, `C5` truncado c/ `bak1`, corrupções início/meio/fim, corrupção sem backup preservando `data.fm.corrupt` sem rotacionar, pasta somente leitura sem travar/alterar, remoção simulada de `~data.fm` recusando sobrescrita, e estresse de 50 gravações seguidas = exatamente 5 backups `65.700 B`, `avg_rot=11,37 ms`, `max_rot=14,75 ms`, `27,30 ms/save`).
- **Hashes conferidos antes/depois:** protegidos **0 diffs**, `kroma-studio` **28/28 (0 diffs)**, perfil real intocado. Sem commit, push ou upload. **G12.1 aprovada no teste físico pelo usuário em 2026-12-13.**

## 2026-12-13 — Encerramento de G10 e G11 e descarte de subetapas (decisão do usuário)

- **G10 encerrada pelo usuário em 2026-12-13:** **G10.3c, G10.6 e G10.7 DESCARTADAS** (não propor novamente).
- **G11 encerrada pelo usuário em 2026-12-13:** **G11.2, G11.3 e G11.4 DESCARTADAS** (não propor novamente).
- Removidos dos itens futuros em `ROADMAP.md`/`ROADMAP.txt`: "crescimento de memória por troca de modo tático" (já corrigido na G11.1d) e "botão de mudo no Modo Diretor (depois da G10.3b)" (dependia da G10.3c descartada).
- **G12.2, G12.3 e G13** permanecem como propostas aguardando decisão. Somente documentação; sem código, build, commit, push ou upload.

## 2026-12-13 — G12.2: Enter encerra o turno no mapa estratégico (entregue para teste físico, sem aceite)

- Etapa iniciada pelo Gemini e concluída pelo Claude. Relatório: `loader-spike/G12_2_END_TURN_KEY.md`.
- **Build: `build/g122b.exe`** (`af9fb9c935862d52ba59fd2938426040df532ca4bc0cd54aa80a7f248459a451`). `build/g122.exe` (`432ae74c…24d5`) preservada e reprovada: o Enter nunca disparava (`C`).
- Cinco correções, cada uma ligada a uma das 7 condições: guarda de turno; tecla no rótulo da fase de ataque (id 1687); bloqueio com painéis (loja, Quartel); bloqueio com carta aberta; `[strategic]` mantido no APPLY do `PC CONTROLS`.
- Testes em cópias isoladas: condições 1 a 6 atendidas, com as ressalvas abaixo; janela de vitória (`I`) e dica de tutorial (`ND`) não exercitadas.
- Diferenças entre a condição escrita e o jogo (`C`): não há 2º Enter, o turno acaba sozinho depois da batalha; roda, `WASD` e Esc no mapa nunca existiram (iguais na `g121.exe`); português inalcançável nas builds atuais.
- **Decisões pedidas:** (1) manter ou tirar `[ENTER]` de "Enemy Turn"; (2) fazer ou não zoom, `WASD` e Esc no mapa.
- Protegidos 6/6, `kroma-studio` 28/28 e 141 arquivos (executáveis e perfil) iguais. Sem commit, push ou upload. G12.3 e G13 não iniciadas.

## 2026-12-13 — G12.2c: WASD e Esc no mapa estratégico — Fase 1 concluída, parada para autorização

- Relatório: `loader-spike/G12_2C_STRATEGIC_WASD_ESC.md`. Só leitura; nenhum fonte alterado, nenhuma build.
- **Correção de registro:** "Esc abre Opções no Hub, mapa e batalha" (G9.8) só foi demonstrado em batalha. No Hub e no mapa o Esc não faz nada (`C`).
- Pan: `WorldMapEnvironment::scroll` já aplica os limites do mapa e pode ser chamada direto.
- Pendente: autorizar `0x10813f0`, `0xfde030` e o campo `WorldMapEnvironment+0x81c`; decidir se o Esc passa a abrir Opções também no Hub.

## 2026-12-13 — G12.2c: WASD e Esc no mapa estratégico (entregue para teste físico, sem aceite)

- Endereços autorizados pelo usuário: `WorldMapEnvironment::scroll` `0x10813f0`, `TopMenuBar::onClose` `0xfde030`, `WorldMapEnvironment+0x81c` (leitura). Esc no Hub incluído.
- **Build: `build/g122c.exe`** (`105ac661a8a69c51a3fbedb500d49c54bf0ad67305f28053dd0b4007fdce0263`). Relatório: `loader-spike/G12_2C_STRATEGIC_WASD_ESC.md`.
- **Pan só no turno do jogador** (condição 3): no turno do inimigo o jogo recentraliza a vista, com saltos de até 386 unidades por quadro.
- Limites do mapa iguais nas 4 resoluções.
- **Esc:** antes não fechava loja, Quartel, carta nem TO BATTLE! (medido na `g122b`). Agora fecha loja e Quartel. Em TO BATTLE! fica inerte, porque fechar iniciaria a batalha. Carta aberta: inerte, decisão pendente.
- Não testados: janela de vitória, dica de tutorial sobre o mapa, teclado físico.
- 142 arquivos, protegidos 6/6 e `kroma-studio` 28/28 iguais. Sem commit, push ou upload. G12.3 e G13 não iniciadas.

## 2026-12-13 — G10.4d: opção de teste `--monitor N` (entregue para teste físico, sem aceite)

- **Uso interno**, pedido do usuário para ter o jogo num monitor e trabalhar no outro. Fora de qualquer build de distribuição: compilar sem `-DG104D_DEV`.
- **Build: `build/g104d.exe`** (`77bf5c0c0bd07d61f419840ea4d4be05d6978de6023cdac4a56a6bc96b66c7a4`), base `g122c.exe`. Relatório: `loader-spike/G10_4D_MONITOR_SELECT.md`.
- 1 = monitor principal. Vale só na execução; `[window]` do `startup.ini` não é gravado nem com KEEP. Tamanho e modo salvos são respeitados (`borderless` abre em tela cheia no monitor escolhido). Monitor inexistente: principal, com aviso.
- Sem a opção, comportamento idêntico à base. Testado nos dois monitores reais com entrada por roteiro; DPI diferente e mouse físico não testados.
- Fora do escopo, por decisão do usuário: linha MONITOR na aba GRAPHICS, persistência e arrastar entre monitores.

## 2026-12-13 — G14.1: `patch.obb` virtual, manifesto v2 e mods sem DLL (entregue para teste físico, sem aceite)

- **Decisões do usuário:** (1) mods só de arte, som e shader usam o perfil normal; com DLL ou tabelas, `run/data-mods/`. (2) Shaders só como diferença, com SHA-256 do original; nada do jogo é distribuído. (3) ROADMAP corrigido: os modelos não têm esqueleto nem pesos; o plano de herói novo precisa ser refeito e não será iniciado agora.
- **Build: `build/g141.exe`** (`d3c839760ae7e7022d80fd7af894cec9db90ffde3cc2ec974f9a2247bf4740e2`), base `g122c` + `--monitor N` interno. Relatório: `loader-spike/G14_1_VIRTUAL_PATCH.md`; guia: `loader-spike/docs/MODDING.md` §11.
- Nenhum endereço novo do jogo. Regra de conflito: vence o último na ordem de carga.
- Recusados nesta versão: textos, fontes, cenas, shaders inteiros e tipos `text`/`tables`/`conversion`.
- **Regra dos testes:** todos no monitor 2; builds sem `--monitor` (anteriores à `g104d`) não são mais abertas em teste sintético.

## 2026-12-13 — G15.0: estudo da build especial de trailer (só leitura, aguarda decisão)

- Pedido do usuário: perfil desbloqueado e batalha customizada no lugar do Skirmish, só numa build separada (`-DG15_TRAILER`), nunca na versão final. Nada implementado, nenhum perfil editado.
- Relatório: `loader-spike/G15_0_TRAILER_BUILD_STUDY.md`. Recomendado começar por G15.1 (perfil) e G15.2 (mapa, hora e clima por arquivo).
- Correção à G12.0: a campanha tem 85 mapas, não 28.

## 2026-12-13 — G15.1 e G15.2: perfil e cena do trailer (entregues para teste físico, sem aceite)

- **G15.1:** `tools/make_trailer_profile.py` só escreve em `profiles/trailer/`. Patente 20, todas as cartas, unidades, classes, skins, 85 mapas e tutoriais; 10 armaduras e 25 oficiais criados pelo gerador do jogo. Níveis de carta e unidade não alterados. `maxGeneratedTechPoints` (campo de compra) não usado.
- **G15.2:** `build/g152.exe` (`125e5e073b7361f2dd19c46066c5ee1f6e06720e708db35816a5b7d9a0e05b22`), `-DG15_TRAILER` sobre a `g104d`. Cena por `profiles/trailer/trailer_battle.ini`; recusa o perfil real. Grama e árvores continuam verdes na neve.
- O usuário mandou parar a matriz de testes: 16 cenas, 7 mapas. Faltam praia, vila, vila_praia, fazenda, pantano e o entardecer.
- G15.3 a G15.6 não iniciadas.

## 2026-12-13 — G15.6: estudo da tela de escolha de cena (só leitura, aguarda decisão)

- Recomendada tela própria no molde de PC CONTROLS, aberta antes do sorteio; START grava só o `trailer_battle.ini` e chama o SKIRMISH original. Relatório `loader-spike/G15_6_SCENE_PICKER_STUDY.md`, desenho em `logs/g15/g15_6/`.
- Pendentes de decisão: aprovar a G15.6a, miniaturas (G15.6b) e item RANDOM.

## 2026-12-13 — G16.0: escudo e teletransporte no PC (só leitura, aguarda decisão)

- Teletransporte = `Controls::onTakeCover`, já na tecla C; só age com o TELEPORTER comprado. Escudo da armadura = `onShield`, botão escondido pela G6.7, sem tecla. Tesla Shield = `onDropShield`, sem tecla.
- Proposta G16.1 no relatório `G16_0_SHIELD_TELEPORT_SURVEY.md` §6; decisões pedidas no §11. Nada implementado.

## 2026-12-13 — G16.1: aprovada e entregue

- Decisão do usuário: X = escudo, G = Tesla Shield; nas builds normal e de trailer, porque são funções do jogo original; poucos testes.
- `build/g161.exe` e `build/g161t.exe`; relatório `G16_1_SHIELD_KEYS.md`. Aguarda teste físico.

## 2026-12-13 — G16.1 aceita; G15.6a autorizada e entregue

- G16.1: aceita pelo usuário ("se funciona então, ok").
- G15.6a: só nomes; RANDOM em cada grupo, sorteado no START e gravado como RANDOM. `build/g156a.exe`, relatório `G15_6A_SCENE_PICKER.md`. Aguarda teste físico. G15.6b, G15.6c, G15.3 a G15.5 não autorizadas.

## 2026-12-14 — Desempenho ruim na batalha: só investigação

- Pedido do usuário: "só investigue". Causa: `engine_code` (`src/g93f.cpp`) consulta a memória com `VirtualQuery` dezenas de vezes por atualização; a G16.1 multiplicou isso com três botões. Prova: 24,6 → 59,6 quadros/s na mesma cena sem as três teclas.
- Correção: os "60 FPS" da G11.1b contavam atualizações, não quadros desenhados. (Corrigido na G15.7: a G9.9k, citada aqui antes, mediu quadros desenhados, só no Modo Diretor.)
- Relatório `G15_PERF_INVESTIGATION.md`. Correção proposta (`g161b`, `g156b`), aguarda autorização. Nenhum código alterado.

## 2026-12-14 — G15.7: cache da procura de teclas do HUD

- Autorizada pelo usuário. Só `src/g93f.cpp` (sob `-DG157`) e dois alvos em `build.sh`. `build/g161b.exe` (normal) e `build/g156b.exe` (trailer).
- Na mesma cena: 24,6 → 59,8 quadros desenhados/s em 1280x720; 21,3 → 59,6 em 1920x1080.
- A nota pedida na G9.9k foi escrita de outra forma: a medição dela era de quadros desenhados, só que no Modo Diretor. Na G11.1b, a correção é a pedida.
- Aguarda teste físico. G15.6b, G15.6c, G15.3 a G15.5, G12.3 e G13 não autorizadas.

## 2026-12-14 — G15.8: estudo da escolha de unidades por lado (somente leitura)

- Ponto de troca: depois do sorteio em `Game::setUpSkirmishBattle`, só na chamada de fora (a função é recursiva).
- O "travamento do Diretor com o herói" era uma frase da G15.0 ("a câmera fixou no herói"); nenhum log mostra travamento.
- FPS por número de soldados: ND (jogo fechado nesta etapa). Pendentes: aprovar a G15.8a, limite de 5 esquadrões por lado, regra da lista inválida.

## 2026-12-14 — G15.8a: tropas de cada lado pelo arquivo

- Decisões do usuário: lista com erro devolve só aquele lado ao sorteio, com aviso; 5 esquadrões por lado, 4/3/3 por classe; heróis, armadura e oficiais sorteados; RANDOM é o padrão.
- Escolhas do agente, a confirmar: no máximo 1 dirigível ou barco por lado e com tropa em terra; barcos só em porto, praia e vila_praia.
- `build/g158a.exe`. Aguarda teste físico. G15.8b, G15.8c, G15.8d, G15.6b, G15.6c, G15.4, G15.5, G12.3 e G13 não autorizadas.

## 2026-12-14 — G15.8b: tela TROOPS

- Página TROOPS na janela da cena, com uma coluna por lado e uma lista única das 50 unidades. A tela só edita o `trailer_battle.ini`; validação pelo código da G15.8a.
- Ação impossível é recusada com o motivo. Lista inválida no arquivo abre em RANDOM e, com START, é substituída. Com a tela aberta, a tela vale mais que o arquivo.
- `build/g158b.exe`. Aguarda teste físico. G15.8c, G15.8d, G15.6b, G15.6c, G15.4, G15.5, G12.3 e G13 não autorizadas.

## 2026-12-14 — G15.9: estudo do cavaleiro controlável (somente leitura)

- Parece viável, risco médio. A troca usa `Environment::setCwChar` com `env+0x7c2` ligado só durante a chamada; sem isso, o jogo apaga o Nobleman.
- O Saber Knight (1011) anda a pé. O corpo a corpo é um duelo automático do jogo. Os 3 colegas seguem o líder sem ordem.
- Proposta: G15.9a (sonda com um cavaleiro já em campo) antes de criar unidades. Decisões pendentes no relatório. Nada implementado.

## 2026-12-14 — G15.9 cancelada; G17.0: estudo da ferramenta de machinima (somente leitura)

- Decisão do usuário: G15.9 (cavaleiro e avião controláveis) cancelada. Não retomar. Sem rewind ou replay de estado do jogo.
- G17.0: suspender só a IA do esquadrão (`Squad::gameUpdate`) e comandar cada soldado pelas funções do jogo. Elenco vem da TROOPS; SCENE e TROOPS não mudam.
- Medido em cópia isolada: com 57 a 63 soldados, IA e caminhos custam ~3 pontos de um núcleo e o desenho 53 a 58. Tirar a IA não permite atores sem limite.
- Proposta: G17.1 (sonda de um ator com reinício) antes do resto. Seis decisões pendentes no relatório. Nada implementado.

## 2026-12-14 — G17.1: sonda de machinima (um ator sem IA e reinício)

- Decisões do usuário: a unidade de comando futura é o esquadrão; elenco completo desde o início, sem reforços; morte é instrução; teto configurável com aviso, sem bloqueio (meta de 80 atirando); roteiro em texto; tela futura no estilo The Sims, com gravação ao vivo.
- `build/g171.exe`. A IA sai só do ator, escondido da lista do esquadrão durante `Squad::gameUpdate`; o reinício recria o soldado por `Squad::addUnit`.
- Escolha do agente, a confirmar: Nobleman invencível durante a cena. Recomendação: proteção `blindado` como padrão.
- Aguarda teste físico. G17.2 em diante, G15.3 a G15.6b, G15.6c, G15.8c, G15.8d, G12.3 e G13 não autorizadas.

## 2026-12-14 — G17.2: vários esquadrões como atores, roteiro em arquivo

- Decisões do usuário: comando por esquadrão; `blindado` como padrão; morte em silêncio; `fora_do_roteiro = ia` como padrão; Nobleman invencível por padrão, desligável; meta de 80 atores, só com aviso.
- `build/g172.exe` `5a298990…`. Empurrão desligado nos atores por `Game3DModel::updatePushBounding`; corpos mantidos pela chave do próprio jogo.
- Escolha do agente, a confirmar: esquadrão morto por tiro tem as ordens puladas e quem espera por ele segue.
- A decidir: restaurar a moral no BACKSPACE; G17.3a (botões) e G17.3b (SAVE e LOAD).
- Aguarda teste físico. G17.3 em diante, G15.3 a G15.6b/c, G15.8c/d, G12.3 e G13 não autorizadas.

## 2026-12-15 — G17.3: botões de machinima sem IA e sondas de criar e atacar

- Decisões do usuário: no modo machinima nenhum lado tem IA; `fora_do_roteiro = parado` como padrão do modo; BACKSPACE devolve a moral do início da cena.
- `build/g173.exe` `b0edfe70…`. Esquadrões sem bloco viram atores implícitos (`a_`/`i_` + tropa + número); tipo sem nome na TROOPS é gravado pelo número.
- Escolhas do agente, a confirmar: a moral é guardada no primeiro F6 da batalha e devolvida em todo F6 e BACKSPACE seguintes; `fim = manual` por padrão (auto com mais de uma repetição); olhar no Diretor só com o botão direito segurado.
- Sondas: criar por `Squad::initUnits` funciona; remoção como `Player::cleanUpSquads`, apagada na atualização seguinte. Tiro real não fere (causa ND); corpo a corpo não se repete. Proposta: ataque encenado.
- Aguarda teste físico. G17.3b, criar e atacar com botões, G17.4 em diante, G15.3 a G15.6b/c, G15.8c/d, G12.3 e G13 não autorizadas; G15.9 cancelada.

## 2026-12-15 — G17.3c: correção dos botões de machinima e estudo da linha do tempo

- Teste físico da g173 reprovou os botões; sem IA em nenhum lado continua valendo.
- `build/g173c.exe` `0a728d6c…`. Causa achada no log do usuário: o Modo Diretor entra pausado; START e RESET tiram a pausa; botão RODAR/PAUSAR.
- Escolhas do agente, a confirmar: marcador acima do soldado mais alto, empilhado para cima quando sobrepõe; F7 barra, marcadores e linhas; F9 imagem limpa que também esconde o painel do Diretor; com ANDAR/CORRER/OLHAR ligado o clique vai ao chão mesmo sobre um marcador; linhas reproduzem a ideia do modo tático (trilha de pontos), não os objetos dele.
- Sonda B3 (`sonda_salto`): avançar a simulação sem desenhar é rápido, mas a passada depende da animação que só avança desenhando; não serve para quem anda.
- Aguarda teste físico. G17.4 e G17.3b só propostas; G17.4 em diante, G15.3 a G15.6b/c, G15.8c/d, G16, G12.3 e G13 não autorizadas; G15.9 cancelada.

## 2026-12-15 — G17.4: marcadores estáveis, seleção tática, H limpa tudo, linha do tempo

- Feedback do teste físico da g173c: marcadores piscavam e saíam do lugar; H não escondia o machinima; pedido de linha do tempo e de usar a seleção do modo tático.
- `build/g174.exe` `a94f45b9…`. Causas confirmadas: câmera do Diretor movida em Layer3D::render depois da projeção; reordenação dos marcadores a cada quadro. Marcadores e linhas passam a ser postos no gancho de Layer2D::render da camada de cima.
- Sistema tático: não usado (só rótulos do jogador, jogo pausado, rótulos na camada de HUD escondida pelo Diretor).
- Escolhas do agente, a confirmar: H esconde tudo e bloqueia os cliques enquanto escondido; F9 = H; F7 só a linha do tempo; o F7 da barra saiu; fila de ícones substituída pela linha do tempo; blocos encadeados com posição estimada até acontecerem; trilhas recolhidas em `#@ trilhas_recolhidas`.
- Aguarda teste físico. G17.4c e G17.3b só propostas; G15.3 a G15.6b/c, G15.8c/d, G16, G12.3 e G13 não autorizadas; G15.9 cancelada.

## 2026-12-15 — G17.5: modo machinima 100% sem IA e navegação livre no tempo

- Feedback do teste físico da g174: o SKIRMISH ainda usava IA (o log mostrou que o START não foi apertado, então não havia atores); UI pouco intuitiva; pedido de linha do tempo como a de vídeo.
- `build/g175.exe` `7af9237e…`. Modo MACHINIMA pela tela SCENE (botão ou tecla M, chave `machinima` no `trailer_battle.ini`): a cena começa sozinha, IA de esquadrão e de soldado bloqueadas para todos, reforços e reservas bloqueados, moral travada por `ret` na memória (byte conferido), sem vitória por aniquilação.
- Escolhas do agente, a confirmar: navegação por gravação da tomada (abordagem b); AO VIVO = RESET e grava de novo; ordem dada na reprodução entra no arquivo no tempo visto e pede regravar; F6 vira RELER no modo; tecla M na tela SCENE (os cliques simulados não pegam nessa tela).
- Defeitos corrigidos na etapa: queda ao gravar (slot 0x8a8 é `Model::getModel`), régua que encolhia na reprodução, botão MACHINIMA embaixo do TROOPS.
- Aguarda teste físico. G17.5b só proposta; G17.3b, G17.4c, G15.3 a G15.6b/c, G15.8c/d, G16, G12.3 e G13 não autorizadas; G15.9 cancelada.
