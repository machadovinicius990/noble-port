# G9.1 — Abertura rápida: como é hoje e plano (só leitura, nada implementado)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Fontes: logs das cópias F–N de hoje (`logs/g9/g94/run-*.log` e o
`bug_report.txt` que o próprio jogo grava em cada cópia), leitura anterior `G9_1_READING.md` (06/12) e desmontagem da
cópia x86-64 (`51ab41be…`, só leitura). Sem código, build ou janela.

## 1. Abertura hoje (perfil já existente)

| Tempo desde abrir | O que se vê | Fonte |
|---|---|---|
| 0,05 s | janela criada | log do carregador |
| 0,25 s | perfil e `data.fm` lidos; "Profile loaded" | log, `bug_report.txt` |
| 0,52 s | primeiro quadro: tela de título "NOBLEMEN 1896 / LOADING…" | log, G3 |
| ~1 s | o jogo tenta configuração remota e login do Firebase (sem rede: falha; tenta de novo a cada 1 s) | `bug_report.txt` |
| **14–15 s** | Hub ("Hub: cur time") | `bug_report.txt`, 9 aberturas: 14, 15, 14, 14, 14, 14, 15, 14, 15 s |

Não há vídeo, logos ou outra tela no meio: são ~14 s parados na tela "LOADING…".

## 2. Onde está a espera

`TopLayerCW::onLoadFinished` (0x11d12c0) se chama de novo a cada 0,25 s enquanto: (1) há janela aberta, ou (2) a
autenticação do Google Play não terminou, ou (3) o login do Firebase não foi resolvido **e** passaram menos de 15 s.
Sem rede, (3) nunca se resolve; o jogo só segue quando o relógio passa de 15 s (comparação em 0x11d130e–0x11d1319).
Depois disso fecha a tela de carga e vai ao Hub com o login ainda não resolvido. É o que acontece hoje.

## 3. O que dá para pular sem mexer em perfil ou pacote

**Proposta B (recomendada):** só na memória, trocar o desvio condicional da regra (3) (`jbe` em 0x11d1319, 1 byte
conferido antes) por desvio direto. As regras (1) e (2) continuam valendo. Depois disso o jogo segue exatamente pelo
caminho de hoje (o mesmo de depois dos 15 s), só que sem esperar o relógio. Nada mais muda: o login continua "não
resolvido", o save não é chamado fora de hora, nenhuma chamada nova.

Alternativa A (plano de 06/12): marcar o login como resolvido (`onFirebaseLoadResolved(false)`) na primeira falha. Pula
a mesma espera, mas muda mais coisa: chama `Profile::save` (grava o save local), abre o ramo de nuvem (desligado, mas
passa por ele) e fecha janelas abertas ao chegar ao Hub. Não recomendo agora.

Esperado com B: Hub em ~1–3 s (I). O tempo da regra (2), autenticação do Google Play, não foi medido (ND); se ela
demorar, o ganho é menor.

## 4. Risco

- A espera de 15 s pode existir para dar chance ao login na nuvem (com rede). No carregador não há rede; sem login, o
  estado depois dos 15 s é o mesmo que o B produz mais cedo (I forte, mesma rota de código).
- O que hoje roda durante os 15 s (tentativas de login a cada 1 s, configuração remota que falha) passa a rodar já no
  Hub. Hoje isso já acontece depois dos 15 s; a verificar que não aparece aviso ou janela no Hub.
- Perfil e pacote não mudam; patch de 1 byte na memória, conferido antes, com volta ao original se não bater.
- Primeira abertura (perfil novo, tela do nome/tutorial) não medida; testar também.

## 5. Teste proposto (quando aprovado)

Build nova `build/g91.exe` (= g94e + `-DG91`), cópias do perfil: tempo até "Hub" antes/depois (≥ 3 aberturas cada),
captura do Hub, conferir log (nenhuma chamada nova ao Java, nenhuma janela nova), perfil novo uma vez, e hashes do
perfil real, biblioteca, APKs e `run/*.ini` antes/depois. Na mesma build: retirar as duas linhas de diagnóstico de
textura da G9.4e (ou deixá-las só em modo de depuração).
