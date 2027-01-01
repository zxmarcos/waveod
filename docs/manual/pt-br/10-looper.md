# 10. Looper

O looper grava o que você toca e reproduz a gravação enquanto você toca por cima. Você pode acrescentar camadas
(sobreposições), desfazer a última, tocar o loop em meia velocidade ou de trás para frente, e fazer o loop fechar no
tempo.

## O looper

![O looper, vazio](../images/10_looper.png)

Abra o looper com **C** e **D** juntos (como vem de fábrica), com `Looper` em
[`Utilities`](01-getting-around.md#utilities), no menu, ou com um footswitch ou uma mensagem MIDI configurados para `Looper` ([Funções](07-controls.md#funções)); os control changes MIDI 59 a 67
e 75 a 77 também o controlam ([Mensagens MIDI fixas](07-controls.md#mensagens-midi-fixas)). Enquanto ele está aberto,
os footswitches controlam o looper. Sair da tela não para o loop: ele continua tocando. O cartão dele em `Utilities`
mostra como ele está (`Empty`, `Playing`...).

A barra superior mostra **‹**, `Looper` e, abaixo, um lembrete do que os botões fazem:
`BANK −: reverse · BANK +: half speed · C + D leaves, the loop plays on`. Abaixo da barra superior, de cima para
baixo:

- **O estado**, numa palavra: `Empty`, `Recording` (vermelho), `Playing` (verde), `Overdubbing` (âmbar), `Stopped`,
  `Waiting for the guitar` ou `Waiting for the beat` (âmbar). Ao lado dele, o contador: `No loop yet`, os segundos
  gravados enquanto você grava (`2.1 s`), depois onde o loop está e quanto ele dura (`0.8 s of 2.1 s`).
- **Três botões** à direita da mesma linha: `Sync`, `Half speed` e `Reverse`. Eles ficam âmbar quando estão ligados.
- **A forma de onda** do loop, na cor do estado. A parte já tocada nesta volta fica mais clara, e uma linha branca
  mostra onde você está. Enquanto o looper está vazio, ela diz o que fazer:
  `Step on A to record · up to 89 seconds`.
- **Os cartões dos knobs**: `Record level`, `Records` (`Before FX` ou `After FX`,
  [abaixo](#antes-ou-depois-dos-efeitos)) e `Playback` (o nível do loop). Em 100 / 100, o loop toca no mesmo volume em que você tocou. `Records` fica cinza
  enquanto existe um loop: ele só pode mudar enquanto o looper está vazio.
- **Um cartão para cada footswitch**, com o que ele faz agora: **A** `Record`, `Play` ou `Overdub` (vermelho enquanto
  você grava, âmbar enquanto você sobrepõe), **B** `Stop` e `Hold: erase`, **C** `Undo` ou `Redo` (cinza enquanto não
  há nada para desfazer), **D** `Auto rec: off` ou `Auto rec: on` (âmbar) e `Hold: sync`.

![O looper tocando um loop com uma sobreposição](../images/10_looper_playing.png)

| Controle | O que faz |
|---|---|
| **A** | `Record` com o looper vazio; `Play` enquanto grava (o loop fecha e toca); `Overdub` enquanto toca; `Play` enquanto sobrepõe ou com o loop parado. Com a gravação automática ligada, a gravação e as sobreposições esperam a guitarra ([abaixo](#gravação-automática)). |
| **B** | Parar. Também cancela uma gravação ou reprodução que está esperando o tempo ou a guitarra para começar. |
| Segurar **B** | Apagar o loop. |
| **C** | Desfazer a última sobreposição, quando você tira o pé; pise de novo para refazer. Não funciona durante uma sobreposição. |
| **D** | Ligar ou desligar a gravação automática, quando você tira o pé. |
| Segurar **D** | Ligar ou desligar `Sync` (`Sync on: loops close on the beat`, `Sync off`). |
| **C** e **D** juntos | Sair do looper; o loop continua tocando. Nada é desfeito, mesmo que você pise no **C** um instante antes. |
| **BANK −** | Ligar ou desligar o reverso (`Reverse on`, `Reverse off`). |
| **BANK +** | Ligar ou desligar a meia velocidade (`Half speed on`, `Half speed off`). |
| **knob 1** | `Record level`, 0 a 100. |
| **knob 2** | `Records`: `Before FX` ou `After FX`. Só enquanto o looper está vazio; senão, aparece a mensagem `Erase the loop to change where it records`. |
| **knob 3** | Nível de `Playback`, 0 a 100. |
| **knob MENU**: apertar | Apagar o loop, quando ele está parado. |
| **knob MENU**: girar, ou tocar em `Samples` | Abrir as [amostras](#amostras-as-suas-gravações). |
| **EXIT** ou **‹** | Sair do looper; o loop continua tocando. |
| **EFX** | A cadeia ([A cadeia](04-chain.md#a-tela-da-cadeia)); o loop continua tocando. **EXIT** a partir dela vai para a tela inicial. |
| Tocar em um cartão de footswitch | O mesmo que pisar nesse footswitch. |
| Segurar o cartão do **B** | Apagar o loop: uma barra enche ao longo do cartão, e o loop é apagado quando ela fica cheia. |
| Tocar em `Sync`, `Half speed` ou `Reverse` | Ligar ou desligar o botão. |
| Tocar em `Records` | Alternar entre `Before FX` e `After FX` (só enquanto o looper está vazio). |
| Arrastar `Record level` ou `Playback` para o lado | Mudar o nível. |
| **CTRL**, **SAVE**, **DRUM**, **GLOBAL**, **EXP**, footswitches externos | Nada enquanto o looper está aberto. Segurar o cartão do **D** também não faz nada: toque em `Sync`. |

As luzes dos footswitches também mostram o looper: **A** e **B** ficam vermelhos enquanto você grava, verdes enquanto
o loop toca (piscando quando ele está parado), azuis enquanto você sobrepõe, e piscam em vermelho enquanto o looper
vazio espera a guitarra ou o tempo (um loop que espera para sobrepor ou para tocar continua verde). **D** fica ciano
enquanto a gravação automática está ligada, **BANK −** fica magenta enquanto `Reverse` está ligado e **BANK +** fica
amarelo enquanto `Half speed` está ligado.

Os níveis, `Records` e `Sync` continuam guardados quando você sai da tela, e também depois que a pedaleira reinicia.

### Amostras: as suas gravações

![O painel de amostras](../images/10_looper_samples.png)

Para mexer num preset sem tocar o tempo todo, abra as amostras: toque em `Samples`, no canto superior direito da forma
de onda, ou gire o knob MENU. Gire para mover o cursor e aperte para escolher, ou toque num cartão. **EXIT** ou `Close`
fecha o painel, e qualquer footswitch também, que então faz o que sempre faz.

**Com o looper vazio**, um cartão (`Mine 1` a `Mine 3`) carrega aquela gravação e a toca antes dos efeitos, então o que
você muda na cadeia é o que você ouve.

**Para guardar uma gravação sua**, grave um loop com `Records` em `Before FX`, abra as amostras e escolha um dos
cartões `Mine`. Um cartão que já tem uma gravação pede `Again to replace`: escolha-o de novo. Uma gravação guarda até
4 segundos (dois compassos a 120 BPM, cerca de um e meio a 90); de um loop mais longo ficam os primeiros 4 segundos.
Um loop gravado `After FX` não pode ser guardado. Salvar leva alguns segundos, com a tela parada; o loop continua
tocando. As gravações são guardadas com uma leve compressão e continuam depois que a pedaleira reinicia.

Uma amostra não substitui nada: com um loop no looper, apague-o antes (segure **B**). As três gravações ficam no fim da
memória dos efeitos, então uma biblioteca de efeitos muito maior numa atualização futura pode apagá-las.

### Antes ou depois dos efeitos

- `Before FX` grava a sua guitarra antes dos efeitos, e a reproduz no começo da cadeia. O loop passa pelos efeitos,
  então mudar o preset ou um bloco muda o som do loop.
- `After FX` grava a saída da pedaleira, com todos os efeitos, em estéreo, e a reproduz depois deles. Nele, os loops
  podem durar só a metade: o looper vazio diz `Step on A to record · up to 45 seconds` em vez de 89.

De um jeito ou de outro, a bateria não é gravada. Quando uma gravação chega à duração máxima de um loop, o loop fecha
e toca.

### Gravação automática

Com a gravação automática ligada (**D**: o cartão mostra `Auto rec: on`), pisar em **A** não começa a gravar na hora:
o looper mostra `Waiting for the guitar` (e, com o looper vazio, `Start playing: recording starts with the guitar`) e
começa quando você começa a tocar. Isso vale também para as sobreposições. Para desistir da espera, pise em **B**
(isso também para um loop que está tocando) ou desligue a gravação automática com **D**. Apagar o loop também encerra
a espera. A gravação automática fica desligada toda vez que a pedaleira liga.

### Meia velocidade e reverso

- **Meia velocidade** (`Half speed`, **BANK +**) toca o loop uma oitava abaixo e com o dobro da duração; o contador
  mostra a duração como você a ouve.
- **Reverso** (`Reverse`, **BANK −**) toca o loop de trás para frente, a partir de onde ele está.

Os dois funcionam enquanto você sobrepõe, e os dois desligam quando você apaga o loop. Num loop fechado com `Sync`,
eles mudam no próximo tempo do loop, para ele continuar no tempo.

### Sync

![Um loop fechado com Sync ligado: quatro tempos](../images/10_looper_sync.png)

Com `Sync` ligado, um loop sempre dura um número inteiro de tempos: se você fechar o loop um pouco antes, a gravação
continua até o tempo; se fechar um pouco depois, o pedaço a mais é cortado. O contador então mostra também a duração
em tempos (`1.6 s of 2.0 s · 4 beats`).

Os tempos vêm da bateria eletrônica enquanto ela toca
([Seguindo o andamento dos efeitos](11-drums.md#seguindo-o-andamento-dos-efeitos)); senão, vêm do andamento dos efeitos
(o `BPM` do preset, ou o andamento global, o tap tempo ou o clock MIDI). Enquanto a bateria toca, a gravação com o
looper vazio e a reprodução de um loop parado começam no próximo tempo da bateria (a tela mostra
`Waiting for the beat`; **B** cancela a espera). Se você pisar em **A** um pouco depois de um tempo (até um quarto de
tempo), o loop começa naquele tempo e guarda o que você tocou desde então.

### Como gravar um loop

1. Pise em **C** e **D** juntos para abrir o looper.
2. Pise em **A** e toque.
3. Pise em **A** no fim da frase: o loop fecha e começa a tocar.
4. Pise em **A** para acrescentar uma sobreposição, e em **A** de novo quando terminar.
5. Não gostou? Pise em **C** para desfazer a última sobreposição (e em **C** de novo para trazê-la de volta).
6. Pise em **B** para parar. Segure **B** para apagar o loop.

### Como fazer um loop no tempo da bateria

1. Aperte **DRUM**, escolha um ritmo e aperte o **knob MENU** para a bateria começar, depois aperte **EXIT**. (O botão
   **DRUM** não faz nada enquanto o looper está aberto, então ligue a bateria primeiro.)
2. Abra o looper e ligue `Sync` (toque nele, ou segure **D**).
3. Pise em **A**. O looper espera o próximo tempo e começa a gravar.
4. Pise em **A** perto do fim do último compasso. O loop fecha no tempo mais próximo e toca no tempo da bateria.
