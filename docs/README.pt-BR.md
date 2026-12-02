# xboxrecomp (fork with game ports)

[English](../README.md) | **Português (Brasil)**

**Download:** [Windows](https://github.com/batatinhafcbatatinha-pixel/xboxrecomp/releases/latest/download/xboxrecomp-windows.zip) (código-fonte + `Launcher.exe`: descompacte e abra `Launcher.exe`) · [Linux](https://github.com/batatinhafcbatatinha-pixel/xboxrecomp/releases/latest/download/xboxrecomp-linux.zip) · [macOS](https://github.com/batatinhafcbatatinha-pixel/xboxrecomp/releases/latest/download/xboxrecomp-macos.zip) (só código-fonte, quebras de linha LF, sem launcher: compile como diz [GETTING_STARTED.md](GETTING_STARTED.md)).

Fork do [sp00nznet/xboxrecomp](https://github.com/sp00nznet/xboxrecomp) (v0.18.0) com ports nativos para PC de jogos do
Xbox original em [`games/`](../games/) e um launcher que compila e inicia esses jogos a partir do **seu próprio disco**. Nenhum conteúdo de jogo (imagem
de disco, executável, dados ou código gerado) está neste repositório.

## Como jogar

Windows 10/11 x64. Cerca de 10 GB livres e de 20 a 60 minutos para a primeira compilação de um jogo.

1. Obtenha este repositório, de um destes jeitos:
   - `git clone --recurse-submodules https://github.com/batatinhafcbatatinha-pixel/xboxrecomp.git`, ou
   - **Code > Download ZIP** e descompacte, ou
   - só o [`Launcher.exe`](https://github.com/batatinhafcbatatinha-pixel/port-installer/releases/latest/download/Launcher.exe):
     execute, escolha xboxrecomp e uma pasta, e ele baixa este repositório lá.
2. Execute **`Launcher.cmd`** (na primeira vez ele baixa o `Launcher.exe` das
   [releases do port-installer](https://github.com/batatinhafcbatatinha-pixel/port-installer/releases)).
3. Clique em **CHOOSE ISO...** e escolha a imagem do seu disco (XISO ou `.iso` Redump completa). O jogo é reconhecido pelo `default.xbe`.
4. Confirme **Install**. O launcher instala o que estiver faltando (Python, Visual Studio C++ Build Tools, LLVM/Clang, CMake,
   Ninja), copia e confere os arquivos do jogo, traduz o código do jogo e o compila. Etapas já concluídas são puladas na próxima
   vez. Log: aba **Install** e `games/<game>/setup-log.txt`.
5. **PLAY**. **PC settings** no launcher, ou o menu F1 dentro do jogo: modo de vídeo, monitor, taxa de atualização, V-Sync,
   limite de quadros, resolução, controles, idioma, volume.

| Jogo | Disco | Estado |
| --- | --- | --- |
| [FIFA Street](../games/street1/) | Xbox, USA e Europa | jogável |
| [FIFA Street 2](../games/street2/) | Xbox, USA | jogável |
| [Black](../games/black/) | Xbox, USA | jogável |
| [Mortal Kombat: Armageddon](../games/mka/) | Xbox, USA | trabalho inicial, ainda não está no launcher |

Estes discos exatos têm um perfil (conferido por SHA-256, veja o `games/<game>/installer.json` de cada um).

**Qualquer outro disco de Xbox** passa pelo caminho genérico ([`tools/xboxport`](../tools/xboxport/xboxport.py)): o launcher
o mostra como **BUILD (GENERIC)** e executa as mesmas etapas para todo jogo, sem código específico do jogo. Ele analisa o
`default.xbe`, traduz o jogo inteiro (incluindo suas próprias bibliotecas Direct3D e DirectSound) e compila com
llvm-mingw (sem precisar do Visual Studio) contra o runtime deste toolkit, cujos NV2A e APU emulados fazem o papel dos
chips gráfico e de som do console. As funções que a análise não encontra são registradas enquanto você joga
(`observed/missing_code.txt`) e traduzidas na build seguinte (`tools.seed_from_log` confere cada uma). Jogos sem
perfil podem não funcionar ou parar em algum ponto. Testado até agora: Black (USA) inicia, executa o kernel, a configuração de memória, APU e NV2A
e o código do jogo, e então para em funções que a primeira análise não encontrou; é isso que a próxima build aprende.

## Mais

Diferenças em relação ao upstream e como compilar: [DEVELOPING.md](DEVELOPING.md).

## Capturas de tela

Cada port no ponto mais avançado que alcança hoje.

<table>
  <tr>
    <td align="center" width="50%">
      <img src="screenshots/street1.jpg" alt="FIFA Street" width="100%"><br>
      <b>FIFA Street</b><br>
      <sub>Xbox &middot; uma partida, Inglaterra contra Brasil</sub>
    </td>
    <td align="center" width="50%">
      <img src="screenshots/street2.jpg" alt="FIFA Street 2" width="100%"><br>
      <b>FIFA Street 2</b><br>
      <sub>Xbox &middot; uma partida, Brasil contra Inglaterra</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="screenshots/black.jpg" alt="Black" width="100%"><br>
      <b>Black</b><br>
      <sub>Xbox &middot; missão 1, Veblensk</sub>
    </td>
    <td align="center" width="50%">
      <img src="screenshots/mka.jpg" alt="Mortal Kombat: Armageddon" width="100%"><br>
      <b>Mortal Kombat: Armageddon</b><br>
      <sub>Xbox &middot; uma luta, Scorpion contra Dairou</sub>
    </td>
  </tr>
</table>

## Upstream

Este repositório é um fork do [sp00nznet/xboxrecomp](https://github.com/sp00nznet/xboxrecomp); a documentação dele (pipeline, runtime, ferramentas) está
no README desse projeto e em `docs/`. A licença e os créditos originais continuam valendo sem alteração.

## Licença

O código próprio do repositório está sob a licença MIT ([LICENSE](../LICENSE)). Ele também inclui código do xemu sob
LGPL-2.1-or-later e, em `src/apu/dsp/`, um interpretador de DSP sob GPL-2.0-or-later (arquivos, autores e revisão
em [NOTICE](../NOTICE) e `src/apu/dsp/UPSTREAM.md`). **Um binário que linka a biblioteca de processamento de áudio (`xbox_apu`) e, com ela,
esse interpretador, é distribuído sob GPL-2.0-or-later**; os termos MIT sozinhos valem apenas para uma build sem
`src/apu/dsp/interp`.
