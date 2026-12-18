# G9.4c — Ícone de filme trocado pelo baú (`treasure_chest`)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Decisão do usuário: `treasure_chest`. Entregue para aceite, sem
aceite. Sem commit, push ou upload. Testes só nas cópias `logs/g9/g94/run-copy-E` e `-E2`.
**C** = visto no código, log ou captura; **I** = inferência; **ND** = não determinado.

## 1. O que mudou

Build nova `build/g94c.exe` `bfd9cc7a340b4ee663fbea5dc103d6e33fdfc4afcdffa4c8c7767ff1f4916b2e` = `g94b` + `-DG94C`.
Diff `logs/g9/g94/icon/G9_4C.diff` (só acréscimos, 0 linhas removidas): `src/g94.cpp` (bloco `#ifdef G94C`) e o alvo
`OUT=g94c` em `build.sh`. Fontes de antes em `logs/g9/g94/icon/before/`.

- Ponto único: a entrada da tabela de importação de `TextureManager::addTextureId` (GOT 0x16e85b0 → 0xbaf670, valor
  conferido antes da troca), só na memória.
- Quando o jogo registra `treasure_chest`, o carregador guarda os números dele por folha. Quando registra
  `video_ad_icon` na mesma folha, passa os números do baú no lugar. Se o baú ainda não foi registrado naquela folha, o
  filme fica (registrado no log). Folhas, atlas e arquivos do pacote não mudam.
- Log nas duas aberturas (C): `video_ad_icon on sheet icon_sheet1.pvr: (75 75 204 737 2) -> chest (50 50 888 1181 2)`.
  Nesta resolução só a folha 2x é registrada; a 4x não apareceu no log.

## 2. Capturas (pasta `logs/g9/g94/shots/`)

| Botão | Antes (filme) | Depois (baú) | Resultado |
|---|---|---|---|
| Reciclar a loja de guerra | `A-store1.png` | `E-store.png` | baú centrado, menor que o filme |
| Free Silver | `A-silver1.png` | `E-silver.png` | baú centrado, menor que o filme |
| Free Supplies (BATTLE PACKS) | `D2-rec3.png` | `E-packs.png` | baú centrado, menor que o filme |
| Tech points "+3" (preparação) | `A-battle2.png` | `E-prep.png` | baú centrado, tamanho bom |

**Tamanho:** o botão usa o tamanho da peça (C), e o baú é 50×50 contra 75×75 do filme. Nos três botões da loja ele fica
com cerca de 2/3 do tamanho anterior: legível, alinhado, mas com mais espaço vazio em volta. No "+3" da preparação o
tamanho está adequado.

**Proposta, não aplicada:** se quiser o ícone maior, há dois caminhos.
1. Ampliar o baú no mesmo ponto: registrar o retângulo do baú com escala maior (o 5º número), para ocupar os 75×75. Só
   na memória; pode ficar um pouco menos nítido (I).
2. Trocar por `icon_check`, como você mencionou. No recorte da folha ele aparece girado ("^"), então antes seria preciso
   conferir a orientação na janela (ND). Não recomendo sem ver.

## 3. Não alcançado (ND)

- **Ícone dentro de texto** (`[{video_ad_icon:scale:0.5}]`, usado por `ConfirmWindowCW::setAdOption`): nenhuma janela
  com essa marcação apareceu sem gastar moeda. Pelo ponto único deve sair como baú (I).
- **`UpgradeButton::setToAd`** e **`ArmyPanel::onUpdate`**: procurei no Quartel (`E2-barracks.png`) e na tela da unidade
  (`E2-unit.png`); nenhum botão de melhoria por anúncio apareceu nesta cópia. Deve depender de falta de recurso (I).

Ficam para a regressão final.

## 4. Testes

Aberturas E e E2 com `g94c.exe`, saída 0. Instalação da G9.4a/G9.4b igual; um registro G9.4c por abertura. Clique dos
botões igual (reciclagem e prata seguem os limites da G9.4b). Nenhuma chamada de vídeo ou compra ao Java; nenhum
anúncio aceito.

## 5. Integridade

Perfil real (`data.fm` `f4d06867…`), biblioteca, APKs, `run/*.ini` e executáveis anteriores (`g94.exe` `f8f0288e…`,
`g94b.exe` `ac4fdaf7…`) iguais antes e depois (`logs/g9/g94/icon/PROTECTED_AFTER*.txt`). Hashes em
`G9_4C_HASHES.sha256`. Sem commit, push ou upload.
