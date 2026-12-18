# Changelog — Noble Port

## [0.1.0-rc1] — 2026-12-18

> **Aviso:** versão de teste (rc1) ainda não verificada em um PC Windows limpo; pode haver dependência faltando ou diferenças de áudio/vídeo, e controles como `V` (melee) ainda não foram confirmados em combate real. Como o executável não é assinado, o Windows SmartScreen/antivírus podem avisar (confira com `SHA256SUMS`). Use por sua conta e risco. / *Test release (rc1) not yet verified on a clean Windows PC; use at your own risk.*

Primeiro pacote candidato de release para Windows x64 (`NoblePort.exe`, projeto renomeado de **Noble Loader** / `NobleLoader.exe`, anteriormente `release.exe`).

### Principais recursos
- Port não oficial de PC para *Noblemen: 1896* (v1.04.10), sem arquivos do jogo, sem cheats e sem modificações de jogabilidade.
- Carregamento direto de `lib/x86_64/liborigingame.so` em memória a partir de `split_config.x86_64.apk`, sem extração para disco, com validação de versão (`1.04.10`) e SHA-256.
- Renderização OpenGL ES 3.0 via ANGLE (`libEGL.dll` / `libGLESv2.dll`, backend Direct3D 11) compilado do código-fonte e incluído na pasta `angle/`.
- Decodificação de texturas ASTC em CPU (`astc-encoder`) com upload para GPU.
- Áudio via `miniaudio` (WASAPI no Windows), com suporte a `--audio-null`.
- Controles de teclado e mouse para PC (`run/controls.ini`), incluindo atalhos contextuais do modo Auto Battle (`Z`, `A`, `D`, `S`, `SHIFT`), `V` para engajar melee e menu de edição de botões.
- Configuração gráfica (`run/graphics.ini`) aplicando valores máximos apenas em perfis novos (sem sobrescrever perfis existentes).
- Verificação prévia de arquivos obrigatórios (`PUT GAME FILES HERE/` e `angle/`) com janela única de diagnóstico em português e `--game-dir`.
- Script de compilação externo (`loader-spike/build.ps1`) sem caminhos fixos pessoais.
- Documentação pública (`README.md`, `DISCLAIMER.md`, `LICENSE` Unlicense, `THIRD_PARTY_NOTICES.md`).

### Limitações conhecidas
- A caixa de edição do nome (`showKeyboard`) é uma janela nativa do Windows (`EDIT` + OK/Cancelar), simples e sem o visual do jogo.
- A ação `V` (`melee_engage`, ícone das espadas) ainda não foi confirmada em combate real.
- O pacote foi testado apenas em uma máquina Windows (do desenvolvedor) e em ambientes isolados automatizados; ainda não foi verificado em um PC Windows limpo.
