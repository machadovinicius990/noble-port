# G6.6d — Modo PC no Scroll Lock e aviso de modo PC desligado

Data: 29/11. Pedido do usuário: trocar a tecla do modo PC para Scroll Lock e mostrar um aviso pequeno no canto quando o modo PC for desligado.

Base: build da G6.6c `25505b5bc1580158e73383eb62ca5678c2cb060a3a53f6f41e56dfdbad1b8ca0`, preservada antes de compilar como `build/g66loader-pre-g66d-25505b5b.exe`.
Build final: `build/g66loader.exe` `09734ba1c6573d903973390371bf9a7d20c39c2c0675fcf70ef6fb7bdef59a15`, com a mesma cópia em `build/g66loader-g66d-09734ba1.exe`.

**Situação: testado em janela real com entrada simulada pelo sistema (`SendInput`), no Hub. Sem aceite: falta o seu teste com teclado físico.**

## O que mudou
- **Tecla:**
  - `pc_mode = SCROLLLOCK`, código virtual 145; F1 e `'` não alternam mais;
  - o modo PC continua ligado por padrão (G6.6c);
  - `--move-touch` continua abrindo com ele desligado.
- **Aviso:**
  - enquanto o modo PC está desligado, aparece no canto inferior esquerdo da janela do jogo, em amarelo sobre fundo escuro, com o texto: "Modo PC desabilitado. Certas funções podem estar inoperantes. Aperte Scroll Lock para reativar.";
  - é uma janelinha própria do carregador (456×44): pertence à janela do jogo, é semitransparente, deixa os cliques passarem e não pega foco;
  - não desenha nada no quadro do jogo, por isso não aparece nas capturas internas (`glReadPixels`), só na tela;
  - acompanha a janela, some ao minimizar e some quando o modo PC volta.
- **Arquivos:**
  - `src/platform.cpp`: tecla padrão, nome `SCROLLLOCK`, aviso;
  - `src/loader.cpp`: nome no canal de teste;
  - `run/controls.ini`: só a linha `pc_mode` mudou; o CRLF foi mantido.
- Sem mudança em munição, ícone, movimento ou tiro.

## Teste (`logs/g66d/run-1.log`)
1. Início: `PC mode default: ON`; a janela do aviso foi criada, escondida.
2. Hub, **Scroll Lock** → `PC control mode OFF`, `notice SHOWN` (`shots/screen-pc-off.png`).
3. **F1** → chegou (`vk=F1 pc_mode=0`) e não alternou.
4. **Scroll Lock** → `PC control mode ON`, `notice hidden` (`shots/screen-pc-on.png`).
5. Saída com código 0; nenhum import sem implementação chamado.

Não testado:
- o aviso dentro da batalha;
- o clique através do aviso, que deixa os cliques passarem por construção (`WS_EX_TRANSPARENT` + `HTTRANSPARENT`). Não cliquei porque o aviso fica sobre o botão Discord do Hub.

**Risco:** muitos notebooks não têm Scroll Lock ou exigem Fn. Como o modo PC já liga sozinho, a tecla só é necessária para desligar e religar. Se ela faltar, o Teclado Virtual do Windows (`osk`) tem Scroll Lock.

## Integridade
- Biblioteca e os dois APKs com hash igual antes e depois; só o `data.fm` mudou, gravado pelo jogo.
- Fontes de antes em `logs/g66d/src-before/`, diffs em `logs/g66d/g66d-*.diff`.
- AGENTS.md não alterado. Sem commit, push ou upload.

## Para o seu teste
```
.\build\g66loader.exe --log logs\g66d\run-user.log --seconds 3600
```
1. Aperte **Scroll Lock**: o aviso aparece no canto inferior esquerdo e os cliques viram toques.
2. Aperte de novo: o aviso some e o modo PC volta.
