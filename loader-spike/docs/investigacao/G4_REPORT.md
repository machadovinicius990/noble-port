# G4 mínimo: uma batalha e um turno estratégico no jogo original x86-64 (25/11/2026)

**Resultado:** o jogo original rodou no Windows pelo carregador e passou por batalhas de verdade e pelo modo estratégico. Fiz três batalhas completas e um turno estratégico completo:
- dar a ordem;
- encerrar a vez;
- lutar a batalha gerada pelo mapa;
- voltar ao tabuleiro na vez seguinte, com a renda aplicada.

**Não significa que o jogo completo funciona:**
- não há som;
- salvar/carregar pelo menu, loja, rede e anúncios não foram testados nem implementados;
- vi apenas o início da campanha (fases 1 a 3 de 87).

## 1. O que foi alcançado (execução `logs/g4-run-6.log`, capturas em `logs/g4-shots/`)

| Etapa | Evidência | O que aconteceu |
|---|---|---|
| Batalha 1 (Battle Training) | `shot-01`, `03`, `07` | Andar (arrastar à esquerda), olhar e mirar (arrastar à direita), correr (botão). Os inimigos atiraram de verdade (vida 200→165). |
| Cobertura e tiro | `shot-23`, `24`, `25` | Herói atrás dos sacos de areia. O botão de tiro original disparou: munição 5→1, "Enemy Kill ×2", recarga ativa na tela. |
| Saída da batalha | `shot-27`, `34` | "VICTORY! Army Annihilation", telas de recompensa (unidade Prisoner, munição HE) e volta ao mapa de campanha (L.2/87). |
| Batalha 2 | `shot-39`, `49`, `51` | Cronômetro, munição especial e **Auto Battle** (recurso original); vitória com 3 estrelas. |
| Entre batalhas | `shot-63`, `65` | O tutorial obrigou a melhorar a Milícia no Quartel (moeda do jogo). A loja abriu por engano, nada foi comprado e saí dela. O mapa ganhou os modos Survival, Skirmish e Campaign. |
| **Modo estratégico** (Battle 3, War Campaign) | `shot-70`, `72` | Tabuleiro original:<br>- tiles azul e vermelho;<br>- estandarte 3D do 121st;<br>- War Points 10 (+5) e Energy 3 (+1);<br>- botão END TURN;<br>- menu de comandos MOVE \| ATTACK e BOMBARD. |
| **Ação do turno** | `shot-73`, `74` | Ordem de mover/atacar contra o QG inimigo (135th): o exército andou até o tile vizinho e o botão virou "TO BATTLE!". |
| Turno → batalha | `shot-76`, `85` | O fim da vez abriu a batalha no campo (noite, chuva, 26 contra 12/18, nobre inimigo Jeremy Perry). Auto Battle e o tutorial de corpo a corpo (botão de carga) terminaram em vitória. |
| **Volta ao mapa** | `shot-86`, `87` | Baixas aplicadas ao 121st (1st Militia −36%). Ao voltar ao tabuleiro, a **vez seguinte** começou com War Points 10→15 e Energy 3→4, ou seja, a renda do turno foi aplicada. |

Contagens no log da execução 6 (cerca de 27 minutos):
- 0 quedas;
- 293 comandos de entrada;
- 37 objetos de som silencioso criados.

O processo foi encerrado pelo controle de tarefas, porque o PowerShell da sessão não enxergava a janela para fechá-la. Por isso não há a linha final de estatísticas.

## 2. Como foi feito

Nenhum adaptador novo foi necessário para o jogo. As mudanças foram só no roteiro de teste do carregador (`src/loader.cpp`):
- **`--drag`:** toque com movimento (DOWN, MOVE…, UP). É o "arrastar para mover/olhar" do celular, feito com o mouse.
- **`--cmd-file`:** canal de comandos por arquivo (`click`, `drag`, `shot`, `esc`, `enter`, `wait`). O jogo fica aberto e o agente comanda passo a passo, olhando cada captura. Isso só automatiza o mouse; o jogo continua recebendo cliques como toques.

Os controles descobertos são os do próprio jogo, confirmados pelos textos do tutorial no pacote, lidos em memória:
- cobertura automática ao andar junto a objetos;
- botão de tiro;
- botão de munição;
- Auto Battle;
- carga corpo a corpo.

**Sem som:** o mesmo OpenSL silencioso do G3 bastou; nada travou por falta de áudio.

## 3. Falhas e tropeços

- **Execução 1:** o jogo pede o nome a cada início, e o roteiro não apertava Enter. Corrigido no roteiro.
- **Execuções 2 a 5:** roteiros cegos.
  - A primeira batalha ficou presa no passo "Take cover near the enemy". A solução, lida no texto original do tutorial, foi andar até os sacos de areia; não há toque de cobertura.
  - O herói chegou a 0 de vida e se recuperou sozinho, como o jogo explica.
- **Execução 6:** entrei sem querer na loja. Ela ficou em "LOADING…" porque a consulta de produtos não responde; saí pela seta. **Nenhuma compra foi iniciada.**
- **Execução 6:** apareceu a oferta original de anúncio com recompensa ("FREE SUPPLIES"); recusei ("NO THANKS"). Nenhum anúncio foi pedido ao Java.

## 4. Licença, compra e integridade

Nada disso apareceu nem foi contornado:
- o jogo chamou `requestProducts` e `networkRequest` uma vez cada, sem resposta;
- não houve chamadas de compra, confirmação de compra ou exibição de anúncio.

## 5. Limitações e pendências

- **Som:** não há.
- **Progresso salvo:** o próprio jogo gravou o avanço da campanha em `run/data/internal/data.fm` (pasta do experimento).
  - Não testei salvar/carregar pelo menu.
  - O estado anterior ao G4 está guardado fora da pasta (scratchpad da sessão), caso seja preciso recomeçar.
- **Batalha 3:** não terminei. Só o primeiro turno e a batalha dele foram jogados.
- **Diferenças visuais:** não comparadas com o celular. Árvores com pontos escuros e algumas texturas de vegetação recortadas, já vistas no G3.
- **Entrada:** sem roda do mouse e sem teclado para digitar texto; os controles são só de toque, sem os comandos de PC.
- **Desempenho:** não medido.

## 6. Integridade

- **Entradas:** `liborigingame.so`, `split_assets_main.config.astc.apk` e `split_assets_patch.config.astc.apk` com hash igual antes do G3 e depois do G4 (`logs/g3-inputs-before.sha256`, `logs/g4-inputs-after.sha256`).
- **Não tocados:** NobleEngine, host e L1–L4.
- **Executável:** `build/g4loader.exe` `C2168C17…155ED3`. O `g3loader.exe` e o `g2loader.exe` continuam no lugar.
- **Hashes:** a lista completa está em `HASHES-G4.sha256`.
- Sem commit, push ou upload.

## 7. Como reproduzir

```bash
cd loader-spike && ./build.sh
./build/g4loader.exe --log logs/g4-run-N.log --seconds 2400 --cmd-file run/cmd.txt \
    --enter 20 --click 25:640,470 --click 28:640,470 --click 31:640,470 --click 36:65,190 --click 42:1180,590
# depois, comandos em run/cmd.txt, por exemplo:  drag 380 500 380 330 3 / click 1124 538 / shot
```

O caminho depende do estado salvo em `run/data/internal`: com o progresso atual, o mapa já abre na Battle 3.

## 8. Próxima decisão

A rota do carregador rodou batalha e modo estratégico do original sem adaptador novo. As próximas decisões são:
- **Som:** OpenSL → WASAPI.
- **G5:** salvar, carregar e reiniciar.
- **G6:** os extras obrigatórios (formação arrastada de vários esquadrões e multiplicador de tamanho de unidade). É o portão que decide se essa rota serve.
