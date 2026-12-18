# G6.6c — Modo PC por padrão

Data: 29/11.
Base: build da G6.6b `bdca826b5be6020e3d2ef0362510598a9e77b681560efc9ffd15202323ec429e`, preservada antes de compilar como `build/g66loader-pre-g66c-bdca826b.exe`.
Build final: `build/g66loader.exe` `25505b5bc1580158e73383eb62ca5678c2cb060a3a53f6f41e56dfdbad1b8ca0`, com a mesma cópia em `build/g66loader-g66c-25505b5b.exe`.

**Situação: implementado e testado em janela real com entrada simulada pelo sistema (`SendInput`/mensagens). Sem aceite: falta o seu teste com teclado físico.**

## 1. O que mudou

- **O modo PC liga sozinho ao iniciar o carregador**, logo depois de o teclado do motor ser localizado (`platform_apply_default_pc_mode`, chamada após `resolve_pc_commands`).
  - O log registra `G6.6c PC mode default: ON at start` e `Keyboard::isAvailable = 1`.
  - Na batalha, a ação "Move" e o cursor preso entram como antes, sem nenhuma tecla.
- **Fora da batalha, o modo PC ligado não atrapalha os menus.** Com o cursor livre (Hub, mapa, telas de preparo), o clique continua sendo toque, como desde a G6.4. A navegação até a batalha do teste foi feita só com cliques.
- **F1 e `'` (APOSTROPHE) continuam alternando** o modo PC manualmente, para depuração ou para voltar ao modo toque.
- **`--move-touch` (reserva):**
  - o padrão fica **desligado**, ou seja modo toque;
  - o F1/`'` liga o modo PC antigo por toque falso, e o teclado do motor não é usado.
- Sem mudança em munição, ícone, movimento, tiro, `run/controls.ini` ou `build.sh`.
- Diffs em `logs/g66c/g66c-platform.diff` (17 linhas) e `g66c-loader.diff` (18 linhas).

## 2. Testes

### 2.1 Padrão (`logs/g66c/run-1.log`)

1. 0,06 s: `PC control mode ON` sem tecla nenhuma.
2. Anúncio recusado; Hub → mapa → Skirmish → preparo → batalha, só com cliques. Cinco toques entregues e aceitos pelo jogo (`handled=1`).
3. Na batalha: `G6.6 Move: setInputActionToDirectionalInput(...)` e `cursor: captured`, sem tecla.
4. **W** (`pc_mode=1`) → tecla 27 do motor; **2** → munição 500 → 501 e ícone da HE.
5. **F1** → `PC control mode OFF`, `isAvailable = 0`; **1** com `pc_mode=0` → ignorada.
6. **`'`** → `PC control mode ON`; **1** → 501 → 500 e ícone da padrão.
7. Saída com código 0; nenhum import sem implementação chamado.

### 2.2 Reserva (`logs/g66c/touch-reserve.log`, `--move-touch`)

- `G6.6c PC mode default: OFF (--move-touch …)`; o teclado do motor fica `NOT used`.
- F1 → ON, F1 → OFF, e `isAvailable` nunca vai a 1.
- Saída com código 0.
- O movimento e o tiro por toque em batalha não foram refeitos nesta etapa; o código desse caminho não mudou.

## 3. Integridade

- Biblioteca `51ab41be…d43b` e os dois APKs com hash igual antes e depois (`logs/g66c/inputs-before/after.sha256`); só o `data.fm` mudou, gravado pelo próprio jogo.
- Mudanças só em `loader-spike/`: `src/platform.cpp`, `src/loader.cpp`, este relatório, `HASHES-G6.6C.sha256` e `logs/g66c/`.
- Fontes de antes em `logs/g66c/src-before/`.
- Anúncio recusado; nenhuma compra, rede ou licença. AGENTS.md não alterado. Sem commit, push ou upload.

## 4. Para o seu teste físico

PowerShell, na pasta `loader-spike`:

```
.\build\g66loader.exe --log logs\g66c\run-user.log --seconds 3600
```

1. **Sem apertar F1 nem `'`**, vá até uma batalha clicando nos menus.
2. Na batalha:
   - WASD anda;
   - o mouse gira a câmera;
   - o botão esquerdo atira, e o tiro para ao soltar;
   - 1–3 trocam a munição e o ícone.
3. Opcional: F1 ou `'` desliga o modo PC, e os cliques viram toques; aperte de novo para religar.

Sucesso: tudo funciona sem nenhuma tecla de ativação. Falha: mande o `logs\g66c\run-user.log`; as linhas `G6.6c` e `G6.5 key message` mostram o estado.
