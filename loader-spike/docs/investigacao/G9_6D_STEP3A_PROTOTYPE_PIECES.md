# G9.6d passo 3a — cantoneira e tecla exportadas do protótipo (para aprovação, nada embutido)

Data: 2026-12-08. Responsável: Claude (Opus 5.5). Status: **entregue para aprovação, sem aceite.**

Decisões aplicadas (usuário, 2026-12-08): página HTML simples no Edge sem janela, sem `npm install` e sem rede; só a
cantoneira e a tecla vêm do protótipo; couro e pergaminho ficam os provisórios; cantoneira com 40 u, redesenhada a
partir do vetor do protótipo; tecla com cantos de 8 u.

## 1. Cópia e integridade

- Cópia em `logs/g9/g96d3a/kroma-copy/` (28 arquivos), idêntica à referência e sem alteração depois
  (`export/COPY.txt`).
- Referência: hashes antes e depois iguais (`export/REFERENCE_BEFORE.txt` / `REFERENCE_AFTER.txt`), e iguais aos da
  G9.7.
- Texturas provisórias: 10/10 conferem com `TEXTURES.sha256`. O `MakeTextures.py` ganhou só a opção de usar peças de
  fora na montagem (`G96D3A_OVERRIDE`) e um leitor de PNG; o desenho das peças não mudou. Hash novo em
  `export/EXPORT.sha256`.

## 2. Cores e medidas conferidas no código do protótipo

| Peça | Fonte | Valores usados |
|---|---|---|
| Cantoneira | `SteampunkChrome.tsx` `BrassCornerPlate` | caminho `M0 0 L52 0 L52 14 L18 14 L14 18 L14 52 L0 52 Z`; gradiente diagonal #CBB482 0% → #9B824E 55% → #5A4726 100%; contorno #3A2D16 1,5; rebites (8,8) r2,6 e (42,7)/(7,42) r2,2, #5A4726 com contorno #3A2D16 0,8 |
| Tecla (estado normal) | `PcControlsTab.tsx` (botão KEY 1/KEY 2) | fundo branco 35% (`keyCellBg`), borda 1 px #C9B99E (`inkRule`), raio 3 px |

- **Cantoneira:** o vetor de 56 unidades de desenho foi escalado para 40 u (80 px a 2×, 160 px a 4×), com contorno e
  rebites proporcionais.
- **Tecla:** tela de 24 u com cantos fixos de 8 u para o 9-slice. Raio e borda convertidos pela escala do palco do
  protótipo (1280 px = 569 u): raio 1,33 u, borda 0,44 u.
- Captura: `msedge --headless=new` com perfil temporário no scratchpad, rede de fundo, sincronização e atualização de
  componentes desligadas, arquivo local (`file:///`), fundo transparente. Que o Edge não tenha tentado nenhum acesso por
  conta própria é inferência (I): só foi aberto o arquivo local.

## 3. Arquivos (em `logs/g9/g96d3a/export/`)

| Arquivo | O que é |
|---|---|
| `proto_brass_corner_80.png` / `_160.png` | cantoneira 2× / 4×, fundo transparente (56% dos pixels com alfa 0) |
| `proto_key_48.png` / `_96.png` | tecla 2× / 4×, translúcida como no protótipo |
| `compare_provisional_vs_prototype_zoom3.png` | provisória × protótipo, lado a lado, em fundo escuro e claro |
| `mockup_1280x720_prototype_corner_key.png` | janela com couro e pergaminho provisórios + cantoneira e tecla do protótipo |
| `pieces.html`, `pieces_capture.png` | página usada e captura bruta do Edge |

Comparar com `textures/mockup_1280x720.png` (todas provisórias).

## 4. O que se vê (I)

- A cantoneira do protótipo é mais limpa e plana; a provisória tem chanfro e rebites com brilho.
- A tecla do protótipo é **translúcida**: no pergaminho fica clara e discreta, mas no couro escuro (botões do rodapé)
  fica cinza e com pouco contraste. No protótipo o rodapé usa outro botão (`RivetedIronButton`, ferro ou latão), não a
  célula de tecla.
- Com tingimento (`setColor`) a tecla do protótipo também funciona no conflito (vermelho claro, visto na montagem).

## 5. Decisões pedidas

1. Cantoneira: a do protótipo ou a provisória?
2. Tecla: a do protótipo nas células da lista?
3. Rodapé (DEFAULT ALL, CANCEL, APPLY): manter a tecla provisória ali (opaca, latão), ou a do protótipo mesmo com pouco
   contraste? A primeira opção usaria 2 texturas de tecla (5 peças no total, dentro do limite de 3 a 5 do nível 2).

Sem build, sem instalação, sem rede, sem commit, push ou upload. Nada embutido no executável.
