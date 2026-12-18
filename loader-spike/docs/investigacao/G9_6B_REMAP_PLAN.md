# G9.6b — Tela de remapeamento com captura de tecla: plano (nada implementado)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Opção (b1) da G9.6, pedida pelo usuário antes da regressão final.
Só plano: sem código, build, janela do jogo, commit, push ou upload.
**M** = medido em janela/log; **C** = lido no código; **I** = inferência.

## 1. Requisitos (do pedido)

- Lista das 21 ações com as teclas atuais (até duas por ação, como hoje: W e ↑).
- Clicar na ação e apertar a nova tecla para capturar.
- Teclas recusadas:
  - Enter, Alt;
  - Esc como Voltar;
  - setas e PageUp/PageDown, que rolam os menus (G9.5);
  - as combinações Ctrl+Shift+F9/F10/F11/F12.
- Conflito: avisar, com a regra já aceita (a primeira ação do arquivo mantém a tecla).
- Botão "padrão" por ação e geral.
- Cancelar sem gravar.
- Aplicar na hora, gravando o `controls.ini` com cópia `.bak` numerada antes.
- pause, pc_mode e o movimento nunca vazios.
- Não abre durante a batalha.
- Gamepad e (b2) ficam fora.

**Esc nas ações:** hoje o padrão de `pause` é ESC, e ele continua aceito só ali. Na captura, apertar Esc significa
"cancelar a captura", não "associar Esc". Proposta: pause fica com ESC fixo e não editável (I). Alternativa:
permitir só a tecla 2 de pause.

## 2. Comparação

| | (1) Janela do Windows do carregador | (2) Tela desenhada dentro do jogo |
|---|---|---|
| Como | diálogo do próprio carregador, dono = janela do jogo, sempre por cima dela (C: o carregador já criou janelas assim, aviso do modo PC e painel F10 da G6.2) | o carregador desenha por cima do quadro do jogo (texto e caixas) e trata cliques e teclas enquanto ela está aberta |
| Esforço | médio: lista, captura, botões e validação reaproveitando as regras da G9.6 | alto: desenho de texto e de caixas em GL, escala da tela, cliques, bloqueio da entrada do jogo, estado do GL a preservar |
| Risco | baixo a médio | médio a alto: entrada vazando para o jogo por trás, estado do GL, telas do jogo mudando por trás |
| Aparência | estilo Windows, fora do estilo do jogo (adaptação, como o painel F10 que você pediu para retirar na G6.2) | mais perto do jogo, mas desenhada pelo carregador (não é a fonte nem as peças do jogo sem trabalho extra) |
| Foco | o jogo perde o foco enquanto a tela está aberta; o que já existe (G6.5/G10.1) solta as teclas e os botões seguros e não pausa fora da batalha (M, G10.1) | o jogo mantém o foco; o carregador precisa engolir todas as teclas e cliques enquanto a tela está aberta |
| Tela cheia | a janela fica por cima da tela cheia sem borda, que não é exclusiva (M, G9.6: o Bloco de Notas apareceu na frente em tela cheia) | sem problema de janela; o desenho precisa acompanhar o esticamento 1280×720 → tela |
| Teclas presas | soltas pela perda de foco (G6.5); ao fechar, a captura descarta o que estiver seguro | tudo engolido enquanto aberta; ao fechar, soltar tudo (mesma rotina da G9.6) |
| Teste sem pôr o jogo na frente | possível em grande parte: mensagens direto para a janela da tela (sem foco) e captura só daquela janela | difícil: cliques e teclas precisam do jogo em foco |

**Recomendação: (1).** Menos risco e menos código, e não mexe no desenho do jogo. A aparência é a desvantagem,
registrada como adaptação.

## 3. Captura de botões do mouse (C)

Sim. O `controls.ini` já aceita MOUSE1, MOUSE2 e MOUSE3 em qualquer ação (`key_name`/`key_from_name`, G6.4).

Na tela (1):
- depois de clicar em "Trocar", uma caixa "Aperte uma tecla ou clique aqui com um botão do mouse" aceita esquerdo,
  direito e meio;
- os botões da tela ficam fora da caixa, para o clique de "Trocar" não ser capturado;
- a roda não é capturável (é rolagem, G9.5).

Assim, fire e aim podem ir para outros botões ou teclas, e qualquer ação pode ir para um botão do mouse.

## 4. Como abrir

- **Combinação: Ctrl+Shift+F10.** Ela é da mesma família da G9.6 e não conflita com as 21 ações (todas sem
  modificador), com a rolagem, com o F12 nem com F9/F11/F12. Fica reservada como as outras: nunca aciona ação.
  - No Windows, Shift+F10 sozinho abre menu de contexto em alguns programas; no jogo não tem efeito (I).
- **Durante a batalha** (inclusive na preparação e na pausa): não abre. Fica registrado no log, com um bipe curto.
  Mesma regra de batalha da G9.5/G9.6.
- **Sem teclado funcionando:**
  1. **Menu da barra de título** (botão direito na barra de título, modo janela): item novo "Controles…" que abre a
     tela. Também pode ganhar "Restaurar controles padrão".
  2. **Opção de abertura `--controls`:** abre a tela logo que o jogo chega ao Hub. Dá para um atalho na área de
     trabalho, sem teclado.
  3. **Dentro da tela, tudo funciona com o mouse:** padrão por ação, padrão geral, aplicar e cancelar. A captura
     aceita botões do mouse.
  4. O Ctrl+Shift+F12 da G9.6 continua restaurando o padrão sem abrir a tela.
- **Em tela cheia sem borda** não há barra de título: valem a combinação, a opção `--controls` ou voltar à janela
  com Alt+Enter (I).

## 5. Comportamento da tela (opção 1)

- **Colunas:** ação, tecla 1, tecla 2, situação. A situação mostra o que vai valer com a regra de conflito, antes de
  aplicar.
- **Botões por ação:** "Trocar 1", "Trocar 2", "Limpar", "Padrão".
- **Botões gerais:** "Padrão (todas)", "Aplicar", "Cancelar".
- **Captura:**
  - a próxima tecla ou botão do mouse;
  - tecla recusada mostra o motivo ("tecla reservada: rolagem dos menus") e a captura continua;
  - Esc cancela a captura.
- **Conflito:** aviso "Z já está em take_cover; pela ordem do arquivo, take_cover fica com Z e ammo volta ao padrão
  (Q)". Não bloqueia; aplicando, vale a regra aceita.
- **Aplicar:**
  1. recusado se movimento, pause ou pc_mode ficarem vazios (mensagem; nada é gravado);
  2. grava o arquivo novo num temporário;
  3. faz a cópia `.bak` numerada;
  4. troca o arquivo;
  5. aplica pelo mesmo caminho da recarga da G9.6 (validação, soltar tudo, só fora da batalha).
- **Cancelar ou fechar:** nada gravado nem aplicado.
- **Comentários do arquivo:** perdidos na regravação (o carregador grava no formato padrão). O `.bak` guarda o
  original.
- **Arquivo ilegível** no momento de abrir: a tela mostra os padrões em memória e avisa que, ao aplicar, o arquivo
  será substituído (o original fica no `.bak`).

## 6. Testes previstos (implementação, depois do seu aceite)

Cópia do perfil e cópia do `controls.ini` (`--controls-ini`); o `run/` real só é lido. Sem rede e sem Google Play.
Para não pôr o jogo na frente enquanto você usa o computador:
- a tela é operada por mensagens enviadas direto para a janela dela (cliques nos botões, teclas e botões do mouse
  na caixa de captura), sem precisar de foco;
- as capturas são só da janela do jogo e da janela da tela (cópia da janela, não da área de trabalho);
- a conferência das teclas novas usa o canal de teste do carregador (entrada direta, sem `SendInput`);
- os poucos casos que exigem foco real (Alt+Tab, tela cheia, combinação Ctrl+Shift+F10 pelo teclado) ficam para
  quando você avisar que está fora do computador, ou para o seu teste físico.

| Caso | O que mostra |
|---|---|
| Abrir pela combinação, pelo menu da barra de título e por `--controls` | tela com as 21 ações e as teclas atuais |
| Abrir na batalha | recusado, com log |
| Capturar tecla, tecla 2, MOUSE3 em uma ação, fire em outro botão | lista e situação atualizadas |
| Teclas recusadas (Enter, Alt, setas, PageUp/PageDown, Ctrl+Shift+F9–F12) | motivo mostrado, nada capturado |
| Conflito | aviso; depois de aplicar, vale a regra aceita |
| Padrão por ação e geral | valores padrão na lista |
| Movimento, pause ou pc_mode vazios | aplicar recusado |
| Cancelar | arquivo e teclas iguais (hash) |
| Aplicar | `.bak` numerado criado; teclas novas valem na hora (canal de teste); arquivo em formato 2 |
| Teclas presas | nenhuma ao abrir e ao fechar |
| Regressão | Esc, Alt+Enter, rolagem da G9.5, presente na loja, nenhuma chamada de compra, vídeo ou anúncio |
| Integridade | hashes dos protegidos antes e depois, inclusive o `run/controls.ini` real |

## 7. Fora

Gamepad, (b2) e qualquer mudança no pacote do jogo.
