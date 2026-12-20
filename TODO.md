# TODO

## Próximo
- **RX Leveler melhorado**, com ideias do RX leveler do SimpleHPSDR / Station Engine (GPL, dar crédito), só as que funcionam com áudio:
  - porta suave (o reforço entra aos poucos numa faixa de ~8 dB, em vez de ligar/desligar);
  - memória das pausas (mantém o ganho nas pausas curtas da fala e depois desce devagar);
  - velocidades de subida/descida limitadas e adaptadas à distância ao alvo;
  - limite de saída progressivo (soft knee) em vez de corte seco;
  - reforço máximo mais baixo, deixando o volume dos sinais fracos para o AGC.
  - Antes de substituir o atual: comparar os dois com gravações (volume ao longo do tempo, bombear nas pausas, ruído entre palavras).

- **NR2+: ordem das passagens.** Hoje a passagem ajustável (a 2.ª, fixa em Gamma/MMSE/AE, janela 1024) trabalha sobre a saída do NR2 configurável. Testar o contrário (passagem fixa primeiro, configurável depois) com as gravações: ruído nas pausas, nível da voz, PESQ e atraso.

## Publicação
- Ícone novo com o nome Ham DSP Studio (o atual tem "NR"), se quiseres.
- Aviso de nova versão: verificar o GitHub uma vez por dia; versão a vermelho, clique abre a página da release; opção para desligar.

## Pedidos de 20/12/2026
- **Corrigir WASAPI exclusivo:** dá erro na entrada "invalid sample rate".
- **Traduções:** inglês completo na V2.7.13. Falta traduzir as ajudas longas (balões) para francês, espanhol, alemão, italiano, neerlandês e polaco; hoje aparecem em inglês nessas línguas.
- **Atalho no ambiente de trabalho:** na primeira vez que o programa abre numa pasta, ver se há atalho no ambiente de trabalho para essa pasta; se não houver, perguntar se quer criar. Guardar nas definições (`config/session.json`) a pasta já verificada, para não procurar em cada arranque. Se a pasta mudar (versão nova noutra pasta), perguntar se quer atualizar o atalho.
- **Escolher o que aparece na janela principal:** nas definições, marcar que painéis aparecem (do Notch ao AGC: Notch, NB, Sintonia SSB, NR, Leveler, Gate, AGC…); só aparecem os escolhidos.
- **Modo demonstração:** um guião por função (NR2, Notch, NB…): com áudio a passar, vai mexendo nos controlos e mostra um balão a explicar cada um.
- **Números de versão:** passar a 2.7.11, 2.7.12… (tag `v2.7.11` no GitHub) e pôr a versão no nome do ZIP e da pasta que vai dentro dele.

## Mais tarde
- Modo CW.
- Botão A/B.
- Cerca de 80 ms de silêncio ao trocar de filtro à mão.
- 44,1 kHz.
- Limitador suave.
- AUTO pelo S-meter do Thetis.
- NB: impulsos muito rápidos (100/s) e afinação com gravações de ruídos repetitivos.
- Versão para Linux.
