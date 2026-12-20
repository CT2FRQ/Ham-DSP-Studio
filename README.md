# Ham DSP Studio

Real-time noise reduction for any radio, on a Windows PC. It takes the audio from any radio or SDR (sound card or virtual cable), cleans it and sends it to your speakers or to another program. Made for radios that lack these filters.

By CT2FRQ. Formerly called NR DSP Studio.

![Ham DSP Studio main window: input and output spectrum, audio chain and the NR5+ controls](docs/screenshot.png)

*Versão em português mais abaixo.*

## Filters

| Filter | Origin | Use |
|---|---|---|
| NR + ANF | WDSP (LMS) | Steady noise and carriers |
| NR2+ | WDSP EMNR (NR2) with an optional second pass | Speech in steady noise; medium and strong signals |
| NR3 | RNNoise | Speech; needs 48 kHz |
| NR4 | libspecbleach | Adaptive background noise |
| NR5 | WDSP neural net, as in Thetis | Reference, to compare with NR5+ |
| NR5+ | NR5 with more controls and a memory fix | Weak signals |

Also: AUTO switching between two filters by signal-to-noise ratio, automatic and manual notch, SSB tuning correction (manual or automatic, from the audio alone), adaptive noise blanker for repetitive clicks, AGC, RX leveler, gate, IN/OUT recording to WAV, FLAC or MP3, and spectrum displays.

## Requirements

- Windows 10 or 11, 64-bit (x64). Does not run on 32-bit Windows.
- Any 64-bit Intel or AMD processor. NR5 and NR5+ use AVX2 when available and SSE2 otherwise.
- Windows on ARM may work through x64 emulation, but it has not been tested.

## Use

1. Download the ZIP from **Releases**, unzip it anywhere and run `HamDSPStudio.exe`.
2. Choose the driver, then the input (where the radio audio arrives) and the output.
3. Click **Start audio** and pick a filter.

If audio does not start, Windows may be blocking the microphone. This also applies to virtual cables: Settings → Privacy & security → Microphone.

Settings are kept in `Documents\Ham DSP Studio`, shared by every version.

Once a day the program asks GitHub whether there is a newer release (no personal data is sent). When there is, the version at the top of the window turns red; click it to open the release page. This can be turned off in Settings → General.

## Build

Windows x64, Visual Studio with C++ and Qt 6.12 (`msvc2022_64`). Run `COMPILAR.cmd`. For another Qt folder, set `QT_DIR` first. The program ends up in `Ham-DSP-Studio`. `FAZER_ZIP.cmd` makes the release ZIP.

The modern NR3 models (`rnnoise_weights_*.bin`) are not included. Without them the classic NR3 still works.

## Credits and licence

Full list with authors, licences and links: [CREDITS.md](CREDITS.md). WDSP, including NR2 and NR5: Warren Pratt, NR0V. Thetis: Richard Samphire, MW0LGE, and the OpenHPSDR team. RNNoise: Jean-Marc Valin and Xiph.Org. libspecbleach: Luciano Dato. PortAudio, FFTW, FLAC, LAME and Qt: their authors.

GPL-3.0-or-later for the distributed program. Details in `LICENCA_DO_PROJETO.txt` and the `Licencas` folder. WDSP's `nnet.c` was modified in this project; the change is marked in the file.

Changes: [CHANGELOG.md](CHANGELOG.md) (in Portuguese).

---

# Ham DSP Studio (português)

Redução de ruído para rádio, no PC com Windows. Recebe o áudio de qualquer rádio ou SDR (placa de som ou cabo virtual), limpa-o e envia-o para as colunas ou para outro programa. Feito para rádios que não têm estes filtros.

Por CT2FRQ. Antes chamava-se NR DSP Studio.

## Filtros

| Filtro | Origem | Uso |
|---|---|---|
| NR + ANF | WDSP (LMS) | Ruído contínuo e portadoras |
| NR2+ | NR2 do WDSP com segunda passagem opcional | Voz com ruído estável; sinais médios e fortes |
| NR3 | RNNoise | Voz; exige 48 kHz |
| NR4 | libspecbleach | Ruído de fundo adaptativo |
| NR5 | Rede neural do WDSP, igual ao Thetis | Referência, para comparar com o NR5+ |
| NR5+ | NR5 com mais controlos e memória corrigida | Sinais fracos. Ver [controlos do NR5 e NR5+](docs/CONTROLOS_NR5_NR6.md) |

Inclui também: troca automática entre dois filtros pela relação sinal/ruído (AUTO), notch automático e manual, correção de sintonia SSB (manual ou automática, só pelo áudio), NB adaptativo para estalidos repetitivos, AGC, nivelador, gate, gravação IN/OUT em WAV, FLAC ou MP3 e monitores de espetro.

## Requisitos

- Windows 10 ou 11 de 64 bits (x64). Não corre em Windows de 32 bits.
- Qualquer processador Intel ou AMD de 64 bits. O NR5 e o NR5+ usam AVX2 quando existe e SSE2 nos outros casos.
- Windows em ARM pode funcionar por emulação x64, mas não foi testado.

## Usar

1. Descarregar o ZIP em **Releases**, descompactar em qualquer pasta e abrir `HamDSPStudio.exe`.
2. Escolher o driver, depois a entrada (onde chega o áudio do rádio) e a saída.
3. Carregar em **Iniciar áudio** e escolher um filtro.

Se o áudio não arrancar, o Windows pode estar a bloquear o microfone. A permissão também vale para cabos virtuais: Definições → Privacidade e segurança → Microfone.

As definições ficam em `Documentos\Ham DSP Studio`, iguais para todas as versões.

Uma vez por dia o programa pergunta ao GitHub se há versão nova (não envia dados pessoais). Se houver, a versão no topo da janela fica a vermelho; um clique abre a página da versão. Desliga-se em Definições → Geral.

## Compilar

Windows x64, Visual Studio com C++ e Qt 6.12 (`msvc2022_64`). Abrir `COMPILAR.cmd`. Para outra pasta do Qt, definir antes a variável `QT_DIR`. O programa fica em `Ham-DSP-Studio`. O `FAZER_ZIP.cmd` faz o ZIP para as Releases.

Os modelos modernos do NR3 (`rnnoise_weights_*.bin`) não estão incluídos. Sem eles, o NR3 clássico funciona na mesma.

## Créditos e licença

Lista completa em [CREDITS.md](CREDITS.md). GPL-3.0-ou-posterior para o programa distribuído; detalhes em `LICENCA_DO_PROJETO.txt` e na pasta `Licencas`. Novidades em [CHANGELOG.md](CHANGELOG.md).
