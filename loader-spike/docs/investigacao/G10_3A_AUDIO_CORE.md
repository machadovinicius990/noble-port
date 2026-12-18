# G10.3a — Áudio: Core OpenSL ES + Mixer + Backend (`miniaudio` WASAPI/null)

**Data:** 2026-12-12  
**Base:** `build/g99k.exe` (`e015b7fd…b4ec`)  
**Build entregue:** **`build/g103a.exe`** (`e85a644ec282f65af5ca6699f6a94e8a0319f41b1557b3f3a89c488435a59370`)  
**Referência:** `G10_2_AUDIO_SURVEY.md` (opção iii aprovada).  
**G9.9d, G9.9j e G9.9k:** intactas (não alteradas).

---

## 1. Biblioteca de Backend (`miniaudio.h`)

- **Repositório oficial:** `mackron/miniaudio`
- **Versão / Tag publicada:** **`0.11.26`**
- **URL exata:** `https://raw.githubusercontent.com/mackron/miniaudio/0.11.26/miniaudio.h`
- **Arquivo local:** `loader-spike/include/miniaudio.h` (`4.161.918` bytes)
- **SHA-256:** `6b376c7fbb1352ba1e0e432ab66069b335ea9405e45cb6c30b97ef0f3c9c3e0e`
- **Licença:** MIT-0 / Public Domain (Unlicense), salva em `loader-spike/include/miniaudio.LICENSE.txt`.
- **Compilação enxuta:** `MA_ENABLE_ONLY_SPECIFIC_BACKENDS` com **apenas** `MA_ENABLE_WASAPI` e `MA_ENABLE_NULL` (`MA_NO_DECODING`, `MA_NO_ENCODING`, `MA_NO_GENERATION`, `MA_NO_ENGINE`, `MA_NO_NODE_GRAPH`, `MA_NO_RESOURCE_MANAGER`). Nenhuma DLL nova necessária.

---

## 2. O Que Foi Implementado (`-DG103A`)

- **Arquivos criados:**
  - `loader-spike/include/miniaudio.h` (`0.11.26`) e `loader-spike/include/miniaudio.LICENSE.txt`
  - `loader-spike/src/audio_opensl.cpp`
- **Arquivos alterados (apenas acréscimos sob `#ifdef G103A`):**
  - `loader-spike/src/shims.cpp` (registra os 6 símbolos OpenSL ES de `audio_opensl.cpp` em vez do stub silencioso)
  - `loader-spike/src/loader.cpp` (flags `--audio-wav <arquivo.wav>` e `--audio-null`, e chamada `g103a_shutdown()` no encerramento)
  - `loader-spike/build.sh` (novo alvo `OUT=g103a`)
- **Subconjunto OpenSL ES implementado:** `slCreateEngine` (nunca devolve nulo), `SL_IID_ENGINE`, `SL_IID_PLAY`, `SL_IID_VOLUME` (opcional no OutputMix → `0x0C`), `SL_IID_PITCH` (sempre válido), `SL_IID_ANDROIDSIMPLEBUFFERQUEUE` (`Enqueue`, `Clear`, `GetState`, `RegisterCallback`), `Realize`, `GetInterface`, `CreateOutputMix`, `CreateAudioPlayer`, `Destroy`.
- **Mixer software (`float32`, estéreo, 48 kHz, período de 20 ms):**
  - Resampling linear de qualquer `samplesPerSec` (milliHz) × `pitch` (`permille / 1000`), mono/estéreo, 8-bit unsigned e 16-bit signed LE;
  - Volume em millibels: `<= -9000 mB → 0.0`, senão `10^(mB / 2000)`;
  - Ganho master conservador (`0.75`) + *soft limiter* (`tanhf`) contra clipping;
  - Fila de callbacks concluídos despachada em thread própria **`FM_AudioCb`** (nunca dentro do callback de tempo real do dispositivo);
  - `Destroy()` remove a voz do mixer e cancela/aguarda callbacks pendentes do objeto antes de liberar a memória (com exclusão adiada sem deadlock se chamado de dentro do próprio callback);
  - Chave de segurança `[audio] enabled = 1` em `startup.ini` (se `0` ou falha ao iniciar backend, cai de volta ao modo silencioso sem travar).

---

## 3. Resultados dos Testes Automatizados (Cópias Isoladas, Sem Rede, Sem Google Play)

| Teste | Cenário | Exit / Erros | `players_created` / `destroyed` | `bq_enqueued` / `callbacks` | Pico vozes | `underruns` | Sincronia (`wav_s` vs `wall_s`) | Nível WAV (`RMS` / `peak`) |
|---|---|---|---|---|---|---|---|---|
| **`T103a_hub`** | Hub (~21,6 s, `--audio-null --audio-wav`) | `0` (`astc=0`, `shd=0`, `unimpl=none`) | `4` / `2` | `12` / **`7`** (> 4) | `4` | **`0`** | **`21,60 s` / `21,61 s` (`0,05%`)** | **`-16,72 dBFS`** (`active -14,83`), peak `-1,03 dBFS` |
| **`T103a_mute`** | Hub com `sound_volume=0`, `music_volume=0` | `0` | `1` / `0` | `6` / `2` | `1` | **`0`** | `15,60 s` / `15,60 s` (`0,00%`) | **Silêncio exato (`peak = 0`)** |
| **`T103a_disabled`** | `[audio] enabled = 0` | `0` | `4` / `0` | `7` / `0` (`mode=silent`) | `0` | `0` | — (modo silencioso) | — |
| **`T103a_battle`** | Smoke batalha (~60,8 s, `--audio-null --audio-wav`) | `0` (`astc=0`, `shd=0`, `unimpl=none`) | `40` / `35` | `77` / `57` | `11` | **`0`** | **`60,80 s` / `60,80 s` (`0,00%`)** | **`-14,64 dBFS`** (`active -14,04`), peak `-0,55 dBFS` |
| **`T103a_long`** | **Sessão longa 10 min 29 s** (Hub 2 min + batalha 8,5 min, 35.360 quadros) | `0` (`astc=0`, `shd=0`, `unimpl=none`) | **`756` / `753`** | `1082` / **`976`** | **`32`** | **`0`** | `wall_s = 629,07 s` | Estabilidade 100% |

### Tempo de Quadro Antes vs. Depois (Batalha, 1280×720)
- **Antes (`build/g99k.exe`, `T99kf`):** `FREE avg = 16,80 ms` (281 quadros)
- **Depois (`build/g103a.exe`, `T103a_long`):** **`FREE avg = 16,63 ms`** (371 quadros) — impacto zero nos 60 FPS.

### Estabilidade de Memória (`T103a_long`, amostragem a cada 60 s)
- Hub: `t=60 s` `WorkingSet = 360,8 MB` (`Private = 969,4 MB`) → `t=120 s` `364,4 MB` (`973,1 MB`)
- Batalha: `t=240 s` `WorkingSet = 814,9 MB` (`Private = 2029 MB`) → `t=300 s..540 s` **`814,9 MB` (`1964 MB` constante)** → `t=600 s` **`815,0 MB` (`1964 MB`)** — **sem vazamento contínuo** (crescimento de apenas `0,1 MB` em 6 minutos seguidos de combate com 756 players criados e 753 destruídos).

### WAVs de teste salvos
- `logs/g10/g10_3a/T103a_hub.wav` (`4.147.244` B, 21,60 s)
- `logs/g10/g10_3a/T103a_mute.wav` (`2.995.244` B, 15,60 s — silêncio exato)
- `logs/g10/g10_3a/T103a_battle.wav` (`11.673.644` B, 60,80 s)

---

## 4. O Que NÃO Foi Testado e Integridade

- **Não testado nesta etapa:**
  - Saída física em caixa de som/fone via WASAPI (os testes automatizados rodaram em `--audio-null --audio-wav` sem foco; **teste físico de audição da música do menu em `build/g103a.exe` pendente** porque o usuário está em acesso remoto no momento);
  - Validação detalhada de efeitos de batalha, 3D, pitch e sliders individuais em separado (escopo da **G10.3b**);
  - Mudo ao minimizar e troca de dispositivo de áudio em execução (escopo da **G10.3c**).
- **Diff:** `logs/g10/g10_3a/G10_3A.diff` · **Hashes:** `logs/g10/g10_3a/G10_3A_HASHES.sha256`.
- **Integridade antes/depois:** `kroma-studio` **28/28 OK**; protegidos **126/128 OK** (apenas `run/data/internal/data.fm` e `run/controls.ini` dos testes físicos anteriores; `g99d..g99k.exe` e `liborigingame.so` intactos). Nenhum dado novo no `data.fm`; nenhum commit, push ou upload.
