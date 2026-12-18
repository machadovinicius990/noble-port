# G3 mínimo: o jogo original até o menu principal no Windows (25/11/2026)

**Resultado:** a biblioteca original x86-64 abriu uma janela no Windows, desenhou a tela de título e chegou ao **menu principal (o Hub: Quartel-General, Arsenal, Tenda dos Oficiais, Quartel)**. O menu respondeu à entrada:
- Enter confirmou o nome;
- o tutorial original abriu;
- um clique passou a fala.

**Isso não significa que o jogo funciona:**
- não houve som;
- nenhuma batalha nem o modo estratégico foram abertos;
- vários serviços do Android estão só simulados (ver §4).

## 1. O que aparece (capturas em `logs/g3-shots/`, execução `logs/g3-run-9.log`)

| Captura | Estado visual |
|---|---|
| `shot-00` (30 s) | Hub ao fundo, pergunta original "WHAT IS YOUR NAME, NOBLEMAN?" com "Jackson S. Grant" |
| `shot-01` (36 s, depois de Enter) | Tutorial do Hub: soldado e fala "Welcome back to the Capitol, Jackson…" |
| `shot-02` (45 s, depois de um clique) | Próxima fala do tutorial ("Our armies are at least a day's march away…") |
| `shot-04` (63 s, depois de Esc e de outro clique) | Hub em 3D (QG com bandeira, quartéis, tenda, carroça, terreno), tutorial destacando o botão de batalha |

A tela de título ("NOBLEMEN ★1896★", "LOADING…") apareceu nas execuções 4 e 5. Ela não foi guardada em PNG nesta pasta: as capturas dessas execuções foram substituídas, e o registro está nos logs.

Contadores da execução 9:
- 1.416 quadros;
- 770 texturas ASTC descomprimidas no envio, 0 falhas;
- 86 shaders e 43 programas compilados, 0 falhas;
- 51 MB lidos do OBB dentro do APK;
- saída 0;
- nenhum import sem implementação chamado.

Diferenças visuais não verificadas: árvores com pontos escuros/roxos (talvez canal alfa ou sRGB do ASTC) e a cena escurecida pelo tutorial. A comparação com o jogo no aparelho não foi feita.

## 2. Como foi feito (tudo em memória, no processo do experimento)

- **Janela e gráficos:**
  - janela Win32 de 1280×720;
  - EGL/GLES pelo ANGLE já instalado no computador (`C:\Program Files (x86)\Steam\bin\cef\cef.win64`, carregado no lugar, sem copiar), sobre Direct3D 11 da RX 580;
  - 114 funções de EGL/GL repassadas da convenção do Linux para a do Windows (`tools/gen_gl.py` → `src/gl_gen.inc`).
- **ASTC:** o ANGLE não tem ASTC. O experimento anuncia a extensão e descomprime cada textura para RGBA8 com o astcenc 5.4.0 que já estava no projeto (`host/dependencies`, só leitura).
- **`main.obb`:** é lido direto de dentro do `split_assets_main.config.astc.apk`. A entrada está guardada sem compressão no byte 444 e tem 567.171.878 bytes. O mesmo vale para o `patch.obb`. **Nenhuma cópia foi criada.** O jogo recebe os caminhos virtuais `/vobb/main.obb` e `/vobb/patch.obb`.
- **Entrada:**
  - clique do mouse → toque (DOWN/UP em quadros separados);
  - Esc → botão Voltar do Android;
  - Enter → tecla Enter.
- **Adaptadores mínimos que o caminho exigiu, com a falha que levou a cada um:**

| Execução | Falha | Adaptação |
|---|---|---|
| 1 | Queda no construtor `SoundEngineOpenSL`: o jogo não testa o retorno de `slCreateEngine` | OpenSL "silencioso": objetos e filas aceitam os dados e descartam; **sem saída de som** |
| 2 | `abort` do Firebase: `inotify_init` falhava | `inotify` devolve um descritor que nunca gera eventos; o Firebase em si não foi implementado |
| 3 | Chamada a endereço 0 na renderização | `eglGetProcAddress` passou a entregar `glGenVertexArraysOES`, `glBindVertexArrayOES`, `glDeleteVertexArraysOES` e `glDiscardFramebufferEXT` do ANGLE |
| 4–7 | Ficava na pergunta do nome sem responder | Investigação: os cliques chegavam, mas o teclado do Android nunca abria |
| 8 | A thread da interface do Android tinha terminado, então o pedido "mostrar teclado" nunca rodava | Essa thread continua atendendo o seu *looper*, como no Android. Efeito colateral: a espera do Google Play caiu de ~43 s para ~15 s |
| 9 | O Java que mostra a caixa de texto não existe | O Java falso repete o que o smali do `base.apk` faz (`showKeyboard` → caixa com o nome atual; OK → `originReceiveInputText(texto, id)`; Cancelar → `""`). A caixa não é desenhada; Enter = OK, Esc = Cancelar |

## 3. Áudio

**Não houve áudio.** O OpenSL é só um substituto silencioso para o jogo não cair. Para ter som seria preciso enviar as filas de buffers ao WASAPI (ou outro sistema de som do Windows).

## 4. Limitações e pontos a registrar

- **Licença, compra e integridade:** nenhuma exigência apareceu, e nada foi contornado.
  - O jogo chamou `requestProducts` (consulta de preços da loja) e `networkRequest`. As duas ficaram sem resposta, e o jogo seguiu.
  - Nenhuma compra foi pedida.
  - O login do Google Play (`authenticate`, execuções anteriores) não teve resposta, e o jogo seguiu sozinho.
- **Serviços desligados ou simulados sem efeito:** rede (`isNetworkAvailable` = falso), Firebase, IronSource (anúncios), sensores e controles.
- **Arquivos gravados pelo próprio jogo:** `data.fm`, `bootup_graphics_prefs.dat` e `bug_report.txt`, todos em `run/data/internal` (pasta do experimento). Não são saves do usuário. O nome confirmado ficou gravado ali.
- **Fora do escopo e não testado:**
  - batalha, modo estratégico, carregar/salvar pelo menu;
  - teclado para digitar texto (só Enter/Esc), mouse sem botão pressionado, roda;
  - tela cheia e outras resoluções;
  - desempenho;
  - outras placas de vídeo.
- **Aproximações:**
  - imagem com permissão de escrita e execução;
  - `rand()` diferente do Android;
  - locale "C".
- **ANGLE:** é o que vem com o Steam (versão 2.1.23105). Distribuir o experimento exigiria um ANGLE próprio.

## 5. Integridade

- `liborigingame.so` (`51AB41BE…D43B`), `split_assets_main.config.astc.apk` (`DA065E15…0C1A`) e `split_assets_patch.config.astc.apk` (`142AE2B6…CD18`): iguais antes e depois (`logs/g3-inputs-before/after.sha256`).
- NobleEngine, host, lotes L1–L4 e o APK: não tocados.
- Executável `build/g3loader.exe` `804CBB00…77D95E1`.
- `HASHES-G3.sha256` lista fontes, logs e capturas.
- Sem commit, push ou upload.

## 6. Como reproduzir

```bash
cd loader-spike
./build.sh        # compila o astcenc uma vez, gera build/g3loader.exe
./build/g3loader.exe --log logs/g3-run-N.log --seconds 70 \
    --shot 30 --enter 32 --shot 36 --click 40:640,180 --shot 45
```

Outras opções:
- `--esc <t>`;
- `--size LxA`;
- `--angle-dir <pasta>`.

O roteiro precisa de ~18 s para o jogo chegar ao Hub. A janela também aceita mouse e Enter/Esc de verdade.

Logs:
- `g3-run-1` a `g3-run-8`: as falhas e investigações da tabela do §2;
- `g3-run-9`: o resultado final.

O `build/g2loader.exe` do G2 continua no lugar.

## 7. Próxima decisão

O G3 mínimo deu resultado positivo. Pela ordem do relatório de retrospectiva, o que falta decidir é:

1. **Som:** OpenSL → WASAPI.
2. **Próximos portões com o jogo original:**
   - G4: uma batalha e um turno estratégico;
   - G5: salvar, carregar e reiniciar;
   - G6: os extras obrigatórios (formação arrastada de vários esquadrões e multiplicador de tamanho de unidade). O G6 é o critério que diz se essa rota serve ao jogo que você quer.
