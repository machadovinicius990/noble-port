# G8.1 — Design da base para mods

01/12/2026. Só design: nenhum código, build, execução do jogo, commit, push ou upload.
Rótulos: **[C]** confirmado na biblioteca x86-64 `51ab41be…`, lida sem alterar; **[ND]** não determinado.
Base: o design do supervisor. Os pontos em que ele precisa de decisão estão no §9, e o texto já segue a recomendação de cada um.

## 1. Princípios

- O núcleo, o APK e a biblioteca não são alterados no disco.
- Mods são DLLs separadas, carregadas pelo loader e desligáveis em `mods.ini`.
- `mods.ini` ausente ou vazio: nenhum gancho de mod é instalado, e o jogo fica como hoje.
- Biblioteca diferente de `51ab41be…`: nenhum mod é carregado, e o log diz por quê.
- As correções atuais (sombras, texturas, LEVEL DETAIL, fechamento) continuam no loader. Não são mods.
- A API não oferece compra, moeda premium, anúncio nem rede.

## 2. Arquivos

```
loader-spike/run/
  mods.ini
  mods/<id>/mod.ini
  mods/<id>/mod.dll
```

- **Só DLL.** Um `.so` não pode ser carregado pelo Windows; ele exigiria passar pelo carregador da própria biblioteca do jogo.
- `<id>`: letras minúsculas, números e `_`, até 32 caracteres. Caminho fora de `mods/` é recusado.

`mods.ini` (a ordem das linhas é a ordem de carga):

```ini
[mods]
unit_multiplier = on
outro_mod = off
```

`mod.ini`:

```ini
[mod]
id = unit_multiplier
name = Multiplicador de unidades
version = 1.0
api = 1

[settings]
multiplier = 2.0
```

| Situação | Resultado |
|---|---|
| Pasta, `mod.ini` ou DLL ausente | mod ignorado, com aviso no log |
| `id` diferente da pasta, ou repetido | ignorado, com aviso |
| `api` maior que a do loader | ignorado, com aviso |
| DLL não carrega ou `mod_init` falha | mod desligado na sessão; os outros seguem |
| Chave desconhecida | ignorada, com aviso |

## 3. Funções do mod

As cinco do design, sem mudança de assinatura. Todas são opcionais.

```c
void mod_init(void);
void mod_on_unit_spawn(int unit_id);
void mod_on_unit_stats(int unit_id, float* hp, float* dmg);
void mod_on_save(void);
void mod_on_load(void);
```

**Acréscimo necessário.** Essas funções não recebem nada do loader, então o mod não teria como ler `multiplier`, gravar no log ou saber de que unidade se trata. Entra uma função opcional, chamada antes de `mod_init`:

```c
int mod_set_api(const nm_api* api);   /* 0 = aceito; outro valor = desligar este mod */
```

```c
typedef struct {
    int size;          /* sizeof(nm_unit_info), preenchido pelo mod */
    int type;          /* 1000..1066 */
    int team;
    int is_local;      /* 1 = equipe do jogador */
    int is_hero;
} nm_unit_info;

typedef struct {
    int size, version;                                      /* só cresce no fim */
    void  (*log)(const char* text);
    float (*setting_float)(const char* key, float def);     /* [settings] deste mod */
    int   (*setting_int)(const char* key, int def);
    int   (*unit_info)(int unit_id, nm_unit_info* out);     /* 0 = desconhecida */
    int   (*save_value)(const char* key, char* out, int n); /* leitura; lista fixa de chaves */
} nm_api;
```

- `unit_id` é um número dado pelo loader a cada unidade criada. Vale até o fim da batalha, não é reaproveitado na sessão e nunca é um ponteiro.
- `hp` e `dmg` são **multiplicadores**, não valores: começam em 1,0 e cada mod multiplica sobre o anterior. Faixa aceita: 0,1 a 10; valor não finito ou fora dela é descartado, com aviso. Motivo: uma unidade pode ter várias armas, cada uma com dano mínimo e máximo, e não existe um único número de "dano".
- **Compilador:** o loader traduz a convenção de chamada (o jogo usa System V, as DLLs usam a do Windows). Um mod pode ser compilado com MSVC, GCC ou Clang.
- A lista de chaves de `save_value` fica **vazia na versão 1**: o multiplicador não precisa dela, e nenhuma chave foi estudada.

## 4. Onde cada gancho se prende

Alterações só na memória, com o endereço e os bytes conferidos antes.

| Gancho | Ponto no jogo | Situação |
|---|---|---|
| `mod_init` | loader, depois dos construtores e antes de `originAppEntry` | existe no loader |
| `on_unit_spawn` | `CWModel::initAfterPositioning` (0x11fdda0), depois da original; 5 posições de vtable | [C] |
| `on_unit_stats` | a mesma função, **antes** da original | [C] |
| `on_save` | `GamePlayer::save` (0x11049a0), antes da original; vtable 0x1672490 e PLT 0x16ee650 | [C]; **já usada pela G7.13**, tem de ser encadeada |
| `on_load` | `GamePlayer::load` (0x1104d30), depois da original; vtable 0x1672498 | [C] |

**Vida e dano: o jogo já tem o mecanismo.** [C]
- `CWModel::applyStatBonus(nome, atributo, valor, 500)` (0x11fcea0) é o que as cartas usam dentro de `initAfterPositioning`, com `"health"` e `"damage"`.
- Cada unidade tem **a sua própria** cópia dos atributos: `CWModel::initBaseStats` (0x11f0440) cria um `UnitData` novo em `modelo+0x13f8`. O loader não mexe em tabela compartilhada.
- `"damage"` percorre as armas da unidade (`modelo+0xad0`) e ajusta `minDamage` e `maxDamage` de cada uma.
- Depois dos bônus, a original copia `UnitData+0x94` para `modelo+0x13a0`. Por isso o bônus do mod entra antes: aplicado depois, a cópia já teria sido feita. Que `+0x13a0` é a vida atual é [ND].
- O loader chama `applyStatBonus` com nome próprio (`nmHealth`, `nmDamage`) e valor `multiplicador − 1`. Com multiplicador 1,0 não chama nada.

**A confirmar na G8.2, antes de escrever o gancho** [ND]:
1. Se bônus de nomes diferentes somam ou multiplicam com os das cartas.
2. Se armas entregues depois de `initAfterPositioning` ficam sem o bônus.
3. Campos de tipo, equipe local e herói do modelo (para `unit_info`).
4. Se a moral e a resolução automática usam a vida original. `Squad::initUnits` chama `adjustTeamMaxMorale`, e a função da vida do regimento não foi lida.
5. Em que thread cada gancho roda. Os mods só são chamados na thread do jogo; se algum ponto rodar em outra, paro e aviso.
6. Se `GamePlayer::load` é chamada uma ou mais vezes na abertura, e se há outra via de criação de unidade (prévia, retrato) que passe por `initAfterPositioning`.
7. `applyStatBonus` soma o valor em `GameAction::addChecksum`. Isso importaria em partida em rede; o loader não tem rede, mas a regra fica: **mods desligados em multiplayer**.

## 5. Ordem e falhas

- `mod_on_unit_stats` de todos os mods, na ordem de `mods.ini`; depois o loader aplica o resultado uma vez; depois a original; depois `mod_on_unit_spawn`.
- Queda dentro de um mod: o log registra o nome dele antes de o jogo fechar. Na abertura seguinte esse mod vem desligado, com aviso; para religar, apaga-se `run/mods/<id>/disabled.txt`. Não há tentativa de continuar depois da queda.
- O `mods.ini` do usuário nunca é reescrito pelo loader.

## 6. Saves

| Regra | Como |
|---|---|
| Mod não escreve no save | a API não tem função de escrita |
| Vida e dano não vão para o save | valem só na unidade criada para a batalha (§4) |
| Perfil real protegido | com qualquer mod ligado, o jogo usa `run/data-mods/`, copiado do perfil na primeira vez |
| Remover o mod | sem mods, o jogo volta a `run/data/`, que não mudou |

**Dois limites que o design original não cobre:**
1. **O efeito não é reversível, só o valor.** Uma batalha vencida por causa do mod grava recompensas e território, e isso não se desfaz ao tirá-lo. Também não há como o loader impedir que o próprio jogo grave o `data.fm` durante a partida. O perfil separado é o que cumpre "não tocar em `data.fm`" e "sem resíduos".
2. **"Mods não acessam a memória do jogo" é uma regra, não uma barreira.** Uma DLL roda no mesmo processo e pode fazer qualquer coisa no PC, inclusive escrever arquivos. O loader só carrega o que está em `mods.ini`, e a documentação avisa para instalar só mods de confiança. Isolamento real exigiria outro formato (script ou processo separado).

## 7. Mod de prova: `unit_multiplier`

- `multiplier` de 0,1 a 10, padrão 2,0: multiplica vida e dano.
- Vale para os dois lados, e o herói fica de fora (decisão D3).
- Código inteiro do mod, fora o `mod_set_api`:

```c
void mod_on_unit_stats(int id, float* hp, float* dmg) {
    nm_unit_info u = { sizeof u };
    if (!api->unit_info(id, &u) || u.is_hero) return;
    float m = api->setting_float("multiplier", 2.0f);
    *hp *= m; *dmg *= m;
}
```

Multiplicar vida e dano **não aumenta o número de soldados**. Isso usaria outro ponto (`Squad::initRegimentSizes` 0xf060b0, vtable 0x15bc410; `Squad::initUnits` 0xf06330) e um sexto gancho. Fica fora da G8, salvo a decisão D2.

## 8. Testes da G8.2

Em cópias do perfil, com entrada por roteiro, sem AP, ouro, compra ou anúncio. `data.fm` real igual antes e depois.

1. Sem `mods.ini`: mesmo comportamento e mesmos quadros por segundo do `g713loader`, dentro da variação já medida.
2. Multiplicador 1,0 igual ao original; 2,0 e 0,5 conferidos por leitura de vida e dano em memória, nos dois lados, com o herói inalterado.
3. Batalha até o fim e volta ao mapa; retirar o mod e conferir que uma unidade nova tem os valores originais.
4. Dois mods em `on_unit_stats` (2,0 e 1,5 dão 3,0); desligar um não afeta o outro.
5. Cada linha da tabela do §2, e um mod que cai de propósito.
6. LEVEL DETAIL com `on_save` encadeado: repetir L1 a L6 da G7.13.
7. Nenhum arquivo de `run/data/` muda com mods ligados.
8. Mod compilado fora da árvore do loader, só com o cabeçalho.

Arquivos previstos: `include/noblemen_mod.h`, `src/mods.cpp` e `src/mods.hpp` novos; em `src/loader.cpp` só as chamadas e o encadeamento de `GamePlayer::save`; `build.sh`. Executável `build/g82loader.exe`; os anteriores preservados. Sem endereços novos além dos do §4: se for preciso outro, paro.

## 9. Decisões para aprovar

| | Pergunta | Recomendação (já no texto) | Se recusar |
|---|---|---|---|
| **D1** | Perfil separado `run/data-mods/` com mods ligados? | **Sim** | o progresso jogado com mods fica no `data.fm` real e não dá para desfazer |
| **D2** | "Multiplicador de unidades" é vida e dano, como neste design, ou número de soldados, como no RTS-M1? | **Vida e dano**, conforme o texto | quantidade exige sexto gancho e leitura antes |
| **D3** | O multiplicador vale para os dois lados, sem o herói? | **Sim** | trocar por opção em `mod.ini` |
| **D4** | Acrescentar `mod_set_api`? | **Sim** | o multiplicador não lê a própria configuração |
| **D5** | `hp` e `dmg` como multiplicadores? | **Sim** | definir qual arma e qual dano |
| **D6** | Só `.dll` (sem `.so`)? | **Sim** | etapa extra de carregador |

## 10. Critério de aceite da G8.1

| Item | Situação |
|---|---|
| Nenhum código escrito | cumprido |
| `data.fm`, perfil e executáveis não alterados por mim | cumprido (§11) |
| Pastas e API definidas | cumprido |
| Documento revisado e aprovado | **pendente, com você** |

## 11. Integridade

- Biblioteca lida: `51ab41be2d13d438…`. Executável atual: `g713loader.exe` `003c354a…`, igual. `loader.cpp` `65c09f7a…`, `platform.cpp` `4c05f2cd…`.
- **`data.fm` está em `001c6f96…`, não mais em `e25e4b51…`.** A gravação é de 01/12, 19:40:49, depois dos meus testes (encerrados às 19:25) e da troca para `device_memory = real`. Não abri o jogo nesse intervalo; é compatível com uma partida sua [ND]. `001c6f96…` passa a ser a referência da G8.2.
