# 7. Footswitches, pedais e MIDI

Cada footswitch, os dois pedais de expressão, a chave da ponta, os footswitches externos e cada control change MIDI
podem ter **ações**: ligar ou desligar um bloco, mover um knob, chamar uma cena, executar uma função como o afinador,
mandar uma mensagem MIDI ou disparar um modulador. Este capítulo mostra onde você vê as ações e como muda cada uma.

## Como as ações funcionam

- **Pisar e segurar.** Uma pisada é pisar num footswitch e tirar o pé. Segurar é manter o pé em cima dele por 0,7 s.
  Cada footswitch tem as suas ações de `Press` e as suas ações de `Hold`, e quantas você quiser de cada: uma pisada
  pode ligar e desligar três blocos de uma vez.
- **Cada modo dos footswitches tem as suas.** **A** faz uma coisa no modo Presets, outra no modo Stomp e outra no
  modo Cenas ([Escolhendo o modo dos footswitches](01-getting-around.md#escolhendo-o-modo-dos-footswitches)). A chave da
  ponta, os pedais, os footswitches externos e o MIDI fazem o mesmo em todos os modos.
- **Neste preset, ou em todos os presets.** A maioria das ações pertence ao preset e é salva com ele. Algumas
  pertencem à pedaleira e funcionam em todos os presets: carregar presets no modo Presets, chamar cenas no modo Cenas,
  trocar de banco, o afinador, o looper, a troca de modo, a chave da ponta. Um preset usa essas ações, a não ser que
  tenha ações próprias para aquela pisada. [Ações de todos os presets](#ações-de-todos-os-presets) explica essas ações.

Mudar as ações de um preset é como qualquer outra edição: o botão de salvar fica âmbar, e as mudanças só ficam se
você salvar o preset ([Salvar e dar nome](03-saving.md)).

## O mapa dos footswitches

![O mapa dos footswitches no modo Stomp](../images/07_map.png)

Aperte **CTRL** numa tela inicial, ou toque em `Controls` na tela do menu. O mapa mostra os footswitches e os pedais
no lugar onde eles ficam na pedaleira, cada um com o que faz agora. A segunda linha da barra superior diz
`Tap a switch to edit it`.

No canto superior direito, `Presets`, `Stomp` e `Scenes` escolhem de qual modo são os footswitches que você vê. Eles
não mudam o modo: o modo em uso tem o ícone âmbar. O mapa abre no modo em uso.

- **A linha de cima**: `EXP 1` (o pedal 1: a primeira ação dele, e `and 2 more` quando ele tem outras), `EXP 2`
  (`Not used` quando ele não tem ações), **BANK −** e **BANK +**.
- **Os pares**: `A + B`, `B + C` e `C + D`, o que acontece quando você pisa em dois footswitches juntos. Um par vazio
  fica tracejado.
- **A** a **D**: os mesmos cartões da tela inicial do modo Stomp
  ([A tela inicial do modo Stomp](02-playing-live.md#a-tela-inicial-do-modo-stomp)): o nome, se o bloco está `On` ou `Off`
  (no tap tempo, o andamento) e, embaixo, o que segurar o footswitch faz (`Hold: Preset A`). Um cartão cujas ações
  são as de todos os presets tem o nome em cinza e diz `Every preset`. Um cartão cuja pisada está desligada neste
  preset diz `Nothing` e `In this preset`.
- **A faixa de baixo**: `Preset key` (só no modo Presets, veja [Pares e a tecla do preset](#pares-e-a-tecla-do-preset)),
  `MIDI` (os control changes MIDI que têm ações), `Knobs` (o que os knobs da tela inicial giram, veja
  [Os knobs da tela inicial](#os-knobs-da-tela-inicial)), `Modulators`
  ([Abrindo os moduladores](08-modulators.md#abrindo-os-moduladores)) e, à direita, **BANK −** e **BANK +** pisados
  juntos (`Next mode`, como vem de fábrica; a faixa abrevia para `Mode`).

Quando uma ação não pode funcionar, porque o bloco dela foi removido ou trocado, o efeito dela não está instalado ou o
knob não existe, o cartão dela ganha um anel âmbar e um sinal de aviso, com o motivo: `No block`, `Not installed`,
`No parameter` ou `Not an ADSR`. A segunda linha da barra superior também diz isso. Em **A** a **D**, um botão
`Choose` abre a ação para você dar a ela outro alvo.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Mover o anel branco pelos cartões e pelas etiquetas. |
| **knob MENU**: apertar | Abrir a tela do footswitch. Em `MIDI`: o primeiro control change que tem ações (ou o CC 1). Em `Knobs`: os knobs da tela inicial. Em `Modulators`: os moduladores. |
| Tocar em um cartão ou em uma etiqueta | O mesmo que apertar o **knob MENU** sobre ele. |
| Tocar em `Choose` | Abrir a ação que não pode funcionar ([O que uma ação faz](#o-que-uma-ação-faz)). |
| Tocar em `Presets`, `Stomp` ou `Scenes` | Mostrar os footswitches desse modo. |
| Tocar no botão da visualização (no canto superior direito) | A visualização em lista ([abaixo](#a-visualização-em-lista)). |
| Segurar **CTRL** | A visualização em lista. A pedaleira lembra a visualização que você escolheu. |
| **CTRL** (apertar e soltar), **EXIT** ou **‹** | Voltar. |
| **EFX** | A cadeia ([A cadeia](04-chain.md)). |
| **EXP** | A tela do pedal de expressão 1. |
| Deslizar para a esquerda | Os moduladores. |
| Footswitches, pedais | Funcionar normalmente. |
| **knobs 1, 2, 3** | Nada. |
| Outros botões | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

### A a D como chaves de cena

O botão `A–D`, à direita de `C + D`, faz **A** a **D** chamarem as cenas 1 a 4 ([Cenas](06-scenes.md)) sem configurar
cada footswitch. Ele aparece nos modos Presets e Stomp e vale para o modo cujos footswitches o mapa mostra. No modo
Cenas, **A** a **D** já são as cenas.

![O cartão A–D para cenas](../images/07_map_scenes.png)

- `Hold`: segurar **A** a **D** por 0,7 s chama a cena. O toque faz o que fazia, mas age quando você tira o pé.
- `Press`: pisar em **A** a **D** chama a cena, e o que o toque fazia deixa de existir. As ações de segurar, quando
  há, ficam, e então o toque age quando você tira o pé.
- `this preset` muda o preset em que você está; salve para manter. `every preset` é gravado na hora. Um preset com
  ações próprias em **A** a **D** fica com elas.
- `Remove` tira as ações de cena. No modo Presets, remover de todos os presets devolve a **A** a **D** o preset de
  cada um.

No modo Presets, `Hold` ocupa o lugar de segurar um footswitch para carregar o preset dele. Um footswitch com a
segunda função em `ALTERNATE` passa para `FREE`, porque um alternado não tem segurar. Aberto pelas Configurações,
onde o mapa mostra as ações de todos os presets, o cartão tem só as duas opções `every preset`.

Se a `Preset key` tem ações próprias de segurar, elas valem no footswitch do preset em que você está.

Para mudar um footswitch depois, toque no cartão dele ([A tela de um footswitch](#a-tela-de-um-footswitch)).

### A visualização em lista

![A visualização em lista](../images/07_map_list.png)

As mesmas teclas, como linhas, em grupos: `Footswitches` (**A** a **D**, **BANK −**, **BANK +** e os dois
footswitches externos, `External 1` e `External 2`), `Pairs` (com `Preset key` no modo Presets), `Expression`
(`Toe switch`, os dois lados do pedal 1 e o pedal 2), `Modulators`, `MIDI` (os control changes que têm ações) e
`Knobs`. Cada linha mostra as duas primeiras ações dela (`+2` quando há mais) e, à direita, `Every preset` quando
elas são as ações de todos os presets. A linha de baixo diz `MENU: open · hold CTRL: cards`. Nos modos Presets e Stomp, a linha `A–D`, abaixo de
`External 2`, abre [A a D como chaves de cena](#a-a-d-como-chaves-de-cena).

A lista é o único caminho para as telas dos footswitches externos.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Mover o anel branco para uma linha. |
| **knob MENU**: apertar, ou tocar em uma linha | Abrir a tela da linha. |
| Arrastar a lista para cima ou para baixo | Rolar a lista. |
| Segurar **CTRL**, ou tocar no botão da visualização | Voltar aos cartões. |
| Outros controles | Como nos cartões. |

## A tela de um footswitch

![O footswitch A no modo Stomp](../images/07_key.png)

Toque num cartão do mapa dos footswitches, ou aperte o **knob MENU** sobre ele. No modo Stomp, você também pode
segurar o cartão de um footswitch na tela inicial quando ele não tem bloco
([A tela inicial do modo Stomp](02-playing-live.md#a-tela-inicial-do-modo-stomp)).

A barra superior mostra o footswitch (`Switch A`), os três modos e, à direita, o que ele faz agora
(`AC-Boost is off`). Os modos aqui escolhem de qual modo são as ações do mesmo footswitch que você edita; eles
também não mudam o modo.

Abaixo dela, uma linha para cada tipo de pisada:

- `Press`: o que uma pisada faz. Uma ação que só vale enquanto o pé está em cima também é uma etiqueta desta linha,
  marcada `while held`.
- `Hold`: o que segurar faz.

Cada ação é uma **etiqueta**: um ponto na cor do bloco, o nome daquilo em que ela age e como: `on / off`, `off / on`
(invertida), `toggle`, `20 » 100` (um knob movido de um valor para outro), `while held`, `right away`, `ch 1` (MIDI). Quando
uma linha tem mais etiquetas do que cabem, a última diz quantas há a mais (`+3`); toque nela para ver todas. À direita
de cada linha, a [pílula de alcance](#este-preset-ou-todos-os-presets) diz de onde vêm as ações da linha.

Abaixo das linhas, uma linha de texto pode dizer por que o footswitch age com atraso:

- `Because Hold is in use, Press acts when you lift your foot.`
- `Because a pair is in use, Press acts a moment late.`

Depois vêm duas linhas que abrem um painel: [`Second function`](#a-segunda-função) e
[`Name and colour`](#nome-e-cor). Enquanto a segunda função está ligada há uma terceira,
[`Second name and colour`](#nome-e-cor).

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Mover o anel branco pelas etiquetas, pelos botões **+**, pelas pílulas e pelas linhas. |
| **knob MENU**: apertar | Abrir o que está no anel (ao soltar). |
| **knob MENU**: segurar | Remover a ação que está no anel. |
| Tocar em uma etiqueta | Levar o anel até ela. Tocar de novo: abrir a ação ([O que uma ação faz](#o-que-uma-ação-faz)). |
| Segurar uma etiqueta | Remover a ação. |
| Tocar em **+** ou em `Add an action` | Uma nova ação para aquela linha. |
| Tocar na pílula à direita de uma linha | O painel da pílula ([Este preset ou todos os presets](#este-preset-ou-todos-os-presets)). |
| Tocar em uma linha | Levar o anel até ela. Tocar de novo: o painel dela. |
| Tocar em um modo | O mesmo footswitch naquele modo. |
| **EFX** | A cadeia. Com um painel aberto: fechar o painel. |
| **CTRL**, **EXIT** ou **‹** | Voltar (com um painel aberto: fechar o painel). Editando todos os presets: primeiro voltar a este preset. |
| Footswitches, pedais | Funcionar normalmente, para você ouvir a mudança. |
| **EXP**, **knobs 1, 2, 3** | Nada. |
| Outros botões | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

### Adicionando e removendo ações

Para adicionar uma ação, toque em **+** no fim de uma linha (`Add an action` numa linha vazia). A nova ação abre
a tela de o que uma ação faz; escolha ali o que ela faz. Uma ação nova deixada sem escolha é descartada. Um
preset guarda até 48 ações ao todo; passando disso, a tela diz `Control table full`.

Para remover uma, segure a etiqueta dela, ou ponha o anel branco sobre ela e segure o **knob MENU**. A tela diz
`Action removed`.

- Quando essa era a última ação deste preset para a pisada, e a pedaleira tem ações para ela em todos os presets, a
  pílula passa a `Nothing here`: a pisada fica vazia neste preset em vez de voltar às ações de todos os presets. Para
  trazer essas ações de volta, escolha `Same as every preset` na pílula.
- Uma etiqueta cinza é uma ação de todos os presets. Removê-la aqui a remove só neste preset: as outras ações daquela
  pisada, se houver, são copiadas para o preset e a pílula passa a `This preset`; quando ela era a única, a pílula
  passa a `Nothing here`.
- Abrir uma etiqueta cinza deixa você mudá-la só para este preset. Se você mudar alguma coisa, a pisada ganha uma
  cópia própria (`Copied to the preset`); se não mudar nada, o preset fica como estava.
- **+** numa linha que usa as ações de todos os presets primeiro copia essas ações para o preset, e a nova ação se
  junta a elas. Um gatilho de modulador criado na tela do modulador entra na linha `Press` de um footswitch do mesmo
  jeito, sem perguntar ([Disparando um ADSR](08-modulators.md#disparando-um-adsr)); atribuir um footswitch a partir de
  um bloco ou de um knob pergunta antes ([abaixo](#quando-o-footswitch-já-faz-alguma-coisa-em-todos-os-presets)).

### Este preset ou todos os presets

![O painel da pílula](../images/07_scope.png)

A pílula à direita de cada linha diz de onde vêm as ações daquela pisada:

- `Every preset`: as ações de todos os presets valem aqui. As etiquetas delas são cinza.
- `This preset`: o preset tem ações próprias.
- `Nothing here`: o preset desligou a pisada.

Quando a pedaleira não tem ações de todos os presets para aquela pisada, a pílula é cinza e não tem seta: não há o que
escolher, as ações são deste preset.

Toque na pílula para abrir o painel dela (`Pressing A`, `Holding A`, `A, second function`):

- `Same as every preset`, mostrando o que é (`Preset A, like everywhere else`). As ações próprias deste preset para a
  pisada ficam de lado. Elas voltam se você escolher `Different in this preset` antes de sair deste footswitch.
- `Different in this preset`: `Starts as a copy. What you change stays in this preset.`
- `Nothing in this preset`: `It does nothing here`.
- `Change it for every preset`: editar as ações de todos os presets para este footswitch
  ([abaixo](#editando-todos-os-presets)). A tecla do preset não tem essa opção.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Mover o anel branco para uma opção. |
| **knob MENU**: apertar, ou tocar em uma opção | Escolher a opção. |
| **EXIT**, **CTRL**, **EFX**, `Done` ou tocar acima do painel | Fechar o painel sem mudar nada. |

#### Editando todos os presets

![Editando todos os presets](../images/07_every.png)

`Change it for every preset` passa a tela para as ações de todos os presets deste footswitch. Uma faixa diz
`Editing every preset` e, quando alguns presets configuram essa pisada por conta própria, quantos são
(`3 presets keep their own setup`). A barra superior mostra `Done`. Adicione, mude e remova ações como sempre: elas
mudam em todos os presets, menos nesses (`Presets that set up A themselves are not changed.`). Só funções, cenas e
MIDI podem ser ações de todos os presets.

![A última linha: de volta a este preset](../images/07_every_end.png)

`Done`, **EXIT**, **CTRL**, **‹** ou a última linha, `Change A only in this preset` (com o nome do preset), voltam às
ações deste preset. As ações de todos os presets são guardadas quando você sai das telas dos footswitches; não é
preciso salvá-las. Remover uma delas a remove de todos os modos em que ela está (`Removed in every mode`).

### A segunda função

![O painel da segunda função](../images/07_second.png)

Um footswitch pode ter dois conjuntos de ações, e você alterna entre eles segurando o footswitch. `Second function`
mostra `Off` ou `On`; toque nela duas vezes (ou aperte o **knob MENU** sobre ela) para abrir o painel dela,
`A, second function`:

- `Same as every preset (Off)`: `Follows the setting for every preset`.
- `Off in this preset`: `One function: Press and Hold`.
- `On in this preset`: `Hold it 2 s to switch.`

![O footswitch A com a segunda função ligada: Tap tempo, com o nome TAP, em magenta](../images/07_second_on.png)

Quando ela está ligada, as linhas são `Press` (a primeira função) e `Second` (a segunda):

- Segure o footswitch por 2 s para passar para a outra função. A tela diz `A: second function` ou
  `A: first function`. Uma pisada mais curta é uma pisada normal, por mais tempo que você mantenha o pé em cima.
- Só as ações de `Press` funcionam. As ações de `Hold` e as ações que só valem enquanto o pé está em cima continuam
  na tela em cinza, marcadas `off`, com a linha `Hold actions are off.` Ligar a segunda função mostra
  `Second function: only Press actions work` quando o footswitch tem alguma dessas ações.
- O footswitch não passa para uma função que não tem ações.
- **Auto off.** Enquanto a segunda função está ligada, a linha `Auto off` define quanto tempo depois da última pisada
  nesse footswitch ele volta sozinho para a primeira função: `Off`, `5 s`, `10 s`, `15 s`, `30 s` ou `60 s`.
  Toque na linha para ir ao próximo valor. A tela diz `A: first function` quando isso acontece. Ele segue o ajuste da
  segunda função: com `On in this preset` o intervalo é do preset; com `Same as every preset` vale o definido para
  todos os presets (a linha o mostra, e tocar nela diz onde mudar). Manter o footswitch
  pressionado ou tocar no cartão dele conta como uma pisada.
- A função em que um footswitch está continua a mesma quando você troca de preset.

Só **A** a **D**, **BANK −** e **BANK +** têm esta linha e as seguintes. Editando todos os presets, o painel oferece
`Off` e `On`.

### Nome e cor

![O painel de nome e cor](../images/07_name.png)

Toque duas vezes em `Name and colour` para abrir o painel dela, `Name and colour of A`:

- `Name on the card`: o nome que o cartão do footswitch mostra no lugar do nome do bloco, com até 8 caracteres,
  digitado no teclado de nomes ([O teclado de nomes](03-saving.md#o-teclado-de-nomes)). `Automatic` mostra o que o
  footswitch faz. No modo Presets, um footswitch que carrega o preset dele continua mostrando isso (`Preset A`).
- As cores: `Automatic` e sete cores para a luz do footswitch. Toque em uma: ela é aplicada na hora e o painel
  continua aberto. `Automatic` pega a cor do primeiro bloco que o footswitch liga e desliga (branco quando ele não
  liga e desliga nenhum). A cor que você escolhe também vale para a luz de um footswitch com uma função (`Tap tempo`
  continua piscando, o afinador continua aceso), menos onde a cor mostra um estado: o footswitch de um preset
  continua branco no preset que está tocando, e `Pedal side A/B` continua verde ou vermelho.

O modo Cenas tem cores próprias (`Scenes mode has colours of its own`); os modos Presets e Stomp dividem um mesmo
conjunto. No modo Cenas, `Automatic` é ciano para um footswitch que chama uma cena.

Enquanto a [segunda função](#a-segunda-função) está ligada, a linha `Second name and colour` abre o mesmo painel
para ela, `Second name and colour of A`: o nome que o cartão mostra e a cor da luz enquanto a segunda função está
tocando (o cartão continua com `F2` no canto). A primeira cor é `Same as 1st` no lugar de `Automatic`: a segunda
função fica então com a cor da primeira. Com uma cor para cada uma, a luz mostra em qual função o footswitch está.

![O painel do segundo nome e cor](../images/07_name2.png)

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Mover o anel branco por `Name on the card` e pelas cores. |
| **knob MENU**: apertar, ou tocar | Abrir o teclado de nomes, ou escolher a cor. |
| **EXIT**, **CTRL**, **EFX**, `Done` ou tocar acima do painel | Fechar o painel. |

### Quando um footswitch age

Um footswitch age no momento em que você pisa nele, a não ser que ele ainda possa virar outra coisa:

- ele tem ações de `Hold`: age quando você tira o pé (se você segurar, quem age são as ações de `Hold`);
- a segunda função dele está ligada: age quando você tira o pé;
- ele faz parte de um par que tem ações: age um instante depois (0,18 s), caso o outro footswitch venha em seguida.

A linha de texto abaixo das linhas diz quando isso acontece. Quando a primeira ação de segurar é `Bank −`, `Bank +`,
`Preset −` ou `Preset +`, ela se repete cinco vezes por segundo enquanto você mantém o pé em cima.

### Pares e a tecla do preset

![O par A + B](../images/07_pair.png)

Um **par** são dois footswitches pisados juntos: o segundo até 0,18 s depois do primeiro. A tela dele
(`Pair A + B`) tem as linhas `Press` e `Hold`, como um footswitch:

- `Press` age quando você tira os pés.
- `Hold` age uma vez, quando você já segurou os dois por 0,7 s; tirar os pés depois disso não faz mais nada.
- As ações que só valem enquanto o pé está em cima duram enquanto os dois footswitches estão pisados.

De fábrica, `A + B` abre o afinador, `C + D` o looper, e **BANK −** com **BANK +** troca o modo dos footswitches, em
todos os modos e em todos os presets.

A **tecla do preset** (só no modo Presets) é o que acontece quando você pisa no footswitch do preset que já está
tocando. A tela dela é `Preset key`, `In Presets mode`, com as linhas `Press` e `Hold`. As ações de `Press` dela
valem nesse caso: o preset de fábrica `01A`, por exemplo, tem quatro ali. Com ações de `Hold`, segurar esse
footswitch faz essas ações agirem no lugar das ações de `Hold` do próprio footswitch, e a pisada age quando você tira
o pé; sem nenhuma, segurar faz o que a linha `Hold` do footswitch diz (de fábrica, o preset dele de novo, ou seja, as
ações de `Press`). As ações que só valem enquanto o pé está em cima duram enquanto esse footswitch está pisado. Os
footswitches externos e o MIDI só chegam às ações de `Press` dela, pelas funções `Preset A` a `Preset D`.

### Pedais e a chave da ponta

![Pedal de expressão 1](../images/07_pedal.png)

Toque em `EXP 1` ou `EXP 2` no mapa, ou aperte **EXP** na maioria das telas. A barra superior mostra
`Expression pedal 1`, abaixo dele o lado em uso (`Side A is active`) e onde o pedal está, em %, e à direita
`Pedal 1` e `Pedal 2` para trocar de pedal. As linhas são `Side A` e `Side B` no pedal 1, `Moves` no pedal 2. As
ações dos pedais são as mesmas em todos os modos dos footswitches ([Os pedais de expressão](#os-pedais-de-expressão)).

Abaixo dessas linhas, mais duas:

- `Toe switch` (`Flips A and B`): a tela da chave da ponta, `Toe switch`, `In every mode`, com uma linha, `Press`.
  De fábrica, ela alterna o pedal 1 entre os lados dele (`The toe switch flips between side A and side B.`).
  **EXIT** ali volta para o pedal.
- `Calibrate` (`Heel 0 · toe 200`): a calibração do pedal
  ([Calibrando os pedais de expressão](#calibrando-os-pedais-de-expressão)).

### Footswitches externos

Com um ou dois footswitches no jack EXP 2 ([O jack EXP 2](#o-jack-exp-2)), abra-os pela visualização em lista:
`External 1` e `External 2`. As telas deles dizem `In every mode` e têm as linhas `Press` e `Hold`, como **A** a
**D**. Um footswitch externo sem ações de `Press` faz o que Settings › `Pedals` › `Footswitch 1` (ou
`Footswitch 2`) diz, quando você tira o pé ([`Pedals`](12-global.md#pedals)).

### A tela de um CC MIDI

![A tela de um CC MIDI](../images/07_midi_cc.png)

Toque em `MIDI` no mapa, ou na linha de um control change na visualização em lista. A tela tem o nome do control
change (`MIDI CC 1`), diz `In every mode` e tem uma linha, `Moves`. Os cartões de baixo são o número, `Controller`, e o
valor em que ele age, `CC value`: `All` até você escolher um ([Só em um valor](#só-em-um-valor)).

| Controle | O que faz |
|---|---|
| **knob 1** | Outro control change (o 68 e o 69 são pulados: eles ajustam o andamento). |
| **knob MENU**: apertar sobre `Controller`, ou tocar nele | `Listening`: `Send a control change from your MIDI device. EXIT cancels.` O próximo que chegar é o escolhido. |
| **EXIT** enquanto escuta | Parar de escutar. |
| Outros controles | Como na tela de um footswitch. |

[O que um CC faz com as ações dele](#o-que-um-cc-faz-com-as-ações-dele) explica como o valor comanda as ações.

## O que uma ação faz

![O que uma ação faz: ligar e desligar um bloco](../images/07_target_block.png)

Toque duas vezes numa etiqueta, ou toque em **+**. A barra superior dá o nome da pisada (`Press A`, `Hold A`,
`Expression pedal 1 · Side A`), com o modo abaixo (`In Stomp mode`, `In every mode`) e, quando há espaço,
`Tap what it should do` ou `Hold MENU to remove it`. À direita, os tipos de ação:

| Tipo | O que faz |
|---|---|
| `Blocks` | Liga e desliga um bloco, ou move um dos knobs dele. |
| `Scenes` | Chama uma cena ([Tocando com cenas](06-scenes.md#tocando-com-cenas)). |
| `Functions` | Executa uma função: o afinador, o tap tempo, o próximo preset... ([abaixo](#funções)). |
| `Modulators` | Dispara um modulador ADSR ([Disparando um ADSR](08-modulators.md#disparando-um-adsr)). |
| `MIDI` | Manda uma mensagem MIDI para outros equipamentos. |

Um pedal oferece só `Blocks` e `MIDI`. As ações de todos os presets não têm `Blocks` nem `Modulators`.

O que você escolhe vale na hora, então dá para ouvir o resultado com o footswitch enquanto a tela está aberta.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Mover o anel branco por todas as escolhas e linhas, um tipo depois do outro. |
| **knob MENU**: apertar | Escolher o que está no anel. Numa linha: ligar ou desligar a linha, ou abrir o painel dela. Num valor MIDI: gire o **knob MENU** para mudar o valor e aperte de novo para parar. |
| **knob MENU**: segurar | Remover a ação. |
| **knobs 1, 2, 3** | Os valores dos cartões de baixo (os dois valores de um knob e a curva dele, o número e o canal do MIDI). |
| Tocar em um tipo ou em um bloco | Mostrar o tipo ou o bloco. |
| Tocar em uma escolha | Escolher a opção. |
| Tocar em uma linha | Ligar ou desligar a linha, ou abrir o painel dela. |
| Arrastar um valor para o lado | Mudar o valor. |
| Tocar em `Curve` ou `Sent` | A próxima escolha. |
| **EXIT** ou **‹** | Voltar. Uma ação nova sem escolha é descartada. |
| **EFX** | A cadeia (nada enquanto há um painel aberto). Uma ação nova sem escolha é descartada. |
| Footswitches, pedais | Funcionar normalmente. |
| **CTRL** | Nada. |
| Outros botões | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela); **EXP**: a tela do pedal de expressão 1). |

### Blocos

Os blocos da cadeia são retângulos no alto, ligados ou desligados como na cadeia. Toque em um para vê-lo; um ponto
âmbar marca o bloco em que a ação age. Abaixo deles, o nome e a posição do bloco (`2nd in the chain`) e o que fazer
com ele:

- `Turn it on and off`: cada pisada liga ou desliga o bloco.
- `Change a knob`: cada pisada move um dos knobs dele entre dois valores ([abaixo](#os-valores-de-um-knob)).

Um pedal tem três escolhas no lugar dessas:

- `On when it moves`: o bloco liga assim que o pedal sai do calcanhar, e desliga quando o pedal está de volta no
  calcanhar há meio segundo. É o clássico wah que liga sozinho.
- `On with this side` (só no pedal 1): o bloco fica ligado enquanto o pedal 1 está neste lado, e desligado no outro.
- `Change a knob`: o pedal move um knob do calcanhar à ponta.

Abaixo da escolha vêm as linhas do que ela faz:

- `Toggle` (em `Turn it on and off`): `Each press flips just this block`, ou seja, cada pisada inverte só este bloco,
  façam o que fizerem as outras ações do footswitch. Com dois blocos em `Toggle`, um ligado e o outro desligado, cada
  pisada troca um pelo outro. Para um control change MIDI: `Flips at each value from 64 up, ignores lower ones`
  ([O que um CC faz com as ações dele](#o-que-um-cc-faz-com-as-ações-dele)). Enquanto ele está ligado, as duas linhas
  seguintes ficam escondidas.
- `Only while held`: `On while your foot is down, off when you lift it`
  ([abaixo](#only-while-held-right-away-reversed)).
- `Reversed`: `Off when the switch is on, on when it is off`. Para um control change MIDI: `Off from 64 up, on below`.

### Os valores de um knob

![Um knob movido por um footswitch](../images/07_target_knob.png)

Com `Change a knob`, a linha `Knob` diz qual é o knob; toque nela para abrir o painel `Choose a knob`. Os cartões de
baixo guardam os valores dele:

- num footswitch: `Value when off` e `Value when on`. Cada pisada alterna o knob entre os dois. Eles começam no valor
  atual do knob e na ponta mais distante da faixa dele;
- num pedal: `Heel`, `Toe` e `Curve`. Eles começam com a faixa inteira;
- num control change MIDI: `At 0`, `At 127` e `Curve`.

![Um pedal movendo um knob](../images/07_target_pedal.png)

A `Curve` decide como o knob acompanha o pedal: `Linear`, `Slow` (ajuste mais fino perto do calcanhar) ou `Fast`
(ajuste mais fino perto da ponta). Um pedal pode mover quantos knobs você quiser.

Um knob também pode guardar um valor em cada cena: isso se ajusta onde você atribui um knob
([Atribuindo um footswitch a um knob](#atribuindo-um-footswitch-a-um-knob)), e
[Knobs nas cenas](06-scenes.md#knobs-nas-cenas) explica como funciona.

### Cenas

`Scene 1` a `Scene 4` (ou os nomes das cenas), depois `Next scene` e `Previous scene`. A linha `Right away`
(`Acts when you step on it, not when you lift your foot`) faz a cena mudar na descida do pé, também quando o
footswitch tem ações de `Hold`.

### Funções

![As funções](../images/07_target_functions.png)

| Função | O que faz |
|---|---|
| `Tap tempo` | Marca o andamento. |
| `Standby` | Põe a pedaleira em [espera](01-getting-around.md#repouso-espera-e-trava-de-palco). Deixe-a sozinha na lista: depois de uma ação que carrega um preset, o resto da lista não roda. |
| `Tuner` | Abre o afinador ([Afinador](09-tuner.md#o-afinador)). |
| `Looper` | Abre o looper ([Looper](10-looper.md#o-looper)). |
| `Drums` | Faz a bateria começar ou parar ([A bateria pelos footswitches](11-drums.md#a-bateria-pelos-footswitches)). |
| `Rhythm −`, `Rhythm +` | O ritmo de bateria anterior ou o próximo. A tela diz o nome dele. |
| `Pedal side A/B` | Alterna o pedal 1 entre o lado A e o lado B (`EXP 1: A`, `EXP 1: B`). |
| `Preset −`, `Preset +` | O preset anterior ou o próximo. |
| `Bank −`, `Bank +` | O banco anterior ou o próximo ([A seleção de banco](02-playing-live.md#a-seleção-de-banco)). Com Settings › `Presets` › `Bank change` em `Wait`, ou com a seleção de banco aberta, muda o banco mostrado ali. |
| `Banks` | Abre a seleção de banco; de novo, fecha a seleção. |
| `Preset A` a `Preset D` | Carrega aquele preset do banco que está tocando. No preset que já está tocando: a [tecla do preset](#pares-e-a-tecla-do-preset), as ações de `Press` dela. |
| `Next mode` | O próximo modo dos footswitches. |

A lista termina com `Remove this action`.

### Moduladores

`Modulators` lista os quatro moduladores com o tipo de cada um. Uma ação aqui dispara um modulador ADSR
([Disparando um ADSR](08-modulators.md#disparando-um-adsr)); a partir de uma linha `Press`, ele dura enquanto o
footswitch estiver pisado. Escolher um modulador desligado o transforma num ADSR (`Modulator 1 is now an ADSR`); um de
outro tipo fica como está e não dispara (`Modulator 2 is not an ADSR: it won't trigger`).

### Saída MIDI

![Uma ação MIDI](../images/07_target_midi.png)

`Send a control change` ou `Send a program change` (um pedal só manda control changes). A mensagem
`Goes out on the MIDI jack and on USB.` e o que ela faz:

- a partir de um footswitch, um control change alterna entre `Value when off` e `Value when on` como um bloco, e a
  luz do footswitch acompanha (`The switch flips between the two values and its light follows.`). Com
  `Only while held`, o valor de ligado sai enquanto o footswitch está pisado, e o valor de desligado quando você tira o
  pé;
- a partir de um pedal, ele acompanha o pedal do calcanhar à ponta;
- a partir de um control change MIDI recebido, ele acompanha o valor recebido, de 0 a 127;
- um program change é enviado quando o footswitch age, ou cada vez que um control change recebido chega com valor 64
  ou mais.

Os cartões: `Value when off`, `Value when on` e `Sent` (`On press`, `While held`, `On a long press`, `Right away`) ou
`Curve`; abaixo deles, `Controller` (ou `Program`) e `Channel`, nos **knobs 1** e **2**. Uma ação MIDI nova manda o
control change 80 (na ação de um control change MIDI: o número dele), 0 e 127, no canal 1.

### `Only while held`, `Right away`, `Reversed`

`Only while held` aparece nas ações de `Press` dos footswitches, dos pares, da tecla do preset e dos footswitches
externos sem segunda função. O bloco, o knob ou o control change volta ao que era quando você tira o pé. Para uma cena, uma função ou um
program change, que agem uma vez só, a linha diz `Right away`: eles agem na descida do pé, em vez de quando você tira
o pé.

No modo Cenas, pisar no footswitch de uma cena chama a cena, e o que o `Only while held` segura fica por cima dela
enquanto o pé está no footswitch, seja qual for a cena que vier nesse meio-tempo; quando você tira o pé, o bloco ou
um knob que muda com as cenas volta ao que a cena que está tocando tem. Segurar nunca altera uma cena nem deixa o
preset modificado.

`Reversed` desliga um bloco quando o footswitch está ligado, e liga o bloco quando o footswitch está desligado.

## Atribuindo um footswitch a um bloco

![Atribuindo um footswitch a um bloco: o B atribuído](../images/07_link_block.png)

Na cadeia, selecione um bloco e aperte **CTRL** ([A tela da cadeia](04-chain.md#a-tela-da-cadeia)). A barra
superior dá o nome do bloco e diz `In Stomp mode`; a tela diz `Step on a footswitch` e
`It will switch Gate 1. Hold it to use a long press.`

Os cartões são **A** a **D**, com o que cada um faz agora (`Now switches`, `Now`, `Every preset`, `Nothing yet` e
`Free`), e acima deles **BANK −**, `EXP 1`, `EXP 2`, `MIDI` e **BANK +**. Os que ligam e desligam este bloco ficam
acesos na cor dele (`On press`, `Switches it`).

Pise num footswitch: ele passa a ligar e desligar o bloco no modo Stomp, além do que já fazia, e a tela diz isso
(`B: Gate 1 on / off`). Ou segure o footswitch, para usar a pisada longa. Pise no mesmo footswitch de novo para tirar
a ação (`Action removed`). A tela continua aberta para o próximo.

A chave da ponta, os pedais, os footswitches externos e o MIDI recebem o bloco em todos os modos: um pedal liga o
bloco quando se move, um control change MIDI a partir de 64.

| Controle | O que faz |
|---|---|
| Pisar num footswitch | Fazer o footswitch ligar e desligar o bloco (se você segurar: a pisada longa dele). De novo: desfazer. |
| Mover um pedal, pisar na chave da ponta, mandar um control change MIDI | O mesmo, em todos os modos. |
| Tocar num cartão aceso ou numa pílula acesa | Abrir a ação dele ([O que uma ação faz](#o-que-uma-ação-faz)). |
| Tocar num cartão ou numa pílula apagados | O mesmo que pisar nele. `MIDI`: `Send a MIDI CC to assign it`. |
| Segurar um cartão ou uma pílula, ou segurar o **knob MENU** sobre ele | Remover as ações dele neste bloco. |
| **knob MENU**: girar | Mover o anel branco pelos cartões e pelas pílulas. |
| **knob MENU**: apertar | O mesmo que tocar. |
| **knob 1** | Outro bloco da cadeia. |
| **EFX** | A cadeia. |
| **CTRL**, **EXP**, **EXIT** ou **‹** | Voltar. |
| **knobs 2, 3** | Nada. |

### Quando o footswitch já faz alguma coisa em todos os presets

![A pergunta](../images/07_link_question.png)

Quando a pisada do footswitch usa as ações de todos os presets, um painel pergunta antes:
`BANK − is Bank 60 in every preset` (para segurar, começa com `A long press on`), com
`Replace it and BANK − switches Gate 1 in this preset only. Every other preset keeps Bank 60.`

- `Keep both`: o footswitch continua fazendo aquilo neste preset, e também liga e desliga o bloco.
- `Replace`: neste preset, ele só liga e desliga o bloco.
- `Cancel`: nada muda.

Vindo de um bloco, o anel branco começa em `Keep both`; vindo de um knob, em `Replace`. Os outros presets não mudam
em nenhum dos casos. Enquanto o painel está aberto, os footswitches, os pedais e o MIDI não fazem nada.

A chave da ponta, os pedais, os footswitches externos e os control changes MIDI não perguntam: a nova ação deles
substitui as ações de todos os presets neste preset.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Mover o anel branco entre `Keep both` e `Replace`. |
| **knob MENU**: apertar, ou tocar | Escolher a opção. |
| **EXIT**, `Cancel` ou tocar acima do painel | Cancelar. |
| **EFX**, **CTRL**, **EXP**, **knobs 1, 2, 3**, footswitches, pedais | Nada. |

## Atribuindo um footswitch a um knob

![Atribuindo um footswitch a um knob](../images/07_link_knob.png)

Na tela de um bloco, segure um valor com o dedo, ou gire o knob dele e aperte **EXP**
([O que move um knob](05-editing-blocks.md#o-que-move-um-knob)). A barra superior dá o nome do bloco e do knob; a
tela diz `Move a pedal or step on a switch` e
`It will move Threshold. Or send a MIDI control change. Hold a switch for a long press.`

Os cartões são `EXP 1`, `EXP 2` e **A** a **D**, com **BANK −** e **BANK +** acima deles. Os que movem este knob ficam
acesos na cor do bloco, com os valores (`20 » 100`, `Moves it`); os outros dizem quantas ações têm (`3 in use`) ou
`Free`. Abaixo deles, `Different in each scene` e `MIDI CC` (`Moved by CC 80` quando um control change move o knob).

Pise num footswitch (ou segure), mova um pedal ou mande um control change: o knob ganha uma ação, e a tela de o que
uma ação faz abre com essa ação, com os dois valores. Um footswitch recebe a ação no modo Stomp; o resto, em todos
os modos. Um footswitch cuja pisada usa as ações de todos os presets pergunta antes
([acima](#quando-o-footswitch-já-faz-alguma-coisa-em-todos-os-presets)).

`Different in each scene` (`Yes` ou `No`) dá ao knob um valor próprio em cada cena
([Knobs nas cenas](06-scenes.md#knobs-nas-cenas)).

| Controle | O que faz |
|---|---|
| Pisar num footswitch, mover um pedal, mandar um control change MIDI | Fazer o controle mover o knob, e abrir a ação. |
| Tocar num cartão aceso | Abrir a ação dele. |
| Tocar num cartão apagado | Uma ação nova a partir daquela tecla. `MIDI CC`: `Send a MIDI CC to assign it`. |
| Segurar um cartão, ou segurar o **knob MENU** sobre ele | Remover as ações dele neste knob. |
| Tocar em `Different in each scene`, ou **EFX** | Ligar ou desligar `Different in each scene`. |
| **knob MENU**: girar | Mover o anel branco pelos cartões e pelas duas linhas. |
| **knob MENU**: apertar | O mesmo que tocar. |
| **knob 1** | Outro knob do bloco. |
| **EXP**, **EXIT** ou **‹** | Voltar. |
| **CTRL**, **knobs 2, 3** | Nada. |

## Os pedais de expressão

O pedal embutido é o **pedal 1**. Ele tem dois lados, o **lado A** e o **lado B**, cada um com as suas ações; a
**chave da ponta** (aperte a ponta do pedal com força) alterna entre eles. A luz EXP mostra o lado: verde para o A,
vermelha para o B. Cada preset escolhe o lado em que começa ([Os knobs da tela inicial](#os-knobs-da-tela-inicial)). Um
segundo pedal no jack EXP 2 é o **pedal 2**, com um só conjunto de ações.

As ações dos pedais são as mesmas em todos os modos dos footswitches. O que uma ação de pedal pode fazer:

- mover um knob do valor `Heel` ao valor `Toe` dele, seguindo a `Curve` dele;
- ligar um bloco quando o pedal se move, ou com um lado do pedal 1;
- mandar um control change MIDI que acompanha o pedal.

Aperte **EXP** na maioria das telas para ver as ações do pedal 1 no lado em uso. Na tela de um bloco, ele mostra, em
vez disso, o que move o knob que você girou por último.

### O jack EXP 2

Settings › `Pedals` › `Pedal 2 jack` ([`Pedals`](12-global.md#pedals)) diz o que está conectado:
`A pedal`, `1 footswitch` ou `2 footswitches`.
Como footswitches, `External 1` e `External 2` funcionam como **A** a **D**, iguais em todos os modos
([Footswitches externos](#footswitches-externos)).

## Calibrando os pedais de expressão

![A calibração do pedal](../images/07_cal.png)

Se um pedal não alcança a faixa inteira, ou se a chave da ponta alterna sozinha, calibre o pedal. Abra os ajustes
(**GLOBAL**), selecione o grupo `Pedals` ([`Pedals`](12-global.md#pedals)) e aperte o **knob MENU** em `Pedal 1` ou
`Pedal 2`, ou toque nele. A linha `Calibrate` da tela de um pedal também abre a
calibração.

A barra superior diz `Calibrate pedal 1` e `Pedals move nothing while this is open`. O desenho acompanha o pedal, com
a leitura dele (0 a 255). A barra abaixo dele mostra o curso inteiro do pedal: a faixa calibrada, onde o pedal está
agora (branco) e onde começa a chave da ponta (vermelho). Os cartões de baixo são `Heel`, `Toe` e `Toe switch`.

![O passo 1 da calibração](../images/07_cal_step.png)

| Controle | O que faz |
|---|---|
| **knob MENU**: apertar, ou tocar no botão | `Start`, depois `Next`, depois `Save`. |
| **knob MENU**: girar, ou tocar em `Pedal 1` / `Pedal 2` | Escolher o pedal (não durante os passos). |
| **knobs 1, 2, 3** | Ajustar com precisão o calcanhar, a ponta e o ponto da chave da ponta, um passo de cada vez (não durante os passos). |
| **EXIT**, **GLOBAL** ou **‹** | Durante os passos: cancelar os passos, e nada muda. Fora deles: voltar. |
| Pedais | Não movem nada: eles só são medidos. |
| **EFX**, **CTRL** | Nada. |
| Outros botões, footswitches | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

### Como calibrar um pedal

1. Aperte o **knob MENU** (`Start`). O pedal 1 tem três passos (`Three steps: heel, toe, toe switch`), o pedal 2 tem
   dois.
2. `Rock the pedal all the way back to the heel.` Aperte o **knob MENU** (`Next`).
3. `Push the pedal all the way to the toe, without pressing the switch.` Aperte o **knob MENU**. No pedal 2, isto é
   `Save` e pronto.
4. Pedal 1: `Press the toe hard, down to the switch, and let go. No switch? Just save.` Aperte o **knob MENU**
   (`Save`).

A tela diz `Pedal 1 calibrated`. `Range too short: start again from the heel` quer dizer que o pedal quase não se
moveu. Se você pular a chave da ponta no passo 4, a tela diz `Pedal 1 calibrated · switch not pressed`: o ponto
antigo da chave continua, ou o pedal fica sem nenhum quando o ponto antigo cai dentro da nova faixa. A calibração é
guardada quando você sai da tela.

Com o jack EXP 2 configurado para footswitches, o pedal 2 diz
`The pedal 2 jack is set for footswitches: Settings, Pedal 2 jack.`

## Os knobs da tela inicial

![Os knobs da tela inicial](../images/07_knobs.png)

Os **knobs 1, 2, 3** nas telas iniciais giram três valores que o preset escolhe
([Os cartões dos knobs](01-getting-around.md#os-cartões-dos-knobs)). Escolha esses valores aqui: toque em `Knobs` no mapa
dos footswitches, ou segure um cartão de knob na tela inicial do modo Presets. A barra superior diz
`Home screen knobs` e `Kept in this preset`: a escolha é salva com o preset.

As linhas `Knob 1`, `Knob 2` e `Knob 3` mostram o que cada knob gira: um bloco e um dos valores dele
(`AC-Boost · Gain`), `Preset tempo`, `Preset volume`, ou um traço quando não gira nada.
`Knob 1 picks the block, knob 2 picks which of its values.` A última linha, `Pedal 1 starts on`, é o lado que o
pedal 1 assume quando o preset carrega: `Side A` ou `Side B`.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Mover o anel branco para uma linha. |
| **knob 1** | Em `Knob 1` a `Knob 3`: o que o knob gira (um bloco da cadeia, `Preset tempo`, `Preset volume`, nada). Em `Pedal 1 starts on`: o lado. |
| **knob 2** | O valor do bloco. |
| **knob MENU**: apertar | Um passo do **knob 1**. |
| Tocar em uma linha | Levar o anel até ela. Tocar de novo: um passo do **knob 1**. |
| Arrastar uma linha para o lado | O mesmo que girar o **knob 1**. |
| **EXIT**, **‹** ou **CTRL** | Voltar. |
| **EFX** | A cadeia. |
| **knob 3** | Nada. |
| Outros botões, footswitches | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

Os control changes MIDI 16 a 21 também giram os knobs da tela inicial ([abaixo](#mensagens-midi-fixas)).

## MIDI

A pedaleira tem um jack MIDI (TRS) e MIDI pela USB. Settings › `MIDI` escolhe por onde ela escuta e em quais canais
([`MIDI`](12-global.md#midi)):

- `MIDI in`: `Jack only`, `USB only` ou `Jack and USB`.
- `Jack channel` e `USB channel`: Omni (todos os canais) ou um canal, de 1 a 16.

Toda mensagem recebida também é repassada para as duas saídas, quer a pedaleira escute essa mensagem, quer não.

### Program changes

Um program change carrega um preset: de 0 a 119 carregam `01A` a `30D` (acima de 119: `30D`). Depois do control
change 0 com valor 1, eles carregam `31A` a `60D`; o control change 0 com valor 0 volta para a primeira metade. Com
outros valores do control change 0, os program changes não fazem nada.

### O que um CC faz com as ações dele

Um control change MIDI (CC) com ações funciona como um footswitch, igual em todos os modos dos footswitches. Dê ações
a ele na tela dele ([A tela de um CC MIDI](#a-tela-de-um-cc-midi)), ou mande-o enquanto atribui um footswitch a um bloco
ou a um knob. O CC 0, o 68 e o 69 não podem ter ações.

- Um knob e um control change MIDI enviado acompanham o valor: 0 é o valor `At 0`, 127 o valor `At 127`.
- Um bloco fica ligado de 64 para cima e desligado abaixo disso (`Reversed`: ao contrário).
- Um bloco com o `Toggle` ligado se inverte cada vez que chega um valor de 64 ou mais; valores menores não fazem nada. Use com
  um controlador que manda sempre o mesmo valor, como 127, a cada pisada. Se o próprio controlador alterna entre 127
  e 0, um valor por pisada, deixe o `Toggle` desligado, senão seriam necessárias duas pisadas. Nesse caso a primeira
  pisada pode não fazer nada, se pedir o estado em que o bloco já está; para inverter a cada pisada, veja
  [Um controlador que alterna entre 127 e 0](#um-controlador-que-alterna-entre-127-e-0).
- Uma função, uma cena e um program change são executados cada vez que chega um valor de 64 ou mais. Um modulador
  dispara a partir de 64 e para abaixo disso.

#### Só em um valor

Ligue `Only at one value` em uma ação de um CC MIDI para ela agir só quando o CC chega com um valor exato, como o CC 20
com valor 5. Qualquer outro valor não faz nada com essa ação. Toda ação começa em `All`: ela segue todos os valores.

O jeito mais rápido é a própria tela do CC: gire o **knob 2** em `CC value`, ou toque nele para usar o último valor que
chegou desse CC (outro toque: `All`). Com o cursor em uma ação, é o valor dela. Com o cursor no **+**, o cartão mostra um
`+` e é o valor que a próxima ação vai ter. Em qualquer outro lugar, é o de todas (`Several`: elas têm valores
diferentes, então escolha uma ação antes). A chave abaixo é o mesmo ajuste na tela da própria ação.

- O valor começa no último que chegou desse CC, ou em 127. O 0 que muitos controladores mandam ao soltar um botão não
  conta: para usar o 0, gire o knob. Mude em `CC value`: toque nele e gire o knob MENU, ou arraste
  para os lados. Em um knob ou uma mensagem MIDI, gire o knob 3.
- A ação acontece cada vez que o valor chega. Um bloco liga (`Reversed`: desliga, `Toggle`: se inverte), um knob vai
  para o valor em `Sets`, um control change é enviado com o valor em `Sends`, e uma função, uma cena ou um program
  change é executado. Um modulador recebe um toque curto.
- Dê várias ações ao mesmo CC, cada uma com o seu valor, para escolher entre elas com um só controlador: por exemplo o
  CC 20 com valor 1 para a cena 1 e com valor 2 para a cena 2. Para ligar e desligar um bloco, crie duas ações, uma
  para cada valor, a segunda com o `Reversed` ligado.
- Ao atribuir a partir de um bloco, um CC que já tem ações para um só valor nesse bloco ganha mais uma, para o valor que
  você mandar. O mesmo valor de novo a remove.

Um firmware anterior a esta opção ignora essas ações, e um preset salvo nele as perde. Salvar os controles no waveod
Studio 0.6.0 ou anterior também as apaga.

Um CC com ações, neste preset ou em todos os presets, faz o que elas dizem em vez da função fixa dele, descrita
abaixo, em qualquer valor.

#### Um controlador que alterna entre 127 e 0

Alguns controladores mandam 127 em uma pisada e 0 na seguinte. Para inverter um bloco a cada pisada, seja qual for o
estado em que o preset o deixa, dê ao CC duas ações nesse bloco, as duas com o `Toggle` ligado: uma com `CC value` 127,
a outra com 0. Se o bloco já tem ali uma ação em `All`, mude essa para 127 e acrescente só a de 0: deixada em `All`, ela
inverteria o bloco de volta a cada 127.

Não serve para um botão que manda 127 ao pisar e 0 ao soltar: o bloco se inverteria duas vezes a cada pisada. Para
esse, basta uma ação com o `Toggle` ligado, em `All`.

### Mensagens MIDI fixas

| CC | O que faz |
|---|---|
| 7 | Volume do preset (0–100; valores maiores contam como 100). |
| 11 | A posição do pedal 1 (0–100). |
| 13 | O lado do pedal 1: A abaixo de 64, B a partir de 64. |
| 16, 18, 20 | Knob 1, 2, 3 da tela inicial numa posição (0–100 % da faixa dele). |
| 17, 19, 21 | Knob 1, 2, 3 da tela inicial um passo para baixo (abaixo de 64) ou para cima. |
| 22, 23 | Banco seguinte / anterior, na hora (seja qual for o ajuste `Bank change`). Com a seleção de banco aberta: o banco que ela mostra. |
| 24, 25 | Preset seguinte / anterior. |
| 26, 27, 28 | A seleção de banco: abrir (64 para cima) ou voltar para a tela inicial. Com ela aberta, o 26 e o 27 mostram o banco seguinte e o anterior. |
| 29 | Modo Presets (abaixo de 64) ou modo Stomp. |
| 30 | Cena 1–4 (valores 0–3). |
| 31 | Modo dos footswitches: 0 Presets, 1 Stomp, 2 Cenas, 3–127 o próximo. |
| 43–54 | O bloco na posição 1–12 da cadeia: desligado (abaixo de 64) ou ligado. |
| 58, 59, 92 | Afinador, looper, bateria eletrônica: abrir (64 para cima) ou voltar para a tela inicial. |
| 60–67 | Looper: 60 gravar / sobrepor, 61 gravação automática, 62 parar (abaixo de 64) / tocar, 63 desfazer / refazer, 64 apagar, 65 / 66 nível de gravação / de reprodução, 67 depois (abaixo de 64) / antes dos efeitos. |
| 68, 69 | Andamento: o CC 69 é o BPM (40–300). Depois de CC 68 = 1, o CC 69 soma 128 (até CC 68 = 0). |
| 70 | Tap tempo. |
| 71–74 | O que **A** a **D** fazem no modo Stomp. |
| 75, 76, 77 | Reverso, meia velocidade e sync do looper: desligado (abaixo de 64) ou ligado. |
| 93 | Bateria eletrônica: parar (abaixo de 64) ou tocar. |
| 94 | Ritmo da bateria (0–99; 100–119 para os seus ritmos 1–20). |
| 95 | Volume da bateria. |

### Enviando MIDI

Um footswitch, um pedal ou um control change recebido pode mandar control changes e program changes
([Saída MIDI](#saída-midi)). Eles saem pelo jack MIDI e pela USB ao mesmo tempo. A pedaleira também pode mandar o
andamento dela como clock MIDI, e seguir um clock recebido: Settings › `MIDI` › `Tempo from` e `Send clock`
([`MIDI`](12-global.md#midi)).

## Ações de todos os presets

![As ações de todos os presets](../images/07_global_map.png)

As ações de todos os presets pertencem à pedaleira, não a um preset. Elas só podem ser funções, cenas e MIDI. De
fábrica, elas são:

- Modo Presets: **A** a **D** carregam os presets A a D do banco, pisando ou segurando; **BANK −** e **BANK +** trocam
  de banco, pisando ou segurando.
- Modo Stomp: **BANK −** e **BANK +** trocam de banco quando você pisa. **A** a **D** não têm nenhuma: cada preset
  define as deles.
- Modo Cenas: **A** a **D** chamam as cenas 1 a 4; **BANK −** e **BANK +** trocam de banco, pisando ou segurando.
- Todos os modos: `A + B` abre o afinador, `C + D` o looper, e **BANK −** com **BANK +** troca o modo dos
  footswitches.
- A chave da ponta alterna o pedal 1 entre o lado A e o lado B.

Um preset usa as ações de todos os presets para uma pisada, a não ser que tenha ações próprias para aquela pisada ou
que a tenha desligado (`Nothing here`).

Para ver todas, abra Settings › `Pedals` › `Actions of every preset` (a linha mostra quantas são; veja
[`Pedals`](12-global.md#pedals)). O mapa dos footswitches abre com `Every preset`
abaixo do título, sem a tecla do preset, os knobs e os moduladores. As telas dos footswitches dele editam as ações de
todos os presets, como [Editando todos os presets](#editando-todos-os-presets) faz. Elas são guardadas quando você sai
dessas telas.

### Como mudar uma ação de todos os presets só para um preset

1. No mapa dos footswitches, abra o footswitch. A linha dele mostra as etiquetas cinza e `Every preset`.
2. Toque na pílula e escolha `Different in this preset`. As ações são copiadas para o preset.
3. Mude, adicione ou remova ações: elas ficam neste preset.
4. Salve o preset. Os outros presets continuam com as ações de todos os presets.

Para desligar a pisada de um footswitch em um preset, escolha, em vez disso, `Nothing in this preset` na pílula. Para
voltar às ações de todos os presets, escolha `Same as every preset`.

### Como mudar uma ação para todos os presets

1. No mapa dos footswitches, abra o footswitch.
2. Toque na pílula e escolha `Change it for every preset`.
3. Mude as ações e toque em `Done`. Os presets com ações próprias para aquela pisada continuam com elas.

Ou abra Settings › `Pedals` › `Actions of every preset` e depois o footswitch: a tela dele edita as ações de todos os
presets diretamente, sem pílula.
