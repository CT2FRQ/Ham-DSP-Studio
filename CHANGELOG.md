# Alterações

## V2.7.16 (20/12/2026)

- **Aviso de versão nova:** passa a ver o GitHub em cada arranque (e depois uma vez por dia, se o programa ficar aberto).
- **Filtros NR visíveis:** em Definições → Geral escolhe-se que separadores aparecem (AUTO, NR, NR2+, NR3, NR4, NR5, NR5+). O OFF fica sempre, e o filtro em uso só desaparece quando se escolher outro.
- **ANF:** deixa de recomeçar do zero sempre que se mexia em qualquer controlo da janela (de cada vez uma portadora passava cerca de 1 s com o nível todo). Agora só recomeça se mudarem os Taps ou o Delay, como no WDSP 2.2.0.
- **Tamanho:** o ZIP volta a ~25 MB. O `windeployqt` (chamado na V2.7.15 por causa do Qt Network) juntava o OpenGL por software, compiladores de shaders e o instalador vc_redist, que o programa não usa; o `COMPILAR.cmd` apaga-os e o `FAZER_ZIP.cmd` deixa-os de fora.

## V2.7.15 (20/12/2026)

- **WASAPI exclusivo:** se o dispositivo ou o Windows recusar o modo exclusivo, o programa tenta com o outro número de canais e, se ainda falhar, arranca em modo partilhado e avisa (antes não arrancava, com "invalid sample rate").
- **Aviso de versão nova:** uma vez por dia o programa vê as Releases no GitHub. Se houver versão nova, a versão no topo da janela fica a vermelho e um clique abre a página. Desliga-se em Definições → Geral, onde também há "Procurar agora".
- **Painéis da janela principal:** em Definições → Geral escolhe-se que painéis aparecem (Notch, NB, Sintonia SSB, Filtros NR, RX Leveler, Gate, AGC). Esconder um painel não desliga a função.
- **Atalho no ambiente de trabalho:** na primeira vez que o programa abre numa pasta, oferece criar o atalho ou, se já houver um para outra versão, pô-lo a abrir esta. Pergunta só uma vez por pasta (guardado em `config\app_state.json`).
- Compilar: o `COMPILAR.cmd` volta a instalar as DLL do Qt se faltar o Qt Network (preciso para o aviso de versão nova).

## V2.7.14 (20/12/2026)

- **NB adaptativo:** mede sozinho onde acaba o áudio do rádio (2,9, 4, 5 kHz…, pela média do espetro de entrada) e só procura estalidos dentro dessa banda, na parte de cima dela (de 40 % a 95 % do limite). Antes olhava sobretudo para cima dos 3 kHz, onde um filtro estreito só deixa o ruído da placa, e com sensibilidades baixas inventava ritmos.
- NB: os cortes entram e saem com uma curva suave de 1,5 ms e o som que tapa o buraco é filtrado no limite da banda, para não acrescentar som acima do filtro do rádio.
- NB: sensibilidade de 10 a 30 dB (antes 6 a 30), 12 dB por omissão. O estado mostra a banda usada e os estalidos por segundo.
- NB: com ritmos rápidos (25, 50 por segundo) encontra o ritmo certo em vez de 1/2, 1/4… dele; um ritmo encontrado a um múltiplo de outro junta-se ao mesmo.
- **Sintonia SSB automática:** novo controlo "Voltar a zero após (s)". Ao fim desse tempo sem voz a correção volta a 0 Hz e a medição recomeça do zero, para a próxima estação. 5 s por omissão; 0 = mantém a última correção.

## V2.7.13 (20/12/2026)

- **Traduções:** com o idioma em inglês, todos os textos passam a aparecer em inglês: painéis Notch, NB e Sintonia SSB, NR2+, NR5+, AUTO, gravação, definições, avisos e estados. Os textos curtos ficam também em francês, espanhol, alemão, italiano, neerlandês e polaco; as ajudas longas aparecem em inglês nessas línguas.
- `Traducoes/gerar_traducoes.py` gera os ficheiros de tradução a partir de `catalog.json`.
- README: requisitos (Windows 10/11 de 64 bits).

## V2.7.12 (20/12/2026)

- Arranque por omissão com barras de frequência em segmentos, cores por nível, e largura de 4 kHz. Os perfis incluídos passam a usar a mesma vista.
- O `COMPILAR.cmd` faz o ZIP no fim, só se compilar e os testes passarem. A versão vem de `src/buildstamp.cpp` e vai para o nome do ZIP e da pasta lá dentro (ex.: `Ham-DSP-Studio-V2.7.12`). O `FAZER_ZIP.cmd` continua a funcionar sozinho.
- Versões passam a escrever-se V2.7.12, V2.7.13…

## V27.11 (20/12/2026)

- O programa passa a chamar-se **Ham DSP Studio** (`HamDSPStudio.exe`). A pasta das definições passa para `Documentos\Ham DSP Studio`; a antiga (`NR DSP Studio`) é mudada automaticamente na primeira vez.
- A pasta do programa compilado passa de `NR-DSP-Portable` para `Ham-DSP-Studio` (o `COMPILAR.cmd` muda o nome da pasta antiga, com DLL, modelos e licenças).
- Perfis antigos continuam a abrir.
- README em inglês, com a versão em português a seguir.

## V27.10 (20/12/2026)

- Título sem "(versão de teste)"; indicativo em letra um pouco mais pequena.
- NR2: nota a explicar que é o NR2+ (duas passagens) e que a segunda se desliga com 0 % ou se ajusta.
- NR2+: janela da segunda passagem passa a 1024 por omissão (menos atraso); quem quiser escolhe 2048 ou 4096.
- Sintonia SSB: caixa de seleção no título do painel, como no Notch e no NB. Liga com o método escolhido lá dentro (Manual ou Automática).
- Novos ficheiros: `TODO.md` e `FAZER_ZIP.cmd` (ZIP para as Releases do GitHub, sem definições, gravações nem modelos do NR3).

## V27.9 (20/12/2026)

- Créditos completos em `CREDITS.md` (autores, uso, licença e ligação de cada componente).
- Texto do NR5+ sem a referência ao nome antigo.

## V27.8 (19/12/2026)

- **NB adaptativo** para estalidos repetitivos (0,7 a 66 por segundo): aprende o ritmo, prevê o próximo estalido, corta só esse instante e preenche com a continuação do som (predição linear). Sem atraso. Lista de fontes encontradas e terminadas, com hora.
  - Teste com voz, ruído real e estalidos filtrados como num rádio: cerca elétrica e 20 por segundo ficam 10 dB mais baixos; voz melhora (PESQ 1,08 → 1,19 a 20/s). Sem estalidos não corta nada.
  - Trens muito rápidos (100/s, zumbido de linha) não são o caso para que foi feito.
- Corrigido: `notch.h` e `ssbtune.h` não compilavam no Visual Studio (M_PI).

## V27.7 (19/12/2026)

- **Sintonia SSB**, só pelo áudio (qualquer rádio, sem CAT):
  - manual: desloca o áudio até ±500 Hz;
  - automática: mede o desvio pelos harmónicos da voz e corrige devagar (até ±300 Hz, no máximo 60 Hz por segundo). Com voz e o ruído real, a 6 e 12 dB de sinal/ruído, ficou a menos de 4 Hz do desvio certo depois de 6 a 10 s de fala; com só ruído não corrige nada.
  - Fica antes dos filtros, para o NR5/NR5+ receber a voz já no sítio. Acrescenta 2,6 ms de atraso quando ligada.

## V27.6 (19/12/2026)

- **Notch**, antes de todos os filtros, como no Thetis:
  - automático: o ANF do WDSP (o mesmo do Thetis), com Taps, Delay, Gain e Leak; tira portadoras e assobios estáveis (−51 e −28 dB no teste com duas portadoras);
  - manual: até 4 notches sem atraso; botão direito no espetro ou nas barras para pôr um notch nessa frequência; as marcas aparecem a tracejado no espetro.
- Medidor do AUTO usa a cor do filtro em uso. A cor de origem do NR5+ passa de rosa a vermelho-alaranjado.

## V27.5 (19/12/2026)

- NR5+: controlos arrumados em **Básico**, **Voz e tom** e **Avançado** (escondido, com caixa para mostrar).
- NR5+: os pontos de partida "Equilibrado" e "Natural" passam a usar Normalização rápida 120 ms. Medido com o ruído real: melhora a voz em todos os níveis de sinal.

## V27.4 (19/12/2026)

- AUTO (método Sinal/ruído): medidor com duas barras, ruído da banda e sinal, com a linha do ponto de troca e a zona de histerese. Clicar ou arrastar nas barras muda o ponto de troca.
- NR5+: Memória de origem passa a 3 s (gravação de 10 min: −51,8 dBFS nas pausas contra −49,4 sem limite).
- AUTO: filtro de sinal fraco de origem passa a NR5+.

## V27.3 (19/12/2026)

- **NR2+**: segundo NR2 depois do primeiro, com intensidade ajustável (0 = NR2 original, de origem 70%) e janela de 1024, 2048 ou 4096. Na gravação real do CT2FRQ as pausas passam de −47 para −63 dBFS a 100% (janela 2048), com a voz ao mesmo nível. O separador mostra "NR2+" quando está ligado.

## V27.2 (19/12/2026)

- As definições (entrada, saída e todas as opções) passam a ficar em **Documentos\NR DSP Studio**, iguais para todas as versões e cópias do programa. Gravadas ao fechar e a cada 30 s quando algo mudou. Os perfis ficam em Documentos\NR DSP Studio\Perfis.
- Na primeira vez, as definições antigas da pasta do programa e os perfis de origem são copiados para lá.
- Definições → Geral mostra a pasta e tem o botão **Abrir pasta das definições**.
- Visualização de origem: barras de frequência em segmentos, com cores por nível.
- Aviso na barra de estado se as definições não puderem ser gravadas.

## V27.1 (19/12/2026)

- O NR6 passa a chamar-se **NR5+**: é o NR5 melhorado, não um filtro novo. O NR5 fica igual ao do Thetis, para comparar.
- Escolha do áudio como no Thetis: primeiro o **Driver** (WASAPI, MME, DirectSound, WDM-KS), depois a entrada e a saída desse driver. As configurações antigas continuam a ser reconhecidas.
- **REC** funciona com o áudio parado: fica preparado e começa ao carregar em Iniciar áudio. Se a gravação falhar, aparece uma janela com o motivo.
- Carga do DSP: na caixa da latência e em Definições → Avançado / Diagnóstico, com gráfico dos últimos 5 minutos e a média de cada filtro.
- Avisos de gravação: falta de espaço ao preparar o REC, falha ao começar e paragem antes do tempo.
- O título mostra a versão e a data e hora da compilação, para saber sempre qual programa está aberto.

## V27 (17/12/2026)

- NR5+: corrigido o ruído que ia subindo com o uso e só baixava ao trocar de filtro. Novo controlo **Memória (s)**, inicial 8 s; "Sem limite" fica igual ao WDSP/Thetis. O NR5 fica como no Thetis, para comparar.
- AUTO: novo método **Sinal/ruído**. Não depende do volume e não anda a trocar nas pausas da fala. É o método inicial; configurações já guardadas mantêm o seu.
- O teste de recuperação já encontra `fftw3.dll` quando corre fora da pasta do programa.

## V26 (17/12/2026)

**Áudio**
- Compensação contínua da diferença entre os relógios da entrada e da saída. Evita as falhas ao fim de minutos e os saltos por atraso acumulado (validado em simulação de horas).
- Se faltar áudio, o som desce e sobe em rampa, sem estalido, e a fila volta ao nível normal antes de continuar.
- O processamento é acordado pela placa de som e deixa de depender do temporizador do Windows, que abranda com a janela minimizada.

**Filtros**
- NR5 e NR6 cerca de 3 vezes mais leves com AVX2. Sem AVX2 usam SSE2. Resultado igual ao original (diferença abaixo de −120 dB).
- NR6: a máscara passa a ser comparada com o instante certo. Novos controlos Efeito e Máscara alinhada; três pontos de partida; corte superior até 8 kHz.
- NR4: janela de 46 ms (era 10,7 ms). O atraso sobe de 56 para 92 ms. Profile rescale inicial 2 dB (era 10).
- NR2: atraso declarado corrigido em 16 ms. Alinha o AUTO e as gravações IN/OUT.
- AUTO já arranca com NR6.

**Programa**
- Se o áudio não arrancar, aparece uma janela com o motivo, incluindo o bloqueio do microfone pelo Windows.
- A linha de estado fica sempre visível.
- O botão ↻ encontra dispositivos ligados depois de abrir o programa.
- Aviso quando a entrada e a saída são o mesmo cabo virtual.
- As gravações WAV continuam legíveis se o PC bloquear a meio.

**Por fazer**
- Trocar de filtro à mão ainda tem um silêncio curto (cerca de 80 ms ao entrar no NR2).
- 44,1 kHz ainda não é suportado.
