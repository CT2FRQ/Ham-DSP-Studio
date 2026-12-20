# Credits / Créditos

This program stands on the work of other people. Each component below keeps its own licence; the full licence texts are in the `Licencas` folder of the program.

*Este programa assenta no trabalho de outras pessoas. Cada componente mantém a sua licença; os textos completos estão na pasta `Licencas` do programa.*

| Component | Authors | Used for | Licence | Source |
|---|---|---|---|---|
| WDSP 2.11 | Warren Pratt, NR0V | NR, ANF (automatic notch), NR2 (EMNR), NR5 (neural network and its trained models), AGC (WCPAGC, the same AGC used in Thetis) | GPL-2.0-or-later | https://github.com/TAPR/OpenHPSDR-wdsp |
| Thetis | Richard Samphire MW0LGE and the OpenHPSDR contributors | Reference for how the WDSP filters, notch and settings are used; NR5 parameters | GPL | https://github.com/ramdor/Thetis |
| RNNoise | Jean-Marc Valin, Xiph.Org Foundation (2023 version also Amazon) | NR3 | BSD-3-Clause | https://github.com/xiph/rnnoise |
| libspecbleach | Luciano Dato | NR4 | LGPL-2.1-or-later | https://github.com/lucianodato/libspecbleach |
| FFTW 3.3.10 | Matteo Frigo, Steven G. Johnson | FFT inside WDSP | GPL-2.0-or-later | https://www.fftw.org |
| PortAudio | Ross Bencina, Phil Burk and contributors | Audio input and output (WASAPI, MME, DirectSound, WDM-KS) | MIT | https://www.portaudio.com |
| FLAC 1.5.0 | Josh Coalson, Xiph.Org Foundation | FLAC recording | BSD-3-Clause (Xiph) | https://xiph.org/flac |
| LAME 3.100 | The LAME project | MP3 recording (FFT replaced by our own adapter, see `docs/MP3_ADAPTATION_V23.md`) | LGPL-2.0-or-later | https://lame.sourceforge.io |
| Qt 6.12 | The Qt Company and contributors | User interface; linked dynamically, the DLLs can be replaced | LGPL-3.0 | https://www.qt.io |
| Cephes Math Library | Stephen L. Moshier | Polynomial for the fast exp() in the NR5/NR5+ float32 kernels (`nrkernels.c`) | Cephes licence (free use with attribution) | https://www.netlib.org/cephes/ |
| Microsoft Visual C++ runtime | Microsoft | Runtime libraries shipped with the program | Microsoft redistributable licence | https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist |

## Changes made in this project / Alterações feitas neste projeto

- `nnet.c` (WDSP): float32 SIMD layers, NR5+ voice and spectrum controls, look-ahead aligned mask, adjustable network memory. Marked at the top of the file. / *Assinaladas no início do ficheiro.*
- `wdsp_af.c`: our own adapter around WDSP (NR2+ second pass, standalone automatic notch). / *Adaptador próprio à volta do WDSP.*
- Own code / *Código próprio*: RX Leveler (written for this program, inspired by the RX leveler of SimpleHPSDR; no code was copied), output Gate, manual notches, SSB tuning correction, predictive noise blanker, AUTO switching, clock-drift compensation, LAME FFT adapter, interface.

## Not included / Não incluído

The modern RNNoise model files (`rnnoise_weights_*.bin`) are not distributed. NR3 works without them with the classic model. / *Os modelos modernos do RNNoise não são distribuídos; o NR3 funciona sem eles com o modelo clássico.*

## Licence of this program / Licença deste programa

GPL-3.0-or-later for the combined program. See `LICENSE` and `LICENCA_DO_PROJETO.txt`.
