# G9.4b — Limites dos vídeos sem intervalo e textos sem anúncio

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Decisões do usuário em `G9_DECISIONS.md` (G9.4a aceita; tech points 1
por batalha; reciclagem da loja de guerra 1 por hora, escolhida na pergunta; tabela de textos aprovada). Entregue para
aceite. Sem commit, push ou upload. Testes só na cópia `logs/g9/g94/run-copy-D`.

## 1. O que mudou

Build nova `build/g94b.exe` `ac4fdaf7…` = `g94` + `-DG94B`. Diff `logs/g9/g94/G9_4B.diff`:
- `src/g94.cpp`: limites (sob `G94B`); duas linhas mudadas fora do `#ifdef` (um comentário e o texto do log de instalação
  da G9.4a, que deixou de dizer "texts unchanged"). Uma recompilação da `g94` sairia com esse log diferente; o
  executável `g94.exe` testado está preservado.
- `src/g9text.cpp`: regras dos textos de anúncio (sob `G94B`).
- `src/loader.cpp`: +3 linhas (acessor do contador de batalhas da G10.1.1, sob `G94B`).
- `build.sh`: alvo `OUT=g94b`.

| Item | Como | Evidência |
|---|---|---|
| Tech points ("+3", preparação da batalha): 1 por batalha | gancho no início de `ChooseHeroClassWindow::onAdForTech` (0x10023e0, 17 bytes conferidos). "Batalha" = contador da G10.1.1, que sobe quando o HUD da batalha é destruído. Clique recusado volta antes do tratador original: sem pedido de vídeo, nada muda | C |
| Reciclar a loja de guerra: 1 por hora | gancho em `CWStoreList::onWarShopAdRefresh` (0x130bfe0). Hora do relógio do Windows gravada em `<pasta do perfil>/ad_limits.ini` (arquivo novo, só do carregador; `data.fm` e `run/*.ini` não mudam). Gravação atômica (`.tmp` + troca) | C |
| Textos | `Text::get(id)`, qualquer tela, nos dois modos; o original em inglês precisa bater exatamente, senão fica (aviso no log) | C |

Textos trocados: 913 → vazio; 1826 → "Click to recycle the war shop"; 1680–1683 → "Double/Triple/Quadruple/Increase your
Silver?"; 578 → "Collect".

## 2. Testes em janela (cópia D, `g94b`)

| Caso | Resultado | Captura / log |
|---|---|---|
| Instalação | 3/3 da G9.4a + 2 ganchos da G9.4b | `run-D.log` |
| Reciclar 1ª vez | permitido, itens trocados; `ad_limits.ini` criado na cópia | `D-rec1`, `run-D.log` 67,95 s |
| Reciclar 2ª vez seguida | recusado: "available in 59 min 54 s", sem vídeo | `D-rec2`, 74,12 s |
| Reciclar após reiniciar o jogo | recusado ("last use 506 s ago") | `run-D2.log` 104,5 s |
| Reciclar com a última vez há mais de 1 h (valor ajustado só no `ad_limits.ini` da cópia) | permitido | `run-D3.log` 54,8 s |
| Texto 1826 | "CLICK TO RECYCLE THE WAR SHOP" na loja | `D-rec2` |
| Texto 913 | some da aba GOLD | `D-gold` |
| Tech points 1ª vez | 3 → 6 | `D-tech3`, 217,96 s |
| Tech points 2ª vez na mesma batalha | recusado, fica 6 | `D-tech4`, 223,16 s |
| Fim da batalha | contador 1 → 2 | `run-D.log` 379,15 s |
| Baú grátis da loja (BATTLE PACKS, "FREE SUPPLIES", vídeo) | entregue sem vídeo (melhoria de arma); 2ª vez bloqueada pelo jogo: "AVAILABLE IN 2:59h" | `D2-crate1`, `D2-packs2` |
| Oferta ao abrir | não aparece nas três aberturas | logs D, D2, D3 |

Três aberturas, todas com saída 0. Nenhuma chamada de vídeo ou compra ao Java.

**Não testado em janela:** tech points liberando de novo na preparação da **batalha seguinte** (não houve segunda
batalha nesta sessão; o contador subiu, e a liberação é uma comparação simples). Textos 1680–1683 e 578 não apareceram.
Ficam para a regressão final, com "dobrar prata" da barra do topo e "dobrar recompensas" do fim de mapa.

## 3. Proposta: ícone de filme por ícone neutro (não implementado)

Onde aparece (visto): botão "Free Silver" (SILVER/SPECIAL OFFERS), baú "FREE SUPPLIES" (BATTLE PACKS), reciclar loja de
guerra (canto inferior esquerdo), "+3" tech points (preparação da batalha). Em todos é uma imagem de botão do próprio
jogo, sem texto.

Proposta:
1. **Ícone:** usar uma imagem que já existe no pacote, sem desenhar nada novo. Candidatas a levantar: o ícone de
   presente/baú ou a seta de "coletar" usados nas recompensas (ex.: tela do comboio de suprimentos). Se nenhuma servir,
   o botão fica só com o texto "Collect" (o ícone escondido, como a G6.7 já faz com outros elementos).
2. **Como:** achar no código o nome da textura do filme (o botão é criado por `CWStoreList::addListItem`,
   `UpgradeButton::setToAd` e `ChooseHeroClassWindow`); trocar só o nome da textura, na memória, para a imagem escolhida,
   nessas telas. Antes de editar: leitura para confirmar o nome e se a troca é por tela ou global.
3. **Teste:** capturas das quatro telas antes e depois; o clique continua igual.

Decisão sua: qual ícone (depois que eu mostrar as candidatas), ou "sem ícone, só texto".

## 4. Integridade

Perfil real (`data.fm` `f4d06867…`), biblioteca, APKs e `run/*.ini` iguais antes e depois; `run/data/ad_limits.ini`
**não** foi criado (só existe na cópia). Executáveis anteriores iguais. Hashes em `G9_4B_HASHES.sha256`. Sem compra,
sem ouro gasto, sem envio para fora. Sem commit/push.
