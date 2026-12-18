# G9.4d — Esc fecha a pausa

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Plano aprovado pelo usuário. Entregue para aceite, sem aceite.
Sem commit, push ou upload. Testes só nas cópias `logs/g9/g94/run-copy-F` e `-G`. Leitura: `G9_4D_ESC_PAUSE_READING.md`.

## 1. O que mudou

Build nova `build/g94d.exe` `ffe4cc4d95e6937c11513c8e2270ef24398dff14aecc272284537be469670cd2` = `g94c` + `-DG94D`.
Diff `logs/g9/g94/esc/G9_4D.diff` (só acréscimos; fontes de antes em `logs/g9/g94/esc/before/`):
- `src/g94.cpp`: `g94d_esc_back()` (sob `G94D`) e a resolução de `originOnBackBtn` (endereço conferido, 0xcd5d60).
- `src/platform.cpp`: 3 linhas sob `G94D` no ramo do Esc que antes virava só o Voltar da fila de entrada.
- `build.sh`: alvo `OUT=g94d`.

Regra: quando o Esc cai no ramo "Voltar" (herói fora de controle) e a janela de pausa (`GamePauseWindow::current`,
tabela `PauseWindow` ou `Game3DPauseWindow`, `isOpen` = `+0x670`) está aberta, o carregador chama a mesma função que o
Java chamaria no aparelho (`originOnBackBtn`). O jogo fecha a janela do topo com `close(true)`, a mesma do RESUME. Leituras
da janela por `ReadProcessMemory`; tabela inesperada → nada e aviso no log. Sem pausa aberta, o comportamento é o de antes.

A pausa do Hub (engrenagem) é a mesma classe e também fecha com o Esc. Isso não estava no plano; registrado aqui.

## 2. Testes (cópia G, `g94d.exe` final; cópia F com a build anterior, só texto de log diferente)

| Caso | Resultado | Captura |
|---|---|---|
| Esc em batalha abre a pausa | abre (ação 0x70, como antes) | `G-esc1` |
| 2º Esc retoma | pausa fecha, batalha segue | `G-esc2` |
| Esc com OPTIONS aberto | fecha só o OPTIONS, a pausa fica | `G-opt1`, `G-opt2` |
| Clique em RESUME | retoma, igual a antes | `G-resume` |
| Esc na confirmação de RETREAT | cancela a confirmação, volta à pausa, sem recuar | `G-ret1`, `G-ret2` |
| Alt+Enter com a pausa aberta | tela cheia e volta; a pausa continua aberta; Esc depois retoma | `G-alt1`, `G-alt2` |
| Esc na pausa do Hub (cópia F) | fecha, volta ao Hub | `F-prep1`, `F-hubesc` |

Capturas em `logs/g9/g94/shots/`. Cada Esc gerou um único registro no log (sem repetição). Duas aberturas, saída 0;
nenhuma chamada de vídeo ou compra ao Java (só os `GetMethodID` da inicialização).

**Não testado:** Esc com a pausa aberta pela perda de foco (mesma janela, I); Esc com o teclado físico (só entrada
simulada pelo sistema); Esc segurado (o carregador ignora a repetição, C, mas não foi exercido).

## 3. Integridade

Perfil real (`data.fm` `f4d06867…`), biblioteca, 9 APKs, `run/*.ini` e executáveis anteriores iguais antes e depois
(`logs/g9/g94/esc/PROTECTED_*.txt`, `before/EXE_BEFORE.sha256`). Build da cópia F preservada como
`build/g94d-runF-2f7429c5.exe`. Hashes em `G9_4D_HASHES.sha256`. Sem commit, push ou upload.
