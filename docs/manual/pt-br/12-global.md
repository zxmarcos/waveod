# 12. Configurações globais

As configurações globais são as mesmas para todos os presets: a entrada e as saídas, o áudio USB, os pedais de
expressão, o MIDI, a tela e assim por diante. Este capítulo trata da tela dos ajustes (Settings), do EQ geral na saída
da pedaleira e do teste de latência.

## Os ajustes

![Os ajustes, página 1, com o grupo USB audio selecionado](../images/12_global.png)

Aperte **GLOBAL** (ou toque em `Settings` na [tela do menu](01-getting-around.md#a-tela-do-menu)). Os ajustes estão
divididos em doze grupos, mostrados como cartões, seis em cada página: `Page 1` e `Page 2`, à direita da barra
superior, dizem em que página você está. Cada cartão mostra o nome do grupo e, abaixo dele, como ele está ajustado. O
anel branco marca o grupo selecionado.

Os ajustes do grupo selecionado ficam nos [cartões dos knobs](01-getting-around.md#os-cartões-dos-knobs), na parte de
baixo, três de cada vez, um em cada um dos **knobs 1, 2, 3**. A linha abaixo do título diz o que apertar o
**knob MENU** faz ali:

- `Display · 1 of 3 · push MENU for more`: o grupo tem mais de três ajustes; aperte o **knob MENU** para ver os
  próximos três.
- `Output EQ · push MENU to open`: o grupo abre uma tela própria (a calibração do pedal, o EQ geral, as ações de todos
  os presets, o teste de latência, `About`).
- `1 of 2 · MENU: more · hold or tap: open`: o grupo tem as duas coisas (`Tuner`, `Input and output`). Aperte o **knob MENU**
  para ver os próximos ajustes; segure-o, ou toque no grupo de novo, para abrir a tela dele (o afinador; em
  `Input and output`, os volumes).
- `The same for every preset · saved when you leave`: todos os ajustes do grupo estão nos cartões.

Um cartão de knob cinza só mostra um valor: o knob abaixo dele não faz nada, e um toque nele abre o que ele mostra (a
calibração de um pedal, as ações de todos os presets, o teste de latência).

As mudanças são ouvidas na hora. A pedaleira as guarda quando você sai dos ajustes; se isso falhar, ela diz
`Could not save the settings`.

![Os ajustes, página 2, com o grupo Display selecionado](../images/12_global_page2.png)

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Selecionar um grupo. A página acompanha. |
| **knob MENU**: apertar | Abrir o que o grupo abre, ou mostrar os próximos três ajustes dele (no `Tuner` e em `Input and output`, que têm as duas coisas: os próximos ajustes). |
| **knob MENU**: segurar | Abrir o que o grupo abre (o afinador, os volumes). |
| **knobs 1, 2, 3** | Mudar o ajuste do cartão acima de cada um. |
| **EXIT**, **GLOBAL** ou **‹** | Voltar para a tela de onde você veio. |
| **EFX** | A cadeia. |
| Tocar em um grupo | Selecionar o grupo. Tocar nele de novo: o mesmo que apertar o **knob MENU** (no `Tuner`: abrir o afinador). |
| Deslizar os grupos para o lado, ou tocar em `Page 1` / `Page 2` | A outra página. |
| Tocar em um cartão de knob | Passar o ajuste para o próximo valor (um ajuste com uma faixa sobe um passo). Um cartão cinza: abrir o que ele mostra. |
| Arrastar um cartão de knob para o lado | Mudar o ajuste: para a direita aumenta, para a esquerda diminui. |
| **CTRL** | Nada. |
| Outros botões, footswitches | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

Os grupos, página 1: `Input and output`, `Tuner`, `USB audio`, `Expression pedals`, `Output EQ`, `Pedal 2 jack`.
Página 2: `MIDI`, `Presets`, `Controls`, `Display`, `Latency`, `About`.

### `Input and output`

| Ajuste | O que faz |
|---|---|
| `Input` | `Acoustic`, `Guitar` (como vem de fábrica) ou `Line`: ajusta a entrada para o que você liga nela (um violão, uma guitarra ou uma fonte de nível de linha, como um teclado). |
| `Input level` | O nível de entrada antes dos efeitos, de −20 a +20 dB (`0 dB` de fábrica). |
| `Cab sound on` | Quais saídas recebem os blocos Cab e IR: `Left and right` (como vem de fábrica), `Left only`, `Right only` ou `Neither`. A outra saída recebe o mesmo som sem eles, por exemplo para alimentar um amplificador de guitarra de verdade. Veja [o bloco Cab](../../cab.md). |
| `Aux in level` | O volume do jack AUX IN, de 0 a 100 (`50` de fábrica). |
| `Volumes` | O que o knob **MASTER** controla. Só mostra: segure o **knob MENU**, toque nele, ou toque o grupo de novo, para os volumes dos jacks ([abaixo](#volumes)). |

#### Volumes

![Os volumes, como vêm de fábrica](../images/12_volumes.png)

O nível de cada jack num lugar só (também `Volumes` na [tela do menu](01-getting-around.md#a-tela-do-menu)): `Input`, `FX return` e `Aux in` na linha de cima, `Out L`, `Out R` e `FX send`
embaixo. `Input` é o `Input level` acima (de −20 a +20 dB) e `Aux in` é o `Aux in level` (de 0 a 100): as mesmas
configurações, mudadas de qualquer um dos dois lugares. O `FX return` e as saídas têm um volume próprio, de 0 a 100:
100 é o jack como ele vem (de fábrica), 50 é −12 dB, 0 é silêncio. A linha sob o título diz `Normal I/O` (os jacks do
FX loop são do bloco FX Loop) ou `Expanded I/O` (uma linha da cadeia começa ou termina no FX return, no FX send ou no
aux in, [Linhas com entrada e saída próprias](04-chain.md#linhas-com-entrada-e-saída-próprias)); o jack que uma linha
usa ganha a etiqueta `Row 2`. Uma linha que toca o aux in pega o jack como ele vem: o `Aux in level` é só o volume do
aux in direto para as saídas.

À direita da barra, `MASTER` e o que ele controla: `L = R` (de fábrica: as duas saídas no nível do knob, em cinza,
com os volumes guardados para o `L + R`), `L + R` (as duas saídas, cada uma também no seu volume, com a etiqueta
`× MASTER`: o knob mantém a proporção entre elas), ou só `L`, `R` ou `Send`. A saída que o knob controla sozinho mostra o nível do knob, em
cinza; as outras duas seguem só o volume daqui. Trocar nunca faz uma saída pular: a saída que sai do knob fica no
nível em que estava, como volume, e o knob não controla nada (em âmbar, a barra diz `MASTER held at 65` e a linha
sob os cards `Turn MASTER to 65 to take over.`) até você girá-lo ao nível da saída que ele passa a controlar. O pedal se lembra disso ao ser desligado: volta
no mesmo nível, ainda esperando o knob.

| Controle | O que faz |
|---|---|
| **Knob MENU**: girar | Entradas, saídas, ou o que o **MASTER** controla (a linha embaixo dos cartões acende). |
| **Knob MENU**: apertar | O próximo deles; no **MASTER**, a próxima saída. |
| **Knobs 1, 2, 3** | Os níveis da linha com o anel branco. No **MASTER**, o knob 1 escolhe o que ele controla. |
| Tocar um cartão | Seleciona a linha dele. |
| Arrastar um cartão para o lado | O nível dele. |
| Tocar `L = R`, `L + R`, `L`, `R` ou `Send` | O que o **MASTER** controla. |
| **EXIT**, **GLOBAL** ou **‹** | Volta para as configurações. Os níveis são gravados aí. |

### `Tuner`

| Ajuste | O que faz |
|---|---|
| `A4 reference` | A frequência de referência do afinador, de 430 a 450 Hz (`440 Hz` de fábrica). |
| `Sound while tuning` | `Muted` (como vem de fábrica) silencia a saída enquanto o afinador está aberto; `On` deixa o som passar. |
| `Tuner view` | `Needle` (como vem de fábrica) ou `Strobe`: como o afinador mostra a nota. |
| `Six-string view` | `On` (como vem de fábrica) ou `Off`: com `Off` o afinador nunca mostra as seis cordas de uma vez e sempre lê uma nota só, mesmo com várias cordas soando ([As seis cordas de uma vez](09-tuner.md#as-seis-cordas-de-uma-vez)). Vale a partir da próxima vez que o afinador abrir. |

`Six-string view` é o quarto ajuste do grupo: aperte o **knob MENU** para vê-lo. Tocar no grupo de novo abre o
afinador (veja [Afinador](09-tuner.md#o-afinador)).

### `USB audio`

| Ajuste | O que faz |
|---|---|
| `Channels` | `6 in · 4 out` (como vem de fábrica) ou `2 in · 2 out`: quantos canais de áudio o computador vê. Depois de uma mudança, o computador reconhece a pedaleira de novo. `2 in · 2 out` é só áudio: não há MIDI USB, então o waveod Studio não consegue se conectar. |
| `Recording level` | O nível dos canais de gravação 1 e 2 no computador, de −20 a +20 dB. |
| `Computer's sound` | O nível do som do computador nas saídas da pedaleira, de −20 a +20 dB. |
| `Recording 1 / 2` | Se os canais de gravação 1 e 2 recebem a sua guitarra sem efeitos ou o som com os efeitos: `Dry / dry`, `Wet / dry`, `Dry / wet` ou `Wet / wet` (como vem de fábrica). |
| `Aux in recorded` | `On` (como vem de fábrica) mistura o jack AUX IN na gravação também; `Off` o deixa de fora. |

### `Expression pedals`

| Ajuste | O que faz |
|---|---|
| `Pedal 1`, `Pedal 2` | A faixa calibrada de cada pedal (`0 – 200` de fábrica), com uma barra que acompanha o pedal enquanto você o move. Só mostra o valor: toque em um cartão para calibrar esse pedal. |

Apertar o **knob MENU** neste grupo abre a calibração do pedal 1 (`Calibrate pedal 1`); toque em `Pedal 2` para o
segundo pedal. [Calibrando os pedais de expressão](07-controls.md#calibrando-os-pedais-de-expressão) explica a
calibração.

### `Output EQ`

| Ajuste | O que faz |
|---|---|
| `Output EQ` | `On` ou `Off` (como vem de fábrica): o EQ inteiro na saída da pedaleira. |

Apertar o **knob MENU** neste grupo abre o EQ geral ([abaixo](#o-eq-geral)).

### `Pedal 2 jack`

O que está ligado no jack EXP 2, e o que fazem os footswitches externos ligados nele.

| Ajuste | O que faz |
|---|---|
| `Pedal 2 jack` | `A pedal` (um pedal de expressão, como vem de fábrica), `1 footswitch` ou `2 footswitches`. Com footswitches, o jack deixa de mover o que o pedal 2 move. |
| `Footswitch 1` | O que o primeiro footswitch externo faz quando você o solta, quando ele não tem uma ação própria no mapa dos footswitches ([Footswitches externos](07-controls.md#footswitches-externos)): `-` (nada, como vem de fábrica), `CTRL 1` a `CTRL 4` (o que **A** a **D** fazem no modo Stomp), `Tap tempo`, `Looper`, `Drums`, `Rhythm −`, `Rhythm +`, `Tuner`, `Pedal side A/B` (o pedal 1 para o outro lado), `Preset −`, `Preset +`, `Bank −`, `Bank +`, `Preset A` a `Preset D` (essa letra no banco que está tocando), `Next mode`. |
| `Footswitch 2` | O mesmo para o segundo footswitch (só com `2 footswitches`). |

### `MIDI`

| Ajuste | O que faz |
|---|---|
| `MIDI in` | De onde a pedaleira recebe program changes e control changes MIDI: `Jack only`, `USB only` ou `Jack and USB` (como vem de fábrica). O jack é o jack MIDI TRS. |
| `Jack channel`, `USB channel` | O canal MIDI que cada porta escuta: `Omni` (todos os canais, como vem de fábrica) ou de 1 a 16. |
| `Tempo from` | O que pode ajustar o andamento enquanto você toca. `Internal`: o tap tempo; o clock MIDI é ignorado. `Jack clock` ou `USB clock`: só o clock MIDI dessa porta; o tap tempo não faz nada. `External clock`: só o clock MIDI, de qualquer uma das portas. `Internal and clock` (como vem de fábrica): os dois. Quando o tap tempo não é permitido, um toque no tap tempo mostra `Tempo: external MIDI clock`. O andamento que você dá a um preset na cadeia não é afetado. |
| `Send clock` | `Off` (como vem de fábrica), `Jack`, `USB` ou `Jack and USB`: envia clock MIDI no andamento atual. |

### `Presets`

| Ajuste | O que faz |
|---|---|
| `Global tempo` | `Off` (como vem de fábrica), ou de 40 a 300 BPM. Enquanto está ligado, todos os presets usam este andamento em vez do próprio. |
| `Trails` | `Off`, `Up to 2 s`, `Up to 5 s`, `Up to 10 s` (como vem de fábrica) ou `Up to 20 s`: quando você troca de preset, os delays e os reverbs do preset que você deixou continuam soando por no máximo esse tempo. Vale a partir da próxima troca de preset. Veja [Spillover](../../spillover.md). |
| `Knobs in scenes` | `Auto` (como vem de fábrica): um knob que você gira enquanto uma cena está em uso ganha um valor próprio em cada cena. `Manual`: só os knobs ajustados para ter um valor por cena fazem isso. Veja [Knobs nas cenas](06-scenes.md#knobs-nas-cenas). |
| `Cab / IR engine` | `waveod` (como vem de fábrica) ou `Original`: o motor de som dos blocos Cab e IR. O preset é recarregado quando você muda esse ajuste. Veja [o bloco Cab](../../cab.md). |
| `Bank change` | `Wait` (como vem de fábrica): **BANK −** e **BANK +** abrem a seleção de banco, e o preset que está tocando continua até você escolher um com **A**–**D**. `Instant`: eles carregam na hora o preset com a mesma letra no banco anterior ou no próximo. Veja [A seleção de banco](02-playing-live.md#a-seleção-de-banco). |
| `Auto cab` | `On` (como vem de fábrica) ou `Off`. Com `On`, escolher um amplificador também põe o gabinete que combina com ele nos blocos `Cabinet` que vêm depois. Veja [O gabinete acompanha o amplificador](04-chain.md#o-gabinete-acompanha-o-amplificador). |

### `Controls`

| Ajuste | O que faz |
|---|---|
| `Actions of every preset` | Quantas ações funcionam em todos os presets (`20` de fábrica; o cartão do grupo diz `20 in every preset`). Só mostra o valor: toque no cartão para ver as ações. |

Apertar o **knob MENU** neste grupo abre o mapa dos footswitches com `Every preset` abaixo do título: as ações de
todos os presets, que funcionam sempre que o preset não tem uma ação própria.
[Ações de todos os presets](07-controls.md#ações-de-todos-os-presets) explica essas ações.

### `Display`

| Ajuste | O que faz |
|---|---|
| `Brightness` | O brilho da tela, de 10 a 100 % em passos de 10 (`60%` de fábrica). |
| `Screen turns off` | `Never` (como vem de fábrica), ou `After 1 min`, 5, 10, 30 ou 60 minutos: quando nenhum controle é tocado por esse tempo, a tela apaga. O próximo controle a acende de novo; mexer no **MASTER** ou num pedal de expressão também. Veja [Quando a tela apaga](01-getting-around.md#quando-a-tela-apaga). |
| `Language` | `English`, `Português`, `Español`, `Deutsch` ou `Italiano`: o idioma das telas. Elas mudam na hora. |
| `Theme` | As cores das telas: `Dark` (como vem de fábrica), `Midnight` (fundo preto-azulado, com azul no que está ativo), `Carbon` (preto e branco, só os blocos têm cor) ou `Light` (cartões brancos sobre fundo claro). Elas mudam na hora. |
| `Touch mark` | `On` mostra uma marca onde o dedo toca, para testar a tela sensível ao toque. `Off` como vem de fábrica. |
| `Scenes screen` | Como é a tela inicial do modo Cenas: `Cards` (como vem de fábrica), `Chain` (um pequeno mapa da cadeia acima das quatro cenas, cada bloco aceso enquanto está ligado) ou `Chain + bank` (o mesmo, com **BANK −** e **BANK +** sobre as cenas 3 e 4). Veja [As visualizações da cadeia](02-playing-live.md#as-visualizações-da-cadeia). |
| `Stomp screen` | Como é a tela inicial do modo Stomp: `Cards` (como vem de fábrica), `Cards + badges` (o mesmo, sob os blocos da cadeia numa linha) ou `Chain` (a cadeia desenhada como na tela da cadeia, com a linha dos pares, acima de **A**, **B** e **C** / **D** com **BANK −** e **BANK +** sobre eles). Veja [As visualizações da tela Stomp](02-playing-live.md#as-visualizações-da-tela-stomp). |
| `Start-up animation` | `On` (como vem de fábrica) mostra a animação do logo quando o pedal é ligado, cerca de 3 segundos; qualquer controle a pula. `Off` mostra a tela inicial na hora, com os footswitches e os outros controles funcionando desde o primeiro instante. O som já sai desde o começo nos dois casos. Vale a partir da próxima vez que o pedal for ligado. |

### `Latency`

| Ajuste | O que faz |
|---|---|
| `Last test` | O último resultado do teste de latência (`3.27 ms`), ou `Not measured`. Só mostra o valor: toque no cartão para abrir o teste. |

Apertar o **knob MENU** neste grupo abre o teste de latência ([abaixo](#o-teste-de-latência)).

### `About`

![Sobre esta pedaleira](../images/12_global_about.png)

O cartão mostra a versão do firmware (`Version v0.4.1`), ou o clock e a temperatura do processador enquanto ele roda
mais rápido. Aperte o **knob MENU** nele, ou toque nele de novo, para abrir a página `About this pedal`: uma lista de
linhas, cada uma com o valor à direita. Uma linha com **›** depois do valor faz alguma coisa quando você aperta o
**knob MENU**.

| Linha | O que mostra |
|---|---|
| `Version` | A versão do firmware. |
| `Processor` | A temperatura do processador, a mais alta desde que a pedaleira foi ligada (`max 61 °C`), e o clock dele (`600 MHz`). A temperatura fica vermelha a partir de 85 °C. |
| `Faster processor` | `Off` (600 MHz, como vem de fábrica), `696 MHz`, `720 MHz`, ou os experimentais `792 MHz` e `816 MHz`. Veja [O processador mais rápido](#o-processador-mais-rápido). |
| `Startup protection` | Se a parte da pedaleira que instala as atualizações de firmware está protegida contra ser sobrescrita: `On` (em verde), `Off`, `Failed` (em vermelho) ou `Not supported`. Só mostra o valor. |
| `Diagnostics` | `Show` põe por cima da tela um quadro de detalhes técnicos, para investigar problemas; `Hide`, **EXIT** ou **GLOBAL** o tiram. |
| `CPU · RAM · flash` | Os clocks do processador, da memória e da flash, em MHz, como a pedaleira os mede. Só mostra os valores. |
| `Crash test` | Testa a proteção da pedaleira contra travamentos. Escolha `Fault`, `Hang` ou `Hang, no IRQ` com um knob e aperte o **knob MENU**: a pedaleira trava de propósito, reinicia e diz o que aconteceu (`Pedal restarted`). Os seus ajustes são guardados antes, mas as alterações não salvas do preset se perdem. Com `Choose`, não faz nada. |

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Mover o anel branco para uma linha. |
| **knob MENU**: apertar | Em `Faster processor`: um passo mais rápido. Em `Diagnostics`: mostrar ou ocultar o quadro. Em `Crash test`: rodar o teste escolhido. |
| **knobs 1, 2, 3** | Mudar o valor da linha que tem o anel branco (`Faster processor`, `Diagnostics`, `Crash test`). |
| Tocar em uma linha | Levar o anel branco até ela e fazer o que apertar o **knob MENU** faz. |
| Arrastar para cima ou para baixo | Rolar a lista. |
| Arrastar uma linha para o lado | Mudar o valor dela. |
| **EXIT**, **GLOBAL** ou **‹** | Voltar aos grupos. Enquanto o diagnóstico está à mostra: ocultar o diagnóstico primeiro. |
| **EFX** | A cadeia (nada enquanto o diagnóstico está à mostra). |
| **CTRL** | Nada. |
| Outros botões, footswitches | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

### O processador mais rápido

Settings › `About` › `Faster processor` ajusta a velocidade do processador. O firmware original da pedaleira o roda a
600 MHz; um clock mais rápido dá a todos os efeitos mais espaço, na mesma proporção: cerca de 20 % a mais a 720 MHz,
36 % a mais a 816 MHz. Um preset que dá `Too much for the processor` a 600 MHz (a pedaleira desliga os blocos dele)
pode tocar com um clock mais rápido. O clock muda na hora, sem reiniciar, e a pedaleira o mantém quando você a
desliga.

Todo clock acima de 600 MHz passa do que o fabricante do chip garante, e precisa de uma tensão maior no núcleo: o chip
esquenta mais e pode durar menos. 792 e 816 MHz são experimentais. Por isso, o primeiro passo acima de `Off` pergunta
antes:

![O aviso do processador mais rápido, sobre o teclado onde se digita TURBO](../images/12_global_turbo.png)

1. Uma mensagem numa caixa, `TURBO`, diz o que o clock mais rápido faz. Toque em `OK` ou aperte qualquer botão.
2. Aparece o teclado de nomes ([O teclado de nomes](03-saving.md#o-teclado-de-nomes)), com o título `Type TURBO` e,
   abaixo dele, o clock que você escolheu (`Turns on 696 MHz`). Digite `TURBO` (em maiúsculas ou não) e toque em
   `Done`, ou aperte **SAVE**. Você volta aos ajustes, em `About this pedal`, com o clock novo.
3. Outra palavra não é aceita: o contador à direita mostra `Type TURBO` e o teclado continua na tela. **EXIT** deixa
   o processador a 600 MHz.

Passar de um clock mais rápido para outro, ou voltar para `Off`, não pergunta nada.

A pedaleira volta sozinha para 600 MHz, e diz por que numa mensagem numa caixa:

- **Quente demais.** Quando `Processor` fica em 85 °C ou mais por 3 segundos com um clock mais rápido, a pedaleira
  cai para 600 MHz e mostra `CPU too hot`. Ligue o clock mais rápido de novo depois que ela esfriar.
- **Muito quente.** A 95 °C, a proteção do próprio chip reinicia a pedaleira, qualquer que seja o clock. Ela volta a
  600 MHz e diz que o processador esquentou demais. Essa proteção só passa a valer depois que o chip fica abaixo de
  80 °C.
- **Depois de um travamento.** Um travamento com um clock mais rápido, ou um reinício pelo watchdog do chip, faz a
  pedaleira voltar a 600 MHz (`Overclock off`).
- **A pedido.** Segure **EXIT** enquanto liga a pedaleira: ela começa a 600 MHz, em `Safe mode`, sem carregar o preset
  de inicialização.

#### Como ligar o processador mais rápido

1. Aperte **GLOBAL**, gire o **knob MENU** até `About` e aperte o knob.
2. Gire o **knob MENU** até `Faster processor` e gire o **knob 1** um passo para a direita (`696 MHz`).
3. Leia a mensagem e toque em `OK`.
4. Digite `TURBO` e toque em `Done`.
5. Nas primeiras vezes em que tocar com o clock novo, fique de olho na temperatura em `Processor`.

## O EQ geral

![O EQ geral, com a banda 2 aumentada e o espectro de um sinal de teste](../images/12_eq.png)

Um EQ na saída da pedaleira, depois dos efeitos, para todos os presets: use-o para adaptar a pedaleira a uma sala, a
um PA ou a fones de ouvido sem mexer nos seus presets. Abra-o com `Output EQ` na tela do menu, ou em
Settings › `Output EQ`, apertando o **knob MENU**.

Ele tem nove estágios: `Low cut`, `Low shelf`, `Band 1` a `Band 4`, `High shelf`, `High cut` e `Level`. O gráfico
mostra a curva do EQ de 20 Hz a 20 kHz (±18 dB), âmbar enquanto o EQ está ligado, com um ponto redondo para cada um
dos oito primeiros estágios, na frequência e no ganho dele: `LC`, `LS`, `1` a `4`, `HS`, `HC`. Um estágio ligado tem
um ponto escuro; um desligado, um ponto apagado; o estágio selecionado tem o anel branco, e fica âmbar enquanto é
ouvido. `Level` é a pílula no canto superior direito do gráfico (`Level 50`).

A linha abaixo do título diz se o estágio selecionado está ligado (`Band 2 is on`, `Band 2 is off`); para `Level`,
ela diz `Level after the EQ`. Os cartões dos knobs mostram os valores do estágio selecionado, e ficam cinza enquanto o
estágio ou o EQ inteiro está desligado:

| Cartão | O que ajusta |
|---|---|
| `Frequency` (**knob 1**) | De 20 Hz a 20 kHz. Gire rápido para dar passos grandes. Em `Low cut` e `High cut`, a ponta da faixa mostra `Off`: ali o corte não faz nada. |
| `Width` (**knob 2**) | A largura do estágio (o Q dele), de 0,10 a 10,00. |
| `Gain` (**knob 3**) | De −20 a +20 dB. Os cortes não têm ganho. |
| `Level` (**knob 1**, no estágio `Level`) | O nível depois do EQ, de 0 a 100. Em 50, o nível fica como está. |

À direita da barra superior:

- `Hold to flatten`: segure para deixar o EQ plano: todos os ganhos em 0 dB, os dois cortes desligados e o nível em 50
  (as frequências, as larguras e quais estágios estão ligados não mudam). Uma mensagem diz
  `EQ flat · Undo puts it back`, e a pílula mostra `Undo`: toque nela para ter o seu EQ de volta. Qualquer mudança num
  estágio, ou sair da tela, torna o EQ plano definitivo. Um toque em `Hold to flatten` só mostra
  `Hold to flatten the EQ`.
- `Spectrum`: atrás da curva, uma imagem do que você está tocando: a linha é o som que entra no EQ, a área preenchida
  é o som que sai. Ele está ligado quando a pedaleira liga.
- `EQ on` / `EQ off`: o EQ inteiro.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Selecionar um estágio; depois de `Level`, o chip do perfil. |
| **knob MENU**: apertar | Ligar ou desligar o estágio selecionado (menos `Level`); no chip, abrir os perfis. |
| **knobs 1, 2, 3** | Mudar o valor do cartão acima de cada um. |
| **EFX** | Ligar ou desligar o EQ inteiro (`EQ on` / `EQ off`). |
| **CTRL** | Ligar ou desligar `Spectrum`. |
| **EXIT**, **GLOBAL** ou **‹** | Voltar. |
| Tocar em um ponto, ou em `Level 50` | Selecionar esse estágio. |
| Segurar um ponto | Ligar ou desligar esse estágio. |
| Arrastar um ponto | Para o lado: a frequência; para cima ou para baixo: o ganho. Um estágio desligado liga. Arraste o corte de graves ou o de agudos até a borda do gráfico para desligá-lo. |
| Segurar `Hold to flatten` | Deixar o EQ plano. |
| Tocar em `Undo` | Pôr o EQ de volta como estava antes de ficar plano. |
| Tocar em `Spectrum`, `EQ on` / `EQ off` | O mesmo que **CTRL** e **EFX**. |
| Arrastar um cartão de knob para o lado | Mudar o valor dele. |
| Outros botões, footswitches | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

A pedaleira guarda o EQ quando você sai da tela; se isso falhar, ela diz `Could not save the EQ`.

### Perfis e saídas

![Os perfis do EQ geral](../images/12_eq_profiles.png)

O EQ tem dez perfis, cada um um EQ inteiro com nome (`EQ 1` a `EQ 10` de fábrica): um para o PA, um para fones,
um para uma sala. O chip no canto superior esquerdo do gráfico diz qual está tocando (`1 · EQ 1`), e as saídas
quando não são `L + R`. Toque nele, aperte **SAVE**, ou gire o **knob MENU** depois de `Level` até ele (fica com
o anel branco) e aperte, para abrir os perfis:

| Na folha | O que faz |
|---|---|
| Um perfil | Tocar esse perfil. A troca é gradual, então dá para trocar tocando. |
| `Outputs`: `L`, `R`, `Send` | As saídas em que o EQ age: `L + R` de fábrica, pelo menos uma. EQ no `Send` só é recomendado quando o Send é usado como saída; como envio de um FX loop, ele mudaria o que entra no loop, e a folha avisa isso. |
| `Rename` | Dar nome ao perfil que está tocando (12 caracteres). |
| `Copy to...` | Depois toque num perfil: ele recebe o EQ que está tocando. |
| **knob MENU**, **EXIT** ou **SAVE** | Andar pelos perfis; fechar a folha. |

As funções de footswitch e MIDI `EQ profile 1` a `EQ profile 10`, `EQ profile +` e `EQ profile −`
([Controles](07-controls.md)) trocam o perfil pelo pé; a pedaleira mostra `EQ 2 · PA` por um momento.

## O teste de latência

![O teste de latência, depois de um teste com um cabo](../images/12_latency.png)

A latência é o pequeno tempo que o som leva para atravessar a pedaleira, da entrada até a saída. Esta tela,
`Latency test`, mede esse tempo. Abra-a em Settings › `Latency`, apertando o **knob MENU**, ou em
[`Utilities`](01-getting-around.md#utilities), no menu.

Escolha um teste na linha de cima:

- `Out L » input` ou `Out R » input`: com um cabo dessa saída para o jack INPUT, mede a pedaleira inteira, sem os
  efeitos.
- `Send » return`: o mesmo pelos jacks do FX loop, com um cabo do FX SEND para o FX RETURN.
- `Out L » aux in`: o mesmo, da saída L para o jack AUX IN. Settings › `Input and output` › `Aux in level` não muda o
  resultado.
- `Preset only`: o que o preset que está tocando acrescenta por cima. Sem cabo: o sinal de teste passa pelo preset, e
  as saídas ficam mudas. Com delays ou reverbs no preset, vale o primeiro som forte.

O texto abaixo da linha de testes diz o que ligar. `Measure` começa o teste. Os testes com cabo tocam uma varredura
curta pela saída (você a ouve como um clique) e a procuram na entrada; eles começam baixo e vão ficando mais altos se
nada voltar (`Signal level -30 dBFS`). São feitas oito medidas; os tracinhos abaixo do botão se preenchem conforme
elas ficam prontas. Enquanto o teste roda, a tela mostra `Measuring...` e o botão mostra `Cancel`.

O resultado aparece em números grandes (`3.27 ms`) e, ao lado, o mesmo em amostras
(`144.0 samples at 44.1 kHz`), a faixa das medidas (`8 runs, all the same` ou `8 runs from 143.0 to 144.0`) e, com
cabo, o nível do teste e o quanto as medidas bateram entre si (`-30 dBFS · match 100%`). A barra na parte de baixo
mostra, com cabo, as duas partes: os buffers de áudio da pedaleira (`Buffers 124 · 2.81 ms`, o mesmo em todos os
testes) e os conversores (`Converters 20.0 · 0.45 ms`); com `Preset only`, quanto o preset acrescenta
(`The preset adds 0.10 ms`).

Outros resultados:

- `· unstable` depois das amostras, com os números em vermelho: as medidas não bateram. Tente de novo.
- `No signal`: com cabo, `Nothing came back, not even at -10 dBFS: check the cable`; com `Preset only`,
  `The preset let nothing through (gate? volume?)`.
- `Clipped`: a entrada saturou mesmo no nível mais baixo: `Use the line input (Settings » Input and output)` (não
  aparece para o aux in, que não tem tipo de entrada).
- `Canceled`: você parou o teste.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar, **knobs 1, 2, 3** | Escolher o teste (não enquanto um está rodando). |
| **knob MENU**: apertar | `Measure`; `Cancel` enquanto um teste está rodando. |
| Tocar em um teste | Escolher o teste (não enquanto um está rodando). |
| Tocar em `Measure` / `Cancel` | Começar ou parar o teste. |
| **EXIT**, **GLOBAL** ou **‹** | Voltar aos ajustes. Um teste em andamento é interrompido. |
| **EFX**, **CTRL** | Nada. |
| Outros botões, footswitches | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). Sair da tela interrompe um teste em andamento. |

Um teste iniciado pelo waveod Studio no computador também aparece aqui.

### Como medir a latência da pedaleira

1. Desligue o amplificador e tire os fones: o teste faz um clique.
2. Ligue um cabo da saída L no jack INPUT.
3. Aperte **GLOBAL**, gire o **knob MENU** até `Latency` (página 2) e aperte o knob.
4. Escolha `Out L » input` e aperte o **knob MENU** para começar.
5. Espere as oito medidas e leia o resultado.

Se aparecer `Clipped`, ajuste Settings › `Input and output` › `Input` para `Line` e tente de novo (depois volte ao que
estava).

Enquanto o cabo está ligado, a saída da pedaleira volta para a própria entrada. O teste deixa o preset mudo enquanto
roda, mas antes e depois dele o preset pode entrar em microfonia e apitar: deixe o **MASTER** baixo. Com o cabo no
AUX IN, isso acontece quando `Aux in level` está alto ou quando uma linha do preset começa no aux in.

### Como medir o que um preset acrescenta

1. Carregue o preset.
2. Abra o teste de latência, escolha `Preset only` e aperte o **knob MENU**. Não precisa de cabo.
3. O resultado é o tempo que o preset acrescenta à latência própria da pedaleira.
