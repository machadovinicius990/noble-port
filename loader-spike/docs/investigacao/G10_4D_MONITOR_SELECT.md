# G10.4d — opção de teste `--monitor N` (uso interno)

13/12/2026. **Ferramenta interna de teste. Não é para distribuição.** Para removê-la, basta compilar sem `-DG104D_DEV`.
Rótulos: **C** confirmado, **I** inferido, **ND** não determinado.

Build: `build/g104d.exe` `77bf5c0c0bd07d61f419840ea4d4be05d6978de6023cdac4a56a6bc96b66c7a4`.
Base: `g122c.exe` `105ac661…0263`, porque a G14.1 ainda não existe. A `g122c` aguarda o seu teste físico; nenhuma build foi sobrescrita.

## 1. Como funciona

```
build\g104d.exe --monitor 2
```

- **1 é sempre o monitor principal.** Os outros seguem a ordem dos nomes do Windows (`DISPLAY1`, `DISPLAY2`…).
- A janela abre centrada na área útil do monitor escolhido, sem contar a barra de tarefas.
- Tamanho e modo continuam vindo do `startup.ini`, ou do `--size`. **Com `mode = borderless` salvo, o jogo abre em tela cheia no monitor escolhido.**
- Vale só naquela execução. A seção `[window]` não é gravada, nem ao fechar, nem com KEEP.
- Monitor inexistente ou valor inválido: abre no principal, com aviso no log.
- O log lista os monitores. Neste PC:

| N | Nome | Modelo | Posição |
|---|---|---|---|
| 1 | `DISPLAY1`, principal | `PHLC363` = **Philips** 24M2N3200L | 0,0 |
| 2 | `DISPLAY2` | `SGT2400` | 1920,0 (à direita) |

## 2. O que mudou

Só acréscimos sob `#ifdef G104D_DEV` (`logs/g10/g10_4d/G10_4D.diff`, 46 linhas novas e nenhuma removida):
- `src/loader.cpp`: leitura da opção.
- `src/platform.cpp`: escolha do monitor e centralização.
- `build.sh`: alvo `OUT=g104d`.

O bloqueio de gravação é o mesmo que o `--size` já usava. Por isso o log, ao fechar, diz "--size override active" mesmo sem `--size`.
Nada em PC CONTROLS, Opções, README ou manifesto de mods.

## 3. Testes

Feitos nos **dois monitores reais** deste PC, com entrada por roteiro, `--audio-null` e cópias isoladas do perfil. Todas as execuções fecharam com saída 0.

| Teste | Resultado |
|---|---|
| `--monitor 1` | abriu em 152,50, centrada no Philips (C) |
| `--monitor 2` | abriu em 2072,50, centrada no segundo (C) |
| `--monitor 2` com posição 200,80 salva | a opção venceu; a posição salva ficou intacta (C) |
| `--monitor 2` com `borderless` salvo | tela cheia no segundo monitor (C) |
| `--monitor 2 --size 1366x768` | tamanho e monitor respeitados (C) |
| `--monitor 3` e `--monitor abc` | monitor principal, com aviso no log (C) |
| Alt+Enter, ida e volta, no monitor 2 | tela cheia no monitor 2 e volta ao mesmo lugar (C) |
| Mover e redimensionar, depois fechar | `startup.ini` igual (C) |
| APPLY DISPLAY + KEEP no monitor 2 | aplicou e não gravou (C). Controle sem a opção: gravou, como sempre |

**Sem a opção, igual à base (C):**
- Compilado sem `G104D_DEV`, o código pré-processado é idêntico ao anterior, nos dois arquivos.
- `g122c` e `g104d` lado a lado, sem `[window]` e com `[window]` salvo: mesma posição e mesmo tamanho ao abrir, em Alt+Enter e na volta. `startup.ini` igual.

**Roteiros que falharam por erro meu:** as primeiras tentativas do KEEP usaram um nome de tecla inexistente (`RETURN`), e o jogo reverteu após 10 s. Repeti com o comando certo. As pastas `M2keep`, `KEEP-ctl`, `KEEP2-*` e `K-*` não contam como prova.

## 4. O que não verifiquei

- Teclado e mouse físicos no segundo monitor, inclusive a mira com o cursor preso em batalha.
- Monitores com escala (DPI) ou resolução diferentes entre si; os dois aqui são 1920×1080.
- Monitor à esquerda ou acima do principal (coordenadas negativas).
- Desligar ou desconectar um monitor com o jogo aberto.
- Se o número coincide com o que aparece nas Configurações do Windows, em outros PCs.

## 5. Roteiro do teste físico

No PowerShell, dentro de `loader-spike`. **Usa o seu perfil real.** Seu `startup.ini` está com `mode = borderless`, então o jogo abrirá em tela cheia.

1. `.\build\g104d.exe --monitor 2`: deve abrir no segundo monitor, à direita.
2. Alt+Enter: vira janela centrada nesse monitor. Alt+Enter de novo: tela cheia nele.
3. Entre numa batalha e gire a mira: o cursor não deve escapar para o Philips. Aperte Alt+Tab e trabalhe no outro monitor.
4. Feche e rode `.\build\g104d.exe --monitor 1`: deve abrir no Philips.
5. `.\build\g104d.exe --monitor 5`: deve abrir no Philips, sem travar.
6. `.\build\g104d.exe`: deve abrir onde sempre abriu.

**Comportamento existente, sem mudança:** ao clicar no outro monitor durante uma batalha, o jogo perde o foco e pausa (G10.1).

## 6. Integridade

Iguais antes e depois: 143 arquivos (executáveis anteriores, `controls.ini`, `startup.ini`, `graphics.ini`, `mods.ini` e `data.fm` reais) e `kroma-studio` 28/28. Evidências em `logs/g10/g10_4d/`. Nenhum processo do jogo aberto. Sem commit, push ou upload. G12.3 e G13 não iniciadas.
