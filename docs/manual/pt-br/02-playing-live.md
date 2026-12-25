# 2. Tocando ao vivo

Este capítulo é sobre tocar: trocar de preset, ligar e desligar blocos e chamar cenas com os pés. Ele mostra os três
modos dos footswitches e as telas iniciais deles, dois footswitches pisados juntos, a seleção de banco, a lista de
presets e o que as luzes dos footswitches querem dizer.

## Presets e bancos

A pedaleira guarda 240 presets em 60 bancos de quatro. O número de um preset é o banco e a letra dele: `01A` é o
primeiro preset do banco 1, `60D` é o último. As letras correspondem aos footswitches **A** a **D**.

Os footswitches funcionam em um de três modos:

- Modo Presets: **A** a **D** carregam os quatro presets do banco.
- Modo Stomp: **A** a **D** ligam e desligam blocos, como uma fileira de pedais.
- Modo Cenas: **A** a **D** chamam as quatro cenas do preset.

Cada modo tem a sua própria tela inicial; segure **EXIT** para voltar a ela de quase qualquer lugar. A pedaleira
começa no modo em que você a deixou. Para trocar de modo, toque no botão do modo na barra superior ou pise em
**BANK −** e **BANK +** juntos
([Escolhendo o modo dos footswitches](01-getting-around.md#escolhendo-o-modo-dos-footswitches)). **EFX** não muda o modo:
nas telas iniciais ele abre a cadeia, como apertar o **knob MENU**.

O que cada footswitch faz é parte do preset, ou vale para todos os presets, e você pode mudar isso
([Footswitches, pedais e MIDI](07-controls.md)). Este capítulo descreve os footswitches como vêm de fábrica.

## A tela inicial do modo Presets

![A tela inicial no modo Presets](../images/02_preset.png)

A tela inicial do modo Presets. Abaixo da [barra superior](01-getting-around.md#a-barra-superior), de cima para baixo:

- **A cadeia**: uma linha de retângulos, um para cada bloco, na cor da categoria dele enquanto está ligado e cinza
  enquanto está desligado. Uma cadeia que se divide em duas mostra as duas pistas, uma acima da outra.
- **O preset**: o número dele em letras grandes âmbar e o nome, com o amplificador e o gabinete da cadeia abaixo do
  nome (`Brit 50JP · Brit MD 4x12`). Um preset sem amplificador ou sem gabinete mostra ali `Factory preset` ou
  `User preset`, e uma posição sem nenhum preset mostra `(empty)`.
- **Quatro pílulas** sobre **A** a **D**: o que os footswitches fazem. Como vem de fábrica, elas mostram os quatro
  presets do banco, o que está tocando em âmbar. Um footswitch que faz outra coisa mostra isso como a tela inicial do
  modo Stomp mostraria (aceso enquanto está ligado), e um que não faz nada mostra `Nothing`.
- **Os cartões dos knobs**: os [knobs da tela inicial](01-getting-around.md#os-cartões-dos-knobs), os três valores que o
  preset põe nos **knobs 1, 2, 3**. Cada cartão mostra o nome do valor, a categoria do bloco dele (`DYN`) e o valor.
  Um cartão de andamento mostra `Global` enquanto o andamento global está em uso, já que nesse caso o andamento do
  próprio preset não é o que está tocando.

Com alterações não salvas, o botão de salvar da barra superior fica âmbar.

| Controle | O que faz |
|---|---|
| **A**–**D** | Carregar esse preset do banco. Ele carrega quando você tira o pé, ou quando você mantém o footswitch pisado por 0,7 s. |
| **A**–**D** no preset que está tocando | A [tecla do preset](07-controls.md#pares-e-a-tecla-do-preset): o que o preset define para quando você pisa de novo no footswitch dele. No `01A` ela liga e desliga um grupo de quatro blocos: todos ligados, e todos desligados na vez seguinte. Enquanto ela age, a luz dela pisca em branco. Nada, a menos que o preset defina isso. |
| **BANK −**, **BANK +** | Abrir a seleção de banco no banco anterior ou no próximo ([abaixo](#a-seleção-de-banco)). O preset que está tocando continua até você escolher outro lá. Segure para continuar passando. |
| **knob MENU**: girar | O preset anterior ou o próximo. |
| **knob MENU**: apertar, ou **EFX** | A cadeia ([A cadeia](04-chain.md#a-tela-da-cadeia)). |
| **knobs 1, 2, 3** | Girar os três knobs da tela inicial. |
| **CTRL** | O mapa dos footswitches: o que os footswitches, os pedais, o MIDI e os knobs fazem ([O mapa dos footswitches](07-controls.md#o-mapa-dos-footswitches)). |
| Tocar em um bloco | A tela do bloco ([A tela de um bloco](05-editing-blocks.md#a-tela-de-um-bloco)). |
| Segurar um bloco | Ligar ou desligar o bloco (antes, uma barra se enche ao longo da parte de baixo dele; [Usando a tela sensível ao toque](01-getting-around.md#usando-a-tela-sensível-ao-toque)). |
| Tocar no número ou no nome do preset | A lista de presets ([abaixo](#a-lista-de-presets)). |
| Deslizar o nome do preset para a esquerda ou para a direita | O próximo preset (para a esquerda) ou o anterior. |
| Deslizar o nome do preset para cima ou para baixo | O mesmo que pisar em **BANK +** (para cima) ou em **BANK −** (para baixo). |
| Tocar em uma pílula | O mesmo que pisar no footswitch dela. |
| Arrastar um cartão de knob | Girar o valor do cartão. |
| Segurar um cartão de knob | Escolher o que os três knobs giram (`Home screen knobs`, [Os knobs da tela inicial](07-controls.md#os-knobs-da-tela-inicial)). |
| **EXIT** | Nada: esta é a tela inicial. |
| Outros botões | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

## A tela inicial do modo Stomp

![A tela inicial no modo Stomp](../images/02_stomp.png)

A tela inicial do modo Stomp. Cada cartão é um footswitch, posicionado como os footswitches na pedaleira: **A** a
**D** na parte de baixo, **BANK −** e **BANK +** acima de **C** e **D**. O número e o nome do preset ficam no canto superior
esquerdo.

Um cartão mostra o que o footswitch dele faz quando você pisa nele:

- normalmente um bloco, pelo nome (`Blues OD`), ou alguns blocos: o nome do primeiro e quantos mais (`Blues OD +2`);
- ou uma função, como `Tap tempo` (com o andamento abaixo, `120 BPM`) ou `Bank 02` em **BANK +**.

Um cartão que liga e desliga alguma coisa mostra `On` ou `Off` abaixo do nome e, enquanto está ligado, ganha a cor do
bloco dele (ou a cor que você deu ao footswitch). O ponto no canto superior direito fica cheio enquanto está ligado e
vira um anel enquanto está desligado. Na parte de baixo de um cartão, `Hold: Tuner` (por exemplo) diz o que segurar
o footswitch faz, e `Every preset` diz que o que ele faz vale para todos os presets. Um footswitch com segunda função
mostra `F2` no canto enquanto a segunda função está valendo
([A segunda função](07-controls.md#a-segunda-função)).

A linha de texto entre as duas linhas de cartões diz o que os pares fazem: `A + B` (`Tuner`), `B + C` (nada, como vem
de fábrica) e `C + D` (`Looper`); veja [Dois footswitches de uma vez](#dois-footswitches-de-uma-vez). Ela só informa:
tocar nela não faz nada.

| Controle | O que faz |
|---|---|
| **A**–**D** | O que o cartão mostra: normalmente ligar ou desligar o bloco ou os blocos dele. |
| **BANK −**, **BANK +** | Como no modo Presets: a seleção de banco no banco anterior ou no próximo. Segure para continuar passando. |
| Tocar em um cartão | O mesmo que pisar no footswitch dele. |
| Segurar um cartão | A tela do bloco dele ([A tela de um bloco](05-editing-blocks.md#a-tela-de-um-bloco)). Um cartão sem bloco abre a tela desse footswitch ([A tela de um footswitch](07-controls.md#a-tela-de-um-footswitch)). |
| **knob MENU**: girar | O preset anterior ou o próximo. |
| **knob MENU**: apertar, ou **EFX** | A cadeia. |
| **knobs 1, 2, 3** | Girar os knobs da tela inicial do preset, como na tela inicial do modo Presets (aqui eles não aparecem). |
| **CTRL** | O mapa dos footswitches. |
| **EXIT** | Nada: esta é a tela inicial. |
| Outros botões | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

### As visualizações da tela Stomp

O ajuste Settings › `Display` › `Stomp screen` ([`Display`](12-global.md#display)) escolhe a aparência desta tela:
`Cards` (acima, como vem de fábrica), `Cards + badges` ou `Chain`.

![A tela inicial do modo Stomp com Stomp screen em Cards + badges](../images/02_stomp_badges.png)

`Cards + badges` acrescenta a cadeia numa linha logo abaixo da barra superior, como na tela inicial do modo Presets:
a categoria de cada bloco na cor dele enquanto está ligado, cinza enquanto está desligado. Os cartões abaixo são os
mesmos, um pouco mais baixos. Toque num bloco para abrir a tela dele ([A tela de um bloco](05-editing-blocks.md#a-tela-de-um-bloco)),
segure para ligá-lo ou desligá-lo.

![A tela inicial do modo Stomp com Stomp screen em Chain](../images/02_stomp_chain.png)

Em `Chain`, a cadeia do preset ocupa a parte de cima, desenhada como na tela da cadeia: as duas ou três linhas dela,
o split e o merge onde eles estão, e a categoria de cada bloco sobre o nome do efeito (com três linhas, só a
categoria). Um bloco fica na cor dele enquanto está ligado, cinza enquanto está desligado, e acompanha os
footswitches. **A** e **B** ficam abaixo dela, e **C** e **D** são cortados em dois, como os footswitches na
pedaleira: as metades de cima são **BANK −** e **BANK +**, as de baixo **C** e **D**. Entre a cadeia e os cartões, a linha dos
pares diz o que `A + B`, `B + C` e `C + D` fazem. O número e o nome do preset ficam só na barra superior.

Em `Chain` a cadeia é só para ver: tocar nela não faz nada. Os cartões funcionam como na tabela acima. Cada um deles
diz embaixo o que segurar o footswitch faz; nos cartões de meia altura (**BANK −**, **BANK +**, **C**
e **D**) é a segunda das duas linhas, e um nome comprido termina em `...`. Enquanto **C** ou **D** está na segunda função, essa linha começa com **F2**.

## A tela inicial do modo Cenas

![A tela inicial no modo Cenas](../images/02_scenes.png)

A tela inicial do modo Cenas, feita para tocar com cenas. Uma cena é uma versão do mesmo preset: quais blocos estão
ligados, e alguns valores de knobs. Cada preset tem quatro, e chamar uma delas muda o som sem nenhum corte. Você cria
e muda as cenas na cadeia; [Onde as cenas são editadas](06-scenes.md#onde-as-cenas-são-editadas) explica como.

De cima para baixo:

- o número e o nome do preset no canto superior esquerdo, e **BANK −** e **BANK +** acima de **C** e **D**, com o que
  eles fazem (`Bank 60`, `Bank 02`);
- a cadeia, como na tela inicial do modo Presets, mas sempre numa linha só: cada bloco na cor dele enquanto está
  ligado na cena que está tocando;
- as quatro cenas em **A** a **D**: cada cartão tem o nome da cena (`Scene 2` até você dar um nome a ela) e, ao longo
  da parte de baixo, uma marca para cada bloco da cadeia, na cor do bloco quando ele está ligado nessa cena. A cena
  que está tocando tem uma moldura e mostra `Playing` (`2 · playing` quando a cena tem um nome próprio); ela fica
  âmbar, ou da cor que você deu ao footswitch dela ([Nome e cor](07-controls.md#nome-e-cor)).

Na imagem, a cena 2 está tocando, com o delay ligado; a cena 3 também tem a modulação ligada.

| Controle | O que faz |
|---|---|
| **A**–**D** | Chamar as cenas 1 a 4. |
| **BANK −**, **BANK +** | Como no modo Presets: a seleção de banco no banco anterior ou no próximo. Segure para continuar passando. |
| Tocar em uma cena | Chamar a cena. |
| Segurar uma cena | Editar a cena: ela passa a tocar e a cadeia abre ([Onde as cenas são editadas](06-scenes.md#onde-as-cenas-são-editadas)). |
| Tocar no cartão de **BANK −** ou de **BANK +** | O mesmo que pisar nesse footswitch. |
| Tocar em um bloco | A tela do bloco ([A tela de um bloco](05-editing-blocks.md#a-tela-de-um-bloco)). |
| Segurar um bloco | Ligar ou desligar o bloco na cena que está tocando. |
| **knob MENU**: girar | O preset anterior ou o próximo. |
| **knob MENU**: apertar, ou **EFX** | A cadeia. |
| **knobs 1, 2, 3** | Girar os knobs da tela inicial do preset, como na tela inicial do modo Presets (aqui eles não aparecem). |
| **CTRL** | O mapa dos footswitches. |
| **EXIT** | Nada: esta é a tela inicial. |
| Outros botões | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

Chamar uma cena a partir de outra tela (a cadeia, por exemplo) mostra o nome dela numa mensagem.

### As visualizações da cadeia

O ajuste Settings › `Display` › `Scenes screen` ([`Display`](12-global.md#display)) escolhe a aparência desta tela:
`Cards` (acima, como vem de fábrica), `Chain` ou `Chain + bank`.

![A tela inicial do modo Cenas com Scenes screen em Chain](../images/02_scenes_chain.png)

Em `Chain`, um pequeno mapa da cadeia do preset ocupa a parte de cima, organizado como a tela da cadeia (as duas ou
três linhas dela, com o split e o merge onde eles estão): cada bloco na cor dele enquanto está ligado, cinza enquanto
está desligado. O mapa acompanha a cena que você chama. As quatro cenas ficam abaixo dele, como teclas grandes; o
número e o nome do preset ficam só na barra superior, e os cartões de **BANK −** e **BANK +** saem da tela (os
footswitches continuam funcionando). O mapa é só para ver: tocar nele não faz nada.

![A tela inicial do modo Cenas com Scenes screen em Chain + bank](../images/02_scenes_chain_bank.png)

`Chain + bank` é igual, mas com as teclas **C** e **D** cortadas em duas, como os footswitches na pedaleira: as
metades de cima são **BANK −** e **BANK +** (tocar nelas é o mesmo que pisar nesse footswitch), as de baixo são as
cenas 3 e 4.

Nesta visualização, uma tecla com segunda função ou com uma ação própria no segurar diz isso no cartão
e enquanto está na segunda função o cartão mostra essa função, marcada com **F2**.

Os controles são os da tabela acima, sem a linha de blocos.

## Dois footswitches de uma vez

Pise em dois footswitches vizinhos ao mesmo tempo para chegar a algumas coisas sem olhar. Eles funcionam do mesmo
jeito nos três modos.

| Controle | O que faz |
|---|---|
| **A** + **B** | Abrir o afinador ([Afinador](09-tuner.md#o-afinador)). |
| **B** + **C** | Nada, como vem de fábrica. |
| **C** + **D** | Abrir o looper ([Looper](10-looper.md#o-looper)). |
| **BANK −** + **BANK +** | O próximo modo dos footswitches (`Next mode`). Numa tela inicial aparece a tela inicial do novo modo; em outra tela você fica onde está, e uma mensagem como `Stomp mode` diz o novo modo. |

O segundo footswitch tem de ser pisado até 0,18 s depois do primeiro. Para que um par ainda possa se formar, um
footswitch que faz parte de um par que faz alguma coisa espera esse tempo antes de agir: nos modos Stomp e Cenas
você pode notar isso ([Quando um footswitch age](07-controls.md#quando-um-footswitch-age)). No modo Presets, **A** a
**D** e **BANK −**, **BANK +** já agem quando você tira o pé, porque também fazem alguma coisa quando segurados.

## A seleção de banco

![A seleção de banco](../images/02_bank.png)

É o que **BANK −** e **BANK +** abrem, com Settings › `Presets` › `Bank change` em `Wait` (como vem de fábrica;
[`Presets`](12-global.md#presets)). Ela mostra um banco, organizado como os footswitches: os quatro presets dele na
parte de baixo, sobre **A** a **D**, cada um com o nome e o número, e acima de **C** e **D** os bancos para onde
**BANK −** e **BANK +** vão (`Bank 01`, `Bank 03`). No canto superior esquerdo ficam o número do banco e o preset que
continua tocando (`Still playing 01A Matribox II PRO`; `Playing` quando o banco mostrado é o que está tocando, e aí o
preset dele que está tocando mostra `Playing` no cartão). Nada muda o som até você escolher: olhe os bancos enquanto
toca, depois pise no preset que quiser. As seis luzes dos footswitches piscam juntas em ciano enquanto a tela está
aberta, e as letras dos cartões piscam junto com elas.

| Controle | O que faz |
|---|---|
| **BANK −**, **BANK +** | O banco anterior ou o próximo (depois do banco 60 vem o banco 1 de novo). Segure para continuar passando. |
| **A**–**D** | Carregar esse preset do banco mostrado e fechar a tela. |
| **EXIT** ou **‹** | Fechar a tela. O preset que está tocando continua. |
| **knob MENU** ou **knob 1**: girar | O banco anterior ou o próximo. |
| **knob MENU**: apertar | A lista de presets inteira, no lugar desta tela ([abaixo](#a-lista-de-presets)). |
| Tocar em um preset | Carregar o preset e fechar a tela. |
| Tocar no cartão de **BANK −** ou de **BANK +** | O banco anterior ou o próximo. |
| Deslizar o número do banco para o lado | O próximo banco (para a esquerda) ou o anterior. |
| **EFX**, **CTRL**, **knobs 2, 3** | Nada. |
| Outros botões | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

Com `Bank change` em `Instant`, **BANK −** e **BANK +** carregam na hora o preset com a mesma letra no banco anterior
ou no próximo (`01B` → `02B`), e esta tela não abre. Segurar um deles continua passando nos modos Presets e Cenas; no
modo Stomp, cada passo é uma pisada.

A ação `Banks`, dada a um footswitch ou a uma mensagem MIDI, abre a seleção de banco no banco que está tocando
([Funções](07-controls.md#funções)). Os control changes MIDI 26 a 28 também a abrem
([Mensagens MIDI fixas](07-controls.md#mensagens-midi-fixas)).

### Como trocar de banco enquanto toca

1. Pise em **BANK +** ou **BANK −** até aparecer o banco que você quer. O preset que está tocando continua.
2. Pise em **A**, **B**, **C** ou **D**. Esse preset carrega e a tela fecha.

## A lista de presets

![A lista de presets](../images/02_presets.png)

Todos os 240 presets, um banco por linha, em colunas **A** a **D**, como os footswitches. O preset que está tocando
fica em âmbar (com um `*` depois do nome se tiver alterações não salvas), o número do banco dele também, e o anel
branco marca onde você está na lista. A linha abaixo do título diz o que está tocando
(`Playing 01A Matribox II PRO · A to D load from the selected bank`). Abra a lista tocando no preset na barra
superior ou na tela inicial do modo Presets, com o cartão `Presets` da tela do menu, ou apertando o **knob MENU** na
seleção de banco.

Enquanto a lista está aberta, os footswitches escolhem presets nela em vez de fazer o trabalho de sempre.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Mover o anel branco um preset. |
| **knob 1** | Mover o anel branco um banco. |
| **knob MENU**: apertar | Carregar o preset em que está o anel. A lista continua aberta. |
| Tocar em um preset | Carregar o preset. A lista continua aberta. |
| Segurar um preset | Apagar o preset, depois de uma pergunta ([Apagar um preset](03-saving.md#apagar-um-preset)). |
| Arrastar a lista para cima ou para baixo | Rolar pelos bancos. |
| **BANK −**, **BANK +** | Mover o anel branco um banco. Nada carrega, então você pode olhar adiante enquanto toca. |
| **A**–**D** | Carregar esse preset do banco em que está o anel, e fechar a lista. |
| **CTRL** | Apagar o preset em que está o anel, depois da mesma pergunta. |
| **EXIT** ou **‹** | Fechar a lista. |
| **EFX** | A cadeia. |
| **knobs 2, 3** | Nada. |
| Outros botões | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

### Como pular para um preset distante com os pés

1. Abra a lista de presets (toque no preset na barra superior).
2. Pise em **BANK +** ou **BANK −** até o anel estar no banco que você quer. O som ainda não muda.
3. Pise em **A**, **B**, **C** ou **D**. Esse preset carrega e a lista fecha.

## As luzes dos footswitches

Cada footswitch tem uma luz que mostra o que ele faz no modo em que você está.

| Onde | O que as luzes mostram |
|---|---|
| Modo Presets | O footswitch do preset que está tocando fica branco; os outros ficam apagados. **BANK −** e **BANK +** ficam brancos. Pisar na tecla do preset faz a luz dele piscar em branco por alguns segundos. |
| Modo Stomp | Um footswitch que liga e desliga blocos fica aceso enquanto eles estão ligados, e apagado enquanto estão desligados. Um footswitch com uma função mostra qual é: `Tap tempo` pisca em amarelo acompanhando o andamento, o afinador e o looper ficam verdes, a bateria e `Rhythm −` / `Rhythm +` vermelhos, `Preset +` e `Preset −` amarelos, `Next mode` azul, `Banks` ciano, `Pedal side A/B` verde no lado A e vermelho no lado B; **BANK −** e **BANK +** ficam brancos. Um footswitch que não faz nada fica apagado. |
| Modo Cenas | O footswitch da cena que está tocando fica ciano, ou da cor que você deu a ele ([Nome e cor](07-controls.md#nome-e-cor)); os outros ficam apagados. **BANK −** e **BANK +** ficam brancos. |
| A seleção de banco | As seis piscam juntas em ciano; o footswitch do preset que está tocando pisca em branco quando o banco dele está na tela. |
| A lista de presets | **A** a **D** ficam ciano; o do preset que está tocando fica branco enquanto o anel está no banco dele. **BANK −** e **BANK +** piscam em ciano. |
| O afinador, ou uma mensagem numa caixa | Todas apagadas. |
| O looper | Veja [O looper](10-looper.md#o-looper). |
| A luz EXP 1 | Verde enquanto o pedal de expressão 1 está no lado A, vermelha no lado B, em todas as telas. |

As mesmas cores valem em qualquer modo para um footswitch que você mesmo configurou: um footswitch que liga e desliga
um bloco, ou que chama uma cena, faz o que as linhas dos modos Stomp e Cenas dizem; um que dispara um modulador fica
magenta enquanto o modulador está tocando ([Disparando um ADSR](08-modulators.md#disparando-um-adsr)).

Uma cor que você deu a um footswitch fica no lugar das cores acima enquanto a luz dele está acesa (menos no
footswitch de um preset e em `Pedal side A/B`), e a segunda função dele pode ter uma cor própria
([Nome e cor](07-controls.md#nome-e-cor)).

A luz de um footswitch de bloco tem a cor da categoria do bloco (ou a cor que você deu ao footswitch). Essas nem
sempre são as cores dos blocos na tela:

| Luz | Blocos |
|---|---|
| Ciano | `DYN`, `AMP`, `RVB` |
| Verde | `FX`, `EQ` |
| Magenta | `WAH`, `VOL` |
| Vermelho | `DRV` |
| Amarelo | `CAB`, `IR`, `CLN` |
| Azul | `MOD`, `DLY` |
| Branco | `LOOP`, `SND`, `RTN` (o FX loop) |
