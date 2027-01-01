# 1. Primeiros passos

Este capítulo mostra os controles da pedaleira, as partes da tela e como passar de uma tela para outra. Os outros
capítulos partem do princípio de que você já sabe isso, e usam as palavras dele.

## Os controles

| Controle | O que é |
|---|---|
| **knob MENU** | O knob grande. Gire para andar pelo que a tela lista; aperte para abrir ou escolher. Em algumas telas, segurá-lo apertado remove alguma coisa. |
| **knobs 1, 2, 3** | Os três knobs abaixo da tela, da esquerda para a direita. Cada um gira o valor do cartão que fica acima dele, na parte de baixo da tela. |
| **MASTER** | O volume de saída. Nunca altera um preset. |
| **EXIT** | Volta uma tela. Segure para ir direto à tela inicial. |
| **EFX** | Abre a cadeia de efeitos a partir da maioria das telas. Na cadeia e na tela de um bloco, liga ou desliga o bloco. |
| **CTRL** | Nas telas iniciais: o que os footswitches, os pedais, o MIDI e os knobs fazem. Nas outras telas, a função dele muda com a tela. |
| **SAVE** | Abre a tela de salvar do preset atual. |
| **DRUM** | Abre a bateria eletrônica. |
| **GLOBAL** | Abre os ajustes (Settings). |
| **EXP** | Mostra o que o pedal de expressão 1 move. |
| Footswitches **A**, **B**, **C**, **D** | Carregam presets, ligam e desligam blocos ou chamam cenas, conforme o modo dos footswitches. |
| **BANK −**, **BANK +** | Passam pelos bancos. Pisados juntos, trocam o modo dos footswitches (como vem de fábrica). |
| Pedal de expressão | O pedal embutido, o pedal 1. A chave da ponta alterna entre o lado A e o lado B. |
| Jack EXP 2 | Um segundo pedal de expressão (o pedal 2), ou um ou dois footswitches extras (Settings › `Pedals` › `Pedal 2 jack`). |

A tela também é sensível ao toque. Quase tudo pode ser feito tanto com os knobs e botões quanto com o dedo.

## A tela

![A tela inicial no modo Presets](../images/01_home.png)

A tela acima é a **tela inicial**: a tela do modo dos footswitches, onde você toca. Há uma para cada um dos três
modos (`Presets`, `Stomp` e `Scenes`; veja [Escolhendo o modo dos footswitches](#escolhendo-o-modo-dos-footswitches)), e
[Tocando ao vivo](02-playing-live.md) explica cada uma. Toda tela tem uma **barra superior** no alto; muitas têm três
cartões para os knobs na parte de baixo.

### A barra superior

Nas telas iniciais, na cadeia e no afinador, a barra superior mostra, da esquerda para a direita:

1. **≡**: abre a tela do menu ([abaixo](#a-tela-do-menu)).
2. **O botão do modo**: o ícone e o nome do modo dos footswitches (`Presets`, `Stomp` ou `Scenes`). Toque nele para
   escolher o que os footswitches fazem.
3. **O preset**: o número e o nome dele.
   - Toque nele para ver a lista de presets ([Tocando ao vivo](02-playing-live.md#a-lista-de-presets)).
   - Deslize-o para a esquerda para ir ao próximo preset, para a direita para ir ao anterior.
4. **Andamento e volume**: o andamento do preset em `BPM` e o volume dele (`Vol`). Toque neles para mudá-los: a tela
   da cadeia abre com `Tempo and volume of this preset` abaixo dos blocos e os dois valores nos cartões dos knobs.
   Eles ficam âmbar enquanto ela os mostra; toque neles de novo para voltar ao bloco.
5. **A cena** (`C1` a `C4`): sempre na cadeia; nas outras telas, só enquanto as cenas estão em uso (nunca na tela
   inicial do modo Cenas, que já mostra as cenas). Toque nela para abrir o menu de cenas; deslize-a para o
   lado para ir à próxima cena ou à anterior. Veja [O botão da cena](06-scenes.md#o-botão-da-cena).
6. **O botão de salvar**: âmbar, com um ponto, enquanto o preset tem alterações que você não salvou. Toque nele para
   salvar (também no afinador, onde o botão **SAVE** não faz nada).

![Os ajustes: ‹, o título e uma segunda linha](../images/01_settings.png)

As outras telas mostram **‹** e o nome da tela no lugar disso, muitas vezes com uma segunda linha abaixo dele que diz
do que a tela trata ou o que fazer. **‹** faz o mesmo que **EXIT**. Na ponta direita, algumas telas têm botões
próprios: o mapa dos footswitches, os três modos; os
moduladores, os números de 1 a 4; a tela do bloco e a tela do microfone, a cena. Cada capítulo mostra esses botões.

### Os medidores

Ao longo da borda de baixo da barra superior, em todas as telas, uma faixa fina mostra cinco medidores:

- três medidores de nível, da mesma largura: o nível de entrada (à esquerda), o nível do preset (`PRESET`) e o nível
  de saída. Verdes, depois âmbar a partir de -16 dB e vermelhos a partir de -6 dB, com uma marca no último pico;
- o quanto o processador está ocupado: cinza, âmbar a partir de 75 %, vermelho a partir de 90 %;
- em cinza mais escuro, na ponta direita, quanto da memória dos efeitos o preset usa. Ele só muda quando o preset ou
  os blocos dele mudam.

Os medidores de entrada e de saída mostram picos; a saída é o que chega aos jacks, depois do MASTER. `PRESET` mostra o
quão alto o próprio preset está: o nível médio dele (RMS, em 300 ms), com o volume do preset e as caudas de delay e
reverb, antes do Output EQ, do looper, da bateria, do AUX IN e do MASTER. O MASTER não o mexe, então dois presets que
marcam mais ou menos o mesmo em `PRESET` soam mais ou menos igualmente altos, onde quer que o MASTER esteja. Ele usa a
escala em dB do medidor de saída como ela seria com o MASTER em 100 %, mas é uma média, não picos: os picos de uma
guitarra costumam ficar 10 dB ou mais acima dela, então um preset pode clipar a saída com `PRESET` ainda verde. Para
ver clipagem, olhe `OUT`.

A tela do menu mostra os mesmos cinco, com os nomes e os números.

### Os cartões dos knobs

Muitas telas terminam com três cartões em fila na parte de baixo, um acima de cada um dos **knobs 1, 2, 3**: o nome
de um valor, o valor e uma barra que mostra onde ele está na faixa dele. Gire o knob abaixo de um cartão para mudar o
valor, ou arraste o cartão para o lado com o dedo (em todas as telas menos na tela do microfone, onde só os knobs
mudam esses valores). Na tela inicial do modo Presets eles são os **knobs da tela inicial**: três valores que o preset
escolhe ([Os knobs da tela inicial](07-controls.md#os-knobs-da-tela-inicial) explica como escolhê-los). Os knobs giram
os mesmos três valores nas telas iniciais dos modos Stomp e Cenas, que não mostram os cartões.

### O anel branco e o âmbar

Um **anel branco** marca onde está o **knob MENU**: gire o knob para movê-lo, aperte o knob para abrir ou escolher o
que está no anel. Na cadeia, o anel em volta de um bloco ganha a cor do bloco (cinza enquanto o bloco está
desligado); em volta de uma posição vazia, de `IN`, de um ◆ ou do fim de uma linha, ele continua branco
([A cadeia](04-chain.md#a-tela-da-cadeia)). O **âmbar** marca o que está tocando ou em uso: o preset carregado, o
modo dos footswitches, a cena que está sendo editada.

### Mensagens

Às vezes aparece uma mensagem curta numa pílula cinza acima dos cartões dos knobs, por exemplo `Action removed` ou
`Stomp mode`. Ela some sozinha depois de uns dois segundos.

![Uma mensagem: o modo dos footswitches mudou enquanto a cadeia está na tela](../images/01_toast.png)

Uma mensagem maior, numa caixa no meio da tela, fica até você tocar na tela ou apertar qualquer botão ou pisar em
qualquer footswitch (isso não faz mais nada). A que você precisa conhecer é `Too much for the processor`: os
efeitos precisaram de mais processamento do que a pedaleira tem, então todos os blocos foram desligados. Ligue de novo
alguns blocos, ou use efeitos mais leves.

### Painéis

Algumas escolhas aparecem num **painel**, que sobe da parte de baixo por cima da tela escurecida, com o título no
canto superior esquerdo e `Close` no canto superior direito: `Cancel` num painel que faz uma pergunta ou escolhe para
onde copiar uma cena, `Done` nos painéis da tela de um footswitch. A escolha do modo dos footswitches
([abaixo](#escolhendo-o-modo-dos-footswitches)) é um deles.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Mover o anel branco. |
| **knob MENU**: apertar | Escolher o que está no anel. |
| Tocar em uma opção | Escolher a opção. |
| **EXIT**, `Close` (`Cancel`, `Done`) ou tocar acima do painel | Fechar o painel sem mudar nada. |
| **EFX** | Nada (na tela de um footswitch, fecha o painel). |

### Quando a tela apaga

Com Settings › `Display` › `Screen turns off` ligado, a tela apaga quando nenhum controle é tocado por esse tempo. O
próximo controle a acende de novo. Um footswitch também faz o que sempre faz, então a música continua; um knob, um
botão ou um toque só acende a tela e não muda nada. Mexer no **MASTER** ou num pedal de expressão também acende a
tela, e eles continuam fazendo o seu trabalho. A mensagem `Too much for the processor` ([acima](#mensagens)) também a
acende.

### Repouso, espera e trava de palco

Settings, página 3, `Power` reúne os temporizadores da pedaleira. Todos vêm desligados de fábrica.

**Repouso** (`Rest after`) apaga os LEDs dos footswitches além da tela, depois do tempo sem nenhum controle tocado. O
som não é afetado. Um footswitch acorda a pedaleira e já faz o que faz no primeiro toque; um knob, um botão ou um toque
na tela só a acorda; o **MASTER**, um pedal de expressão ou um preset carregado pelo computador ou por MIDI também
acordam.

**Espera** (`Standby after`, ou a ação `Standby` num footswitch) é para uma pausa:

- A tela apaga e, com `Standby light` ligado, todos os LEDs dos footswitches pulsam devagar em vermelho.
- Com `Standby sound` em `Mute` a pedaleira não faz som nenhum, nem a guitarra limpa, e para de rodar os efeitos. Com
  `Keep playing` ela soa como antes.
- Qualquer controle a acorda e não faz mais nada, **os footswitches também**, para você não trocar de preset sem
  querer. Aperte de novo para usar. Um pedal de expressão só a acorda com um movimento claro (cerca de um quinto do
  curso), para que uma leitura com ruído não a acorde.
- O tempo não corre enquanto a pedaleira está em uso: o afinador ou uma medição na tela, um loop gravando ou tocando, a
  bateria, o áudio USB aberto no computador e, com `Playing keeps awake` ligado, a guitarra sendo tocada. A ação
  `Standby` entra em espera na hora, seja o que for que esteja acontecendo.

**Trava de palco** (`Stage lock`) é para o palco: os knobs, os botões e a tela sensível ao toque não fazem nada, e um
esbarrão não muda nada. Os footswitches, os pedais de expressão e o **MASTER** funcionam como sempre. Segure o **knob
MENU** para destravar. Desligar a pedaleira também destrava.

## Passando de uma tela para outra

Isto funciona em quase todas as telas:

| Controle | O que faz |
|---|---|
| **EXIT** ou **‹** | Voltar uma tela. |
| Segurar **EXIT** | A tela inicial do modo dos footswitches. |
| Tocar em **≡** | A tela do menu (nas telas iniciais, na cadeia e no afinador). |
| **EFX** | A cadeia ([A cadeia](04-chain.md#a-tela-da-cadeia)). **EXIT** a partir dela vai para a tela inicial. |
| **CTRL** numa tela inicial | O mapa dos footswitches: o que os footswitches, os pedais, o MIDI e os knobs fazem ([O mapa dos footswitches](07-controls.md#o-mapa-dos-footswitches)). |
| **SAVE** | Salvar o preset ([A tela de salvar](03-saving.md#a-tela-de-salvar)). |
| **GLOBAL** | Os ajustes ([Configurações globais](12-global.md#os-ajustes)). **GLOBAL** de novo volta. |
| **DRUM** | A bateria eletrônica ([Bateria eletrônica](11-drums.md#a-bateria-eletrônica)). |
| **EXP** | O que o pedal de expressão 1 move, no lado em uso ([Pedais e a chave da ponta](07-controls.md#pedais-e-a-chave-da-ponta)). Na tela de um bloco: o que move o knob que você girou por último. |
| Footswitches, pedais de expressão | Continuam funcionando normalmente, para você poder tocar enquanto edita. |

Voltar, ou ir para a tela inicial, nunca muda o que os footswitches fazem. Só o modo dos footswitches muda isso.

A tela de salvar, o teclado de nomes, o afinador e o looper usam os botões e os footswitches para funções próprias:
neles, **SAVE**, **DRUM**, **GLOBAL** e **EXP** não fazem o que está acima, e os footswitches fazem o que os
capítulos dessas telas dizem. Uma tela que espera você pisar num footswitch (para atribuí-lo a um bloco ou a um knob,
por exemplo) usa para isso o footswitch em que você pisar, e na calibração do pedal os pedais não movem nada.
[O que os botões fazem em cada tela](#o-que-os-botões-fazem-em-cada-tela) lista todas as diferenças.

## Usando a tela sensível ao toque

| Gesto | O que faz |
|---|---|
| Tocar | Abre ou escolhe o que você tocou. Numa tela com anel branco, um toque muitas vezes leva o anel até lá primeiro, e um segundo toque abre, como apertar o **knob MENU** faria. |
| Segurar um bloco | Na linha de blocos no alto da tela inicial do modo Presets, na do modo Cenas (como cartões) e na tela de um bloco: uma barra cresce ao longo da parte de baixo do bloco, e quando ela se completa (meio segundo) o bloco liga ou desliga. Tire o dedo antes para cancelar. Na cadeia, segurar por um instante pega o bloco, para você poder arrastá-lo. |
| Segurar outra coisa | Mostra os detalhes dela, ou faz a outra função dela: cada capítulo diz onde. |
| Arrastar | Num valor ou num cartão de knob (não na tela do microfone): para a direita aumenta, para a esquerda diminui. Numa lista: rola a lista. |
| Deslizar | No preset da barra superior: o próximo preset ou o anterior. No botão da cena: a próxima cena ou a anterior. |

Settings › `Display` › `Touch mark` mostra uma marca onde o dedo toca.

## A tela do menu

![A tela do menu](../images/01_menu.png)

Toque em **≡** na barra superior para ver tudo o que não é uma tela inicial; nenhum botão abre esta tela. A ponta
direita da barra superior mostra a versão do firmware que a pedaleira roda (`Firmware: v0.6.0`). A linha abaixo da
barra mostra os níveis de entrada, do preset e de saída (`IN`, `PRESET`, `OUT`, veja [Os medidores](#os-medidores)), a
carga do processador (`DSP`, em %) e a memória dos efeitos que o preset usa (`MEM`, em %: a mais cheia das áreas de
memória que os blocos dividem; perto de 100 % um bloco mais pesado pode não caber). A maioria dos cartões mostra,
numa linha pequena, como está agora o que ele abre.

| Cartão | Abre | Capítulo |
|---|---|---|
| `Chain` | A cadeia de efeitos do preset (o número de blocos dela) | [A cadeia](04-chain.md#a-tela-da-cadeia) |
| `Tuner` | O afinador (a frequência de referência dele, `A = 440 Hz`) | [Afinador](09-tuner.md#o-afinador) |
| `Presets` | A lista de presets (o banco que está tocando) | [Tocando ao vivo](02-playing-live.md#a-lista-de-presets) |
| `Controls` | O mapa dos footswitches: footswitches, pedais e MIDI | [Footswitches, pedais e MIDI](07-controls.md#o-mapa-dos-footswitches) |
| `Output EQ` | O EQ na saída da pedaleira (`On` ou `Off`) | [Configurações globais](12-global.md#o-eq-geral) |
| `Settings` | Os ajustes | [Configurações globais](12-global.md#os-ajustes) |
| `Volumes` | O nível de cada jack, e o que o **MASTER** controla | [Configurações globais](12-global.md#volumes) |
| `Utilities` | O looper, a bateria eletrônica, a captura e o teste de latência (`4 tools`) | [Abaixo](#utilities) |

Uma tela aberta por aqui toma o lugar do menu: **EXIT** lá volta para a tela em que você tocou em **≡**. A partir de
`Chain` e `Tuner`, vai para a tela inicial.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Mover o anel branco para um cartão. |
| **knob MENU**: apertar | Abrir o cartão. |
| Tocar em um cartão | Abrir o cartão. |
| **EXIT** ou **‹** | Voltar. |
| **EFX**, **CTRL**, **knobs 1, 2, 3** | Nada. |
| Outros botões, footswitches | Como em todas as telas ([O que os botões fazem em cada tela](#o-que-os-botões-fazem-em-cada-tela)). |

### Utilities

![Utilities](../images/01_utilities.png)

As ferramentas que não fazem parte de um preset, cada uma com uma palavra sobre como está agora:

| Cartão | Abre | Capítulo |
|---|---|---|
| `Looper` | O looper (`Empty`, `Playing`...) | [Looper](10-looper.md#o-looper) |
| `Drums` | A bateria eletrônica (`Playing` ou `Stopped`) | [Bateria eletrônica](11-drums.md#a-bateria-eletrônica) |
| `Capture` | A captura de um amplificador ou de um pedal (os slots `Clone` em uso, `3 of 33 used`) | [Captura](13-capture.md#a-tela-de-captura) |
| `Latency test` | O teste de latência (o último resultado) | [Configurações globais](12-global.md#o-teste-de-latência) |

Os controles são os da tela do menu. **EXIT** numa ferramenta volta para cá.

## Escolhendo o modo dos footswitches

![A escolha do modo dos footswitches](../images/01_mode_chooser.png)

Os footswitches funcionam em um de três modos:

- `Presets`: **A** a **D** carregam presets (`A–D load presets`).
- `Stomp`: **A** a **D** ligam e desligam blocos (`A–D switch blocks`).
- `Scenes`: **A** a **D** chamam as quatro cenas do preset (`A–D call scenes`).

Cada modo tem a sua própria tela inicial. Para trocar de modo:

- toque no botão do modo na barra superior: um painel, `What A–D do`, mostra os três modos, o que está em uso em âmbar
  e com uma marca de seleção. Escolher um mostra a tela inicial dele;
- pise em **BANK −** e **BANK +** juntos (`Next mode`, como vem de fábrica): `Presets`, depois `Stomp`, depois
  `Scenes`, depois `Presets` de novo. Numa tela inicial aparece a tela inicial do novo modo; em outra tela você fica
  onde está e uma mensagem diz o novo modo (`Stomp mode`, por exemplo);
- mande uma mensagem MIDI: control change 31, ou 29 só para os modos Presets e Stomp
  ([Mensagens MIDI fixas](07-controls.md#mensagens-midi-fixas)).

A pedaleira começa no modo em que você a deixou. [Tocando ao vivo](02-playing-live.md) explica os três.

Os modos mostrados no alto do mapa dos footswitches e da tela de um footswitch não mudam o modo: eles escolhem de qual
modo são os footswitches que você vê ou edita ali.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Mover o anel branco para um modo. |
| **knob MENU**: apertar | Escolher o modo. |
| Tocar em um modo | Escolher o modo. |
| **EXIT**, `Close` ou tocar acima do painel | Fechar sem mudar nada. |
| **EFX** | Nada. |
| Outros botões, footswitches | Como na tela por baixo do painel. |

## O que os botões fazem em cada tela

A maioria dos botões faz a mesma coisa em todas as telas; a tabela a seguir diz onde não faz. O capítulo de cada tela
tem os detalhes.

| Controle | Na maioria das telas | Onde é diferente |
|---|---|---|
| **knob MENU**: girar | Mover o anel branco, ou passar pelo que a tela lista. | Telas iniciais: o preset anterior ou o próximo. Tela do microfone: o tipo de microfone. Afinador, looper: nada. |
| **knob MENU**: apertar | Abrir ou escolher o que está no anel. | Telas iniciais: a cadeia. Tela de um bloco: a próxima linha de knobs (nas linhas do microfone de um gabinete ou de um IR: a tela do microfone). `Home screen knobs`: um passo do knob 1. Tela do microfone: o outro microfone. Seleção de banco: a lista de presets inteira. Lista de presets, enquanto ela pergunta se apaga: apagar. Tela de salvar: salvar. Bateria eletrônica: começar ou parar. EQ geral: ligar ou desligar o estágio selecionado. Looper: apagar o loop parado. Afinador: sair. |
| **knob MENU**: segurar | O mesmo que apertar. | Remover o que está no anel: um bloco na cadeia, uma ação na tela de um footswitch e nas telas que configuram uma ação, um knob ou um gatilho de um modulador. Num favorito: as ações dele. |
| **knobs 1, 2, 3** | Girar o valor do cartão acima de cada um. | Lista de presets, seleção de banco: o knob 1 passa um banco (enquanto a lista de presets pergunta se apaga: nada). Tela de salvar: o knob 1 a posição, o knob 2 o banco. Teclado de nomes: o knob 1 uma linha de teclas. Atribuindo um footswitch a um bloco ou a um knob: o knob 1 outro bloco ou knob. `Home screen knobs`: o knob 1 o bloco, o knob 2 o valor dele. Teste de latência: qualquer knob escolhe a rota. Tela de um CC MIDI: o knob 1 o CC. Captura: o knob 1 o slot, o knob 2 `Listen to`, o knob 3 `Device type`. Tela do menu, `Utilities`, afinador, mapa dos footswitches, tela de um footswitch, visão geral dos moduladores: nada. |
| **EXIT** ou **‹** | Voltar uma tela. | Um painel: fechar o painel. Lista de presets, enquanto ela pergunta se apaga: manter o preset. Tela de salvar: cancelar. Teclado de nomes: voltar sem mudanças. Settings, com o diagnóstico à mostra: ocultar o diagnóstico. Calibração do pedal, durante os passos: cancelar os passos. Tela de um footswitch, editando todos os presets: voltar às ações deste preset. Telas iniciais: nada. |
| Segurar **EXIT** | A tela inicial. | O teclado de nomes do nome de um preset: voltar só até a tela de salvar. |
| **EFX** | A cadeia. | Veja a próxima tabela. |
| **CTRL** | Depende da tela. | Veja a próxima tabela. |
| **SAVE** | A tela de salvar. | EQ geral: os perfis dele. Tela de salvar: salvar. Teclado de nomes: ficar com o nome (como `Done`). Afinador, looper: nada. |
| **DRUM** | A bateria eletrônica. | Bateria eletrônica: começar ou parar. Tela de salvar, teclado de nomes, afinador, looper: nada. |
| **GLOBAL** | Os ajustes. | Ajustes, `Volumes`, EQ geral, calibração do pedal, teste de latência: voltar. Afinador: sair. Tela de salvar, teclado de nomes, looper: nada. |
| **EXP** | O que o pedal de expressão 1 move. | Tela de um bloco: o que move o knob girado por último. Atribuindo um footswitch a um bloco ou a um knob: voltar. Tela de um footswitch: nada. Tela de salvar, teclado de nomes, afinador, looper: nada. |
| Footswitches | Funcionar como o modo dos footswitches manda. | Lista de presets, seleção de banco: escolher um preset (enquanto a lista de presets pergunta se apaga um: nada). Tela de salvar: escolher a posição. Teclado de nomes: nada. Afinador: **A**–**D** saem, **BANK −** e **BANK +** não fazem nada. Looper: os controles dele. Uma tela que espera um footswitch: o footswitch em que você pisar é o escolhido (enquanto ela pergunta `Keep both` ou `Replace`: nada). |

### EFX e CTRL em cada tela

| Tela | **EFX** | **CTRL** |
|---|---|---|
| Telas iniciais (Presets, Stomp, Cenas) | A cadeia | O mapa dos footswitches |
| Tela do menu, `Utilities` | Nada | Nada |
| A cadeia | Ligar ou desligar o bloco selecionado (nada quando nenhum bloco está selecionado) | Com um bloco selecionado: atribuir um footswitch a ele (`Step on a footswitch`). Numa posição vazia: a lista de modelos. |
| Níveis | Ligar ou desligar o bloco selecionado (nada em `MIX` e `OUT`) | Nada |
| A tela de um bloco | Ligar ou desligar o bloco | A lista de modelos (`Replace the effect`) |
| Lista de modelos | A cadeia (nada enquanto as ações de um favorito estão à mostra) | Nada |
| Tela do microfone | O microfone de volta para onde o IR foi capturado | Nada |
| Lista de presets | A cadeia (nada enquanto ela pergunta se apaga) | Apagar o preset em que o anel está, depois de uma pergunta ([Apagar um preset](03-saving.md#apagar-um-preset)). Enquanto ela pergunta: manter o preset. |
| Seleção de banco | Nada | Nada |
| Tela de salvar | `Swap` | O teclado de nomes |
| Teclado de nomes | Nada | Nada |
| Mapa dos footswitches | A cadeia | Voltar. Segurar: a outra visualização (cartões ou lista). |
| A tela de um footswitch | A cadeia (num painel: fechar o painel) | Voltar (num painel: fechar o painel) |
| O que uma ação faz | A cadeia (nada enquanto há um painel aberto) | Nada |
| Atribuindo um footswitch a um bloco | A cadeia (nada enquanto ela pergunta `Keep both` ou `Replace`) | Voltar (idem) |
| Atribuindo um footswitch a um knob | Ligar ou desligar `Different in each scene` (nada enquanto ela pergunta) | Nada |
| `Home screen knobs` | A cadeia | Voltar |
| A visão geral dos moduladores | O anel branco para o próximo cartão | Voltar |
| A tela de um modulador | O próximo modulador | Voltar |
| Afinador | A cadeia | Nada |
| Looper | A cadeia (o loop continua tocando) | Nada |
| Bateria eletrônica | A cadeia (a bateria continua tocando) | Se a bateria segue o andamento dos efeitos (`Follow the preset tempo`) |
| Ajustes | A cadeia (nada enquanto o diagnóstico está à mostra) | Nada |
| EQ geral | Ligar ou desligar o EQ inteiro | Ligar ou desligar `Spectrum` |
| Calibração do pedal | Nada | Nada |
| Teste de latência | Nada | Nada |
| `Volumes` | Nada | Nada |
| Captura | Nada | Nada |
| A escolha do modo, o menu de cenas (sobre qualquer tela) | Nada | Como na tela por baixo deles |

**EFX** chega à cadeia como uma tela inicial chega: **EXIT** a partir dela vai para a tela inicial, não de volta para
a tela em que você estava.
