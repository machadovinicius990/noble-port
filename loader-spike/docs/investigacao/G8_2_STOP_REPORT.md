# G8.2 — parada antes de escrever os ganchos

01/12/2026. **Parei pela regra do §5**: um gancho aprovado precisa de endereço novo. Nenhum código em `src/` ou `include/`; `g82loader.exe` não existe; nenhum dos 8 testes foi executado.
Usei só uma build de diagnóstico (`logs/g82/g82diag.exe`), com quatro execuções em cópias do perfil. Nada gasto.
Rótulos: **[C]** confirmado, **[ND]** não determinado.

## 1. O que obrigou a parar: erro meu na G8.1

**`on_load` em `GamePlayer::load` nunca dispara.** [C]
- O jogo cria um `Player` (classe derivada). `Player::load` (0xf37580) substitui `GamePlayer::load` e não a chama; nenhuma chamada direta a ela existe na biblioteca.
- Medido: em D1, o perfil foi carregado (`applyOptions` saiu de dentro de `Player::load`, 0xf37fcd) e `GamePlayer::load` teve zero chamadas.
- Na G8.1 marquei esse ponto como [C]. Eu tinha confirmado só que a função existe, não que ela é usada.

## 2. Segundo erro meu: a proteção do LEVEL DETAIL da G7.13 não funciona

- O gancho da G7.13 está na vtable de `GamePlayer` (0x1672490), que também nunca é usada. O salvamento real vai de `Player::save` para `GamePlayer::save` pela PLT (0x16ee650). [C]
- **Teste:** perfil em LOW (1), `ultra`, SOUND tocado duas vezes (volta ao mesmo valor) e CONTINUE (D2). O salvamento passou só pela PLT. Reaberto em `saved` (D3), o nível era **2**. Controle com o mesmo perfil sem D2 (D4): 1.
- Portanto o critério "LEVEL DETAIL volta ao perfil com `saved`" **não passa** quando o jogo salva por essa via. Em L2 e L3 da G7.13 ela provavelmente não foi usada; por isso deram 1 [ND]. O "passou" do relatório estava errado.
- **Efeito em você:** seu perfil real hoje carrega 2 (D1). Antes era 1. Pode ter sido essa falha ou uma escolha sua no menu. Não alterei.
- Correção: mover o gancho para a PLT 0x16ee650, endereço já aprovado na G8.1. Ela cabe no encadeamento de `on_save`.

## 3. Os sete pontos [ND]

| # | Resposta |
|---|---|
| 1 | **Somam** com os das cartas [C, `recalculateStat` 0xee6bc0]: bônus multiplicativos de mesma ordem (500) são somados antes de multiplicar. Com 2,0 e uma carta de +20%, a vida é 2,2×, não 2,4×. Com 0,5 e +20%, é 0,7×, não 0,6×. O mesmo vale para o bônus de dificuldade dos inimigos. |
| 2 | As armas comuns são entregues antes [C]. `applyHeroClass` entrega depois, mas é do herói, que fica de fora. `upgrade*WeaponTo` também entrega armas; não achei chamada, mas não provei que não há [ND]. |
| 3 | Equipe em `modelo+0x9c0`; equipe local em `Player::map+0xc4`; herói em `modelo+0x1341`; oficial em `modelo+0x1342`; tipo no objeto base (`vtable−0x18`, `+8`) [C, medido]. O **oficial tem tipo 18000**, fora de 1000..1066. |
| 4 | A moral usa a vida **já modificada**: `Environment::init` soma a vida dos modelos, e `getMaxRegimentHealth` usa a vida máxima do líder [C no código]. Sem modelos em cena, usa a vida original. Não há função com nome de resolução automática; não provei que não exista [ND]. |
| 5 | `initAfterPositioning`, salvamento, carga e atualização da batalha rodam na **mesma thread** [C em D1 e D2]. |
| 6 | `initAfterPositioning` só é chamada por `Squad::addUnitModel` nos caminhos que reconheci; as 9 unidades de D1 vieram todas dali. As prévias criam modelos sem chamá-la. `Player::load` foi chamada uma vez na abertura [C em D1]. |
| 7 | `addChecksum` confirmado. Não achei um símbolo que diga "em multiplayer"; detectar exigiria outro ponto novo. O loader não tem rede. |

**Correção à G8.1, §4:** `modelo+0x13a0` **não** é a vida. A vida é lida por `updateStats`, que a original chama depois dos bônus. O momento escolhido (antes da original) continua certo. Medido: 10 antes, 95 depois (infantaria 1004); herói 300; oficial 1125.

## 4. Decisões

| | Pergunta | Recomendação |
|---|---|---|
| **E1** | `on_load` em `Player::load` (0xf37580, vtable 0x15bf9a0), depois da original? | **Sim.** Sem endereço novo, a alternativa é o ponto 0xf37fcd, que o loader já usa; mas ele fica no meio da carga, e parte do perfil pode ainda não estar lida |
| **E2** | Ler `Player::map` e os campos da linha 3 para `unit_info`? | **Sim**; sem eles não há equipe nem herói |
| **E3** | Multiplicador somado ao das cartas (ordem 500, como no texto) ou multiplicado (outra ordem)? | **Manter 500**; com 1 mod e sem cartas dá exatamente 2,0×. Os testes 2 e 4 passam a ser feitos sem cartas ativas |
| **E4** | O oficial (18000) recebe o multiplicador? | **Sim**: não é o herói. `type` passa a admitir 18000 |
| **E5** | Corrigir a G7.13 na PLT 0x16ee650, dentro da G8.2? | **Sim.** Sem isso, L2 e L3 do teste 6 não provam nada. L2 e L3 serão refeitos com salvamento comprovado |
| **E6** | Multiplayer: aceitar a falta de rede como garantia, sem detector? | **Sim** |

Com E1 a E6 aprovadas, não vejo outro impedimento conhecido.

## 5. Integridade

`data.fm` real `001c6f96…`, biblioteca `51ab41be…`, `g711`, `g712` e `g713loader` e todos os fontes e o `build.sh` iguais antes e depois. `run/mods*` e `run/data-mods` não criados. Evidências em `logs/g82/` (`run-D1` a `run-D4`, `dec/`, `make_diag.py`). Sem commit, push ou upload.
