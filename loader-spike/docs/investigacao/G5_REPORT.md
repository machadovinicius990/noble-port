# G5 mínimo: salvar, carregar e reiniciar o jogo original x86-64 (25/11/2026)

**Resultado:** o progresso foi salvo, o processo foi fechado e reiniciado duas vezes, e o estado voltou. Ficaram preservados:
- campanha;
- recursos;
- exércitos e posição no mapa estratégico;
- turno em andamento.

**Não significa que o jogo completo funciona:**
- não há som;
- uma batalha interrompida no meio não foi testada;
- o salvamento em nuvem do Google não existe aqui.

## 1. Como o jogo salva

O jogo não tem botão "salvar". O caminho normal é o **autosave**: ele grava `data.fm` sozinho a cada evento relevante (vitória, ordem, fim de vez, recompensa), primeiro em `~data.fm` e depois no arquivo final. O arquivo fica em `loader-spike/run/data/internal/` (pasta do experimento, não é save do usuário). Na execução A foram 16 gravações.

## 2. Sequência testada

| Passo | Evidência | Estado observado |
|---|---|---|
| **Recarga 1:** o G4 terminou com o processo encerrado à força, sem salvar na saída | `A-shot-00`, `A-shot-03`, `A-shot-04` | Hub com HE 54, AP 341, prata 50 e ouro 5. Ao abrir a campanha, o **mapa estratégico voltou no meio da missão**: turno 2, War Points 15, Energy 4, o exército 121st no tile ao lado do QG inimigo (em "RELOADING") e a mesma fala do tutorial. |
| Ação que muda o estado | `A-shot-06`, `A-shot-10` | Comando BOMBARD do nosso QG contra o QG inimigo: **mapa vencido** ("VICTORY! Casual Difficulty", +55 de prata). |
| Estado antes de fechar | `A-shot-12`, `A-shot-13` | Prata 105, HE 71, AP 341, campanha **L.4/87 (3/4)**, próxima missão "Battle 4 – War Campaign". |
| **Fechar** (execução A) | `logs/g5-run-A.log` | O carregador entregou ao jogo a sequência de saída do Android:<br>- perda de foco;<br>- `onPause`;<br>- `onSaveInstanceState`;<br>- `onStop`;<br>- destruição da janela e da entrada;<br>- `onDestroy`.<br>O próprio jogo encerrou ("game+render thread done", "done delete OriginApplication"); código de saída 0. |
| **Reiniciar e carregar** (execução B) | `B-shot-00`, `B-shot-01`, `B-shot-03`, `B-shot-05` | Prata 105, HE 71, AP 341 e ouro 5 preservados. Campanha **L.4/87 (3/4)** com "Battle 4" como próxima missão. Apareceram tutoriais novos (comboio de suprimentos, ofertas), coerentes com o progresso salvo. O comboio somou 159 de prata: 105 + 159 = 264. Fechamento limpo de novo, código 0. |

Execução A: 3.893 quadros, 3.077 texturas ASTC e 260 shaders, sem falhas. Execução B: 1.602 quadros, sem falhas.

## 3. O que foi acrescentado

Um único adaptador, no carregador (`src/loader.cpp`): o **fechamento ordenado**, disparado ao fechar a janela ou pelo comando `quit`.
- A thread que faz o papel da interface do Android entrega os callbacks de saída do `ANativeActivity`, nesta ordem: foco 0, pausa, estado, parada, janela, entrada, destruição.
- Entre um passo e outro o *looper* continua atendendo, para o jogo processar cada um.
- O processo espera até 20 s pela sequência e mais 3 s antes de sair.

Sem isso, fechar era o mesmo que matar o processo, como no G4.

Nada mais foi necessário: o jogo grava com as funções de arquivo já existentes desde o G2. O som continua o OpenSL silencioso.

## 4. Observações

- **Na saída, o `data.fm` não mudou:** o jogo já tinha gravado tudo antes, no autosave. Logo, o estado preservado não depende do fechamento limpo; a recarga 1 provou o mesmo depois de um encerramento forçado.
- **Bug report:** o jogo grava `bug_report.txt` em toda sessão (mudou de hash). É arquivo de diagnóstico dele.
- **`run/data`:** o Firebase criou dois arquivos vazios nessa pasta na primeira sessão do G3 (`FIREBASE_CLOUD_MESSAGING_*`). Não são usados por nada.

## 5. Limitações e pendências

- **Batalha interrompida no meio:** não testada. Não sei se o jogo retoma ou descarta uma batalha em andamento após reiniciar.
- **Nuvem:** `saveToCloud`/`loadFromCloud` (Google Play) não existem aqui. O jogo procurou `server_data.fm`/`overwritten_data.fm` e não encontrou.
- **O nome é pedido a cada início:** Enter confirma o nome salvo. O motivo não foi investigado.
- **Lojas e ofertas:** o tutorial passou a apontar a loja e as ofertas especiais. Não entrei e não houve compra. `makePurchase` só foi procurado (`GetMethodID`), como desde o G2, nunca chamado.
- **Não testados:** som, desempenho e outras resoluções.
- **Estados guardados fora da pasta** (scratchpad da sessão): o anterior ao G4 e o anterior ao G5, para refazer os testes.

## 6. Integridade

- **Entradas:** `liborigingame.so` e os dois APKs com hash igual ao registrado antes do G3 (`logs/g5-inputs-after.sha256`).
- **Estado do save:** antes (`logs/g5-state-before.sha256`), depois da execução A (`g5-state-after-A.sha256`) e depois da B (`g5-state-after-B.sha256`).
- **Não tocados:** NobleEngine, host e L1–L4.
- **Executável:** `build/g5loader.exe` `71139540…C5E12A`.
- **Hashes:** a lista completa está em `HASHES-G5.sha256`.
- Sem commit, push ou upload.

## 7. Como reproduzir

```bash
cd loader-spike && ./build.sh
./build/g5loader.exe --log logs/g5-run-X.log --seconds 600 --cmd-file run/cmd.txt --enter 20
# jogar; para fechar como no Android:   echo quit > run/cmd.txt   (ou fechar a janela)
```

## 8. Próxima decisão

Com G2 a G5 vencidos, o que falta é:
- **Som:** OpenSL → WASAPI.
- **G6:** formação arrastada de vários esquadrões e multiplicador de tamanho de unidade, sobre o jogo original. É o portão que decide se essa rota serve.
