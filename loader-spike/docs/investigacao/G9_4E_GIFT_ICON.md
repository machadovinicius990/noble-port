# G9.4e — Ícone de presente no lugar do filme (arte nova, adaptação)

Data: 2026-12-07. Responsável: Claude (Opus 5.5). Desenho aprovado pelo usuário: opção C, 150×150 original e 75×75
ajustado (`G9_4E_ICON_OPTIONS.md`). **Arte nova do port, adaptação; não é peça do original.** Entregue para aceite, sem
aceite. Sem commit, push ou upload. Testes só nas cópias `logs/g9/g94/run-copy-H` a `-N`.

## 1. O que mudou

Build nova `build/g94e.exe` `73328d536afd408fead37a5103f0a7de6fccfe8106dbe1a91e17beeaa9aa9e88` = `g94d` + `-DG94E`.
Diff `logs/g9/g94/gift/G9_4E.diff` (só acréscimos; fontes de antes em `logs/g9/g94/gift/before/`):
- `src/g94.cpp` (bloco `G94E`), `src/platform.cpp` (verificação a cada 600 quadros na troca de quadro), `build.sh`.
- `src/g94e_icons.h` (novo, gerado) com os dois PNGs de `res/g94e/` (`gift-150.png`, `gift-75.png`), feitos dos
  desenhos aprovados por `res/g94e/Premultiply.py` e `MakeHeader.py`.

Como funciona:
- O PNG embutido é entregue à função do próprio jogo `TextureManager::cache(nome, bytes, tamanho, 9 = RGBA8, l, a)`,
  que decodifica PNG. Depois a peça `video_ad_icon` é cadastrada nessa textura. Só na memória; pacote intacto.
- Se a textura não estiver válida na GPU logo depois, o baú da G9.4c é usado (log). A cada 600 quadros o carregador
  confere de novo; se a textura deixar de valer, recadastra o baú e registra no log.

Ajustes técnicos achados na janela (o desenho não mudou):
1. **Escala da textura** (`TextureData+0xe8`): as folhas do jogo usam 2,0; a nossa nascia com 1,0 e o ícone saía como
   um quadrado branco (cópias H, I). Ajustada para a escala do cadastro (2,0).
2. **Alfa pré-multiplicado**: a UI do jogo mistura com cor pré-multiplicada; o PNG foi gravado com RGB = alfa.
3. **Linhas invertidas**: o jogo envia as linhas de baixo para cima (o presente saiu de cabeça para baixo na cópia K);
   o PNG embutido é gravado invertido.

## 2. Testes

| Caso | Resultado | Captura |
|---|---|---|
| Reciclar a loja de guerra | presente, centrado | `L-store` |
| Free Silver | presente | `L-silver` |
| Free Supplies (BATTLE PACKS) | presente | `L-packs` |
| "+3" tech points (preparação) | presente, branco, nas 3 batalhas | `L-prep1`, `L-prep2`, `L-prep3` |
| Minimizar e restaurar | presente continua | `L-minrest` |
| Alt+Enter (tela cheia e volta) | presente continua | `L-alt1`, `L-alt2` |
| Após as 3 batalhas | presente continua (loja) | `L-store3`, `L-store4` |
| Verificação periódica | "still valid" nos quadros 0, 18000 e 36000; nenhum "LOST" | `run-L.log` |
| Baú como fallback (falha forçada por `NOBLEMEN_G94E_FORCE_FAIL=1`) | baú no lugar, com log | `M-store`, `run-M.log` |
| Executável final, uso normal | presente; minimizar, restaurar e Alt+Enter | `N-store`, `run-N.log` |

Capturas em `logs/g9/g94/shots/`. Batalhas: 3 de campanha na cópia L (a 1ª pendente no perfil, a 2ª por ataque meu, a
3ª por ataque do inimigo), terminadas por RETREAT; contador da G10.1.1 subiu 3 vezes. Todas as aberturas com saída 0;
nenhuma chamada de vídeo ou compra ao Java.

**Executáveis:** a sessão das 3 batalhas (L) foi com `build/g94e-runL-c53c35a5.exe`. O final (`73328d53…`) só
acrescenta a chave de teste `NOBLEMEN_G94E_FORCE_FAIL`; com ele rodaram o fallback (M) e a conferência normal (N). A build
da cópia H (`f06b9198…`, PNG sem pré-multiplicar) foi sobrescrita sem cópia; reconstrói-se dos fontes com o PNG antigo.
Preservadas `g94e-runI-ec4ded1b.exe` e `g94e-runL-c53c35a5.exe`. Duas linhas de log de diagnóstico da textura ficaram
no código (uma no cadastro, uma vez aos 1200 quadros).

**Não alcançado (ND, igual à G9.4c):** ícone dentro de texto, `UpgradeButton::setToAd` e `ArmyPanel::onUpdate`. Pelo
cadastro único devem mostrar o presente (I).

## 3. Dependência com a futura resolução nativa

`TextureData::load()` não recarrega texturas criadas na memória (`+0xca`, C). Se uma etapa futura recriar a superfície
ou o contexto gráfico (resolução nativa, troca de janela com perda de contexto), o jogo recarrega as texturas do
pacote, mas não esta. Hoje isso não acontece: o ANGLE mantém o contexto ao minimizar e no Alt+Enter (testado). Quando
houver recriação, a verificação periódica troca pelo baú e registra no log; para voltar ao presente será preciso
chamar `cache` de novo depois da recriação (a fazer naquela etapa).

## 4. Integridade

Perfil real (`data.fm` `f4d06867…`), biblioteca, os 9 APKs, `run/*.ini` e executáveis anteriores iguais antes e depois
(`logs/g9/g94/gift/PROTECTED_AFTER.txt`, `before/EXE_BEFORE.sha256`). Hashes em `G9_4E_HASHES.sha256`. Sem commit,
push ou upload.
