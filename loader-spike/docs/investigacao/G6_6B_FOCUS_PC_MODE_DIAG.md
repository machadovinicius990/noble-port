# G6.6b — Diagnóstico do F1 / modo PC

Data: 29/11.
Base: build da G6.6 `370aa1d509bfd33201c19db182adf63248d934d42770e1b04ffef27653942220`, preservada antes de compilar como `build/g66loader-pre-g66b-370aa1d5.exe`.
Build final: `build/g66loader.exe` `bdca826b5be6020e3d2ef0362510598a9e77b681560efc9ffd15202323ec429e`, com a mesma cópia em `build/g66loader-g66b-bdca826b.exe`.

**Situação: o gatilho alternativo foi testado em janela real com entrada simulada pelo sistema (`SendInput`). Sem aceite: falta o seu teste com teclado físico.**

## 1. Diagnóstico

### 1.1 Seu teste da G6.6 (`logs/g66/run-user.log`, 53 s)
- **O F1 não chegou à janela do jogo. Nenhuma mensagem `vk=F1` (código 112) aparece no log.** O carregador registra as primeiras 300 teclas recebidas pelo nome, com o modo PC ligado ou não.
- Também não chegou nenhuma tecla de mídia (volume, mudo etc.), que apareceria como `VKnnn`.
- As únicas teclas recebidas: Alt (2×, nas trocas de janela), 1 (3×), 2 (7×) e 3 (7×), todas com `pc_mode=0`. Com o modo PC desligado, 1–3 são ignoradas de propósito.
- **O foco da janela:**
  - até ~5,5 s, Alt+Tab, PowerShell e alternância de tarefas;
  - de 6,9 s a 28 s, o Brave ("supervisor v2");
  - o jogo só voltou a ter o foco aos 28,07 s;
  - um F1 apertado nesses intervalos foi para outra janela e não aparece no log do jogo.

### 1.2 Seu teste da G6.5 (`logs/g65/run-user.log`)
- **O F1 chegou** (`KEYDOWN vk=F1`) e ligou o modo PC; antes dele chegou o `VK192`, a tecla `'` do ABNT.
- O teclado consegue mandar o F1, e a lógica do modo PC no carregador funcionou com ele.

### 1.3 Sondagem da G6.6 (`logs/g66/probe1.log`)
- Uma entrada física de fora do roteiro trouxe **F1 e F2 no mesmo milissegundo** (21,629 s).
- Se o F2 fosse ligado ao mesmo gatilho, um toque desses ligaria e desligaria o modo PC na hora.

### 1.4 Conclusão
- **Não é defeito na lógica do `pc_mode` do carregador:** quando o F1 chega, o modo PC liga (G6.5, e todos os testes simulados).
- No teste da G6.6 o F1 não chegou à janela. Os logs não mostram qual das duas causas valeu:
  - a tecla foi apertada com outra janela em foco, ou não foi apertada;
  - o teclado do notebook exige Fn para F1–F12.
- Pela instrução, o gatilho passa para uma tecla que os logs confirmam que chega.

## 2. Correção

- **`pc_mode = F1, APOSTROPHE`:**
  - `APOSTROPHE` é o código virtual 192 (`VK_OEM_3`), a tecla `'` `"` à esquerda do 1 no teclado ABNT;
  - o seu log da G6.5 confirma que ela chega, e ela não depende de Fn;
  - o F1 continua valendo, porque também já funcionou.
- **Por que não o F2:** ele chegou junto com o F1 na sondagem (risco de ligar e desligar no mesmo toque, §1.3) e também é tecla F, sujeita ao Fn.
- **Arquivos:**
  - `src/platform.cpp`: nome `APOSTROPHE` para o VK 192, padrão do `pc_mode` e linha de ajuda do arquivo;
  - `src/loader.cpp`: o mesmo nome no canal de teste;
  - `run/controls.ini`: só a linha `pc_mode` mudou (`logs/g66b/g66b-controls-ini.diff`); o CRLF original foi mantido.
- Nada mudou em munição, ícone, movimento ou tiro.

## 3. Teste em janela (`logs/g66b/run-1.log`, Skirmish)

1. `controls: loaded … pc_mode=[F1, APOSTROPHE]`.
2. **`'`** (VK 192) → `PC control mode ON`, `Keyboard::isAvailable = 1`.
3. **2** → 500 → 501; ícone `card_army_artillery2`, x84 (`shots/shot-03`).
4. **1** → 501 → 500; ícone `basic_ammo` (`shot-04`).
5. **F1** → `PC control mode OFF`.
6. **2** com o modo PC desligado → recebida (`pc_mode=0`) e ignorada; o ícone ficou o da padrão (`shot-05`).
7. **`'`** → modo PC ligado de novo; **2** → 501 e o ícone da HE voltou (`shot-06`).

O jogo fechou com código 0 e nenhum import sem implementação foi chamado.

O primeiro executável desta etapa (`fcc718c9…`) foi compilado com os fontes ainda inalterados, porque o script de edição falhou antes de gravar. Ele nunca foi rodado nem preservado.

## 4. Integridade

- Biblioteca `51ab41be…d43b` e os dois APKs com hash igual antes e depois (`logs/g66b/inputs-before/after.sha256`).
- `data.fm` foi gravado pelo próprio jogo, com o progresso da batalha.
- Mudanças só em `loader-spike/`: `src/platform.cpp`, `src/loader.cpp`, `run/controls.ini`, este relatório, `HASHES-G6.6B.sha256` e `logs/g66b/`. O `build.sh` não mudou.
- Fontes de antes em `logs/g66b/src-before/`.
- Anúncio recusado; nenhuma compra, rede ou licença. AGENTS.md não alterado. Sem commit, push ou upload.

## 5. Para o seu teste físico

PowerShell, na pasta `loader-spike`:

```
.\build\g66loader.exe --log logs\g66b\run-user.log --seconds 3600
```

1. Clique uma vez dentro da janela do jogo, para garantir que ela tem o foco.
2. Numa batalha, aperte **`'`**, a tecla à esquerda do 1. O F1 também funciona, se o seu teclado mandar o F1 sem Fn.
3. **1, 2, 3** trocam a munição, e o ícone no canto direito muda junto.
4. Se 1–3 não fizerem nada, procure no log as linhas `G6.5 key message`: elas mostram qual tecla chegou e se o modo PC estava ligado (`pc_mode=1`).

Sucesso: `'` liga o modo PC e 1–3 trocam a munição e o ícone. Falha: mande o `logs\g66b\run-user.log`.
