# G6 mínimo (controle do jogador): teclado e mouse no jogo original x86-64 (25/11/2026)

> Este G6 é o definido na autorização de 25/11: controle direto do jogador. O G6 do relatório de retrospectiva continua pendente e fora deste lote: formação de vários esquadrões e multiplicador de tamanho de unidade.

**Resultado:** testado em batalhas reais do jogo original (Skirmish):
- andar com o teclado;
- olhar com o mouse;
- atirar com o botão do mouse;
- recarregar com uma tecla.

Trocar teclas também funcionou, e a troca continuou valendo depois de fechar e reabrir o jogo.

A cobertura não foi demonstrada com o controle de PC; ver §3.

**Isso não significa que o jogo é jogável no PC de ponta a ponta.**

## 1. Como funciona

O sistema de batalha original continua intacto. O carregador traduz teclado e mouse para os **controles de toque do próprio jogo**:
- **Movimento:** as teclas viram um dedo no joystick esquerdo.
- **Olhar:** o movimento relativo do mouse (Raw Input) vira um dedo arrastando no lado direito.
- **Tiro, recarga, munição e correr:** viram toques nos botões do HUD original.

Para isso a fila de entrada passou a suportar **vários dedos ao mesmo tempo**: andar, olhar e atirar juntos, com eventos `POINTER_DOWN/UP` do Android.

- **Modo PC:** liga e desliga com **Tab**. Esc também sai do modo PC.
  - Ligado: o cursor fica preso na janela e escondido, e o clique esquerdo vira tiro.
  - Desligado: o mouse volta a clicar nos menus como toque.
- **Arquivo de teclas:** `run/controls.ini`. É criado com o padrão na primeira vez e lido a cada início.

Padrão:

| Ação | Tecla |
|---|---|
| andar (frente/trás/esquerda/direita) | W / S / A / D |
| atirar | botão esquerdo |
| mirar | botão direito |
| recarregar | R |
| cobertura | C |
| pular sobre a cobertura | Espaço |
| correr | Shift |
| munição | Q |
| modo PC | Tab |

O arquivo também guarda a sensibilidade do mouse.

## 2. O que foi testado (execuções `g6-run-1` e `g6-run-2`, capturas em `logs/g6-shots/`)

| Teste | Evidência | Resultado |
|---|---|---|
| W para andar | `run1-shot-16` | O herói atravessou a praça até as caixas. |
| D para o lado | `run1-shot-18` | Deslocamento lateral. |
| Mouse para olhar | `run1-shot-17`, `18` | A câmera girou para a rua lateral e voltou. |
| Botão esquerdo para atirar | `run1-shot-19` | Munição 5→2, fumaça do disparo. |
| R para recarregar | `run1-shot-23` (4/5) → `run1-shot-24` | O jogo entrou em "RELOADING" com munição sobrando, com o ícone original de recarga rápida. |
| Trocar teclas | log `controls: reload R -> F`, `fire MOUSE1 -> MOUSE3`, `move_* -> setas`; `run1-shot-35`, `37` | Depois da troca, MOUSE3 atirou (5→4) e F recarregou. R e MOUSE1 não fizeram nada. |
| Persistência | `logs/g6-run-2.log`, linha `controls: loaded run/controls.ini` | A segunda execução carregou o mapeamento trocado (setas, MOUSE3, F, V). Em batalha, a seta para cima andou (`run2-shot-09`). |

Ao todo foram 4 batalhas Skirmish. Nenhuma queda; os dois fechamentos foram limpos (código 0).

## 3. Cobertura e pulo

- **No original não existe botão de cobertura.** O texto do tutorial diz: "You automatically take cover when walking or running near sandbags, walls, and other objects".
  - No G4 a cobertura automática foi demonstrada por toque (`logs/g4-shots/shot-23`).
  - Neste G6 não consegui levar o herói até uma cobertura baixa com o teclado: na primeira tentativa havia só uma parede alta. Na segunda, os aliados venceram a batalha antes. Por isso **cobertura com WASD não foi demonstrada**, embora use o mesmo movimento já provado.
- **O pulo sobre a cobertura** é um **toque duplo** em cobertura, também pelo texto do tutorial.
- **Correção depois dos testes:** no executável testado (`b3d58b84…`, guardado como `build/g6loader-tested-b3d58b84.exe`), C e Espaço tocavam por engano no botão de correr.
  - No executável final (`82e90d0d…`), C só registra que a cobertura é automática e Espaço faz o toque duplo.
  - **Essa correção não foi testada em janela.** As outras ações usam o mesmo código do executável testado.

## 4. Limitações e pendências

- **Recarga rápida:** o segundo R cai na posição do ícone, mas não acertou a janela de tempo nas tentativas. A recarga normal funciona.
- **Posições fixas:** os botões do HUD são tocados em posições medidas em 1280×720 e escaladas pelo tamanho da janela. O jogo permite reposicionar os botões nas opções; se o jogador fizer isso, as teclas deixam de acertar.
- **Mudança de teclas:** é feita editando `run/controls.ini` ou pelo canal de teste. **Não há tela de configuração** dentro do jogo.
- **Botão esquerdo:** no modo PC ele só atira. Para clicar em menus é preciso sair com Tab.
- **Outros pontos:** sem som; sensibilidade do mouse sem ajuste fino; sem roda do mouse.
- **Tutoriais e loja:**
  - Os tutoriais do jogo forçaram passos na loja: o pacote de cartas **grátis** e a tela de equipamento. O pacote foi entregue pelo próprio jogo, sem chamada de compra.
  - Recusei as ofertas de anúncio ("No Thanks"; "Double XP" não tocado).
  - Abri um baú de Skirmish ganho no jogo, pela opção sem gastar ouro.
  - Chamadas de compra ou de anúncio no log: **0**. Nenhuma exigência de licença ou integridade.

## 5. Integridade

- **Entradas:** biblioteca e APKs com hash igual ao registrado antes do G3 (`logs/g6-inputs-after.sha256`).
- **Não tocados:** NobleEngine, host e L1–L4.
- **Progresso salvo:** o jogo gravou o próprio progresso em `run/data/internal` (prata 291, cartas e baú). O estado anterior ao G6 está guardado no scratchpad da sessão.
- **Arquivos:**
  - executáveis `build/g6loader.exe` `82e90d0d…` (final) e `build/g6loader-tested-b3d58b84.exe` (testado em janela);
  - mapeamento final em `logs/g6-controls.ini`;
  - lista de hashes em `HASHES-G6.sha256`.
- Sem commit, push ou upload.

## 6. Como usar

```bash
cd loader-spike && ./build.sh
./build/g6loader.exe --log logs/g6-run-N.log --seconds 3600
# na batalha: Tab liga o controle de PC; editar run/controls.ini para trocar teclas
```

## 7. Próxima decisão

- Testar em janela a cobertura e o pulo com WASD e Espaço, e acertar o tempo da recarga rápida.
- Fazer uma tela de teclas dentro do jogo (hoje é arquivo).
- Som (WASAPI).
- O G6 da retrospectiva: formação de vários esquadrões e multiplicador de unidades.
