# Controlos do NR5 e do NR5+

É a mesma rede neural. O **NR5** fica igual ao do Thetis, para servir de referência. O **NR5+** acrescenta controlos à volta da rede.

Medido com voz limpa (gravações LibriVox), filtrada para 300-2800 Hz, com ruído branco a 0, 6 e 12 dB. É um teste de laboratório: o ouvido e o ruído real da banda decidem.

## O que mais se nota

| Controlo | Efeito | Sugestão |
|---|---|---|
| Normalização rápida (ms) | O mais importante. Ajuda sinais ao nível do ruído e prejudica os fortes | 120 fraco; 400 médio; 0 forte |
| Memória (s) | Durante quanto tempo a rede se lembra do que ouviu. "Sem limite" (igual ao Thetis) deixa o ruído ir subindo com o uso; menos segundos limpam mais | 8; 3 em ruído forte |
| Efeito (%) | Mistura o original, sem eco | 85-95 em sinais médios e fortes |
| Mask Floor (dB) | Ruído que fica nas pausas | −15 a −25 soa mais natural; −55 silencia |
| Máscara alinhada | Recupera ataques e finais de palavra | Deixar ligada |
| Modelo | Premium melhor; Standard gasta cerca de metade | Premium |
| Corte superior (Hz) | Largura da voz | Não baixar de 3000 |

## O que se nota menos

| Controlo | Efeito | Sugestão |
|---|---|---|
| Max Gain (dB) | Limite de reforço por frequência | 6 |
| Preservar voz (%) | Deixa passar mais nas zonas com voz | 0-20; valores altos trazem ruído |
| Proteção agudos (%) | O mesmo, só nos agudos | 0-10 |
| Tau (s) | Memória do nível | 2,25 |
| Smooth Attack / Release (ms) | Suaviza a máscara no tempo | 0; Release alto arrasta ruído |
| Alpha / Alpha Knee | Expansão abaixo do joelho | Quase sem efeito perto de 1 |
| Suavização espectral (%) | Suaviza frequências vizinhas | 0 |
| Graves / Agudos (dB) | Equalização final | A gosto |

## Medição da máscara alinhada

PESQ (qualidade de voz, mais alto é melhor), modelo Voice Premium:

| Ruído (SNR) | NR5 Thetis | NR5+ V25 | NR5+ V26 |
|---|---|---|---|
| 0 dB | 1,30 | 1,36 | 1,41 |
| 6 dB | 1,51 | 1,35 | 1,40 |
| 12 dB | 1,75 | 1,47 | 1,56 |

O NR5+ de origem ficava atrás do NR5 nos sinais mais fortes por causa da Normalização rápida. Com ela a 0 e sem preservação (a base do ponto de partida "Natural", antes do Efeito e do Mask Floor), sobe para 1,51 e 1,76.

## Medição da memória

Gravação real de banda, Voice Premium (medido antes de o controlo passar a existir só no NR5+). Nível do ruído que sobra, depois de o filtro estar ligado há:

| | 5 s | 1 min | 2 min | 3 min |
|---|---|---|---|---|
| Sem limite (Thetis) | −50 dBFS | −48 | −45 | −43 |
| Memória 8 s | −55 dBFS | −57 | −58 | −49 |

A voz fica entre 0,2 e 1 dB mais alta. Valores medidos por troços; o ruído da banda também muda ao longo da gravação.

## Modelos próprios

O código do WDSP procura `wdsp_nnr_0.bin` a `wdsp_nnr_3.bin` na pasta de trabalho e usa-os em vez dos modelos incluídos. É o caminho para treinar um modelo com ruído das bandas de amador.
