# Como criar e instalar mods

Este guia é para quem quer instalar um mod ou escrever um. Ele vale para o loader do PC (`g82loader.exe` em diante) com a biblioteca do jogo `51ab41be…`, e descreve a **API versão 1**.

**Mods só de arquivos (texturas, modelos, sons, shaders), sem DLL:** veja o §11. Exigem o `g141.exe` ou mais novo.

## 1. O que é um mod aqui

- Um mod é um arquivo **DLL** do Windows. O loader o carrega quando o jogo abre.
- Cada mod fica na sua própria pasta, em `loader-spike/run/mods/<id>/`.
- O arquivo `loader-spike/run/mods.ini` diz quais mods ligar e em que ordem.
- O jogo e a biblioteca não são alterados no disco. Tudo acontece na memória, só enquanto o jogo está aberto.
- Se a biblioteca do jogo for outra versão, nenhum mod é carregado, e o log diz por quê.

O que um mod pode fazer na versão 1:

- multiplicar a **vida** e o **dano** das unidades quando elas são criadas para uma batalha;
- saber, de cada unidade, o tipo, a equipe e se é o herói;
- ler as próprias configurações e escrever no log;
- ser avisado quando o jogo salva e quando carrega o perfil.

O que a API **não** oferece: escrever no save, compras, moeda premium, anúncios ou rede.

## 2. Instalar um mod

```
loader-spike/run/
  mods.ini
  mods/
    unit_multiplier/
      mod.ini
      mod.dll
```

Para instalar:

1. Crie a pasta `run/mods/<id>/`, com o id do mod.
2. Coloque nela o `mod.ini` e o `mod.dll` (o nome da DLL é sempre `mod.dll`).
3. Acrescente a linha `<id> = on` em `run/mods.ini`.
4. Abra o jogo.

**Regras do id:**

- só letras minúsculas, números e `_`, de 1 a 32 caracteres;
- o nome da pasta é o id.

**Segurança da pasta:** a pasta tem de estar dentro de `run/mods/`. Uma pasta que seja um atalho (link ou junção do Windows) é recusada, porque poderia levar para fora de `mods/`.

## 3. `mods.ini`: ligar e desligar

```ini
[mods]
unit_multiplier = on
outro_mod = off
```

- **A ordem das linhas é a ordem de carga.** Ela importa quando dois mods mexem na mesma coisa (veja o §5).
- Os valores aceitos são `on` e `off`. Qualquer outro valor é ignorado, com aviso.
- Linhas que começam com `#` ou `;` são comentários.
- Linhas fora da seção `[mods]` são ignoradas, com aviso.
- Se o mesmo id aparece duas vezes, só vale a primeira.
- **`mods.ini` ausente, vazio ou com todos em `off`:** nenhum mod é carregado e nada no jogo muda.
- O loader **nunca** reescreve o seu `mods.ini`.

## 4. `mod.ini`: dados e configuração do mod

```ini
[mod]
id = unit_multiplier
name = Multiplicador de unidades
version = 1.0
api = 1

[settings]
multiplier = 2.0
```

| Campo | Obrigatório | Para que serve |
|---|---|---|
| `id` | sim | Tem de ser igual ao nome da pasta. |
| `name` | não | Nome que aparece no log. |
| `version` | não | Versão do mod, só para informação. |
| `api` | sim | Versão da API para a qual o mod foi escrito: um número inteiro. Hoje o loader aceita até `1`. |
| `[settings]` | não | Configurações do próprio mod, com chaves livres. O mod as lê pela API (§5). |

**O que acontece quando algo está errado** (conferido no teste 5 da G8.2):

| Situação | Resultado |
|---|---|
| Id inválido em `mods.ini` (ex.: `Bad-Id`) | Linha ignorada, com aviso. |
| Id repetido em `mods.ini` | A segunda linha é ignorada, com aviso. |
| Valor diferente de `on`/`off` | Linha ignorada, com aviso. |
| Seção desconhecida em `mods.ini` ou `mod.ini` | Ignorada, com aviso. |
| Pasta do mod ausente | Mod ignorado, com aviso. |
| Pasta é um link | Mod ignorado, com aviso. |
| `mod.ini` ausente | Mod ignorado, com aviso. |
| `id` do `mod.ini` diferente da pasta | Mod ignorado, com aviso. |
| `api` vazio, não numérico ou menor que 1 | Mod ignorado, com aviso. |
| `api` maior que a do loader | Mod ignorado, com aviso. |
| `mod.dll` ausente | Mod ignorado, com aviso. |
| `mod.dll` não carrega (ex.: DLL de 32 bits ou arquivo inválido) | Mod desligado nesta sessão, com aviso e o código de erro do Windows. |
| `mod_set_api` devolve um valor diferente de 0 | Mod desligado nesta sessão, com aviso. |
| Chave desconhecida em `[mod]` | Ignorada, com aviso; o mod segue ligado. |
| Existe `disabled.txt` na pasta (queda anterior, §8) | Mod desligado, com aviso. |

Em todos os casos **os outros mods seguem normalmente**.

`mod_init` não devolve nada, portanto não tem como "falhar" de forma educada. Um mod que encontra um problema deve recusar já em `mod_set_api`. Se `mod_init` derrubar o jogo, vale o §8.

## 5. Escrevendo um mod

### Linguagem e compilador

- Use C, ou C++ com as funções exportadas em `extern "C"`.
- A DLL tem de ser de **64 bits**. Uma DLL de 32 bits não carrega (erro 193 no log).
- O jogo usa outra convenção de chamada, mas o loader faz a conversão. Por isso o mod é uma DLL comum do Windows e pode ser compilado com MSVC, GCC ou Clang.
- Só é preciso o cabeçalho `loader-spike/include/noblemen_mod.h`.
- Foi testado com Clang (llvm-mingw). MSVC deve funcionar, mas ainda não foi testado.

### Funções que o mod pode exportar

Todas são opcionais. O loader chama só as que encontrar.

```c
int  mod_set_api(const nm_api* api);                        /* primeira; 0 = aceito */
void mod_init(void);                                        /* uma vez, na abertura */
void mod_on_unit_stats(int unit_id, float* hp, float* dmg); /* unidade sendo criada */
void mod_on_unit_spawn(int unit_id);                        /* unidade pronta */
void mod_on_save(void);                                     /* antes de o jogo salvar o perfil */
void mod_on_load(void);                                     /* depois de o jogo ler o perfil */
```

| Função | Quando é chamada |
|---|---|
| `mod_set_api` | Primeiro de tudo. Entrega a API ao mod. Guarde o ponteiro: ele vale até o jogo fechar. Devolver qualquer valor diferente de 0 desliga o mod nesta sessão. **Sem ela o mod não lê configurações nem escreve no log.** |
| `mod_init` | Uma vez, na abertura, antes de o jogo começar. Nesse momento nada do jogo pode ser lido ainda. |
| `mod_on_unit_stats` | Quando uma unidade é criada para uma batalha, antes de a vida dela ser definida. É aqui que se mexe em vida e dano. |
| `mod_on_unit_spawn` | A mesma unidade, depois de o jogo terminar de prepará-la. |
| `mod_on_save` | Logo antes de o jogo gravar o perfil. |
| `mod_on_load` | Logo depois de o jogo ler o perfil, na abertura. |

Todas, exceto `mod_set_api` e `mod_init`, rodam na thread do jogo, uma de cada vez. Os mods são chamados na ordem do `mods.ini`.

### A API

```c
typedef struct {
    int size;      /* preencha com sizeof(nm_unit_info) antes de chamar */
    int type;      /* tipo da unidade: 1000..1066, ou 18000 para oficial */
    int team;      /* número da equipe */
    int is_local;  /* 1 = equipe do jogador */
    int is_hero;   /* 1 = herói, de qualquer lado */
} nm_unit_info;

typedef struct {
    int size, version;
    void  (*log)(const char* text);
    float (*setting_float)(const char* key, float def);
    int   (*setting_int)(const char* key, int def);
    int   (*unit_info)(int unit_id, nm_unit_info* out);
    int   (*save_value)(const char* key, char* out, int n);
} nm_api;
```

| Serviço | O que faz |
|---|---|
| `log(texto)` | Escreve uma linha no log, com o id do mod na frente. |
| `setting_float(chave, padrão)` | Lê um número de `[settings]` do **seu** `mod.ini`. Se a chave não existe, devolve o padrão. Se o valor não é um número, devolve o padrão e avisa no log. |
| `setting_int(chave, padrão)` | O mesmo, para números inteiros. |
| `unit_info(id, &info)` | Preenche os dados da unidade. Devolve 1 se conhece a unidade e 0 se não conhece. |
| `save_value(chave, saída, n)` | Leitura do save. Na versão 1 não há nenhuma chave: devolve sempre 0. |

`version` só cresce. Campos novos entram sempre no fim da estrutura, então um mod feito para a versão 1 continua funcionando com loaders mais novos.

Chame `setting_*` e `log` de dentro das funções do mod. Chamados de uma thread criada pelo próprio mod, eles não sabem a que mod pertencem: devolvem o padrão e escrevem `?` no lugar do id.

### Regras importantes

- **`unit_id`** é um número que o loader dá a cada unidade criada. Ele vale até o fim da batalha, não é reaproveitado na mesma sessão e nunca é um ponteiro.
- **`hp` e `dmg` são multiplicadores, não valores.** O primeiro mod recebe 1,0 em cada um. Cada mod multiplica sobre o resultado do anterior:
  - mod A com 2,0 e mod B com 1,5 dão 3,0;
  - depois de cada mod, o resultado tem de ser um número finito entre 0,1 e 10; se não for, a mudança daquele mod é descartada, com aviso, e o valor anterior fica.
- **Como o jogo aplica o resultado:** o loader soma `(resultado − 1)` como um bônus do próprio jogo, igual ao das cartas. Por isso, com uma carta de +20% ativa, ×2,0 dá ×2,2 e não ×2,4. Sem cartas, ×2,0 dá exatamente ×2,0.
- **O dano** vale para todas as armas da unidade, no mínimo e no máximo. **A vida** é arredondada pelo jogo: 47,5 vira 48.
- **Vida e dano não vão para o save.** Valem só para a unidade daquela batalha.
- **Multiplicar não aumenta o número de soldados.** Isso não faz parte da versão 1.
- **Multiplayer:** os mods não são usados em partidas em rede. O loader do PC não tem rede.

## 6. Segurança

- Uma DLL roda **dentro do processo do jogo**. Ela pode fazer qualquer coisa que um programa faz no seu PC, inclusive ler e apagar arquivos. A regra "o mod só usa a API" é um combinado, não uma barreira.
- **Instale só mods de quem você confia.**
- O loader só carrega o que está ligado em `mods.ini`, de dentro de `run/mods/`. Nenhuma outra DLL é procurada.
- Isolar mods de verdade exigiria outro formato, como scripts ou um processo separado. Não é o caso desta versão.

## 7. Perfil separado

- Com **qualquer** mod ligado, o jogo usa `run/data-mods/` em vez de `run/data/`.
- Na primeira vez, `run/data-mods/` é criada como cópia de `run/data/`.
- Desligando todos os mods, o jogo volta a usar `run/data/`, que não foi tocada.
- **O que se faz com o mod fica com o mod.** Uma batalha vencida por causa dele grava recompensas e território em `run/data-mods/`, e isso não se desfaz ao tirar o mod. O seu perfil normal fica protegido porque é outra pasta.
- Se a cópia for interrompida, sobra `run/data-mods.tmp`. Enquanto ela existir, o loader desliga os mods e avisa. Apague essa pasta para que ele tente de novo.
- Quem abre o loader com `--run-dir <pasta>` tem a cópia em `<pasta>-mods`.

## 8. Queda e recuperação

- Se o jogo cair dentro de um mod, o log mostra `G8 MOD CRASH: the fault is in mod <id>` antes de o jogo fechar.
- O loader grava `run/mods/<id>/disabled.txt`. Na abertura seguinte esse mod vem desligado, com aviso, e os outros seguem.
- **Para religar:** apague `run/mods/<id>/disabled.txt`.
- O loader não tenta continuar depois de uma queda: o jogo fecha.
- A queda é atribuída a um mod quando acontece dentro da DLL dele ou enquanto o loader o está chamando.
- Um mod que trata as próprias exceções (SEH do Windows) também é encerrado, porque o loader age primeiro.

## 9. Lendo o log

- O log fica em `loader-spike/logs/run.log`, ou no arquivo indicado com `--log`.
- Os testes da G8.2 estão em `loader-spike/logs/g82/run-*.log`.
- Toda linha dos mods começa com `G8`.

| Linha | Significado |
|---|---|
| `G8 mods: run/mods.ini absent; no mod, no hook` | Sem `mods.ini`: jogo normal. |
| `G8 mods: no mod on in run/mods.ini; no hook` | Todos desligados: jogo normal. |
| `G8 mods: <id> off` | O mod está `off` no `mods.ini`. |
| `G8 mods: <id> ignored: <motivo>` | Problema de instalação (tabela do §4). |
| `G8 mods: <id> off: mod.dll does not load (Windows error N)` | A DLL não carregou. 193 = DLL inválida ou de 32 bits; 126 = falta uma DLL da qual o mod depende. |
| `G8 mods: <id> off for this session: mod_set_api returned N` | O próprio mod recusou. |
| `G8 mods: <id> on ('nome' versão): set_api 1 init 1 ...` | Mod ligado. Os números dizem quais funções ele exporta (1 = exporta). |
| `G8 mods: profile in use ...-mods` | Qual pasta de perfil está em uso. |
| `G8 mods: hooks installed: ...` | Os pontos de ligação com o jogo foram conferidos e instalados. |
| `G8 mods: the hook points do not match ...; mods off` | A biblioteca não é a esperada: mods desligados. |
| `G8 mods: the library is ..., not ...` | Biblioteca de outra versão: nenhum mod carregado. |
| `G8 mod <id>: <texto>` | Mensagem escrita pelo mod com `log`. |
| `G8 mod <id>: hp of unit N = X discarded (...)` | O mod devolveu um valor fora da faixa ou não finito. |
| `G8 unit N: type T team E local L hero H officer O -> hp xA dmg xB; health V/M, weapon damage D1-D2` | Uma unidade criada, com o multiplicador final e os valores que o jogo usou. |
| `G8 MOD CRASH: ...` | Queda dentro de um mod (§8). |

## 10. Exemplo completo: `unit_multiplier`

Este é o mod de prova, instalado em `run/mods/unit_multiplier/`. Ele multiplica a vida e o dano de todas as unidades, dos dois lados, **exceto os heróis**. O código abaixo é o de `run/mods/unit_multiplier/unit_multiplier.c`:

```c
/* unit_multiplier: multiplies health and damage of every unit except the heroes (G8.2 proof mod). Only noblemen_mod.h is needed. */
#include <stdio.h>
#include "noblemen_mod.h"
static const nm_api* api;
NM_EXPORT int mod_set_api(const nm_api* a) { if (!a || a->version < 1) return 1; api = a; return 0; }
NM_EXPORT void mod_init(void) {
    char t[96]; snprintf(t, sizeof t, "loaded, multiplier %.3f", api->setting_float("multiplier", 2.0f)); api->log(t);
}
NM_EXPORT void mod_on_unit_stats(int id, float* hp, float* dmg) {
    nm_unit_info u = { sizeof u };
    if (!api->unit_info(id, &u) || u.is_hero) return;
    float m = api->setting_float("multiplier", 2.0f);
    *hp *= m; *dmg *= m;
}
```

O que cada parte faz:

- `mod_set_api` guarda a API e recusa (devolve 1) se ela não existir.
- `mod_init` escreve no log o multiplicador que vai usar.
- `mod_on_unit_stats` pergunta quem é a unidade, pula o herói e multiplica vida e dano pelo valor de `multiplier`.

### Passo a passo

1. **Crie a pasta** `loader-spike/run/mods/unit_multiplier/`.
2. **Crie o `mod.ini`** nela:
   ```ini
   [mod]
   id = unit_multiplier
   name = Multiplicador de unidades
   version = 1.0
   api = 1

   [settings]
   # 0.1 to 10: health and damage of every unit except the heroes, both sides
   multiplier = 2.0
   ```
3. **Compile a DLL**, de 64 bits, a partir de `loader-spike/`.
   - Com Clang (llvm-mingw), como foi feito nos testes:
     ```
     x86_64-w64-mingw32-clang -O2 -shared -Iinclude -o run/mods/unit_multiplier/mod.dll run/mods/unit_multiplier/unit_multiplier.c
     ```
   - Com MSVC, num "x64 Native Tools Command Prompt" (não testado):
     ```
     cl /LD /O2 /Iinclude run\mods\unit_multiplier\unit_multiplier.c /Fe:run\mods\unit_multiplier\mod.dll
     ```
4. **Ligue o mod** em `run/mods.ini`, trocando `off` por `on`:
   ```ini
   [mods]
   unit_multiplier = on
   ```
5. **Abra o jogo** com `g82loader.exe`. No log devem aparecer, nesta ordem:
   ```
   G8 mods: unit_multiplier on ('Multiplicador de unidades' 1.0): set_api 1 init 1 unit_stats 1 unit_spawn 0 save 0 load 0
   G8 mods: profile run/data copied to run/data-mods (first time)
   G8 mod unit_multiplier: loaded, multiplier 2.000
   ```
   Em batalha, cada unidade gera uma linha `G8 unit N: ... hp x2.000 dmg x2.000`; o herói aparece com `x1.000`.
6. **Para desligar**, volte a linha para `unit_multiplier = off`. O jogo volta a usar `run/data/`.

Valores medidos na missão 1 (G8.2, teste 2):

| Unidade | Sem mod | `multiplier = 2.0` | `multiplier = 0.5` |
|---|---|---|---|
| Infantaria inimiga: vida / dano | 95 / 100 | 190 / 200 | 48 / 50 |
| Oficial aliado: vida / dano | 1125 / 77,5 | 2250 / 155 | 563 / 38,75 |
| Herói: vida / dano | 300 / 81 | 300 / 81 | 300 / 81 |

## 11. Mods sem DLL: arte, som e shaders (`g141.exe` em diante)

O jogo procura cada arquivo primeiro no `patch.obb` e depois no `main.obb`. O loader entrega ao jogo um `patch.obb` virtual com os arquivos dos mods na frente. Os APKs não mudam e nada é gravado no disco.

```
run/mods/meu_mod/
  mod.ini
  assets/            texturas, modelos e sons, com o nome que o jogo usa (subpastas são livres)
  shaders/           diferenças de shader (.nmpatch)
```

### `mod.ini` versão 2

```ini
[mod]
id = meu_mod
name = Meu mod
version = 1.2
api = 2
type = assets, shader
requires = outro_mod >= 1.0
load_after = mais_um
conflicts = mod_rival
save = shared
new = meu_som.wav
```

| Campo | Para que serve |
|---|---|
| `api = 2` | Liga o manifesto novo. `api = 1` continua sendo um mod de DLL, sem mudança. As funções da DLL são as mesmas nas duas versões. |
| `type` | O que o mod traz: `assets`, `shader`, `code` (DLL). Pode listar vários. Obrigatório. |
| `requires` | Mods que precisam estar ligados, com versão mínima opcional. Sem eles, este fica desligado. |
| `load_after` | Carrega depois desses, se estiverem ligados. |
| `conflicts` | Não funciona junto com esses. O que vier depois na ordem é desligado. |
| `save` | `shared` (padrão): perfil normal. `separate`: `run/data-mods/`. **Mod com DLL usa sempre o perfil separado.** |
| `new` | Arquivos que o jogo não tem. Sem isso, um nome desconhecido é recusado: quase sempre é erro de digitação. |
| `game` | Começo do SHA-256 da biblioteca para a qual o mod foi feito. Opcional. |

### Ordem e conflitos

1. Vale a ordem do `mods.ini`, ajustada por `requires` e `load_after`.
2. Se dois mods trazem o mesmo arquivo, **vale o do último**. O log mostra: `G14.1 CONFLICT gunshot1.wav: mod_b wins over mod_a`.
3. Um arquivo inválido é recusado sozinho; o jogo usa o original e o resto do mod continua. Modelo e `.xml` são recusados juntos.

### Arquivos aceitos

| Tipo | Regras |
|---|---|
| `.png` | RGBA, 8 bits, sem entrelaçamento, até 4096 pixels. Substitui a textura com o mesmo nome, em todas as variantes (`@2x`, `@4x`). `icone.png` vale para `icone@4x.pvr.astc.ktx`. Em ícones, use o mesmo tamanho do original, que aparece no log. |
| `.pvr.astc.ktx` | ASTC, com o nome exato do jogo. |
| `.wav` | PCM, 8 ou 16 bits, mono ou estéreo, 8.000 a 48.000 Hz. |
| `.ogg` | Vorbis, mono ou estéreo (músicas). |
| `.fmb2` e `.xml` | Modelo e seus materiais e animações. |
| `.nmpatch` | Diferença de shader, em `shaders/`. |

Textos (`.csv`), fontes, cenas e shaders inteiros são recusados nesta versão. Maiúsculas e minúsculas importam.
Os arquivos ficam travados enquanto o jogo está aberto: feche o jogo para editá-los.

### Shaders como diferença

Um shader inteiro traria texto do jogo, por isso só se distribui a diferença. Com Python 3, a partir de `loader-spike/`:

```
py -I tools/nm_shader_patch.py extract DL_Lighting.vsh C:/trabalho/DL_Lighting.vsh
   (edite a sua cópia; ela não pode ser distribuída)
py -I tools/nm_shader_patch.py make C:/trabalho/DL_Lighting.vsh run/mods/meu_mod/shaders/DL_Lighting.vsh.nmpatch
```

O arquivo guarda o SHA-256 do original, os números das linhas e só as linhas novas:

```
nmpatch 1
file = DL_Lighting.vsh
base_sha256 = 05d4…
result_sha256 = 9f83…
@ insert 528
|	fout.colorData.rgb *= float3(1.35, 0.95, 0.55);
```

Comandos: `@ insert N` (depois da linha N), `@ replace A B`, `@ delete A B`. Se o hash não bater com o arquivo do jogo, a diferença é recusada.
Uma linha original que você edita vai inteira, com a sua mudança. Prefira inserir linhas a reescrever as do jogo.
**Um shader com erro de sintaxe não é detectado antes**: o jogo pode ficar sem imagem ou fechar.

### O que você pode distribuir

Só o que você criou. O log avisa quando um arquivo do mod é idêntico a um do jogo (`do not distribute this mod`), mas não reconhece um arquivo do jogo que foi editado.
