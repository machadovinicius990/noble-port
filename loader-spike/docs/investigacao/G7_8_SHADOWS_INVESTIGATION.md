# G7.8 — Por que as sombras não podem ser ativadas

2026-12-01. Somente investigação; entregue para revisão, **sem aceite**. Nada foi corrigido. `src/*`, `build.sh`, `g77loader.exe` e `graphics.ini` intactos; os experimentos estão só em `logs/g78/`.

**[C]** lido no código, log, memória ou imagem; **[I]** inferência; **[ND]** não determinado.

## Conclusão

1. **A mensagem é do jogo original** ("Your device does not support this graphics option."). Hoje quem a provoca é: com `device_memory = zero`, a RAM 0 informada pelo carregador **e** a trava da G7.7; com `real`, **só a trava da G7.7** [C].
2. **As sombras funcionam no PC.** O mapa de sombra é criado, desenhado e amostrado certo. Dois defeitos independentes impedem que apareçam:
   - **LIGHTING High (deferred): ambiente.** O jogo lê a textura de profundidade da cena enquanto ela está presa ao mesmo FBO. No ANGLE/Direct3D 11 a leitura não devolve a profundidade, e todo ponto parece estar a cerca de 12 unidades da câmera. Lendo de uma cópia, **as sombras aparecem** [C].
   - **LIGHTING Low (luz simples): jogo.** A matriz já entrega a profundidade em 0..1 e o shader converte de novo; tudo dentro do mapa de sombra fica na sombra. Desfazendo a segunda conversão, **as sombras aparecem e o escurecimento some** [C].
3. O defeito da deferred é maior que as sombras: com a cópia também voltam a **névoa distante e as luzes pontuais** do mapa [C].
4. Nenhuma extensão obrigatória está faltando [C].

Provas: `PAR-1` (mapa, High), `PAR-2` (mapa, Low), `PAR-3` (batalha, climas diferentes), `PROF-profundidade-lida.png`.

## 1. Origem da mensagem [C]

- **Chave:** `MESSAGE_GRAPHICS_NOT_SUPPORTED_GENERIC`, texto 0x367, registrada em +0xb60006. Texto embutido em 0x851b42 e nos `origin_strings_v1_*.csv` do pacote. Em português: "Seu dispositivo não aceita essa opção gráfica." Há 11 idiomas: de, en, es, fr, it, ja, ko, pt, ru, zh-hans, zh-hant.
- **Não é do carregador:** não está em `src/*`.
- **Quem exibe:** `GameOptionsList::optionChanged`, +0x10e6f83 a +0x10e6ffc: pega a mensagem da próxima escolha (`GraphicsOptionChoice::getMessage`) e, se não estiver vazia, chama `OriginApplication::openAlertMessage`.
- **Por que ao tocar:** sem suporte, SHADOWS só tem a escolha "Off". O toque volta para ela mesma, e é nela que a mensagem foi gravada (+0x124895b).
- Há outra parecida, `error_device` ("This device can't do this.", 0x444), usada em outro trecho da função. Não é a que aparece aqui.
- Reproduzida na `g77loader`: `A-shadow-click.png`. **Um toque basta.** Um arrasto curto sobre a linha não mostrou a mensagem no instante da captura.
- **SOFT SHADOWS não tem mensagem:** travada, fica com uma escolha só e o toque não faz nada (`A-soft-click2`, `C-2-soft`).

## 2. Testes que levam à mensagem

| Teste (endereço) | Valor hoje | Valor no celular | Efeito se falhar |
|---|---|---|---|
| `_supportsDepthTexture` (+0x12488f8); vira 1 com GLES ≥ 3.0 (+0xe95a9f) | 1 nos dois modos [C] | 1 se GLES 3.0 [I]; aparelho [ND] | SHADOWS só com Off + mensagem |
| **RAM > 300 (+0x124890b)** | **0 com `zero`**; 16273 com `real`. **A trava da G7.7 faz este teste falhar sempre** [C] | MB reais: `totalMem / 1048576` (G7.3) [C]; número do aparelho [ND] | SHADOWS só com Off + mensagem |
| RAM > 300 e estêncil/profundidade (+0xe7044a) | passa só com `real`; **não** está na trava [C] | [ND] | `shadows_mode` só com Off + mensagem (linha escondida) |
| RAM > 300 (+0xe733d4, +0xe73401) | a trava faz falhar sempre [C] | [ND] | `shadows_mode` aplicado como 0; sem mensagem |
| Texturas ETC com alfa (+0xe70e1a) | não [C: LIGHTING tem duas escolhas] | [ND] | mensagem em LIGHTING, não em SHADOWS |
| Suporte a blur do driver (+0xe70bb8) | não passa no teste do motor [I] | [ND] | mensagem em `shadowmap_blur1` (linha escondida) |

**Potência da GPU e extensões não entram** na condição de SHADOWS [C]. A potência (999; o mínimo é 2) entra só na luz deferred, junto com RAM ≥ 600.

## 3 e 4. Trava da G7.7 × `device_memory` [C]

`MENU-matriz.png`, `PAR-4` e `PAR-5`. "Sem trava" é `logs/g78/g78diag-nolock.exe`, compilado à parte.

| `device_memory` | Trava | SHADOWS | SOFT SHADOWS | Execução |
|---|---|---|---|---|
| zero | com (entregue) | Off + mensagem | Off, toque sem efeito | A |
| zero | sem | **Off + mensagem** (RAM 0) | aceita On, sem mensagem | B |
| real | com (entregue) | Off + mensagem | Off, toque sem efeito | C |
| real | sem | **High, Ultra, Off… sem mensagem** | aceita On | D |

Portanto, com `real`, a mensagem que você vê é efeito da minha trava: o jogo aceitaria a opção.

## 5. LIGHTING High: por que não aparecem [C, salvo indicação]

Rastreei quadros de batalha (E, F, G) chamada a chamada (`logs/g78/trace-*/frame-*.txt`):

| Etapa | Resultado |
|---|---|
| Mapa de sombra | `DEPTH_COMPONENT` 1536×1536, comparação ligada (`LEQUAL`) |
| FBO | completo (0x8cd5) |
| Passo executado | sim: 11 desenhos, 270.207 índices, só profundidade |
| Conteúdo | certo: terreno e herói visíveis (`E-depth-shadow.png`); no mapa estratégico, as peças (`Q-mapa-de-sombra.png`) |
| Amostrado na luz | sim: desenho da luz do sol, programa 142, `sampler2DShadow` na unidade 7 |
| Matriz da amostragem | idêntica à do desenho, com a profundidade convertida para 0..1 |
| **Profundidade da cena** | **`tex15` é amostrada (unidade 5) e está presa ao FB2, onde se desenha** |

**A quebra:** a luz precisa da profundidade da cena para achar a posição de cada ponto.
- Pela própria conta do shader, uma leitura 0 dá 24,008 ÷ 2,0007 = **12,0** em qualquer lugar.
- Fiz o shader mostrar o que leu: um valor constante abaixo de 20 na tela inteira (`PROF`, esquerda). Com a cópia, distâncias corretas (direita).
- Com a posição errada, todo ponto consulta o mapa no lugar errado e sai iluminado.

**Experimento:** copiar `tex15` antes do desenho da luz e ler a cópia. Sombras do herói e das peças aparecem (H, Q). Mapa, brilho 95,5 → 79,2, com as sombras visíveis.

**Por que o ambiente:** é um ciclo de leitura e escrita na mesma textura, resultado indefinido no GLES [I, regra geral]. O caminho alternativo do motor, `framebuffer_fetch`, não existe no ANGLE (`_supportsFrameBufferFetch` = 0) [C]. Que no celular funcione é [I].

## 6. LIGHTING Low: por que escurece [C]

- A matriz `shadowMapSingleMatrix` já traz z em 0..1: cada termo é 0,5·z + 0,5·w da matriz com que o mapa foi desenhado.
- O shader (`trace-K/shader-305.glsl`, linha 113) faz `xyz*(0,5/w) + 0,5`, convertendo z **outra vez**. O z resultante é sempre maior que o gravado, e tudo dentro da área do mapa vira sombra.
- Não é efeito da troca ao vivo: reiniciando em Low é igual (L).

| Mapa estratégico, LIGHTING Low, mesma cena | Brilho médio |
|---|---|
| Sombras Off | 74,2 |
| Sombras ligadas, como é (N) | **48,6** |
| Sombras ligadas, sem a segunda conversão (O) | **67,8**, com sombras corretas |

O erro é aritmético, entre a matriz e o shader do próprio jogo. É provável que exista no celular [I]. Na batalha nublada (M) não deu para concluir pela imagem.

## 7. ANGLE e GPU [C] (`trace-R/caps.txt`, 131 extensões)

| Item | Valor |
|---|---|
| API | GLES 3.0, ANGLE 2.1.23105, Direct3D 11, RX 580 |
| Profundidade 16, 24, 32F, 24/8 e sem tamanho: textura, FBO só de profundidade e comparação | todos funcionam, 0 erros |
| Textura máxima / renderbuffer | 16384 / 16384 |
| Unidades por shader / combinadas | 16 / 32 |
| Amostras, anexos de cor | 8, 8 |
| Presentes | `ANGLE_depth_texture`, `OES_depth24`, `OES_depth32`, `OES_packed_depth_stencil`, `EXT_shader_texture_lod`, `EXT_discard_framebuffer` |
| **Ausente** | `EXT_shader_framebuffer_fetch` (opcional; caminho alternativo da deferred) |

`glPolygonOffset` não é usado pelo motor. Nenhum FBO incompleto em nenhuma execução.

## 8. Comparação com o celular

- **Sombras: não há dado.** A captura de opções do aparelho (`WhatsApp Image 2026-10-27 at 18.42.22.jpeg`) mostra SOMBRAS DESLIGADO e ILUMINAÇÃO BAIXO. Não sei se lá elas ligam, nem se as capturas de batalha têm a mesma configuração.
- Duas capturas de batalha do aparelho (`22.41.14 (3)`, `22.47.30`) têm névoa ao longe. No PC com deferred ela some; com a cópia, volta (`H-look`). É coerente com a seção 5, mas são cenas diferentes.

## De quem é cada coisa

| | Jogo | Trava G7.7 | Ambiente (carregador/ANGLE) |
|---|---|---|---|
| Mensagem e regra RAM > 300 | sim | — | — |
| Mensagem com `zero` | — | também a provoca | RAM 0 informada |
| Mensagem com `real` | — | **sim** | — |
| SOFT SHADOWS inerte | — | **sim** | — |
| High sem sombras, névoa e luzes | lê e anexa a mesma textura | — | **ANGLE/D3D11 não devolve a leitura** |
| Low escuro | **conversão dupla de z** | — | — |

## Recomendação (nada implementado)

| Opção | O que é | Risco | Esforço |
|---|---|---|---|
| **A. Corrigir no carregador** (recomendada) | A1: copiar a profundidade antes dos desenhos que a leem (High). A2: corrigir uma linha do shader ao compilar (Low). A3: retirar a trava, depois de A1 e A2 | A1 médio: custo de GPU não medido, e **muda a imagem inteira da deferred**. A2 baixo, mas altera um erro do original: é decisão de fidelidade. A3 baixo | A1 médio; A2 pequeno; A3 mínimo |
| **B. Manter travado e tirar a opção do menu** | Esconder SHADOWS e SOFT SHADOWS | Baixo, mas névoa e luzes da deferred continuam erradas | Pequeno |
| **C. Inviável sem o aparelho** | Parar | — | — |

**C está descartada pela evidência:** as sombras apareceram aqui. O aparelho só faria falta para comparar a aparência. Se escolher A, sugiro A1 sozinha primeiro, com FPS medido.

## Não testado

- Custo de A1; sombras em sessão longa; níveis Low, Med e Ultra com as correções; SOFT SHADOWS com a profundidade corrigida (usa a mesma textura; [ND] se aparece).
- Os riscos brancos da chuva (G7.6, G5) com a profundidade corrigida: não observei.
- Batalha com sol forte em LIGHTING Low corrigida; Skirmish; placa de vídeo que não seja AMD.
- Outros backends do ANGLE.

## Incidentes

- A execução D (diagnóstico, `real`, sem trava) **caiu ao fechar** (`GamePlayer::save` → `Object::getSaveString`, +0xe46a10), com o menu de opções aberto. As outras 18 fecharam com saída 0. Causa [ND]; pode vir do código de diagnóstico.
- Duas execuções de visualização foram descartadas por erro meu na montagem do shader (`logs/g78/discarded/`).

## Integridade

- `hashes-before.sha256` e `hashes-after.sha256` **iguais**: `data.fm` `e25e4b517a14eee47d0753c819329b9f246d6e54b0fe9938e124cc50c25d36ef`, perfil real, `src/*`, `build.sh`, `g77loader.exe`, `g73loader*.exe`, `graphics.ini`, `controls.ini`, biblioteca, APKs e AGENTS.md.
- 19 execuções, todas em cópias (`logs/g78/run-copy-*`). 0 tiros, AP 22 e HE 80; anúncio recusado; loja não aberta; 0 chamadas de compra ou de exibir anúncio. 0 falhas de shader e programa nas 18 com estatística.
- Diagnóstico: `logs/g78/src/` (cópia do código + `gltrace.inc`), três executáveis `g78diag-*.exe` em `logs/g78/`. Sem flags novas nem chaves de `.ini`; os experimentos usam variáveis de ambiente só desses executáveis. O executável foi recompilado ao longo da sessão, conforme o rastreador crescia (`patch*.py`).
- Sem commit, push ou upload. Hashes das evidências: `G7_8_HASHES.sha256`.
