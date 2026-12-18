# G6.5 — Foco/teclado, munição direta (1–4) e QTE de sabre

Data: 29/11.
Base: build validada da G6.4 `8a19e8997275e8af2e35579d877ad00f0774b24fc2b11351448011272a5a7687`, preservada antes de compilar como `build/g64loader-pre-g65-8a19e899.exe`.
Build final: `build/g65loader.exe` `9e50e9c85102c865faf52cd7ab0d60c1351f11bcd9a58b14475d3bb13e22f03b`, com a mesma cópia em `build/g65loader-run-battle1.exe`.

**Situação: implementado e testado em janela real com entrada simulada pelo sistema (`SendInput`). Sem aceite: falta o seu teste com mouse e teclado físicos.**

| Item | Resultado em janela (simulado) |
|---|---|
| Foco/teclado | Perda de foco solta tudo o que estava segurado, inclusive a mira (`onAimRelease` chegou ao jogo). A volta por clique, por Alt+Tab e por ativação devolve o teclado sem reiniciar. **O defeito relatado não foi reproduzido** (§1.2). |
| Munição 1–4 | 1 = padrão (500), 2 = HE (501), 3 = AP (502), 4 = GOD (503, recusada sem estoque). Trocou sem abrir menu, o HUD acompanhou e cada tiro descontou o tipo escolhido. |
| QTE de sabre (E/F) | Ligado aos manipuladores originais com porta pelo aviso visível. Sem aviso, E e F foram ignorados. **Nenhum aviso real apareceu nas batalhas de teste, então a resposta a um QTE não foi demonstrada.** |

## 1. Foco e teclado

### 1.1 O que mudou (`src/platform.cpp`)
- **`WM_ACTIVATE`** agora passa por `DefWindowProc`, que é o que dá o foco de teclado à janela ativada. Antes retornava 0 sem ele, desde a G6. Se a janela fica ativa sem o foco, o carregador chama `SetFocus`.
- **Perda de foco** (`WM_ACTIVATE` inativo e `WM_KILLFOCUS`):
  - toda ação segurada é solta pelo mesmo caminho de uma soltura real; a mira, por exemplo, enfileira `aim_release` para o jogo;
  - os dedos virtuais são levantados, inclusive o do clique-toque;
  - o filtro do Enter/Esc do diálogo de texto é zerado;
  - o log registra o que foi solto ("G6.5 input reset").
  - Antes, as teclas eram só zeradas em silêncio e a mira segurada ficava presa no jogo.
- **`WM_SETFOCUS`** registra a volta e descarta o movimento de mouse acumulado (sem salto de câmera).
- **`WM_CAPTURECHANGED`** levanta o dedo do clique se a captura do mouse for perdida no meio.
- **Rede de segurança:** a cada volta do laço, se a janela está em primeiro plano sem o foco de teclado, recebe `SetFocus`, com registro no log.
- **Diagnóstico para o seu teste:**
  - as primeiras 300 teclas recebidas vão para o log pelo nome ("G6.5 key message"), estando o modo PC ligado ou não;
  - cada troca da janela em primeiro plano vai para o log, com classe, título e PID;
  - o log da G6.4 não tinha nada disso.
- Opção `--no-focus-fix` só para comparação: restaura o tratamento da G6.4.

### 1.2 O que os testes mostraram
- **Seu log da G6.4 (`logs/g64/run-user.log`, 108 s):**
  - mostra cliques chegando ao jogo, mas nenhuma ação de teclado, nem o F1;
  - aquela build não registrava as mensagens de tecla, então não dá para saber se as teclas chegaram e não estavam mapeadas ou se não chegaram.
  - **Hipótese, não verificada:** em teclado de notebook, o F1 sem Fn pode ser uma tecla de mídia; nesse caso o modo PC nunca liga e todas as teclas de jogo parecem mortas. A build nova mostra no log o nome de cada tecla recebida.
- **Reprodução com a build antiga** (`logs/g65/repro-old-exe.log`): ativar a janela só por clique e mandar F1 funcionou (modo PC ligou e desligou).
- **A/B com a mesma build** (`logs/g65/focus4-fix.log` × `focus4-nofix.log`, executável `g65loader-focus-a0e68875.exe`):
  1. segurar W e Shift;
  2. o Bloco de Notas toma o foco;
  3. soltar fora da janela;
  4. voltar por clique e testar o F1;
  5. segurar D, sair por Alt+Tab, soltar fora;
  6. voltar por Alt+Tab e testar o F1.
  - **Nos dois casos o teclado voltou** (o Windows entrega `WM_SETFOCUS` mesmo sem o `DefWindowProc`).
  - A diferença:
    - a correção solta explicitamente o que estava segurado ("released [move_forward, run]", "released [move_right]");
    - a build antiga zera em silêncio e não solta a mira.
- **Em batalha** (`logs/g65/battle1.log`, 534–541 s):
  - mira segurada (`aiming before=0` → pressionada), perda de foco;
  - `aim_release` chegou ao jogo (`Controls::onAimRelease`, `aiming before=1`);
  - na volta, cursor preso de novo, W andou e 2 trocou a munição na hora.

### 1.3 Problemas no roteiro de teste (preservados)
- `focus-fix/nofix.log`, `focus2-*.log`: a volta por clique falhou porque o Bloco de Notas cobria o ponto clicado, e o Alt+Tab enviado rápido demais não voltou ao jogo. Corrigi só o roteiro (Bloco de Notas no canto, pausas no Alt+Tab).
- **Efeito colateral meu:**
  - nessas rodadas, o F1 do roteiro foi enviado com o Bloco de Notas em primeiro plano e abriu a Ajuda dele, que abre uma pesquisa no navegador Brave ("obter ajuda com o bloco de notas…");
  - pode haver abas do Brave abertas por isso; não as fechei;
  - a partir de `focus4`, nenhuma tecla de função é enviada com o jogo sem foco.
- `focus2-nofix.log`: interferência externa; a janela perdeu o foco aos 11,2 s e aos 14,27 s, antes do roteiro.
- O primeiro executável da G6.5 (`53623224…`, usado em `focus-fix/nofix.log`) foi sobrescrito sem cópia pela recompilação do roteiro. As rodadas válidas usam executáveis preservados.

## 2. Munição direta (teclas 1–4)

### 2.1 Leitura do binário (`llvm-objdump`, só leitura)
- `Game::ammoData` (0x183c968) é um `std::map<int, AmmoData*>` (libc++).
- `AmmoWindow::AmmoWindow` (0xf16600) cria um botão por tipo de **500 a 503**, nessa ordem (a ordem da chave do mapa); o tipo fica no botão em `+0x880`.
- `AmmoWindow::onAmmoSelect` (0xf17ad0) grava `Player::selectedAmmoType = tipo` e `AmmoData::startingSelectCount = AmmoData+0x30` (a contagem).
- O botão do HUD, `Controls::onAmmoSelect` (0xefe460):
  - verifica antes `AmmoData::canUse` (slot 0x280: contagem > 0, ou máximo `+0x2c` ≤ 0, que significa ilimitado);
  - se falha, mostra a mensagem de texto 0x752 e não grava;
  - se o tipo já está selecionado, volta para 500.
- `CWModel::shootProjectile` lê `Player::selectedAmmoType` direto para o modelo do jogador local (tipos 500–503). Gravar os globais basta para o tiro.

### 2.2 Implementação
- Teclas 1–4 escolhem o n-ésimo tipo do mapa (500–503, em ordem de chave), na thread do jogo, dentro do gancho de `Environment::update`, só com o herói sob controle.
- Antes de gravar: `canUse` pela própria vtable do `AmmoData`. Se for falso, a tecla é recusada com registro e a seleção não muda.
- Grava os dois globais como a janela faz, sem o "tocar de novo volta para 500" do botão do HUD. A mensagem 0x752 de recusa não é mostrada; só vai para o log.
- No início de cada batalha, o mapa é registrado no log antes de qualquer tecla. As mudanças de contagem e de tipo selecionado também são registradas.
- Q continua abrindo o seletor original por toque.

### 2.3 Resultado (`logs/g65/battle1.log`, Skirmish)
- Mapa: `[1] 500 count=0 max=0 canUse=1; [2] 501 count=55 max=99 canUse=1; [3] 502 count=310 max=99 canUse=1; [4] 503 count=0 max=99 canUse=0`. O tipo selecionado era 502.
- **2:** 502 → 501; o HUD passou de x310 para x55 (`shots-battle1/shot-06` × `shot-07`); dois tiros: HE 55 → 54 → 53; o herói passou a `CWModel+0x1388 = 501`.
- **1:** 501 → 500; tiro sem desconto (padrão ilimitada).
- **4:** recusada ("canUse false: count=0"); a seleção ficou 500.
- **3:** 500 → 502; tiro: AP 310 → 309.
- O Hub depois da batalha mostra HE 53 e AP 309: o consumo foi gravado pelo jogo.

## 3. QTE de sabre (E = crítico, F = bloqueio)

### 3.1 Leitura do binário
- `Controls::onMeleeCritical` (0xefdf30) e `onMeleeBlock` (0xefdfe0):
  - escondem o aviso (`Controls+0xb28` / `+0xb40`, alfa `+0x2b8`);
  - enfileiram as ações **0xd0** e **0xd1**;
  - **não verificam se havia aviso**.
- Os avisos são mostrados por `CWModel::tryToUseWeapon` (0x120b6e5 / 0x120b724):
  - só com arma branca (`+0x142`) em duelo com o herói (`env+0xb38`);
  - por sorteio (`randChance`);
  - crítico quando o herói ataca, bloqueio quando o adversário ataca o herói.

### 3.2 Implementação
- E e F chamam os manipuladores originais na thread do jogo **só quando o aviso correspondente está visível** (alfa > 0), uma vez por aviso.
- Fora disso: registro "ignored", e nada chega ao jogo.
- Valem também com a câmera não totalmente livre, desde que haja batalha e herói. A porta é o aviso.
- O log registra cada aparecimento e desaparecimento dos avisos ("sabre QTE … prompt").

### 3.3 Resultado
- Sem aviso: E e F foram ignorados, com `prompt=0`.
- **Nenhum aviso apareceu** em duas batalhas (Skirmish até a vitória; Survival onda 11–12 por ~2 min, sem inimigos à vista), e o respondedor automático (`logs/g65/qte-responder-battle1.txt`) nunca disparou.
- **A resposta correta a um QTE real não está demonstrada**; depende do seu teste.

## 4. `run/controls.ini`
- Novas ações em `[battle]`: `ammo_1..ammo_4 = 1..4`, `melee_critical = E`, `melee_block = F`.
- Um arquivo de formato 2 sem essas ações é regravado uma vez com os padrões (`logs/g65/g65-controls-ini.diff`). As outras linhas não mudam.

## 5. Integridade
- Biblioteca `51ab41be…d43b` e os dois APKs com hash igual antes e depois (`logs/g65/inputs-before/after.sha256`).
- `data.fm` foi gravado pelo próprio jogo (progresso e munição usada).
- Mudanças só em `loader-spike/`: `src/platform.cpp`, `src/loader.cpp`, `build.sh` (saída `g65loader.exe`), `run/controls.ini`, este relatório, `HASHES-G6.5.sha256` e `logs/g65/`.
- Fontes de antes em `logs/g65/src-before/`; diffs em `logs/g65/g65-*.diff`.
- Anúncio com recompensa e pedido de avaliação recusados. Nenhuma compra, rede ou licença envolvida.
- Nenhum `CRASH`; nenhum import sem implementação chamado; todas as rodadas fecharam com código 0.
- AGENTS.md não alterado (restrição desta etapa). Sem commit, push ou upload.

## 6. Para o seu teste físico

PowerShell, na pasta `loader-spike`:

```
.\build\g65loader.exe --log logs\g65\run-user.log --seconds 3600
```

1. No Hub, aperte **F1** e confira no log a linha `controls: PC control mode ON`. Se não aparecer, procure `G6.5 key message` para ver qual tecla chegou; em notebook, tente **Fn+F1**.
2. Numa batalha, com o modo PC ligado:
   - **1, 2, 3** trocam a munição sem abrir o menu (o número ao lado do ícone muda);
   - atire e confira que desconta do tipo escolhido;
   - **4** sem estoque não troca.
3. Segure **W** ou o **botão direito**:
   - clique fora da janela ou use **Alt+Tab**;
   - volte clicando na janela;
   - o herói não pode ficar andando nem mirando sozinho, e as teclas têm de responder na hora.
4. Em duelo de sabre com um herói inimigo, quando aparecer o aviso, aperte **E** (crítico) ou **F** (bloqueio).

Sucesso: tudo acima sem reiniciar e sem tecla presa. Falha: mande o `logs\g65\run-user.log`.
