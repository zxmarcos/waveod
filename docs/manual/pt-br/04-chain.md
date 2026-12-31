# 4. A cadeia

A cadeia é a sequência de efeitos por onde a sua guitarra passa num preset. Este capítulo mostra como lê-la, como
adicionar, mover e remover blocos, como escolher o efeito de um bloco, como dividir o sinal em duas pistas, como dar
a uma linha uma entrada e uma saída próprias e como ver o que cada bloco faz com o volume. A tela de um bloco, com
todos os ajustes dele, está em [Editando um bloco](05-editing-blocks.md).

## A tela da cadeia

![A cadeia do preset 01A, com o gate selecionado](../images/04_chain.png)

Aperte o **knob MENU** numa tela inicial, aperte **EFX** (a partir da maioria das telas) ou toque no cartão `Chain`
da tela do menu. A barra superior é a das telas iniciais ([A barra superior](01-getting-around.md#a-barra-superior)); o
botão da cena está sempre lá. **EXIT** vai para a tela inicial.

A cadeia leva até 12 blocos. O sinal entra em `IN`, passa por eles da esquerda para a direita e sai em `OUT`. Cada
bloco mostra a categoria do efeito abreviada (`DRV` para um drive, `AMP` para um amplificador, e assim por diante) acima
do nome do efeito: colorida quando o bloco está ligado, cinza quando está desligado. Depois do último bloco, um `+`
adiciona o próximo.

Até cinco blocos ficam numa linha só, grandes. Embaixo do nome, um amplificador ou gabinete diz em que equipamento real
se baseia, e qualquer outro bloco mostra o primeiro valor. A partir de seis blocos são duas linhas de seis posições: o
sinal dá a volta do fim da linha de cima para o começo da linha de baixo.

![Uma cadeia de quatro blocos, numa linha](../images/04_one_row.png)

Um anel marca o que está selecionado e anda com o **knob MENU**: em volta de um bloco, ele ganha a cor do bloco
(cinza quando o bloco está desligado); em volta de uma posição vazia, de `IN`, de um ◆ ou do fim de uma linha, ele é
branco. A barra abaixo dos blocos é do bloco selecionado:

- `On` / `Off`: liga ou desliga o bloco. Enquanto você edita uma cena, o botão também mostra essa cena (por exemplo
  `C2`): ligar ou desligar o bloco, então, muda o bloco só nessa cena
  ([Onde as cenas são editadas](06-scenes.md#onde-as-cenas-são-editadas)).
- O nome do efeito com **›**: toque nele para escolher outro efeito para o bloco
  ([A lista de modelos](#a-lista-de-modelos)).
- Onde o bloco está: `3 of 11` (o terceiro de onze blocos). Com duas pistas, ou com linhas com entrada e saída
  próprias, a barra diz a parte da cadeia no lugar disso (veja abaixo).
- Um botão de página, como `1/2 ›`, quando o bloco tem mais de três valores: ele mostra os três seguintes.
- `Levels`: mostra o que cada bloco faz com o volume ([Níveis](#níveis)).
- `Edit`: abre a tela do bloco ([A tela de um bloco](05-editing-blocks.md#a-tela-de-um-bloco)).

Os cartões dos knobs mostram três valores do bloco, que os **knobs 1, 2, 3** giram. O primeiro cartão tem a categoria
abreviada do bloco no canto; um valor que é diferente em cada cena mostra `Scene` ali no lugar dela
([Knobs nas cenas](06-scenes.md#knobs-nas-cenas)).

Quando um `+` está selecionado, a barra diz `Empty slot` e, por exemplo,
`Slot 12 · tap it or push MENU to add an effect`, e os cartões dos knobs ficam vazios. A barra mostra outras coisas
quando você seleciona `IN`, um ◆ ou o fim de uma linha ([Duas pistas](#duas-pistas-e-esquerda-e-direita),
[Linhas com entrada e saída próprias](#linhas-com-entrada-e-saída-próprias)), o andamento e o volume
([Andamento e volume](#andamento-e-volume)), ou enquanto você leva um bloco
([Como mover um bloco](#como-mover-um-bloco)).

| Controle | O que faz |
|---|---|
| Tocar em um bloco | Selecionar o bloco. Tocar de novo: a tela dele. |
| Tocar em uma posição vazia (`+`) | A lista de modelos, para pôr um efeito ali. |
| Segurar um bloco, ou arrastá-lo | Pegar o bloco e levá-lo ([Como mover um bloco](#como-mover-um-bloco)). |
| Tocar em `IN` ou em um ◆ | O caminho do sinal ([Duas pistas](#duas-pistas-e-esquerda-e-direita)). |
| Tocar no fim de uma linha | Onde a linha começa ou termina ([Linhas com entrada e saída próprias](#linhas-com-entrada-e-saída-próprias)). |
| Arrastar um ◆ para o lado | Mover o split ou o merge. |
| Tocar em `On` / `Off` | Ligar ou desligar o bloco selecionado. |
| Tocar no nome do efeito | A lista de modelos, para trocar o efeito. |
| Tocar em `Levels` | A tela de níveis ([Níveis](#níveis)). |
| Tocar em `Edit` | A tela do bloco selecionado. |
| Tocar no botão de página | Os três valores seguintes, depois de volta aos primeiros. |
| Arrastar um cartão de knob | Mudar o valor dele. |
| Tocar no andamento e no volume na barra superior | O andamento e o volume do preset ([Andamento e volume](#andamento-e-volume)). |
| **knob MENU**: girar | Mover o anel ao longo do sinal, linha por linha: o começo da linha, cada posição na ordem, com os ◆ onde eles estiverem, o fim da linha. |
| **knob MENU**: apertar | Num bloco: a tela dele (ao soltar). Numa posição vazia: a lista de modelos. Em `IN` ou num ◆ das duas pistas: o próximo caminho do sinal. No fim de uma linha: o próximo começo ou fim dela. No andamento e no volume: fazer o tap tempo. |
| **knob MENU**: segurar | Num bloco: remover o bloco (`Block removed`). |
| **knobs 1, 2, 3** | Os valores dos cartões dos knobs. |
| **EFX** | Ligar ou desligar o bloco selecionado. Nada quando nenhum bloco está selecionado. |
| **CTRL** | Com um bloco selecionado: escolher o footswitch que liga e desliga o bloco (`Step on a footswitch`, veja [Atribuindo um footswitch a um bloco](07-controls.md#atribuindo-um-footswitch-a-um-bloco)). Numa posição vazia: a lista de modelos. Qualquer outra coisa: nada. |
| **EXIT** | A tela inicial. |
| Outros botões, footswitches | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

### Como adicionar um bloco

1. Toque no `+` depois do último bloco. Ou gire o **knob MENU** até ele e aperte, ou aperte
   **CTRL**.
2. A lista de modelos abre (`Add an effect`). Toque numa categoria, depois num efeito: você já ouve o efeito. Toque em
   outro para ouvir esse no lugar.
3. Aperte **EXIT**. Você volta à cadeia, e o bloco novo fica lá, selecionado.

Para pôr um bloco novo entre dois outros, adicione-o e depois arraste-o para o vão.

### Como mover um bloco

![Levando o drive para o vão entre o gate e o boost](../images/04_insert.png)

Segure um bloco por um instante, ou simplesmente comece a arrastá-lo. Ele sobe acima do seu dedo, e a barra abaixo da
cadeia diz o que vai acontecer quando você soltar: o nome do bloco, depois o que acontece com ele.

| Onde você solta | O que acontece | A barra diz, por exemplo |
|---|---|---|
| No `+` | O bloco vai para o fim da cadeia. Com duas pistas, ou linhas com entrada e saída próprias, todas as posições vazias aparecem enquanto você leva um bloco, e ele vai para a que você escolher. | `goes after Volume` (com duas pistas: `goes to Path B · 6`) |
| Em outro bloco | Os dois trocam de lugar. | `swaps places with AC-Boost` |
| No vão entre duas posições | O bloco entra no meio, e os blocos depois do vão andam uma posição. A cadeia mostra o resultado enquanto o seu dedo está ali. | `goes between Gate 1 and AC-Boost` (nas pontas de uma pista: `goes before Room`, `goes after Volume`) |
| Em `Drop here to remove`, à direita da barra abaixo da cadeia | O bloco é removido. `Drop here to remove` fica vermelho. | `is removed when you let go` |
| De volta na própria posição, na barra superior, no resto da barra ou longe das posições | Nada muda. | `stays where it was` |

Com duas pistas ([abaixo](#duas-pistas-e-esquerda-e-direita)), um bloco solto num vão entra na pista desse vão; ao lado de
um ◆, o lado do ◆ em que o seu dedo está escolhe a pista. Os blocos que andam para abrir espaço ficam na pista deles.
Se essa pista não tem mais nenhuma posição vazia, aparece uma linha vermelha no vão e a barra diz
`path full: drop it on a block to swap`.

### Como remover um bloco

![Levando o drive até Drop here to remove: ele é removido ao soltar](../images/04_remove.png)

1. Segure o bloco e arraste-o para baixo, até `Drop here to remove`, à direita da barra abaixo da cadeia. Ele fica
   vermelho.
2. Solte. Aparece `Block removed` e os blocos seguintes se juntam.

Ou gire o **knob MENU** até o bloco e segure o knob apertado até aparecer `Block removed`.

## Duas pistas, e esquerda e direita

![Duas pistas, com o split selecionado](../images/04_parallel.png)

Toque em `IN` ou num ◆ para ver o caminho do sinal. A barra mostra `Signal path` e quatro opções: três jeitos de o
sinal passar pelas linhas 1 e 2, e `Third row` ([A terceira linha](#a-terceira-linha)).

- `One path`: uma sequência só, como acima.
- `Two paths`: o sinal se divide em dois no primeiro ◆ (o split) e volta a se juntar no segundo ◆ (o merge). A pista
  A é a linha de cima entre os dois ◆; a pista B é a linha de baixo inteira. Os blocos antes do split (`Pre`)
  alimentam as duas pistas, e os blocos depois do merge (`Post`) tocam as duas misturadas.
- `Left and right`: o sinal se divide no ◆ e nunca volta a se juntar. A pista A (o resto da linha de cima) vai para a
  saída esquerda (`OUT L`), a linha de baixo para a direita (`OUT R`).

Com `Two paths` e `Left and right` as duas linhas aparecem, por menos blocos que haja, pode haver posições vazias entre
os blocos, e cada parte da cadeia com espaço tem o seu `+`.

![Esquerda e direita: OUT L e OUT R nas pontas das linhas](../images/04_dual.png)

A barra então diz em que parte da cadeia está um bloco: `Pre · 1`, `Path A · 2`, `Path B · 6`, `Post · 1` ou, com
esquerda e direita, `Out L · 1` e `Out R · 3`. Para mover um bloco para a outra pista, arraste-o para um vão dessa
pista ou para uma posição vazia dela.

Com `IN` selecionado, os cartões dos knobs mostram de onde a cadeia começa (`Source`) e o `Level` dela
([Linhas com entrada e saída próprias](#linhas-com-entrada-e-saída-próprias)). Com um ◆ selecionado, eles mostram os
valores do ◆:

- o split: `Balance A / B`, `Level A`, `Level B`;
- o merge: `Mix A / B`, `Pan A`, `Pan B`.

| Controle | O que faz |
|---|---|
| Tocar em `One path`, `Two paths` ou `Left and right` | Escolher a opção. |
| **knob MENU**: apertar (em `IN` ou num ◆) | A próxima das três. |
| Tocar em um ◆ | Selecionar o split ou o merge: os três valores dele aparecem nos cartões dos knobs. |
| Arrastar um ◆ para o lado | Mover o split ou o merge para outro vão. A barra diz, por exemplo, `Split` `before slot 3`. |
| Arrastar o ◆ do merge até `OUT` | Mudar para `Left and right` (a barra diz `let go to split the outputs left and right`). |
| **knobs 1, 2, 3** | Os valores dos cartões dos knobs. |

O que os valores fazem:

- `Balance A / B`: quanto da guitarra vai para cada pista. Em 50 as duas recebem tudo; em 0 só a pista A, em 100 só
  a pista B.
- `Level A`, `Level B`: o nível mandado para cada pista.
- `Mix A / B`: em 0 você ouve só a pista A, em 100 só a pista B, em 50 as duas.
- `Pan A`, `Pan B`: onde cada pista fica entre a esquerda e a direita. 50 é o centro.

## Linhas com entrada e saída próprias

*Experimental.*

![Quatro cabos: a linha 1 termina no envio FX, a linha 2 começa no retorno FX](../images/04_lanes.png)

Cada linha da cadeia pode começar e terminar num lugar próprio. As marcas nas duas pontas de uma linha mostram onde:
um rótulo (`IN`, `RTN`, `AUX` à esquerda; `OUT`, `SND`, `OUT L`, `OUT R` à direita) é um jack da pedaleira; um
pequeno anel é uma ligação com outra linha (a linha continua a de cima, começa num split ou termina num merge).

Toque numa marca para selecioná-la, ou gire o **knob MENU** até ela. A barra diz `Row 2 starts from` ou
`Row 1 ends in` e mostra as opções; a que está em uso fica acesa. Toque em uma para escolhê-la, ou aperte o
**knob MENU** para passar à próxima.

- Onde uma linha começa: `Input` (a entrada da guitarra), `FX return` (o jack de retorno do FX LOOP), `Aux in` (o jack
  AUX IN). A linha 2 também pode seguir o caminho do sinal: `Row 1` (ela continua a linha 1, com uma pista) ou
  `Split` (com duas pistas, ou com esquerda e direita).
- Onde uma linha termina: `Output` (as saídas L / R) ou `FX send` (o jack de envio do FX LOOP). Com duas pistas, a
  linha 2 também pode terminar no `Merge`.

O começo da linha 1 é `IN`: selecioná-lo mostra o caminho do sinal na barra, e o começo da linha nos cartões dos
knobs. O fim da linha 1 só aparece quando a linha 1 não continua na linha 2.

Os cartões dos knobs mostram:

- `Source` (um começo) ou `Destination` (um fim): as mesmas opções. Gire o **knob 1**, ou toque no cartão para passar
  à próxima.
- `Level`: o nível da linha nessa ponta, quando essa ponta é um jack.
- `Pan` (só em `Output`): onde a linha fica entre a esquerda e a direita. 50 é o centro.

Algumas coisas para que isso serve:

- **Um amplificador entre as duas metades da cadeia (quatro cabos).** Selecione o pequeno anel no começo da linha 2 e toque
  em `FX return`. A linha 1 agora tem um fim próprio (`OUT`): selecione esse fim e toque em `FX send`. A guitarra
  passa pela linha 1 até o jack de envio, e o que volta pelo jack de retorno passa pela linha 2 até as saídas. Uma
  cadeia de até cinco blocos ainda não tem a linha 2: toque em `IN`, depois em `Two paths`, e toque também em `Output`
  para o fim da linha 2.
- **Um segundo instrumento ou um playback com efeitos próprios.** Dê a uma linha o começo `Aux in`. Enquanto uma
  linha toca o AUX IN, esse jack deixa de ser misturado direto nas saídas, e o `Level` da própria linha define o
  volume dele: Settings › `Audio` › `Aux in level` ([`Audio`](12-global.md#audio))
  é o volume só do caminho direto, então uma linha toca o jack mesmo com ele em 0.
- **Um sinal à parte**, para um segundo amplificador ou um gravador: dê a uma linha o fim `FX send`. O **MASTER** muda só as
  saídas L / R, não o envio.

A barra então diz a posição de um bloco pela linha dele: `Row 2 · 3`. Enquanto as linhas têm pontas próprias,
nenhuma das opções `One path`, `Two paths` e `Left and right` fica acesa; tocar em uma delas liga de novo as linhas 1
e 2 do jeito que ela diz.

### A terceira linha

![A terceira linha ao lado das outras duas, com o começo dela selecionado](../images/04_row3.png)

Toque em `IN`, depois em `Third row`, para ter uma terceira linha de seis posições. As linhas ficam mais baixas, e os
blocos delas mostram só a categoria abreviada. A terceira linha começa como uma pista ao lado de todo o resto: uma
cópia do sinal tirada no começo da linha 1 e misturada de volta no fim da cadeia (com esquerda e direita, ela vai
para as duas saídas). O começo dela fica selecionado: `Row 3 starts from` `Split`, `Input`, `FX return` ou `Aux in`;
o fim dela pode ser o `Merge`, `Output` ou `FX send`. Os dois ◆ dela funcionam como os das duas pistas: A é a linha
à qual ela está ligada, B é a terceira linha.

| Controle | O que faz |
|---|---|
| Tocar em `Third row` | Adicionar a terceira linha. Toque de novo para tirá-la; antes ela precisa estar vazia (`Row 3 still has blocks`). |
| Tocar em um dos ◆ dela | Selecionar o ◆. O split: `Balance A / B`, `Level A`, `Level B`. O merge: `Mix A / B`, `Pan A`, `Pan B`. Na página seguinte (`1/2 ›`), `Position` e `Row` também mudam o lugar dele. |
| Arrastar um dos ◆ dela | Mudar o ponto em que a linha é tirada ou misturada de volta: para o lado, ao longo de uma linha, e para cima ou para baixo, entre a linha 1 e a linha 2. A barra diz, por exemplo, `Split · row 3` `from row 1, before slot 1`. |
| Tocar em uma das pontas dela | Escolher onde ela começa ou termina, como nas outras linhas. |

A pedaleira diz `Not possible here` quando uma posição mandaria o sinal da linha de volta para ela mesma.

Um waveod mais antigo, e o firmware original da pedaleira, não conhecem linhas com pontas próprias: neles, um preset
assim toca só pelo caminho do sinal dele.

## Andamento e volume

![Andamento e volume do preset 01A](../images/04_tempo.png)

Toque no andamento e no volume na barra superior (nas telas iniciais, na cadeia ou no afinador) para ajustar o
andamento e o volume do preset. A cadeia abre com `Tempo and volume of this preset` na barra, e os dois valores da
barra superior ficam âmbar enquanto estão à mostra. Toque neles de novo para voltar ao bloco que estava selecionado.
Se você deslizar para outro preset, eles continuam à mostra.

| Controle | O que faz |
|---|---|
| **knob 1**, ou arrastar o cartão dele | `Tempo`: o andamento do preset, em BPM. |
| **knob 2**, ou arrastar o cartão dele | `Volume`: o volume do preset. |
| Tocar em `Tap tempo`, ou apertar o **knob MENU** | Fazer o tap tempo: dar os toques no ritmo; a partir do segundo toque, uma mensagem diz o andamento (`Tempo 120 BPM`). |
| Tocar no andamento e no volume na barra superior | Voltar ao bloco. |
| **knob MENU**: girar | Voltar aos blocos, com o anel branco. |
| **knob 3** | Nada. |

Com Settings › `Presets` › `Global tempo` ligado ([`Presets`](12-global.md#presets)), os efeitos seguem o andamento
global: o cartão `Tempo` diz `Global`, e o valor dele é o do próprio preset, guardado para quando o andamento global
estiver desligado. O waveod Studio também muda os dois valores, na barra de preset dele.

## Níveis

![Os níveis do preset 01A durante a execução, com o amplificador selecionado](../images/04_levels.png)

Quando um preset está alto ou baixo demais, a tela de níveis mostra em qual bloco mexer: o que cada bloco faz com o
volume, todos de uma vez, enquanto você toca. Selecione um bloco na cadeia e toque em `Levels` na barra abaixo dos
blocos. **EXIT** ou **‹** volta para a cadeia.

Toque a guitarra por um momento. Cada etapa da cadeia tem uma coluna, na ordem em que o sinal passa por elas: os
blocos, com a categoria abreviada como na cadeia, e `OUT` no fim, que é o volume do preset. Uma barra parte da linha
do meio:

- para cima, em laranja (`Adds`): o bloco deixa o sinal mais alto;
- para baixo, em azul (`Takes away`): o bloco deixa o sinal mais baixo;
- um traço cinza curto sobre a linha: o bloco muda o sinal em menos de meio dB;
- sem barra e com a categoria em cinza: o bloco está desligado.

Quanto mais alta a barra, maior a mudança. Os números à direita são a escala em dB, `+12` em cima e `−12` embaixo;
ela cresce para 18 ou 24 dB quando um bloco muda o nível em mais do que isso, e uma barra que ainda assim não cabe é
cortada, com um entalhe perto da ponta.

Uma faixa mais clara marca a coluna selecionada. O nome e a mudança dela ficam no canto superior direito
(`Brit 50JP` `+10.4 dB` na imagem), e a linha abaixo do título traz o nível da guitarra que entra e o do preset que
sai, antes do **MASTER** (`In −27.3 · Preset −18.5 dB`). Com uma pista, as mudanças de todas as colunas, somadas, dão
a diferença entre os dois.

As barras são a média dos últimos 3 segundos em que você tocou, por isso se movem devagar. Quando você para de tocar,
elas ficam como estavam, esmaecidas, e a linha abaixo do título começa com `Held`. Antes de você tocar qualquer
coisa, ela diz `No signal`, e a tela diz `Play: the levels show while the guitar sounds`. Depois de girar um knob ou
de ligar ou desligar um bloco aqui, toque a guitarra de novo por um momento: a média recomeça.

Os cartões dos knobs mudam o que você vê sem sair da tela:

- o primeiro é o knob de volume do próprio bloco selecionado, com o nome do bloco no canto (`Volume` na maioria dos
  efeitos); ele fica vazio quando o bloco não tem um, e em `OUT`;
- o terceiro é sempre o volume do preset, `Preset vol`, com o que ele faz em dB no canto (`−1.9 dB` em 40; 50 não
  muda nada).

![Um bloco antes do amplificador: a linha abaixo do título diz o que a mudança dele faz](../images/04_levels_before.png)

O número de um bloco é o que o bloco faz com o sinal no ponto em que ele está, e isso nem sempre é o que ele faz com
o volume que você ouve. Um drive, um amplificador ou uma captura que recebe um sinal mais alto fica, na maior parte,
mais distorcido, não mais alto. Por isso, quando o bloco selecionado vem antes de um deles, a linha abaixo do título
avisa: `Before Brit 50JP: more drive than volume`. Do último drive, amplificador ou captura em diante, o que um bloco
soma ou tira é o que o volume ganha ou perde.

![Duas pistas: os blocos de cada pista lado a lado, e o merge selecionado](../images/04_levels_paths.png)

Com duas pistas, esquerda e direita, ou linhas com entrada e saída próprias, as colunas de cada parte ficam lado a
lado, com o nome dela embaixo (`Path A`, `Path B`, `Out L`, `Out R`, `Row 2`). Onde duas delas se encontram há uma
coluna `MIX`, chamada `Merge` no canto superior direito: misturar duas pistas tira um pouco de nível de cada uma, 3 dB
na imagem. O primeiro cartão de knob passa a ser o valor do próprio merge (`Mix A / B`). `OUT` também conta o nível
de saída e o pan de cada linha.

| Controle | O que faz |
|---|---|
| Tocar em uma coluna | Selecionar a coluna. |
| Arrastar o primeiro ou o terceiro cartão de knob | Mudar o valor dele. |
| **knob MENU**: girar | A coluna seguinte ou a anterior; da última, de volta à primeira. |
| **knob MENU**: apertar | A tela do bloco selecionado ([A tela de um bloco](05-editing-blocks.md#a-tela-de-um-bloco)); **EXIT** a partir dela volta para cá. Nada em `MIX` e `OUT`. |
| **knob 1** | O knob de volume do bloco selecionado; em `MIX`, o valor do merge. Nada quando o primeiro cartão está vazio. |
| **knob 3** | O volume do preset. |
| **EFX** | Ligar ou desligar o bloco selecionado. Nada em `MIX` e `OUT`. |
| **EXIT** ou **‹** | Voltar para a cadeia, com o bloco que você selecionou aqui. |
| **knob 2**, **CTRL** | Nada. |
| Outros botões, footswitches | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

O waveod Studio mostra os mesmos níveis: `Levels`, na barra de preset dele, põe estas barras embaixo da cadeia, no
lugar dos knobs, com o número de cada barra na ponta. Clique numa coluna para selecionar aquele bloco; os dois knobs
ao lado das barras são o volume do próprio bloco e o `Preset vol`. Clique em `Levels` de novo para ver os outros
knobs do bloco.

A tela gasta um pouco de tempo do processador enquanto está aberta, e nenhum quando está fechada; vale o mesmo para
a vista do Studio. Como ela mede: [Níveis](../../levels.md).

## A lista de modelos

![A lista de modelos aberta numa posição vazia](../images/04_add.png)

Esta tela escolhe o efeito de um bloco, ou de uma posição vazia. O título diz qual: `Add an effect` (uma posição
vazia) ou `Replace the effect` (um bloco); a linha abaixo dele diz a posição (por exemplo `Place 12`) e o efeito que
está lá agora. A tela tem três colunas: as categorias (`Favorites`, `Dynamics`, `Effects`, `Wah`, `Drive`, `Amp`...),
os tipos da categoria escolhida e os efeitos deles. Abra a lista tocando numa posição vazia ou no nome do efeito de
um bloco na cadeia, ou com **CTRL** na tela de um bloco.

Tocar num efeito já o carrega na cadeia, então você o ouve e pode experimentar um depois do outro. Os valores dele
aparecem então nos cartões dos knobs, e a linha acima deles diz
`Tap a model to hear it in place. Going back keeps the last one you chose.` Antes de qualquer efeito ser carregado,
ela diz `Tap a model to add it`, e os cartões dos knobs percorrem as listas no lugar disso (`Category`, `Type`,
`Model`). Escolher outro efeito troca o efeito do bloco e os ajustes dele; tocar no que já está carregado não muda
nada. **EXIT** fica com o último que você carregou.

Nos amplificadores e gabinetes da própria pedaleira, essa linha diz no lugar disso em que equipamento real eles se
baseiam, por exemplo `Based on: Marshall JCM800` para o `Brit 800`. Ela acompanha o anel branco: girar o
**knob MENU** lê a lista sem carregar nada. O waveod Studio mostra o mesmo embaixo de cada nome, e a busca dele acha
um amplificador por esse nome (`jcm800`).

![A lista de modelos aberta para o amplificador do preset 01A](../images/04_replace.png)

Uma ★ no fim da linha de um efeito quer dizer que ele tem um favorito padrão: escolher o efeito começa dos ajustes
desse favorito ([Favoritos](#favoritos)). Na categoria `Clone`, as capturas da própria pedaleira ficam em `Captures`
e as capturas NAM em NAM, com a taxa delas (`44.1k` ou `48k`) no fim da linha (veja [NAM](../../nam.md)). A pedaleira também faz
capturas dos seus próprios amplificadores e pedais: veja [Captura](13-capture.md).

### Como renomear ou apagar uma captura NAM ou um IR

1. Na lista de modelos, abra a categoria `Clone` (capturas e NAM) ou `IR` (os seus IRs).
2. Segure o que você quer, ou ponha o anel branco nele e segure o **knob MENU**. `Rename` e `Delete` aparecem no lugar
   dos cartões dos knobs.
3. Toque em `Rename` para abrir o teclado de nomes, ou em `Delete`, que vira `Delete?`: toque de novo para apagar.
   **EXIT** fecha as ações sem mudar nada.

O slot fica vazio, livre para outra captura ou outro IR. Os presets que o usam continuam como estão, mas esse bloco
fica mudo, e com ele o som que passa por ali, até o slot ser gravado de novo ou o bloco ser desligado ou trocado. Não
há como desfazer: guarde o arquivo. Um slot vazio não tem ações.

| Controle | O que faz |
|---|---|
| Tocar em uma categoria | Mostrar os tipos e os efeitos dela. |
| Tocar em um tipo | Mover o anel branco para o primeiro efeito desse tipo (ele não é carregado). |
| Tocar em um efeito | Carregar o efeito no bloco. |
| Arrastar uma coluna para cima ou para baixo | Rolar a coluna. |
| Tocar no botão de página | Os três valores seguintes do efeito carregado, depois de volta aos primeiros. |
| Arrastar um cartão de knob | Mudar o valor dele. |
| **knob MENU**: girar | Mover o anel branco pelos efeitos da categoria, sem carregá-los. |
| **knob MENU**: apertar | Carregar o efeito em que está o anel branco. |
| **knobs 1, 2, 3** | Com um efeito carregado: os valores dele. Antes: o **knob 1** a categoria, o **knob 2** o tipo, o **knob 3** o efeito (aperte o **knob MENU** para carregá-lo). |
| **EXIT** ou **‹** | Voltar. O efeito que você carregou fica. |
| **EFX** | A cadeia. |
| **CTRL** | Nada. |
| Outros botões, footswitches | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

### O gabinete acompanha o amplificador

Cada amplificador da própria pedaleira tem um gabinete que combina com ele: o `TWD Deluxe` tem o `Prince 1x10`, o
`Dark Double` tem o `Twin Verb 2x12`. Com Settings › `Presets` › `Auto cab` em `On` (como vem de fábrica), escolher
um amplificador também põe o gabinete dele nos blocos `Cabinet` que vêm depois. Como tocar num amplificador já o
carrega, o gabinete muda a cada amplificador que você experimenta. O firmware original da pedaleira também tem
isso, com o nome Auto CAB Match.

- Só o gabinete muda. Os ajustes do bloco (o volume, os cortes, os microfones) ficam como você deixou.
- Muda todo bloco `Cabinet` por onde o som do amplificador passa, até o próximo amplificador ou bloco `Clone`. Com
  [duas pistas](#duas-pistas-e-esquerda-e-direita), um gabinete na outra pista fica como está, e também um gabinete
  depois do merge quando cada pista tem o seu amplificador. Um amplificador antes do split muda os gabinetes das
  duas pistas.
- Os blocos `IR` nunca mudam, e nenhum bloco é adicionado: uma cadeia sem bloco `Cabinet` continua sem.
- Um gabinete que você mesmo escolhe fica até você escolher um amplificador de novo.
- Um amplificador que vem de um favorito conta como escolhido.
- Os blocos `Clone` e os amplificadores que não são da própria pedaleira (instalados pelo waveod Studio) não têm
  gabinete próprio: escolher um deles não muda gabinete nenhum.

Ponha `Auto cab` em `Off` e os gabinetes ficam onde estão, seja qual for o amplificador escolhido.

## Favoritos

![Favoritos, com as ações de um favorito](../images/04_favorites.png)

Um favorito é um bloco salvo com todos os ajustes dele, com um nome dado por você, pronto para usar em qualquer
preset. A pedaleira guarda até 128.

`Favorites` é o primeiro item da coluna de categorias da lista de modelos (se você não o vir, arraste a coluna para
baixo). Os favoritos tomam o lugar dos tipos e dos efeitos. A lista começa com os favoritos da mesma categoria do
bloco. Cada linha mostra o nome do favorito, `Default` logo depois quando ele é o padrão do efeito, e à direita o
efeito, ou `Missing` se esse efeito não está na pedaleira. Você também pode salvar um bloco como favorito na tela do
bloco ([Como salvar um bloco como favorito](05-editing-blocks.md#como-salvar-um-bloco-como-favorito)).

| Controle | O que faz |
|---|---|
| Tocar em `Favorites` | Mostrar os favoritos. |
| Tocar em `Save as favorite` | Salvar o bloco como um novo favorito: o teclado de nomes abre (`New favorite`) com o nome do efeito; toque em `Done` ou aperte **SAVE** (`Favorite saved: Brit 50JP`). Só aparece quando o bloco tem um efeito. |
| Tocar em um favorito | Carregar o favorito no bloco, com todos os ajustes. |
| Segurar um favorito | Mostrar as ações dele no lugar dos cartões dos knobs: `Rename`, `Update`, `Make default`, `Delete`. |
| Tocar em `Rename` | Dar outro nome ao favorito no teclado de nomes (`Rename favorite`). |
| Tocar em `Update` | Guardar neste favorito o bloco como ele está agora. Fica cinza quando a posição ainda não tem efeito. |
| Tocar em `Make default` | Tornar o favorito o padrão do efeito dele: escolher esse efeito em qualquer lugar começa deste favorito. Cada efeito tem no máximo um padrão. Num padrão, a ação diz `Not default`. |
| Tocar em `Delete` | A ação vira `Delete?`. Toque de novo para apagar o favorito. |
| **knob MENU**: girar | Mover o anel branco pela lista. Com as ações à mostra: pelas ações. |
| **knob MENU**: apertar | Carregar o favorito, ou fazer a ação em que está o anel branco (ao soltar). |
| **knob MENU**: segurar | Mostrar as ações do favorito em que está o anel branco. |
| **knobs 1, 2, 3** | Com um efeito carregado: os valores dele. Antes: o **knob 1** a coluna de categorias, o **knob 2** a categoria de efeito seguinte ou anterior na lista, o **knob 3** o favorito. |
| **EXIT** | Fechar as ações. Sem elas: voltar. |
| **EFX** | A cadeia. Nada enquanto as ações estão à mostra. |

Se você der um nome que outro favorito já tem, a pedaleira pergunta: o teclado de nomes diz
`Name taken · Done replaces it`, e `Done` de novo substitui aquele favorito. Com 128 favoritos, a pedaleira diz
`128 favorites already: delete one first`. Um favorito cujo efeito está ausente não pode ser carregado
(`Brit 50JP: its model is not on the pedal`).

## Efeitos ausentes

Um efeito que você adiciona à pedaleira pelo computador pode ser removido de novo depois. Um preset que usava esse
efeito mantém o bloco, mas o nome dele mostra `Missing`. O bloco deixa o som passar sem mudança, então o resto do
preset funciona como antes.

Você pode deixar o bloco assim, removê-lo (arraste-o até `Drop here to remove`) ou dar a ele outro efeito:
selecione o bloco e toque no nome dele na barra, ou aperte **CTRL** na tela dele, e escolha um. Se o efeito voltar
para a pedaleira, o bloco funciona de novo.
