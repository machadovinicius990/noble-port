# G9.9c — Sliders de Volume de Som (`SOUND VOLUME`) e Música (`MUSIC VOLUME`)

- **Build entregue:** `build/g99c.exe` (`60e4736ba77f6b494a30ecd3c5c03edc4522aca1c85542ea071d46e9cbf0211e`, `-DG99C` sobre `-DG99B`).
- **Intermediária preservada:** `logs/g9/g99c/g99c-T99ca-0e8650f3.exe` (antes de proteger o volume contra reset no `onClose` nativo).
- **Diff:** `logs/g9/g99c/G9_9C.diff` · **Hashes:** `logs/g9/g99c/G9_9C_HASHES.sha256`.

## 1. O que mudou

- Na aba **`GAME`** de `OptionsWindow`, adicionados dois sliders nativos via `GameOptionsList::addOption(..., float, float, float*, bool)` (`0x10e3ba0`):
  - **`SOUND VOLUME`** (logo abaixo de `SOUND`), ligado diretamente a `SoundManager::globalSoundVolume` (`0x16f8654`, `0.0`..`1.0`).
  - **`MUSIC VOLUME`** (logo abaixo de `MUSIC`), ligado diretamente a `SoundManager::globalStreamVolume` (`0x16f8658`, `0.0`..`1.0`).
- **Atualização ao vivo:** qualquer mudança nos sliders chama imediatamente `SoundManager::updateGlobalVolume()` (`0xc3dee0`).
- **Persistência isolada (sem tocar no `data.fm`):** carrega na inicialização e grava ao fechar Opções na seção `[audio]` do `startup.ini` (`sound_volume` e `music_volume`, `0..100`, padrão `100`), protegendo os valores contra o reset nativo no `onClose()` da `OptionsWindow` e na entrada em batalha.

## 2. Teste (`T99cb`, 1280×720)

- **Ambiente:** janela sem foco com aviso prévio, cópia isolada do perfil, `startup.ini` e `controls.ini`, sem rede e sem Google Play (`logs/g9/g99c/run-T99cb.log`).
- **Resultados:** `exit 0`, `astc_failures=0`, `shaders failed=0`, `unimplemented imports: (none)`.
  - Hub: abertura em `100% / 100%` → clique nos sliders atualizou ao vivo para `51%` e `32%` → `Esc` salvou `[audio] sound_volume = 51 / music_volume = 32` em `logs/g9/g99c/run-copy-T99cb/startup.ini`.
  - Batalha 3D: Opções abriu com `SOUND VOLUME` em `51%` e `MUSIC VOLUME` em `32%`, mantendo `RETREAT`, `CONTINUE` e `Q / E: SWITCH TABS`.

## 3. Integridade

- **Protegidos:** `122 / 122 OK` (`logs/g9/g99c/after/PROTECTED_CHECK.txt`).
- **Referência `kroma-studio`:** `28 / 28 OK` (`logs/g9/g99c/after/KROMA_CHECK.txt`).
- Sem commit, push ou upload. Aguarda aceite do usuário.
