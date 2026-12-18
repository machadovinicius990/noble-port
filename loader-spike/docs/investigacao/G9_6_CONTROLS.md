# G9.6 — Controles: guia, recarga, abrir e restaurar o `controls.ini` (opções a + c)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Decisões do usuário em `G9_DECISIONS.md`. Leitura em
`G9_6_REMAP_READING.md`. Entregue para aceite. **Todos os testes foram sem rede e sem Google Play, em cópias do perfil
e com cópia do `controls.ini` (`--controls-ini`); o `run/controls.ini` real não foi tocado.**
**M** = medido em janela/log; **C** = lido no código.

## 1. O que mudou

- **(a) Guia:** `CONTROLS_GUIDE.md` documenta as 21 ações, os padrões, as teclas fixas, as regras de validação e o
  restaurar padrão. O `controls.ini` existente não mudou.
- **(c) Build nova:** `build/g96.exe` `a7101a65a7843c28ae0377a673b6d15b1a25fe37fda73af055704eaa36dece8d` = `g95` +
  `-DG96`.
  - Diff `logs/g9/g96/G9_6.diff`: só acréscimos (0 linhas removidas), em `src/platform.cpp`, `src/loader.cpp` e
    `build.sh`.
  - Sem `G96`, os dois fontes pré-processados são idênticos aos de antes.

**Combinações fixas** (reservadas, sem conflito com as 21 ações, a rolagem da G9.5, F12 e as teclas fixas; nunca
acionam ação):

| Combinação | Efeito |
|---|---|
| **Ctrl+Shift+F9** | recarregar o `controls.ini` |
| **Ctrl+Shift+F11** | abrir o `controls.ini` no Bloco de Notas |
| **Ctrl+Shift+F12** | restaurar os padrões |

As ações usam teclas sem modificador, e o carregador intercepta as três antes delas: Ctrl+Shift+F12 não tira captura
(M: nenhuma captura a mais). Shift e Ctrl sozinhos continuam sendo teclas de ação (Shift = correr): ao apertar a
combinação, o log registra "run down/up", sem efeito fora da batalha.

**Validação** (ao abrir e ao recarregar; detalhes no guia §4):
- nome errado → padrão;
- ENTER e ALT recusados;
- movimento, pause e pc_mode nunca vazios;
- conflito: a primeira ação do arquivo fica com a tecla, a segunda volta ao padrão, ou fica vazia se o padrão também
  conflitar (ações protegidas ficam com o padrão);
- o arquivo nunca é recusado inteiro;
- arquivo ilegível → padrões em memória e arquivo intocado;
- regravação só no restaurar padrão, ou na criação de um arquivo ausente (como antes); a migração automática de
  formato da versão anterior não regrava mais.

**Recarga e restaurar** aplicam só fora da batalha e com tudo solto. Antes de aplicar, todas as entradas seguradas
são soltas. Na batalha, a mudança espera o fim, com aviso no log.

**Cópia de segurança:** `controls.ini.bak`; se existir, `controls.ini.bak.1`, `.2` e assim por diante; nenhuma é
apagada.

**Teste:** opção nova `--controls-ini CAMINHO`, só para testes (padrão `run/controls.ini`).

## 2. Testes (aberturas K1 a K3, saída 0 em todas)

| Caso | Resultado (M) | Captura / log |
|---|---|---|
| Recarregar com tecla trocada | `ammo = Z` vale sem reiniciar: Z abre munição, Q não faz nada | `K1-reload1`, `run-K1.log` |
| Nome errado | `reload = XYZ` → R | `run-K1.log` (entrada `K1-validation-input.ini`) |
| Conflito | `take_cover = Z` e `ammo = Z`: ammo → Q | idem |
| Conflito com o padrão também em uso | `melee_block = R` (R já com reload; o padrão F já com jump_cover) → fica vazia | idem |
| Ações vazias | move_forward, pause e pc_mode → padrões, com aviso | idem |
| Tecla reservada | `command = ENTER` recusada → TAB | idem |
| Arquivo não regravado pela recarga | igual byte a byte | `cmp` |
| Arquivo ilegível (2000 bytes aleatórios) | padrões em memória; hash do arquivo igual depois | `K1-garbage.sha256` |
| Restaurar sem `.bak` | cria `controls.ini.bak` e grava os padrões | `K1-restore1` |
| Restaurar com `.bak` existente | cria `controls.ini.bak.1`; o `.bak` anterior fica | `K1-restore2` |
| Bloco de Notas na janela | abre na frente do jogo (janela em primeiro plano: "controls - Bloco de Notas") | `K2-open-win` |
| Bloco de Notas em tela cheia | idem | `K2-open-full` |
| Recarregar durante a batalha segurando W | espera ("waits: battle in progress"); W solto registrado, sem tecla presa; Q ainda abre munição; aplicada ao fim da batalha; depois Z vale | `K2-battle-reload`, `K2-q-in-battle`, `K2-z-after` |
| Esc | Voltar nos menus; pausa abre e fecha | `K2-pause` |
| Alt+Enter | tela cheia e volta | log G10.1 |
| Alt+Tab | foco sai e volta | log G10.1 |
| Alt+F4 | fecha o jogo normalmente, saída 0 | `run-K2.stdout` |
| Clique do mouse | abre telas | `K2-cards` |
| Roda e teclas de rolagem da G9.5 | rolam | `K2-cards`, `K3-scrollkeys` |
| Compra, vídeo ou anúncio | nenhuma chamada | logs |

**Problema achado e corrigido:** na primeira build (`build/g96-run1-670c189d.exe`, preservada) o Bloco de Notas abria
atrás do jogo. Correção: permitir que ele venha para a frente (`AllowSetForegroundWindow`) e abrir a janela normal. A
correção foi testada na janela e em tela cheia. As validações e o restaurar foram medidos na primeira build (K1),
cuja única diferença é esse trecho do Bloco de Notas.

**Privacidade:** uma captura da tela inteira, feita para ver o Bloco de Notas, pegou conteúdo pessoal da área de
trabalho. Foi apagada; a conferência passou a ser só pela janela em primeiro plano.

**Para o teste físico:** as teclas foram enviadas pelo Windows (`SendInput`), não por teclado físico. Os testes também
puseram o jogo em primeiro plano enquanto você usava o computador.

## 3. Fora desta etapa

Tela de remapeamento com captura de tecla (b1, possível etapa futura), menu do jogo "Controls / Edit" (b2) e gamepad.

## 4. Integridade

Perfil real (`data.fm` `f4d06867…`), `run/*.ini` (incluindo o `controls.ini` real), biblioteca, 9 APKs e executáveis
anteriores iguais antes e depois (`logs/g9/g96/PROTECTED_BEFORE_K.txt` / `_AFTER_K.txt`). Nenhum `.bak` em `run/`.
Hashes em `G9_6_HASHES.sha256`. Sem commit/push.
