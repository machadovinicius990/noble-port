# G9.4c — Ícone de filme: leitura e proposta (nada implementado)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Só leitura (strings e desmontagem da cópia x86-64 `51ab41be…`,
mapa de peças existente da VS1 lote 2, atlas já decodificados). Sem código, build, janela, commit, push ou upload.
**C** = lido no código/imagem; **I** = inferência; **ND** = não determinado.

## 1. Nome da imagem e onde é usada

- A imagem é a peça **`video_ad_icon`** (C).
  - Ela está em `icon_sheet1@2x` (75×75, em 204,737 da folha) e em `icon_sheet2@4x` (150×150, em 1241,1062) (C,
    `host/tests/vs1-lot2-ui-2026-10-21/native-research/piece-map.csv`).
  - É registrada uma vez por escala em `Application::Application`, com
    `TextureManager::addTextureId(nome, folha, escala, x, y, largura, altura)` (C: chamadas em 0x122d803 e 0x123b10d,
    função 0xbaf670).
- Usos do nome no código (C, sequência `video_ad` montada dentro da função):

| Botão | Função | Endereço do nome |
|---|---|---|
| Prata grátis e baú grátis (loja) | `CWStoreList::addListItem` | 0x1303728 |
| Reciclar a loja de guerra | `CWStoreList::CWStoreList` | 0x12f2920 |
| Tech points (preparação da batalha) | `CWTechList::addListItem` | 0x1252e93 |
| (oferta ao abrir, já bloqueada) | `IAPConfirmWindow::IAPConfirmWindow` | 0x12a136e, 0x12a3e24 |
| (não visto em janela) | `UpgradeButton::setToAd`, `ArmyPanel::onUpdate` | 0x12e6cdf, 0xf7fa67 |
| Ícone dentro de texto `[{video_ad_icon:scale:0.5}]` | marcação de texto | string no binário |

## 2. Candidatas já existentes no pacote

Folha de contato com as candidatas, na mesma escala 4x:
[`logs/g9/g94/icon/icon-candidates-4x.png`](logs/g9/g94/icon/icon-candidates-4x.png). Da esquerda para a direita:
filme atual, `treasure_chest`, `icon_check`, `icon_down_arrow`, `coins`, `icon_silver`, `icon_gold`, `icon_timer`.

| Peça | Tamanho 4x / 2x | Folha (4x / 2x) | Observação |
|---|---|---|---|
| `video_ad_icon` (atual) | 150×150 / 75×75 | `icon_sheet2@4x` / `icon_sheet1@2x` | filme com "play" |
| `treasure_chest` | 100×100 / 50×50 | `icon_sheet2@4x` / `icon_sheet1@2x` | baú branco, mesmo estilo e mesmas folhas |
| `coins` | grande | ver mapa | pilhas de moedas, branco |
| `icon_silver` / `icon_gold` | pequenos, coloridos | ver mapa | moeda prata / barra de ouro, já usados no topo |
| `icon_check` | pequeno | ver mapa | no recorte aparece como "^": provavelmente girado na folha (I) |
| `icon_down_arrow` | 28×27 | `icon_sheet1@4x` | no recorte aparece como triângulo para cima (I) |
| `icon_timer` | médio | ver mapa | relógio; pode confundir com o tempo de espera |

**Não existe peça "seta de coletar"** no mapa de peças (C). A seta mais próxima é `icon_down_arrow`, pequena e não
pensada para botão.

Onde os botões aparecem hoje: capturas `logs/g9/g94/shots/A-silver1.png` (prata grátis), `D2-rec3.png` (baú grátis),
`A-store1.png` (reciclar) e `A-battle2.png` (tech points).

## 3. Proposta de troca (só na memória)

**Ponto único:** interceptar `TextureManager::addTextureId` (pela entrada da tabela de importação, como a G9.3d fez com
`Text::get`). Quando o nome for `video_ad_icon`, registrar no lugar o retângulo da peça escolhida (mesma folha, outras
coordenadas). Efeitos:
- troca nos 4 botões e em todo outro uso do nome (inclusive o ícone dentro de texto), sem mexer tela por tela (C/I);
- folha, atlas e arquivos do pacote não mudam; só a tabela de nomes na memória;
- nada a fazer no modo toque: o ícone muda nos dois modos (decisão sua se quiser só no modo PC; seria possível, mas
  exigiria trocar na hora do desenho, mais complexo).

**Recomendação:** `treasure_chest`. Já está nas mesmas folhas, tem o mesmo estilo branco e combina com "receber
recompensa". Fica menor (100 contra 150 em 4x); se o botão usar o tamanho da peça, o baú aparece menor (I, a conferir
na janela).

**Opção "sem ícone, só texto":** não sai por esse ponto único (não há peça vazia conhecida, ND). Exigiria esconder o
sprite em cada botão, tela por tela.

**Teste proposto (quando você escolher):** build nova, cópia do perfil, capturas dos 4 botões antes/depois e do texto
1826; clique continua igual.

## 4. Não determinado

- Se o botão escala o ícone ao tamanho dele ou usa o tamanho da peça.
- Por que `icon_check` e `icon_down_arrow` aparecem girados no recorte (orientação na folha).
- Onde `UpgradeButton::setToAd` e `ArmyPanel::onUpdate` aparecem na tela.

## 5. Integridade

Nenhum arquivo do projeto alterado além deste relatório, da folha de contato e do script de recorte em
`logs/g9/g94/icon/`. Jogo não aberto. Hashes em `G9_4C_HASHES.sha256`.
