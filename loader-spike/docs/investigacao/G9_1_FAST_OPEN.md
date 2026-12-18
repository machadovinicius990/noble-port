# G9.1b — Abertura rápida (gancho B)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Plano aprovado (`G9_1_FAST_OPEN_READING.md`, gancho B; alternativa A
descartada). Entregue para aceite, sem aceite. Sem commit, push ou upload. **Todos os testes foram sem rede** (o
carregador não tem rede). Testes só em cópias (`logs/g9/g91/run-copy-*`).

## 1. O que mudou

Build nova `build/g91.exe` `a2dcb79892cd9f85379a15006eb053197e70791fd59d43dcea26bc492ed22b90` = `g94e` + `-DG91`.
Diff `logs/g9/g91/G9_1.diff` (só acréscimos; fontes de antes em `logs/g9/g91/before/`):
- `src/g91.cpp` (novo): confere os 6 bytes em 0x11d1319 (`0f 86 c3 00 00 00`) e, se baterem, troca na memória por
  `e9 c4 00 00 00 90` (mesmo destino, 0x11d13e2). Se não baterem, não troca e registra no log.
- `src/loader.cpp`: chama `g91_install` (sob `G91`) e aceita `--startup-ini` só para testes.
- `src/g94.cpp`: as duas linhas de diagnóstico de textura da G9.4e agora só existem com `-DG94E_DIAG` (fora das builds
  normais).
- `build.sh`: alvo `OUT=g91`.

Chave: `run/startup.ini`, seção `[startup]`, `fast_open = on/off`, padrão `on`. O carregador só lê o arquivo; nunca o
cria. `run/startup.ini` não existe hoje (padrão `on`). Nenhum `run/*.ini` existente nem `controls.ini` foi alterado.

## 2. Tempo até o Hub (tela de título → Hub, medido no log do carregador)

| Perfil | `fast_open` | Abertura | Hub em |
|---|---|---|---|
| existente | off | P0 | 15,47 s (igual às 9 aberturas anteriores: 14–15 s) |
| existente | on | P4 | 9,85 s |
| existente | on | P5 (com Alt+Enter e minimizar no título) | 11,58 s |
| existente | on | P6 | 10,84 s |
| novo | off | Q4 | 30,85 s |
| novo | on | Q5 | 30,88 s |

**O ganho é menor que o previsto.** Perfil existente: de ~15 s para ~10–11 s (−4 a −5 s). Perfil novo: sem ganho. Com
a regra dos 15 s fora, quem segura agora é a regra 2 (autenticação do Google Play, tela "Google Play: Logging in…"):
- perfil novo: o jogo registra "GameNetwork authentication timed out" aos 30 s e só então vai ao Hub (M);
- perfil existente: o Hub sai aos ~10 s sem essa mensagem; o que libera a regra 2 nesse caso não foi lido (ND).

A previsão de "Hub em ~2 s" do plano estava errada: a leitura tinha inferido que a regra 2 não segurava. Encurtar a
regra 2 seria outro gancho (não feito; exige leitura nova e decisão sua).

## 3. Demais testes

| Caso | Resultado | Evidência |
|---|---|---|
| Bytes conferidos e troca feita | "G9.1 fast open installed" em P1–P6, Q5 | logs |
| `fast_open = off` | sem troca, comportamento de hoje (15,5 s) | P0, Q4 |
| Perfil novo: caixa do nome e tutorial | aparecem normalmente; Enter aceita o nome e o tutorial segue | `Q4-1`, `Q4-2`, `Q5-name`, `Q5-tut1` |
| Alt+Enter e minimizar no título | tela cheia e volta, minimizar e restaurar sem erro; Hub normal | `P5-0`, `P5-1`, `run-P5.log` |
| Janela ou chamada nova ao Java | mesmo conjunto de 79 chamadas JNI com `off` (P0) e `on` (P4); nenhuma janela nova | logs |
| Presente (G9.4e) | presente na loja | `P6-store` |
| Esc na pausa (G9.4d) | Esc abre a pausa e o 2º retoma, em batalha | `P6-esc1`, `P6-esc2` |
| Linhas de diagnóstico de textura | ausentes no log | `run-P6.log` |

Capturas em `logs/g9/g91/shots/`. Todas as aberturas com saída 0; anúncio e compra não chamados.

**Aberturas que não valem como medida (preservadas):** P1–P3 foram fechadas aos 6 s, antes do Hub (erro de roteiro
meu); Q0 e Q1 rodaram ao mesmo tempo (erro meu: a segunda abriu antes de fechar a primeira) e compartilharam a pasta de
capturas; Q2 foi fechada aos 24 s, antes do Hub do perfil novo.

## 4. Integridade

Perfil real (`data.fm` `f4d06867…`), biblioteca, os 9 APKs, `run/*.ini` e executáveis anteriores iguais antes e depois
(`logs/g9/g91/PROTECTED_*.txt`, `before/EXE_BEFORE.sha256`). `run/startup.ini` não foi criado. Hashes em
`G9_1_FAST_OPEN_HASHES.sha256`. Sem commit, push ou upload.
