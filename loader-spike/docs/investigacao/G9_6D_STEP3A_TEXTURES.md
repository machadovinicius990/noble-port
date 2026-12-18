# G9.6d passo 3a — as 4 texturas para aprovação (nada embutido, sem build)

Data: 2026-12-08. Responsável: Claude (Opus 5.5). Status: **entregue para aprovação, sem aceite.**

Arte nova (adaptação, não peça do original), desenhada por script local em Python puro
(`res/g96d3a/MakeTextures.py`), sem serviço externo. Cores do tema claro "Brass & Parchment" do protótipo Kroma Studio.
Saídas em `logs/g9/g96d3a/textures/`; hashes em `logs/g9/g96d3a/TEXTURES.sha256`.

| Peça | 2× | 4× | Uso no jogo |
|---|---|---|---|
| Moldura de couro | `leather_frame_128.png` | `leather_frame_256.png` | 9-slice, cantos 24 u (48 px a 2×); costura contínua, para não deformar ao esticar |
| Cantoneira de latão | `brass_corner_80.png` | `brass_corner_160.png` | fixa, desenhada no canto superior esquerdo; espelhada para os outros 3; 3 rebites |
| Pergaminho | `parchment_256.png` | `parchment_512.png` | repetido (`tileTexture`), sem emenda; contraste baixo para o texto |
| Tecla | `key_48.png` | `key_96.png` | 9-slice, cantos 8 u; clara, para o tingimento (`setColor`) servir a conflito (vermelho), captura e botões do rodapé (latão) |

- `contact_sheet_2x_zoom2.png`: as 4 peças em 2×, ampliadas 2×, em fundo escuro e claro.
- `mockup_1280x720.png`: montagem **aproximada** da janela com 9-slice e repetição reais. O texto usa uma fonte de
  pontos só da montagem; no jogo entram as fontes do pacote. A linha AIM mostra o caso de conflito ("NO KEY",
  "TAKEN BY FIRE").
- Os PNGs estão com alfa reto. Ao embutir, segue o tratamento da G9.4e (alfa pré-multiplicado e linhas invertidas, se
  ainda for necessário).
- Se preferir fornecer as suas, mantenha os tamanhos e o desenho de 9-slice da tabela (cantos 24 u na moldura, 8 u na
  tecla; pergaminho sem emenda).
