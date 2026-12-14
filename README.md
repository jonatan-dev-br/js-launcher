# JS LAUNCHER

Launcher homebrew para **PS4** escrito em **C** (SDL2 + OpenOrbis Toolchain).
Mostra todos os jogos e apps instalados com capas, e você abre qualquer um direto pelo controle.

![preview](preview.png)

> Prévia gerada no PC com ícones de exemplo.

## Destaques

- **4 interfaces (skins)**: Vision, Classic, Retro e Glass, cada uma com cor de destaque, intensidade de animação e tamanho das capas configuráveis
- **Fundos animados** e efeitos (`fx.c`)
- **Biblioteca** com os apps de `/user/app`, nome e versão lidos do `param.sfo` e ícones carregados aos poucos
- Telas de **Gerenciador PKG**, **DLC Manager**, **Updates Manager** e **Storage Manager**
- **Configurações salvas** em `/data/JSLauncher`
- **Simulador no PC** (`tools/platform_host.c`): roda a interface com SDL2 usando o teclado como controle

## Requisitos

- PS4 desbloqueado com **GoldHEN** (o app pede ao GoldHEN para sair da sandbox e conseguir listar os apps)
- No PC (Windows):
  - LLVM (clang + lld) no PATH
  - .NET Core 3.0 Runtime
  - [OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) com a variável `OO_PS4_TOOLCHAIN` definida

## Como compilar

Abra um terminal na pasta do projeto e rode:

```
build.bat
```

O pacote é gerado em `build\`. Na primeira vez, o script copia `libc.prx`, `libSceFios2.prx` e `right.sprx` do sample SDL2 do toolchain.

## Como instalar

Copie o `.pkg` para o PS4 (pendrive em FAT32/exFAT ou instalador pela rede) e instale pelo *Package Installer* do Debug Settings ou pelo GoldHEN.

## Estrutura

```
src/
├── main.c           loop principal
├── core.c           estado, páginas e configurações
├── pages.c          Biblioteca, gerenciadores e Configurações
├── skin_*.c         as 4 interfaces
├── gfx.c / fx.c     desenho, texto e efeitos
├── apps.c           leitura de /user/app e do param.sfo
├── sysinfo.c        informações do sistema e armazenamento
├── platform_ps4.c   camada específica do PS4
└── jailbreak.c      saída da sandbox via GoldHEN
tools/platform_host.c  simulador no PC
assets/              fontes (licenças OFL / DejaVu) e imagens
```

## Créditos

- [GoldHEN Plugins SDK](https://github.com/GoldHEN/GoldHEN_Plugins_SDK) (comandos de jailbreak)
- [stb_image](https://github.com/nothings/stb) (domínio público / MIT)
- Fontes Inter, Barlow, Exo 2, Silkscreen (SIL OFL) e DejaVu Sans
