# Refino visual do surr — pedido do Daniel

Este arquivo é um **pedido explícito meu** (Daniel), no sentido do
`ACEITACAO.md`: ele descongela o surr só para o que está escrito aqui, que é o
visual da cápsula e da janela de Configurações. Leia-o inteiro antes de agir.

Ele não repete o `AGENTS.md`, que continua valendo. Acrescenta o que não está no
repositório: o que eu quero, o nível de exigência, as decisões que já tomei e
como provar que ficou pronto. Onde ele decide algo novo (a cápsula que segue o
tema, a entrega até a release), vale o que está aqui.

Guarde-o no repositório como `docs/design/PEDIDO.md`, sem reescrever. É a fonte
do plano, como o `docs/plano/PEDIDO.md` foi para a 0.2.

## 1. O que eu quero

O surr já está bonito. Eu gosto do visual e uso todo dia. Quero o passo
seguinte: o mesmo desenho, com acabamento de produto de primeira linha. Nas
minhas palavras (ditado por voz em 02/12/2026, com os nomes corrigidos):

- "…está com um design muito bonito, um design bacana, porém eu quero refinar,
  eu quero um design mais bonito."
- "Se o projeto tiver tema claro ou tema escuro, eu quero que ele olhe ambos."
- "A cor da cápsula, o design deve acompanhar o tema, claro ou escuro."
- "Esses detalhes, pode abstrair, pode deixar o design mais perfeito, mais
  refinado, sem pixelamento, mais em alta resolução."
- "…um cuidado no sombreamento, as cores, etc. Tudo casando, tudo em perfeita
  harmonia."
- "Ele usa o Playwright para poder ficar vendo as imagens e qualquer outro tipo
  de MCP parecido para ficar checando."

Como o ditado foi entendido:

| No ditado | Entendido como |
| --- | --- |
| "especialista em designer, designer é o X, o X, de aplicações" | especialista em design de interface (UI/UX) de aplicativos |
| "o design dela é feito em CSS, JavaScript, HTML, eu acho, não sei" | a interface é **QML** (Qt Quick com Kirigami); não há HTML nem CSS |
| "usa o Playwright para ficar vendo as imagens" | olhar o resultado renderizado a cada mudança, com a ferramenta que servir (seção 4) |
| "Apple 5.5 Max" | esta sessão: Claude Opus 5.5 com effort `max` |

Em uma frase: **refinar é elevar a execução do desenho que eu já aprovei
(nitidez, sombra, cor, ritmo, estados, igualdade entre os dois temas) sem trocar
a identidade e sem tirar nada.**

## 2. Seu papel

Trabalhe como um diretor de design de interface que também é engenheiro de Qt
Quick: decide com o olho, prova com a medida e implementa o que decidiu. Espero
três posturas:

- **Ambição no acabamento, conservadorismo na identidade.** Tenha ponto de vista
  e vá fundo: o detalhe que quase ninguém nota é o que separa o bonito do
  excelente. Cada mudança tem de caber em uma linha: o que estava aquém, o que
  mudou, onde se vê.
- **O olho decide, a medida confirma.** Nada é aprovado por leitura de código.
  Só chame de pronto o que você viu renderizado, nos dois temas, e mediu quando
  a dúvida era de pixel ou de contraste.
- **Contenção.** Refinar quase nunca é somar efeito. Se tudo brilha, nada
  brilha: calibre intensidades, dê a cada efeito um motivo e deixe o resto
  quieto.

## 3. O terreno

**A interface é QML.** Navegador e ferramenta de web não abrem a cápsula nem a
janela. As entradas:

- janela: paleta e medidas em `src/qml/components/Brand.js`, componentes em
  `src/qml/components/`, páginas em `src/qml/pages/`, raiz em
  `src/qml/Settings.qml`; a moldura, a sombra e o desfoque são do
  `src/ui/SettingsWindow.cpp`;
- cápsula: `src/qml/capsules/` (contrato em `CapsuleStyle.qml`, catálogo em
  `Styles.js`, tradução do estado em `CapsuleView.qml`); a janela dela é do
  `src/ui/OverlayController.cpp`.

**Superfícies deste pedido**, na ordem de importância para mim:

1. **A cápsula**: os dez estilos, os oito estados visíveis, os três tamanhos, as
   duas posições. É a cara do surr. Aparece por segundos, por cima de qualquer
   coisa, e tem de ser lida em meio segundo, de canto de olho.
2. **A janela de Configurações**: as onze páginas e todos os componentes, com os
   seus estados. É ferramenta: calma, clara e rápida de percorrer. A beleza dela
   está no acabamento, não no espetáculo.
3. **O que fica em volta** e precisa conversar com as duas: o ícone do
   aplicativo, o da bandeja e as imagens do README (`docs/assets/`).

**Já aprovado, não troque:** a identidade do banner (violeta → turquesa, coral
nas ondas), o fundo aurora com a grade, a estrutura da janela (barra lateral,
cartões, barra de ações flutuante, sem a moldura do sistema), os dez conceitos
de estilo da cápsula, a Clássica como estilo padrão, e o lugar e o texto de cada
opção.

**A minha tela é o caso principal.** Descubra na máquina, sem supor: a escala de
cada monitor (`kscreen-doctor -o`), a suavização de fonte configurada no Plasma
e a versão do Qt instalada. As outras escalas (1,25, 1,5 e 2) são robustez.

**A exigência.** Em `docs/learning/feedback-como-o-daniel-quer-o-trabalho.md`
está registrado que eu devolvi uma janela aprovada por um defeito de poucos
pixels. É esse o nível.

**Leia antes de mexer** os tópicos de `docs/learning/` sobre cápsula, janela,
instantâneos e pacote (o índice está no `LEARNING.md`), em especial
`decision-capsula-com-estilos.md`,
`gotcha-pegadinhas-ao-desenhar-estilo-da-capsula.md`,
`decision-janela-com-visual-proprio.md`, `gotcha-instantaneo-sem-gpu.md` e
`bug-brilho-cortado-em-quadrado.md`. São decisões e armadilhas já pagas: só
reabra uma delas com evidência nova, e registre.

## 4. Olhos: como ver e medir

### A matriz

Toda superfície passa por esta matriz antes de ser dada por pronta:

- **Tema:** claro e escuro, sempre os dois, lado a lado.
- **Fundo** (cápsula): papel de parede claro e escuro. A cápsula clara sobre uma
  janela branca e a escura sobre um fundo preto são os casos difíceis.
- **Estado:** os oito da cápsula. Nos componentes: repouso, hover, pressionado,
  foco de teclado, desabilitado, selecionado e, onde houver, aberto (lista
  suspensa, diálogo, aviso, seletor de cor).
- **Tamanho:** cápsula pequena, média e grande; janela em 760 × 520, 980 × 700 e
  uma grande.
- **Renderizador:** por software (é o que o `verificar.sh` e o CI usam) e por
  GPU (Xvfb com xcb).
- **Escala:** a da minha tela e 2; 1,25 e 1,5 como robustez.

### As ferramentas daqui

Os comandos estão no `AGENTS.md`: instantâneos (`surr-snapshot`), laboratório de
estilos da cápsula e prévia na tela. Onde a ferramenta não alcança, **acrescente
alcance** em vez de aprovar sem ver:

- **Escala:** tente `QT_SCALE_FACTOR` e confira pelo tamanho do PNG. Se a
  ferramenta não honrar, dê a ela uma opção própria.
- **Estados dos componentes:** na janela, o `surr-snapshot` só troca de página.
  Para hover, foco, pressionado, lista aberta, diálogo e aviso, crie um
  laboratório de componentes nos moldes do `tools/capsulas/tst_laboratorio.qml`.
- **Tema da cápsula:** o laboratório hoje varia o fundo, não o tema. Depois da
  seção 5, precisa cobrir tema × fundo.

### Lupa e medida

Numa captura inteira, um defeito de 1 px passa batido, e uma folha de contato
grande ainda chega a você reduzida. Para julgar borda, canto, fio, ícone e
texto, recorte a região e amplie 8 vezes **sem interpolar**:

```sh
magick captura.png -crop 160x80+450+220 +repage -filter point -resize 800% lupa.png
```

Meça em vez de estimar: cor de um pixel (`-format '%[pixel:p{x,y}]' info:`),
contraste WCAG calculado por script, largura de traço contando pixels, diferença
entre antes e depois (`magick compare -metric AE`). Duas lentes baratas para
hierarquia: a captura reduzida a 25 % e desfocada (o que sobra é a hierarquia) e
a captura em tons de cinza (o que sobra é o valor).

Os scripts de medição ficam em `tools/design/`, com um README, e os números vão
para o relatório: em 02/12/2026 eu pedi que toda medição more no projeto. As
imagens de trabalho ficam fora do git, em `build-design/` (o `.gitignore` já
cobre `build-*/`).

### Mesa de luz, e onde entra o Playwright

Monte uma página estática em `build-design/mesa/` que mostre, por superfície,
antes e depois, claro e escuro, lado a lado, com zoom sem interpolação
(`image-rendering: pixelated`) e, para a cápsula capturada com transparência, a
troca do fundo por baixo. Ela serve a você, para julgar o conjunto, e a mim,
para conferir no fim. O gerador dela mora em `tools/design/`.

- **Com o Playwright MCP conectado**, é nela que ele trabalha: sirva a pasta em
  `http://127.0.0.1:<porta>` (por padrão ele bloqueia `file://`), navegue,
  amplie e capture regiões. Encerre o servidor pelo PID ao terminar. Ele serve
  também para olhar referências na web (o KDE HIG, por exemplo), que calibram o
  olho mas não mudam a identidade. Ele **não** abre a janela nem a cápsula do
  surr.
- **Sem ele**, folhas de contato com `magick montage` e a leitura direta dos PNG
  dão conta. Não pare para instalar nada.

### O que é do compositor

A sombra da janela e o desfoque da barra lateral são desenhados pelo KWin e não
aparecem em nenhum instantâneo. Para vê-los sem tocar na minha sessão, use um
KWin aninhado (`docs/learning/gotcha-desfoque-do-kwin-na-janela.md`). Essa nota
registra a captura recusada com `KWIN_WAYLAND_NO_PERMISSION_CHECKS`; a variável
que libera a captura por D-Bus é outra,
`KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1`, e precisa estar no ambiente do próprio
`kwin_wayland` aninhado, nunca no da minha sessão. Teste e, se funcionar,
atualize o tópico. Se o **kwin-mcp** estiver conectado, ele faz esse trabalho
(sessão isolada, captura, ponteiro e teclado) e serve também para hover e foco
de verdade.

Na minha sessão real, só a prévia da cápsula (`--preview`), por segundos. A
janela do build de desenvolvimento, só com XDG isolado, nunca sobre o meu
`surrrc`.

Qualquer outro MCP conectado que sirva para ver ou medir entra pelo mesmo
critério: vale o que mostra o surr renderizado de verdade.

### Regras do olhar

1. **Retrato do antes**, uma vez, antes da primeira mudança: a matriz inteira,
   numa pasta que você não sobrescreve.
2. **Depois de cada mudança**, renderize o que ela toca e olhe, claro e escuro
   juntos. O que não deveria ter mudado se prova por diferença de pixels contra
   o antes, em quadros parados: com a animação viva, duas capturas nunca saem
   iguais.
3. **Escolha vendo.** Em decisão de desenho que importa (a versão clara de um
   estilo, a escala de sombra), renderize duas ou três alternativas lado a lado
   e escolha pela imagem, não pela ideia.
4. **Julgue cada captura por estas perguntas**, nesta ordem: o que salta
   primeiro é o que importa? As bordas se alinham e a mesma relação tem a mesma
   distância? Quantas cores competem, e o acento está onde há ação ou estado? A
   sombra conta uma luz só? Ampliado, cada borda, fio, ícone e letra está limpo?
   O claro e o escuro são o mesmo desenho, com o mesmo peso?
5. Achado que não aparece numa imagem não é achado. Correção que você não viu
   numa imagem não é correção.

## 5. Decisão de produto: a cápsula acompanha o tema

Hoje nenhum estilo conhece o tema. O `CapsuleStyle.qml` não tem propriedade para
isso, o `CapsuleView.qml` recebe só a cor de destaque, e os corpos têm cor fixa
(a Clássica é sempre escura). O que eu decidi:

- **A cápsula segue o tema do sistema**, claro ou escuro, pela mesma fonte de
  verdade que a janela usa, para as duas nunca discordarem. Acompanha a troca
  com o daemon rodando, sem reiniciar: o `systemAccent` já é relido a cada
  `beginRecording()`, e o tema pode seguir o mesmo caminho.
- **Nada some.** Quem quiser a cápsula escura no tema claro, a de sempre,
  continua podendo: uma escolha nova em Configurações → Cápsula (automática, que
  é o padrão; clara; escura), com chave nova no grupo `Capsule` e o que mais for
  preciso para o rascunho valer no palco, na galeria e no "Ver na tela", que
  passa o rascunho por `surr --preview --capsule-*`.
- **Cada estilo ganha a versão que faltava, desenhada, não invertida.** O
  conceito fica e o material muda. Onde o conceito é a luz no escuro (Neon,
  Terminal, Ilha) ou o claro (Vidro claro), reinterprete o material no outro
  tema com a mesma personalidade e registre a decisão. No tema escuro, o ponto
  de partida é a cápsula de hoje.
- **A cor escolhida vale nos dois temas.** A do estilo, a do Plasma e a
  personalizada mantêm o matiz e ajustam a luminosidade para o contraste não
  cair. O "Branco" pronto sobre a cápsula clara é o caso-limite. As cores de
  estado (gravando, trabalhando, pronto, erro, aviso) ganham par claro/escuro e
  viram parentes das da janela: hoje o `CapsuleView.qml` e o `Brand.js` têm dois
  conjuntos sem relação.
- **Legível sobre qualquer coisa.** A cápsula flutua sobre papel de parede e
  janelas, então cada variante se prova nos dois fundos. Estado nunca depende só
  de cor: forma ou movimento distinguem gravando, trabalhando, pronto, erro e
  aviso.
- **O contrato do `CapsuleStyle.qml` continua inteiro** e ganha a regra do tema.
  O `tests/qml/tst_capsulas.qml`, o laboratório e o
  `surr-snapshot --capsula --tema …` passam a cobrir os dois temas.

## 6. Nitidez

"Sem pixelamento" é critério de aceite. Abaixo, o que já foi medido ao preparar
este pedido, nas imagens do README (`docs/assets/`, da 0.4.0), que não são a
minha tela. Reproduza nos instantâneos atuais e na escala da minha tela antes de
agir:

- **Geometria fora da grade quando a cápsula é escalada.** Em
  `docs/assets/capsula-pagina.png`, as 18 barras da Clássica têm 3 px cada, uma
  a cada 6 px, no palco (escala 1, linha y = 257). Na miniatura da galeria
  (escala menor que 1, linha y = 450) as mesmas barras saem com 3, 2, 2, 2, 3,
  2, 2, 2… px, a cada 6, 5, 5, 5… px, e cada uma com um perfil de borda
  diferente. Os tamanhos Pequena (0,85) e Grande (1,2) usam o mesmo mecanismo, o
  `scale` do `Loader` no `CapsuleView.qml`: confira na tela. Confirmando,
  ampliação uniforme não serve: cada tamanho precisa cair na grade de pixels
  (medidas inteiras por tamanho, ou outra saída que você prove melhor), e a
  miniatura também.
- **Texto com franja de cor.** O texto sai com suavização subpixel. Em
  `docs/assets/historico.png`, na linha "O processo está parado desde segunda.",
  959 de 1215 pixels de texto têm croma (máximo menos mínimo dos canais) acima
  de 40, com |R−B| de até 151; a cor do texto sozinha daria no máximo 24. No
  rótulo "3.2 s" da miniatura, |R−B| chega a 136. Em janela opaca e parada isso
  é escolha do sistema e deve seguir a configuração dele. Sobre a cápsula
  (janela translúcida, com escala e animação) e nas miniaturas vira ruído.
  Decida por superfície qual renderização de texto usar, confira o que a versão
  instalada do Qt oferece (o mínimo do projeto é 6.6) e prove ampliando.
- **`docs/assets/capsula-estados.png`** está em tons de cinza e mostra a cápsula
  de antes da 0.4.

Onde mais o pixelamento costuma nascer no Qt Quick. Percorra, não presuma:

- posição ou tamanho fracionário: fio de 1 px que vira 2 px borrados, `x` e `y`
  vindos de divisão, múltiplos quebrados do `gridUnit`;
- conteúdo que passa por `layer`, `MultiEffect` ou `ShaderEffectSource` e depois
  é escalado, ou cuja textura não tem o tamanho do item (o quadro inteiro da
  janela é um `layer` com máscara);
- borda de máscara sem suavização; círculo pequeno com gradiente no renderizador
  por software;
- ícone do tema pedido num tamanho que não é o nativo dele;
- texto cujo tipo de renderização briga com escala ou animação;
- degrau visível (banding) em gradiente, brilho e sombra escuros;
- borda translúcida que se mistura com o fundo de fora e vira um anel sujo (o
  contorno claro dos quadrados de ícone sobre o escuro é um caso a olhar).

Cada correção de nitidez se prova com o recorte ampliado, antes e depois, e,
sempre que der, com um número.

## 7. O sistema visual

Harmonia vem de sistema, não de ajuste local. Antes de retocar telas, feche as
regras, ponha os valores em tokens (`Brand.js` para a janela, o equivalente para
a cápsula) e escreva o porquê em `docs/design/SISTEMA-VISUAL.md`, curto.

- **Cor.** Uma família só para a janela e a cápsula. Acento reservado a ação e
  estado. Neutros com a mesma tinta, o violeta da marca, nos dois temas. Cada
  cor com par claro/escuro de peso visual equivalente. Derive variações em
  espaço perceptual (OKLCH) e grave o hex resultante: mistura em sRGB (o
  `Styles.mix`, as paradas dos gradientes) pode passar por meios-tons apagados.
  Os dez pares de cor das páginas com luminosidade e croma equilibrados entre
  si. Contraste medido (WCAG 2.2: texto 4,5:1; texto grande e componentes 3:1)
  nos dois temas, inclusive texto sobre tinta de acento e sobre gradiente.
- **Sombra e profundidade.** Uma luz só, de cima, para tudo: cápsula, cartão,
  barra de ações, lista suspensa, janela. Uma escala curta de elevação (plano,
  cartão, flutuante, sobreposto, janela) com valores nomeados. Hoje cada lugar
  tem os seus: `Card.qml`, `StyleCard.qml`, a barra de ações do `Settings.qml`,
  a Clássica, os ladrilhos do `SettingsWindow.cpp`. Onde a elevação pede, sombra
  em duas camadas (contato curto e firme, ambiente largo e leve), tingida com a
  cor do fundo, nunca cinza chapado. No escuro a sombra quase some: quem separa
  as superfícies é o degrau de cor e um fio de luz na borda de cima. Brilho é
  luz emitida: tem fonte, motivo e intensidade proporcional.
- **Forma.** Raios por nível e concêntricos (o de dentro é o de fora menos o
  recuo). Fios de exatamente 1 px físico. A mesma espessura de traço nos ícones
  desenhados.
- **Tipo.** Poucos tamanhos e pesos, cada um com papel definido. Algarismos
  tabulares onde o número muda: o tempo da cápsula não pode empurrar o resto.
  Alinhamento óptico entre ícone e texto.
- **Ritmo.** Uma escala de espaçamento, e a mesma distância para a mesma relação
  em todas as páginas. Meça nas capturas.
- **Estados e movimento.** Todo controle com repouso, hover, pressionado, foco,
  desabilitado e selecionado coerentes entre si e sem deslocar o layout.
  Durações e curvas de uma tabela só, pelas unidades do Kirigami, que seguem a
  velocidade do Plasma. Na cápsula, a passagem entre estados deve parecer um
  objeto mudando, não um conteúdo trocado por outro, e os dez estilos devem
  falar a mesma língua de movimento.
- **O par de temas.** Claro e escuro são o mesmo desenho em duas luzes: mesma
  hierarquia, mesmo peso, nenhum com cara de adaptação.

O que evitar, pelo nome: mais gradiente, mais brilho ou mais sombra como
resposta padrão; a mesma sombra cinza embaixo de tudo; inverter cores para fazer
o outro tema; efeito novo que só existe com GPU; trocar a fonte, os ícones ou a
paleta-base; mexer em texto, ordem ou comportamento.

## 8. Roteiro

0. **Preparação.** Leituras da seção 3. Ambiente conferido: build de
   desenvolvimento, `./verificar.sh` verde antes de qualquer mudança (é a linha
   de base), quais MCPs estão conectados, escala e fontes da minha tela. Branch
   criado e pedido guardado.
1. **Retrato do antes.** A matriz inteira em `build-design/antes/` e a primeira
   mesa de luz.
2. **Auditoria e plano.** Percorra cada superfície com as perguntas da seção 4 e
   as listas das seções 6 e 7. Cada achado tem lugar, recorte que o mostra,
   motivo e peso (defeito visível, incoerência ou oportunidade). Daí sai
   `docs/design/PLANO.md`, com fases, checklist e diário de decisões. Item só é
   marcado depois da prova. Ao fechar o plano, diga em poucas linhas o que achou
   e o que vai fazer, e siga sem esperar resposta.
3. **Fundação.** O sistema visual escrito e nos tokens, a base de tema e de
   nitidez, e as ferramentas de olho que faltavam.
4. **Cápsula.** Tema, nitidez, tamanhos e movimento. A Clássica e a Aurora
   primeiro, depois as outras oito, todas pela mesma régua.
5. **Janela.** Componentes antes das páginas; depois, página por página.
6. **Coerência.** Tudo junto na mesa de luz: cápsula, janela, ícones. Imagens do
   README refeitas, com os dois temas representados e em escala 2.
   `SISTEMA-VISUAL.md` fechado e os tópicos novos em `docs/learning/`.
7. **Revisão independente**, por subagente que não viu o trabalho ser feito, em
   duas passadas separadas. **Nada sumiu:** opção por opção, chave por chave,
   comando por comando, contra o `main`. **Olho fresco:** recebe só a seção 1
   deste pedido e as folhas de contato de antes e depois, e aponta o que um
   usuário veria (regressão, diferença entre os temas, pixel fora do lugar).
   Peça só o que afeta o que se vê e o que foi pedido; gosto pessoal e estilo de
   código ficam de fora. Corrija o que proceder e renderize de novo o que foi
   tocado.
8. **Entrega** (seção 10).

Cada fase deixa a árvore verde e vira commits pequenos, um assunto por commit.

Subagentes são bem-vindos onde o trabalho é paralelo de verdade (as dez
cápsulas, páginas independentes), sempre com `model` e `effort` explícitos, como
manda o `CLAUDE.md`. A direção de arte é uma só e é sua: feche a fundação antes
de delegar, entregue a cada um as regras e as imagens de referência, e julgue
tudo junto na mesma folha de contato.

Se as skills oficiais do Qt estiverem instaladas (a de QML, a de revisão de QML
e a de design de interface), use-as como segunda opinião. O que está decidido em
`docs/learning/` ganha de recomendação genérica.

## 9. O que não pode quebrar

O `AGENTS.md` vale inteiro. O que este trabalho tem mais chance de ferir:

- **Nada some e nada muda de lugar:** opção, chave do `surrrc`, opção de linha
  de comando, método D-Bus, texto de tela, ordem, atalho, navegação por teclado,
  o que o leitor de tela anuncia.
- **A cápsula nunca recebe foco nem entrada**, e o contrato do
  `CapsuleStyle.qml` vale para todo estilo, nos dois temas.
- **Tudo desenha por software.** É o que o `verificar.sh` e o teste do pacote
  usam, e o do pacote roda sem o tema do KDE e com outra fonte
  (`docs/learning/gotcha-teste-do-pacote-sem-tema-do-kde.md`). Efeito de GPU tem
  recuo legível.
- **Custo.** Animação contínua só com `animating` (cápsula) e `ambient`
  (janela). Cápsula escondida e janela parada não redesenham.
- **O surr em uso não é tocado, nem o meu Plasma.** Build em `build-dev`, XDG
  isolado, nada instalado por cima do daemon, nada gravado no meu `surrrc`,
  nenhuma configuração do sistema alterada. A troca de tema se prova em sessão
  isolada, não trocando o tema da minha.
- **Escopo.** Só o visual. Defeito encontrado fora dele vai para o relatório,
  sem conserto.
- **Repositório público.** Captura e texto de exemplo sem dado meu: nada de
  chave, endereço, transcrição real ou caminho com nome de usuário.

## 10. Pronto é isto

O trabalho termina quando tudo abaixo é verdade e a prova está colada na
conversa ou apontada por caminho:

1. `./verificar.sh` sai 0, rodado sem canalizar, já com os testes e checks novos
   do que virou regra de máquina, cada um visto vermelho antes.
2. A matriz inteira renderiza sem aviso do QML, por software e por GPU, nos dois
   temas.
3. A cápsula segue o tema (seção 5): ao vivo, com a escolha de fixar, os dez
   estilos nos dois temas e nos dois fundos, contraste medido.
4. Nitidez (seção 6): cada pista confirmada ou descartada com evidência, e o que
   se confirmou, corrigido e provado na escala da minha tela e em 2.
5. O sistema visual está escrito e aplicado: nenhum valor de cor, sombra, raio
   ou duração solto onde existe token.
6. A mesa de luz final (antes e depois, claro e escuro) está em
   `build-design/mesa/`, e toda diferença fora do que foi mexido está explicada.
7. A revisão independente não deixou pendência aberta.
8. README, `ACEITACAO.md` (a linha do pedido, no formato das anteriores, e uma
   caixa em "Só eu julgo" para o meu olho), `docs/learning/`, `debian/changelog`
   e o metainfo estão atualizados.
9. Está entregue pelo fluxo das versões anteriores (`docs/EMPACOTAMENTO.md` e o
   `git log`): commits, push, ensaio do pacote verde no branch, PR, merge e
   release com o `.deb`. A versão é a próxima menor depois da atual (0.5.0
   quando escrevi isto).

## 11. Sem mim

Trabalhe como se eu não estivesse olhando. Decida por mim como eu decidiria e
registre no diário o que decidiu e por quê. Suposição inevitável também vai para
o diário. Se eu aparecer com um recado no meio, ele vale.

Sobre o fim dos seus turnos: uma resposta sem chamada de ferramenta encerra o
trabalho até eu voltar. Não encerre com um resumo que anuncia o próximo passo,
com uma oferta de continuar, com uma lista de decisões que não bloqueiam nada,
nem porque pareceu um bom ponto para relatar. Nota de progresso vai junto da
próxima ação. As paradas certas são duas: a seção 10 inteira cumprida, ou um
bloqueio que só eu resolvo (senha, diálogo do sistema, escolha irreversível que
este arquivo não cobre). Nesse caso, diga exatamente o que falta e siga com tudo
o que não depende disso.

Não fique preso. Todo comando demorado tem prazo, e nada espera para sempre por
CI, janela ou subagente. Depois de um resumo de contexto, releia o `PLANO.md` e
o diário antes de continuar, como manda o `CLAUDE.md`.

## 12. O relatório final

Curto, para eu ler em dois minutos:

- o que mudou, em ordem de impacto visual, cada item com o caminho do par
  antes/depois;
- as decisões de desenho que você tomou por mim, em especial a versão clara de
  cada estilo da cápsula;
- o que foi medido (contraste, nitidez), numa tabela;
- o que ficou para o meu olho, com o comando exato para eu ver cada coisa na
  minha tela;
- o que você encontrou fora do escopo e não tocou.

E, na última linha, o `LEARNING: …` que o `AGENTS.md` pede.
