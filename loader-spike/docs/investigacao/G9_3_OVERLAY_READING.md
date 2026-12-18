# G9.3 — Leitura: escurecimento × destaque do tutorial (só leitura)

Data: 2026-12-03. Autorização: registrar o plano G9 e ler, sem editar código,
sem build e sem abrir o jogo, se o escurecimento e o destaque do tutorial são
peças separadas.

Fonte: cópia x86-64 `E:\Project noble\analysys\x86_64\liborigingame.so`,
SHA-256 `51ab41be…1bd43b` (igual ao registro da Fase 0), lida com
`llvm-nm`, `llvm-objdump` e `llvm-readelf` (llvm-mingw 20250613). Ghidra não
foi aberto; o binário não foi executado. Captura de referência já existente:
`logs/g3-shots/shot-04-frame1270.png` (Hub com a tela escurecida e só o botão
de batalha aceso, com um círculo claro ao redor).

## Resposta curta

**Sim, são peças separadas no código.** O escurecimento é um sprite próprio,
guardado num campo próprio da cue do tutorial. O destaque é feito por outras
peças: o próprio botão, colocado acima do escurecimento, e os sprites de aura,
dedo e seta da cue.

**Limite importante:** não achei, na leitura estática, quem chama a função que
cria o escurecimento. Por isso ainda não está provado que o escurecimento da
captura vem dessa função (ver §4).

## 1. O escurecimento: `GameTutorialCue::addScreenOverlay(bool, float, int, float)` (0x1137a90)

Lido inteiro (`logs/g9/addScreenOverlay.asm`).

- Apaga o escurecimento anterior da cue, se houver (campo `cue+0x628`).
- Cria um `Sprite` novo, guarda em `cue+0x628` e chama `setFilled(true)`
  (slot 0x8c8 do Sprite): retângulo sem textura.
- Opacidade alvo em `sprite+0x2b8`. Se o argumento for −1,0 (constante em
  0x820b40), usa **0,6** (constante em 0x820bf8).
- Cor: argumento inteiro; se for −1, usa **0 (preto)**. Aplicada pelo slot
  0x398 (`setColor`).
- Tamanho: **1.000.000 × 1.000.000** (`0x497423f0` em `+0x2bc` e `+0x2c0`),
  ancorado no centro (`alignRegistration(6,6)`, slot 0x458). Cobre a tela toda.
- Posição na árvore de desenho:
  - com o primeiro argumento verdadeiro e um alvo em `cue+0x648`, o alvo
    (o botão destacado) é levado ao topo do pai, e o escurecimento é inserido
    **logo abaixo dele** (slots 0x628/0x618 do pai);
  - sem isso, o escurecimento é inserido abaixo da própria cue.
- No fim, a opacidade parte de 0 e anima até o alvo (`AnimatorObject::to`
  com `FloatAlphaTransform`, 0,25 s).
- O destrutor da cue (0x1137050) apaga o escurecimento junto com a cue.

## 2. O destaque: peças diferentes do escurecimento

- **O próprio botão:** `addScreenOverlay` só o reposiciona acima do
  escurecimento; o botão não é alterado. Por isso ele aparece aceso na captura.
- **Aura, dedo e seta:** criados em `GameTutorialCue::construct()`
  (0x1135d50), com as texturas e cores estáticas da classe
  (`auraTexture`/`auraColor`/`auraAlpha`, `fingerTexture`…, `pointerTexture`…)
  e animações de vai-e-volta de escala. São objetos separados, não usam
  `cue+0x628`.
- **Bloqueio dos outros botões:** `disableAllButtonsExcept(Button*)`
  (0x1137fe0) só liga `Button::globalDisabled` e marca o botão liberado; não
  desenha nada. Quem lê esse sinal é a entrada (`Button::onInput`,
  `AnalogStick::getDeltaX/Y`, foco), não o desenho.

Consequência para a G9-D4: desligar só o sprite de `cue+0x628` (ou deixar a
opacidade dele em 0) não mexe na aura, no dedo, na seta, no bloqueio de botões
nem no botão destacado. No código lido, nada do destaque depende do
escurecimento existir.

## 3. Tabela virtual

- `addScreenOverlay` está no slot **0x888** das tabelas virtuais de
  `GameTutorialCue` (vptr 0x16813d8) e de `GameTutorial` (vptr 0x16bf6d8).
  São as duas únicas referências à função no binário (relocações
  `R_X86_64_64` em 0x1681c60 e 0x16bff60); não há entrada na PLT nem no GOT.
- Slots vizinhos conferidos pelos nomes: 0x878 `setAsTapToDismiss`,
  0x880 `removeTapToDismiss`, 0x890 `setLabel`, 0x898 `showMessage`,
  0x8b0 `disableAllButtonsExcept`, 0x8c8 `doMovement`, 0x8d0 `end`.

## 4. O que não foi possível fechar (ND)

- **Chamador de `addScreenOverlay`: não encontrado.**
  - Há 81 chamadas `*0x888` no binário (55 funções) e 9 desvios `jmpq *0x888`.
    As que olhei são de outras classes (painéis, efeitos, mapa), cujo slot
    0x888 é outra função.
  - `GameTutorial::add` (0x12c59b0, que monta os tutoriais, inclusive os 81
    `new` de cue) não tem nenhuma chamada ao slot 0x888; usa 0x878, 0x8b0,
    0x8d0 e outros.
  - O padrão do sprite gigante (`0x497423f0` em `+0x2bc`) só aparece dentro
    de `addScreenOverlay`.
- Logo, há duas possibilidades, sem prova para nenhuma:
  1. a função é chamada por um caminho que a busca textual não pega
     (ponteiro guardado em outro lugar, chamada com registro calculado);
  2. o escurecimento da captura vem de outra peça (candidatas não
     confirmadas: o fundo modal da `OverlayMessageWindow`, filha de
     `AlertWindowCW`, usada pelas falas do tutorial em
     `Game::showOverlayMessage`, 52 chamadas em `GameTutorial::add`; ou outra
     camada).
- Na captura, o escurecimento cobre a cena 3D e o HUD, e o botão de batalha
  fica acima dele. Esse é exatamente o arranjo que `addScreenOverlay` produz,
  o que favorece a possibilidade 1, mas não a prova.

## 5. Menor próximo passo proposto (não feito, precisa de autorização)

Uma janela de diagnóstico **numa cópia do perfil**, com um registro passivo no
carregador:
- registrar, sem mudar nada, cada entrada em `addScreenOverlay` (0x1137a90),
  com os argumentos e o endereço de retorno;
- e, se não houver nenhuma, registrar a criação da `OverlayMessageWindow`
  (0x105dcd0).

Isso mostra qual peça escurece a tela no tutorial do Hub e quem a chama. Só
depois faz sentido escolher como desligar o escurecimento na G9.3. Exige
editar `src/loader.cpp`, compilar e abrir o jogo, o que esta sessão não
autoriza.

## Arquivos desta leitura

- `logs/g9/addScreenOverlay.asm`: a função inteira.
- `logs/g9/cue_ctor_construct.asm`: construtores, `construct()` e destrutor da cue.
- `logs/g9/setAsTapToDismiss_removeTap.asm`, `logs/g9/GameTutorial_add.asm`,
  `logs/g9/OverlayMessageWindow_ctor.asm`, `logs/g9/slot888_callers.txt`.
- `logs/g9/relocs.txt`: relocações da biblioteca.
- A desmontagem completa (≈140 MB) foi gerada só para a busca e apagada;
  pode ser refeita com o mesmo comando.
- Hashes em `G9_HASHES.sha256`.

Integridade: biblioteca x86-64 com o mesmo SHA-256 antes e depois; `data.fm`
real `001c6f96…` igual; nenhum código, build ou execução do jogo. Sem commit,
push ou upload.
