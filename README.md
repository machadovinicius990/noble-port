# Noble Port

> **Aviso importante — Versão de teste (rc1):**
>
> Versão de teste (rc1): testada apenas no computador do desenvolvedor e em ambientes isolados automatizados; ainda não verificada em um PC Windows limpo. Pode faltar dependência, áudio e vídeo podem se comportar de forma diferente, e alguns controles (como o atalho V do melee) não foram confirmados em combate real. Se falhar, abra um relato com a versão do Windows, a placa de vídeo e a mensagem de erro. Use por sua conta e risco.
>
> *Test release (rc1): tested only on the developer's computer and in isolated automated environments; not yet verified on a clean Windows PC. Dependencies may be missing, audio and video may behave differently, and some controls (such as the V melee shortcut) have not been confirmed in live combat. If it fails, open a report with your Windows version, graphics card, and the error message. Use at your own risk.*

Port não oficial de PC para *Noblemen: 1896* (versão Android **1.04.10** x86_64) no Windows 10/11 x64.  
Repositório: https://github.com/machadovinicius990/noble-port

> **Aviso de segurança (Windows SmartScreen / antivírus):** como o executável `NoblePort.exe` é novo e não possui assinatura digital paga, o Windows SmartScreen ou alguns antivírus podem exibir um aviso na primeira execução. Você pode conferir a integridade do ZIP e do `NoblePort.exe` usando o arquivo `SHA256SUMS` que acompanha o pacote.

> **O que NÃO está incluso:** este projeto **não contém e não distribui** nenhum arquivo do jogo original (`liborigingame.so`, APKs, OBBs, texturas, modelos, sons ou textos), **não contém cheats nem modificações de jogabilidade**, e não é afiliado nem endossado pela Foursaken Media. As DLLs do ANGLE acompanham o pacote de lançamento (`angle/`), mas não ficam no repositório de código-fonte. Você precisa possuir uma cópia legítima do jogo original (versão **1.04.10**) e copiar os próprios APKs.

## Requisitos

- **Sistema:** Windows 10 ou Windows 11 (64 bits, x64) com GPU compatível com Direct3D 11 (`d3dcompiler_47.dll` nativa do sistema).
- **Arquivos do jogo (fornecidos por você):** cópia legítima de *Noblemen: 1896* **v1.04.10** (`versionCode 104100`), com os 3 APKs abaixo:
  - `split_config.x86_64.apk` (ou `liborigingame.so` x86_64 solto)
  - `split_assets_main.config.astc.apk`
  - `split_assets_patch.config.astc.apk`
- **ANGLE (fornecido no pacote):** `libEGL.dll` e `libGLESv2.dll` dentro de `angle/` ao lado do `NoblePort.exe`.
- **Para compilar do código-fonte (opcional):** `llvm-mingw` (`x86_64-w64-mingw32-clang++` e `windres`) e o código-fonte do `astc-encoder` `5.4.0` em `host/dependencies/astc-encoder-5.4.0/Source/`.

## Onde colocar os arquivos do jogo e do ANGLE

Ao lado do `NoblePort.exe`:

1. Copie os 3 APKs da versão **1.04.10** para dentro da pasta `PUT GAME FILES HERE/` (veja o [`README.txt`](loader-spike/PUT%20GAME%20FILES%20HERE/README.txt) dentro dela; você também pode usar `--game-dir <pasta>`).
2. Confirme que a pasta `angle/` ao lado do `NoblePort.exe` contém `libEGL.dll` e `libGLESv2.dll`.
3. Se faltar algum arquivo ou se a versão não for a `1.04.10`, o port exibirá uma única janela informando exatamente o que falta ou diverge.

## Como compilar o Noble Port

No **PowerShell**:

```powershell
git clone https://github.com/machadovinicius990/noble-port.git
cd noble-port\loader-spike
.\build.ps1
```

Se `llvm-mingw` não estiver no `PATH`, passe `-LlvmMingwBin "<caminho>\bin"` ou defina `$env:LLVM_MINGW_BIN`. O script gera `build\NoblePort.exe`.

## Estrutura do pacote (`NoblePort-v0.1.0-rc1-win64.zip`)

- `NoblePort.exe` — executável do port
- `angle/` — `libEGL.dll`, `libGLESv2.dll` e pasta `licenses/`
- `PUT GAME FILES HERE/` — pasta vazia (só `README.txt`) onde você coloca os APKs do seu jogo
- `README.md`, `DISCLAIMER.md`, `LICENSE`, `THIRD_PARTY_NOTICES.md`, `CHANGELOG.md`

## Aviso legal

Este é um projeto de fã, não oficial e sem fins lucrativos. Ele não é afiliado, patrocinado nem endossado pela Foursaken Media nem por nenhum detentor de direitos de *Noblemen: 1896*.

*Noblemen: 1896*, seu nome, seus gráficos, sons, código e demais materiais pertencem aos seus respectivos detentores de direitos. Todas as marcas citadas pertencem aos seus donos.

Este projeto não contém, não distribui e não inclui nenhum arquivo do jogo, e não contém cheats nem modificações de jogabilidade. Para usá-lo, você precisa ter uma cópia legítima do jogo, obtida por você, e colocar os arquivos dele na pasta indicada. Este projeto não serve para pirataria nem a incentiva.

O código original deste projeto está dedicado ao domínio público sob a CC0 1.0 Universal (CC0-1.0). Isso não se aplica ao jogo nem aos componentes de terceiros, que mantêm suas próprias licenças, listadas em [`THIRD_PARTY_NOTICES.md`](loader-spike/THIRD_PARTY_NOTICES.md). Entre eles está o ANGLE (Google), distribuído sob licença BSD.

O software é fornecido "como está", sem garantia de qualquer tipo. Você o usa por sua conta e risco.

## Créditos e licença

- **Noble Port — criado por Menom of Sparta**, com o código deste projeto distribuído sob a **CC0 1.0 Universal** (domínio público, sem exigência de atribuição; ver [`LICENSE`](LICENSE)).
- O jogo *Noblemen: 1896*, seus arquivos, APKs e marca pertencem à **Foursaken Media** e **NÃO** são cobertos pela CC0-1.0.
- Este projeto não é afiliado nem endossado pela Foursaken Media.
- Este projeto não inclui arquivos do jogo. É necessário possuir uma cópia legítima de *Noblemen: 1896* para utilizá-lo.
- Os componentes de terceiros mantêm suas próprias licenças — entre eles **ANGLE** (BSD) e **astc-encoder** (Apache 2.0) — conforme [`THIRD_PARTY_NOTICES.md`](loader-spike/THIRD_PARTY_NOTICES.md).

## Agradecimentos

- Desenvolvimento assistido por Claude (Anthropic) e Gemini (Google), usados como ferramentas de apoio em análise, código e documentação.
