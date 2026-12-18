# G9.9j — Comandos do Modo Diretor Remapeáveis no `PC CONTROLS`

**Data:** 2026-12-12  
**Base:** `build/g99i.exe` (`38ad3cb9…2090`)  
**Build entregue:** `build/g99j.exe` (`b230af562416f5f62dc244ebb71272779b64af39109ffd89070977a51e738351`)  
**G9.9d:** intacta (aguardando aceite do usuário).

---

## 1. Resumo da Entrega

As 12 teclas ativas do Modo Diretor deixaram de ser fixas e passaram a ser **ações remapeáveis** na janela **`PC CONTROLS`** (tanto no Hub quanto na pausa da batalha), numa seção separada **`DIRECTOR MODE`** ao final da lista, salvas na seção `[director]` do `controls.ini` (formato 2) com `.bak` numerado, validação completa e recarga ao vivo.

- A câmera lenta (`V`) permanece **desativada** (sem linha no editor, conforme G9.9i / PÓS-PRODUÇÃO).
- `Esc` permanece **fixo** para sair do Modo Diretor (não remapeável).
- O HUD do Modo Diretor (`H`) passou a montar a linha de atalhos **dinamicamente** a partir das teclas atuais em memória (`platform_dir_hud_help()`), atualizando imediatamente após `APPLY` sem reiniciar.

---

## 2. Lista Completa das Novas Ações (`controls.ini` `[director]`)

| # | Ação no `controls.ini` | Rótulo no `PC CONTROLS` | Padrão (`KEY 1`) | `KEY 2` / Fixo | Proteção |
|---|---|---|---|---|---|
| 1 | `dir_toggle` | `TOGGLE DIRECTOR` | `F8` | — | **Obrigatória** (nunca vazia; não pode conflitar com jogo nem com Diretor) |
| 2 | `dir_pause` | `PAUSE / RESUME` | `P` | — | Pode ficar vazia (`Backspace`) |
| 3 | `dir_hud` | `SHOW / HIDE HUD` | `H` | — | Pode ficar vazia (`Backspace`) |
| 4 | `dir_forward` | `CAMERA FORWARD` | `W` | — | Pode ficar vazia (`Backspace`) |
| 5 | `dir_back` | `CAMERA BACK` | `S` | — | Pode ficar vazia (`Backspace`) |
| 6 | `dir_left` | `CAMERA LEFT` | `A` | — | Pode ficar vazia (`Backspace`) |
| 7 | `dir_right` | `CAMERA RIGHT` | `D` | — | Pode ficar vazia (`Backspace`) |
| 8 | `dir_up` | `CAMERA UP` | `T` | — | Pode ficar vazia (`Backspace`) |
| 9 | `dir_down` | `CAMERA DOWN` | `G` | — | Pode ficar vazia (`Backspace`) |
| 10 | `dir_speed` | `CAMERA SPEED` | `B` | — | Pode ficar vazia (`Backspace`) |
| 11 | `dir_fov_in` | `FOV ZOOM IN` | `7` | `MOUSE WHEEL` *(fixo)* | Pode ficar vazia (`Backspace`) |
| 12 | `dir_fov_out` | `FOV ZOOM OUT` | `8` | `MOUSE WHEEL` *(fixo)* | Pode ficar vazia (`Backspace`) |

- **Compatibilidade com `controls.ini` antigo:** se as chaves `[director]` não existirem no arquivo (ex.: `run/controls.ini` atual), todas carregam seus padrões automaticamente em memória sem erro nem sobrescrita espontânea; nomes legados `director_*` da G9.9f também são aceitos como alias na leitura.
- **Armazenamento:** exclusivamente em `controls.ini` (seção `[director]`), com backup `.bak` numerado antes de gravar no `APPLY`. Nada gravado em `data.fm`.

---

## 3. Regra de Conflito Adotada (Critério Mais Seguro)

1. **Conflito dentro do Modo Diretor (qualquer `dir_*` × `dir_*`):** desloca a ação anterior para `NO KEY` no editor (ou recusa se for `dir_toggle`) e **bloqueia `APPLY`** se houver duplicata.
2. **Conflito de `dir_toggle` × qualquer ação de jogo/loader:** como `dir_toggle` é escutada durante a batalha normal (Modo Diretor desligado), conflito com ações de combate/movimento/loader **desloca no editor e bloqueia `APPLY`**.
3. **Conflito das outras 11 ações internas do Modo Diretor × ações de jogo/Hub/mapa:** como essas 11 ações só funcionam com o Modo Diretor ligado (quando ações do herói ficam bloqueadas) e já compartilham `W/A/S/D` por padrão com o movimento do herói, compartilhar tecla com uma ação de jogo **exibe aviso âmbar na barra superior (`SHARES <TECLA> WITH <AÇÃO> (DIRECTOR ONLY)`) sem deslocar a ação do jogo e sem bloquear o `APPLY`**.
4. **Proteção de `dir_toggle`:** `Backspace` é recusado (`TOGGLE DIRECTOR CANNOT BE EMPTY`), conflito não pode removê-la e a validação do `APPLY` bloqueia se estiver vazia.

---

## 4. Testes Executados (Cópias Isoladas, Sem Rede, Sem Google Play)

- **`T99jc` (1280×720, `exit 0`, `astc_failures=0`, `shaders failed=0`):**
  - `controls.ini` antigo (cópia do `run/controls.ini` sem `[director]`): todas as 12 ações carregadas nos padrões no boot (`run-T99jc.log` linhas 10–22).
  - Hub → Opções → `CONTROLS` → `PC CONTROLS` → rolagem até `DIRECTOR MODE`: cabeçalho com régua fina separado de `LOADER`, 12 linhas + `MOUSE WHEEL` em `FOV ZOOM IN/OUT` (`T99jc-01-hub-director-bottom.png`, `T99jc-02-hub-director-top.png`).
  - Conflito com ação de jogo (`dir_left` = `R`, mesma tecla de `reload`): aviso `SHARES R WITH RELOAD (DIRECTOR ONLY)` exibido (`T99jc-03-conflict-warning.png`).
  - Remapeamento `dir_left` (`A` → `I`) + `APPLY`: criou `controls.ini.bak`, gravou seção `[director]` com `dir_left = I` na cópia e recarregou ao vivo (`T99jc-04-after-apply.png`).
  - Reabertura + clique direito em `dir_left` (restaurou `A` na tabela pendente) + 1º `Esc` (`ESC AGAIN TO DISCARD`) + 2º `Esc` (descartou).
  - `DEFAULT ALL` (33 padrões na tabela pendente) + `CANCEL` (aviso) + 2º `CANCEL` (descartou, mantendo `dir_left = I`).
  - Batalha 3D real: `F8` liga Modo Diretor, `H` exibe `W/S/I/D+T/G: MOVE` refletindo `I` (`T99jc-08-battle-hud-remapped.png`), segurar `I` moveu a câmera para a esquerda (`T99jc-10-battle-new-i-moved.png`), ligar/desligar `F8` 3× seguidas + `Esc` sem entrada presa, `PC CONTROLS` na pausa da batalha mostrando `CAMERA LEFT | I` (`T99jc-11-battle-pccontrols-director.png`).
- **`T99ja1600` (1600×900, `exit 0`, `astc_failures=0`, `shaders failed=0`):**
  - Hub → `PC CONTROLS` → `DIRECTOR MODE` legível e alinhado (`T99ja1600-01-1600-hub-director.png`).

---

## 5. Arquivos Tocados, Hashes e O Que NÃO Foi Testado

- **Arquivos modificados (apenas sob `#ifdef G99J`):** `build.sh`, `src/platform.cpp`, `src/g96d.cpp`, `src/g99f_director.cpp`.
- **Diff:** `logs/g9/g99j/G9_9J.diff`.
- **Hashes (`logs/g9/g99j/G9_9J_HASHES.sha256`):**
  - `build/g99j.exe`: `b230af562416f5f62dc244ebb71272779b64af39109ffd89070977a51e738351`
- **Integridade antes/depois:**
  - `kroma-studio`: **28/28 OK** (`logs/g9/g99j/after/KROMA_CHECK.txt`).
  - Protegidos: **126/127 OK** (`logs/g9/g99j/after/PROTECTED_CHECK.txt`, incluindo `build/g99i.exe`, `g99g.exe`, `g99f.exe`, `g99d.exe`, `run/controls.ini`, `liborigingame.so`). Único diferente já conhecido: `run/data/internal/data.fm` (alterado anteriormente pelo teste físico do usuário).
  - Nenhum commit, push ou upload.
- **O que NÃO foi testado e riscos restantes:**
  - Remapear uma ação do Modo Diretor para botão de mouse (`MOUSE1`/`MOUSE2`/`MOUSE3`) em teste físico (suporte implementado em `g99j_dispatch_code`, não exercitado na automação);
  - Recusa de `Backspace` em `dir_toggle` (protegida no código em `g96d.cpp` e `platform_apply_bindings`, não clicada no roteiro automático);
  - Teste físico pelo usuário na `build/g99j.exe` (aguardando).
