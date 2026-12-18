# G14.1 — `patch.obb` virtual, manifesto v2 e mods sem DLL

13/12/2026. Rótulos: **C** confirmado (código ou medição), **I** inferido, **ND** não determinado.
Build: `build/g141.exe` `d3c839760ae7e7022d80fd7af894cec9db90ffde3cc2ec974f9a2247bf4740e2`.
Base: `g122c.exe`, mais o `--monitor N` interno da G10.4d, exigido pela sua regra dos testes no monitor 2. Nenhuma build sobrescrita e **nenhum endereço novo do jogo**.

> **Não distribuir:** as pastas de teste em `logs/g14/` contêm arquivos do jogo original, do ANGLE do Steam, do ReShade e gravações com músicas do jogo. Estão no `.gitignore`: `cwd-*`, `*.apk`, `mods-*`, `t-*`, `work` e `*.wav`.

## 1. O que há de novo

- **Mods de textura, modelo, som e shader sem DLL.** O carregador entrega ao jogo um `patch.obb` virtual com os arquivos dos mods; o jogo já procura nele primeiro. Os APKs não mudam e nada é gravado no disco.
- **Perfil:** esses mods usam o perfil normal. Mod com DLL, ou com `save = separate`, usa `run/data-mods/`.
- **Manifesto v2** (`api = 2`): tipo, dependências com versão mínima, `load_after`, conflitos, `new`, `save` e `game`. Mods da API v1 continuam iguais.
- **Conflito:** vence o último na ordem de carga, com uma linha no log por arquivo.
- **Shaders só como diferença**, com SHA-256 do original. Hash diferente: recusado, com os dois valores no log.
- **Arquivo inválido:** recusado sozinho; o jogo usa o original.

Guia completo para quem for fazer mods: `docs/MODDING.md`, §11. Ferramenta de shader: `tools/nm_shader_patch.py`.

## 2. Testes

Todos em cópias isoladas do perfil, com `--audio-null` e entrada por roteiro. O som foi gravado em arquivo, sem tocar nas caixas.

### Substituição (C)

| Tipo | No menu e no mapa | Dentro da batalha |
|---|---|---|
| Textura PNG | ícone HEAL: posição, tamanho e transparência certos | bolsa do herói rosa |
| Modelo | os depósitos viraram QG | o herói segura um sabre no lugar da espingarda |
| Shader | luz fria no mundo 3D; interface igual | idem |
| Efeitos (WAV) | tom do mod na gravação | tom do mod nos tiros: 272 blocos de 43 ms, contra 0 sem mods |
| Música (OGG) | menu com outra música | não testada |

Música: um trecho do menu original reaparece na outra execução sem mods (0,85) e não na execução com o mod (0,29). As quatro execuções com batalha (todos os mods, mods desligados, base e demonstração) terminaram com 0 falhas de textura, 0 falhas de shader e 0 interrupções de áudio.

### Regras (C)

| Teste | Resultado |
|---|---|
| Dois mods com o mesmo ícone e o mesmo tiro | venceu o último; na tela, o ícone do segundo |
| `icone.png` contra `icone@4x.png` | reconhecidos como a mesma textura |
| 24 recusas num só mod | todas com o motivo; o único arquivo bom foi usado e o jogo abriu normal |
| Hash errado, linha fora do arquivo, resultado diferente, shader inexistente | recusados |
| Dependência ausente, versão baixa, em cadeia e em círculo | desligados, com o motivo |
| `conflicts`, `load_after`, `game`, tipo desconhecido, `api = 3`, DLL sem `code` | como descrito no guia |
| DLL que não carrega | quem depende dela também desliga |
| Mod v1 + mod v2 com DLL, em batalha | ×3 e ×2 deram ×6; herói sem mudança; perfil separado criado e o normal intacto |
| Desligar os mods, no mesmo perfil | volta ao original; nenhum arquivo virtual criado |

**Validadores:** passaram pelos 2.842 arquivos do jogo sem nenhuma recusa indevida.

### Regressão sem mods (C)

- **Janela (G10.4):** abertura, Alt+Enter, maximizar, restaurar e redimensionar idênticos à `g104d`, e `[window]` sem mudança.
- **Áudio (G10.3):** sem interrupções e mesma música.
- **Código:** sem `-DG141`, `loader.cpp` e `shims.cpp` ficam equivalentes aos anteriores; em `mods.cpp` muda só a formatação e um `#include`.
- Comparei com a `g104d`, que na G10.4d mostrei ser igual à `g122c`.

**Erro meu:** uma execução de comparação com a `g122c` abriu no seu monitor, porque essa build não tem `--monitor`. Você interrompeu, eu fechei, e o roteiro agora recusa builds sem a opção.

## 3. Limites

1. **Não há modelos próprios ainda.** Falta o exportador. Só dá para testar trocando modelos do jogo entre si, e isso não pode ser distribuído.
2. **Um shader com erro de sintaxe não é detectado antes.** O jogo pode ficar sem imagem ou fechar.
3. O aviso "é um arquivo do jogo" só reconhece cópias idênticas, não editadas.
4. Uma linha original que o autor edita entra na diferença com a mudança dele. Inserir linhas evita isso.
5. Textos, fontes, cenas e tabelas são recusados. O inglês segue pelo gancho que já existe.
6. Limites: 256 MB por arquivo, 1 GB no total, 4096 pixels por textura.
7. Com mods ligados, os arquivos deles ficam travados até o jogo fechar.
8. Modelo sem algum ponto de apoio ou com menos quadros gera aviso, não recusa.

## 4. O que não verifiquei

- **Desempenho com mods**, nem com texturas ou modelos pesados. A montagem levou até 0,11 s com 7,5 MB.
- **ReShade** junto com a `g141` (fora desta etapa).
- O som ouvido nas caixas; só a gravação.
- Música trocada dentro da batalha e troca de arquivo `.ktx` válido.
- Uma partida longa, batalha até o fim e volta ao mapa com mods.
- Minimizar, Alt+Enter e mudança de LIGHTING com texturas PNG.
- Se PNG tem mipmaps: texturas em PNG podem tremer à distância.
- PNG em céu (recusado) e em folhas de ícones grandes.
- Nomes de arquivo com acento.

## 5. Teste físico

Três mods de demonstração, com desenhos e sons feitos por mim, já estão em `run/mods/`. Eles são ligados por um arquivo à parte, `run/mods-teste.ini`; **o seu `mods.ini` não mudou**. **Usa o seu perfil normal.**

No PowerShell, dentro de `loader-spike`:

```powershell
.\build\g141.exe --monitor 1 --mods-ini run/mods-teste.ini
```

1. **Mapa estratégico:** luz alaranjada, e coração vermelho no botão HEAL.
2. **Batalha:** luz alaranjada, bolsa do herói e dos soldados rosa, e tiro com som de "piu". O relógio, a vida e os botões continuam com a cor normal.
3. Alt+Enter, minimizar e voltar: as mudanças continuam.
4. Termine ou abandone a batalha e volte ao mapa. Feche o jogo.
5. **Conflito:** em `run/mods-teste.ini`, troque `demo_conflito = off` por `on` e abra de novo. O coração fica **azul**. No `logs/run.log` aparecem `G14.1 CONFLICT` e `G14.1 REFUSED` (um PNG estragado de propósito).
6. **Sem mods:** `.\build\g141.exe --monitor 1`. Tudo volta ao original.

Se algo falhar, guarde o `logs/run.log` antes de abrir o jogo outra vez.

## 6. Integridade

- Iguais antes e depois: 144 arquivos (executáveis anteriores, `controls.ini`, `startup.ini`, `graphics.ini`, `mods.ini` e `data.fm` reais), `kroma-studio` 28/28 e os dois APKs.
- Arquivos novos em `run/`: `mods/demo_visual`, `mods/demo_som`, `mods/demo_conflito` e `mods-teste.ini`.
- Código: `src/g141_assets.cpp/.hpp` novos; `#ifdef G141` em `src/mods.cpp`, `src/shims.cpp` e `src/loader.cpp`; `build.sh`. Diferença em `logs/g14/g14_1/G14_1.diff`.
- `.gitignore` e `ROADMAP.md`/`.txt` corrigidos como pedido.
- Nenhum processo do jogo aberto. Sem commit, push ou upload. G12.3, G13, `.fmb2json` e exportador não iniciados.
