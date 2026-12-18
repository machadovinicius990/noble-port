# G9.6d passo 3a — avaliação: exportar as peças do protótipo Kroma Studio como PNG

Data: 2026-12-08. Responsável: Claude (Opus 5.5). Status: **avaliação entregue; nada instalado, nada copiado, nada
exportado. Aguarda aceite.** As 4 texturas procedurais (`G9_6D_STEP3A_TEXTURES.md`) ficam aprovadas como provisórias.

## 1. Ferramentas na máquina

| Item | Estado |
|---|---|
| Node.js | instalado, v24.22.0 (`C:\Program Files\nodejs`) |
| npm / npx | instalados |
| bun, pnpm, yarn | não instalados (o protótipo traz `bun.lock`, não `package-lock.json`) |
| `node_modules` do protótipo | não existe |
| Navegador sem janela | Microsoft Edge 158 instalado (Chrome não) |

## 2. O que rodar o protótipo exigiria

- `npm install` na cópia: **rede** (registry.npmjs.org). Dependências: vite 8, react 19, tailwindcss 4,
  @vitejs/plugin-react, lucide-react, motion, @google/genai, express, dotenv, typescript, tsx, esbuild e tipos.
  Estimativa (I): 150 a 300 pacotes, 100 a 250 MB. Sem `package-lock.json`, as versões são resolvidas na hora (podem
  diferir das do autor).
- O cache do npm existe (`%LOCALAPPDATA%\npm-cache`); `npm install --offline` só funcionaria se esses pacotes já
  estivessem nele (ND, provavelmente não).
- `npm run dev` abre um servidor local na porta 3000 em `0.0.0.0` (toda a rede). Se for usado, trocar para
  `--host 127.0.0.1` na cópia.

## 3. Achado: as peças do protótipo são quase todas planas

Lido no código (C):

| Peça | Como o protótipo desenha | O que sairia na exportação |
|---|---|---|
| Moldura de couro | `radial-gradient` do couro + borda de madeira 10 px + costura **tracejada** 1,5 px (`App.tsx:461`, `:470`) | gradiente liso sem textura; o tracejado se deforma ao esticar no 9-slice |
| Cantoneira de latão | SVG 56×56 com gradiente e 3 rebites (`SteampunkChrome.tsx:52`) | **peça real, exportável** |
| Pergaminho | cor lisa `#F4EDE0` (`App.tsx:591`) | cor única; não há textura para repetir |
| Tecla | retângulo branco 35% translúcido, borda 1 px `#C9B99E`, raio 3 px (`PcControlsTab.tsx:244`) | exportável, mas translúcida e bem simples |

Escala: o palco do protótipo tem 1280 px = 569 unidades do jogo, logo a cantoneira de 56 px tem ≈ 25 u (o plano usa
40 u) e a tecla tem cantos de ≈ 1,3 u (o plano usa 8 u).

**Conclusão (I):** a exportação daria a cantoneira e uma tecla simples. Moldura e pergaminho sairiam mais pobres que
as texturas provisórias, porque o protótipo não tem textura nelas.

## 4. Caminho sem instalar nada (recomendado)

- Copiar o kroma-studio para `loader-spike/logs/g9/g96d3a/kroma-copy/` (hashes da referência antes e depois).
- Montar **uma página HTML estática** só com as 4 peças, usando os mesmos valores de CSS e o mesmo SVG do código (sem
  React, sem Vite, sem rede), sem texto.
- Capturar com o Edge sem janela (`--headless --screenshot --default-background-color=00000000`), fundo transparente,
  em 2× e 4× (`--force-device-scale-factor`).
- Cantos fixos: moldura 24 u e tecla 8 u desenhadas no tamanho do 9-slice; laterais lisas para esticar (a costura vira
  linha contínua, como nas provisórias, ou fica tracejada se você preferir aceitar a deformação).
- Pergaminho: como é cor lisa, repete sem emenda por definição; se quiser textura, fica a provisória.
- Entrega: amostras + folha de contato + a mesma montagem 1280×720, lado a lado com as provisórias.

## 5. Decisões pedidas

1. Rota: página estática no Edge, sem instalar (recomendado), ou `npm install` com rede para rodar o protótipo inteiro?
2. Exportar as 4 peças mesmo planas, ou só a cantoneira (e a tecla) do protótipo, mantendo couro e pergaminho
   provisórios?
3. Tamanho da cantoneira: o do protótipo (≈ 25 u) ou o do plano (40 u)?

Sem build do jogo, sem instalação, sem cópia, sem commit, push ou upload.
