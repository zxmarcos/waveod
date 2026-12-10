# Histórico de versões

As versões do waveod (versionamento semântico). A versão em inglês, CHANGELOG.md, é a original.

## Não lançado

- Loop USB: o computador como loop de efeitos, para um plugin do programa de gravação ficar em qualquer ponto da
  cadeia. Settings › USB audio › Channels tem uma terceira opção, `8 in · 6 out`: os canais de `6 in · 4 out`
  mais a gravação 7 / 8 (o envio) e a reprodução 5 / 6 (o retorno). Três blocos novos, nos menus LOOP, SND e RTN:
  `USB Loop`, `USB SND` e `USB RTN`, com os knobs dos blocos do FX LOOP, em estéreo e com `Mix` 100 (em série) de
  fábrica, porque a ida e volta pelo computador leva alguns milissegundos. Sem o retorno (o computador não tocando
  para a pedaleira, ou outra opção de canais), eles deixam o sinal passar em vez de silenciá-lo. O waveod Studio
  oferece `8 In / 6 Out` com uma pedaleira cujo waveod já tem isso.
- Presets podem ser apagados, na pedaleira e no waveod Studio; a posição fica livre, mostrada como `(empty)`, e os
  outros presets continuam onde estão. Na pedaleira, abra a lista de presets e segure um preset (ou aperte CTRL no
  que está com o anel branco): uma pergunta mostra o número e o nome dele, e MENU ou Delete apaga, EXIT ou Cancel
  mantém. No waveod Studio, escolha um preset em Presets e clique em Delete (ou aperte a tecla Delete); ele faz a
  mesma pergunta, e Undo devolve o preset enquanto a posição dele continua vazia. Os dois avisam quando é o preset
  que está tocando com alterações não salvas, que vão junto; a pedaleira então toca um preset vazio nessa posição.
  Um preset de fábrica, ou um salvo com o firmware original, é apagado só do waveod: o firmware original guarda a
  própria cópia. O Studio mostra Delete com uma pedaleira cujo waveod já tem isso (protocolo 22).
- Auto cab: escolher um amplificador também põe o gabinete que combina com ele (o firmware original da pedaleira
  tem isso como Auto CAB Match). Todo bloco Cabinet por onde o som do amplificador passa, até o próximo
  amplificador ou Clone, muda para o gabinete desse amplificador; com duas pistas, um gabinete na outra pista fica,
  e também um depois do merge quando cada pista tem o seu amplificador. Só o gabinete muda: o volume, os cortes e os
  microfones do bloco ficam como estavam. Os blocos IR nunca mudam, nenhum bloco é adicionado, e um gabinete que
  você mesmo escolhe fica até você escolher um amplificador de novo. Vem ligado de fábrica (o ajuste é o do próprio
  firmware original, então uma pedaleira que o tinha desligado lá continua desligada), o que quer dizer que
  experimentar um amplificador depois do outro na lista de modelos agora muda o gabinete a cada vez. Settings ›
  Presets › Auto cab desliga; o waveod Studio tem o ajuste em Global › Presets, como Auto cab, quando o pedal o
  informa. Amplificadores instalados pelo waveod Studio e capturas Clone não têm gabinete próprio e não mudam nenhum.
- Um footswitch cuja ação própria num preset troca de preset (uma função de preset ou de banco) podia saltar duas
  vezes: o preset de destino executava a ação dele para o mesmo footswitch no mesmo pisão. Agora salta uma vez só,
  também quando a função está em `Right away` e quando é um control change MIDI que faz a troca. Uma ação de todos os
  presets continua como antes: o que vem depois da função de preset no mesmo footswitch (uma cena, por exemplo)
  ainda é executado, no preset recém-carregado.
- A visualização das seis cordas do afinador pode ser desligada: Settings › Tuner › Six-string view (On de fábrica)
  em Off deixa as seis cordas de fora, e o afinador sempre lê uma nota só, mesmo com várias cordas soando. O waveod
  Studio tem o ajuste em Global › Tuner, como Six-string view, quando o pedal o informa. O grupo Tuner agora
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
- No modo SCENES, BANK − e BANK + agora trocam de banco como nos outros modos: com GLOBAL › PRESETS › BANK
  SELECT em WAIT (o ajuste de fábrica) eles abrem a tela BANK; em INSTANT carregam o banco seguinte na hora. Antes
  eles passavam para o preset anterior ou o próximo. Os dois cartões de cima da tela SCENES mostram o que as teclas
  fazem. Uma tabela global de controles salva antes também muda, a não ser que você tenha posto outra coisa
  nessas teclas.
- Corrigido: depois de um DSP OVERLOAD, o footswitch da cena que estava tocando (em geral o A, cena 1) chamava
  essa cena com todos os blocos desligados, enquanto as outras cenas ainda traziam o som de volta. Agora a
  sobrecarga desliga os blocos sem mexer nas cenas: o footswitch de qualquer cena, o da ativa também, liga os
  blocos dela de novo. O aviso também acende a tela que o SCREEN TIMEOUT tinha apagado.
- Corrigido: um gatilho de ADSR aprendido num footswitch (MODULATORS › + TRIGGER) tomava o lugar do que a tecla
  fazia pelos controles globais: no modo SCENES, a tecla com gatilho parava de chamar a cena dela. Agora o gatilho
  se junta a esses links. Num preset salvo com um gatilho assim, acrescente a cena de volta na tela CONTROLS da
  tecla.
- Um footswitch em ALTERNATE não passa mais para uma função sem links. Antes ele ia para a função vazia depois de
  dois segundos e não fazia nada até ser segurado de novo; agora segurá-lo vale como uma pisada normal.
- Corrigido: uma cor de footswitch definida só para o modo SCENES não era salva com o preset.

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
