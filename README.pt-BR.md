<div align="center">

[English](README.md) · **Português (Brasil)**

<img src="docs/assets/banner.pt-BR.svg" alt="surr — segure, fale, solte. Ditado por voz para o KDE Plasma 6 no Wayland" width="100%">

<br>

[![KDE Plasma 6](https://img.shields.io/badge/KDE_Plasma-6-1d99f3?style=for-the-badge&logo=kde&logoColor=white)](https://kde.org/plasma-desktop/)
[![Wayland](https://img.shields.io/badge/Wayland-nativo-ffbc00?style=for-the-badge&logo=wayland&logoColor=black)](https://wayland.freedesktop.org/)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599c?style=for-the-badge&logo=cplusplus&logoColor=white)](https://en.cppreference.com/w/cpp/20)
[![Qt 6](https://img.shields.io/badge/Qt-6-41cd52?style=for-the-badge&logo=qt&logoColor=white)](https://www.qt.io/)
[![Licença GPL-3.0](https://img.shields.io/badge/licen%C3%A7a-GPL--3.0-7c5cff?style=for-the-badge)](LICENSE)

**Segure a tecla, fale, solte. O texto aparece onde o cursor já estava.**

Nativo em C++20 · Qt 6 · KDE Frameworks 6.<br>
Sem Electron, sem Python, sem `xdotool`, sem root.

[Instalar](#-instalação) · [Primeiro uso](#-primeiro-uso) · [Idiomas](#-idiomas) · [Serviços](#-serviços-de-transcrição) · [Modelos locais](#-modelos-locais) · [Histórico e privacidade](#-histórico-e-privacidade) · [Atualizações](#-atualizações) · [Arquivos](#-transcrever-arquivos) · [Pós-processamento](#-pós-processamento-por-llm) · [Como funciona](#%EF%B8%8F-como-funciona) · [Problemas comuns](#-problemas-comuns)

</div>

---

<div align="center">
<img src="docs/assets/flow.pt-BR.svg" alt="Segure Pause → fale → solte → transcreve no Whisper → cola no cursor" width="100%">
</div>

## ✨ Destaques

<table>
<tr>
<td width="50%" valign="top">

### 🎙️ Push-to-talk de verdade
Grava enquanto a tecla está **apertada** e para quando você **solta**. O
atalho é global: funciona em qualquer janela, sem trocar o foco.

### ⚡ Direto ao ponto
O áudio vai direto para o provedor de transcrição que você escolher, e o texto
volta e é colado inteiro de uma vez, não letra por letra. Ou nem sai da
máquina: com a modalidade **Local**, o modelo roda aqui mesmo.

### 🇧🇷 Acentos sem sofrimento
A colagem usa a área de transferência + `Ctrl+V`. Acentos, cedilha, teclas
mortas e layout ABNT2 funcionam de graça.

### 🌍 No seu idioma (novo na 0.10)
A interface vem em **inglês, português do Brasil e espanhol** e troca na hora,
sem reiniciar: janela, menu da bandeja, cápsula e notificações. **Sistema**
segue o idioma do Plasma, e uma instalação nova também dita no idioma da sua
área de trabalho. Veja [Idiomas](#-idiomas).

</td>
<td width="50%" valign="top">

### 🔐 Privado por padrão
Chaves de API no **KWallet**. O log nunca registra o texto ditado, o áudio nem
as chaves. Desde a 0.2, o **histórico** guarda cada ditado neste computador,
com a gravação (só para você, `0600`); dá para pausar, desligar ou apagar —
veja [Histórico e privacidade](#-histórico-e-privacidade).

### 🧩 Feito para o Wayland
Atalho, área de transferência e colagem passam pelos **portais XDG** e pela
**libei**, os caminhos oficiais do Plasma 6. Nada de hack de X11.

### 🛟 Nunca perde uma transcrição
Se a colagem falhar, o texto **continua na área de transferência**. O erro
aparece só na cápsula, nunca vira texto colado.

### 🔄 Atualiza sem risco (novo na 0.9)
Avisa quando sai versão nova e só atualiza se você pedir. Instala só o que a
chave do projeto assinou, confere se a versão nova funciona e, se algo der
errado, **volta sozinho para a anterior**. Veja [Atualizações](#-atualizações).

</td>
</tr>
<tr>
<td width="50%" valign="top">

### ☁️ O provedor que você quiser (novo na 0.8)
Groq, OpenAI, OpenRouter, Mistral, xAI, Together, DeepInfra, Deepgram,
ElevenLabs, o seu servidor Whisper ou qualquer servidor no padrão OpenAI. Você
escolhe o provedor, a chave e o modelo; a chave do pós-processamento do mesmo
provedor vale aqui também.

### 🖥️ Transcrição local (novo na 0.2)
Whisper Large v3 Turbo ou Parakeet rodando **neste computador**, na placa de
vídeo (Vulkan) ou no processador. Sem internet, sem cota. O modelo é baixado e
conferido (SHA-256) pela própria janela.

### 🔇 Silêncio não vira texto
Antes de transcrever, um detector de fala (Silero VAD) confere se houve fala.
Sem fala, nada é enviado: economiza cota e acaba com o "Obrigado por assistir"
que o Whisper inventa no silêncio.

### 📜 Histórico
Busca sem acento, favoritos, ouvir a gravação, copiar de novo, retranscrever
com outro serviço.

</td>
<td width="50%" valign="top">

### 📁 Arquivos
Transcreve áudio e vídeo (mp3, m4a, ogg, opus, flac, wav, mp4, mkv, webm) pela
janela ou por `surr --transcribe`, com saída em txt, md, srt ou vtt.

### 🔤 Palavras personalizadas
Siglas e nomes do seu dia a dia ("GETRAN", "Renach") escritos certo, mesmo
quando o modelo ouve "G-Tran".

### ✨ Pós-processamento (opcional)
Um LLM — local (Ollama, LM Studio, llama.cpp) ou na nuvem (Anthropic, OpenAI,
Groq, Gemini…) — arruma pontuação e tropeços antes de colar. Se falhar, cola o
original. Novo na 0.5: o [modelo local medido](#-qual-modelo-local-usar) —
gemma4:12b com placa de vídeo, nemotron-3.5-bolt só no processador. Novo na
0.6: um [modelo treinado para o surr](#-um-modelo-pequeno-treinado-para-o-surr),
instalado por um botão.

### 🎨 Cápsula do seu jeito (novo na 0.4)
Dez estilos — da Clássica de sempre ao Neon, ao Terminal e ao Espectro —, com
a sua cor (ou a de destaque do Plasma), três tamanhos e embaixo ou em cima.
Novo na 0.7: clara ou escura, acompanhando o tema do Plasma.

</td>
</tr>
</table>

## 🌍 Idiomas

São duas opções, para duas coisas diferentes: o idioma da **interface** e o
idioma em que você **dita**.

**Interface (novo na 0.10).** As janelas e as mensagens do surr vêm em três
idiomas: **English**, **Português (Brasil)** e **Español**. Escolha em
**Configurações → Aplicativo → Idioma da interface**: **Sistema** (o padrão;
segue o idioma do Plasma e usa o inglês se for outro), **English**,
**Português (Brasil)** ou **Español**. A troca vale na hora, sem reiniciar, na
janela de configurações, no menu da bandeja, na cápsula e nas notificações.

**Ditado.** Em **Configurações → Transcrição → Idioma da fala**, escolha
**Automático**, **Português**, **Inglês** ou **Espanhol**. Uma instalação nova
começa com o idioma da sua área de trabalho (se for português, inglês ou
espanhol; senão, **Automático**), e quem já tinha o surr continua ditando em
português, como sempre. **Automático** não manda o idioma, e o serviço ou o
modelo descobre sozinho. Para arquivos, o `surr --transcribe` aceita
`--language` com um código ISO-639-1.

O que funciona de fato depende do modelo: cada modelo local diz quantos
idiomas aceita (veja [Modelos locais](#-modelos-locais)), e o surr mostra um
erro se o modelo não transcreve o idioma escolhido. Os prompts do
pós-processamento são escritos em português e foram testados em ditado em
português; eles mandam o LLM manter o idioma da fala. Os números de precisão
deste README foram medidos em português do Brasil.

## 👀 Como ele aparece

Uma cápsula discreta surge na parte de baixo da tela, sem roubar o foco do
teclado:

<div align="center">
<img src="docs/assets/capsule-states.pt-BR.png" alt="Cápsula Clássica nos estados gravando, transcrevendo e pronto, no tema escuro (em cima) e no claro (embaixo)" width="100%">
<br>
<sub><b>Gravando</b> (nível do microfone ao vivo e o tempo) → <b>Transcrevendo</b> → <b>Pronto</b>, no tema escuro e no claro</sub>
</div>

<br>

Desde a 0.4, a cápsula é do seu jeito. Em **Configurações → Cápsula** você
escolhe entre dez estilos, a cor (a do estilo, a de destaque do Plasma, dez
prontas ou qualquer outra), o tamanho e a borda da tela. Desde a 0.7, ela
acompanha o tema claro ou escuro do Plasma, ou fica fixa num deles pela linha
**Tema**. A página mostra a
cápsula de verdade passando por todas as fases, com uma voz simulada, e o botão
**Ver na tela** a põe no lugar real por alguns segundos, antes de aplicar.

<div align="center">
<img src="docs/assets/capsules.pt-BR.png" alt="Os dez estilos da cápsula gravando, no tema escuro à esquerda e no claro à direita: Clássica, Aurora, Ilha, Onda, Orbe, Mínima, Neon, Vidro claro, Terminal e Espectro" width="720">
<br>
<sub>Os dez estilos, gravando, no tema escuro e no claro. Todos desenhados em QML puro (formas e gradientes), iguais com ou sem placa de vídeo.</sub>
</div>

<br>

<details>
<summary><b>🖼️ Ver a janela de configurações</b></summary>
<br>
<div align="center">
<img src="docs/assets/settings.pt-BR.png" alt="Janela de configurações do surr no tema escuro, na página Modelos locais" width="800">
<br><br>
<img src="docs/assets/capsule-page.pt-BR.png" alt="Página Cápsula no tema claro, com a prévia da cápsula sobre um papel de parede e a galeria de estilos" width="800">
<br><br>
<img src="docs/assets/history.pt-BR.png" alt="Página Histórico no tema escuro, com busca, filtros, favoritos e ações por ditado" width="800">
<br>
<sub>Imagens geradas por <code>tools/design/readme.sh</code>: o <code>surr-snapshot --samples --language pt_BR</code>, com dados inventados, num KWin aninhado na escala 2, com a sombra e o desfoque do KWin de verdade.</sub>
</div>
</details>

---

## 📦 Instalação

### Kubuntu 26.04 LTS · Intel ou AMD de 64 bits (amd64)

**[Baixar o surr 0.10.0 para Kubuntu (.deb)](https://github.com/DanielFreitasDev/surr/releases/download/v0.10.0/surr_0.10.0-1_amd64.deb)**

Abra um terminal na pasta em que salvou o arquivo e instale com o APT. Ele
busca as dependências e registra o Surr no menu de aplicativos do Plasma.

```bash
sudo apt install ./surr_0.10.0-1_amd64.deb
```

Abra **Surr** pelo menu de aplicativos na sessão **Plasma (Wayland)**. Ele
aparece na bandeja, perto do relógio. O motor local já vem no pacote. Para
ditar sem internet, baixe um modelo em **Configurações → Modelos locais**
e escolha **Local** em **Transcrição**. Para usar o surr no terminal,
consulte `man surr`.

Desde a 0.9, o Surr avisa quando sai versão nova e se atualiza sozinho
quando você pede (veja [Atualizações](#-atualizações)). **Quem está na 0.9 não
precisa baixar nada:** se instalou pelo `.deb`, o próprio Surr oferece a 0.10,
ou você clica em **Configurações → Aplicativo → Procurar agora**. Para atualizar
à mão, e da 0.8 ou anterior, baixe o novo `.deb`, saia do Surr pela bandeja, instale o
arquivo pelo APT e abra o aplicativo novamente. Para desinstalar, desmarque
**Iniciar com a sessão** se estiver ativo, saia pela bandeja e rode
`sudo apt remove surr`. O histórico, as gravações e as configurações ficam
na sua conta de usuário.

A release também oferece o código-fonte completo, a soma SHA-256 e as
instruções para conferir a origem do pacote. [Arquivos da versão 0.10.0](https://github.com/DanielFreitasDev/surr/releases/tag/v0.10.0)

<details>
<summary>Já uso o Surr compilado em <code>~/.local</code>. Como migrar?</summary>

1. Na bandeja, desmarque **Iniciar com a sessão** se estiver ativo e escolha
   **Sair**. O autostart guarda uma cópia do lançador com o caminho antigo.
2. Instale o `.deb` e renomeie os dois arquivos da instalação antiga
   `~/.local/bin/surr` e `~/.local/share/applications/br.com.cepify.Surr.desktop`,
   acrescentando `.anterior` ao fim de cada nome. Assim o terminal e o menu
   encontram a versão em `/usr/bin/surr`. Se usou outro prefixo, ajuste esses caminhos.
3. Abra `/usr/bin/surr` e volte a marcar **Iniciar com a sessão** se usava
   essa opção. O app-id continua o mesmo, assim como o acesso ao KWallet,
   ao histórico e aos modelos já baixados.

</details>

<details>
<summary>Compilar a partir do código-fonte</summary>

Testado no **Kubuntu 26.04**. Em outras distribuições com Plasma 6,
os nomes das dependências podem mudar.

#### 1. Dependências

```bash
sudo apt install -y \
  git ninja-build extra-cmake-modules \
  qt6-base-dev qt6-base-private-dev qt6-declarative-dev qt6-declarative-dev-tools \
  qt6-multimedia-dev qt6-tools-dev qt6-svg-dev qt6-wayland-dev qt6-shadertools-dev \
  libkf6config-dev libkf6coreaddons-dev libkf6wallet-dev libkf6statusnotifieritem-dev \
  libkf6notifications-dev libkf6i18n-dev libkf6iconthemes-dev libkf6kcmutils-dev \
  libkf6globalaccel-dev libkf6dbusaddons-dev libkf6windowsystem-dev libkf6crash-dev \
  libkf6guiaddons-dev libkf6colorscheme-dev libkf6kio-dev libkirigami-dev \
  liblayershellqtinterface-dev libei-dev libxkbcommon-dev

# Desde a 0.2: motor local (Vulkan), histórico, janela nova e arquivos
sudo apt install -y \
  libvulkan-dev glslc spirv-headers libqt6sql6-sqlite \
  qml6-module-org-kde-kirigami qml6-module-qtquick-shapes qml6-module-qtquick-effects \
  qml6-module-qtmultimedia qml6-module-qtquick-dialogs
# Opcional: ffmpeg, plano B para formatos que o Qt não abre
sudo apt install -y ffmpeg
```

#### 2. Compilar e instalar (sem root)

```bash
git clone --recurse-submodules https://github.com/DanielFreitasDev/surr.git
cd surr
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build
cmake --install build
```

Prefere instalar para todos os usuários? Use `sudo cmake --install build` sem
o `CMAKE_INSTALL_PREFIX` (vai para `/usr/local`).

O primeiro build também compila o motor local (`surr-engine`, com a
[transcribe.cpp](https://github.com/handy-computer/transcribe.cpp) e o Vulkan):
uns 2 a 3 minutos a mais. Já clonou sem `--recurse-submodules`? Rode
`git submodule update --init`.

> [!IMPORTANT]
> **O `cmake --install` é obrigatório.** O portal do sistema só reconhece o
> app se o arquivo `.desktop` estiver instalado. Rodando direto da pasta
> `build/`, a permissão de colagem acaba registrada no nome do terminal, não
> no do surr.

#### 3. Rodar

```bash
surr
```

Ele sobe direto na **bandeja do sistema** (perto do relógio), sem abrir janela.

> [!TIP]
> Se o comando `surr` não for encontrado, o `~/.local/bin` não está no seu
> `PATH`. Abra um terminal novo ou rode `~/.local/bin/surr`.

</details>

Para gerar o pacote em uma máquina de desenvolvimento, veja o
[guia de empacotamento](docs/PACKAGING.md).

---

## 🚀 Primeiro uso

1. Clique no **ícone do surr na bandeja → Configurações…**
2. Em **Transcrição**, escolha o provedor e cole a **chave de API** (veja
   abaixo como conseguir uma).
3. Na bandeja, clique em **Autorizar colagem automática…** e aprove o diálogo
   do KDE. É uma vez só: a permissão fica guardada.
4. Opcional: marque **Iniciar com a sessão** para ele subir sozinho no login.

Pronto. Clique em qualquer campo de texto, **segure `Pause`**, fale e solte.

Sem chave de API? Em **Transcrição**, escolha **Local**, e em **Modelos locais**
baixe o modelo recomendado (Whisper Large v3 Turbo, 845 MB). Daí em diante o
áudio não sai do computador.

> [!NOTE]
> O atalho padrão é **Pause/Break**. Para trocar: **Configurações →
> Ditado → Alterar atalho…** ou **Configurações do Sistema → Teclado → Atalhos →
> Surr**.

---

## 🧠 Serviços de transcrição

Em **Configurações → Transcrição**, duas modalidades:

- **Nuvem:** um provedor na internet ou um servidor seu. Você escolhe o
  provedor, cola a chave e escolhe o modelo.
- **Local:** um modelo rodando neste computador (veja
  [Modelos locais](#-modelos-locais)). O áudio não sai daqui.

### ☁️ Provedores da nuvem

| Provedor | Modelo padrão | Bom saber |
|---|---|---|
| **Groq** (recomendado para começar) | `whisper-large-v3-turbo` | Rápido e com plano gratuito. Também `whisper-large-v3`, o mais preciso |
| **OpenAI** | `gpt-transcribe` | `whisper-1` e os `gpt-4o-*-transcribe` saem do ar em 26/02/2027 |
| **OpenRouter** | `openai/whisper-large-v3-turbo` | Um cadastro só para os modelos de vários fornecedores (Deepgram, ElevenLabs, Google, Mistral…). O áudio passa pelo OpenRouter |
| **Mistral** | `voxtral-mini-latest` | |
| **xAI (Grok)** | `grok-voice-transcribe-2.0` | |
| **Together** | `openai/whisper-large-v3` | Também o Parakeet |
| **DeepInfra** | `openai/whisper-large-v3-turbo` | |
| **Deepgram** | `nova-3` | |
| **ElevenLabs** | `scribe_v3` | Com o Vocabulário, cobra 20% a mais |
| **Servidor Whisper próprio** | `whisper-large-v3-turbo` | O seu servidor no padrão OpenAI que aceita `hotwords` |
| **Personalizado (compatível com OpenAI)** | o que o servidor espera | speaches, LocalAI, vLLM, Ollama…: na internet, na sua rede ou neste computador. Chave opcional |

Para configurar:

1. Em **Transcrição**, escolha **Nuvem** e o **provedor**.
2. Em **Chave de API**, cole a chave e clique em **Salvar a chave** (o botão
   **Onde criar a chave** abre a página do provedor).
3. Em **Modelo**, digite o nome ou clique em **Escolher da lista**. **Buscar a
   lista de modelos** pergunta ao provedor quais ele tem hoje, e o campo aceita
   qualquer nome: modelo novo funciona sem esperar versão nova do surr.
4. **Testar conexão** manda um segundo de silêncio e diz se a chave e o
   endereço funcionam.

**Uma chave por provedor.** Se você já salvou a chave da OpenAI (ou da Groq,
OpenRouter, Mistral, xAI, Together) no **Pós-processamento**, a Transcrição usa
a mesma, e vice-versa; a tela diz de onde ela veio. Para usar chaves
diferentes, salve outra em cada tela. A chave só é emprestada no endereço
oficial do provedor: com um endereço trocado no Pós-processamento, ela fica lá.

**Nomes próprios e siglas** que o modelo erra (ex.: GETRAN): ponha a forma
certa em **Vocabulário**. Cada provedor recebe do jeito que entende (`prompt`
nos Whisper, lista de termos na OpenAI, Mistral, xAI, Deepgram e ElevenLabs,
`hotwords` no servidor próprio). As grafias erradas vão em **Substituições**
(`G-Tran, GTRAN, Getran = GETRAN`), que corrigem o texto na volta, em qualquer
provedor.

> [!NOTE]
> A Anthropic não aparece na lista porque a API do Claude não recebe áudio.
> O Claude continua disponível no **Pós-processamento**.

<details>
<summary><b>Detalhes para quem desenvolve</b></summary>

- Os provedores moram em [`src/core/catalog/transcription.json`](src/core/catalog/transcription.json):
  endereço, caminho, onde vai a chave, o nome de cada campo, o Vocabulário,
  os limites e os modelos sugeridos, conferidos na documentação oficial de
  cada um. Provedor novo que fala o formato da OpenAI (o formulário com arquivo
  em `/audio/transcriptions`) ou o da Deepgram (o áudio cru) é só uma entrada
  nesse arquivo.
- A chave só vai por `https://`, ou por `http://` para este computador
  (`localhost`); para outro computador sem criptografia, o surr se recusa a
  enviá-la. **Mudou na 0.8:** um servidor próprio na rede local em `http://`
  com chave para de funcionar até passar para `https://` (a 0.7 mandava a
  chave aberta pela rede). Sem chave, ele pode entrar como **Personalizado**.
  Endereço digitado sem esquema vira `https://`, menos o deste computador
  (`localhost:8000` vira `http://localhost:8000`).
- A variável de ambiente `GROQ_API_KEY`, se definida, tem prioridade sobre o
  KWallet. Serve para testar outra chave sem mexer na carteira, e **nunca** é
  gravada em disco.
- Se você usava o **Sussurro**, o surr encontra a chave antiga em
  `~/.config/sussurro/config.json` e oferece importá-la para o KWallet. O
  arquivo original não é alterado.
- O surr se identifica com `User-Agent: surr/<versão>`. Algumas proteções
  anti-bot (como a da Cloudflare) bloqueiam o `User-Agent` padrão dos SDKs da
  OpenAI com erro 403.

</details>

---

## 🏠 Modelos locais

Escolha **Local** em **Configurações → Transcrição** e baixe um modelo em
**Modelos locais**. O download continua mesmo com a janela fechada, retoma de
onde parou e é conferido pelo SHA-256 antes de ser usado. Os arquivos ficam em
`~/.local/share/surr/models/`.

| Modelo | Tamanho | Idiomas | Licença | Erro em pt-BR (média*) | Melhor em |
|---|---|---|---|---|---|
| Whisper Large v3 Turbo (Q8_0) — **padrão** | 845 MB | 100 | MIT | 13,51% | placa de vídeo |
| Whisper Large v3 Turbo (Q5_K_M) | 591 MB | 100 | MIT | 13,53% | pouco disco |
| Parakeet Ultra (Q8_0) | 706 MB | 25 | CC-BY 4.0 | 12,95% | **processador** (e GPU) |
| Parakeet TDT 0.6B v3 (Q8_0) | 705 MB | 25 | CC-BY 4.0 | 13,64% | processador |
| Qwen3-ASR 1.7B (Q8_0) | 2,0 GB | 30 | Apache 2.0 | 13,64% | placa de vídeo |
| Whisper Large v3 (Q8_0) | 1,6 GB | 100 | Apache 2.0 | 13,00% | placa de vídeo |

\* WER (taxa de erro de palavras; menor é melhor), média de FLEURS, MuPe e
CORAA, medida em 30/11/2026 nesta máquina. Os arquivos GGUF são os mesmos que
o [Handy](https://github.com/cjpais/Handy) usa (quantizações de
`handy-computer` no Hugging Face). Atribuições completas em
[`docs/THIRD-PARTY.md`](docs/THIRD-PARTY.md).

**De onde vêm (novo na 0.6):** de cópias na conta do projeto no Hugging Face,
com os mesmos arquivos e o mesmo SHA-256 dos originais. Se a origem sair do
ar, o download continua. Cada cópia leva a página e a licença da origem.
Para baixar à mão:

| Modelo | Arquivo | Tamanho | Páginas |
|---|---|---|---|
| Whisper Large v3 Turbo (Q8_0) | [whisper-large-v3-turbo-Q8_0.gguf](https://huggingface.co/Daniel178452/whisper-large-v3-turbo-gguf/resolve/main/whisper-large-v3-turbo-Q8_0.gguf?download=true) | 845 MB | [cópia](https://huggingface.co/Daniel178452/whisper-large-v3-turbo-gguf) · [origem](https://huggingface.co/handy-computer/whisper-large-v3-turbo-gguf) |
| Whisper Large v3 Turbo (Q5_K_M) | [whisper-large-v3-turbo-Q5_K_M.gguf](https://huggingface.co/Daniel178452/whisper-large-v3-turbo-gguf/resolve/main/whisper-large-v3-turbo-Q5_K_M.gguf?download=true) | 591 MB | [cópia](https://huggingface.co/Daniel178452/whisper-large-v3-turbo-gguf) · [origem](https://huggingface.co/handy-computer/whisper-large-v3-turbo-gguf) |
| Parakeet Ultra (Q8_0) | [parakeet-ultra-Q8_0.gguf](https://huggingface.co/Daniel178452/parakeet-ultra-gguf/resolve/main/parakeet-ultra-Q8_0.gguf?download=true) | 706 MB | [cópia](https://huggingface.co/Daniel178452/parakeet-ultra-gguf) · [origem](https://huggingface.co/handy-computer/parakeet-ultra-gguf) |
| Parakeet TDT 0.6B v3 (Q8_0) | [parakeet-tdt-0.6b-v3-Q8_0.gguf](https://huggingface.co/Daniel178452/parakeet-tdt-0.6b-v3-gguf/resolve/main/parakeet-tdt-0.6b-v3-Q8_0.gguf?download=true) | 705 MB | [cópia](https://huggingface.co/Daniel178452/parakeet-tdt-0.6b-v3-gguf) · [origem](https://huggingface.co/handy-computer/parakeet-tdt-0.6b-v3-gguf) |
| Qwen3-ASR 1.7B (Q8_0) | [Qwen3-ASR-1.7B-Q8_0.gguf](https://huggingface.co/Daniel178452/Qwen3-ASR-1.7B-gguf/resolve/main/Qwen3-ASR-1.7B-Q8_0.gguf?download=true) | 2,0 GB | [cópia](https://huggingface.co/Daniel178452/Qwen3-ASR-1.7B-gguf) · [origem](https://huggingface.co/handy-computer/Qwen3-ASR-1.7B-gguf) |
| Whisper Large v3 (Q8_0) | [whisper-large-v3-Q8_0.gguf](https://huggingface.co/Daniel178452/whisper-large-v3-gguf/resolve/main/whisper-large-v3-Q8_0.gguf?download=true) | 1,6 GB | [cópia](https://huggingface.co/Daniel178452/whisper-large-v3-gguf) · [origem](https://huggingface.co/handy-computer/whisper-large-v3-gguf) |

**Quanto tempo leva** (RTX 3060 / Ryzen 5 4600G, medido):

| | Clipe de 10 s | Arquivo de 5 min |
|---|---|---|
| Turbo na GPU | 0,34 s | 6,9 s |
| Parakeet Ultra na GPU | 0,13 s | 5,2 s |
| Parakeet Ultra na CPU | 0,66 s | 27,7 s |
| Turbo na CPU | 10,3 s | — |

- **Acelerador automático** usa a placa de vídeo **dedicada** de mais memória;
  nunca a integrada. Sem ela, usa o processador.
- **O motor roda em processo separado.** Se o driver de vídeo travar, só ele
  cai: o surr repete no processador e avisa na cápsula.
- **A memória de vídeo é devolvida** depois de 5 minutos sem ditar
  (configurável; 0 descarrega logo após cada ditado). Enquanto a tecla está
  apertada, o modelo já vai carregando.
- Um `.gguf` de transcrição posto à mão na pasta de modelos aparece como
  "modelo avulso".

---

## 📜 Histórico e privacidade

**O que muda na 0.2:** até a 0.1.0, o áudio era apagado logo depois do envio.
Agora, com o histórico ligado (o padrão), **cada ditado fica guardado neste
computador**: o texto como o serviço devolveu, o texto final, o serviço e o
modelo, a duração e **a gravação**. Nada disso sai da máquina.

- Onde: `~/.local/share/surr/history.sqlite3` e `~/.local/share/surr/recordings/`,
  com permissão só sua (`0600`, pasta `0700`).
- Por quanto tempo: textos por **365 dias**, gravações por **30 dias** e no
  máximo **1 GB**; o mais antigo sai primeiro. **Favoritos nunca saem** na
  limpeza automática.
- **Pausar** (para um ditado sensível): bandeja → **Pausar o histórico**.
- **Desligar** só a gravação ou o histórico inteiro: **Configurações → Histórico**.
- **Apagar**: um registro (com a gravação) ou tudo, na mesma página.
- Ditados sem fala também ficam, marcados "sem fala", para você conferir o que
  foi descartado.

```bash
surr --history                  # abre a janela direto no Histórico
```

---

## 🔄 Atualizações

Desde a 0.9, o Surr procura versões novas sozinho e avisa; **a atualização só
começa se você pedir**. Se você não atualizar, nada muda: a versão atual
continua funcionando igual.

**A consulta.** Dois minutos depois de abrir e a cada hora (com alguns minutos
de variação), o Surr pede às releases do projeto no GitHub um arquivo pequeno
que diz qual é a versão mais nova. Vai só um pedido HTTPS comum, que identifica
o Surr e a versão dele; nenhum dado seu, nenhum ditado. Quando sai versão nova,
aparece uma notificação com **Atualizar**, **Ver novidades** e **Pular esta
versão**. O aviso de uma mesma versão aparece no máximo duas vezes por dia; no
intervalo, ela fica na bandeja (**Atualizar para a versão X…**) e em
**Configurações → Aplicativo**, que também tem **Procurar agora**.

**Para desligar** a consulta e os avisos: **Configurações → Aplicativo →
Procurar versões novas automaticamente**. Desligada, o Surr não faz essa
conexão; o botão **Procurar agora** continua funcionando quando você quiser.

**Ao atualizar**, o Surr:

1. procura de novo qual é a mais nova naquele instante (se saiu outra depois
   do aviso, é ela que vem) e baixa a versão nova e também a que está
   instalada (é ela que garante a volta);
2. confere a assinatura de cada uma com a chave do projeto, que vem no pacote:
   nada sem a assinatura certa é instalado;
3. pede a senha de administrador, no diálogo do sistema;
4. espera o ditado em curso terminar, instala a versão nova e reinicia;
5. confere se a versão nova subiu, responde e continua de pé por alguns
   segundos. **Só então** avisa "Surr atualizado".

Se qualquer passo falhar, inclusive a versão nova não subir, o Surr **volta
sozinho para a versão anterior**, que já estava baixada e conferida, e diz o
motivo. Se você cancelar a senha, nada muda, e o **Atualizar** continua à
disposição. Se o computador desligar no meio, o próximo boot termina a volta antes
do login. Suas configurações, chaves, modelos e histórico ficam na sua conta e
não são tocados (o histórico volta à cópia feita antes da troca, caso a versão
nova tenha mudado o formato dele).

A atualização pelo próprio Surr vale para quem instalou pelo `.deb`. Compilado
no `~/.local`, ele só avisa: atualize pelo mesmo caminho em que instalou.

**Conferir uma versão à mão.** Cada release traz o `SHA256SUMS` e a assinatura
dele, `SHA256SUMS.sig`. Com a chave do projeto
([`data/keys/updates.gpg`](data/keys/updates.gpg), impressão
digital `5049 8349 6D58 A082 17F4  F005 8CA2 513B B2E4 2AC9`):

```bash
gpgv --keyring ./updates.gpg SHA256SUMS.sig SHA256SUMS
sha256sum --check --ignore-missing SHA256SUMS
```

---

## 📁 Transcrever arquivos

Pela janela (**Configurações → Arquivo**, ou bandeja → **Transcrever
arquivo…**): escolha ou arraste o arquivo. Ou pela linha de comando:

```bash
surr --transcribe reuniao.mp3                           # texto na saída padrão
surr --transcribe aula.mp4 --output aula.srt            # legenda (formato pela extensão)
surr --transcribe audio.ogg --format md --provider local --model parakeet-ultra-q8_0
surr --transcribe entrevista.m4a --provider openai --model gpt-transcribe
```

- Formatos: wav, mp3, m4a, ogg, opus, flac e a trilha de áudio de mp4, mkv e
  webm. O que o Qt não abrir vai pelo `ffmpeg`, se instalado.
- O modelo local recebe o arquivo inteiro; os serviços de nuvem recebem pedaços
  de ~30 s cortados nas pausas, e o silêncio longo não é enviado.
- `--provider` aceita `local` e qualquer provedor da nuvem (`groq`, `openai`,
  `openrouter`, `deepgram`…); `--model`, o modelo de qualquer um deles. Sem
  eles, valem os da página Transcrição, com o Vocabulário.
- Roda em processo próprio, com motor próprio: **ditar enquanto um arquivo
  transcreve continua rápido** (medido).
- Código de saída: 0 deu certo, 1 falhou, 2 uso errado. O resultado também vai
  para o histórico (sem cópia do áudio: o arquivo é seu).

---

## 🔤 Vocabulário e palavras personalizadas

Em **Configurações → Vocabulário**:

- **Dica para o serviço**: termos que vão junto com o áudio. Ajuda, mas não
  garante a grafia.
- **Palavras personalizadas**: uma por linha. O que **soar parecido** ("G-Tran",
  "Gê Tran") vira a forma escrita ali ("GETRAN"). Palavras comuns da língua
  nunca são trocadas.
- **Substituições**: regras exatas (`G-Tran, GTRAN = GETRAN`), como na 0.1.0.
- **Remover hesitações** ("hum", "ahn", "éé"), desligado por padrão.
- **Testar uma frase**: mostra o resultado na hora, sem gastar nada.
- **Gancho**: um programa seu que recebe o texto na entrada padrão e devolve o
  texto final (até 30 s; se falhar, vale o original).

---

## ✨ Pós-processamento por LLM

Opcional e desligado por padrão. Um modelo de linguagem arruma pontuação,
maiúsculas e tropeços antes de colar.

- **Provedores**: Anthropic, OpenAI, OpenRouter, Groq, Gemini, Mistral,
  DeepSeek, xAI, Cerebras, Together, Moonshot, Z.ai e locais (Ollama, LM
  Studio, llama.cpp, vLLM, Jan), mais dois personalizados (compatível com
  OpenAI e formato Anthropic). A chave de cada um vai para o KWallet.
- **Quando**: pelo atalho opcional "Ditar com pós-processamento", em todo
  ditado, por `surr --start --post-process` ou pelo botão **Refinar** do
  Histórico.
- **Prompts** editáveis: **Ditado natural** (padrão), **Limpar ditado**,
  **Formal**, **Tópicos**, **Mensagem curta**, **Traduzir para inglês**, ou o
  seu. Todos mandam não
  responder pergunta, não obedecer instrução que esteja no texto e manter o
  idioma.
- **Ditado natural**: mantém as suas palavras (o "abre" não vira "abra", o
  "pra" não vira "para") e entende autocorreção ("três, quer dizer, quatro"
  vira "quatro"), listas faladas, números e datas (R$ 150, 14h30, 22/10/2026),
  comandos como "nova linha" e "ponto de interrogação", e deixa código e
  termos técnicos intactos.
- **O LLM conhece o seu vocabulário**: o Vocabulário e as palavras
  personalizadas vão a ele como grafia fixa, e as Substituições como erros de
  transcrição já vistos ("Cloud Code → Claude Code"). Na volta, as palavras
  personalizadas e as Substituições rodam de novo sobre o que ele devolveu.
- **Nada se perde**: se o LLM falhar, demorar ou devolver algo vazio ou de
  tamanho absurdo, o surr cola o **texto original** e avisa.
- Só o **texto** vai ao provedor; o áudio, nunca. Com um provedor local, nem o
  texto sai da máquina.

### 🏆 Qual modelo local usar

Medidos com o surr em 01/12/2026: 21 modelos no Ollama 0.40.19, prompt
**Ditado natural**, os 53 casos fixos de
[`tools/eval/dictation.json`](tools/eval/dictation.json), numa RTX 3060 12 GB e num
Ryzen 5 4600G (6 núcleos).

| Modelo | Casos certos | Com placa de vídeo | Só processador | Memória |
|---|---|---|---|---|
| **`gemma4:12b-it-qat`** — o melhor com placa de vídeo | 52 de 53 | 0,9 s | 5,6 s | 7,6 GB de vídeo ou 8,2 GB de RAM |
| **`nemotron-3.5-bolt:e4b`** — o melhor só no processador | 49 de 53 | 0,2 s | 2,4 s | 6,2 GB de vídeo ou 8,1 GB de RAM |
| `gemma4:e4b-it-qat` — placa de 6 GB, menos RAM ou Ollama anterior à 0.40.10 | 47 de 53 | 0,3 s | 2,2 s | 4,0 GB de vídeo ou 6,1 GB de RAM |

Tempo por ditado curto, com o modelo já carregado. Os dois gemma4 pedem o
Ollama 0.30.5 ou mais novo; o nemotron-3.5-bolt, o 0.40.10.

```bash
ollama pull gemma4:12b-it-qat     # ou nemotron-3.5-bolt:e4b (pede o Ollama 0.40.10 ou mais novo)
```

Em **Configurações → Pós-processamento**, escolha **Ollama (local)**, digite o
modelo e use **Testar com o que está na tela**. A página mostra a mesma sugestão.

Novo na 0.6: o [modelo treinado para o surr](#-um-modelo-pequeno-treinado-para-o-surr)
acerta como o gemma4:12b com um quinto da memória, na placa de vídeo ou só no
processador, e se instala por um botão na mesma página.

- **O surr pede ao modelo que não "pense"** antes de responder e que use
  temperatura 0 (sempre a resposta mais provável), no Ollama e no llama.cpp.
  Sem isso, boa parte dos modelos de 2026 (gemma4:12b, qwen3.5, granite4.2…)
  levava de 1,4 a 60 s por ditado, e os mais aleatórios trocavam palavras. O
  `qwen3` de 2025 pensa mesmo assim (de 18 a 30 s): troque por um da tabela.
  No Ollama anterior à 0.12.4, o pedido sai como antes.
- **Ditado longo** (mais de ~4 minutos de fala): o Ollama usa 4096 tokens de
  contexto, a resposta sai cortada e o surr cola o original. Aumente o
  contexto do serviço e, no gemma4:12b, o prazo em **Pós-processamento**
  (60 s; 5 minutos de fala levam ~28 s).
- **Só processador:** depois de 5 minutos parado, o Ollama tira o modelo da
  memória, e carregar de novo passa do prazo de 30 s. O primeiro ditado sai
  sem pós-processamento. Deixe o modelo carregado. E evite o `qwen3.5` pelo
  Ollama no processador: ele relê parte da instrução a cada ditado (10 s).
- **llama.cpp** direto (`llama-server`, provedor **llama.cpp (local)**): a
  mesma qualidade e, no processador, ~20% menos tempo. Com placa de vídeo, o
  Ollama empata no gemma4:12b e cuida dos modelos sozinho: fique nele.
- **Contra a nuvem** (02/12/2026): o Claude Haiku 5.5 acertou 53 de 53, em
  0,6 s, e refinou 5 minutos de fala em 6 s. O `gemma4:12b-it-qat` fica a um
  caso e ~0,2 s dele, sem custo por uso e sem o texto sair do computador. O
  caso é uma regra das Substituições, que o surr aplica de novo antes e
  depois do LLM: no ditado, o texto sai certo. Só o ditado longo pesa: ~28 s.
- Numa placa de 12 GB, o `gemma4:12b-it-qat` e a transcrição local (Whisper
  Turbo) cabem juntos: pico de 10 GB.

O contexto maior e o modelo sempre carregado se configuram no serviço do
Ollama:

```bash
sudo systemctl edit ollama
# acrescente, no espaço indicado:
#   [Service]
#   Environment="OLLAMA_CONTEXT_LENGTH=8192"
#   Environment="OLLAMA_KEEP_ALIVE=-1"     (só para usar no processador)
sudo systemctl restart ollama
```

Os 21 modelos, a CPU, o llama.cpp e o método:
[`docs/learning/performance-local-llm-postprocessing.md`](docs/learning/performance-local-llm-postprocessing.md).
Os scripts e os dados brutos de cada caso estão em
[`tools/llm-bench/`](tools/llm-bench/README.md). A máquina usada, peça
por peça, está na [§20 dos achados](docs/ENVIRONMENT-FINDINGS.md).

### 🔬 Um modelo pequeno treinado para o surr

Em 02/12/2026, o Gemma 4 E2B (Apache 2.0) passou por um ajuste fino para o
prompt **Ditado natural** e os outros prompts de fábrica, numa RTX 3060. Os
textos de treino vieram do gemma4:12b, e as falas, de um programa que desfaz
a escrita. Nenhum texto do Claude entrou no treino.

| Modelo | Casos certos (53) | Teste cego (50) | Com placa de vídeo | Só processador | Memória |
|---|---|---|---|---|---|
| E2B ajustado (`surr-ditado:e2b`) | 52 | 45 | 0,17 s | 1,0 s | 1,6 GB de vídeo ou 3,5 GB de RAM |
| `gemma4:12b-it-qat` | 52 | 45 | 0,9 s | 5,6 s | 7,6 GB de vídeo ou 8,2 GB de RAM |
| `nemotron-3.5-bolt:e4b` | 49 | - | 0,2 s | 2,4 s | 6,2 GB de vídeo ou 8,1 GB de RAM |
| Claude Haiku 5.5 (nuvem) | 53 | 46 | 0,6 s | - | - |

O teste cego tem 50 casos novos que ninguém olhou antes da medição final.
Nele, o E2B ajustado empata com o gemma4:12b usando um quinto da memória, e
fica um caso atrás do Haiku 5.5. No processador, responde em 1 s e carrega a
frio em 13 s, dentro do prazo de 30 s.

**Instalar pelo surr (novo na 0.6):** em **Configurações →
Pós-processamento**, escolha **Ollama (local)** e, em **Modelo treinado para
o surr**, clique em **Baixar e instalar no Ollama**. O surr baixa o arquivo
(3,1 GB, conferido pelo SHA-256), entrega ao Ollama e cria o
`surr-ditado:e2b` com a receita medida: temperatura 0, contexto de 8192 e o
formato de conversa do Gemma 4. O download continua com a janela fechada, e
o surr avisa no fim. Depois, **Aplicar**.

- Se o Ollama for antigo e não aceitar a receita, o surr mostra o erro dele.
  Atualize o Ollama e clique de novo: o arquivo não se baixa outra vez.
- Sem placa de vídeo, o mesmo modelo roda só no processador: ~1 s por ditado
  curto, com 3,5 GB de RAM.

**Pelo Ollama, sem o surr:** `ollama run hf.co/Daniel178452/surr-ditado-e2b`.
O repositório traz a receita medida (`template`, `params` e `system`), e as
respostas saem iguais às do `Modelfile` nos 129 casos de avaliação.

**Baixar à mão:**
[`surr-ditado-e2b-Q4_0.gguf`](https://huggingface.co/Daniel178452/surr-ditado-e2b/resolve/main/surr-ditado-e2b-Q4_0.gguf?download=true)
(3,1 GB). A [página do modelo](https://huggingface.co/Daniel178452/surr-ditado-e2b)
traz também o `Modelfile`, o SHA-256, exemplos, os resultados e como usar em
outros programas.

```bash
# Ollama, direto do Hugging Face, com a receita medida:
ollama run hf.co/Daniel178452/surr-ditado-e2b

# Ollama, na pasta do arquivo, com o Modelfile da página:
ollama create surr-ditado:e2b -f Modelfile

# llama.cpp (no surr, o provedor "llama.cpp (local)"); sem placa de vídeo, -ngl 0:
llama-server -m surr-ditado-e2b-Q4_0.gguf -c 8192 -np 1 --jinja -ngl 99 --no-webui
```

Os outros modelos que o surr usa estão na
[coleção do surr no Hugging Face](https://huggingface.co/collections/Daniel178452/surr-voice-dictation-6b107df04369ea85b286266e).

Vale saber:

- dois dos cinco erros no teste cego apagam um trecho do texto;
- no processador, 5 minutos de fala levam 67 s (aumente o prazo);
- com um prompt escrito por você, ele não foi medido: os modelos gerais da
  tabela acima continuam valendo.

O processo inteiro (dados, treino, teste, números) e como recriar o modelo
estão em [`tools/finetune/`](tools/finetune/README.md).

---

## 🎛️ Mais controles

- **Modo da tecla** (**Configurações → Ditado → Modo da tecla**): **Segurar**
  (padrão), **Alternar** (apertar para começar e apertar de novo para parar) ou
  **Híbrido** (toque curto trava, segurar grava).
- **Atalhos opcionais**: ditar com pós-processamento e cancelar. Desligados por
  padrão; ao ligar, o KDE pede confirmação.
- **Linha de comando** (para atalhos próprios, scripts, Stream Deck):

  ```bash
  surr --start | --stop | --toggle | --cancel | --status
  ```

- **Sons** de início, fim e erro (gerados pelo próprio surr), desligados por
  padrão, com volume e saída.
- **Espaço ao final** do texto, para emendar ditados (**Configurações →
  Colagem → Acrescentar um espaço ao final do texto**).
- **Bandeja**: serviço e modelo em uso, copiar a última transcrição, histórico,
  transcrever arquivo, pausar o histórico.

---

## ⚙️ Como funciona

No Wayland, **o compositor é dono do teclado e da área de transferência**. As
ferramentas clássicas do X11 (`xdotool`, XTest, `/dev/uinput`) não funcionam,
e o pior: falham **em silêncio**, sem erro nenhum. Por isso tudo passa pelos
portais XDG, as APIs oficiais que o Plasma oferece para isso.

| Peça | Como é feita |
|---|---|
| ⌨️ Atalho global | Portal `GlobalShortcuts` v2. Só ele avisa quando a tecla é apertada **e** quando é solta |
| 🎙️ Captura | `QAudioSource` (Qt Multimedia → PipeWire), gravando WAV |
| 🌐 Transcrição | Qt Network, envio multipart direto para a API |
| 📋 Área de transferência | Portal `Clipboard`, ligado à sessão `RemoteDesktop` |
| 📥 Colagem | `RemoteDesktop.ConnectToEIS` + **libei**, enviando só `Ctrl+V` |
| 🔑 Credenciais | KWallet |
| 🔄 Atualização | Manifesto assinado na release (OpenPGP, conferido com o `gpgv`); um ajudante root pelo `pkexec` que instala numa transação e volta à versão anterior em qualquer falha |
| 🔔 Bandeja | `KStatusNotifierItem` |
| 💊 Cápsula | Qt Quick + LayerShellQt, sem foco de teclado; dez estilos em QML (QtQuick.Shapes), sem shader próprio, cada um com a versão clara e a escura, desenhado em pixels inteiros em todo tamanho |
| 🖥️ Motor local | `surr-engine`, processo à parte com a [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp) (ggml + Vulkan), falando JSON por linha |
| 🔇 Detector de fala | Silero VAD v6.2 (1,2 MB, embutido), no mesmo motor, sempre na CPU |
| 📜 Histórico | SQLite (Qt Sql) com busca FTS5 sem acento |
| 🪟 Configurações | Qt Quick com controles próprios (QtQuick.Templates) e a identidade do banner; claro e escuro do sistema; sem a moldura do sistema, com sombra e desfoque do KWin |

<details>
<summary><b>Por que precisa do portal para tudo</b></summary>

1. **Só o portal entrega press *e* release.** Um atalho comum dispara uma vez
   só. Sem saber quando a tecla foi solta, não existe "segure e fale".
2. **Uma janela sem foco não consegue escrever na área de transferência.** O
   protocolo Wayland exige uma interação recente com a janela. A cápsula não
   tem foco de propósito, então `QClipboard::setText()` seria descartado em
   silêncio e o `Ctrl+V` colaria o conteúdo **anterior**. O portal não tem
   essa exigência.
3. **O XTest é descartado sem erro.** No Plasma 6, o Xwayland desvia a injeção
   de teclas para o portal; sem permissão, ela simplesmente não acontece.

</details>

<details>
<summary><b>A permissão de colagem, passo a passo</b></summary>

```
Registry.Register(app_id)          ← primeira conversa com o portal
RemoteDesktop.CreateSession
  → SelectDevices(types=KEYBOARD, persist_mode=2, restore_token?)
  → RequestClipboard                ← precisa vir ANTES do Start
  → Start                           ← o diálogo aparece aqui, uma vez
  → guarda o NOVO restore_token     ← é de uso único
  → ConnectToEIS → libei
```

- Pede **só teclado**. Nada de captura de tela, mouse ou toque.
- O `restore_token` (a "senha" que permite restaurar a permissão sem
  perguntar de novo) fica no KWallet, junto das chaves.
- Na partida, a sessão é restaurada **em silêncio**. Sem token, o surr **não**
  abre o diálogo sozinho: o diálogo rouba o foco, e no meio de um ditado o
  `Ctrl+V` iria para a janela errada.

</details>

<details>
<summary><b>Arquitetura do código</b></summary>

```
main.cpp ─┬─ daemon      → LayerShellQt + bandeja + cápsula
          └─ --settings  → processo separado, janela normal

ApplicationController
 ├─ GlobalShortcutManager  (portal GlobalShortcuts v2)
 ├─ DictationStateMachine  (Idle→Recording→Finalizing→Transcribing→Delivering)
 ├─ AudioRecorder ──────── AudioEngine (thread própria) ── PcmConverter ── WavWriter
 ├─ ITranscriptionProvider ─┬─ CloudProvider       (os da nuvem, pelo catálogo transcription.json)
 │                          └─ LocalProvider       (o surr-engine)
 ├─ DeliveryCoordinator ──┬─ ClipboardManager (portal Clipboard)
 │                        └─ EisInjector      (libei)
 ├─ OverlayController      (Qt Quick + LayerShellQt)
 ├─ TrayIcon               (KStatusNotifierItem)
 ├─ SecretStore            (KWallet)
 └─ Settings               (KConfig)
```

**Desde a 0.2**, mais um processo: o `surr-engine` (motor local e detector de
fala), sem Qt Gui nem D-Bus, que morre junto com o surr. Um crash do driver de
vídeo derruba só ele. E uma quarta biblioteca, a `surr_store` (histórico), que
só fala `Qt6::Core` e `Qt6::Sql`.

**Por que dois processos:** o LayerShellQt vale para o processo inteiro, e
qualquer janela viraria uma "camada" sem borda esticada na tela. Por isso o
daemon tem só a cápsula, e as configurações rodam em outro processo,
conversando por D-Bus.

**Três bibliotecas, separadas pelo linker:**

| Alvo | Depende de | Roda sem sessão gráfica |
|---|---|---|
| `surr_core` | só `Qt6::Core` + `Qt6::Network` | **sim** |
| `surr_platform` | + DBus, Multimedia, libei, KF6 | precisa do barramento e de um plugin QPA |
| `surr_ui` | + Quick, LayerShellQt, SNI | precisa de display |

Como `surr_core` não linka `Qt6::DBus`, um `#include <QDBusMessage>` perdido na
máquina de estados vira **erro de compilação**.

Medições do ambiente real que justificam cada decisão:
[`docs/ENVIRONMENT-FINDINGS.md`](docs/ENVIRONMENT-FINDINGS.md).

</details>

---

## 🩺 Problemas comuns

<details>
<summary><b>O texto não cola, mas aparece com <code>Ctrl+V</code> manual</b></summary>

A permissão de colagem não foi dada (ou foi negada). Clique na bandeja →
**Autorizar colagem automática…** e aprove o diálogo. Enquanto isso, o texto
sempre fica na área de transferência.

</details>

<details>
<summary><b>Funciona do terminal, mas não quando sobe com a sessão (proxy)</b></summary>

Em redes com proxy, as variáveis `http_proxy` costumam vir do `.zshrc`/`.bashrc`,
e **o autostart do KDE não lê esses arquivos**. O surr também procura o proxy
nas configurações do KDE (`~/.config/kioslaverc`). Para simular o cenário do
autostart:

```bash
env -u http_proxy -u https_proxy -u all_proxy surr
```

</details>

<details>
<summary><b>Fone Bluetooth: o som muda quando começo a ditar</b></summary>

É esperado. O fone Bluetooth só tem microfone no modo **headset** (HFP), que
tem som de ligação telefônica. Quando o surr começa a gravar, o sistema troca
o fone para esse modo sozinho, e volta ao modo de música (A2DP) uns segundos
depois de você soltar a tecla.

A troca leva cerca de **1 segundo** (medido num Galaxy Buds2 Pro). Durante
esse tempo a cápsula mostra **Preparando…**; comece a falar quando ela passar
para a onda de gravação. Se o fone não aparecer na lista de microfones,
confira se ele está conectado em **Configurações do Sistema → Bluetooth**.

</details>

<details>
<summary><b>O modelo local está lento</b></summary>

No processador, o Whisper Turbo leva ~10 s para 10 s de fala. Use o
**Parakeet Ultra** (0,7 s no mesmo processador) ou ligue a placa de vídeo em
**Modelos locais → Acelerador**. A primeira transcrição depois de um tempo
parado inclui carregar o modelo (~0,7 s na GPU).

</details>

<details>
<summary><b>"A GPU falhou; este ditado foi transcrito na CPU"</b></summary>

O motor local caiu na GPU (driver, memória cheia) e o surr repetiu o mesmo
áudio no processador. Nada se perdeu. Se acontecer sempre, escolha o
**Processador** como acelerador, ou um modelo menor.

</details>

<details>
<summary><b>O pós-processamento demora ou diz "Colado sem refinar"</b></summary>

O LLM não respondeu a tempo, recusou ou devolveu algo estranho; o surr colou o
texto original. Modelos locais que "pensam" antes de responder (como o
`qwen3`) levam dezenas de segundos: aumente o prazo em
**Pós-processamento** ou use um modelo sem raciocínio. Use **Testar com o que está na tela** na mesma
página para ver o antes, o depois e a latência.

Com o Ollama, três casos comuns, explicados em
[Qual modelo local usar](#-qual-modelo-local-usar): o modelo é do tipo que
pensa sempre (o `qwen3` de 2025); o ditado passou de ~4 minutos e não coube
nos 4096 tokens de contexto; ou, só com processador, o modelo tinha saído da
memória e carregar passou do prazo.

</details>

<details>
<summary><b>Um arquivo não abre para transcrever</b></summary>

Instale o `ffmpeg`: é o plano B para formatos que o Qt não decodifica. O surr
o chama com prazo e sem shell.

</details>

<details>
<summary><b>Num terminal, o <code>Ctrl+V</code> não cola</b></summary>

Terminais usam `Ctrl+Shift+V`. Ligue **Configurações → Colagem → Usar Ctrl+Shift+V (colagem em terminais)**.

</details>

<details>
<summary><b>Quero ver o que está acontecendo (modo de depuração)</b></summary>

```bash
QT_LOGGING_RULES="surr.*.debug=true" surr
```

Categorias: `surr.app`, `surr.audio`, `surr.net`, `surr.portal`,
`surr.shortcut`, `surr.inject`, `surr.ui` e, desde a 0.2, `surr.engine`,
`surr.text` e `surr.store`. O log **nunca** registra o texto
ditado, o áudio, as chaves de API nem os tokens. Para manter o áudio gravado,
ligue **Configurações → Aplicativo → Modo de depuração: manter os arquivos de áudio**.

Ferramentas de diagnóstico:

```bash
surr --preview                     # mostra os estados da cápsula, sem gravar nem gastar API
surr --preview --capsule-style neon --capsule-size large --capsule-position top
                                   # experimenta um estilo sem mudar nada (cor: --capsule-color '#1fd1c1';
                                   # tema: --capsule-theme light ou dark)
./build/bin/surr-probe             # o portal avisa quando a tecla é solta?
./build/bin/surr-probe-audio       # grava 3 s e valida o WAV
./build/bin/surr-probe-paste       # cadeia completa: sessão → clipboard → Ctrl+V
./build/bin/surr-probe-transcribe <arquivo.wav> [groq|cepify|local]
./build/bin/surr-probe-models      # catálogo e estado de cada modelo
./build/bin/surr-probe-history     # quantos registros e o último (sem o texto)
./build/bin/surr-probe-llm --provider ollama --model gemma4:12b-it-qat --text "teste"
./build/bin/surr-probe-llm --provider ollama --model gemma4:12b-it-qat --eval tools/eval/dictation.json --show
                                   # os 53 casos da medição dos modelos locais
./build/bin/surr-engine --devices  # placas de vídeo que o motor enxerga

# vê o atalho chegando, de fora do app
dbus-monitor --session "type='signal',interface='org.freedesktop.portal.GlobalShortcuts'"
```

</details>

---

## 🧪 Testes

```bash
ctest --test-dir build --output-on-failure
```

Cobrem a máquina de estados (todas as corridas de apertar/soltar), o
cabeçalho do WAV, a conversão de PCM contra formatos reais de microfone, o
parsing das respostas dos dois serviços, as mensagens de erro HTTP e a
resolução de proxy. Desde a 0.2, também o protocolo do motor (com um motor
falso que trava, cai e responde lixo, e o motor de verdade com clipes do
FLEURS), o download retomável, o histórico, as etapas de texto, os dois
dialetos de LLM contra um servidor simulado, a decodificação de 9 formatos e o
menu da bandeja. Desde a 0.4, cada estilo da cápsula em cada fase (sem nenhum
aviso do QML) e a janela dela: ela cresce com o tamanho escolhido sem mudar a
distância da borda da tela, e só muda de tamanho escondida.

Para criar ou ajustar um estilo sem compilar nada, o laboratório renderiza
todas as fases em PNG, na pasta atual, direto do código-fonte:

```bash
QT_QPA_PLATFORM=offscreen build/bin/surr-qmltest \
    -input tools/capsules/tst_lab.qml Lab::test_style:aurora
```

Ponta a ponta, sem humano e sem mexer no surr em uso: `tools/e2e/dictation.sh`
sobe uma instância de teste isolada, monta um microfone virtual, "fala" um clipe
e confere o texto do histórico.

<details>
<summary><b>Rodando sem sessão gráfica (CI, contêiner, SSH)</b></summary>

A maioria roda em qualquer lugar. Os que linkam a parte gráfica (`settings`,
`traymenu`, `historymodel`) precisam de um plugin gráfico do Qt, e o
`offscreen` resolve:

```bash
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

O `appstreamtest` vem do ECM e valida o metainfo **já instalado**, não o do
repositório. Ao mexer no metainfo:

```bash
appstreamcli validate --no-net data/br.com.cepify.Surr.metainfo.xml
cmake --install build && ctest --test-dir build -R appstreamtest
```

</details>

---

<div align="center">

**Licença** [GPL-3.0-or-later](LICENSE) · Feito com ☕ por
[Daniel Freitas](https://github.com/DanielFreitasDev) para quem dita mais do
que digita.

</div>
