# G9.1 — Abertura rápida: leitura (nada implementado)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Só leitura. Fontes:
- logs das 9 aberturas de hoje (cópias F–N, `logs/g9/g94/run-*.log`) e o `bug_report.txt` que o próprio jogo grava em
  cada cópia;
- desmontagem da cópia x86-64 da biblioteca (`51ab41be…`, só leitura);
- `base.apk` decodificado com apktool **só no scratchpad** (o APK não foi alterado; nada copiado para o projeto);
- leitura anterior `G9_1_READING.md` (06/12).

Sem código, build ou janela; o jogo não foi aberto para esta leitura. Perfil, pacote, APKs, biblioteca e `run/*.ini`
não foram tocados. Substitui o rascunho `G9_1_OPENING_PLAN.md` desta mesma data (mantido como histórico).

Marcação: **M** = medido nos logs; **E** = estimado; **C** = lido no código; **I** = inferência; **ND** = não determinado.

## 1. Sequência de abertura hoje (perfil existente)

Tempo contado a partir do início do carregador (o log começa em 0).

| Tempo | Tela | O que acontece | |
|---|---|---|---|
| 0,00–0,05 s | (nenhuma) | carregador lê `controls.ini`/`graphics.ini`, cria a janela | M |
| 0,05–0,11 s | janela preta | biblioteca carregada, relocada, 177 construtores, `JNI_OnLoad`, `onCreate`, `onStart`/`onResume`, `originStart` | M |
| 0,24–0,40 s | janela preta | pacote aberto por faixa do APK, `data.fm` lido ("Profile loaded"), cadastro das peças de UI | M |
| 0,52 s | **título "NOBLEMEN 1896 / LOADING…"** | primeiro quadro | M |
| 0,5–1,7 s | título | texturas do título (~40), configuração remota (falha: sem rede), Firebase inicia, consulta de produtos | M |
| **1,7–15,0 s** | título parado | **nada carrega**: o jogo só pergunta `isNetworkAvailable` a cada quadro (1.808 vezes) e tenta login a cada 1 s | M |
| 15,0 s | — | o jogo desiste de esperar o login e manda o estado Hub ("Hub: cur time") | M (9/9 aberturas: 14–15 s após "Profile loaded") |
| 15,4–16 s | **Hub** | carrega as texturas e o áudio do Hub (~1 s de trabalho real) | M |

Não há logos, vídeo, aviso legal nem tela de consentimento nessa sequência (C: a única activity de entrada no manifesto
é `OriginNativeActivityHandheld`, nativa; nenhum código da Foursaken usa a biblioteca de consentimento; a política de
privacidade só aparece como botão nas Opções, `GameOptionsList::optionChanged`). Ofertas ao abrir já estão bloqueadas
(G9.4a).

**Perfil novo (primeira abertura):** depois do Hub vem a caixa do nome e o tutorial (G3, G9.3). Os tempos até o Hub
não foram medidos nessa situação (ND); a regra de espera é a mesma função (I).

## 2. Espera fixa × trabalho real

| | Duração | Natureza |
|---|---|---|
| Carregar biblioteca, perfil e pacote | ~0,4 s | trabalho real (M) |
| Texturas e textos do título | ~1 s | trabalho real (M) |
| **Esperar o login do Firebase (até 15 s)** | **~13,3 s** | **espera fixa por relógio** (C) |
| Verificação a cada 0,25 s (`Delay::call`) | até 0,25 s | espera fixa pequena (C) |
| Carregar o Hub (texturas, áudio) | ~1 s | trabalho real (M) |
| Áudio e música | — | o OpenSL do carregador é silencioso hoje (G10); a música do Hub é criada às 15,4 s (M) |

## 3. O que dá para pular sem tocar no perfil nem no pacote

**Só a espera dos 15 s.** Onde fica (C), `TopLayerCW::onLoadFinished` (0x11d12c0), que se chama de novo a cada 0,25 s
enquanto qualquer uma valer:
1. há janela aberta (`Window::numWindowsOpen > 0`, 0x11d12d6);
2. a autenticação do Google Play não terminou (`GameNetwork` slot 0x2f8, `isAuthenticationResolved`, 0x11d12ef);
3. o login do Firebase não foi resolvido **e** o relógio está abaixo de 15 s (0x11d12f9–0x11d1319; a constante 15,0
   está em 0x821080).

Sem rede a regra 3 só cai pelo relógio. A regra 2 não segura hoje: `authenticate` nunca é chamado e o Hub sai junto
com os 15 s (M/I).

**Gancho proposto (B):** só na memória, trocar o desvio `jbe` de 0x11d1319 (6 bytes `0f 86 c3 00 00 00`, conferidos
na cópia) por desvio direto ao mesmo destino 0x11d13e2 (`e9 c4 00 00 00 90`). As regras 1 e 2 continuam. O jogo segue pelo mesmo caminho de depois dos 15 s; só não espera o relógio.

**Como o Java original chegava a esse ponto:** a activity é a nativa; o Java não decide essa espera. No aparelho, com
rede, o login do Firebase termina pelos retornos Java → nativo e a regra 3 cai antes dos 15 s; sem rede, o original
também espera os 15 s (I forte: mesma função, mesma constante).

**Alternativa A (não recomendada):** marcar o login como resolvido (`Profile::onFirebaseLoadResolved(false)`) na
primeira falha. Pula a mesma espera, mas grava o save fora de hora, passa pelo ramo de nuvem e fecha janelas ao chegar
ao Hub (`G9_1_READING.md` §3).

## 4. O que NÃO deve ser pulado

- Carregar biblioteca, pacote, perfil (`data.fm`) e as peças de UI: é trabalho real e curto.
- As regras 1 e 2: a 1 garante que nenhuma janela aberta (p. ex. caixa do nome, aviso) seja atropelada; a 2 é a do
  Google Play.
- A caixa do nome e o tutorial do perfil novo: fazem parte da criação do perfil.
- Não há migração de perfil, aviso legal nem consentimento obrigatórios na abertura (C, §1). Se algum aparecer como
  janela, a regra 1 já espera por ele.

## 5. Riscos

- **Estado não inicializado:** o que hoje acontece aos 15 s acontece às ~2 s. As tentativas de login (a cada 1 s) e a
  pergunta de rede continuam já no Hub; isso já ocorre hoje depois dos 15 s (M). Configuração remota: já falhou em ~1 s
  (M). Risco baixo (I).
- **Áudio/música:** hoje silencioso; quando a G10.2 der som, a música do Hub só começa mais cedo (I). Nada a perder.
- **Primeira abertura:** não medida (ND). A caixa do nome é janela; a regra 1 continua a esperar por ela (C). Testar.
- **Perfil novo × existente:** o caminho é o mesmo; diferença só depois do Hub (tutorial). Testar os dois.
- **Patch errado:** se os 6 bytes não forem os esperados, nada é trocado e o log avisa.
- **Com rede (fora do escopo hoje):** o login poderia terminar depois do Hub em vez de antes; ND, o carregador não tem
  rede.

## 6. Plano proposto (passos pequenos)

1. **G9.1a — medir a base:** sem mudar nada, 3 aberturas em cópia do perfil existente + 1 com perfil novo, com
   registro do tempo até "Hub" (já existe no `bug_report.txt`) e captura. (Pode reutilizar as 9 medidas de hoje para o
   perfil existente.)
2. **G9.1b — gancho B:** build nova `build/g91.exe` (= g94e + `-DG91`), patch de 6 bytes conferido, com chave
   `fast_open = on/off` (padrão `on`). Na mesma build, as duas linhas de diagnóstico de textura da G9.4e saem ou viram
   modo de depuração.
3. **Testes:** em cópias, perfil existente (3 aberturas) e perfil novo (1): tempo até o Hub antes/depois; Alt+Enter
   durante a tela de título; minimizar durante a abertura; confere que não aparece janela nova; log sem chamada nova ao
   Java; `fast_open = off` volta ao comportamento de hoje; hashes do perfil real, biblioteca, APKs e `run/*.ini`
   antes/depois.
4. **Chave em ini (opcional):** `fast_open` numa seção `[startup]` de um arquivo do carregador. Para não mexer em
   `run/*.ini` existentes agora, a proposta é ler a chave de um arquivo novo `run/startup.ini`, criado só se você
   mudar o padrão (mesma regra do `window.ini`). Decisão sua: arquivo novo × seção em `controls.ini`.

Hashes desta nota em `logs/g9/g91/G9_1_FAST_OPEN_HASHES.sha256`.
