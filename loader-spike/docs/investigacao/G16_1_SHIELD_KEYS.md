# G16.1: teclas do escudo e do Tesla Shield, nome TELEPORT

Data: 2026-12-13. Estudo: `G16_0_SHIELD_TELEPORT_SURVEY.md`. Decisões do usuário: X e G; nas duas builds; poucos testes.

| Build | Arquivo | SHA-256 |
|---|---|---|
| Normal (`g141` + `-DG161`) | `build/g161.exe` | `1772b23b5f9d6dc29c15dd5427245d58e5a5e5c9243753c1a11c575dd0c255e3` |
| Trailer (`g152` + `-DG161`) | `build/g161t.exe` | `d5b0ed74d256e2e224a2ee158be13ccf19aa9ab9e2707ea2674add057556f00d` |

As duas mantêm `--monitor N` (interno; não entra em build de distribuição). A normal inclui a G14.1 (mods em arquivos), ainda sem aceite.

## O que mudou (tudo sob `#ifdef G161`)

- **X = `shield`:** chama `Controls::onShield`. Arma e guarda o escudo da armadura.
- **G = `tesla_shield`:** chama `Controls::onDropShield`. Só age com o item comprado e fora da recarga.
- **C = `take_cover`:** igual a antes; aparece como TELEPORT no PC CONTROLS.
- **HUD:** o botão original do escudo saiu da lista de escondidos. Os três botões mostram a tecla, pelo método da G9.3f. Quem decide se cada um aparece é o próprio jogo.
- **Arquivos de teclas antigos:** as duas ações que faltam recebem X e G na memória. O arquivo só é gravado no APPLY.
- `CONTROLS_GUIDE.md` corrigido.

## Testado (entrada por roteiro, cópias do perfil de trailer, monitor 2, sem som)

- `g161`: X arma e guarda; G solta o Tesla Shield; C teletransporta; teclas escritas nos três botões; TELEPORT e TESLA SHIELD no PC CONTROLS.
- `g161t`: X numa batalha de floresta à noite vinda do `trailer_battle.ini`; sem os itens comprados, só o botão do escudo aparece.

## Não testado

- Teclado físico; remapeamento das ações novas; armadura sem escudo; escudo quebrado.
- Com o escudo armado e W por 2 s, o herói não avançou de forma visível. Pode ser do original; causa ND.

## Integridade

Perfil real, `controls.ini` real, perfil de trailer, `kroma-studio` e builds anteriores iguais. Sem commit, push ou upload. Evidências em `logs/g16/g16_1/` (fora do git).

## Como testar

Normal, no diretório `loader-spike`: `.\build\g161.exe --monitor 1`

Trailer: `.\build\g161t.exe --monitor 1`
