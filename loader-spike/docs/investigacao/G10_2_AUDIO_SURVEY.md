# G10.2 — Áudio: Levantamento Técnico (Somente Leitura)

**Data:** 2026-12-12  
**Base:** `build/g99k.exe` (`e015b7fd…b4ec`; G9.9d, G9.9j e G9.9k intactas aguardando aceite).  
**Escopo:** somente leitura estática em `E:\Project noble\analysys\x86_64\liborigingame.so`, `loader-spike/src/*.cpp` e logs existentes (`logs/g9/g99k/run-T99kf.log`). **Nenhum código do carregador foi alterado; nenhuma build nova; nenhum jogo aberto.**  
**Legenda:** **`C`** = confirmado no código/binário/log · **`I`** = inferência · **`ND`** = não determinado.

---

## 1. Mapa do Áudio no Motor (`C`)

A pilha de áudio em `liborigingame.so` é completamente modular e isolada atrás de 4 camadas:

| Camada | Classes / Símbolos principais (`liborigingame.so`) | Papel |
|---|---|---|
| **Orquestração & Grupos** | `SoundManager` (`0xc37440`..`0xc3e020`): `play`, `playPitch`, `playStream`, `playDelayed`, `playThrottled`, `fadeOutAll`, `pauseSoundManager`, `resumeSoundManager`, `pauseDelayedSounds`, `updateGlobalVolume` (`0xc3dee0`), `onMinimize` (`0xc37440`), `onMaximize` (`0xc37460`), `soundGroups` (`0x1818260`), `soundEnabled` (`0x16f8650`), `globalSoundVolume` (`0x16f8654`), `globalStreamVolume` (`0x16f8658`), `suspended` (`0x18181e4`) | API de alto nível usada por UI, batalha, ambiente, armas, explosões, vozes e música. Gerencia grupos de som, throttling, atrasos e multiplicadores globais de SFX vs. Stream. |
| **Carregamento & Decodificação** | `ISoundLoader` (`0xc3e0e0`..`0xc3ed30`): `openAudioFileOgg` (`0xc3e6d0`), `getAudioDataOgg` (`0xc3e990`), `closeAudioFileOgg` (`0xc3e940`), `getAudioWavData` (`0xc3e170`) | Lê áudio do pacote OBB (`assets/pack/main.obb` dentro de `split_assets_main.config.astc.apk`) e **decodifica Ogg Vorbis (`libvorbis`/`ov_info`/`ov_pcm_seek`/`ov_read`) e WAV internamente para PCM cru** antes de entregar ao OpenSL. |
| **Backend & Threads** | `SoundEngine` / `ISoundEngine` / `SoundEngineOpenSL` (`0xc3fcf0`..`0xc43930`), `SoundDataOpenSL` (`0xc40530`..`0xc41240`) | Cria Engine e OutputMix do OpenSL ES; lança 2 threads dedicadas: **`FM_SoundStream`** (`updateStreamsThread`, `0xc3fd10`) e **`FM_SoundFx`** (`updateNonStreamingSoundsThread`, `0xc3fc60`). |
| **Instância de Voz** | `Sound` / `SoundOpenSL` (`0xc40060`..`0xc42a90`): `_platformCreate` (`0xc42470`), `_platformPlay` (`0xc417b0`), `_platformPause` (`0xc418e0`), `_platformStop` (`0xc41a00`), `_platformLoop` (`0xc42620`), `setPlayerVolume` (`0xc41c80`), `_platformSetPlayerVolume` (`0xc41d60`), `_platformSetPitch` (`0xc41ec0`), `reachedEndOfBuffer` (`0xc40060`), `_addPendingCall` (`0xc421e0`), `doAllSoundsPendingOperations` (`0xc426b0`) | Envolve um `SLObjectItf` (AudioPlayer) + suas 4 interfaces (`PLAY`, `VOLUME`, `PITCH`, `ANDROIDSIMPLEBUFFERQUEUE`). **Atenuação 3D é calculada em software pelo próprio motor** (`SoundOpenSL::moveTo` / `setVolume` → `SLVolumeItf::SetVolumeLevel`); `SL_IID_3DLOCATION` não é importada. |

---

## 2. Interface com o Sistema — Imports de OpenSL ES Realmente Usados (`C`)

Inspeção `llvm-nm -D -u liborigingame.so`: o binário importa **exatamente 6 símbolos** de OpenSL ES (e nenhum símbolo de OpenAL, AAudio ou AudioTrack):

1. `slCreateEngine` (função)
2. `SL_IID_ENGINE` (GUID)
3. `SL_IID_PLAY` (GUID)
4. `SL_IID_VOLUME` (GUID)
5. `SL_IID_PITCH` (GUID)
6. `SL_IID_ANDROIDSIMPLEBUFFERQUEUE` (GUID)

### Ordem de chamada e expectativas do motor (`C`)

1. **Inicialização (`SoundEngineOpenSL::SoundEngineOpenSL`, `0xc42fc0`):**
   - `slCreateEngine(&engineObj, 0, nullptr, 0, nullptr, nullptr)` — **não checa o código de retorno** (desreferencia `engineObj` imediatamente!).
   - `(*engineObj)->Realize(engineObj, SL_BOOLEAN_FALSE)` (`slot 0`).
   - `(*engineObj)->GetInterface(engineObj, SL_IID_ENGINE, &engineItf)` (`slot 3`).
   - `(*engineItf)->CreateOutputMix(engineItf, &mixObj, 1, &SL_IID_VOLUME, &reqFalse)` (`slot 7`).
   - `(*mixObj)->Realize(mixObj, SL_BOOLEAN_FALSE)`.
   - `(*mixObj)->GetInterface(mixObj, SL_IID_VOLUME, &mixVol)` — **opcional** (`0xc430af`: se retornar `!= 0`, zera o ponteiro e segue normalmente; confirmado em `run-T99kf.log`: `OpenSL GetInterface(kind 1, unknown iid ...) -> unsupported`).
2. **Criação de cada player (`SoundOpenSL::_platformCreate`, `0xc42470`):**
   - `(*engineItf)->CreateAudioPlayer(engineItf, &playerObj, &audioSrc, &audioSnk, 2, {SL_IID_VOLUME, SL_IID_ANDROIDSIMPLEBUFFERQUEUE}, {TRUE, TRUE})` (`slot 2`).
   - `(*playerObj)->Realize(playerObj, SL_BOOLEAN_FALSE)`.
   - `(*playerObj)->GetInterface(playerObj, SL_IID_PLAY, &playItf)` (`+0x50`).
   - `(*playerObj)->GetInterface(playerObj, SL_IID_VOLUME, &volItf)` (`+0x58`).
   - `(*playerObj)->GetInterface(playerObj, SL_IID_PITCH, &pitchItf)` (`+0x60`) — **ATENÇÃO (`C`):** embora `_platformCreate` trate falha zerando `+0x60`, `_platformSetPitch` (`0xc41f15`) **não checa se `+0x60 == NULL`** antes de desreferenciar! Portanto `SL_IID_PITCH` **deve** sempre retornar uma interface válida.
   - `(*playerObj)->GetInterface(playerObj, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &bqItf)` (`+0x40`).
   - `(*bqItf)->RegisterCallback(bqItf, bqPlayerCallback, this)` (`slot 3`, passando `SoundOpenSL*` como `pContext`).
3. **Reprodução, controle e término (`C`):**
   - `SLAndroidSimpleBufferQueueItf`: `Enqueue(self, pcmPtr, sizeBytes)` (`slot 0`), `Clear(self)` (`slot 1`), `GetState(self, &state)` (`slot 2`), `RegisterCallback(self, cb, ctx)` (`slot 3`).
   - `SLPlayItf`: `SetPlayState(self, state)` (`slot 0`: `1=STOPPED`, `2=PAUSED`, `3=PLAYING`), `GetPlayState(self, &state)` (`slot 1`).
   - `SLVolumeItf`: `SetVolumeLevel(self, SLmillibel)` (`slot 0`). Fórmula exata do motor (`0xc41c80`, `C`): `dB = (vol < 0.01f) ? -96.0f : 20.0f * log10f(vol)`, enviado como `int16_t(dB * 100.0f)` (`0 mB = 1.0`, `-9600 mB = silêncio`).
   - `SLPitchItf`: `SetPitch(self, SLpermille)` (`slot 0`). Fórmula exata (`0xc41f1c`, `C`): `int16_t(pitch * 1000.0f)` (`1000 = 1.0×`).
   - `SLObjectItf`: `Destroy(self)` (`slot 6`) quando o som é reciclado/coletado.
   - **Retornos esperados:** `0` (`SL_RESULT_SUCCESS`) em todas as chamadas válidas.

---

## 3. Como o Shim Atual Trata Esses Imports e Por Que o Jogo Funciona Sem Som (`C`)

- Em `loader-spike/src/shims.cpp:805-877` e `1197-1200`, existe um **stub silencioso completo** (criado na G3):
  - `sh_slCreateEngine`, `CreateOutputMix`, `CreateAudioPlayer`, `Realize`, `GetInterface` (para os 5 IIDs), `SetPlayState`, `Enqueue`, `Clear`, `RegisterCallback`, `SetVolumeLevel`, `SetPitch` retornam sempre `0` (`SL_RESULT_SUCCESS`) e guardam apenas estado mínimo em `SlObj`.
  - `sl_bq_enqueue` apenas incrementa o contador atômico `g_sl_enqueued` e **descarta o buffer sem invocar o callback registrado** (`RegisterCallback` é `sl_ok` no-op); `sl_bq_state` retorna sempre `{count=0, index=0}`.
  - `sl_obj_destroy` é no-op (objetos vazam intencionalmente no stub, mas em 92 s de sessão Hub+batalha em `T99kf` foram criados apenas **50** `SlObj` de players).
- **Por que o jogo roda estável sem som hoje (`C`):** `SoundEngineOpenSL` recebe ponteiros de interface válidos (evitando crash no construtor e em `_platformSetPitch`), os efeitos curtos são enfileirados e descartados sem bloquear, e os streams preenchem os 4 buffers iniciais e ficam ociosos (pois `reachedEndOfBuffer` nunca é chamado para liberar novos slots), sem jamais travar o laço principal de 60 FPS.

---

## 4. Formato dos Dados de Áudio (`C`)

- **Origem:** empacotados em `assets/pack/main.obb` (567 MB, armazenado dentro de `split_assets_main.config.astc.apk`), lidos pelo leitor OBB existente do carregador (`C`).
- **Decodificação:** feita **100% pelo próprio motor** via `ISoundLoader` (`C`):
  - **Streaming (música / ambientes longos):** arquivos `.ogg` decodificados por `libvorbis` embutida (`ov_info`, `ov_pcm_seek`, `ov_read` em `ISoundLoader::getAudioDataOgg`, `0xc3e990`).
  - **Efeitos curtos (SFX / UI):** `.wav` (`ISoundLoader::getAudioWavData`, `0xc3e170`) e/ou `.ogg` pré-decodificados para memória (`HeapMemory`) via `SoundDataOpenSL::set` (`0xc40cf0`).
- **Formato PCM entregue ao OpenSL ES (`SoundDataOpenSL::set` `0xc40d66` e `enqueueStreaming` `0xc40e89`, `C`):**
  - `formatType = SL_DATAFORMAT_PCM (2)`, `endianness = SL_BYTEORDER_LITTLEENDIAN (2)`.
  - **Canais:** `1` (mono, `channelMask = 0x4`) ou `2` (estéreo, `channelMask = 0x3`), conforme o arquivo.
  - **Profundidade:** `8 bits` (unsigned PCM) ou `16 bits` (signed PCM little-endian, padrão do Ogg/WAV) — `bitsPerSample == containerSize`.
  - **Taxa de amostragem:** repassada em **milliHz** (`sampleRate * 1000`, ex.: `44100000` para 44,1 kHz ou `22050000` para 22,05 kHz), vinda diretamente do cabeçalho do WAV/Ogg (`ov_info`).
  - **Tamanho dos buffers de streaming (`C`):** `ISoundLoader::getAudioDataOgg` (`0xc3e9e8`..`0xc3ea10`) lê **65.536 quadros PCM por bloco** (`chunkIndex << 16`, `bytes = channels << 17`): **128 KiB (mono 16-bit)** ou **256 KiB (estéreo 16-bit)** — equivalente a **~1,49 s por buffer** a 44,1 kHz!
  - **Taxas exatas de todos os arquivos individuais dentro do `main.obb`:** `ND` (formato proprietário do pacote interno; o mixer deve aceitar qualquer taxa padrão enviada em `SLDataFormat_PCM::samplesPerSec` via resampling linear/cubic para a taxa do dispositivo, ex. 48 kHz).

---

## 5. Modelo de Reprodução (`C`)

- **BufferQueue + Callback (`C`):** **Sim.** Todo player (stream ou SFX) usa `SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE` e registra `bqPlayerCallback(bqItf, SoundOpenSL*)` → `SoundOpenSL::reachedEndOfBuffer()` (`0xc40060`):
  - **Streams (`numBuffers = 4`, `0xc40e90`):** anel de 4 blocos de 65.536 quadros (~5,9 s de folga). Quando um bloco termina de tocar, o callback chama `reachedEndOfBuffer()`, que sob `ThreadLock` chama `free()` no bloco concluído, incrementa `availableBuffers` (`+0x1c4`) e avança `readIdx = (readIdx + 1) % 4` (`+0x1b8`). A thread `FM_SoundStream` acorda a cada 500 ms, decodifica os próximos blocos Ogg e chama `Enqueue()`. **Sem o callback disparar ao final de cada buffer, a música toca apenas os primeiros ~5,9 s e para!**
  - **SFX curtos (`numBuffers = 1`, `0xc40d6d`):** o PCM inteiro é enfileirado numa única chamada `Enqueue(pcmPtr, pcmSize)`. Ao terminar, `reachedEndOfBuffer()` marca `done = 1` (`+0x90`); se `looping` (`+0x36 != 0`) estiver ativo, o próprio callback chama `Clear()` e re-enfileira o mesmo `pcmPtr`/`pcmSize` para repetir sem corte!
- **Players simultâneos (`C`):**
  - Streams simultâneos: teto rígido de **8** no laço de `ISoundEngine::updateStreamsFromStreamThread` (`0xc38061`: `cmpl $0x8, %r15d`).
  - SFX simultâneos: gerenciados em pool por `SoundDataOpenSL`; na sessão de 92 s (`T99kf` Hub + batalha), o pico acumulado de criação foi **50 players** (`OpenSL object kind 2 created (#50)`). Um mixer com suporte a **64–128 vozes simultâneas** cobre batalhas pesadas com folga (`I`).

---

## 6. Opções de Implementação no PC — Custo, Risco e Recomendação

| Opção | Descrição | Custo | Risco | Prós / Contras |
|---|---|---|---|---|
| **(i) Subconjunto OpenSL ES próprio + mixer software + WASAPI direto** | Implementar os 6 símbolos + mixer float32 + resampler + pitch/volume + saída WASAPI shared mode event-driven (`IAudioClient` / `IMMNotificationClient`) em C++ puro Win32 (`ole32`/`avrt`). | **Médio–Alto** | **Médio** | Zero dependências externas, controle total de WAV dump e device switch; exige escrever e depurar boilerplate COM do WASAPI, formatos variados do dispositivo (float32/int16/canais) e reconexão em `AUDCLNT_E_DEVICE_INVALIDATED`. |
| **(ii) Camada intermediária de mixagem em software + saída Win32 simples (`waveOut` / XAudio2)** | Mesmo mixer OpenSL próprio + backend `waveOut` (WinMM) ou XAudio2. | **Médio** | **Médio** | `waveOut` é trivial mas tem latência maior (~60–100 ms) e tratamento fraco de troca de dispositivo; XAudio2 exige redistribuível ou SDK específico no MinGW. |
| **(iii) Shim OpenSL ES próprio + mixer leve + `miniaudio.h` só como backend de saída** *(**RECOMENDADA**)* | Manter nosso shim OpenSL ES + mixer de vozes em `src/audio_opensl.cpp`, usando **`miniaudio.h`** (header único C, **Public Domain / MIT-0**, sem dependências externas além das DLLs padrão do Windows) **apenas** para abrir o dispositivo WASAPI shared mode, entregar o callback de saída float32 estéreo 48 kHz e tratar automaticamente hot-plug/troca de dispositivo e modo mudo/null! | **Barato–Médio** | **Baixo** | Licença **MIT-0 / Unlicense (Public Domain)**, 1 arquivo `.h`, compila direto no `llvm-mingw` atual sem instalar nada, suporta WASAPI nativo + fallback `ma_backend_null` (sem dispositivo de áudio = mudo sem travar) + `ma_device_notification` para troca de fone/dispositivo + nosso mixer continua 100% sob nosso controle para gravar WAV determinístico nos testes automatizados! |

**Recomendação:** **Opção (iii)** — shim OpenSL ES próprio + mixer software de ~300–400 linhas + `miniaudio.h` (MIT-0 / Public Domain) exclusivamente como backend WASAPI/null. Combina o controle total sobre o subconjunto de 6 símbolos do OpenSL ES (incluindo dump WAV para testes sem áudio físico) com a robustez testada em produção do backend WASAPI do `miniaudio` para hot-plug e dispositivos ausentes.

---

## 7. Controles do Jogo, Pausa, Perda de Foco e Minimização (`C` / `I`)

- **Ciclo de vida G10.1 já existente (`C`):**
  - Ao **minimizar** (`platform.cpp:1269` → `loader.cpp:1337`), o carregador já entrega `onWindowFocusChanged(0)`, `onPause` e `onStop`, e segura o loop de quadros até restaurar (`onStart`, `onResume`, `onWindowFocusChanged(1)`).
  - No motor (`C`): `SoundManager::onMinimize` (`0xc37440`) chama `SoundManager::pauseSoundManager()` e `SoundManager::onMaximize` (`0xc37460`) chama `SoundManager::resumeSoundManager()`. Além disso, ambas as threads (`FM_SoundStream` e `FM_SoundFx`) verificam `OriginApplication::isMinimized()` e pausam seu trabalho enquanto minimizado.
  - **Mudo ao minimizar (`I`):** como o mixer roda em thread própria de áudio (WASAPI) mesmo com o loop de quadros segurado pela G10.1, basta um sinal atômico `g_audio_muted_bg` (ativado em `SIZE_MINIMIZED` e, opcionalmente configurável, em perda de foco) que **zera o ganho de saída e pausa o avanço das vozes** no mixer (com fade curto de ~10 ms para evitar estalo/clique) enquanto a janela estiver minimizada. Assim, nenhum buffer continua consumindo ou repetindo áudio em segundo plano.
- **Volume e mudo do jogo (`C`):** o jogo já envia o volume final (incluindo toggle `Sound`/`Music` OFF → `0.0f` → `-9600 mB`) via `SLVolumeItf::SetVolumeLevel` em cada voz.

---

## 8. Latência, Threads e Segurança Contra Travamento (`C` / `I`)

- **Threads que chamam OpenSL no motor (`C`):**
  1. **Thread do jogo** (criação de streams/música e comandos diretos);
  2. **`FM_SoundStream`** (`0xc3fd10`, acorda a cada 500 ms para decodificar Ogg e chamar `Enqueue`);
  3. **`FM_SoundFx`** (`0xc3fc60`, executa `SoundOpenSL::doAllSoundsPendingOperations()` para criar/tocar/parar/ajustar volume/pitch de SFX).
- **Thread que deve disparar `bqPlayerCallback` (`C` / `I`):**
  - **NUNCA** disparar o callback do motor dentro do callback de tempo real do WASAPI! O `reachedEndOfBuffer()` chama `ThreadLock::lock()`, `free()` e (em sons em loop) `Clear()` + `Enqueue()`, o que poderia causar contenção de lock ou glitch no stream WASAPI.
  - **Arquitetura segura:** o callback do WASAPI apenas lê/mixa os buffers ativos em `float32` (com `try_lock` ou fila lock-free/mutex ultracurto de cópia de ponteiros) e, quando uma voz termina um buffer, posta `(player, callback, context)` numa **fila de callbacks concluídos** consumida por uma **thread leve de despacho (`FM_AudioCb`)**.
  - **Risco ao loop de 60 FPS:** **zero**, pois nenhuma chamada OpenSL (`Enqueue`, `SetPlayState`, `SetVolumeLevel`, `SetPitch`) bloqueia esperando o hardware de áudio.
  - **Tamanho de buffer seguro (`I`):** **20 ms** (~960 quadros a 48 kHz, 2 períodos WASAPI = ~40 ms totais). Imperceptível para tiros/UI em PC e imune a *underruns* mesmo durante picos de carregamento de textura/ASTC.

---

## 9. Troca de Dispositivo e Dispositivo Ausente (`I`)

- **Dispositivo ausente (ex.: PC sem caixa/fone, RDP sem áudio, ambiente de teste headless):**
  - Se o WASAPI não encontrar endpoint de saída, o backend cai automaticamente para um **relógio interno/null** (em `miniaudio`, `ma_backend_null` ou thread temporizada de 20 ms) que continua consumindo os buffers no tempo real (1:1) e disparando `bqPlayerCallback` normalmente. O jogo nunca trava, nunca vaza memória de buffers não liberados e continua mudo de forma limpa.
- **Troca de dispositivo em execução (conectar/desconectar fone USB/Bluetooth/P2):**
  - Com WASAPI shared mode + `miniaudio` (`MA_WASAPI_NOTIFICATION` / auto-reroute nativo do Windows 10/11 em shared mode + fallback de reinicialização assíncrona em erro `AUDCLNT_E_DEVICE_INVALIDATED`), a troca de endpoint ocorre **na thread de áudio**, mantendo todas as vozes/estados do mixer intactos — sem notificar nem reiniciar o OpenSL do motor.

---

## 10. Como Testar Sem Som Físico (Verificação Automática) (`I`)

Proposta de modo de teste acionado apenas por flag/env (ex.: `--audio-wav <caminho.wav>`), **sem alterar gameplay nem perfil real**:

1. **Gravação da saída mixada em WAV (48 kHz, 16-bit estéreo):** o próprio mixer escreve os quadros mixados no WAV (em paralelo à saída WASAPI ou em modo `--audio-null` silencioso para testes sem foco).
2. **Métricas automáticas sobre o WAV gerado (script PowerShell/Python):**
   - **Nível RMS e pico (dBFS):** comprovar que há sinal real (`RMS > -40 dBFS`, não-zero) no menu principal (música) e em batalha (tiros/ambiente), e **silêncio exato (`RMS == -inf`, pico `0`)** quando `SOUND VOLUME = 0` + `MUSIC VOLUME = 0` ou durante a janela minimizada.
   - **Sincronia de relógio:** comparar a duração de áudio gerado (`total_frames / 48000`) contra o tempo real da sessão (tolerância `±3%`), verificando ausência de aceleração (drift positivo), engasgo (*underrun*) ou atraso.
   - **Comparação com a trilha real do jogo:** conferir que múltiplos blocos Ogg consecutivos (> 6 s, ultrapassando o primeiro bloco de 1,49 s e o anel de 4 buffers de 5,9 s) são consumidos com callbacks crescentes (`bq_callbacks > 4`), provando streaming contínuo da música real sem corte nem repetição quebrada.
   - **Contadores no log:** `players_created`, `players_destroyed` (sem vazamento), `bq_enqueued`, `bq_callbacks`, `underruns`, `peak_active_voices`, `device_switches`.

---

## 11. Interação com a G9.9c (`SOUND VOLUME` e `MUSIC VOLUME`) (`C`)

- **Confirmado (`C`) em `src/g99.cpp:227-390`:**
  - Os sliders da G9.9c escrevem diretamente em `SoundManager::globalSoundVolume` (`GB + 0x16f8654`) e `SoundManager::globalStreamVolume` (`GB + 0x16f8658`), chamam `SoundManager::updateGlobalVolume()` (`0xc3dee0`) ao vivo e persistem em `[audio]` do `startup.ini` (`sound_volume`, `music_volume`, sem tocar no `data.fm`).
  - `SoundManager::updateGlobalVolume()` percorre todos os `Sound` ativos e atualiza `SoundOpenSL::setPlayerVolume()` → `SLVolumeItf::SetVolumeLevel(SLmillibel)` (`C`).
- **O que falta para ter efeito audível:** **apenas implementar o mixer OpenSL ES** aplicando o ganho `powf(10.0f, millibel / 2000.0f)` (com `<= -9000 mB` → `0.0f`) em cada voz durante a mixagem! Nenhuma mudança adicional na G9.9c é necessária.

---

## 12. Modo Diretor (G9.9k) e Pausa de Batalha (`C`)

- **O que o jogo faz hoje em `GamePauseWindow::pause()` (`0x11289a0`, `C`):**
  1. `Object::set("paused", 1)`
  2. `Effect::pauseAll(bool, bool)` (`0x1128a1e`)
  3. `GameObjects::pause()` (`0x1128a23`)
  4. **`SoundManager::pauseDelayedSounds(-1)`** (`0x1128a2d`) — pausa apenas sons agendados com atraso (`playDelayed`).
  5. `Animator::pauseAnimsByName("pause")` (`0x1128a48`)
  6. `Delay::pauseDelaysTo(...)` (`0x1128a93`)
- **Consequência (`C`):** `GamePauseWindow::pause()` **não** chama `SoundManager::pauseSoundManager()` nem `pauseAll()` — música de batalha, ambiente e sons já em curso continuam tocando (o que permite cliques de UI em Opções funcionarem normalmente), enquanto novos tiros/explosões cessam porque os objetos de batalha estão congelados.
- **Para o Modo Diretor (G9.9k):** como o `P`/`F8` usa exatamente `GamePauseWindow::pause()`/`unpause()`, ele herdará o mesmo comportamento natural (música continua, batalha silencia novos disparos). Se no futuro o usuário quiser um mudo específico ao pausar no Modo Diretor, isso pode ser avaliado separadamente — nada será alterado agora.

---

## 13. Plano de Subetapas Proposto para a G10.3 (com Critérios de Aceite)

| Subetapa | Escopo | Critério de Aceite |
|---|---|---|
| **G10.3a — Core OpenSL ES + Mixer + Saída WASAPI (`miniaudio`) + Modo WAV de Teste** | Implementar `src/audio_opensl.cpp` (os 6 símbolos, `Destroy` sem vazamento, resampling 8/16-bit mono/estéreo para 48 kHz float32, pitch, volume em millibels, fila de callbacks em thread própria, backend `miniaudio` WASAPI + fallback null + `--audio-wav`). | Build própria (`g103a.exe`); teste automático sem foco gera WAV do Hub (> 8 s, > 4 callbacks de stream) com música real audível (`RMS > -40 dBFS`), relógio dentro de `±3%`, `underruns = 0`, `exit 0`; **música do menu audível no teste físico**. |
| **G10.3b — Batalha, Efeitos 3D, Pitch e Integração com Sliders G9.9c** | Validar múltiplos SFX simultâneos em batalha (tiros, explosões, passos, UI, pitch, looping, atenuação 3D) e comprovar que `SOUND VOLUME` e `MUSIC VOLUME` (G9.9c) controlam os canais de forma independente e chegam a silêncio em `0%`. | WAV de batalha com picos sincronizados aos disparos, `SOUND=0%` silencia SFX mantendo música e `MUSIC=0%` silencia música mantendo SFX; **efeitos de batalha sincronizados e sliders funcionais no teste físico**. |
| **G10.3c — Ciclo de Vida (Minimizar/Foco) e Robustez de Dispositivos** | Integrar mudo/pausa limpa com fade de 10 ms ao minimizar (G10.1), testar `--audio-null` (sem dispositivo) e troca de dispositivo de áudio (fone conectado/desconectado) sem travar nem dessincronizar. | WAV mostra silêncio exato durante minimização e retomada limpa ao restaurar; modo sem dispositivo roda sem travar nem vazar memória; **troca de dispositivo e minimizar/restaurar aprovados no teste físico**. |

---

## 14. O Que NÃO Foi Testado e Riscos Restantes

- **Não testado nesta etapa (somente leitura):** nenhuma execução de áudio real, nenhuma medição de latência WASAPI em hardware, nem inspeção da taxa de amostragem de todos os arquivos dentro do `main.obb` (formato proprietário do pacote; coberto por resampling dinâmico a partir de `SLDataFormat_PCM::samplesPerSec`).
- **Riscos restantes para a G10.3:**
  - **Estouro/clipping na mixagem** em batalhas com muitos tiros simultâneos → mitigar com ganho master conservador + *soft limiter* (`tanhf`) na saída do mixer.
  - **Corrida de memória em `Destroy()` vs. `bqPlayerCallback`:** o motor pode destruir um `SoundOpenSL` enquanto um buffer está tocando → o mixer deve cancelar callbacks pendentes do objeto antes de completar `Destroy()`.
  - **Pitch dinâmico em streams:** embora incomum em música, o resampler por voz (acumulador de fase fracionário `double`) suporta `SetPitch` tanto em SFX quanto em streams sem custo extra.

---

## 15. Integridade

- Nenhum arquivo de código do carregador foi modificado; nenhuma build foi gerada; nenhum jogo foi aberto; nenhum commit, push ou upload.
- Hashes conferidos antes e depois: `kroma-studio` **28/28 OK**; protegidos **126/128 OK** (apenas `run/data/internal/data.fm` e `run/controls.ini` já alterados pelos testes físicos anteriores do usuário).
