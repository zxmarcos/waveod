# Histórico de versões

As versões do waveod (versionamento semântico). A versão em inglês, CHANGELOG.md, é a original.

## Unreleased

- Um módulo de efeito pode ter até 32 parâmetros (eram 15). O waveod Studio mostra, edita e mede todos, e eles
  funcionam com cenas, pedais, MIDI, moduladores e favoritos como os outros. Os presets que você já tem abrem e soam
  como antes, e os módulos que você já tem funcionam como estão.
  Um módulo com mais de 15 parâmetros precisa deste firmware e deste waveod Studio: em um firmware mais antigo, o
  Studio pede a atualização em vez de instalar, e um preset que o usa, aberto e salvo ali, perde os valores depois do
  15º. Veja [Effect blocks](docs/blocks.md#more-than-15-parameters) (em inglês).

- waveod Studio, Efeitos: um módulo do pedal feito para uma versão mais nova do formato de módulos não esconde mais os
  outros. Ele aparece na lista com o motivo, pode ser removido e fica como está quando outros módulos são instalados ou
  removidos.

- Os ajustes têm um layout novo: os grupos numa coluna à esquerda e os ajustes do grupo selecionado numa lista ao lado,
  um por linha, com o nome e o valor inteiros, no lugar dos cartões grandes em duas páginas com três ajustes de cada
  vez. Não é preciso apertar nada para ver o resto: o **knob MENU** percorre todos os ajustes e passa para o grupo
  seguinte; o **knob 1** troca o grupo, os **knobs 2** e **3** mudam o valor. Uma linha com **›** abre uma tela
  própria. Os doze grupos viraram oito: `Output EQ` e `Latency` estão em `Audio` (era `Input and output`),
  `Pedal 2 jack` e `Controls` em `Pedals` (era `Expression pedals`), e `About` é um grupo como os outros. Veja
  [Configurações globais](docs/manual/pt-br/12-global.md).

- MIDI: uma ação de um CC MIDI pode agir só em um valor (`Only at one value`), como o CC 20 com valor 5, em vez de em
  todos. Assim um só número de CC escolhe entre muitas ações: blocos, knobs, cenas, funções, moduladores e mensagens
  MIDI. A tela do próprio CC tem o ajuste em `CC value`, que é `All` até você escolher um, na pedaleira e no waveod
  Studio (que precisa deste firmware). As ações criadas antes funcionam como antes. Um firmware mais antigo ignora as
  novas, e um preset salvo nele as perde, assim como o waveod Studio 0.6.0 ou anterior ao salvar os controles.

- Correção: atribuir um CC MIDI a partir de um bloco, com um botão que manda 0 ao ser solto, criava a ação e a removia
  em seguida.

- Tela inicial do modo Cenas, visualização `Chain + bank`: um footswitch com segunda função a mostra (**F2**, o
  nome e a cor dela) enquanto está nela, e o cartão diz o que segurar o footswitch faz.

- Tela inicial do modo Stomp, visualização `Chain`: **BANK −**, **BANK +**, **C** e **D** agora também mostram o que
  segurar o footswitch faz, numa segunda linha do cartão (em **C** e **D** o nome fica ao lado da letra, em fonte menor quando preciso).

- A tela inicial do modo Stomp pode mostrar a cadeia de sinal. Settings › `Display` › `Stomp screen` escolhe uma de
  três visualizações: `Cards` (como antes, o ajuste de fábrica), `Cards + badges` (os blocos da cadeia numa linha
  abaixo da barra superior, como na tela inicial do modo Presets) ou `Chain` (a cadeia desenhada como na tela da
  cadeia, com o nome de cada efeito, o que os pares **A + B**, **B + C**, **C + D** fazem, e então **A**, **B** e
  **C** / **D** cortados em dois sob **BANK −** / **BANK +**). Em `Chain` a cadeia é só para ver. Guardado depois dos
  outros ajustes (registros antigos são lidos como `Cards`); ajuste 51 para o waveod Studio, que o mostra em
  Global › Display. Veja
  [As visualizações da tela Stomp](docs/manual/pt-br/02-playing-live.md#as-visualizações-da-tela-stomp).

- Tela inicial do modo Cenas, visualizações `Chain` e `Chain + bank`: a ponta **IN** do mapa da cadeia tem a
  largura certa (saía tão larga quanto **OUT L**, porque o teste de largura lia além do fim do texto). O mapa agora
  é uma peça só, compartilhada com a visualização `Chain` da tela inicial do modo Stomp.

- Segunda função do footswitch: Auto off. Um footswitch ALTERNATE na segunda função volta sozinho para a primeira
  5, 10, 15, 30 ou 60 s depois do último uso: uma pisada, um toque no cartão, ou CTRL 1-4 por MIDI ou por um
  footswitch externo (Off = fica até você segurar). A linha Auto off da tela
  da tecla (e do editor de controles do waveod Studio) segue o ajuste da segunda função: o do próprio preset com
  On in this preset, o de todos os presets com Same as every preset. Guardado no fim da tabela de controles (um
  byte por tecla), então o firmware anterior lê o resto como antes. Veja
  [A segunda função](docs/manual/pt-br/07-controls.md#a-segunda-função).

- USB: o som de um Samsung Galaxy Tab S9 FE não sai mais distorcido e desafinado, nem passa pelos efeitos em
  6-In 4-Out. Outros aparelhos que dividem quadros de áudio entre pacotes USB também devem se beneficiar.

- A tela do menu mostra a versão do firmware na ponta direita da barra superior (`Firmware: v0.6.0`).

- Temas próprios: o pedal guarda até oito, lista-os depois dos de fábrica em Ajustes › `Tela` › `Tema` e mostra um
  tema vindo do computador sem gravá-lo (protocolo do editor 31). Eles são criados no waveod Studio, não no pedal;
  o editor deles no Studio ainda não está nesta versão.
- O protocolo do editor pode esvaziar um IR de usuário ou qualquer slot do Clone (protocolo 31).
- Mais três temas: `Arco-íris escuro`, um escuro cinza-azulado com uma cor própria em cada footswitch, knob e cartão
  do menu; `Arco-íris`, sobre índigo, também com contornos coloridos e blocos mais vivos; e `Quente`, marrons e
  tangerina com contornos quentes. Ajustes › `Tela` › `Tema`, e o waveod Studio tem as cores deles.


## v0.6.1

Segure um ajuste para voltar ao valor gravado, e o waveod Studio grava o firmware no macOS.

- Ajustes: segure o cartão de knob de um ajuste por 2 segundos para voltá-lo ao valor gravado, sem passar por todas as
  opções. Veja [o manual](docs/manual/pt-br/12-global.md#voltar-ao-valor-gravado).
- O waveod Studio no macOS grava o firmware: a pedaleira volta a ser vista depois de reiniciar no modo de
  atualização, e as mensagens da atualização não são mais descartadas. Veja
  [solução de problemas](docs/update_troubleshooting.md) (em inglês).
- O waveod Studio identifica o arquivo de atualização pelo que ele contém (`waveod v0.6.0`, `Sonicake V1.2.2`), sem
  mostrar `V122` num arquivo do waveod.
- O app do macOS leva a versão e uma assinatura válida, e as duas interfaces guardam as configurações em
  `~/Library/Application Support/waveodStudio`.
- Para rodar pelos fontes, o waveod Studio agora precisa do Python 3.11 ou mais novo.
- Para quem contribui: os testes do Studio rodam no Windows e no macOS a cada mudança (`python studio/run_tests.py`
  localmente), e funções novas começam por uma spec (`.specify/memory/constitution.md`, `specs/`).

- Um cartão `Power` numa nova terceira página das configurações, tudo desligado de fábrica. `Rest after` apaga a tela e
  os LEDs dos footswitches com o som tocando. `Standby after`, ou a nova ação `Standby` de footswitch, também emudece a
  pedaleira (se você não disser o contrário) e faz os LEDs pulsarem em vermelho; qualquer controle, footswitches
  também, só a acorda. `Screen turns off` veio de `Display` para cá. O waveod Studio tem os mesmos ajustes. Veja
  [Repouso, espera e trava de palco](docs/manual/pt-br/01-getting-around.md#repouso-espera-e-trava-de-palco).
- `Hold time`: o segurar de um footswitch de 0,3 a 1,5 s (0,7 s como antes).
- `Stage lock`: knobs, botões e toque travados com os footswitches funcionando; segure o knob MENU para destravar.
- A memória das telas ficou 16 KB menor, para caber isto.

- `A–D` no mapa dos footswitches: um toque faz A a D chamarem as cenas 1 a 4, ao segurar (o toque continua fazendo o
  que fazia) ou no próprio toque, neste preset ou em todos, e tira de novo. Veja
  [A a D como chaves de cena](docs/manual/pt-br/07-controls.md#a-a-d-como-chaves-de-cena).
- O buffer do looper ficou 5 KB menor, para caber isto. Ele continua gravando 179 s, ou 89 s em estéreo.

- Amostras no looper, para acertar um som sem tocar: `Samples` na tela do looper (ou girar o knob MENU) guarda até
  três gravações da sua
  guitarra, de 4 segundos cada. O loop mais longo ficou um segundo menor (89 s) para dar lugar. Veja [Amostras](docs/manual/pt-br/10-looper.md#amostras-as-suas-gravações).


- waveod Studio no Linux: um AppImage, um `.deb` e um `.rpm` (x86-64), com o MIDI da pedaleira pelo ALSA. Veja
  [Linux](studio/README.md#linux).

- waveod Studio: uma gravação de firmware iniciada enquanto o Studio ainda procurava a pedaleira espera essa busca
  liberar a porta MIDI, em vez de falhar porque a porta está em uso.

- USB: a pedaleira conecta em computadores que não a reconheciam (Linux: `Cannot enable. Maybe the USB cable is
  bad?`), embora o firmware original e o modo de atualização funcionassem na mesma porta. A inicialização agora
  desliga o detector de carregador USB e calibra o transmissor, como o original faz.

- Correção: ao sair de um preset pesado demais para o processador, o preset seguinte podia ficar com todos os blocos
  desligados, por mais leve que fosse, e com o aviso `Too much for the processor`.

- O nome de um footswitch (`Name and colour`) aparece no cartão dele também no modo Cenas e, no modo Stomp, também
  quando ele usa as ações de todos os presets. Os cartões das cenas continuavam em `Scene 1` depois de dar nome ao
  footswitch, na pedaleira ou no waveod Studio. O nome da própria cena continua valendo primeiro.

- USB: o volume do computador para a pedaleira funciona no Linux, onde o som do computador quase sumia abaixo do volume
  máximo. A pedaleira agora informa os volumes USB em dB (−60 a 0), como a classe de áudio USB pede, em vez do 1 a
  100 do original.
  **No Windows, reinicie o computador uma vez depois desta atualização** (Reiniciar, não Desligar): até lá o Windows
  guarda a faixa de volume antiga, e mexer no volume dele para a pedaleira pode deixar o som do computador mudo.

- waveod Studio no macOS: a gravação do firmware na pedaleira funciona. Pelo bootloader, ela parava na primeira parte do
  arquivo, e a pedaleira não era mais encontrada depois de reiniciar no modo de atualização. A atualização rápida leva
  segundos.

## v0.6.0

Capturas feitas na própria pedaleira, 33 slots do Clone e capturas do Clone com um quarto do processador; `Levels`,
uma tela que mostra o que cada bloco faz com o volume; atualização do firmware em segundos; volume para cada jack,
dez perfis do EQ de saída e o bloco Pro EQ; a ação `Toggle`, nome e cor para a segunda função de um footswitch, o
medidor `PRESET` e um afinador que lê contrabaixo; e correções do estampido ao ligar, do preset ao ligar, das cenas,
da troca de preset com trails e de um laço de cabo MIDI.

- Capturas na própria pedaleira: ligue um amplificador, um pré ou um pedal de drive no FX loop, e ela copia o som para
  um slot do Clone sozinha, em cerca de cinco minutos, sem PC. Depois, `Listen to` alterna entre o aparelho e a cópia,
  com a sua guitarra, para comparar. Menu › `Utilities` › `Capture`. Veja
  [Captura](docs/manual/pt-br/13-capture.md).
- 33 slots do Clone em vez de 20, para capturas NAM e do Clone. As que você tem ficam onde estão. Um waveod mais
  antigo ou o firmware original não mostra os slots novos; eles continuam lá quando você volta.
- As capturas do Clone (não as NAM) gastam cerca de um quarto do processador que gastavam, num motor próprio do
  waveod: 5 % em vez de 23 % numa captura do original, medido no pedal. O som não é mais idêntico ao do original bit a
  bit; a diferença fica cerca de 80 dB abaixo do som.
- O menu tem dois cartões novos: `Volumes`, o nível de cada jack, e `Utilities`, onde agora ficam o looper, a bateria
  e o teste de latência, junto com a captura. Os footswitches e botões que os abrem são os mesmos.

- `Levels`, uma tela nova que mostra o que cada bloco faz com o volume, todos de uma vez: uma barra por bloco, para
  cima quando ele soma nível e para baixo quando ele tira, com a quantidade em dB. Toque a guitarra por um momento e
  o bloco que deixa o preset alto ou baixo demais aparece; o knob 1 passa a ser o nível desse bloco e o knob 3 o
  volume do preset, sem sair da tela. Abre pela pílula `Levels` da tela da cadeia. O looper ficou 0,19 s mais curto
  para dar lugar a ela. O waveod Studio mostra as mesmas barras embaixo da cadeia, com o knob de nível do bloco e o
  volume do preset ao lado: `Levels`, na barra de preset. Veja [Níveis](docs/manual/pt-br/04-chain.md#níveis).

- `Toggle`, uma chave nova dentro do `Turn it on and off` de um bloco. Num footswitch, num par, numa pisada longa ou
  num footswitch externo, cada pisada passa a inverter aquele bloco, façam o que fizerem as outras ações
  da tecla: dois blocos em `Toggle`, um ligado e o outro desligado, trocam de lugar a cada pisada. Num control change
  MIDI, cada valor de 64 para cima inverte o bloco e os menores não fazem nada, então um controlador que manda sempre
  127 muda o bloco a cada pisada, e não uma sim, outra não (#23). O waveod Studio também tem a ação, com um pedal neste
  waveod. Versões anteriores tocam essa ação como `Reversed`. Veja
  [Blocos](docs/manual/pt-br/07-controls.md#blocos).

- Acabou o estampido da própria partida do pedal quando a tela acende. Ao ligar, os conversores de entrada levam
  cerca de um segundo e meio para assentar, com saltos de até o fundo de escala, e isso passava pelo preset até as
  saídas (ouvido nos fones). Agora entradas e saídas ficam em silêncio até os conversores assentarem, de
  1,2 a 3 s depois que o som começa (cerca de 2 s no pedal medido), e então sobem em 0,3 s. O estampido do
  instante em que o pedal é ligado, com a tela ainda apagada, é a parte analógica do pedal sendo energizada: o
  firmware original também tem, e nenhum firmware consegue tirá-lo.

- A tela NAM do waveod Studio também aceita arquivos de captura do Clone (`.tone`, `.clo`): o modelo filtro,
  saturação, filtro que o bloco Clone toca. Eles são gravados para um Clone que guarda o segundo filtro inteiro, até
  1920 pontos (43 ms), onde o Clone original guarda 1024: uma captura que inclui o gabinete mantém a cauda dele. Uma
  captura que cabe no espaço do original soa igual nos dois. Numa captura feita em outro aparelho, os níveis são
  trazidos para os do pedal, e o `Gain` em 50 deve levá-la mais ou menos como naquele aparelho (uma suposição sobre
  as entradas dos dois aparelhos, ainda não medida). O slot aparece como "Clone capture, long IR"; no firmware
  original ele toca como uma captura comum do Clone. Veja [docs/clone_import.md](docs/clone_import.md).

- Um medidor `PRESET` mostra o quão alto o preset está, independente do MASTER. A faixa da barra superior agora tem
  três medidores de nível da mesma largura: `IN`, `PRESET` e `OUT`. `PRESET` é o nível médio do preset (RMS em
  300 ms), com o volume dele e as caudas de delay e reverb, antes do Output EQ e do MASTER, então dá para nivelar os
  presets entre si onde quer que o MASTER esteja; `OUT` continua sendo o que chega aos jacks. A linha de medidores
  da tela do menu os chama de `IN`, `PRESET`, `OUT`, `DSP` e `MEM` em todos os idiomas, como a barra de status do
  waveod Studio, que também mostra `PRESET` (com um pedal neste waveod). Veja
  [Os medidores](docs/manual/pt-br/01-getting-around.md#os-medidores).

- A atualização do firmware leva segundos em vez de dois minutos. Um pedal com este waveod grava a atualização por
  conta própria: o waveod Studio envia só as partes do arquivo que o pedal ainda não tem (os efeitos, os IRs de
  caixa e os presets de fábrica quase nunca mudam), o pedal confere e grava apenas o que é diferente, e reinicia.
  Medido no pedal: uma versão nova em 19 s em vez de 113 s.
  O pedal mostra `FIRMWARE UPDATE` com o andamento; o som para e um loop gravado no looper se perde, como em
  qualquer atualização. A parte do pedal que instala atualizações (o bootloader) nunca é gravada, e o modo
  original de atualizar continua funcionando e é usado sozinho sempre que o novo não puder ser (a primeira
  atualização para esta versão, um arquivo do firmware original, uma falha): se a energia cair enquanto o pedal
  grava, ele liga esperando uma atualização, como antes. Veja [docs/update.md](docs/update.md).

- A segunda função de um footswitch tem nome e cor próprios. Enquanto `Second function` está ligada, a tela do
  footswitch tem a linha `Second name and colour`: o nome que o cartão mostra e a cor da luz enquanto a segunda
  função está tocando, de modo que a luz mostra em qual função o footswitch está. Sem cor (`Same as 1st`) ela
  continua com a da primeira função, como antes; o modo Cenas tem a sua, como na primeira função. Também no waveod
  Studio (um pedal com um waveod mais antigo não guarda isso). Um preset salvo com isso continua carregando num
  waveod mais antigo, em que a segunda função fica com a cor da primeira e sem nome próprio.
- A cor que você dá a um footswitch também vale para a luz dele quando ele tem uma função (`Tap tempo`, o
  afinador, o looper, um passo de banco...) no lugar de um bloco; antes só o cartão ficava com ela e a luz
  continuava com a cor da função. `Tap tempo` continua piscando no tempo. As luzes que mostram um estado mantêm
  as cores: o footswitch de um preset fica branco no preset que está tocando, e `Pedal side A/B` fica verde ou
  vermelho.
- Corrigido: a pedaleira ligava no último preset salvo, e não naquele em que foi desligada. O preset que toca agora é
  lembrado depois de tocar por 3 segundos, seja como for que ele foi escolhido (na pedaleira, por MIDI ou pelo
  waveod Studio). Mudar um ajuste global depois de salvar também podia fazer a pedaleira voltar, ao ligar, para o
  preset em que ela tinha ligado antes.
- Corrigido: num preset com muitos knobs de cena, um knob podia mudar nas quatro cenas. Cabem 32 num preset, e um
  bloco Cab sozinho pode ocupar 12, a maioria com o mesmo valor em todas as cenas. Com tudo ocupado, um knob girado
  numa cena agora toma o lugar de um que é igual nas quatro, sem mudar o som. Se não houver nenhum assim, o waveod
  Studio também avisa que o knob muda em todas as cenas; antes, só a tela do pedal avisava.
- Corrigido: no waveod Studio, a roda do mouse mudava o `Time` de um reverb em um segundo inteiro por clique (#38).
  Os knobs que vão de valores muito pequenos a muito grandes (os tempos e filtros dos efeitos próprios do waveod)
  agora andam em proporção ao valor em que estão, com a roda e arrastando: cerca de 0,1 s por clique em 3 s. Shift
  continua andando um passo por vez.
- Corrigido: no waveod Studio, os botões `=` e `C` de um knob de cena escondiam quase todo o nome dele. O nome agora
  tem a linha só para ele, e as cenas ficaram mais fáceis de ler: cada marca em volta do knob traz o nome da sua cena
  (`C1`, `C2`...; a que está tocando é onde o ponteiro está), e parar o mouse no `C`, agora no pé do knob, mostra os
  quatro valores. No lugar do `=`, o cartão do knob oferece `Same in every scene` quando o mouse está sobre ele.
- Corrigido: um preset com o amp `Supero 2 OD` podia ficar mudo e deixar o pedal inteiro mudo, qualquer que fosse o
  preset seguinte, até desligar e ligar (#35). Acontecia ao carregar um preset com o `Tone 1` do amp em 46: ali
  a própria conta do original deixa o amp instável, e o som dele crescia sem parar. Em alguns outros
  valores de Tone (também no `Supero 2 CL`), o amp perdia o som depois de um tempo tocando. O `Calif Bass` tinha o mesmo defeito em
  alguns ajustes raros, depois de alguns segundos, e alguns amps Bog e Calif, depois de meia hora. Todos agora ficam estáveis e soam como antes em todos os outros
  ajustes. E, se algum efeito disparar assim, o pedal agora o silencia e reinicia o preset sozinho.
- Corrigido: trocar de preset com um delay ou reverb ainda soando (`Trails`) podia mostrar `Too much for the
  processor` e desligar todos os blocos do preset novo, mesmo com os dois presets folgados no processador (dois de
  60 % já bastavam). O rastro que não cabe junto do preset novo agora só é cortado, e o preset novo continua
  tocando (issue #35).
- Trocar entre presets pesados não estala mais por tocar os dois ao mesmo tempo: o pedal mede o preset novo antes de ele
  tocar e primeiro apaga, com um fade, o que não cabe junto: o amp antigo ou, se preciso, o rastro de delay e reverb.
- Corrigido: as ações de todos os presets podiam não ser gravadas com a tabela cheia (48 ações MIDI e seis nomes
  de cartão com 8 caracteres).
- Corrigido: uma ação `Only while held` num footswitch de cena não fazia nada no modo Cenas. Pisar no footswitch
  chama a cena dele, que devolvia o bloco ou o parâmetro ao que a cena tinha; pior, o valor da ação era gravado na
  cena que estava tocando e o preset passava a contar como modificado. O que uma ação `Only while held` segura
  agora fica enquanto o footswitch está pressionado, seja qual for a cena chamada nesse meio-tempo (por esse
  footswitch, outro ou MIDI); ao tirar o pé, o bloco, ou um knob que muda com as cenas, volta ao que a cena que
  está tocando tem. Nunca é gravado numa cena nem deixa o preset modificado.
- Um cabo do MIDI OUT de volta ao MIDI IN não trava mais o pedal. Toda mensagem recebida é repassada às saídas
  (MIDI thru), então com esse cabo uma mensagem ficava dando voltas para sempre, agindo de novo a cada volta, e
  cada link de MIDI out que ela alcançava somava mais uma. Agora o pedal percebe o laço (ele envia um SysEx curto
  próprio pela saída TRS quando chega uma mensagem que ele acabou de enviar, e o vê voltar) e, enquanto o cabo
  estiver ali, não repassa nada do que recebe pelo TRS: a mensagem enviada por um link de MIDI out volta e aciona
  os links MIDI do próprio pedal uma vez, que é para isso que o cabo serve. Links que respondem uns aos outros
  pelo cabo param depois de 8 voltas. Sem esse cabo o thru continua como antes. Além disso, um MIDI clock
  recebido não é mais repassado a uma saída em que o pedal envia o próprio clock.
- O afinador lê contrabaixo: uma nota a partir de 25 Hz, abaixo do si grave de um baixo de cinco cordas (ele parava
  em 52 Hz, então o mi grave do baixo não mostrava nada). Só as notas abaixo de 52 Hz demoram um pouco mais para
  aparecer, cerca de 75 a 90 ms em vez de 50; todas as outras são lidas como antes, e a visualização das seis cordas
  funciona como antes (para afinar um baixo, desligue-a: os harmônicos de uma corda do baixo podem fazê-la aparecer).
  Veja [docs/tuner_low.md](docs/tuner_low.md).
- Volume para cada jack: Settings › `Input and output` › `Volumes` (toque o grupo de novo) mostra o nível de cada
  jack num lugar só. `Input` e `Aux in` são as próprias configurações `Input level` e `Aux in level`; o FX return, a
  Out L, a Out R e o FX send ganham um volume próprio, de 0 a 100 (100 é o jack como ele vem, 50 é −12 dB).
  Funciona com o I/O normal, em que os jacks do FX loop são do bloco FX Loop, e com o I/O expandido, em que
  linhas da cadeia começam ou terminam no FX return, no FX send ou no aux in; a tela diz qual dos dois e marca o
  jack que uma linha usa. A barra do topo escolhe o que o knob **MASTER** controla: `L = R` (de fábrica, Out L e
  Out R no nível do knob), `L + R` (cada saída também no seu volume, o knob mantendo a proporção entre elas), ou só
  `L`, `R` ou `Send`, e as outras saídas passam a seguir só o volume da tela. Trocar não muda
  o nível de nenhuma saída: a que sai do knob fica no nível em que estava, como volume, e o knob espera (`MASTER
  held at 65`, `Turn MASTER to 65 to take over.`) até ser girado ao nível da saída que ele passa a controlar, mesmo depois de desligar
  e ligar o pedal. Também no waveod Studio, Global › `Volumes`, onde uma saída que só o MASTER define mostra o
  nível do knob, em cinza (`MASTER sets it`); um pedal com um waveod mais antigo não tem essa seção. Ver [docs/io_volume.md](docs/io_volume.md).
- Dez perfis para o EQ geral, e a escolha das saídas em que ele age. Cada perfil é um EQ inteiro com nome (para o
  PA, os fones, uma sala); o chip no canto superior esquerdo da tela do EQ, ou **SAVE**, abre os perfis: tocar um,
  `Rename` ou `Copy to...` para outro. Os perfis são globais, não por preset. As funções
  de footswitch e MIDI `EQ profile 1` a `EQ profile 10`, `EQ profile +` e `EQ profile −` trocam pelo pé. `Outputs`
  põe o EQ em `L`, `R` e/ou `Send` (`L + R` como antes); EQ no send só é recomendado quando ele é usado como saída,
  e a tela avisa isso. Toda mudança do EQ agora é gradual em vez de pular, então dá para trocar de perfil tocando;
  parado em `L + R`, o EQ é o do original, bit a bit. Também no waveod Studio, Global › `Output EQ`; o Studio só
  oferece as funções de perfil de EQ a um pedal que as tem. Ver [docs/eq_profiles.md](docs/eq_profiles.md).
- Pro EQ, um efeito novo em EQ: a EQ global como um bloco que pode ir em qualquer ponto da cadeia. O mesmo low cut,
  low shelf, quatro bandas, high shelf, high cut e level, com os mesmos filtros. Um bloco tem 15 knobs, então o Q
  fica fixo em 0,71 (o padrão da EQ global); os cortes mostram `Off` no extremo e uma banda em 0 dB fica de fora.
  Ele vem junto com o firmware.
- waveod Studio: uma versão nova do app podia abrir com a página da versão anterior, guardada no cache da janela,
  e ficar sem as telas novas. Agora o cache é esvaziado sempre que a página muda.
- O **ADSR** tem um modo novo, **Palhetada**: como o Disparo único, mas cada nota palhetada na guitarra acima do
  `Nível da palhetada` (-40 dB) toca a curva dele, faça a nota o que fizer depois (um "auto whammy" que sempre chega
  no mesmo lugar); os gatilhos de footswitch e MIDI continuam disparando também. No waveod Studio também. Versões
  anteriores leem um ADSR no modo Palhetada como Segurando, então o Studio não oferece Palhetada a elas.
- waveod Studio: os presets da pedaleira numa lista ao lado da cadeia, banco por banco, para trocar de preset com um
  clique enquanto você edita. O botão à esquerda da barra do preset mostra e esconde a lista (ela começa escondida).
  Um clique carrega o preset, perguntando antes sobre edições não salvas, e a lista acompanha a pedaleira quando um
  footswitch troca o preset.
- waveod Studio: dá para digitar o valor de um knob. Dê dois cliques no valor, digite o número (`2.5k` para milhares,
  com vírgula ou ponto) e aperte Enter; fora da faixa ele vai para o extremo mais próximo, e Esc deixa como estava.
  Dois cliques no próprio knob continuam voltando ao valor inicial.
- O waveod Studio importa os presets do firmware original: **Importar…** também aceita os arquivos `.prst` que o
  editor original exporta. Antes de gravar qualquer coisa, ele lista cada bloco do preset e o que toca no lugar
  neste pedal: o mesmo efeito, o primeiro efeito do menu com os valores padrão quando o pedal não tem aquele efeito,
  ou nada; os blocos que tocam uma captura do Clone ou um IR de usuário vêm marcados, porque tocam o que este pedal
  tiver naquele slot. Nome, estilo, volume, BPM, a cadeia, todos os knobs, os knobs rápidos, EXP, CTRL e as funções
  dos footswitches vêm junto; a cadeia fica em série, como no original. Um arquivo que não é um desses presets,
  ou um danificado, é recusado com uma mensagem. Veja
  [docs/native_presets.md](docs/native_presets.md).
- Tudo o que as telas novas ajustam pode ser alcançado sem a tela de toque: segure o knob MENU num grupo das
  configurações para abrir a tela dele (Tuner, e `Input and output` para os volumes; apertar continua mostrando os
  próximos ajustes); em `Volumes` o knob MENU também para no que o MASTER controla (aperte-o, ou gire o knob 1, para
  mudar); no EQ de saída ele para no chip do perfil depois de Level (aperte para abrir os perfis).
- A animação inicial pode ser desligada: `Settings` › `Display` › `Start-up animation` (a terceira página do grupo; no
  waveod Studio, em `Settings` › `Display`). Em `Off` o pedal liga direto na tela inicial, com os footswitches e os
  outros controles funcionando desde o primeiro instante, cerca de 3 segundos antes. O som já saía desde o começo e
  continua assim. Vale a partir da próxima vez que o pedal for ligado.

## v0.5.0

Um visual novo na pedaleira e no waveod Studio, com temas de cores; presets que podem ser apagados, Auto cab e o
efeito Auto Swell; dois blocos NAM num preset; o editor de controles do Studio tocando ao vivo, wvlib e TONE3000;
o overclock, a proteção de temperatura da CPU e o MIDI clock de saída; e várias correções de footswitch, looper e
gravação.

- Uma interface nova na pedaleira. Todas as telas foram desenhadas de novo: formas preenchidas sobre o fundo escuro
  em vez de molduras, âmbar só para o que está ativo, textos em sentence case e palavras simples, e letras pequenas
  maiores (rótulos de 14 px, etiquetas de 15, corpo de 16), que se leem melhor de pé. A barra do topo tem botões
  redondos, o modo pelo nome, BPM, Vol e a cena como pílulas, um ponto em Save enquanto o preset tem alterações não
  salvas, e os medidores como uma faixa fina na borda. A home Preset mostra a cadeia em blocos, o que A a D carregam
  e os três knobs rápidos em cartões; a home Stomp, um cartão por footswitch, com o que ele faz quando segurado; a
  home Scenes, cada cena com os seus blocos. O botão **EFFECTS** agora abre a cadeia de quase todas as telas; o modo
  muda como antes com **BANK −** e **BANK +** juntos, com o botão de modo da barra do topo ou por MIDI. Os
  footswitches externos se chamam `External 1` e `External 2`.
- Os controles na pedaleira, no visual novo: o mapa dos footswitches tem botões Presets, Stomp e Scenes para o modo
  que mostra, um cartão por footswitch com a primeira ação e o que ele faz segurado, e os pares como chips sob os
  seus dois footswitches. A tela de um footswitch lista as ações por tipo de pisada (`Press`, `Hold`, `Second`), e
  cada grupo diz de onde vêm as ações: de todos os presets, `This preset` ou `Nothing here`, trocado com um toque. A
  tela de um pedal de expressão mostra a faixa de cada ação, do calcanhar à ponta, com a posição do pedal sobre
  ela. Escolher para onde vai uma ação mostra os blocos da cadeia numa faixa, depois cenas, funções, moduladores e
  MIDI. Olhar uma ação de todos os presets não a copia mais para o preset, e uma ação removida fica removida.
  Experimental: na cadeia, **CTRL** com um bloco selecionado o liga ao próximo footswitch que você pisar (liga e
  desliga no modo Stomp), ou a um pedal ou a um CC MIDI; o mesmo footswitch de novo remove a ligação.
- Temas de cor: Settings › `Display` › `Theme` escolhe `Dark` (de fábrica), `Midnight` (um fundo preto-azulado com
  azul para o que está ativo), `Carbon` (preto e branco, com cor só nos blocos) ou `Light` (cartões brancos sobre um
  fundo claro, com as cores dos blocos refeitas para ele). Muda na hora.
- A home Scenes pode mostrar a cadeia: Settings › `Display` › `Scenes screen` em `Chain` desenha um mapa pequeno da
  cadeia sobre as quatro cenas, cada bloco aceso na sua cor enquanto está ligado e acompanhando a cena que toca;
  `Chain + bank` também põe **BANK −** e **BANK +** sobre as cenas 3 e 4, como nos footswitches. `Cards` (de
  fábrica) é a tela como era. O waveod Studio tem o ajuste em Settings › Display quando o pedal o informa.
- Um medidor MEM mostra quanto da memória dos efeitos o preset que toca usa (o mais cheio dos seus espaços:
  código, constantes, estado, buffers): cinza, ao lado do DSP nos medidores da barra do topo, e na tela Menu como
  `DSP n%  MEM n%`.
- Cabem dois blocos NAM num preset: a memória de estado dos efeitos cresce de 192 para 272 KB. Os módulos antigos
  Split, Path B e Merge do firmware original saíram (o roteamento da própria cadeia os substituiu); um preset que
  ainda tenha um deles o toca como bloco ausente, que deixa o sinal passar.
- A barra de status do waveod Studio mostra o que a barra do topo da pedaleira mostra: os medidores IN e OUT, a
  carga do DSP, a temperatura e o clock da CPU, e o MEM (âmbar a partir de 75 %, vermelho a partir de 90 %).
  Precisa de uma pedaleira cujo waveod os envie (protocolo 21); o MEM some numa que não o informa.
- A aba Effects do waveod Studio explora o wvlib, a biblioteca de módulos de efeito da comunidade: busca, filtros
  por menu, a página de um efeito, Install e Install and try (grava o módulo na pedaleira e o põe no preset em
  edição). Contribuição de Pedro Camargo (#21).
- O manual do usuário (docs/manual) foi escrito de novo para as telas novas, em inglês e português, com todas as
  imagens tiradas de novo.
- Para desenvolvedores: `waveod-sim window` abre a tela da pedaleira numa janela no Windows e roda o firmware em
  velocidade real (o mouse é a tela de toque, o teclado os footswitches, botões, knobs e pedais; F12 salva uma
  imagem); `waveod-sim.bat` compila o simulador e o abre.
- O waveod Studio ganhou o visual novo da pedaleira: as mesmas cores, fonte (Barlow Semi Condensed) e palavras das
  telas da pedaleira, em todas as abas, folhas e perguntas. Os quatro temas da pedaleira (Dark, Midnight, Carbon,
  Light) são escolhidos no botão de sol / lua ao lado do idioma e ficam guardados entre as sessões. A aba GRID
  agora é `Chain` e GLOBAL é `Settings`; o navegador de modelos lista as categorias e depois os modelos de uma
  categoria. O Reamp, o nivelamento de volumes e as imagens do README seguem o visual. `studio/DESIGN.md` descreve
  o sistema.
- waveod Studio, edição do som:
  - Um parâmetro que um modulador move mostra isso no knob: um arco fino sobre a faixa que o modulador percorre, e
    o ponteiro segue o valor que a pedaleira toca agora (lido dez vezes por segundo, então um LFO rápido aparece
    em amostras).
  - A aba Chain marca os blocos que mudam de uma cena para outra, com quatro barrinhas (C1 a C4, acesas onde o bloco
    está ligado). Um bloco selecionado que está ligado em umas cenas e desligado em outras mostra quais, e
    `Same in every scene` aplica o ligado ou desligado da cena ativa nas quatro.
  - Um parâmetro de cena cujos valores diferem entre as cenas tem uma marca por cena em volta do knob, a da cena que
    toca mais clara; o botão `=` no knob põe o valor desta cena em todas.
  - Presets › `Compare…` põe dois presets lado a lado: o escolhido e outro, ou o preset em edição como está tocando,
    com as edições não salvas (o padrão quando o escolhido está tocando e modificado). Lista o que difere: nome,
    volume, BPM, roteamento, estilo; blocos que só um tem, blocos ligados, desligados ou trocados de posição, e cada
    parâmetro com os dois valores; e se as cenas, as ligações ou os moduladores diferem. Nada é carregado.
  - As marcas nos knobs e `Same in every scene` precisam de uma pedaleira com um waveod que as tenha (protocolo 24);
    o Compare funciona com qualquer uma.
- waveod Studio: o editor de controles toca o preset que está tocando enquanto você edita. Moduladores, ligações
  dos footswitches, pedais e MIDI CCs soam na pedaleira a cada mudança, sem gravar nada antes; o cabeçalho mostra
  `Live`. O preset conta como modificado, e `Save preset` grava os controles junto com as outras edições do preset,
  como o SAVE da pedaleira; o editor continua aberto. Fechar com mudanças pergunta se quer salvá-las, mantê-las sem
  salvar (como as edições da cadeia) ou desfazê-las. Em outro preset, ou se outro preset começar a tocar
  (`Not playing`), o editor grava o preset armazenado como antes. Precisa de uma pedaleira com um waveod que tenha
  isso (protocolo 23).
- Presets podem ser apagados, na pedaleira e no waveod Studio; a posição fica livre, mostrada como `(empty)`, e os
  outros presets continuam onde estão. Na pedaleira, abra a lista de presets e segure um preset (ou aperte CTRL no
  que está com o anel branco): uma pergunta mostra o número e o nome dele, e MENU ou Delete apaga, EXIT ou Cancel
  mantém. No waveod Studio, escolha um preset em Presets e clique em Delete (ou aperte a tecla Delete); ele faz a
  mesma pergunta, e Undo devolve o preset enquanto a posição dele continua vazia. Os dois avisam quando é o preset
  que está tocando com alterações não salvas, que vão junto; a pedaleira então toca um preset vazio nessa posição.
  Um preset de fábrica, ou um salvo com o firmware original, é apagado só do waveod: o firmware original guarda a
  própria cópia. O Studio mostra Delete com uma pedaleira cujo waveod já tem isso (protocolo 22).
- Auto cab: escolher um amplificador também põe o gabinete que combina com ele (o firmware original da pedaleira tem
  isso como Auto CAB Match). Todo bloco Cabinet por onde o som do amplificador passa, até o próximo amplificador ou
  Clone, muda para o gabinete desse amplificador; com duas pistas, um gabinete na outra pista fica, e também um
  depois do merge quando cada pista tem o seu amplificador. Só o gabinete muda: o volume, os cortes e os microfones
  do bloco ficam como estavam. Os blocos IR nunca mudam, nenhum bloco é adicionado, e um gabinete que você mesmo
  escolhe fica até você escolher um amplificador de novo. Vem ligado de fábrica (o ajuste é o do próprio firmware
  original, então uma pedaleira que o tinha desligado lá continua desligada), o que quer dizer que experimentar um
  amplificador depois do outro na lista de modelos agora muda o gabinete a cada vez. Settings › Presets › Auto cab
  desliga; o waveod Studio tem o ajuste em Settings › Presets, como Auto cab, quando o pedal o informa.
  Amplificadores instalados pelo waveod Studio e capturas Clone não têm gabinete próprio e não mudam nenhum.
- Um footswitch cuja ação própria num preset troca de preset (uma função de preset ou de banco) podia saltar duas
  vezes: o preset de destino executava a ação dele para o mesmo footswitch no mesmo pisão. Agora salta uma vez só,
  também quando a função está em `Right away` e quando é um control change MIDI que faz a troca. Uma ação de todos
  os presets continua como antes: o que vem depois da função de preset no mesmo footswitch (uma cena, por exemplo)
  ainda é executado, no preset recém-carregado.
- A visualização das seis cordas do afinador pode ser desligada: Settings › Tuner › Six-string view (On de fábrica)
  em Off deixa as seis cordas de fora, e o afinador sempre lê uma nota só, mesmo com várias cordas soando. O waveod
  Studio tem o ajuste em Settings › Tuner, como Six-string view, quando o pedal o informa. O grupo Tuner agora
  tem quatro ajustes: apertar MENU nele mostra os próximos, como nos outros grupos, e tocar no grupo de novo abre o
  afinador.
- O waveod Studio explora o [TONE3000](https://www.tone3000.com): nas telas NAM e IRs, Browse TONE3000 abre o
  catálogo numa janela do próprio Studio, mostrando só o que o slot aceita (capturas NAM A2, que rodam no motor NAM
  do pedal, ou IRs). Entre na sua conta uma vez, escolha um tone e o Studio lista os modelos dele com o criador, o
  tipo de equipamento e a licença; o que você clicar é baixado e abre a folha de sempre, que ainda pergunta antes
  de gravar o slot. Só é baixado o que você escolhe. Powered by TONE3000; veja docs/tone3000.md.
- Auto Swell (DYN › Swell), um efeito novo embutido: cada nota entra em fade a partir do silêncio, como um pedal de
  volume que se move sozinho. Ele escuta a guitarra limpa na entrada, então funciona também depois de um amp
  distorcido. ATTACK define a duração do swell (ou uma divisão do tempo com SYNC), CURVE a forma, DEPTH de onde ele
  parte e SENSITIVITY o que conta como nota nova. Com TRIGGER em Every Note, uma palhetada nova sobre uma nota que
  ainda soa faz o swell de novo; After Silence só faz o swell de uma nota que começa depois do silêncio. Coloque-o
  antes dos delays e reverbs. Ligado, o som sai 6 ms depois: esse lookahead permite abaixar a nota que ainda soa
  antes de a palhetada nova chegar, então uma nota nova nunca dá clique. Em bypass não há atraso.
- O waveod Studio procura versões novas: ao abrir, ele pergunta ao GitHub qual é a última versão e, quando o
  firmware do pedal ou o próprio Studio está mais antigo, mostra o que mudou (em português também) com um botão para
  cada um. Atualizar o pedal baixa o firmware, confere com o `SHA256SUMS.txt` da versão e abre a janela de firmware
  de sempre, que continua perguntando antes de gravar; Baixar o Studio baixa o zip novo pelo navegador. Um aviso na
  barra do topo fica enquanto houver algo mais antigo; Pular esta versão impede que a janela abra sozinha para
  aquela versão. A verificação vem ligada e se desliga na aba Pedal, que também tem Verificar agora. Só são pedidas
  ao GitHub as informações públicas da versão: nada sobre você ou o seu pedal é enviado. Um firmware compilado
  entre versões não é comparado.
- No modo Scenes, BANK − e BANK + agora trocam de banco como nos outros modos: com Settings › `Presets` › `Bank
  change` em `Wait` (de fábrica) eles abrem a seleção de banco; em `Instant` carregam o banco seguinte na hora.
  Antes eles passavam para o preset anterior ou o próximo. A home Scenes mostra o que as teclas fazem. Uma tabela
  global de controles salva antes também muda, a não ser que você tenha posto outra coisa nessas teclas.
- Overclock: Settings › `About` › `Faster processor` roda o processador a 696 ou 720 MHz, ou a 792 ou 816 MHz
  (experimentais), em vez dos 600 MHz originais (o ajuste de fábrica). Os efeitos ganham espaço na mesma proporção:
  20 % a mais a 720 MHz, 36 % a mais a 816, então um preset que sobrecarrega a 600 MHz pode tocar. Os clocks mais
  rápidos precisam de uma tensão de núcleo maior, e o chip esquenta mais e pode durar menos, por isso ligá-lo a
  partir de 600 MHz mostra um aviso e pede que você digite TURBO; passar entre os clocks rápidos, ou voltar para
  600 MHz, é imediato. A linha `CPU · RAM · flash` logo abaixo mostra os clocks que a pedaleira mede. A pedaleira
  volta sozinha para 600 MHz depois de um travamento com o overclock ligado, e quando você segura EXIT ao ligar.
- Proteção de temperatura da CPU: quando o processador fica a 85 °C ou mais por 3 segundos com o overclock ligado,
  a pedaleira volta para 600 MHz e avisa (`CPU too hot`); ligue o overclock de novo depois que ela esfriar. A 95 °C
  a proteção do próprio chip reinicia a pedaleira, seja qual for o clock; a inicialização seguinte avisa que a CPU
  superaqueceu e sobe a 600 MHz.
- Mudar `Faster processor` não arrisca mais um reinício quando o preset está perto do limite: a proteção contra
  sobrecarga acompanha o clock novo na hora.
- O MIDI clock de saída (Settings › `MIDI` › `Send clock`) funciona: o timer dele contava um clock de entrada que
  não roda nesta pedaleira, então nenhum clock era enviado. Agora conta o mesmo clock de 24 MHz que o resto do
  firmware usa, que o overclock não muda. Conferido por USB a 211 BPM com a CPU a 816 MHz (211,02 BPM medidos no
  computador); a saída TRS usa o mesmo timer, mas não foi conferida com equipamento MIDI.
- Corrigido: depois de `Too much for the processor`, o footswitch da cena que estava tocando (em geral o A, cena 1)
  chamava essa cena com todos os blocos desligados, enquanto as outras cenas ainda traziam o som de volta. Agora a
  sobrecarga desliga os blocos sem mexer nas cenas: o footswitch de qualquer cena, o da ativa também, liga os blocos
  dela de novo. O aviso também acende a tela que o `Screen turns off` tinha apagado.
- Corrigido: um gatilho de ADSR aprendido num footswitch (na tela dos moduladores) tomava o lugar do que a tecla
  fazia pelos controles globais: no modo Scenes, a tecla com gatilho parava de chamar a cena dela. Agora o gatilho
  se junta a esses links. Num preset salvo com um gatilho assim, acrescente a cena de volta na tela do
  footswitch, em Controls.
- Um footswitch em ALTERNATE não passa mais para uma função sem links. Antes ele ia para a função vazia depois de
  dois segundos e não fazia nada até ser segurado de novo; agora segurá-lo vale como uma pisada normal.
- Corrigido: uma cor de footswitch definida só para o modo Scenes não era salva com o preset.
- Corrigido: parar ou apagar o looper deixava a gravação automática esperando a guitarra.
- Corrigido: as ações definidas para pisar de novo no footswitch do preset que toca ignoravam as de `Hold` e `Only
  while held`. Segurar esse footswitch agora as executa no lugar das do próprio footswitch (sem nenhuma, as dele
  valem como antes).
- Corrigido: salvar trocando com uma posição livre deixava um preset vazio na posição antiga; agora ela fica livre.

## v0.4.1

Três correções: ruído em presets pesados, a tela apagando enquanto um pedal de expressão se move e o waveod Studio
que não abria no Windows a partir do zip baixado.

- Um ruído alto em presets pesados: a partir de uns 74 % no medidor de DSP, a saída lia cada bloco enquanto ele
  ainda estava sendo escrito e misturava cada bloco novo com o anterior. Agora a saída lê cada bloco 1,29 ms depois
  da entrada, folga para os 1,25 ms que a proteção de sobrecarga permite, e o ruído sumiu. A latência vai de
  3,36 ms para 3,47 ms (OUT L ligado no INPUT, medida no pedal); GLOBAL › LATENCY e a documentação trazem
  os números novos.
- Desligamento da tela: com SCREEN TIMEOUT ligado, mover um pedal de expressão (ou o MASTER) apagava e acendia a
  tela a cada movimento. Agora o movimento mantém a tela acesa, como devia.
- waveod Studio no Windows: extraído do zip baixado com o extrator do próprio Windows, ele não abria (cada arquivo
  leva a marca do download, e o Windows então se recusa a carregar as DLLs de que a janela precisa). Agora o Studio
  tira essa marca das suas próprias DLLs antes de começar; se o Windows ainda as recusar, uma mensagem explica como
  desbloquear o zip (Propriedades › Desbloquear) em vez de um relatório de erro.

## v0.4.0

Uma tela de BANK como a do firmware original, lanes (experimental), a volta do desligamento automático da tela,
footswitches externos como controles, copiar e colar blocos e o BPM e o volume do preset no waveod Studio, e um Pitch
Pedal mais leve.

- O waveod Studio edita o BPM e o volume do preset: os campos `BPM` e `VOL` na barra do preset aceitam arrastar, a
  roda do mouse, as setas do teclado ou um valor digitado, e aparecem em qualquer largura de janela (antes eram só
  leitura e sumiam em janelas mais estreitas). Com o tempo global ligado, `BPM` aparece marcado GLOBAL e edita o
  tempo do próprio preset, como o knob de BPM do pedal; o pedal agora informa esse tempo e o global ao Studio.
- O desligamento automático da tela voltou: GLOBAL › DISPLAY › SCREEN TIMEOUT apaga a tela depois de 1, 5, 10, 30
  ou 60 minutos sem nenhum controle tocado (NEVER, o ajuste de fábrica, a mantém acesa), para poupar o display. O
  próximo controle a acende de novo; um footswitch também faz o que faz, enquanto o knob, botão ou toque que acende
  a tela não muda nada. O MASTER e os pedais de expressão também a acendem. O ajuste é o do firmware original
  (Display Time, em segundos), então os dois firmwares concordam. Também na aba Global do waveod Studio.
- GLOBAL › DISPLAY › BRIGHTNESS estava invertido: 100 % era o mais escuro e 10 % o mais claro. O backlight agora
  segue o ajuste do jeito certo.
- Cores dos footswitches no modo cena: COLOR na tela de controles (e no waveod Studio), escolhida com o modo SCENES na
  tela, agora é uma cor só desse modo. A luz do footswitch da cena ativa e o cartão dela na aba SCENES usam essa cor
  (AUTOMATIC é ciano, como antes); antes, o ajuste era aceito mas não fazia nada lá, e mudava a cor do modo stomp.
  Presets antigos continuam em ciano.
- Footswitches externos como controles: EXT. FS 1 e EXT. FS 2 (o jack EXP 2 em 1 ou 2 FOOTSWITCHES) agora são teclas
  da tabela de controles, como A-D: links para blocos, parâmetros, cenas, funções ou MIDI, com PRESS, HOLD e WHILE
  HELD, iguais em todos os modos dos footswitches, aprendidos pisando neles. Eles ficam no grupo FOOTSWITCHES no
  pedal e no waveod Studio. Um sem links continua executando a função que o GLOBAL dá a ele.
- Pares de footswitches segurados: um par (A + B, B + C, C + D, BANK - + BANK +) segurado por mais que um toque longo
  não fazia nada; agora o toque dele age quando você o solta, por mais que o tenha segurado, e os links HOLD dele
  (dava para configurá-los, mas nunca agiam) agem quando ele fica segurado. Os links WHILE HELD também funcionam.
- Tela BANK (troca de banco em espera, como no firmware original): BANK - / + não carregam mais um preset na hora;
  eles abrem uma tela com o próximo banco (ou o anterior), organizada como os footswitches, enquanto o preset que
  está tocando continua. BANK - / + passam pelos bancos (segurando, continuam passando), A-D carregam esse preset
  e fecham a tela, EXIT deixa tudo como estava. As seis luzes dos footswitches piscam em ciano enquanto ela está
  aberta. GLOBAL › PRESETS › BANK SELECT escolhe WAIT (o ajuste de fábrica) ou INSTANT (o comportamento antigo); o
  ajuste é o do próprio firmware original (Bank Sel Mode), então pedaleiras que nunca o mudaram começam em WAIT. A
  função de footswitch BANKS e os CCs MIDI 26-28 abrem a mesma tela; os CCs 22 / 23 continuam trocando de banco na
  hora. Também na aba Global do waveod Studio. Veja docs/manual/pt-br/02-playing-live.md.
- Lanes (experimental): cada fileira da cadeia pode ter origem e destino próprios, e há uma terceira fileira.
  Uma fileira começa na entrada da guitarra, no retorno do FX LOOP ou no AUX IN e termina nas saídas L / R
  (nível, pan) ou no envio do FX LOOP (nível); a terceira fileira é tirada da fileira 1 ou 2 em uma divisão e
  misturada de volta em uma junção, ou tem conectores próprios. Assim a cadeia pode dar a volta em um
  amplificador (quatro cabos), dar efeitos próprios ao AUX IN ou alimentar o envio separado das saídas. No
  pedal: marcas nas pontas das fileiras e um botão ROW 3 na tela CHAIN; no waveod Studio o mesmo na Grade
  (protocolo 18 do editor). Os modos simples e todos os presets guardados não mudam. Veja
  docs/manual/pt-br/04-chain.md e docs/architecture.md.
- Teste de latência: uma quinta rota, `OUTPUT L » AUX IN`, mede o pedal com um cabo da saída L ao jack AUX IN
  (qualquer lado do jack, seja qual for o nível do AUX IN). Também no cartão Latência do waveod Studio e como
  `latency AUX` na linha de comando (protocolo 18 do editor). Veja docs/latency.md.
- Manual do usuário em português do Brasil ([docs/manual/pt-br](docs/manual/pt-br/README.md)); as páginas em
  português do site apontam para ele.
- Pitch Pedal e Scale Harmony: mais leves e mais limpos ao subir o tom. A busca do ponto de salto trabalha com
  janelas inteiras, para no primeiro período claro e adianta parte de si um bloco, de modo que os maiores blocos
  no pedal em +12 st caíram de 116k para 77k ciclos (99 % deles abaixo de 44k, onde eram 115k) e a mediana de 33k
  para 22k (com o pedal em movimento, de 120k para 89k); o Scale Harmony com duas vozes, de 262k para 156k no
  pior caso. O salto agora cai numa fração de amostra, o que baixa em cerca de 20 dB o ruído entre os parciais
  de uma nota em tons de teste. Veja docs/pitch_pedal.md.
- O waveod Studio copia e cola blocos: Ctrl+C / Ctrl+V no Grid, ou o botão direito sobre um bloco ou um lugar
  vazio (o menu também liga ou desliga o bloco, salva como favorito ou remove). A colagem vai sobre o bloco
  selecionado, no lugar vazio selecionado ou no primeiro vazio, com o modelo e todos os ajustes do bloco copiado;
  a cópia continua enquanto você troca de preset, então um bloco vai de um preset a outro (copie, carregue o outro
  preset, cole, salve). O pedal aplica a colagem como aplica um favorito, sem guardar nenhum: os ajustes são do
  preset mesmo com cenas em uso (protocolo do editor 19).
- O waveod Studio duplica um preset: Duplicate nos detalhes do preset copia para o próximo lugar vazio. No preset
  ativo com edições não salvas, ele pergunta se salva antes ou duplica a versão gravada.
- O waveod Studio avisa quando o pedal está no modo de atualização (o bootloader, depois de uma atualização que
  falhou ou da combinação de footswitches ao ligar) em vez de "o pedal não respondeu", e oferece gravar o
  firmware ali. Um pacote que o bootloader recusa enquanto grava é reenviado no próximo tick, não na hora.
- waveod Studio em alemão: exportar ou importar favoritos volta a abrir o diálogo de arquivo (o filtro era recusado).
- Watchdog: o tempo limite do hardware é calculado a partir do clock que o pedal mede, e fica desligado quando esse
  clock não permite um tempo seguro; GLOBAL › SYSTEM › DIAGNOSTICS mostra então o clock medido.
- Afinador: a luz verde de afinado não pisca mais enquanto a leitura oscila em torno de 3 cents. Ela fica verde a
  até 3 cents e continua verde até 6 cents fora, tanto na visualização de uma nota quanto na de seis cordas.
- Afinador: a visualização de seis cordas não volta mais para a de uma nota enquanto o rasgueado soa. Agora ela
  confia nas quatro cordas graves; os harmônicos de uma corda só no B e no E agudo não contam como rasgueado.

## v0.3.0

Um modulador ADSR tocado por footswitches e MIDI, nivelamento do volume dos presets no waveod Studio, o fwports como
app próprio, um manual do usuário e um site.

- Modulador ADSR: um quarto tipo de modulador (MOD 1-4) que fica em 0 até uma tecla o disparar, então sobe
  (attack), desce até o sustain (decay), fica ali enquanto a tecla está segurada e volta a 0 (release). Tempos de 0
  a 10 s, uma curva por etapa, sustain de 0-100 %, redisparo a partir de 0 ou de onde está. Modos: SEGURAR (um
  footswitch segurado ou um MIDI CC a partir de 64 abre o gate), TRAVAR (uma pisada abre, a próxima fecha) e
  DISPARO ÚNICO (uma pisada toca tudo, com uma duração no sustain). Um footswitch que dispara um ADSR não tem pisada
  longa, então o gate abre no instante em que ele é pisado. Veja docs/modulators.md.
- MODULADORES na pedaleira: os ajustes do ADSR, uma linha GATILHO para cada tecla que o toca e + GATILHO, que aprende
  o próximo footswitch, chave da ponta ou MIDI CC; toque no desenho para tocar o ADSR. PARA ONDE tem um destino
  Modulador (MOD 1-4) para qualquer footswitch, chave da ponta ou MIDI CC.
- waveod Studio: o ADSR desenhado como a pedaleira o toca (arraste os pontos e as alças das curvas), os knobs dele,
  uma lista "Disparado por" no modulador e o destino Modulador no editor de controles.
- waveod Studio: **Nivelar volume** (Presets). Os presets escolhidos tocam o loop do Reamp um de cada vez enquanto o
  Studio mede a loudness deles na saída da pedaleira (ITU-R BS.1770, LUFS, depois do volume do preset e antes do EQ
  global e do MASTER). Ele então propõe o Volume que leva cada um a um alvo comum: por padrão a mediana, baixada para
  que o preset mais baixo consiga alcançá-la, ou um valor em LUFS ou um preset de referência seu. Presets que
  precisariam de mais de 100, e os silenciosos, são marcados em vez de forçados. Só as linhas marcadas são gravadas,
  e Desfazer o último nivelamento devolve os volumes antigos. Veja docs/preset_level.md.
- O painel do Reamp mostra a loudness do preset (LUFS de curto prazo) e o pico enquanto toca.
- O fwports (experimental) como app próprio, sem precisar de Python, em cada versão
  (`fwports-vX.Y.Z-windows.zip`, `fwports-vX.Y.Z-macos.zip`): ele transforma os efeitos do seu próprio arquivo de
  atualização da GP-200 (V1.8.2) ou da Matribox II / QME-100 (V1.3.0) em módulos para a pedaleira, cada um conferido
  bit a bit com o original, para instalar pela aba Efeitos do waveod Studio. Veja docs/fwports.md.
- A documentação nomeia cada tela, botão e mensagem pelo rótulo em inglês.
- Um manual do usuário (docs/manual): como tocar e editar na pedaleira, tela por tela, em inglês simples, com uma
  imagem de cada tela e uma tabela do que cada controle faz nela.
- Um site em inglês e português (`site/`, gerado por `tools/site.py`, publicado no GitHub Pages por
  `.github/workflows/pages.yml`): o que o waveod faz, os arquivos da última versão, como instalar e como voltar, e as
  mudanças de cada versão. O histórico de versões ganhou esta tradução (`CHANGELOG.pt-BR.md`), e cada versão abre
  com um resumo de uma linha.
- Uma versão traz o arquivo de atualização, o waveod Studio e o fwports para Windows e macOS e as somas de
  verificação: não há mais `waveod-vX.Y.Z-stock.bin` (a aplicação sobre a biblioteca de efeitos original) nem `waveod-vX.Y.Z.elf`.
- Corrigido: um preset com um bloco cujo módulo de efeito foi desinstalado (mostrado como AUSENTE) recusava toda
  edição com "Sem memória para esse efeito", inclusive remover blocos, e avisava "Sem memória para toda a cadeia" a
  cada carga. Um bloco ausente agora só deixa o sinal passar, e só um bloco que a própria edição não consegue
  carregar desfaz essa edição; um bloco que já tinha falhado antes (um módulo que não carrega) não trava mais o
  resto do preset.
- Corrigido: segurar MENU não fazia o seu papel onde apertá-lo abre outra tela. Na CADEIA ele abria o bloco em vez de
  removê-lo; numa linha `GLOBAL ·` das ligações de uma tecla ele copiava as ligações globais para o preset em vez de
  bloqueá-las. Nessas telas (CADEIA, as ligações de uma tecla, MODULADORES, o DE ONDE de um parâmetro, PARA ONDE) o
  MENU agora age ao ser solto, e segurá-lo faz o papel de segurar.
- Corrigido: deslizar na vertical sobre o nome do preset na tela inicial (banco acima / abaixo) não fazia nada.
- Corrigido: o footswitch que fecha o afinador também fazia o seu próprio papel ao ser solto (no modo PRESET ele
  carregava o seu preset). Um footswitch pisado numa tela que usa os footswitches (afinador, looper, salvar, lista
  de presets) não age mais ao ser solto ou segurado na tela de baixo.
- Corrigido: no looper, C + D com o C um pouco antes também desfazia o último overdub. O C agora desfaz ao ser solto.
- Corrigido: GLOBAL no teste de latência abria uma segunda tela GLOBAL em vez de voltar.
- Corrigido: uma linha fina atravessando as barras MIDI e KNOBS de CONTROLES, a terceira linha do card EXP 1
  cortada, CALCANHAR / PONTA cortados na calibração do pedal, e a forma de onda do loop apagado ficando no looper.

## v0.2.2

Pacotes de presets, um looper com sincronia de tempo, meia velocidade e reverso, blocos favoritos, arrastar para
inserir na cadeia, um novo motor de pitch polifônico com cinco blocos, um afinador que lê as seis cordas e um
segundo microfone virtual.

- waveod Studio: **pacotes de presets** (`.wvpack`). Exportar salva um preset junto com as capturas NAM / Clone, os
  IRs de usuário (inclusive os do MIC B) e os módulos de efeito que ele usa; Importar mostra para onde cada um vai
  nesta pedaleira (onde a mesma captura ou o mesmo IR já está, senão um slot livre, senão o slot que você escolher)
  e ajusta o preset para combinar. Nada é substituído a menos que você escolha o slot, e um módulo só é instalado
  quando você o marca. Também na linha de comando (`pack-export`, `pack-import`). Veja docs/preset_pack.md.
- Looper: sincronia de tempo, meia velocidade e reverso. Com SYNC (segure D), o loop fecha no número inteiro de
  tempos mais próximo, com precisão de amostra, e fica junto com a bateria eletrônica de vez; com a bateria tocando,
  a gravação e a reprodução começam no tempo dela, e uma pisada um pouco atrasada ainda conta a partir dele. BANK -
  toca o loop de trás para frente, BANK + em meia velocidade (uma oitava abaixo), overdubs incluídos; num loop
  sincronizado eles mudam no próximo tempo. Também pelos chips da tela de toque e pelos MIDI CC 75-77.
- CADEIA: um bloco arrastado para o espaço entre dois slots é inserido ali, e os blocos depois dele andam um slot na
  sua faixa (em série, em paralelo e em dual L/R; a grade mostra o resultado antes de você soltar). Soltar sobre um
  bloco continua trocando os dois de lugar. A grade do waveod Studio faz o mesmo.
- Favoritos: salve um bloco com um nome (★ no EDIT) e coloque-o em qualquer preset a partir de ★ FAVORITOS, a
  primeira categoria da tela de modelos; renomeie, atualize, apague e marque um como o padrão do seu modelo, para
  que escolher esse modelo comece dos seus valores. Até 128, prontos para blocos de até 32 knobs. O waveod Studio os
  lista no seu navegador (★), salva um bloco pela estrela dele, solta um favorito na grade e exporta / importa
  favoritos como arquivos .wvfav para compartilhar.
- Pitch Pedal (FX): um pitch shifter para pedal de expressão, de Heel a Toe em qualquer ponto entre duas oitavas
  abaixo e duas acima, com Rise / Fall, Mix e Level. Ele segue notas soltas e power chords com uma voz limpa.
- Poly Shift (FX): o mesmo pedal para acordes, num motor novo (quadros curtos de FFT em cinco resoluções, cada
  parcial movido inteiro), com um Response que equilibra o atraso das notas graves com a separação de notas graves
  próximas.
- Poly Octave (FX): duas oitavas abaixo e duas acima, cada uma com o seu próprio nível, acordes incluídos.
- Poly Harmony (FX): duas vozes em intervalos fixos (até duas oitavas para cima ou para baixo, ajuste fino, nível,
  pan) que seguem acordes, em estéreo, com correção de formantes opcional.
- Scale Harmony (FX): duas vozes numa tonalidade e escala (nove escalas, até uma oitava para cima ou para baixo em
  graus da escala) para linhas de notas soltas.
- Poly Organ (FX): um órgão de nove drawbars tocado pela guitarra, acordes incluídos, com Tone, Attack, Release e um
  Sustain que segura as notas. Drawbars recolhidos não gastam CPU.
- Poly Synth (FX): um synth polifônico tocado pela guitarra. Ele encontra as notas tocadas e dá a cada uma a sua
  própria voz, até seis: quatro ondas (Saw, Square, Pulse, Soft), um segundo oscilador desafinado, um sub e um
  filtro ressonante com o seu próprio envelope, disparado a cada palhetada. Um Gate impede que dedos deslizando e a
  palheta encostando nas cordas comecem notas.
- Afinador: toque as cordas soltas juntas e ele mostra as seis de uma vez, cada uma com os seus cents; toque uma só
  e a nota volta com o seu ponteiro ou strobe.
- fwports (experimental, `fwports/`, docs/fwports.md): uma ferramenta separada que lê a sua própria cópia de um
  arquivo de atualização da GP-200 (V1.8.2) ou da Matribox II / QME-100 (V1.3.0) e converte os 48 efeitos que faltam
  na QME-200 em blocos do waveod, cada um conferido bit a bit com o original, para instalar pela aba Efeitos do
  Studio. Nada desses firmwares está no repositório.
- Os movimentos do microfone virtual soam tão grandes quanto em capturas reais: as curvas são mais finas (1/6 de
  oitava, com a quebra em 1.1 kHz rumo à borda do cone e o vale de um microfone distante onde eles realmente ficam)
  e tiradas dos microfones no eixo, e parte do detalhe fino do próprio IR se perde à medida que o microfone sai do
  lugar onde foi capturado. Mover o microfone muda a resposta de duas a quatro vezes mais do que antes, mais perto
  de toda captura real do que antes. A tela MIC e o Studio desenham as curvas na nova resolução.
- waveod Studio: **Reamp**, um arquivo de áudio (WAV, MP3, FLAC, OGG, M4A) em loop na cadeia da pedaleira por USB,
  para testar timbres sem tocar: o botão da barra de status o abre em qualquer tela; arraste sobre a onda para
  repetir um trecho, ajuste o nível, veja o que chega à cadeia. O último arquivo fica carregado. Windows e macOS
  (sem driver).
- A reprodução USB 3 (re-amping) roda em ganho unitário: o volume e o mudo do computador para a pedaleira agora
  valem só para as reproduções 1 / 2, então uma pedaleira com o volume baixo no computador continua fazendo re-amp
  no nível de quem envia.
- Dois microfones num Cab / User IR: o MIC B na mesma cab ou em outra (qualquer cab de fábrica ou IR de usuário),
  com posição, distância, ângulo e tipo próprios, a mistura A/B, o atraso do B (0 a 1 ms: o filtro pente de dois
  microfones a distâncias diferentes) e a fase. Os dois são mixados num IR só, então o bloco gasta a mesma CPU que
  com um microfone (4.8 %). O MIC B fica desligado nos presets antigos, que soam como antes.
- Tipos de microfone: 421 Dynamic, 121 Ribbon, 160 Ribbon e 414 Cond, além do 57.
- A tela MIC ajusta qualquer um dos dois microfones (os botões A / B à esquerda, ou apertando MENU), com o outro
  desenhado ao lado; o painel Microfone do Studio faz o mesmo, com a cab do MIC B, a mistura, o atraso e a fase.
- Na tela MIC um microfone só se move quando é tocado, então um toque que erra um botão não o move mais; ele segue o
  dedo ao redor do cone, continua além do eixo na vista lateral em vez de voltar, e a parte de trás do corpo dele
  ajusta o ângulo. O painel Microfone do Studio cabe em telas mais baixas.

## v0.2.1

Pedais de expressão que respondem em até 20 ms, e footswitches com duas funções.

- Os pedais de expressão respondem na hora: um parâmetro ligado a um pedal o acompanha em cerca de 20 ms (eram de
  100 a 170 ms, e até meio segundo para assentar), e um pedal parado não o faz mais tremer. Um pedal calibrado
  alcança exatamente as duas pontas das suas ligações (os primeiros e os últimos 2 % do curso são o calcanhar e o
  bico).
- Os Wahs (Voks, Cry, Bass, Rack) e o Volume seguem os seus knobs em toda a faixa em 20 ms: o deslize do original
  levava 227 ms (os Wahs) e 113 ms (o Volume), mais lento que um pedal balançado. O resto desses blocos continua
  igual ao original bit a bit.
- Protocolo 15: a resposta dos controles traz os potenciômetros como a pedaleira os lê (MASTER, EXP 1, EXP 2).
- Modos de footswitch: cada footswitch é LIVRE (as suas ligações como antes) ou ALTERNADO (duas funções: segure-o
  por 2 s para alternar, por exemplo TAP na segunda função do D), por modo de footswitch, na tabela global ou num
  preset. Uma tecla ALTERNADO só tem ligações de pisada (as de pisada longa e as momentâneas ficam guardadas para o
  LIVRE), e a função que ela está tocando se mantém de um preset para outro. A linha MODO na tela de ligações da
  tecla, o campo Modo no Studio.
- Um footswitch age no momento em que é pisado quando segurá-lo não pode dar em nada (LIVRE, sem pisada longa, fora
  de qualquer par com ligações), e 180 ms depois quando está num par; antes, toda pisada esperava o footswitch ser
  solto.

## v0.2.0

Um synth de guitarra, 20 slots NAM / Clone em vez de 10, e todos os controles numa tela só.

- Synth (FX › Synth): a guitarra como um sintetizador monofônico, a partir da altura e do envelope das notas: doze
  formas de onda, um segundo oscilador, um filtro ressonante com o seu envelope, glide, e as notas seguidas ou
  sustentadas.
- 20 slots de captura NAM / Clone em vez de 10. Os dez do original ficam intactos; os novos ficam na mesma área do
  Clone, onde o firmware original não olha. A tela NAM do Studio mostra os vinte.
- CONTROLES tem uma vista em lista: todas as teclas (footswitches, pares, a tecla do preset ativo, pedais,
  moduladores, os MIDI CCs com ligações, os knobs rápidos) numa tela só, com as suas primeiras ligações; o botão no
  canto superior direito, ou CTRL segurado, alterna entre os cards e a lista, e a pedaleira lembra a escolha.
- Uma ligação global pode ser removida: NENHUMA (REMOVER) no topo de PARA ONDE, ou MENU segurado na tela de
  ligações. Na tabela global ela sai de todos os modos em que estava.
- waveod Studio: uma barra de status com a pedaleira, o firmware dela e o protocolo; o idioma como um código curto
  no canto superior direito; botões de liga/desliga e de remover num bloco da grade sob o ponteiro; os nomes de IRs
  e capturas no navegador acompanham na hora uma gravação ou uma renomeação.
- O áudio USB recusa uma taxa de amostragem que a pedaleira não usa, em vez de transmitir na taxa errada.
- Protocolo 15 do editor: os controles da pedaleira comandados por USB (botões, encoders, toque, pedais) e a tela
  dela lida de volta. O simulador carrega a flash de uma pedaleira, toca um WAV na entrada e grava a tela e as
  saídas.

## v0.1.2

A pedaleira e o waveod Studio em cinco idiomas.

- A pedaleira e o waveod Studio em cinco idiomas: inglês (o padrão), português, espanhol, alemão e italiano. O
  idioma da pedaleira fica em GLOBAL › TELA › IDIOMA (e na aba Global do Studio); o Studio segue o idioma do
  computador, ou o escolhido na sua barra superior. Os nomes de efeitos, parâmetros e opções ficam como estão.
- As traduções ficam em arquivos JSON simples (`i18n/<language>/`); adicionar um idioma é adicionar os arquivos dele
  (docs/i18n.md).
- Os knobs e as barras MIDI da tela de controles ficam numa linha só, terminando em "…" quando o texto é maior.

## v0.1.1

Os efeitos próprios do waveod em toda atualização, os moduladores na tela da pedaleira, e o waveod Studio para
macOS.

- O arquivo de atualização traz os efeitos próprios do waveod: os drives de circuito (Dark Muff, Dark Muff Lite,
  Green Drive, Rodent Dist, Round Fuzz, Treble Boost), as modulações (Chorus, Flanger, Phaser, Rotary, Vibe,
  Tremolo), o Delay e o Reverb, Plate e Spring ficam na biblioteca de efeitos depois de uma atualização, sem
  precisar instalá-los pela aba Efeitos. Uma cópia instalada ali antes não aparece duas vezes.
- Moduladores na pedaleira: uma segunda página de CONTROLES com um card por modulador (MOD 1-4) e um pequeno desenho
  ao vivo de cada um, que abre a nova tela MODULADORES: o desenho do modulador enquanto ele toca (a forma do LFO, os
  passos da sequência, o envelope), os seus ajustes e os parâmetros que ele move. Antes eles só eram acessíveis pela
  TECLA da tela de ligações.
- waveod Studio: os moduladores desenhados como a pedaleira os toca (as formas do LFO, as aleatórias com os valores
  que a pedaleira assume; o envelope sobre duas notas tocadas; os passos da sequência arrastados nas suas barras),
  com os ajustes em knobs.
- waveod Studio para macOS (Apple silicon), com o MIDI da pedaleira no CoreMIDI.

## v0.1.0

A primeira versão pública.

- Um firmware próprio para a Sonicake Matribox II Pro (QME-200): interface, host de efeitos, áudio, áudio USB e
  MIDI, o protocolo do editor, os formatos de flash originais (presets, ajustes globais, IRs, capturas Clone).
- Todos os efeitos de fábrica portados para C legível, bit a bit, e otimizados (cerca de 30% menos ciclos de CPU).
- Blocos próprios do waveod: motor NAM para os slots do Clone (44.1 e 48 kHz), motor de Cab / IR com microfone
  virtual, drives em nível de circuito, motores leves de modulação, delay e reverb, FX loop, gate e compressor com
  sidechain, utilitário estéreo.
- Roteamento em série, paralelo e dual L/R numa grade de 2 x 6; quatro cenas e quatro moduladores por preset; uma
  tabela de controles para footswitches, pedais de expressão e MIDI.
- Afinador, looper, bateria eletrônica com ritmos do usuário a partir de arquivos MIDI, EQ global, analisador de
  espectro, spillover, medidor de latência, temperatura da CPU.
- Proteção contra travamentos; o bootloader protegido contra gravação no chip de flash a cada inicialização.
- waveod Studio: editor de grade, presets e backups, biblioteca de efeitos, conversão NAM e slots de captura, IRs,
  ritmos, ajustes globais, perfil de CPU e bench de blocos, atualizações de firmware.
- Um SDK para blocos de efeito (`src/sdk/wvfx.h`), instalados sem atualizar o firmware.
- Versões geradas pelo GitHub Actions a partir da tag: os arquivos de atualização e o waveod Studio para Windows
  (sem precisar de Python) anexados à release.
