# G10.3b — Áudio: Batalha, SFX, 3D, Pitch, Loops e Sliders (Validação em WAV)

**Data:** 2026-12-12  
**Base:** `build/g103a.exe` (`e85a644e…9370`)  
**Build entregue:** **`build/g103b.exe`** (`592c2a810f645b9e8d996b8cedef8989191df3ab61cb22ccabe8190af2d6c481`)  
**Referências:** `G10_2_AUDIO_SURVEY.md` e `G10_3A_AUDIO_CORE.md` (teste físico da G10.3a segue pendente por acesso remoto).  
**G9.9d, G9.9j, G9.9k e G10.3a:** intactas; todas as adições desta etapa estão isoladas sob **`-DG103B`**.

---

## 1. O Que Foi Adicionado (`-DG103B`)

- **Arquivos tocados:** `loader-spike/src/audio_opensl.cpp`, `loader-spike/src/loader.cpp` (`--audio-stems <pasta>`) e `loader-spike/build.sh` (`OUT=g103b`). Nenhuma mudança em UI, Opções, `PC CONTROLS`, Hub ou Modo Diretor.
- **Instrumentação por voz e formatos:** classifica cada voz por `SLDataLocator_AndroidSimpleBufferQueue::numBuffers` (`>= 2` = `STREAM`, `1` = `SFX`, confirmado em `G10_2_AUDIO_SURVEY.md`), contabiliza formatos `(taxa/canais/bits)`, volume min/máx em mB, pitch min/máx em permille, contagem de enfileiramentos/callbacks, profundidade máxima da fila (`maxQ`), detecção de loop e atraso evento→primeiro quadro audível no WAV.
- **Stems separados em modo de teste (`--audio-stems <pasta>`):** grava `mix.wav`, `stream.wav` (música/ambiente) e `sfx.wav` (efeitos) em paralelo (48 kHz, 16-bit estéreo).
- **Rampa suave de ganho (8 ms / 384 amostras a 48 kHz):** suaviza mudanças bruscas de `SetVolumeLevel` (sliders G9.9c e atenuação 3D) sem estalos/cliques; vozes recém-iniciadas partem direto do ganho inicial sem atrasar o ataque de tiros.
- **Limite de 64 vozes simultâneas (`kMaxActiveVoices = 64`):** se excedido, descarta a voz SFX de menor ganho (mais antiga em empate), esvaziando seus buffers e disparando os callbacks em `FM_AudioCb` para o motor nunca travar nem vazar memória.
- **Defeitos encontrados na G10.3a:** nenhum (nenhuma race em `Destroy`, nenhuma voz presa, nenhum erro de resampling).

---

## 2. Resultados dos Testes Automatizados (Cópias Isoladas, Sem Rede, Sem Google Play)

### 2.1 Resumo de Contadores, Formatos e Atraso Evento→Som

| Teste | Duração | Exit / Erros | Players (criados/destruídos) | `bq_enq` / `cb` | Pico vozes (`evicted`) | `underruns` | `limiter_hits` / `clipped` | Atraso SFX (`n` / `avg` / `p95` / `max`) | Loops / 3D |
|---|---:|---|---:|---:|---:|---:|---:|---|---|
| **`T103b_battle`** | 123,9 s (65 s batalha + 6 s `F8`) | `0` (`astc=0`, `shd=0`, `unimpl=none`) | `305 / 285` | `375 / 342` | `43` (`0`) | **`0`** | `23.714` / **`0`** | `303` / **`29,12 ms`** / `76,66 ms` / `86,79 ms` | `7` loops / `10` 3D |
| **`T103b_s1_sfx0`** | 62,8 s (`SOUND=0%, MUS=100%`) | `0` | `2 / 1` | `27 / 20` | `2` (`0`) | **`0`** | `0` / `0` | `0` (SFX mutados) | — |
| **`T103b_s2_mus0`** | 62,8 s (`SOUND=100%, MUS=0%`) | `0` | `42 / 39` | `81 / 63` | `11` (`0`) | **`0`** | `11.453` / **`0`** | `40` / **`12,10 ms`** / `20,81 ms` / `34,63 ms` | `6` loops / `10` 3D |
| **`T103b_s3_live2`** | 28,6 s (arrasto ao vivo `100→14→81%`) | `0` | `5 / 3` | `15 / 10` | `5` (`0`) | **`0`** | `2.644` / **`0`** | `4` / **`14,73 ms`** / `15,70 ms` / `16,67 ms` | `1` loop / `1` 3D |
| **`T103b_disabled`** | 13,8 s (`[audio] enabled=0`) | `0` | `4 / 0` | `7 / 0` (`silent`) | `0` (`0`) | `0` | `0` / `0` | — (modo silencioso) | — |
| **`T103b_stress`** | **264,7 s (4 min 25 s, 13.518 qd)** | `0` (`astc=0`, `shd=0`, `unimpl=none`) | **`735 / 732`** | `879 / 771` | `31` (`0`) | **`0`** | `44.681` / **`0`** | `694` / **`20,88 ms`** / `77,03 ms` / `90,87 ms` | `7` loops / `19` 3D |

- **Formatos reais vistos pelo motor (cobertos 100% pelo resampler → 48 kHz):**
  - `22050 Hz / 1 ch / 16-bit` (`730` SFX no estresse; `301` em `T103b_battle`)
  - `22050 Hz / 2 ch / 16-bit` (`4` streams)
  - `44100 Hz / 1 ch / 16-bit` (`1` SFX no estresse)
- **Atenuação 3D:** confirmada no log — ex.: `voice #8..11 [SFX]` recebeu **1.682 atualizações dinâmicas de volume** (`[-9600..-59] mB`) acompanhando a distância à câmera, sem atraso perceptível. Como registrado na G10.2, o motor não faz panorâmica estéreo (`SL_IID_3DLOCATION` não é importada — fato do motor original, não defeito).
- **Loops de SFX:** confirmados sem acúmulo nem corte — ex.: `voice #6` (`enq=5 cb=4 maxQ=1 loop=1`, 30,1 s) e `voice #8..11` (`enq=3 cb=2 maxQ=1 loop=1`, 28,4 s).

---

### 2.2 Independência dos Sliders (`SOUND VOLUME` e `MUSIC VOLUME`, G9.9c) e Rampa Sem Estalo

| Cenário | `mix.wav` (`RMS` / `peak`) | `stream.wav` (`RMS` / `peak`) | `sfx.wav` (`RMS` / `peak`) | `max_jump` no `stream.wav` |
|---|---|---|---|---|
| **`T103b_battle` (`100% / 100%`)** | `-14,82 dBFS` / `-0,07 dBFS` | `-19,46 dBFS` / `-4,69 dBFS` | `-16,57 dBFS` / `-0,07 dBFS` | `47,17%` |
| **`T103b_s1_sfx0` (`SOUND=0%, MUS=100%`)** | `-16,72 dBFS` / `-4,69 dBFS` | **`-16,72 dBFS`** / `-4,69 dBFS` | **Silêncio exato (`peak = 0`)** | `47,17%` |
| **`T103b_s2_mus0` (`SOUND=100%, MUS=0%`)** | `-19,02 dBFS` / `-0,36 dBFS` | **Silêncio exato (`peak = 0`)** | **`-19,02 dBFS`** / `-0,36 dBFS` | `0%` |
| **`T103b_s3_live2` (ao vivo `100→14→81%`)** | `-16,99 dBFS` / `-1,11 dBFS` | **`-18,90 dBFS`** / `-5,24 dBFS` | `-21,22 dBFS` / `-1,57 dBFS` | **`14,52%`** (menor que `18,67%` sem arrasto — **zero estalo!**) |

- Confirmado em `run-T103b_s3_live2.log`: `G9.9c audio live update: sound_volume=100% music_volume=14%` (t=11,35 s) → `music_volume=81%` (t=14,55 s) alterou o ganho da música **em reprodução ao vivo** sem reiniciar o stream e com salto máximo entre amostras de apenas `14,52%` (rampa de 8 ms validada).

---

### 2.3 Tempo de Quadro, Estabilidade de Memória e Pausa / Modo Diretor

- **Tempo de quadro em batalha (1280×720):**
  - `build/g99k.exe` (`T99kf`): `16,80 ms`
  - `build/g103a.exe` (`T103a_long`): `16,63 ms`
  - **`build/g103b.exe` (`T103b_battle`):** **`16,62 ms`** (372 quadros) — diferença de **`-0,01 ms`** vs `g103a` e **`-0,18 ms`** vs `g99k` (bem abaixo do limite de `0,5 ms`).
- **Memória no estresse (`T103b_stress`, 4 min 25 s):** `t=60 s` `WS=724,2 MB` → `t=180 s` `739,3 MB` → `t=210 s` `739,2 MB` → `t=240 s` `739,3 MB` (`Priv = 2025,7 MB` constante — zero vazamento).
- **Pausa e Modo Diretor (`F8` em `T103b_battle`, t=108..114 s):** conforme previsto na G10.2, `GamePauseWindow::pause()` pausa apenas `SoundManager::pauseDelayedSounds(-1)` — a música e os sons em curso continuaram tocando normalmente enquanto os novos eventos de combate cessaram durante a pausa (nenhuma mudança feita no comportamento).

---

## 3. O Que NÃO Foi Testado e Integridade

- **Pitch `!= 1,0` em execução (`pitch_non1 = 0`):** nenhum dos 735 players criados na batalha de infantaria chamou `SLPitchItf::SetPitch` com valor diferente de `1000` permille (estaticamente confirmado em `SoundOpenSL::setPitch` `0xc41e10` que o motor só repassa `SetPitch` para vozes que já tenham `+0x60` criado; o resampler `step = (sr/48000) * (pitch_pm/1000)` está implementado e pronto para quando o motor invocar `SetPitch`, mas **não houve caso orgânico `pitch != 1.0` nessa missão**).
- **Descarte por limite de 64 vozes (`evicted = 0`):** o pico real observado em batalha foi de `43` vozes simultâneas (abaixo de `64`); a lógica de descarte está implementada e pronta, mas não foi acionada organicamente abaixo de 64 vozes.
- **Teste físico de audição no PC:** pendente (usuário em acesso remoto; ouvir música + efeitos de batalha e mexer nos dois sliders).
- **Diff:** `logs/g10/g10_3b/G10_3B.diff` · **Hashes:** `logs/g10/g10_3b/G10_3B_HASHES.sha256` · **WAVs:** `logs/g10/g10_3b/stems-*/{mix,stream,sfx}.wav`.
- **Integridade antes/depois:** `kroma-studio` **28/28 OK**; protegidos **126/128 OK** (apenas `run/data/internal/data.fm` e `run/controls.ini` dos testes físicos anteriores). Nenhum dado novo no `data.fm`; nenhum commit, push ou upload.
