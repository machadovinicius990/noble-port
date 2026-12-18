# G10.1.1 — correção do acesso a memória liberada no HUD (crash-01)

Data: 06/12/2026. Executável novo: `build/g1011.exe`
(`dc0c20904800a3b108cee513cf56f5b73ed11b49b7a5a427f2ea52e9446fff60`).
O `g101.exe` e os executáveis anteriores não foram tocados.
Entregue para aceite, sem aceite.

## 1. Causa (crash-01)

O carregador guarda, entre quadros, os ponteiros dos 10 controles de toque que esconde no modo PC (G6.7). A lista só era descartada quando o endereço do ambiente da batalha **e** o do objeto `Controls` mudavam.

Numa batalha nova, o jogo criou o `Controls` no mesmo endereço do antigo. A checagem passou, e `hud_check` leu o contador de visibilidade (+0x570) de um controle já liberado.

## 2. Ponteiros de HUD com o mesmo risco e o que foi feito

| Ponteiro guardado | Uso | Correção |
|---|---|---|
| Lista dos 10 controles escondidos (alavanca de movimento, gatilho, corrida ×2, escudo, mira, comando, pausa, setas de alvo) | lida em `hud_check`; `incVisibility` (escreve no objeto) ao sair do modo PC; posição lida em `g93e_hidden_hud_at`; comparada em `hook_set_vis` | geração do `Controls`, conferência por item e leitura protegida |
| `g_ctl_for_icon` / `g_icon_ref` (ícone de munição, G6.6) | desreferencia o `Controls` guardado | só usado se a geração e o `Controls` atual baterem; reiniciado a cada batalha nova |
| `g_state_btn` da G9.3f (rótulo de tecla) | só compara, mas um botão novo no mesmo endereço ficaria sem rótulo | esquecido a cada batalha nova e a cada abertura da janela de munição |
| Gatilho, QTE, botão de munição da G9.3f | relidos do `Controls` atual a cada quadro | sem risco, inalterados |

## 3. Implementação (tudo sob `#ifdef G1011`)

1. **Fim da batalha.**
   - O destrutor do jogo `Controls::~Controls` (image+0xeeb8f0) é interceptado só na memória.
   - O prólogo de 18 bytes é conferido antes de ser alterado. A instrução relativa ao RIP é refeita na ponte com endereço absoluto.
   - Nenhum salto do binário cai dentro desses 18 bytes, e as chamadas chegam pela PLT.
   - Quando o `Controls` da batalha é destruído, a interceptação só incrementa um contador de geração. A partir daí nenhum ponteiro antigo é usado.
2. **Início da batalha.**
   - No primeiro quadro em que o jogo volta a rodar, a lista é descartada **sem tocar nos objetos** (log "hidden list dropped").
   - Isso acontece também quando o ambiente e o `Controls` têm o mesmo endereço, porque a geração mudou.
3. **Nunca ler um controle invalidado.**
   - Antes de ler, confere-se que a lista pertence ao `Controls` atual e à geração atual.
   - Para cada item, confere-se que o campo do `Controls` ainda aponta para ele e que a vtable é a mesma gravada ao esconder.
   - Se algum item não bate, a lista inteira é descartada.
   - `incVisibility` só é chamado em itens que passam nessa conferência.
4. **Segunda barreira.**
   - As leituras restantes passam por `ReadProcessMemory`, que devolve erro em vez de gerar falha de acesso.
   - Uma falha é registrada no log (`G10.1.1 HUD guard: unreadable memory`) e o quadro segue.
   - Não é `__try/__except`, que não existe no mingw. O efeito pedido é o mesmo: registrar e seguir em frente.
   - Contadores improváveis (fora de ±64) também são registrados e ignorados.
5. O mesmo padrão vale para o ícone de munição e para o estado da G9.3f (tabela acima).

Arquivos: `src/loader.cpp`, `src/g93f.cpp`, `build.sh` (alvo `OUT=g1011`).
O diff `logs/g10/g1011/G10_1_1.diff` tem só acréscimos (191 linhas, 0 removidas).
Sem `G1011`, o código pré-processado de `loader.cpp` e `g93f.cpp` é idêntico ao de antes nas configurações g82, g93f e g101.

**Não mudou:** nada da G10.1 (janela, ciclo de vida, pausa, tela cheia, `window.ini`). O bloco duplicado `g93f_tick` em `run_pc_commands` vem da G9.3f e foi apenas registrado, não corrigido; é inofensivo, porque a segunda chamada retorna sem fazer nada.

## 4. Teste em janela (sessão G1, cópia do perfil `logs/g10/g1011/run-copy-G1`)

Entrada simulada pelo sistema, com a janela trazida para a frente (`focus`) antes de cada comando. Saída 0.

| # | Batalha | Fim | `Controls` | Geração |
|---|---|---|---|---|
| 1 | Campanha (mapa estratégico, defesa) | vitória por aniquilação, cronômetro | …B9063C80 | 1 → 2 |
| 2 | Skirmish | RETREAT (derrota) | …AAA88060 | 2 → 3 |
| 3 | Skirmish | RETREAT | …BB98F050 (ambiente igual ao da 2) | 3 → 4 |
| 4 | Skirmish | RETREAT | …AAA88060 (**mesmo endereço da 2**, ambiente igual) | 4 → 5 |
| 5 | Skirmish | RETREAT | …AAA88060 (**mesmo endereço de novo**) | 5 → 6 |

- As batalhas 4 e 5 reproduzem a condição do crash-01: novo `Controls` no mesmo endereço do anterior. Nos dois casos a lista foi descartada sem leitura e não houve travamento.
- Log: 0 eventos "visible again" (nenhum contador absurdo); 0 itens velhos achados pela conferência; 0 falhas pegas pela barreira; 4 descartes; 5 destrutores; 0 mensagens de travamento.
- Regressão rápida na batalha 1:
  - teclado: andar, mirar, atirar, recarregar;
  - pausa (Esc → RESUME);
  - Alt+Enter real (tela cheia 1920×1080 e volta);
  - minimizar: laço de quadros segurado 2,6 s e liberado ao restaurar.
- Tudo funcionou. Capturas em `logs/g10/g1011/shots/`.
- A pausa por perda de foco não disparou porque a batalha já estava na janela de pausa (log: `focus losses without pause=1`). Ela não foi testada de novo isoladamente.

**Não demonstrado:**
- a barreira de `ReadProcessMemory` agindo de fato (nenhuma leitura falhou);
- batalha do treino de perfil novo; a campanha usada foi a do perfil copiado;
- uma 6ª batalha na campanha nova, que exigiria vários turnos de movimento;
- o descarte aparece no primeiro quadro da batalha seguinte; antes disso a geração já impede qualquer uso.

## 5. Integridade

Conferidos antes e depois (`logs/g10/g1011/HASHES_BEFORE.sha256`): só `src/loader.cpp`, `src/g93f.cpp` e `build.sh` mudaram.

Iguais:
- perfil real `run/data/internal/data.fm` `f4d06867…` (o valor mudou de `a7bd8063…` antes desta tarefa, às 17:58, pelo uso do próprio usuário);
- `run/*.ini`;
- biblioteca `51ab41be…`;
- APKs;
- todos os executáveis anteriores.

Hashes finais em `G10_1_1_HASHES.sha256`. Sem compra, anúncio, commit ou push. Ofertas de vídeo recusadas.
