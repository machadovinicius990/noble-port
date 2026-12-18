# G2 mínimo: carregar a biblioteca x86-64 no Windows (24/11/2026)

**Resultado:** a biblioteca original foi carregada num processo Windows e executou toda a inicialização até o ponto em que espera a parte gráfica.
- Nesse ponto as threads do jogo estão rodando, e ele fica aguardando janela e OpenGL, que o G2 mínimo não implementa.
- **Isso não significa que o jogo funciona.** Nada foi desenhado, nenhum asset foi lido e não houve menu, som ou entrada.

## 1. Ponto de execução alcançado

Execuções `logs/run-4.log` e `logs/run-5.log`, idênticas nos pontos alcançados; saída 0 nas duas.

| # | Ponto | Evidência no log |
|---|---|---|
| 1 | Imagem mapeada, 210.491 relocações aplicadas (201.837 + 8.654 da PLT), 420 imports resolvidos | `POINT REACHED: image loaded…` |
| 2 | Os 177 construtores estáticos rodaram | `all 177 constructors returned` |
| 3 | `JNI_OnLoad`, com classes e métodos Java ligados pelo JNI falso | `JNI_OnLoad returned 0x10006` |
| 4 | `ANativeActivity_onCreate` → `android_main` → construtor do `AndroidOSPlugin` | log do próprio jogo: `threading done with AndroidOSPlugin constructor` |
| 5 | `onStart`/`onResume` | log do jogo: `APP_CMD_START`, `APP_CMD_RESUME` |
| 6 | Entradas Java `originAppEntry` e `originStart` | log do jogo: `device info…`; cria `internal/` e grava `bug_report.txt` |
| 7 | Threads do jogo criadas e ativas | `FM_InputThread`, `FM_MainThSignal`, `FM_UpdateRender` |
| — | **Parada natural** | `gameThreadAndRenderThread waiting for boot up graphics` |

Nenhum import sem implementação foi chamado (`unimplemented imports actually called: (none)`).

## 2. Falhas encontradas no caminho

| Execução | Falha | Causa | Correção |
|---|---|---|---|
| run-1, run-2 | `abort()` em `AndroidOSPluginOrientationController::initializeIfNecessary` | O jogo chama o Java `doBootUpOrientationSelection` e exige que o objeto `OrientationController::obj` exista depois. No Android, esse Java chama de volta o nativo `originGetBootUpOrientationAppPreference`, que cria o objeto. | O JNI falso repete o que o Java faz: `originGetBootUpOrientationAppPreference(-1, 6)`. Valores lidos no smali do `base.apk`: `AppVars` aceita paisagem e não retrato (6), e a preferência começa em −1. |
| run-3 | Falha de acesso no meu adaptador, logo após `ALooper_addFd` | O jogo pede o looper da thread principal, que no Android sempre existe; o adaptador devolvia nulo. | `ALooper_forThread` cria o looper da thread, como o Android. |

Nenhuma das falhas tinha relação com licença, compra ou integridade.

## 3. Adaptações usadas (todas só na memória deste processo)

- **Canário de pilha:** as 12.618 leituras de `%fs:0x28` foram reescritas na cópia carregada em memória como leitura relativa a uma variável própria. A contagem bateu com o G1; se não batesse, o carregador para antes de alterar qualquer byte. O arquivo não é alterado (hash igual antes e depois).
- **Funções variádicas e `va_list`:**
  - 11 entradas em assembly montam o `va_list` do Linux (`printf`, `snprintf`, `sscanf`, log do Android, `open`, `syscall`…);
  - um formatador próprio lê esse `va_list` (também nas 8 funções `v*`).
- **JNI mínimo, sem nulos:**
  - classes, métodos e objetos falsos, nunca nulos;
  - as chamadas a métodos Java respondem com valores neutros;
  - exceções: a identidade do pacote (`docs/01_source_file_manifest.md:3`), os caminhos de pasta (respondidos com a pasta de teste) e o retorno de chamada de orientação.
- **Adaptadores mínimos de inicialização:**
  - memória, texto e números;
  - threads: pilha de 8 MB já reservada, porque a biblioteca não sonda a pilha como o Windows exige;
  - mutex, condição, TLS, tempo e arquivos;
  - looper com `pipe`;
  - `dl_iterate_phdr`;
  - `setjmp`/`longjmp`.
- **Desligados, como o escopo pede:**
  - rede (erro);
  - OpenSL (retorna "não suportado");
  - EGL/GLES (stubs que só registram a chamada);
  - sensores (nenhum).
- **Aproximações a registrar:**
  - `rand()` não é idêntico ao do Android;
  - locale fixo em "C";
  - imagem mapeada com permissão de escrita e execução (simplificação do experimento).

## 4. O que não foi testado

- **Gráficos:** janela, EGL/GLES via ANGLE, texturas ASTC e `framebuffer_fetch`.
- **Assets:** o jogo pediu `getMainObb`/`getPatchObb`, recebeu texto vazio e seguiu em frente.
- **Áudio, entrada, rede, salvamento e gameplay.**
- **Licença:** a camada Java (licença do Google Play) não roda. Nas funções nativas executadas, nada consultou licença nem pediu resultado de compra; os métodos de compra só foram procurados (`GetMethodID`), nunca chamados. A questão da camada Java continua aberta.

## 5. Próxima decisão

O G2 mínimo terminou e não apareceu bloqueio. Seguir ao **G3 (inicialização até o menu)** exige autorização e decisões:
1. **Gráficos:** janela, EGL/GLES (ANGLE) e descompressão de ASTC. São os candidatos 3 e 5 do G1.
2. **Assets:** como entregar ao jogo o `main.obb` do seu próprio pacote. Ele está dentro de `split_assets_main.config.astc.apk` (ZIP dentro de ZIP, 567 MB). As opções são uma cópia fora do projeto ou ler dentro do APK sem extrair.
3. **Entrada** mínima para navegar no menu.

O critério do G6 (formação multigrupo e multiplicador) continua sendo o que decide se a rota serve ao jogo.

## 6. Como reproduzir

```bash
cd loader-spike
./build.sh                                   # llvm-mingw clang, gera build/g2loader.exe
./build/g2loader.exe --log logs/run-N.log --seconds 30
```

Opções:
- `--lib <caminho>`: padrão `E:/Project noble/analysys/x86_64/liborigingame.so`;
- `--run-dir <pasta>`: padrão `run/data`;
- `--no-java-entries`.

**Arquivos:**
- `src/loader.cpp`: carregador, relocações, canário, registro de falhas, etapas;
- `src/shims.cpp` e `src/shims.hpp`: adaptadores;
- `src/sysv_asm.S`: entradas variádicas, `setjmp`/`longjmp`;
- `logs/run-1…5.log`;
- `HASHES.sha256`.

Os logs 1–3 guardam as falhas e o 4–5 o resultado final.
