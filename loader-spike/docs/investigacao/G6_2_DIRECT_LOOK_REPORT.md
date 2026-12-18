# G6.2 — olhar horizontal direto pelo mouse

Data: 29/11/2026. Continuação do trabalho deixado pelo Antigravity em 25/11.

**Estado atual (janelas 11–12, 29/11): cursor preso só em terceira pessoa e giro rápido desligado no modo PC.**
- Build testada e final: `build/g62loader.exe`, SHA-256 `da4395064c1789ba6492004d2e256a8866d963b985a191dc9877b1e57648b1e4`.
- No modo PC, o cursor fica escondido e preso à janela só enquanto o herói está sob controle em terceira pessoa. Fica livre em menus, pausa, Alt+Tab, janela minimizada e fechamento.
- O giro rápido de 180° do jogo (`TPSEnvironment::turnAround`) é ignorado no modo PC; no modo toque continua igual.
- Shift continua correndo.
- O teste usou entrada simulada; o bloqueio do giro não chegou a ser acionado. Detalhes nos §§22–25.

**Anterior (janelas 8–10, 29/11): as configurações da mira ficam no menu do próprio jogo.** Caminho: engrenagem → OPTIONS → CONTROLS → SENSITIVITY e LOOK: INVERSE Y. Funciona tanto no Hub quanto na batalha; na batalha, o acesso é Esc → emblema no canto superior esquerdo → engrenagem.

- O olhar pelo mouse do modo PC lê esses dois valores nativos, que são a fonte única.
- Com LOOK: INVERSE Y desligado, mouse para cima olha para cima.
- O painel F10 foi retirado.
- O executável testado e final é `build/g62loader.exe`, SHA-256 `fd676fe5573d9031f4657c78e130ed82f73765155acaa1df87179f3517196b38`.

Detalhes nos §§18–21. O texto abaixo sobre o painel F10 (§§14–17) é histórico: aquela solução foi substituída.

**Histórico (janelas 6 e 7, 29/11): painel F10, substituído.** A tecla **F10**, em qualquer tela do jogo (inclusive no meio da batalha), abre o painel do carregador com "Inverter mira vertical" e "Sensibilidade do mouse" (valor visível). Mudanças:

- o padrão vertical no modo PC foi corrigido: com a opção desligada, mouse para cima levanta a câmera;
- a sensibilidade muda na hora, nos dois eixos;
- os valores ficam em `run/controls.ini`;
- o eixo X não mudou.

Detalhes e o que ficou pendente nos §§14–17. O limite em cobertura continua sem teste.

**Resultado anterior (janela 4, 29/11): o olhar pelo mouse funciona pelo caminho interno do original.** O gancho em `Environment::update` agora só soma o movimento do mouse aos acumuladores de olhar que o próprio jogo usa para o toque. O jogo aplica o giro e a inclinação sozinho. Na janela, o mouse lateral girou o personagem livremente, sem limite, e voltou exatamente à mesma vista ao desfazer o movimento. O vertical inclinou a câmera até o limite. Detalhes no §11.

Pendências (§12):

- o limite em cobertura não foi testado em janela;
- a escala não é exatamente 1 grau por unidade;
- o vertical segue o sentido do toque, que é o inverso do costume no PC.

Histórico (janela 3): o gancho já era chamado na batalha, mas chamava `rotateCharacterX`, que é a inclinação vertical (pitch), não o giro (yaw); §§8–10.

Histórico (janelas 1 e 2, gancho em `TPSEnvironment::update`), mantido abaixo nos §§1–7:

- O teste em batalha falhou porque o gancho foi instalado mas nunca era chamado numa batalha Skirmish.
- A causa foi identificada no binário: o ponto de gancho escolhido no estudo (`TPSEnvironment::update`) não roda nas batalhas.
- A correção do acúmulo fora da batalha funciona e foi demonstrada no Hub (de novo na janela 3).

## 1. O que foi implementado

Estado herdado do Antigravity (não testado por ele):

- O carregador captura o movimento relativo do mouse por `WM_INPUT` e soma só o dx num contador atômico.
- No Windows, o carregador instala um desvio no início de `TPSEnvironment::update` (0x011853b0).
  - O desvio é feito só na memória, depois de conferir os 15 bytes do prólogo.
  - O arquivo da biblioteca não é alterado.
- A cada atualização, o gancho lê o dx acumulado e chama `TPSEnvironment::rotateCharacterX(env, dx × sensibilidade, mín, máx, 0)`.
  - Os limites vêm de `env+0xa04` e `env+0xa08`.
- A sensibilidade é lida de `run/controls.ini` (`mouse_look_sensitivity = 0.0050`).
- Se um símbolo faltar ou o prólogo não bater, o gancho não é instalado e o caminho de toque (`F_LOOK`) continua.

Nesta etapa, por mim:

- **Correção do acúmulo fora da batalha:**
  - O gancho calcula o contexto a cada chamada: `Game::environment == env`, jogo não pausado, modo PC ligado, `rotateCharacterX` resolvido e personagem (`env+0x8d0`) não nulo.
  - O gancho publica o contexto com a hora (`platform_set_direct_look_context`). Contexto inválido zera o dx na hora.
  - A thread da janela só soma dx se o contexto foi confirmado há menos de 250 ms. Senão, zera o acumulado e descarta.
  - O dx é sempre retirado no início do gancho; com contexto inválido ele é jogado fora.
  - O `dy` continua descartado.
  - Linha `direct_look: dx=… discarded outside battle context` no log (as 5 primeiras e depois uma a cada 500). Contador `direct_look_discarded` na linha `stats`.
- **`build.sh`:** a última linha agora imprime o hash do `g62loader.exe`.
- **Diagnóstico** (acrescentado depois da 1ª janela): o gancho registra a 1ª chamada e cada mudança de motivo (`why`, um bit por condição que falhou).
- Não foi escrito nada em `player+0xc4`.
- Diffs das minhas mudanças: `logs/g62-claude-loader.diff`, `logs/g62-claude-platform.diff` e `logs/g62-claude-build.diff`.

## 2. Executáveis

| Executável | SHA-256 | Uso |
|---|---|---|
| `build/g62loader-run1-15627ce2.exe` | `15627ce2…19803` | janela 1 (correção do acúmulo, sem diagnóstico) |
| `build/g62loader.exe` | `22aeadc8…78294` | janela 2 (com diagnóstico); é o executável atual |

Hashes completos em `HASHES-G6.2.sha256`.

## 3. Teste

Foram feitas duas janelas, `logs/g62-run-1.log` e `logs/g62-run-2.log`, com capturas em `logs/g62-shots/`.

- A autorização previa uma só janela. A segunda foi necessária porque a primeira mostrou o defeito sem mostrar a causa.
- O mesmo roteiro foi usado nas duas:
  - Hub;
  - Tab, movimento de mouse e Tab;
  - Skirmish 4, "Continue" e "Continue";
  - na batalha, Tab e movimento de mouse.
- O movimento usa o canal de teste do carregador (`look`). Ele entrega o delta a `on_mouse_delta`, a mesma função chamada pelo `WM_INPUT`. **O mouse físico não foi usado.**

| Item | Resultado | Evidência |
|---|---|---|
| Gancho instalado | Sim | linha 13 dos dois logs: `G6.2 direct look: hooked TPSEnvironment::update` |
| Fora da batalha o mouse não acumula giro | **Sim.** No Hub, com o modo PC ligado, 1.920 px foram todos descartados. | `discarded outside battle context` (run-1, linhas 24910 a 24992; run-2, 13567 a 13597); `run1-shot-02` |
| Rotação contínua de 360° na batalha | **Não.** A câmera não girou. | `run1-shot-08` a `run1-shot-13` (5 × 300 px): mesma vista; `run2-shot-04` e `05` |
| Sem `F_LOOK` | Sim, nenhum toque de olhar foi enviado. Mas também não houve giro. | `input_events` baixos; `direct_look_applied=0` |
| Sem salto de recentralização | Não se aplica: não houve giro. | |
| Gancho chamado na batalha | **Não.** Na janela 2 não aparece a linha `update call #1`, nem no Hub nem na batalha. | `logs/g62-run-2.log` |

Linha final das duas janelas: `direct_look_applied=0 direct_look_discarded=270` (120 no Hub e 150 na batalha). Os dois fechamentos foram limpos (código 0).

## 4. Causa

Encontrada na desmontagem da cópia x86-64; nada foi executado fora das janelas acima.

- A classe da batalha é **`Environment`**, que deriva de **`TPSEnvironment`**.
  - Em `_ZTI11Environment` (0x15c16a0), a base em +0x10 é `_ZTI14TPSEnvironment`.
- O slot de `update` da tabela virtual de `Environment` (0x15c1310) aponta para **`Environment::update` (0xf54e40)**.
- `TPSEnvironment::update` não tem nenhuma chamada direta no binário. O slot dela só é usado por um objeto `TPSEnvironment` puro, que não aparece nas batalhas testadas.
- O estudo (`NATIVE_INPUT_STUDY.md` §5) supôs que a batalha chamava `TPSEnvironment::update`. Isso está errado para o Skirmish.

Correção de uma leitura minha durante o diagnóstico:

- Por um momento suspeitei que o byte `GameObjects::paused` tivesse sentido invertido, porque `TPSEnvironment::update` só chama `GameObjects::update` quando ele é diferente de zero.
- Os manipuladores `Controls::onAim`, `onZoom` e outros retornam quando ele é diferente de zero. Portanto "pausado" é mesmo ≠ 0, e a guarda do gancho estava certa.

## 5. HUD e perdas

- **O HUD continua intacto nesta etapa.**
  - Nenhum botão foi removido.
  - O joystick, a mira e a corrida continuam pelo caminho de toque do G6.
- **Perda temporária do olhar vertical:** com o gancho instalado, o `dy` é descartado e o `F_LOOK` não é mais enviado. A mira vertical que o G6 tinha pelo toque deixa de existir até haver pitch direto.
- **Hoje o efeito é pior que isso:** como o gancho nunca é chamado na batalha, o executável atual **não gira a câmera pelo mouse de nenhum jeito** no modo PC.
  - Para olhar, é preciso voltar ao executável do G6 (`g6loader.exe`).
  - Ou desligar o gancho, o que hoje exige mudar o código.

## 6. Decisão pedida

Proposta: mover o gancho para `Environment::update` (0xf54e40), mantendo o resto igual.

- Prólogo sem endereço relativo ao RIP nos primeiros 20 bytes: `55 41 57 41 56 41 55 41 54 53 48 81 EC B8 00 00 00 49 89 FD`.
  - O desvio de 14 bytes termina no meio do `sub rsp`. A ponte teria de copiar 17 bytes (até o fim do `sub`) ou 20 bytes.
  - A leitura do canário fica em +0x14, depois desse trecho.
- `rotateCharacterX` é herdada sem mudança: a tabela de `Environment` aponta para a mesma 0x11896c0. Os campos `+0x8d0`, `+0x974` e `+0xa04`/`+0xa08` valem para o objeto `Environment`, porque a herança é simples.
- Ainda **não está provado** se `Environment::update` roda também em outras telas, como o mapa estratégico, que tem `WorldMapEnvironment` própria. A guarda `Game::environment == env` e o personagem não nulo seguem valendo.
- Depois disso: uma janela de teste com o mesmo roteiro.

## 7. Integridade

- A biblioteca x86-64 e os dois APKs têm o hash igual ao registrado no G6 (`logs/g62-inputs-after.sha256`).
- O jogo gravou o próprio progresso em `run/data/internal/data.fm`, pelas batalhas jogadas:
  - antes: `0b34f0bd…`, em `logs/g62-state-before.sha256`;
  - depois: `5b3ac862…`, em `logs/g62-state-after.sha256`.
- Anúncio "Free Supplies" recusado ("No Thanks") nas duas janelas. Nenhuma compra, anúncio ou tela de licença.
- NobleEngine, host e L1–L4 não foram tocados.
- Sem commit, push ou upload.

## 8. Segunda autorização (29/11): gancho em `Environment::update`

### O que mudou

Só `src/loader.cpp`, em `install_direct_look_hook`. Diff: `logs/g62-claude-loader-envhook.diff`.

- O gancho saiu de `TPSEnvironment::update` (0x11853b0). Essa função volta a ficar intacta na memória.
- O gancho foi instalado em **`Environment::update` (0xf54e40)**, pelo símbolo `_ZN11Environment6updateEv`.
  - O código confere os **17 bytes** do prólogo: `push rbp`, `push r15`, `push r14`, `push r13`, `push r12`, `push rbx` e `sub rsp,0xb8`.
  - A ponte recebe esses 17 bytes e depois `jmp [rip+0]` para `0xf54e40+17`.
  - No alvo ficam o `jmp [rip+0]` para o gancho (14 bytes) e 3 `nop` no resto do `sub` cortado.
  - Na cópia do arquivo, os 20 primeiros bytes conferem com o diagnóstico.
  - Uma varredura no binário não achou nenhum desvio (`call`/`jmp`/`jcc` rel32, ou rel8 dentro da função) que caia nos bytes 1 a 16 do prólogo.
  - O canário em +0x14 fica fora do trecho copiado.
- A chamada segue a ABI SysV: o gancho recebe o mesmo `env` em `rdi` e chama a ponte com ele.
- O que não mudou:
  - as guardas (`Game::environment == env`, personagem `env+0x8d0`, não pausado, modo PC);
  - o descarte do dx fora do contexto;
  - o `dy` descartado;
  - `rotateCharacterX` (0x11896c0) com duração 0;
  - a sensibilidade em `run/controls.ini`;
  - o HUD;
  - a volta ao `F_LOOK` se o gancho não for instalado.
- Não foi escrito nada em `player+0xc4`.

Executáveis:

| Executável | SHA-256 | Uso |
|---|---|---|
| `build/g62loader-run2-22aeadc8.exe` | `22aeadc8…78294` | cópia do executável da janela 2 |
| `build/g62loader.exe` | `565e4b52ab89eb60f97a5f3d39b192cb472e68bfbd283722b3d43087d0682d32` | janela 3 (atual). O `build.sh` rodou duas vezes com os mesmos fontes; a 1ª saída (`d625f394…`) foi sobrescrita pela 2ª antes da janela. |

### Teste: janela 3, uma única janela Skirmish

Arquivos: `logs/g62-run-3.log`, `logs/g62-run-3.stdout` (exit 0) e capturas `logs/g62-shots/run3-shot-00` a `07`.

O roteiro foi o mesmo das janelas 1 e 2, com o mesmo canal de teste (`look`). O mouse físico não foi usado. Também foi feito um movimento de volta para conferir o eixo.

| Item | Resultado | Evidência |
|---|---|---|
| Gancho instalado | Sim, em `Environment::update` | linha 13: `hooked Environment::update (…, 17-byte prologue)` |
| Gancho chamado na batalha | **Sim** | linha 21392: `update call #1`, com `env == Game::environment` e personagem não nulo |
| Gancho chamado fora da batalha | Não: nenhuma chamada no Hub nem nos menus antes da batalha | nenhuma linha `update call` antes de 54 s |
| Contexto de batalha | `why=0xc` (pausado e sem modo PC) na tela de entrada, `0x8` (sem modo PC) depois, `0x0` e `battle context ON` após o Tab | linhas 21392, 22772, 27044 e 27045 |
| Fora da batalha o mouse não acumula giro | **Sim.** No Hub, com o modo PC ligado, 2.000 px foram descartados. | `discarded outside battle context` (linha 16332 em diante); `direct_look_discarded=120` |
| Rotação contínua de 360° | **Não.** Depois de 2.600 px contínuos para a direita (4 s, sem pausas), o rumo do personagem e da câmera ficou o mesmo. A câmera só **inclinou para baixo** (`run3-shot-04` → `05`). | Depois de −300 px e −2.600 px, ela **inclinou para cima** até um limite (`run3-shot-06` e `07`). O rumo continuou o mesmo. |
| Sem `F_LOOK` | Sim: `input_events=10` (cliques e Tab), nenhum toque de olhar | linha `stats` |
| Sem salto de recentralização | Não houve salto; a inclinação mudou de forma contínua até o limite. Não se aplica ao giro, que não ocorreu. | capturas 04 a 07 |
| Mudanças aplicadas | `direct_look_applied=179` | linha `stats` |

### Causa

Desmontagem de `TPSEnvironment::rotateCharacterX` (0x11896c0) na cópia x86-64:

```
addss  0x974(%rdi), %xmm0   ; valor atual + delta
minss  %xmm0, %xmm2          ; limite máx (arg 3 = env+0xa08)
maxss  %xmm2, %xmm1          ; limite mín (arg 2 = env+0xa04)
movss  %xmm1, (env+0x974)    ; com duração 0, grava direto
```

- A função soma o delta a **`env+0x974`** e limita o resultado entre `env+0xa04` e `env+0xa08`.
- Um campo com limite inferior e superior é a inclinação vertical (rotação em torno do eixo X), não o giro.
- A janela confirma isso: o mouse para a direita inclina para baixo, para a esquerda inclina para cima, e o valor para no limite.
- O estudo (`NATIVE_INPUT_STUDY.md` §5) supôs que `rotateCharacterX` fosse o giro horizontal. Isso está errado.
- Entre os símbolos exportados de `TPSEnvironment` não há `rotateCharacterY` nem outra função de giro. Há apenas `turnAround`, `inputOnlyRotatesCamera` e `getRotationSpeedMultiplierForCharacter`.
- Por onde o giro horizontal do original passa ainda não foi investigado. Isso ficou fora do escopo desta etapa.

### Efeito no executável atual

- No modo PC, o movimento **horizontal** do mouse move a câmera na **vertical**, dentro dos limites do jogo.
- O giro horizontal pelo mouse não existe nesse executável.
- Fora do modo PC e com o HUD de toque, nada mudou.
- Para olhar com o mouse em batalha, o `g6loader.exe` continua sendo o executável que funciona.

## 9. Integridade (janela 3)

- A biblioteca x86-64 e os dois APKs têm o mesmo hash do G6 (`logs/g62-inputs-after-run3.sha256`).
- `run/controls.ini` não mudou.
- O jogo gravou o próprio progresso da batalha em `run/data/internal/data.fm`:
  - antes: `5b3ac862…`, em `logs/g62-state-before-run3.sha256`;
  - depois: `eb749f2e…`, em `logs/g62-state-after-run3.sha256`.
- Anúncio "Free Supplies" recusado ("No Thanks"). Nenhuma compra, anúncio ou tela de licença.
- NobleEngine, host e L1–L4 não foram tocados.
- Sem commit, push ou upload.

## 10. Decisão pedida

O ponto de gancho agora está certo, mas a função chamada não é a do giro. A instrução foi manter `rotateCharacterX`, então não troquei a função.

Opções:

- **(a) Usar o mesmo gancho para o pitch.** Mandar o `dy` (vertical) para `rotateCharacterX`, que já está provado na janela, e manter o giro horizontal pelo toque (`F_LOOK`, só com o `dx`).
  - Não há leitura nova do binário.
  - Pitch estava fora do escopo desta etapa e exige autorização.
- **(b) Investigar a função do giro horizontal.** Ler, só com leitura estática, o caminho de `Controls`/`TPSEnvironment` que trata o arrasto de olhar e acha o campo do rumo do personagem. Depois, uma janela de teste.
- **(c) Voltar ao `F_LOOK` do G6.** Desligar o gancho até haver uma decisão.

Recomendação: (b), com (a) junto se o pitch for autorizado. Enquanto não houver decisão, o executável de uso continua sendo o `g6loader.exe`.

## 11. Terceira autorização: olhar pelos acumuladores do original (janela 4)

### 11.1 O que mudou

- `src/loader.cpp`:
  - o gancho continua em `Environment::update` (0xf54e40), com o mesmo prólogo de 17 bytes;
  - ele não chama mais `rotateCharacterX`;
  - antes do `update` original, soma o movimento do mouse, em graus, a `env+0x760` (giro) e `env+0x75c` (inclinação);
  - quando `inputOnlyRotatesCamera()` (slot 0xc00 da vtable) é verdadeiro, soma a `env+0x9a8` e `env+0x9a4`, como o toque faz.
- Conversão:
  - graus = pixels × `mouse_look_sensitivity` × 57,2958;
  - o valor de `run/controls.ini` passa a ser lido como radianos por pixel;
  - com 0,0050, dá 0,2865 °/px.
- Sinais iguais aos do arrasto de toque em `Environment::onInput`:
  - giro = +dx, invertido se `Game3DEnvironment::inverseLookX` estiver ligado;
  - inclinação = −dy, invertida se `inverseLookY` estiver ligado.
- Guardas:
  - as cinco de antes continuam (ambiente válido, personagem válido, jogo não pausado, modo PC ligado, contexto recente);
  - o bit 16 agora exige os dois símbolos de inversão, no lugar de `rotateCharacterX`.
- `src/platform.cpp`: o `dy` passa a ser acumulado com as mesmas regras do `dx` (zerado fora do contexto, ao trocar de modo e quando o contexto cai).
- Nada é escrito no personagem (`+0xc4`). Quem aplica o giro é o próprio jogo, em `Environment::processAction` (ação 0x65), com o multiplicador do personagem e os limites de cobertura `a0c/a10`.
- Se o gancho não for instalado, o caminho de toque (`F_LOOK`) continua.
- O HUD não foi tocado.
- Diffs: `logs/g62-claude-loader-accum.diff` e `logs/g62-claude-platform-accum.diff`.
- `env+0x94b`: não é preciso ligar.
  - É a marca "dedo de olhar pressionado": liga no arrasto (`f54682`, `f5484b`) e desliga ao soltar (`f5435e`).
  - No `update` ela só decide se aplica a inércia do arrasto (`f55bb8`, `f55d05`) e um envio sem movimento (`f56b7a`).
  - A ação 0x65 é enviada sempre que os acumuladores não são zero.

### 11.2 Executáveis

| Arquivo | SHA-256 | Uso |
|---|---|---|
| `build/g62loader.exe` | `f94e29d71be8a7dcdbdc0e21d208d257f57da9ab04f0293a3023ee76273e17c6` | janela 4 (compilado uma vez) |
| `build/g62loader-run3-565e4b52.exe` | `565e4b52…2d32` | janela 3, preservado |

### 11.3 Janela 4 (`logs/g62-run-4.log`, uma janela Skirmish, código de saída 0)

O movimento do mouse veio pelo canal de teste do carregador (`look`), não do mouse físico.

| Passo | Resultado | Evidência |
|---|---|---|
| Hub, modo PC, 2000 px laterais e 300 px verticais | Hub sem mudança; movimento descartado (`direct_look_discarded=120`) | `run4-shot-01` |
| Batalha, Tab | `battle context ON` | log 88,74 s |
| +628 px (≈180°) | personagem virado para o lado oposto (muro e mar) | `run4-shot-04` → `05` |
| +628 px (total 1256 px) | mais um giro, rumo diferente do inicial | `run4-shot-06` |
| +2600 px contínuos em 4 s | giro livre, sem parada nem salto | `run4-shot-07` |
| −250 px vertical (mouse para cima) | câmera inclinou para baixo | `run4-shot-08` |
| +600 px vertical (mouse para baixo) | câmera inclinou para cima e parou no limite | `run4-shot-09` |
| −2600 px contínuos | voltou **exatamente** à vista de `run4-shot-06` (mesmo total líquido de +1256 px), sem deriva | `run4-shot-10` |

Totais no log:

- `direct_look_applied=283`.
- `input_events=10`: todos são cliques de menu (id 9); nenhum toque de olhar (`F_LOOK`, id 2).
- O ramo "só câmera" (`0x9a4/0x9a8`) não foi usado nesta batalha.
- Ao fim, `battle context OFF`.

## 12. Pendências

- **Limite em cobertura: não testado em janela.** O herói não foi levado a uma cobertura. O limite vem do próprio jogo (`a0c/a10` em `Environment::update`, `f568af`); falta demonstrá-lo.
- **Escala:**
  - 1256 px deveriam dar 360° pela conversão, mas a vista não voltou à inicial;
  - o fator de `getRotationSpeedMultiplierForCharacter` (slot 0xc08) e a unidade exata do rumo não foram medidos;
  - o giro é contínuo e sem limite;
  - ajustar a sensibilidade fica para depois.
- **Sentido vertical:**
  - segue a regra do toque (mouse para cima inclina para baixo);
  - no PC o costume é o inverso;
  - a opção de inverter (`inverseLookY`) do próprio jogo troca isso;
  - mudar o padrão é decisão.
- `run4-shot-02` é a tela "TO BATTLE!"; `run4-shot-00` é o anúncio recusado.

## 13. Integridade (janela 4)

- A biblioteca x86-64 e os dois APKs têm o mesmo hash da janela 3 (`logs/g62-inputs-after-run4.sha256`).
- `run/controls.ini` não mudou.
- O jogo gravou o próprio progresso em `run/data/internal/data.fm`:
  - antes: `eb749f2e…`;
  - depois: `f76e38af…`;
  - registros em `logs/g62-state-before-run4.sha256` e `logs/g62-state-after-run4.sha256`.
- Anúncio "Free Supplies" recusado. Nenhuma compra, anúncio aceito ou tela de licença.
- Nada foi escrito em `personagem+0xc4`.
- NobleEngine, host e L1–L4 não foram tocados.
- Sem commit, push ou upload.

## 14. Quarta autorização (29/11): inversão vertical e sensibilidade

### 14.1 O que o jogo original já oferece

Só leitura, `llvm-objdump` na cópia x86-64 (`51AB41BE…`, igual):

- `Player::Player` registra três propriedades salvas no perfil (`data.fm`):
  - `sensitivity` → `Game3DEnvironment::sensitivity`, padrão 1,0;
  - `inverseLookX` e `inverseLookY` → os globais de mesmo nome (código em `f1cbf1`–`f1cdda`).
- `OptionsList::addOptionsFor` (0x1057970) põe na aba **CONTROLS** das Opções nativas:
  - um controle deslizante "Sensitivity" de 0,25 a 4 (constantes `0x820cb8` e `0x820bf4`), **sem número na tela**;
  - os botões "Look: Inverse X" e "Look: Inverse Y".
- Caminho nativo: engrenagem do Hub → OPTIONS → CONTROLS. Conferido em janela (janela 5, só exploração; capturas não guardadas).
- Esses valores só agem no arrasto de toque (`Environment::onInput`, `f54682`–`f54c76`):
  - o arrasto é multiplicado por `sensitivity`;
  - `inverseLookX`/`inverseLookY` trocam os sinais.
- O olhar direto (gancho em `Environment::update`) já não usava `sensitivity`; usava `inverseLookY` com o sinal do toque.

**Por que o painel do carregador.** A tela nativa não mostra o valor da sensibilidade, que é um requisito. Além disso, a convenção do `inverseLookY` é a do toque: desligado, mouse para cima abaixa a câmera. Usar o botão nativo como fonte da inversão no PC faria "desligado" significar coisas diferentes no toque e no mouse. Por isso as duas opções ficam no painel do carregador. A tela nativa não foi alterada; continua valendo só para o toque.

### 14.2 O que mudou (`src/loader.cpp`, `src/platform.cpp`, `build.sh`)

Diffs em `logs/g62-claude-loader-settings.diff`, `logs/g62-claude-platform-settings.diff` e `logs/g62-claude-build-settings.diff`.

- **Fonte única da inversão vertical: `invert_look_y` do carregador.**
  - No gancho, a inclinação passou a ser `dy × k × (invert_look_y ? −1 : +1)`.
  - Um acumulador positivo abaixa a câmera. Por isso, desligado, mouse para cima (`dy < 0`) levanta a câmera, e ligado a abaixa.
  - O `inverseLookY` do jogo não é mais lido pelo olhar direto. Os dois não se combinam, e o botão do painel não pode ser anulado pelo do jogo.
- **Eixo X sem mudança:** `yaw = dx × k × (inverseLookX ? −1 : +1)`, como na janela 4.
- **Sensibilidade:**
  - `k = mouse_look_sensitivity × 57,2958` (radianos por pixel → graus), igual nos dois eixos;
  - lida a cada quadro (valor atômico), então muda sem reiniciar.
- **Painel (F10):** janela Win32 própria do carregador, sobre o jogo, com:
  - caixa "Inverter mira vertical";
  - controle deslizante "Sensibilidade do mouse" com o valor e o equivalente em graus por pixel;
  - linha com mínimo, máximo, passo e padrão;
  - botão "Fechar (F10 / Esc)".
- **Faixa da sensibilidade** (valor em radianos por pixel):

  | | rad/px | graus/px |
  |---|---|---|
  | mínimo | 0,0010 | 0,06 |
  | máximo | 0,0200 | 1,15 |
  | passo | 0,0005 | — |
  | padrão | 0,0050 | 0,29 |

  - O padrão é o valor usado desde a janela 4.
  - O valor salvo é mostrado sem ser reescrito ao abrir. Um valor fora da grade só muda quando o jogador move o controle.
  - Nenhuma volta de 360° por quantidade fixa de pixels foi imposta.
- **Mouse com o painel aberto:**
  - ao abrir, o modo PC é suspenso: cursor solto e visível, toques virtuais soltos, deltas pendentes zerados;
  - a janela do jogo fica desabilitada, então cliques fora do painel não viram toque nem tiro;
  - o movimento do mouse é ignorado pelo olhar.
- **Ao fechar** (F10, Esc, botão ou X):
  - os deltas pendentes são descartados;
  - o modo PC volta se estava ligado, com o cursor preso de novo.
- **Persistência** (`save_pref`):
  - reescreve só a linha `mouse_look_sensitivity` ou `invert_look_y` de `run/controls.ini`;
  - acrescenta a linha se faltar;
  - mantém todas as outras linhas como estão (teclas, `look_sensitivity`, comentário);
  - a sensibilidade é salva ao soltar o controle; a inversão, a cada clique.
- O HUD e o caminho de toque (fallback `F_LOOK`) não foram mexidos.
- **Comandos de teste novos no canal `--cmd-file`:** `focus`, `osmove dx dy s`, `oskey TECLA`, `osclick x y` e `osdrag x1 y1 x2 y2 s`.
  - Todos usam `SendInput`, ou seja, entrada do sistema operacional e não mensagem postada.
  - O movimento chega pelo Raw Input como o de um mouse, e o foco e o painel reagem como a um mouse real.
- `build.sh` liga `-lcomctl32`, para o controle deslizante.

### 14.3 Como abrir

1. Rode `./build/g62loader.exe` a partir de `loader-spike/`.
2. Em qualquer tela (Hub, mapa ou batalha), aperte **F10**. Funciona com ou sem o modo PC (Tab).
3. Clique na caixa ou arraste o controle; as setas do teclado também movem o controle (Tab troca o foco).
4. Feche com **F10**, **Esc** ou "Fechar".

A batalha **não pausa** enquanto o painel está aberto. A pausa do jogo continua na engrenagem do HUD.

### 14.4 Executável

| Arquivo | SHA-256 | Uso |
|---|---|---|
| `build/g62loader.exe` | `c74f635e4756bd2733d5186725cc283c1bab7a08308c58d1c8c4a3048db06315` | janelas 6 e 7 (o executável testado) |
| `build/g62loader-settings-c74f635e.exe` | igual | cópia preservada |

**Erro meu:**

- O `build.sh` sobrescreveu o `g62loader.exe` da janela 4 (`f94e29d7…`) antes de eu copiá-lo; esse executável não existe mais.
- Os fontes dele estão em `logs/g62-src-run4/`.
- Uma recompilação a partir deles deu `94051257…`, não idêntico; foi apagada para não confundir.
- O resultado da janela 4 continua registrado, mas não pode mais ser reproduzido com aquele arquivo exato.

## 15. Teste em janela

Na janela 5 (exploração, executável da janela 4) só abri as Opções nativas. Nas janelas 6 e 7 usei o executável `c74f635e…`, 1280×720.

**Entrada:**

- toda a entrada de mouse e teclado foi do sistema operacional (`SendInput`): movimento relativo no Raw Input, cliques e arrastos reais no painel, Tab e F10 como teclas;
- o jogo estava em primeiro plano (`focus -> foreground is game window: 1`);
- **não foi a mão de uma pessoa num mouse físico**; esse teste continua pendente (§16).

**Janela 6** (`logs/g62-run-6.log`, código 0): mapa estratégico → "TO BATTLE!" → batalha, modo PC pela tecla Tab real.

| Etapa | Entrada | Resultado | Capturas `logs/g62-shots/` |
|---|---|---|---|
| Inversão desligada | mouse 250 px para cima | câmera levantou (horizonte desceu) | `run6-shot-06` → `07` |
| | 500 px para baixo | câmera abaixou | `07` → `08` |
| | 300 px para o lado e volta | girou e voltou à mesma vista | `09`, `10` |
| Painel aberto (F10) | — | valor 0,0050, caixa desmarcada | `run6-desk-01-panel-open` |
| | mouse 400/−200 px com o painel aberto | a câmera não mexeu | `run6-shot-11` → `12` |
| | clique real na caixa | `invert_look_y = 1` salvo (16 linhas mantidas) | `run6-desk-02-invert-on` |
| | fechar com F10 | modo PC volta, deltas descartados, mira sem salto | `12` → `13` |
| Inversão ligada | mouse 250 px para cima | câmera abaixou (horizonte subiu) | `13` → `14` |
| | 500 px para baixo | câmera levantou | `14` → `15` |
| | 300 px para o lado e volta | **mesmo sentido de antes**: X não mudou | `16`, `17` |
| Sensibilidade baixa | arrasto real até a ponta esquerda | 0,0010, aplicado e salvo | `run6-desk-03-sens-min` |
| | 150 px lateral; 60 px vertical | giro e inclinação pequenos | `18` → `19` → `20` |
| Sensibilidade alta | arrasto real para a direita | parou em 0,0190 (o arrasto terminou fora do controle) | — |
| | os mesmos 150 px; 60 px | giro de cerca de meia volta e inclinação forte, sem reiniciar | `21` → `22` → `23` |

- Fim da janela 6: `direct_look_applied=245`, `direct_look_discarded=0`.
- `run/controls.ini` ficou com `mouse_look_sensitivity = 0.0190` e `invert_look_y = 1`, mais as 14 linhas anteriores intactas.

**Janela 7** (`logs/g62-run-7.log`, código 0), reinício:

- o log de carga mostra `mouse_look_sensitivity=0.0190 invert_look_y=1`;
- F10 no Hub abriu o painel com a caixa marcada e o controle em 0,0190 (`run7-desk-01-reopened`): **os dois valores foram preservados**;
- pelo teclado, setas no controle:
  - subiu até **0,0200**, o máximo confirmado;
  - depois desceu até o mínimo e voltou ao padrão 0,0050;
- a caixa foi desmarcada com o mouse (`run7-desk-02-defaults-restored`);
- fechado com Esc;
- o arquivo terminou com o padrão (0,0050, não invertido).

Só as capturas da área de trabalho mostram o painel: a captura interna do jogo lê apenas a imagem 3D.

## 16. Demonstrado e pendente

Demonstrado (entrada do sistema operacional, em janela):

- **Inversão:**
  - padrão PC: com a opção desligada, para cima levanta e para baixo abaixa;
  - ligada, o vertical inverte;
  - o eixo X é igual nos dois estados.
- **Sensibilidade:**
  - baixa e alta mudam os dois eixos na hora, sem reiniciar;
  - o valor fica visível no painel;
  - mínimo 0,0010 e máximo 0,0200 alcançados.
- **Mouse com o painel aberto:** opera o painel, a câmera não gira, e ao fechar a mira não salta.
- **Persistência:** os dois valores voltam após reiniciar, e as demais linhas do `controls.ini` são mantidas.

Pendente:

- **Teste com a mão num mouse físico.** Foi usado `SendInput`, que passa pelo mesmo Raw Input, mas não é um dispositivo. Para o teste manual:
  1. abra o jogo e entre numa batalha;
  2. Tab para o modo PC;
  3. confira para cima/baixo;
  4. F10, marque a caixa, feche e confira de novo;
  5. teste o controle deslizante nas pontas.
- **Limite em cobertura: continua não testado** (o herói não foi levado a uma cobertura).
- **A batalha não pausa** com o painel aberto. Não houve dano ao herói nesta janela, mas o painel não protege de ataques. Pausar automaticamente seria uma mudança de comportamento: é decisão.
- **Opções nativas** "Sensitivity" e "Look: Inverse Y" continuam no jogo e valem só para o toque. Para quem joga no PC, existem dois lugares com nomes parecidos. Ocultar ou religar as opções nativas exigiria mexer na tela do original e não foi feito.
- A escala exata do giro (§12) não mudou nem foi medida.

## 17. Integridade (janelas 5–7)

- A biblioteca x86-64 e os dois APKs têm o mesmo hash de antes (`sha256sum -c logs/g62-inputs-after-run4.sha256`: 3 OK).
- `run/data/internal/data.fm` foi gravado pelo próprio jogo (progresso e autosave):
  - antes da janela 6: `4a456b47…`;
  - depois da 6: `66a8730b…`;
  - depois da 7: `8a6aa153…`;
  - registros em `logs/g62-state-*-run6.sha256` e `logs/g62-state-after-run7.sha256`.
  - antes da janela 5 o arquivo já estava em `d0fcebda…` (diferente do fim da janela 4, `f76e38af…`); a janela 5 o levou a `4a456b47…`.
- `run/controls.ini`:
  - antes: `3231a0c9…`;
  - no fim: `6519ab0a…`;
  - diferença: só a linha nova `invert_look_y = 0`.
- Anúncio "Free Supplies" recusado nas janelas 5, 6 e 7. Nenhuma compra, licença ou verificação de integridade apareceu.
- Nada foi escrito em `personagem+0xc4`.
- Sem controle virtual, HUD oculto, menus estratégicos ou remapeamento.
- NobleEngine, host e L1–L4 não foram tocados.
- Sem commit, push ou upload.

## 18. Quinta autorização (29/11): as configurações no menu do jogo

O pedido: a sensibilidade e a inversão vertical devem ficar no menu do próprio jogo (engrenagem → OPTIONS → CONTROLS), e não num painel separado. O painel F10 dos §§14–17 não atendia e foi retirado.

### 18.1 Como o menu nativo carrega, altera e salva (só leitura)

Fonte: `llvm-objdump` na cópia x86-64 (`51AB41BE…`, igual).

- **Carga e gravação:**
  - `Player::Player` registra as propriedades do perfil `sensitivity` (float, padrão 1,0), `inverseLookX` e `inverseLookY` (int);
  - cada uma recebe o endereço do global correspondente (`Game3DEnvironment::sensitivity`, `inverseLookX`, `inverseLookY`), em `f1cbf1`–`f1cdda`;
  - o perfil lido de `data.fm` preenche esses globais, e a gravação do perfil os lê.
- **Alteração:** `OptionsList::addOptionsFor` (0x1057970) cria os controles da aba CONTROLS e passa a eles o mesmo endereço:
  - o controle deslizante SENSITIVITY (método 0xcf0) usa a faixa 0,25–4;
  - os botões LOOK: INVERSE X/Y usam o método 0xcc0.
  - Mexer no menu escreve direto no global.
- **Uso pelo jogo:** só no arrasto de toque (`Environment::onInput`): o arrasto é multiplicado por `sensitivity`, e `inverseLookX/Y` trocam os sinais.
- **Viabilidade:**
  - o carregador já resolve os símbolos da biblioteca carregada na memória;
  - basta o gancho existente ler os três globais a cada quadro;
  - nada é escrito no APK nem na biblioteca no disco, e nenhum código do menu é alterado.

### 18.2 Decisão: reaproveitar os dois controles nativos

- Os mesmos nomes valem para o toque e para o mouse, cada um com a convenção do seu dispositivo:
  - SENSITIVITY multiplica os dois;
  - LOOK: INVERSE Y "desligado" quer dizer "sentido normal do dispositivo". No mouse, para cima olha para cima. No toque, o arrasto segue a regra original do jogo, que não foi tocada.
- Não há dupla aplicação: o gancho do mouse aplica a inversão uma vez, e o toque segue pelo caminho original, que não passa pelo gancho.
- **Efeito compartilhado (registrado):** quem liga LOOK: INVERSE Y para o mouse também inverte o arrasto de toque, e a SENSITIVITY vale para os dois.
  - Avaliei que isso não mistura indevidamente: é a mesma preferência do jogador (inverter / velocidade), e o toque só é usado fora do modo PC.
  - Se quiser preferências separadas para toque e mouse, o próximo caminho seria acrescentar controles de PC à própria tela CONTROLS pelo carregador. Isso não foi feito.

### 18.3 O que mudou no código

Diffs contra a build `c74f635e…`: `logs/g62-claude-loader-native.diff`, `logs/g62-claude-platform-native.diff` e `logs/g62-claude-build-native.diff`. Os fontes da build `c74f635e…` estão preservados em `logs/g62-src-settings-c74f635e/`.

- **Gancho (`loader.cpp`):**
  - resolve também `_ZN17Game3DEnvironment11sensitivityE`;
  - a cada quadro: `k = 0,005 rad/px × SENSITIVITY × 57,2958` (graus por pixel), nos dois eixos;
  - inclinação `= dy × k × (INVERSE Y ? −1 : +1)`, e um acumulador positivo abaixa a câmera;
  - giro sem mudança (`inverseLookX`, como na janela 4);
  - o log `G6.2 native settings in use: …` registra cada valor novo.
- **Faixa efetiva (vem do menu, não foi escolhida por mim):**

  | SENSITIVITY | rad/px | graus/px |
  |---|---|---|
  | 0,25 (mínimo) | 0,00125 | 0,07 |
  | 1,0 (padrão do jogo) | 0,005 | 0,29 |
  | 4,0 (máximo) | 0,02 | 1,15 |

  - O passo é o do controle nativo, contínuo.
  - O padrão 1,0 dá os mesmos 0,005 rad/px da janela 4.
- **Fonte única:**
  - `mouse_look_sensitivity` e `invert_look_y` de `run/controls.ini` não são mais lidas;
  - na carga, o log diz que foram ignoradas;
  - o painel deixou de gravá-las.
  - As duas linhas antigas continuam no arquivo, inertes. Não apaguei, para não mexer no arquivo do usuário; um `bind` futuro reescreve o arquivo sem elas.
- **Painel F10 retirado** só na build final, depois da validação da build intermediária: código do painel, `save_pref`, a tecla F10 e o `-lcomctl32` do `build.sh`.
- **Sem salto ao abrir ou fechar o menu:**
  - para usar o menu, o jogador sai do modo PC (Esc). Fora do modo PC e com o jogo pausado, o gancho fica sem contexto e o movimento é descartado;
  - ao voltar com Tab, os deltas pendentes são zerados (comportamento já existente).
- HUD e toque não foram mexidos.
- Os comandos de teste `focus`, `osmove`, `oskey`, `osclick` e `osdrag` (§14) continuam.

### 18.4 Executáveis

| Arquivo | SHA-256 | Uso |
|---|---|---|
| `build/g62loader-settings-c74f635e.exe` | `c74f635e4756bd2733d5186725cc283c1bab7a08308c58d1c8c4a3048db06315` | painel F10 (janelas 6 e 7), preservado |
| `build/g62loader-native-d7508d94.exe` | `d7508d9482e5e2c791c1706219bb15f6674559f6828e6df3004aa196775512bf` | build A: valores nativos, painel ainda no código mas sem efeito na mira (janelas 8 e 9) |
| `build/g62loader.exe` = `build/g62loader-native-final-fd676fe5.exe` | `fd676fe5573d9031f4657c78e130ed82f73765155acaa1df87179f3517196b38` | build final sem o painel (janela 10) |

Na build A o painel F10 ainda existia, mas a mira não lia mais os valores dele, e ele não foi usado nos testes.

## 19. Caminho no menu

- **No Hub:**
  1. engrenagem (canto superior direito);
  2. OPTIONS;
  3. aba CONTROLS;
  4. SENSITIVITY (segunda linha);
  5. rolar a lista para baixo até LOOK: INVERSE Y (última linha);
  6. CONTINUE e depois RESUME para sair.
- **Na batalha:**
  1. Esc (sai do modo PC);
  2. emblema no canto superior esquerdo (abre a vista de comando);
  3. engrenagem (canto superior direito);
  4. OPTIONS → CONTROLS. Na batalha há uma linha a mais no topo (USER INTERFACE), então SENSITIVITY fica na terceira linha;
  5. CONTINUE, RESUME e X para voltar à vista do herói;
  6. Tab volta ao modo PC.
- O Esc sozinho não pausa a batalha.

## 20. Teste em janela

**Entrada:**

- toda a entrada foi do sistema operacional (`SendInput`): cliques e arrastos reais do cursor no menu, movimento relativo no Raw Input e teclas Tab e Esc;
- o menu do jogo recebeu esses cliques pelo caminho normal de toque do carregador;
- **não foi a mão de uma pessoa num mouse físico.** Esse teste continua pendente.
- Os cliques de navegação até a batalha (anúncio, mapa, TO BATTLE) foram mensagens postadas, como nas janelas anteriores.
- 1280×720; todas as janelas fecharam com código 0.

| Janela | Build | O que foi feito | Resultado | Capturas `logs/g62-shots/` |
|---|---|---|---|---|
| 8 | `d7508d94…` | Hub → engrenagem → OPTIONS → CONTROLS: SENSITIVITY arrastado até o mínimo, LOOK: INVERSE Y ligado | o menu mostra os valores | `run8-shot-01`–`03` |
| 8 | | batalha, Tab, mouse 200 px para cima e 400 px para baixo | invertido: para cima olhou para baixo, para baixo olhou para cima; log `SENSITIVITY=0.250 (0.00125 rad/px) INVERSE Y=ON` | `06` → `07` → `08` |
| 8 | | 400 px para o lado e volta, sensibilidade baixa | giro curto e volta | `09`, `10` |
| 8 | | na batalha: Esc → emblema → engrenagem → OPTIONS → CONTROLS; SENSITIVITY no máximo, INVERSE Y desligado | log `SENSITIVITY=4.000 (0.02000 rad/px) INVERSE Y=OFF` | `15`–`19` |
| 8 | | fechar o menu e Tab | a vista não mudou (sem salto) | `20` → `21` |
| 8 | | 40 px para cima, 80 px para baixo | para cima olhou para cima, para baixo olhou para baixo | `21` → `22` → `23` |
| 8 | | 150 px para o lado e volta, sensibilidade alta | giro grande e volta; com 400 px na baixa o giro foi curto | `24`, `25` |
| 9 | `d7508d94…` | reinício: Hub → CONTROLS | SENSITIVITY continua no máximo (persistiu) | `run9-shot-00` |
| 9 | | INVERSE Y ligado; batalha **sem modo PC**, arrasto com o botão do mouse (toque) para o lado e para cima | o toque gira e inclina a câmera; `direct_look_applied=0` | `run9-shot-01`, `03`–`05` |
| 10 | `fd676fe5…` (final) | reinício: F10 no Hub | não abriu nada (nenhum painel no log nem na tela) | `run10-shot-00` |
| 10 | | CONTROLS | LOOK: INVERSE Y ligado na janela 9 continua ligado (persistiu) | `run10-shot-01` |
| 10 | | INVERSE Y desligado, SENSITIVITY de volta ao padrão | log `SENSITIVITY=1.000 (0.00500 rad/px) INVERSE Y=OFF` | `02`, `03` |
| 10 | | batalha, Tab, mouse 150 px para cima | câmera levantou | `04` → `05` |
| 10 | | 300 px para o lado | girou | `06` |

- Na janela 8, a última tentativa de reabrir o menu (para religar a inversão antes de fechar) não abriu o menu: o clique caiu na vista de comando. Por isso a persistência da inversão foi demonstrada entre as janelas 9 e 10.
- Logs: `logs/g62-run-8.log`, `-9.log` e `-10.log`, com os roteiros `logs/g62-run8/9/10.cmd.taken`.

## 21. Demonstrado, pendente e integridade

Demonstrado (entrada do sistema operacional, em janela):

- **Menu:** as duas opções foram alteradas pelo menu do jogo, entrando pela engrenagem (Hub e batalha), sem F10.
- **Inversão:** desligada, para cima olha para cima; ligada, para cima olha para baixo. O eixo X não mudou.
- **Sensibilidade:** baixa e alta mudam os dois eixos sem reiniciar, e o valor aplicado aparece no log.
- **Sem salto:** abrir e fechar o menu não girou nem deu salto na mira.
- **Persistência:** SENSITIVITY e INVERSE Y foram preservados ao reiniciar, pelo perfil do próprio jogo.
- **Toque:** continua funcionando fora do modo PC.
- **F10:** na build final, não faz nada.

Pendente:

- **Teste com mouse físico pelo usuário.** Passos:
  1. abra o jogo;
  2. engrenagem → OPTIONS → CONTROLS, altere as duas opções;
  3. entre numa batalha, Tab, e confira cima/baixo e a velocidade.
- **Limite em cobertura:** continua não testado.
- **Efeito compartilhado com o toque:** a inversão e a sensibilidade valem para o toque e para o mouse (§18.2). Preferências separadas seriam outra mudança.
- O controle nativo não mostra o número da sensibilidade; o valor exato só aparece no log do carregador.
- As duas linhas antigas e inertes em `run/controls.ini` (`mouse_look_sensitivity`, `invert_look_y`) ficaram no arquivo.
- A escala exata do giro (§12) não foi medida.

Integridade:

- A biblioteca x86-64 e os dois APKs têm o mesmo hash (`sha256sum -c logs/g62-inputs-after-run4.sha256`: 3 OK).
- `run/data/internal/data.fm` é o perfil, onde o jogo grava os valores do menu e o progresso:
  - antes da janela 8: `66a8730b…`;
  - depois da 8: `f14d5e26…`;
  - depois da 9: `0053dd68…`;
  - depois da 10: `3fd5be9c…`;
  - registros em `logs/g62-state-*-run8/9/10.sha256`.
- `run/controls.ini` não mudou nas janelas 8–10 (`6519ab0a…`).
- No fim, os valores do menu voltaram aos de antes do teste: SENSITIVITY 1,0, LOOK: INVERSE Y desligado.
- Anúncio recusado. Nenhuma compra, licença ou verificação de integridade apareceu.
- Nada foi escrito em `personagem+0xc4`.
- Sem controle virtual, HUD oculto, menus estratégicos ou remapeamento.
- NobleEngine, host e L1–L4 não foram tocados.
- Sem commit, push ou upload.


## 22. Sexta autorização (29/11): cursor preso e giro rápido no modo PC

O teste do usuário com mouse físico mostrou dois problemas na build `fd676fe5…`:
- em terceira pessoa, o cursor continuava visível e podia sair da janela; um clique para atirar ou mirar fora dela tirava o foco do jogo;
- o Shift virava a câmera para trás.

A build `fd676fe5…` foi preservada antes de compilar (`build/g62loader-native-final-fd676fe5.exe`, fontes em `logs/g62-src-native-final-fd676fe5/`).

### 22.1 Causa do cursor solto

Na build anterior, o cursor só era escondido e preso no momento em que o Tab ligava o modo PC, e só se a janela estivesse em foco. Depois disso, nada o prendia de novo:
- ao perder o foco (Alt+Tab, outra janela), ele era solto e não voltava a ser preso ao retornar;
- o Windows desfaz o `ClipCursor` em vários eventos (troca de janela, mover ou redimensionar), e o carregador não o restaurava;
- ao ligar o modo PC com a janela fora de foco, ele nunca era preso.

### 22.2 Correção do cursor (`src/platform.cpp`)

O estado é reavaliado a cada volta do laço de mensagens (`cursor_update`). O cursor fica **escondido e preso à área cliente** só quando, ao mesmo tempo:
- o modo PC está ligado;
- a janela está em primeiro plano e não minimizada;
- o herói está sob controle em terceira pessoa. O critério é o contexto já usado pelo olhar direto: o gancho em `Environment::update` viu, nos últimos 250 ms, a batalha ativa, sem pausa e com personagem.

Nos demais casos ele fica **visível e livre**: menus, pausa, tutoriais, Hub, mapa, modo PC desligado (Tab ou Esc), Alt+Tab, outra janela, minimizado e fechamento. O fechamento solta o cursor tanto pela janela quanto pelo comando `quit`.

Outros pontos:
- O retângulo do `ClipCursor` é conferido e reaplicado se o sistema o mudou.
- `WM_SETCURSOR` não mostra cursor na área cliente enquanto ele está preso.
- Ao prender ou soltar, os movimentos de mouse acumulados são **descartados**. Enquanto o cursor não está preso, o mouse não move a mira (log `discarded while the cursor is not captured`). Assim não há salto ao voltar de Alt+Tab ou de um menu.
- Ao perder o foco, teclas e botões seguros são soltos (dedos virtuais levantados), porque o aviso de tecla solta não chega com a janela fora de foco.
- O olhar continua relativo (Raw Input). Os cliques de tiro e mira continuam iguais. A recentralização do dedo virtual não voltou.

### 22.3 Origem do giro para trás (leitura estática da biblioteca x86-64, `51AB41BE…`)

- O giro de 180° do original é `TPSEnvironment::turnAround` (0x1185340). Ele enfileira a `GameAction` 0x6e (`Game3DEnvironment::turnAroundAction`).
- Ele é chamado por três caminhos, todos pelo slot virtual 0xa60:
  1. **Toque duplo na tela**, fora dos controles, com `Player::quickTurnEnabled`. É a opção **QUICK TURN** em OPTIONS → CONTROLS, padrão ligada. Caminho: `Environment::onInput` 0xf5498c → 0xf54ac6 → `call *0xa60` em 0xf54b5d.
  2. **Deslizar para baixo**, com `TPSEnvironment::swipeDownToTurnAround` (0xf54a06 → 0xf5457b).
  3. **Toque duplo no joystick de movimento**: `GameMoveStick::onTap` (0x1129ed0) com contagem 2 dispara o evento 0x16a80. O construtor de `TPSEnvironment` liga esse evento a `turnAround` pelo ponteiro de membro virtual 0xa61 (constante em 0x824bd0). Vale enquanto `TPSEnvironment::doubleTapMoveStickToTurnAround` está ligado (padrão 1).
- Os comandos de PC do carregador viram toques nos controles de toque do jogo:
  - Shift = toque no botão de correr (50,410), que o jogo trata em `Controls::onRun` (ação 0xc8);
  - Espaço = toque duplo em (640,300);
  - WASD = dedo no joystick.
  
  Dois toques seguidos dentro da janela de toque duplo do jogo podem disparar o giro pelos caminhos 1 ou 3. Exemplos: dois Shift, ou Shift fora do botão, ou W e logo depois Shift.
- O Shift **não chega ao jogo por outro caminho**. O carregador só repassa Esc e Enter como teclas Android (`AKEYCODE_BACK`/`ENTER`); todas as outras teclas, incluindo o Shift, viram só as ações do `controls.ini`.
- **Não reproduzi o giro com entrada simulada** (§23). A cadeia acima vem da leitura do binário; qual dos caminhos disparou no teste do usuário não foi confirmado em janela.

### 22.4 Correção do giro (`src/loader.cpp`)

- Os dois slots de vtable que apontam para `TPSEnvironment::turnAround` (imagem+0x15c1480, vtable de `Environment`, e imagem+0x1692bb0) foram redirecionados **só na memória** para `hook_turn_around`.
- No modo PC, o comando é ignorado (log `G6.2 quick turn: ignored in PC mode`, com a origem). Fora do modo PC, o original roda sem mudança.
- Os três caminhos passam pelo slot, então todos ficam desligados no modo PC, não só a associação com o Shift.
- A opção nativa QUICK TURN e as duas globais do perfil **não são alteradas**. Mudar o valor na memória poderia ser gravado no `data.fm` pelo salvamento automático.
- O carregador não expunha nenhuma opção de giro rápido; não havia o que retirar do `controls.ini`.
- O Shift continua como `run` (toque no botão de correr do jogo). Não foi criado mapeamento novo.

### 22.5 Builds

| Build | SHA-256 | Papel |
|---|---|---|
| `build/g62loader-native-final-fd676fe5.exe` | `fd676fe5573d9031f4657c78e130ed82f73765155acaa1df87179f3517196b38` | anterior, preservada |
| `build/g62loader.exe` = `build/g62loader-cursor-da439506.exe` | `da4395064c1789ba6492004d2e256a8866d963b985a191dc9877b1e57648b1e4` | **testada nas janelas 11 e 12 (final)** |

- Diffs: `logs/g62-claude-loader-cursor.diff` e `logs/g62-claude-platform-cursor.diff`.
- Fontes da build `da439506…`: `logs/g62-src-cursor-da439506/`.
- `build.sh` e `shims.cpp` não mudaram.

## 23. Teste em janela (janelas 11 e 12, 29/11, build `da439506…`)

Toda a entrada foi **simulada no nível do sistema operacional**: `SendInput`, `keybd_event` e `mouse_event`, por PowerShell ou pelo canal de teste. **Não foi mouse físico.** O problema do clique só pode ser dado como resolvido depois que o usuário repetir o teste que o revelou.

O estado do cursor foi lido de fora do jogo com `GetCursorInfo`, `GetClipCursor` e a janela em primeiro plano (`logs/g62-run12-cursor-probe.txt`).

- **Janela 11** (`logs/g62-run-11.log`, exit 0): a sessão bateu o limite de 25 min antes dos testes principais. Ela mostrou só:
  - os 2 slots redirecionados;
  - no Hub com o modo PC ligado, o cursor visível e livre;
  - no início da batalha (tutorial, pausa), o cursor livre.
- **Janela 12** (`logs/g62-run-12.log`, exit 0, Skirmish): resultados na tabela abaixo.

| Teste | Resultado | Evidência |
|---|---|---|
| Modo PC na batalha | O cursor foi **escondido e preso** à área cliente (68,91–1348,811). | log 120,96 s; probe `cursor_showing=0`, `clip=68,91-1348,811` |
| Mouse em todas as direções (+4000 x; −4000/+3000; +2000/−6000) | O cursor parou nas bordas da área cliente e não saiu da janela. A mira girou. | probe (posições 1347,810 / 68,810 / 1347,91); `direct_look #…`; `run12-shot-05..08` |
| 12 cliques esquerdos e 6 direitos (500 ms) | 12 `fire down` e 6 `aim down`. O jogo continuou em primeiro plano em todos: `lost_focus_count=0`. | probe e log |
| Tutorial no meio da batalha (pausa) | Cursor solto ao pausar (201,06 s) e preso de novo ao retomar (207,12 s). | log |
| Alt+Tab | O foco foi para outra janela, o cursor ficou visível e livre e chegou a 1919 px, fora do jogo. | probe `foreground=Code`; log 285,50 s |
| Mouse 1500 px com outra janela em foco, depois volta ao jogo | O cursor foi preso de novo. **Sem salto de mira** entre as capturas de antes e depois. | log 288,26 s; `run12-shot-20` × `run12-shot-21` |
| Esc → emblema → engrenagem → OPTIONS → CONTROLS | O cursor ficou visível nos menus. CONTROLS abriu com SENSITIVITY e LOOK: INVERSE X/Y; a opção nativa QUICK TURN está lá, ligada e não alterada. | probe `cursor_showing=1`; `run12-shot-22`, `run12-shot-26`. Na batalha, OPTIONS do menu de pausa fica em (640,362). |
| Volta à batalha (CONTINUE, RESUME, X, Tab) | Cursor preso de novo. | log 361,26 s |
| Shift parado: toque, toque duplo rápido (60/80 ms), segurado 1,5 s | **Nenhum giro.** Cada toque liga ou desliga a corrida automática do jogo (ícone de correr aceso, o herói corre para a frente). | `logs/g62-run12-shift.txt`; `run12-shot-15..17`; `controls: run down/up` |
| W segurado + Shift; W duplo rápido + Shift; A/D/S com Shift segurado | **Nenhum giro**; o rumo da câmera não mudou. | `run12-shot-18..20` |
| Espaço (toque duplo do carregador) fora de cobertura, modo PC | Nenhum giro. | log 363,72 s |
| Chamadas a `turnAround` durante a janela | **Nenhuma**, nem bloqueada nem liberada. | sem linhas `quick turn: ignored` ou `touch mode` |
| Fechamento | Cursor visível e livre depois de sair. | probe `after quit` |

O que **não** foi demonstrado:
- **O bloqueio do giro rápido em ação.** Com entrada simulada, nenhum caminho chegou a `turnAround`, então o desvio do slot está instalado, mas não foi exercitado. A tentativa de toque duplo no modo toque, para provar que o original continua funcionando fora do modo PC, coincidiu com o fim da batalha, que já estava na prorrogação.
- **O cenário exato do usuário com Shift.** Hipóteses ainda não testadas:
  - em cobertura;
  - com janela maior ou maximizada, em que o toque do Shift cairia fora do botão.
- **Cobertura:** continua sem teste em janela.
- **Fim de batalha:** a janela de vitória ou derrota não pausa o jogo. Se aparecer com o modo PC ligado, o cursor pode continuar preso até Esc ou Tab.

**O que o Shift faz na build final:** liga e desliga a corrida automática do próprio jogo (toque no botão de correr, `Controls::onRun`, ação 0xc8). Pressionar, segurar e soltar não mudou o rumo da câmera em nenhum dos testes acima.

## 24. Pendências

- **Teste do usuário com mouse físico**, repetindo o que revelou os dois defeitos:
  1. batalha, Tab;
  2. mover o mouse para todos os lados e clicar várias vezes para atirar e mirar; o cursor não deve aparecer nem sair, e o jogo não deve perder o foco;
  3. Alt+Tab e voltar;
  4. Shift parado, com WASD e em cobertura.
  
  Se o giro voltar, mande o `logs/run.log` (ou o log indicado no comando). Linhas `G6.2 quick turn: ignored` mostram o bloqueio agindo; se elas não aparecerem e o giro ocorrer, ele vem de outro caminho.
- **Prova de que o giro do toque continua igual fora do modo PC:** não foi feita em janela.
- **Limite em cobertura:** continua não testado.

## 25. Integridade (janelas 11 e 12)

- Biblioteca x86-64 e os dois APKs com hash igual antes e depois (`logs/g62-state-before-run11.sha256`, `logs/g62-state-after-run12.sha256`).
- `run/controls.ini` não mudou (`6519ab0a…`).
- `run/data/internal/data.fm` foi gravado pelo jogo, com progresso e batalha:
  - antes da janela 11: `b4333dcd…` (já diferente do fim da janela 10, por partidas do usuário);
  - antes da janela 12: `97a59da1…`;
  - depois da 12: `007032eb…`.
- Anúncio recusado duas vezes (NO THANKS). Nenhuma compra, licença ou verificação de integridade apareceu.
- HUD, menu nativo (SENSITIVITY, LOOK: INVERSE Y) e o modo toque não foram alterados.
- NobleEngine, host e L1–L4 não foram tocados.
- Sem commit, push ou upload.
