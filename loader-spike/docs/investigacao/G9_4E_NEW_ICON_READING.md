# G9.4e — Ícone novo no lugar de `video_ad_icon`: leitura de viabilidade (nada implementado)

Data: 2026-12-07. Só leitura da cópia x86-64 `51ab41be…` (llvm-nm/objdump). **C** = lido; **I** = inferência;
**ND** = não determinado.

## Como o jogo carrega as peças
1. `TextureManager::addTextureId(nome, folha, largura, altura, x, y, escala)` (0xbaf670) só grava um registro
   `TextureSkinData` no mapa `textureSkinsMap`: nome → folha, retângulo e 1/escala. Não carrega pixels (C).
2. Quando um Sprite usa o nome, o jogo procura a **folha** pelo nome em `texturesMap` (`getDataLoadIfNeeded`, 0xbae6f0).
   Se não está lá, cria um `TextureData` e lê o arquivo do pacote com esse nome (C).
3. `TextureManager::cache(nome, dados, tamanho, formato, largura, altura)` (0xbae980) cria um `TextureData` com esse
   nome a partir de bytes na memória (`TextureData::loadRawData`, 0xbb3f70) e o marca como guardado (`+0xc8`). O
   `loadRawData` reconhece a assinatura PNG nos bytes (C), ou seja, aceita um PNG em memória.

## Viável? Sim, pelo mesmo ponto (C/I)
- Chamar `cache("pc_collect_icon", png, ...)` uma vez e, no gancho que já existe, registrar `video_ad_icon` com a folha
  `pc_collect_icon`, retângulo 0,0,L,A e a escala certa. Os botões continuam pedindo o nome `video_ad_icon`; nada
  muda nos arquivos do pacote.
- A textura não precisa estar numa folha de ícones: a "folha" é só um nome no mapa de texturas (C).
- Nesta resolução o jogo registra só a escala 2x (G9.4c); bastaria uma imagem 150×150 com escala 4 (ou 75×75 com
  escala 2), seguindo a regra da folha (I).

## Riscos
- **Restauração da GPU:** `TextureData::onRestoreGpuResources` recarrega texturas guardadas chamando `load()` pelo nome
  (C). Uma textura que só existe na memória pode não ter de onde recarregar (ND se `load()` respeita a origem em
  memória). No carregador o contexto do ANGLE não é perdido ao minimizar (I), então isso não deve ocorrer, mas não foi
  provado.
- Valor do `formato` e se os bytes precisam ficar vivos depois do `cache`: ND (manter a cópia para sempre resolve o 2º).
- Arte nova: não é peça do original. É adaptação, com seu aval; a política de fidelidade pede registrar como tal.
- Se a troca falhar (nome não guardado a tempo), o fallback é o filme ou o baú atual (o gancho já cobre isso).

## Arquivos que mudariam
- `loader-spike/src/g94.cpp`: bloco novo sob `#ifdef G94E` (chamar `cache` e registrar a peça).
- `loader-spike/res/`: a imagem nova (PNG 150×150 e/ou 75×75), embutida no executável.
- `loader-spike/build.sh`: alvo `OUT=g94e`.
- Novo `build/g94e.exe`. Pacote, APKs, biblioteca, `data.fm` e `run/*.ini` não mudam.
