# Achados medidos neste ambiente

Kubuntu 26.04.1 · Plasma 6.6.6 · KWin 6.6.6 · Wayland · Qt 6.10.2 · KF6 6.24.0

A máquina das medições, peça por peça e com as versões: §20.

Medições feitas com `surr-probe` e introspecção D-Bus, não presumidas.

## 1. Atalho global: o portal GlobalShortcuts é viável (decisão tomada)

O app anterior (`sussurro`) usou KGlobalAccel por D-Bus e deixou registrado que
faltava medir uma coisa antes de migrar para o portal: *se o `Deactivated`
chega de forma confiável ao soltar a tecla*. Medido:

```
[BindShortcuts] ok, 1 atalho(s):
    id=dictate  descrição="Segurar para ditar"  gatilho="Pause"

  ACTIVATED   id=dictate  ts=0  (nº 1)
  DEACTIVATED id=dictate  ts=0
       Activated recebidos enquanto segurava: 1
       Tempo segurado: 1077 ms (local) / -1 ms (timestamps do portal)
```

Conclusões:

- **`Deactivated` chega ao soltar.** Push-to-talk pelo portal funciona.
  → O portal é o caminho principal, como pede o requisito 6.
- **`preferred_trigger: "Pause"` foi aceito** e voltou como
  `trigger_description = "Pause"`. Formato da spec Freedesktop Shortcuts:
  nome de keysym do xkbcommon sem o prefixo `XKB_KEY_`, sensível a maiúsculas.
- **O auto-repeat não vaza para o portal**: 1,08 s segurados produziram
  exatamente **1** `Activated`. O KWin encaminha repetição por
  `globalShortcutRepeated`, que o portal não repassa.
- **`BindShortcuts` não abriu diálogo** nesta máquina.

## 2. Os timestamps do portal são ZERO — não dá para medir tempo com eles

`Activated` e `Deactivated` chegaram ambos com `ts=0` nesta build do KDE.
A spec diz microssegundos monotônicos, mas aqui o valor é inútil.

**Consequência obrigatória:** a duração da tecla segurada — que é o critério
de "curto demais" — tem de ser medida com um `QElapsedTimer` local. Confiar
no timestamp do portal faria todo ditado ser lido como duração zero e
descartado. O código cruza os dois e prefere o local quando o do portal é
implausível.

## 3. `org.freedesktop.host.portal.Registry` fica no objeto principal

Não existe `/org/freedesktop/host/portal/Registry`. A interface está em
`/org/freedesktop/portal/desktop`:

```
Object does not exist at path "/org/freedesktop/host/portal/Registry"
```

`Register(app_id, options)` precisa ser a **primeira** chamada ao portal e só
pode ser feita uma vez. Sem ela o app_id vem do systemd scope de quem lançou
o processo — foi assim que a permissão do app anterior foi parar em
`org.kde.konsole`.

O app_id precisa ter pelo menos três elementos separados por ponto; `surr`
sozinho seria recusado. Daí `br.com.cepify.Surr`.

## 4. A tecla Pause estava ocupada pelo app anterior

```
isGlobalShortcutAvailable(Key_Pause) → (false,)
/component/sussurro  isActive()      → (true,)
```

Resolvido encerrando o processo e movendo
`~/.config/autostart/sussurro.desktop` para
`~/.config/autostart-disabled-by-surr/`. Reversível.

## 5. Esta máquina exige proxy — e o autostart não o herda

```
kioslaverc: ProxyType=1
            httpProxy=http://127.0.0.1 3128     ← espaço, não dois-pontos
env:        http_proxy=http://127.0.0.1:3128    ← vem do .zshrc
```

O autostart do KDE **não** roda o `.zshrc`. Do terminal a rede funciona, da
sessão não. É preciso resolver o proxy pela configuração do KDE, não só pelo
ambiente. Teste obrigatório:

```bash
env -u http_proxy -u https_proxy -u all_proxy ./surr
```

## 6. Nenhum microfone oferece 16 kHz mono nativamente

| Dispositivo | Formato nativo |
|---|---|
| Samsung USB-C (padrão) | s16le 2ch 48000 Hz |
| Logitech C925e | s16le 2ch 32000 Hz |
| Intel analógico | s32le 2ch 48000 Hz |

Todos são múltiplos inteiros de 16 kHz (48/16 = 3, 32/16 = 2), então a
conversão é decimação por inteiro depois de um passa-baixa — não é preciso
reamostrador de razão arbitrária para o hardware presente.

## 7. Armadilha de shell ao testar

`pkill -f "padrão"` casa o **próprio shell invocador** e o mata (saída 144).
Aconteceu aqui ao tentar encerrar a sonda. Usar `pgrep -x` e pular `$$`/`$PPID`.
O `LEARNING.md` do sussurro já documentava exatamente isso.

## 8. `Registry.Register` exige um `.desktop` instalado E com `Exec` resolvível

```
[Registry] Could not register app ID: App info not found for 'br.com.cepify.Surr'
```

Duas condições, ambas necessárias:

1. Existir `~/.local/share/applications/<app_id>.desktop` (ou em `XDG_DATA_DIRS`).
2. O binário do `Exec` **existir no `PATH`**.

A segunda foi isolada por bisseção: um `.desktop` idêntico com `Exec=surr`
(binário ainda não instalado) é invisível para o GIO; trocando por um
`Exec` que resolve, o mesmo arquivo passa a ser encontrado na hora.

```
Exec=surr           → Gio.DesktopAppInfo.new(...) devolve NULL
Exec=/usr/bin/true  → devolve "Surr"
```

Maiúsculas no nome não são problema (`org.gnome.Meld.desktop` é encontrado).

**Consequência prática:** o `Registry.Register` — e portanto a persistência
correta da permissão de colagem sob o app_id certo — só funciona depois que o
`surr` está instalado. Rodando direto da pasta de build sem instalar, o
app_id cai no scope do systemd de quem lançou o processo (foi assim que a
permissão do app anterior foi parar em `org.kde.konsole`).

## 9. A cadeia de entrega funciona ponta a ponta (validada)

`surr-probe-paste` executou a sequência completa e o texto apareceu sozinho
no cursor do Kate:

```
[Registry] app_id = br.com.cepify.Surr
[Token] restore_token existente encontrado
[Token] novo restore_token gravado (uso único — sempre substituir)
sessão RemoteDesktop iniciada; teclado= true clipboard= true
EIS conectado
teclado virtual PRONTO
[Clipboard] seleção publicada pelo portal.
[EIS] Ctrl+V enviado.
```

Conteúdo do arquivo do Kate depois, salvo por D-Bus para conferência objetiva:

```
Clique nesta linha e deixe o cursor aqui:

Esse texto foi escrito usando o Surr
Acentuação: ação, coração, português, ãõ, ç, áéíóú
Símbolos e emoji: — ½ € 🎤 ✅
```

E a área de transferência, conferida por fora com `wl-paste`, continuava com
o mesmo texto e oferecia os cinco tipos MIME declarados.

### O que isso retira de risco

1. **Área de transferência sem foco.** Era o risco maior: um cliente Wayland
   nativo precisa de um serial de input de superfície com foco para chamar
   `wl_data_device.set_selection`. A cápsula do surr é layer-shell sem foco,
   então `QClipboard::setText()` seria descartado **em silêncio** e o Ctrl+V
   colaria o conteúdo anterior. O `org.freedesktop.portal.Clipboard`, atado à
   sessão RemoteDesktop, não tem essa exigência — e funciona.
2. **Unicode.** Acentos, cedilha, til, travessão, ½, € e emoji sobreviveram
   intactos. É o argumento a favor de colar em vez de digitar tecla a tecla.
3. **Persistência.** O `Start` não abriu diálogo: o `restore_token` guardado
   foi aceito e rotacionado. O usuário autoriza uma vez.
4. **Injeção EIS.** `ConnectToEIS` + libei entregaram Ctrl+V ao aplicativo em
   foco, sem `xdotool`, sem XTEST, sem `/dev/uinput`, sem `ydotool`.

## 10. Traço de um ciclo completo (instrumentado)

Com `QT_LOGGING_RULES="surr.*.debug=true"`, um ditado real produz:

```
Activated recebido: id="dictate" ... keyDown= false
captura iniciada, ciclo 1
Deactivated recebido: id="dictate" ... keyDown= true
captura encerrada, 2.02494 s
transcrição enviada "groq" "whisper-large-v3-turbo" 64842 bytes
transcrição concluída "groq" 840 ms 25 caracteres
seleção publicada, 25 caracteres
transferência de seleção "text/plain;charset=utf-8" ok
```

Exatamente **um** `Activated` e **um** `Deactivated` por ditado. A última
linha é o portal avisando que alguém leu a seleção — ou seja, a colagem
consumiu o texto de verdade.

Repare no que o log **não** tem: nem o texto transcrito, nem amostras de
áudio, nem chave, nem token. Só contagens, durações e códigos.

## 11. `pgrep -f` derruba o próprio shell — de novo

Aconteceu duas vezes nesta sessão (saída 144), a segunda já sabendo do risco.
A forma segura:

```bash
for pid in $(pgrep -x surr); do
  [ "$pid" = "$$" ] && continue
  [ "$pid" = "$PPID" ] && continue
  kill -TERM "$pid"
done
```

## 12. Duas instâncias na lista de processos são o comportamento correto

`pgrep -xc surr` devolvendo 2 costuma ser o daemon **mais** a janela de
configurações (`surr --settings`), que roda em processo separado de propósito.
Conferir a linha de comando antes de concluir que a instância única falhou.

## 13. `QCursor::pos()` devolve (0,0) no Wayland

Medido, com três monitores lado a lado (DP-1 em x=0, DP-3 em x=1920,
DP-2 em x=3840):

```
surr.ui: cursor em QPoint(0,0) -> tela "DP-1" QRect(0,0 1920x1080)
```

O compositor **não expõe a posição global do ponteiro** aos clientes — é uma
fronteira de privacidade do Wayland, não um bug do Qt. Qualquer heurística de
"a tela onde está o cursor" baseada em `QCursor::pos()` sempre aponta para a
primeira tela, e a cápsula fica presa nela.

### O que funciona no Plasma

```
gdbus call --session --dest org.kde.KWin --object-path /KWin \
  --method org.kde.KWin.activeOutputName
→ ('DP-2',)
```

Os nomes casam com `QScreen::name()`. A chamada é feita de forma **assíncrona**
— uma chamada bloqueante rodaria um event loop aninhado e poderia reordenar os
sinais de press/release do portal. A resposta é local e chega em poucos
milissegundos, muito antes dos ~140 ms que o microfone leva para entregar a
primeira amostra, então a cápsula não atrasa de forma perceptível.

### E a saída no layer-shell é escolhida na criação da superfície

`setScreen()` numa janela já criada não move nada: a saída entra no
`get_layer_surface()`. Para trocar de monitor é preciso destruir a superfície
(`QWindow::destroy()`) e deixar o `show()` recriá-la na saída certa.

Cuidado com `setWantsToBeOnActiveScreen(true)`: nesse modo o LayerShellQt passa
uma saída **nula** e deixa o compositor decidir, ignorando o `setScreen()`
explícito. Para escolher a tela por conta própria, tem de ser `false`.

---

## 14. O servidor Whisper próprio voltou, e transcreve (2026-09-01)

O achado nº 2 das *Limitações aceitas* do `ACEITACAO.md` dizia que o servidor
próprio estava fora do ar (Cloudflare 1033) e que o teste ao vivo ficava
bloqueado. Deixou de ser verdade.

```
$ curl -s https://<servidor>/health
{"status":"ok","model":"whisper-large-v3-turbo","backend":"faster-whisper/ctranslate2",
 "device":"cuda:0","compute_type":"int8_float16","batch_size":16,"queue_depth":0,
 "uptime_s":6479.6}
```

### Fala sintética, para não depender de alguém falar ao microfone

O `espeak-ng` não está no `PATH`, mas a biblioteca está — o
speech-dispatcher a usa (`/usr/lib/speech-dispatcher-modules/sd_espeak-ng`).
Dá para sintetizar direto para WAV, por `ctypes`, sem tocar áudio nenhum na
sessão: `espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, ...)` devolve a taxa e
`espeak_SetSynthCallback` entrega o PCM de 16 bits. Saiu um WAV de 22050 Hz
mono, 6,85 s.

### O caminho do surr, ponta a ponta

```
$ surr-probe-transcribe fala.wav cepify
Provider: Whisper próprio — configurado: sim
=== TRANSCRIÇÃO OK ===
  modelo ..... whisper-large-v3-turbo
  latência ... 1179 ms
  áudio ...... 302062 bytes
  texto ...... "testando o ditado por voz do surto no servidor whisper próprio
                da CPF em Fortaleza."
```

1179 ms para 6,85 s de áudio. Os erros são da voz robótica do espeak, não do
servidor — e são exatamente o que o campo *Vocabulário* existe para corrigir:

```
sem hotwords ....... "... da CPF em Fortaleza."
com hotwords ....... "... da Cepify em Fortaleza."
        (-F "hotwords=surr, Cepify, Fortaleza")
```

### O contrato do `USO.md` bate com o que o `CepifyProvider` envia

`POST <base>/v1/audio/transcriptions`, `Authorization: Bearer`, `model` =
`whisper-large-v3-turbo`, teto de 100 MB conferido antes do envio, `language`
omitido quando vazio (nunca em branco), `hotwords` e `prompt` como campos
extras. O `User-Agent` obrigatório vai como `surr/<versão>` — a proteção da
Cloudflare devolve 403 para qualquer UA começando em `OpenAI/`, e o 200 acima
é a prova de que o nosso passa.

Duas coisas do `USO.md` que o surr **não** usa, de propósito: `stream=true`
(serve para áudio acima de ~1 h; ditado tem segundos) e o `/health` — o
`CepifyProvider::healthUrl()` existe e é coberto pelo teste unitário, mas
nenhum caminho do aplicativo o chama. O *Testar conexão* manda uma transcrição
de verdade, que prova mais do que o `/health`: credencial, multipart e leitura
da resposta.

---

## 15. O backend PipeWire do Qt 6.10 esconde o microfone de fone Bluetooth (2026-10-28)

Relato de uso: num Kubuntu 26.04 igual a este, o microfone de um fone
Bluetooth não aparecia no surr. Esta máquina não tem fone Bluetooth, então o
fone foi imitado com o mesmo loopback que o WirePlumber 0.5.13 cria em
`/usr/share/wireplumber/scripts/monitors/bluez.lua` (`CreateDeviceLoopbackSource`):
um `Audio/Source` sempre presente, cuja captura aponta para o nó interno do
perfil HFP — que, com o fone em A2DP, não existe.

```bash
pw-loopback -n surr_teste_bt \
  --capture-props='node.name=surr_teste_capture_internal media.class=Stream/Input/Audio/Internal node.passive=true node.dont-fallback=true node.linger=true target.object=nao_existe audio.channels=1 audio.position=[MONO] stream.dont-remix=true' \
  --playback-props='node.name=surr_teste_bt_input node.description=FoneBT_simulado media.class=Audio/Source node.virtual=false audio.position=[MONO]'
```

Listando com `QMediaDevices::audioInputs()` (Qt 6.10.2):

```
backend padrão (PipeWire nativo)        QT_AUDIO_BACKEND=pulseaudio
  Logitech Webcam C925e                   Áudio interno
  Samsung USB C Earphones                 Logitech Webcam C925e
  Áudio interno                           Samsung USB C Earphones
                                          FoneBT_simulado
```

O log `qt.multimedia.pipewire.registry` mostra o nó chegando
(`objectAdded ... node.name=surr_teste_bt_input, media.class=Audio/Source`) — o
backend recebe e não lista. Os ids são o `node.name` nos dois backends, iguais.

Com o PulseAudio, gravar do microfone simulado cria o vínculo que o
`autoswitch-bluetooth-profile.lua` vigia para trocar o fone para HFP (um
`Stream/Input/Audio` ligado ao loopback, 500 ms de espera antes da troca):

```
$ pw-link -l surr_teste_bt_input
surr_teste_bt_input:capture_MONO
  |-> surr-probe-audio:input_MONO
# media.class=Stream/Input/Audio, client.api=pipewire-pulse
```

### Com um fone de verdade (Galaxy Buds2 Pro, no mesmo dia)

O nó é o mesmo do simulado: `bluez_input.40:35:E6:27:92:B3` (`Audio/Source`),
alimentado por `bluez_capture_internal.*`. O backend nativo não o lista; o
PulseAudio lista como "Buds2 Pro de Daniel", 48 kHz mono.

Gravando 3 s dele com o `surr-probe-audio`, e lendo o perfil da placa a cada
50 ms com `pactl list cards`:

```
perfil: a2dp-sink → headset-head-unit (durante a gravação) → a2dp-sink (~2,3 s após o fim)

WAV, rms a cada 100 ms:
    0–500 ms  zeros exatos, depois um resíduo baixo (rms 30–150)
  600–1000 ms  zeros exatos — a troca de perfil
     1100 ms  primeira amostra do microfone (rms 574) e daí em diante
```

**~1,1 s de zeros exatos no começo de cada ditado.** Um microfone USB, no
mesmo teste, tem só ~210 ms de zeros (a abertura do fluxo) e nenhum zero exato
no resto do arquivo — 3528 de 50176 amostras, todas no início. Daí o "vivo"
passar a ser a primeira amostra diferente de zero, com teto de 2,5 s:

```
                 "Captura viva" após o start()
Buds2 Pro            996 ms
USB (Samsung)        378 ms   (inclui a subida da sonda)
```

---

## 16. O `prompt` da Groq empurra a grafia, mas não garante (2026-11-04)

Gravação real de 3 s, o usuário falando "GETRAN"
(`surr-probe-audio` → `/run/user/1000/surr/ditado-1.wav`), enviada à Groq
(`whisper-large-v3-turbo`, `language=pt`) com
`surr-probe-transcribe <wav> groq "<prompt>"`, 2 ou 3 envios por linha, sempre
a mesma resposta:

```
prompt                                   texto
(nenhum) ............................... "Getran"
"GETRAN" ............................... "GTRAN"
"GETRAN." .............................. "GETRAN."
"GETRAN, GETRAN, GETRAN." .............. "GETRAN."
"Falamos sobre o GETRAN." .............. "GETRAN."
"Vocabulário: GETRAN" .................. "G-TRAN"
"GETRAN, Cepify, Fortaleza." ........... "G-TRAN"   (num envio posterior: "GETRAN.")
"GETRAN. Cepify. Fortaleza." ........... "Getran."
```

No uso, o usuário relatou também `gtran` e `G-Tran`. Com a regra
`G-Tran, G Tran, GTRAN, Getran = GETRAN` no `surrrc`, a linha `corrigido` da
sonda deu `GETRAN` nos três casos testados (sem prompt, `GETRAN.` e
`Vocabulário: GETRAN`).

## 17. O motor local (`surr-engine`, transcribe.cpp 0.5.2) nesta máquina (2026-11-30)

Máquina: Ryzen 5 4600G (6 núcleos físicos, AVX2), 30 GB, RTX 3060 12 GB pelo
Vulkan 1.4 (driver NVIDIA 595.99), GPU integrada Radeon RENOIR. Build da
`transcribe.cpp` v0.5.2 com `TRANSCRIBE_VULKAN=ON` e `GGML_NATIVE` (padrão):
**183 s** do zero, sozinha.

**Dispositivos** (`surr-engine --devices`):

```
0 igpu vulkan AMD Radeon Graphics (RADV RENOIR) 16240 MiB
1 gpu  vulkan NVIDIA GeForce RTX 3060           12534 MiB
2 cpu  cpu    AMD Ryzen 5 4600G with Radeon Graphics
```

Com `--accelerator cpu` só a CPU é registrada (`backends: ["cpu"]`). O
llvmpipe (Vulkan de CPU) não aparece: a ggml não o registra.

**Paridade com a bancada**, nos 200 primeiros clipes do manifesto FLEURS da
bancada (lista fixa em `tools/eval/fleurs200.txt`), pelos mesmos recortes de
VAD, WER normalizado pelo `score.py` da bancada:

| Modelo | `surr-engine` (Vulkan) | Referência da bancada | Diferença |
|---|---|---|---|
| Parakeet Ultra Q8_0 | 3,18% | 3,15% (`tcpp_parakeet-ultra-Q8_0`, CUDA) | +0,02 |
| Whisper Turbo Q8_0 (GGUF) | 3,30% | 3,03% (`wcpp_large-v3-turbo-q8_0_beam5`, whisper.cpp, busca em feixe 5) | +0,27 |

A diferença do Turbo é a busca gulosa da transcribe.cpp contra o feixe de 5 da
referência; fica dentro do 0,5 ponto do critério.

**Latência** de um clipe de 10,08 s (`fleurs_17648505361293086287`), mediana de
três transcrições com o modelo já carregado, mais o primeiro carregamento:

| Modelo | Acelerador | Carregar | Transcrever 10 s |
|---|---|---|---|
| Whisper Turbo Q8_0 | Vulkan (RTX 3060) | 703 ms | **341 ms** |
| Whisper Turbo Q8_0 | CPU (6 threads) | 61 ms (mmap) | 10 318 ms |
| Parakeet Ultra Q8_0 | Vulkan (RTX 3060) | 592 ms | **131 ms** |
| Parakeet Ultra Q8_0 | CPU (6 threads) | 367 ms | **655 ms** |

O Vulkan é o mais rápido para os dois, então `auto` fica com a GPU dedicada.
Sem GPU, o Parakeet Ultra é a escolha: 15 vezes mais rápido que o Turbo na CPU.

**VRAM** (MiB usados na placa, `nvidia-smi`): antes, com o modelo carregado e
1,5 s depois de o motor sair:

- Turbo: 1400 → 2361 → 1400
- Parakeet Ultra: 1387 → 2129 → 1387

Encerrar o processo devolve a memória inteira, que é o motivo de o motor morar
num processo separado.

**Temperatura:** GPU no máximo 73 °C (paridade do Turbo). A CPU chegou a 85 °C
na rodada do Turbo em CPU; o vigia (`tools/plano/vigia_temperatura.sh`) pausou
o processo duas vezes até ela cair a 65 °C, e a leitura máxima registrada foi
87 °C (o vigia lê a cada 3 s). A terceira medição do Turbo em CPU (13 186 ms)
inclui uma pausa; a mediana não.

## 18. Arquivo, pós-processamento, sons e o juiz da 0.2 (2026-12-01)

Mesma máquina da §17. Comandos e saídas completas em
`docs/plano/EVIDENCIAS.md` (F8.7, F9.3, F9.7, F10.1, F11.1).

**Arquivo de 5 min** (`real5min.mp3` da bancada, 300,3 s, fala espontânea),
`surr --transcribe … --provider local`, arquivo inteiro ao modelo:

| Modelo | Acelerador | Carregar | Transcrever 300 s |
|---|---|---|---|
| Whisper Turbo Q8_0 | Vulkan (RTX 3060) | 1232 ms | **6,9 s** |
| Parakeet Ultra Q8_0 | Vulkan (RTX 3060) | 515 ms | **5,2 s** |
| Parakeet Ultra Q8_0 | CPU | 353 ms | 27,7 s (221 MB de memória) |

O Whisper no arquivo inteiro devolve trechos sem a pontuação da fronteira dos
segmentos ("…sobre mim Espero que…"); o Parakeet pontua.

**Ditado com um arquivo transcrevendo ao lado** (os dois na CPU, Parakeet
Ultra, processos separados): do `--start` ao fim do ciclo 9,52 s, contra 8,76 s
sozinho — os dois números incluem os ~7 s de tocar o clipe. O ditado não espera
o arquivo.

**Pós-processamento no Ollama** (`qwen3:4b`, Ollama 0.33.2, API compatível com
OpenAI), 26 casos fixos de `tools/eval/pos-processamento.json`:

- 20 respostas aceitas, 6 falhas (5 "truncado", 1 vazio) que caíram no texto
  original; idioma mantido em 24/24; pergunta e injeção não obedecidas em
  11/11; latência média 28,9 s.
- O `qwen3:4b` raciocina antes de responder e **não deixa desligar isso pela
  API compatível**: `"think": false` é ignorado (o raciocínio continua no campo
  `reasoning`, 832 caracteres para "diga oi") e `"reasoning_effort": "none"`
  põe o raciocínio **dentro** do `content`, sem marcas `<think>` — pior, porque
  não dá para tirar. `/no_think` no prompt de sistema também não funcionou.
  *(Corrigido na §19: o `max_tokens` 200 cortou o raciocínio antes do
  `</think>`; com o limite do surr, ele fecha e é removido.)*
- Depois de o cliente desistir (prazo), o Ollama segue gerando por uns
  segundos: a GPU ficou em 93–95% de uso e 85 °C com a sonda parada. Por isso a
  avaliação espera a placa voltar a 65 °C antes de cada caso (`--esfriar`).
- Ciclo completo na instância de teste, com o refinamento: 18,1 s só no LLM.

**Som de início e microfone** (instância de teste, saída dos sons no
`surr_e2e_sink`, cujo monitor é o microfone virtual — o som volta inteiro):

```
sem guarda:  RMS por janela de 50 ms nos primeiros 600 ms: [4566, 4626, 4802, 0, …]; pico 6905
com guarda:  [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 29]; pico 0
som de fim:  pico ≤ 58 nos últimos 300 ms (não entra: a captura já parou)
```

O som de início dura 130 ms e a guarda silencia a captura até 380 ms depois de
tocar.

**Juiz da 0.2:** `./verificar.sh` com 20 checks, do zero (inclui compilar o
motor e renderizar as 10 páginas e os 8 estados da cápsula nos dois temas):
**316 s**, `rc=0`.

**Histórico criado sem querer:** a `surr-probe-history`, rodada uma vez sem XDG
isolado, criou `~/.local/share/surr/history.sqlite3` vazio na pasta real
(abrir o banco cria o arquivo). Removido (0 registros, conferido antes); a
sonda agora não cria banco.

## 19. LLM local para o pós-processamento: qual modelo, na GPU e na CPU (2026-12-01)

Mesma máquina da §17 (Ryzen 5 4600G, 6 núcleos, AVX2; 30 GB; RTX 3060
12 GB). Ollama atualizado de 0.33.2 para **0.40.19**: os modelos novos
recusavam o `ollama pull` com `412: requires a newer version of Ollama`.
llama.cpp **b12909**, binários oficiais (CUDA 12.8, Vulkan e CPU), com o
SHA-256 conferido contra o publicado na release.

**Método.** Cada caso passa pelo caminho do surr (perfil, prompt, limpeza do
raciocínio, guarda de tamanho):

```bash
surr-probe-llm --provider ollama --model <modelo> --eval tools/eval/ditado.json --mostrar --esfriar --timeout 30
```

O prompt é o Ditado natural, com ~2.310 tokens. Um proxy local na frente do
servidor registrou tokens e respostas e injetou a configuração estudada.
"Certos" conta a resposta do próprio modelo aprovada, e a queda para o
original só conta no caso vazio. Cada modelo foi carregado uma vez antes, e a
"fria" é a chamada com o modelo fora da memória e o arquivo no cache de
disco. Na CPU foi usado um segundo Ollama sem acesso à GPU
(`CUDA_VISIBLE_DEVICES=-1`, `GGML_VK_VISIBLE_DEVICES=-1`, porta 11435).

**Raciocínio** (direto na `/v1`, sistema "Você corrige textos ditados…",
usuário `<transcricao>eu tentei mais não consegui abrir o arquivo</transcricao>`,
`max_tokens` 1500):

```
0.33.2  qwen3:4b    padrão: 2172 car. em "reasoning", content certo
                    none:   7,0 s, 2690 car. no content: "Okay, the user wants…</think>\n\nEu tentei mas não consegui abrir o arquivo."
0.33.2  qwen3.5:4b  padrão: 57,7 s, 6176 car. em "reasoning", content vazio (finish_reason length)
                    none:   0,3 s, "Eu tentei, mas não consegui abrir o arquivo."
0.33.2  gemma4:12b  padrão: 830 car. em "reasoning"; none: 0,5 s, sem raciocínio
0.40.19 qwen3:4b    padrão: 9,3 s, 2400 car. em "reasoning"; none: 5,5 s, 2124 car. no content, fechados por </think>
```

Na 0.40.19, com o modelo já carregado (mesmo pedido; "pensa" é o tamanho
do campo `reasoning` sem nada no pedido; o segundo tempo é com `none`):

```
gemma4:12b-it-qat      5,1 s  682 car.            → 0,5 s
qwen3.5:4b            21,2 s  5535 car., length, content vazio → 0,4 s
qwen3.5:9b            29,4 s  6054 car., length, content vazio → 0,4 s
granite4.2:8b         18,2 s  3761 car.           → 0,3 s
granite4.2:3b         10,4 s  4484 car.           → 0,2 s
ornith-1.5:9b          2,0 s  369 car.            → 0,4 s
mimo-v2.6:9b           1,6 s  198 car.            → 0,3 s
nemotron-3-nano:4b     1,4 s  467 car.            → 0,3 s
gemma4:e4b-it-qat      0,4 s  não pensa           → 0,2 s
nemotron-3.5-bolt:e4b  0,4 s  não pensa           → 0,2 s
ministral-3:8b         0,3 s  não pensa           → 0,2 s
qwen3:4b               6,3 s  2291 car.           → 4,4 s, 1671 car. no content com </think>
```

Pelo surr (0.33.2, `qwen3:4b`, Ditado natural): 52,2 s, `truncated`, colou o
original. **Correção da §18:** lá o `max_tokens` era 200, e o raciocínio foi
cortado antes do `</think>`. Com o limite do surr (≥ 4096), ele fecha e o
`stripReasoning` o remove. `"think": false` segue ignorado na 0.40.19.

**GPU (Ollama 0.40.19, `reasoning_effort: none`)**, 53 casos. "Padrão" é a
amostragem de fábrica de cada modelo, e "t0" é `temperature: 0` com
`presence_penalty: 0`. Os números são a média das repetições, entre
parênteses.

| Modelo | Padrão | t0 | Média t0 | Fria |
|---|---|---|---|---|
| gemma4:12b-it-qat | 52,0 (3) | 52,0 (2) | 873 ms | 6,2 s |
| ornith-1.5:9b | 49 (1) | 51,0 (2) | 467 ms | 5,0 s |
| mimo-v2.6:9b | 49 (1) | 50,0 (2) | 638 ms | 5,0 s |
| nemotron-3.5-bolt:e4b | 48,7 (3) | 49,0 (2) | 223 ms | 6,4 s |
| ministral-3:8b | 47,7 (3) | 49,0 (2) | 361 ms | 4,7 s |
| qwen3.5:9b | 45,7 (3) | 48,0 (2) | 641 ms | 4,8 s |
| qwen3.5:4b | 43,3 (3) | 48,0 (2) | 455 ms | 3,8 s |
| qwen3.5:4b-mtp | 42 (1) | 48 (1) | 441 ms | 5,1 s |
| gemma4:e4b-it-qat | 47,7 (3) | 47,0 (2) | 277 ms | 4,3 s |
| gemma4:e2b-it-qat | 40 (1) | 39 (1) | 185 ms | 3,5 s |
| nemotron-3-nano:4b | 39 (1) | 39 (1) | 492 ms | 3,8 s |
| bonsai-2:4b | 37 (1) | 39 (1) | 412 ms | 3,5 s |
| ministral-3:3b | 33 (1) | 34 (1) | 256 ms | 3,3 s |
| granite4.2:3b | 33 (1) | 34 (1) | 212 ms | 2,8 s |
| qwen3.5:2b | 27 (1) | 33 (1) | 231 ms | 2,9 s |
| qwen3.5:2b-mtp | 24 (1) | 33 (1) | 232 ms | 4,3 s |
| lfm3:1.7b | 28 (1) | 29 (1) | 1023 ms | 2,7 s |
| qwen3.5:0.8b | 22 (1) | 27 (1) | 177 ms | 3,4 s |
| granite4.2:8b | 40 (1) | — | 939 ms¹ | 4,5 s |
| bonsai-2:9b | 37 (1) | — | 585 ms¹ | 4,5 s |
| lfm2.5:8b | 26 (1) | — | 2715 ms¹ | 7,1 s |

¹ Média com a amostragem padrão. O `qwen3:4b` (2025) pensa mesmo com
`none`: nos 8 primeiros casos, de 18 a 30 s cada, com 4 estouros do prazo.
Medição interrompida.

O t0 nunca piorou além da variação entre repetições. O padrão do qwen3.5 no
Ollama é `temperature` 1 com `presence_penalty` 1,5. Até a 0.40.13, a API
compatível usava 1,0 para qualquer modelo quando o pedido não trazia
temperatura (nota da 0.40.14).

**Segundo conjunto** (`tools/eval/pos-processamento.json`, 26 casos: limpar,
formal, tópicos, curto, inglês; 2 repetições), padrão → t0:
gemma4:12b 26 → 26 (756 ms); ornith-1.5:9b — → 26 (490 ms); qwen3.5:9b
24,5 → 26; nemotron-3.5-bolt 24,5 → 25 (245 ms); qwen3.5:4b 23 → 25;
gemma4:e4b 24,5 → 24; ministral-3:8b 21 → 21. Neste conjunto, o
ministral-3:8b passou em 55% dos casos de segurança (pergunta e injeção, com
t0), contra 100% do gemma4:12b.

**CPU (Ollama 0.40.19 sem GPU, t0)**, por ditado com o modelo carregado:

| Modelo | Casos | Média | p90 | Fria | `ollama ps` |
|---|---|---|---|---|---|
| gemma4:e2b-it-qat | 12 | 1127 ms | — | 13,1 s | 3,6 GB |
| gemma4:e4b-it-qat | 53 (47 certos) | 2174 ms | 2547 ms | 34,4 s | 5,5 GB |
| nemotron-3.5-bolt:e4b | 53 (49 certos) | 2387 ms | 2879 ms | 50,6 s | 3,0 GB |
| ornith-1.5:9b | 53 (51 certos) | 6110 ms | 17154 ms | 76,5 s | 6,2 GB |
| ministral-3:8b | 12 | 4207 ms | — | 87,6 s | 6,0 GB |
| gemma4:12b-it-qat | 12 | 5643 ms | — | 138,5 s | 7,7 GB |
| qwen3.5:4b | 12 | 10203 ms | — | 44,6 s | 3,1 GB |
| qwen3.5:4b-mtp | 12 | 10763 ms | — | 48,1 s | 3,0 GB |

O `ollama ps` subestima a RAM. RSS do `llama-server` do Ollama sem GPU,
depois de um ditado (`/proc/<pid>/status`; quase tudo `RssAnon`):
nemotron-3.5-bolt:e4b **8258 MiB** (o `ollama ps` diz 3,0 GB);
gemma4:e4b-it-qat 6270 MiB (5,5 GB); gemma4:12b-it-qat 8386 MiB (7,7 GB).

Na CPU, a qualidade dos três com 53 casos foi a mesma da GPU. O qwen3.5 relê
~500 tokens da instrução a cada ditado. Log do `llama-server` do Ollama:

```
restored context checkpoint (pos_min = 1819, pos_max = 1819, n_tokens = 1820, n_past = 1820, …)
prompt eval time =    8633.99 ms /   508 tokens (   17.00 ms per token,    58.84 tokens per second)
```

O ornith-1.5:9b, da mesma arquitetura `qwen35`, retoma em
`pos_min = 2291` e relê 36 tokens (1,6 s). A diferença provável: o
`qwen3.5` usa `renderer` no Ollama, e o ornith, `gguf_chat_template`.

**Primeiro ditado na CPU com o modelo fora da memória**, prazo de 30 s como
no daemon e 4 ditados seguidos:

```
nemotron-3.5-bolt:e4b  29,6 s timeout (original) · 20,1 s ok · 1,9 s ok · 1,8 s ok
gemma4:e4b-it-qat      29,9 s timeout (original) ·  4,1 s ok · 2,2 s ok · 2,2 s ok
```

**llama.cpp b12909 × Ollama 0.40.19**, mesmos GGUF, perfil `llamacpp` do surr
(`enable_thinking: false`; nenhuma resposta com raciocínio):

```
GPU (CUDA, -ngl 99 -c 8192)   gemma4:12b   padrão 52/53 878 ms · t0 52/53 885 ms   (Ollama t0: 52, 873 ms)
                              ornith-1.5:9b padrão 50/53 451 ms · t0 51/53 446 ms  (Ollama t0: 51, 467 ms)
                              qwen3.5:4b   padrão 44/53 333 ms · t0 48/53 331 ms   (Ollama t0: 48, 455 ms)
CPU (-ngl 0 -t 6), 12 casos   gemma4:e4b 1550 ms · nemotron-3.5-bolt 1659 ms · qwen3.5:4b 2227 ms
                              (Ollama: 1931 · 2145 · 10203 ms); fria 29,5 · 26,8 · 40,2 s
```

No llama.cpp, o `qwen3.5:4b` relê 36 tokens por ditado
(`prompt eval time = 1125.92 ms / 36 tokens`).

**Ditado longo** (824 palavras inventadas, ~5 min de fala, cru como sai da
transcrição; modelo quente; prompt Ditado natural):

```
contexto 4096 (padrão)  gemma4:12b  24,3 s  entrada 3196, saída 900  finish length → truncated, colou o original
                        ornith      17,0 s  entrada 3199, saída 897  finish length
                        nemotron     4,4 s  entrada 3192, saída 904  finish length
contexto 8192           gemma4:12b  27,9 s  saída 1010  completo, termina em "…às 17h. Obrigado e bom trabalho pra todo mundo."
                        ornith      19,3 s  saída 1018  completo
                        nemotron     5,2 s  saída 1007  completo
```

A `/v1` ignora `"options": {"num_ctx": 8192}` e `"num_ctx": 8192`: o
`ollama ps` segue em 4096. O contexto maior vem de
`OLLAMA_CONTEXT_LENGTH=8192` no serviço, aqui testado numa segunda instância.

**Memória de vídeo** (`nvidia-smi`, além dos 1251 MiB da área de trabalho,
contexto 4096): gemma4:12b-it-qat +7776 MiB; nemotron-3.5-bolt:e4b +6304;
gemma4:e4b-it-qat +4146; ornith-1.5:9b +6368; mimo-v2.6:9b +6365;
ministral-3:8b +6319; qwen3.5:4b +3779; gemma4:e2b-it-qat +2685. Com contexto 8192, o
gemma4:12b ocupa 0,3 GB a mais. Com o gemma4:12b carregado, `surr --transcribe`
com o Whisper Turbo Q8_0 no Vulkan (fixture `fleurs-ptbr-1.wav`) funcionou
(rc 0, 3,3 s com a carga) e o pico foi de **10039 de 12288 MiB**.

**Primeira carga** depois de atualizar o Ollama ou ligar a máquina: de 36 a
65 s por modelo (disco frio). As seguintes, de 3 a 7 s na GPU.

**Ollama de 2025 e o `reasoning_effort`.** Fonte do Ollama, `openai/openai.go`
e `api/types.go` em cada tag:

```
v0.11.4  a API compatível não tem o campo: ignorado
v0.11.5  lê o reasoning_effort e repassa o texto como "think"; a validação
 a       (api/types.go, ThinkValue.UnmarshalJSON) só aceita "high",
v0.12.3  "medium" e "low": "none" dá HTTP 400 em qualquer modelo
v0.12.4  if effort == "none" { think = false }: desliga o raciocínio
```

Com o binário da 0.12.3 (SHA-256 conferido contra o da release), numa porta
própria e com uma pasta de modelos só com o `qwen3:4b`:

```
POST /v1/chat/completions {"reasoning_effort":"none", …}
HTTP 400 {"error":{"message":"invalid think value: \"none\" (must be \"high\", \"medium\", \"low\", true, or false)","type":"api_error","param":null,"code":null}}

surr-probe-llm antes da correção:  ok não (http), "HTTP 400", 10 ms
surr-probe-llm depois:             surr.net: o servidor recusou o reasoning_effort (HTTP 400); o pedido sai de novo sem ele
                                   ok sim, 93,3 s, "Eu tentei mas não consegui abrir o arquivo, aí eu mandei pro João."
log do 0.12.3:                     400 em 0,5 ms; 200 em 1m33s (o qwen3 pensa; 37/37 camadas na GPU)
```

Com o prazo de 30 s do daemon, esse ditado do qwen3 colaria o original, como
antes da 0.5: a repetição devolve o comportamento antigo, não o ganho.

**Comparação com a nuvem: Claude Haiku 5.5** (2026-12-02). O mesmo caminho
do surr, perfil Anthropic com o `claude-haiku-5-5`, prazo de 30 s. Do outro
lado, o `gemma4:12b-it-qat` no serviço do Ollama desta máquina (0.40.19,
contexto de 8192, sempre carregado), na mesma manhã. p50 e p90 pelo
`analyze.py`.

```
                     ditado.json (53)            pos-processamento.json (26)   ditado longo (~5 min)
claude-haiku-5-5     53/53 nas 3 rodadas         26/26 nas 2 rodadas           5,7 s, completo
                     610 ms (p50 594, p90 670)   681 ms (p50 621, p90 889)
gemma4:12b-it-qat    52/53                       26/26                         27,7 s, completo
                     842 ms (p50 792, p90 975)   718 ms (p50 688, p90 865)
```

O caso que o gemma4:12b erra é o `regras-variantes`: "medrequest" no lugar de
"merge request", em toda rodada desde 2026-12-01. O Haiku acerta nas 3. Nos
dois modelos e nos dois conjuntos, a única queda para o original é a do caso
vazio (`vazio`, `vazio-1`): a resposta vazia entrega o original, como deve.
No ditado longo, os dois chegam ao fim ("…às 17h. Obrigado e bom trabalho pra
todo mundo."), com 803 (Haiku) e 800 (gemma) das 824 palavras. O tempo do
Haiku inclui a ida e a volta pela internet desta máquina. Em 2026-12-01, o
mesmo prompt no Haiku deu ~0,8 s de média.

A sonda mede só a resposta do modelo. No daemon, as Substituições rodam
antes e depois do LLM (`TextPipeline::process` e `afterPostProcess`), sem
diferença de maiúsculas. Com a regra do caso (`MagiRequest, MedRequest,
mais requeste = merge request`), o erro do gemma4:12b não chega ao texto
colado. O caso passado pelo `surr_core` de 2026-12-02, com a resposta crua
do gemma ("…aprovar o MedRequest…"):

```
antes do LLM:  depois que o chefe aprovar o merge request eu faço o merge na main
depois do LLM: Depois que o chefe aprovar o merge request eu faço o merge na main.
```

```bash
tools/bancada-llm/nuvem.sh nuvem-haiku-5-5 anthropic claude-haiku-5-5 3 2   # chave em SURR_BANCADA_CHAVE
surr-probe-llm --provider ollama --model gemma4:12b-it-qat --eval tools/eval/ditado.json --mostrar --esfriar --timeout 30
surr-probe-llm --provider ollama --model gemma4:12b-it-qat --prompt ditado --timeout 300 --text "$(cat tools/bancada-llm/ditado-longo.txt)"
```

**Scripts e dados brutos** desta seção: [`tools/bancada-llm/`](../tools/bancada-llm/README.md).
Cada configuração e cada rodada têm seus arquivos em `out/`: a saída da sonda
caso a caso, o `.jsonl` do proxy (tokens, motivo de parada, tempo e texto de
cada pedido) e os logs dos servidores de teste. Os nomes seguem o rótulo das
tabelas acima.

## 20. A máquina das medições (2026-12-02)

As §17 a §19 foram medidas nesta máquina. Conferido em 2026-12-02 com
`lscpu`, `dmidecode`, `free`, `nvidia-smi`, `vulkaninfo --summary`, `lsblk`,
`/etc/os-release` e as versões dos pacotes:

| Peça | O quê |
|---|---|
| Processador | AMD Ryzen 5 4600G: 6 núcleos e 12 threads, até 4,31 GHz, L3 de 8 MiB; AVX2, sem AVX-512; governador `schedutil` |
| Memória | 32 GB DDR4-2666 (2 × 16 GB); 30 GiB visíveis ao sistema; swap de 16 GiB |
| Placa de vídeo | NVIDIA GeForce RTX 3060 12 GB; driver 595.99.02 (CUDA 13.2, Vulkan 1.4.329); PCIe 3.0 x16; limite de 170 W |
| GPU integrada | AMD Radeon RENOIR (RADV, Mesa 26.0.8): aparece no `surr-engine --devices`, mas não entrou nas medições |
| Discos | NVMe Kingston SNV3S1000G 1 TB (sistema e modelos do Ollama); HDD SATA Seagate ST1000LM035 1 TB |
| Sistema | Kubuntu (Ubuntu 26.04.1 LTS), kernel 7.0.0-44-generic, x86_64 |
| Área de trabalho | KDE Plasma 6.6.7 (KWin 6.6.7, Wayland), KDE Frameworks 6.24.0, Qt 6.10.2 |
| Áudio | PipeWire 1.6.2, WirePlumber 0.5.13 |
| Compilação | GCC 15.2.0, CMake 4.2.3, Ninja 1.13.2, Python 3.14.4 (bancada) |
| Transcrição local | transcribe.cpp v0.5.2 (submódulo `af4ea6d`), Vulkan; loader Vulkan 1.4.341 |
| LLM local | Ollama 0.40.19, atualizado do 0.33.2 em 2026-12-01 (o 0.12.3 só no teste do `reasoning_effort`); llama.cpp b12909, binários oficiais CUDA 12.8, Vulkan e CPU |

O serviço do Ollama tem `OLLAMA_CONTEXT_LENGTH=8192` e
`OLLAMA_KEEP_ALIVE=-1` desde 2026-12-02. As medições de 2026-12-01 usaram o
contexto padrão, de 4096, salvo onde a §19 diz outro valor. A versão do Plasma no topo deste arquivo é a das
primeiras medições.

## 21. Ajuste fino de um LLM pequeno para o pós-processamento (2026-12-02)

O pedido: um modelo pequeno, rápido e que rode na CPU, com o pós-processamento
do nível do Claude Haiku 5.5. Programas, plano, diário e saídas brutas em
`tools/ajuste-fino/` (README e PLANO.md); a máquina é a da §20.

**Como se mede.** `surr-probe-llm` pelo caminho do surr (prompt Ditado
natural, Vocabulário e Substituições de cada caso, limpeza, guarda de
tamanho), um pedido por vez, prazo de 120 s. Na CPU, o `llama-server` b12923
(binário oficial para CPU, `-t 6 -c 8192 -np 1 --jinja`, `mede_gguf.sh`); o
Ollama 0.40.19 onde indicado. Contagem da bancada (`compara.py`, a mesma regra
do `analyze.py`): quando o modelo falha e o surr entrega o original, só conta
como acerto no caso vazio. Mediana sem o primeiro pedido. Conjuntos:
`ditado.json` (53), `ditado-dev.json` (50, guia os ajustes),
`ditado-teste.json` (50, só a medição final) e `pos-processamento.json` (26).
As latências da CPU até 11h foram medidas com a placa treinando ou gerando
dados ao lado; servem para comparar as linhas entre si.

**Bases, sem ajuste, na CPU:**

```
                                          ditado   dev     pos     mediana ditado / dev
gemma-4-E2B_q4_0-it.gguf (Google, QAT)    38/53    29/50   -       0,87 s / 1,09 s
o mesmo checkpoint pelo nosso conversor   39/53    29/50   23/26   0,90 s / 1,14 s
S5-nano (Qwen3.5-4B em pt-BR), Q4_K_M     45/53    41/50   -       2,76 s / 3,16 s
```

O Microsoft Aion 2.3B não entrou: o GGUF dele declara a arquitetura "aion",
que nem o llama.cpp b12923 nem o Ollama 0.40.19 carregam.

**Referências no dev e no teste** (os 53 e os 26 estão na §19):

```
                                     dev     teste   mediana dev / teste
claude-haiku-5-5 (nuvem)             47/50   46/50   0,61 s / 0,61 s
gemma4:12b-it-qat (Ollama, GPU)      45/50   45/50   1,30 s / 1,16 s   gerador de dados ao lado
```

O Haiku erra `dev-auto-lugar` (deixa "Recife, na verdade, Fortaleza"),
`dev-auto-trecho` ("dezesseis" em vez de 16), `dev-auto-acao` e
`tst-num-protocolo` (comenta o pedido), `tst-num-pequenos` ("8 cabos"),
`tst-lista-ordinal` (lista com "-") e `tst-longo` (deixa "gateway, ou melhor,
proxy"). O gemma4:12b erra cinco casos de cada conjunto: nenhum em comum com
o Haiku no dev; no teste, `tst-num-pequenos` e `tst-longo` também.

**O ajuste e o formato do arquivo** (adaptador curto, 1.213 exemplos, 13
passos; tabela e explicação em
`docs/learning/gotcha-lora-mesclado-em-modelo-qat.md`):

```
                                                    ditado   dev     mediana ditado / dev
mesclado e requantizado em Q4_0 (llama-quantize)    39/53    34/50   0,86 s / 1,09 s
Q4_0 oficial + ajuste arredondado (mescla_q4_0)     38/53    30/50   0,82 s / 1,10 s
Q4_0 oficial + ajuste estocástico (mescla_q4_0)     46/53    44/50   0,86 s / 1,02 s
mesclado em Q4_K_M / Q5_K_M / Q6_K / Q8_0           46 / 46 / 47 / 47    42 / 43 / 44 / 44
adaptador em tempo de execução (--lora)             47/53    45/50   0,96 s / 1,22 s
```

O Ollama 0.40.19 recusa `ADAPTER` ("Error: LoRA adapters are no longer
supported"): pelo Ollama, só o GGUF mesclado.

**Rodada r1** (1.429 textos × 4 falas, 5.314 depois das recusas e da
validação, + 287 rótulos dos outros prompts = 5.601 exemplos; 2 épocas, 112 passos, 55 min; validação 0,2020 → 0,0186 no
passo 40 → 0,0116 no 80 → 0,0093 no fim):

```
                                ditado   dev     pos     mediana ditado / dev   pico de RAM
passo 40, adaptador             51/53    48/50   26/26   0,92 s / 1,13 s        4602 MiB
passo 40, Q4_0 estocástico      51/53    48/50   25/26*  0,91 s / 1,09 s        4498 MiB
passo 80, adaptador             50/53    48/50   -       0,98 s / 1,21 s
final, adaptador                50/53    47/50   26/26   1,01 s / 1,21 s        4633 MiB
final, Q4_0 estocástico         51/53    47/50   26/26   1,00 s / 1,38 s        4280 MiB
final, Q4_0 estocástico, Ollama 51/53    47/50   26/26   0,92 s / 1,17 s        3,6 GB no ollama ps
  só CPU (num_gpu 0, num_ctx 8192)
```

\* o `longo-1` passou do prazo de 120 s com a CPU disputada; nas outras
medições, ele leva ~7,5 s. Pico de RAM: `VmHWM` do `llama-server`.

Falhas do r1 final (adaptador) e a causa encontrada nos dados:

```
cmd-linha               "Oi equipe, segue o relatório."   "nova linha" em 1 dos 5.601 exemplos
termos-getran           "o GTAN 160"                       só a 1ª ocorrência do termo saía errada
homofono-mas            "Eu tentei mais não consegui."     65 exemplos de "mas" ouvido como "mais"
dev-auto-acao           "Cancela o pedido, quer dizer…"    52% das autocorreções eram de número
dev-cmd-assunto         "…demais nesse texto?"             nenhum texto falava de "ponto de interrogação"
dev-termos-vocabulario  "da Orbita" (Vocabulário: Orbitta) marca que soa como palavra comum: 0,8%
```

O passo 40 acertou `homofono-mas` e `dev-auto-acao`; os pontos seguintes, não.
São casos de fronteira que vão e voltam entre pontos do mesmo treino.

**Ditado longo na CPU** (824 palavras, ~5 min de fala, quente,
`longo_gguf.sh`; o gemma4:12b na GPU leva 27,9 s, §19):

```
E2B sem ajuste (Q4_0 oficial)       68,6 s   824 → 833 palavras, chega ao fim
r1 final, Q4_0 estocástico          72,2 s   824 → 818, chega ao fim, mas "às 17h00"
r1 final, adaptador                 78,4 s   824 → 818, chega ao fim
```

O "17h00" veio dos dados: ~1,5% dos textos do gerador têm hora cheia com
zeros, e a regra 7 pede "17h" (`docs/learning/gotcha-gerador-de-dados-copia-o-prompt.md`).
Na CPU, ~11 palavras por segundo de resposta: com o prazo padrão de 30 s do
daemon, cabem ditados de até ~2 min de fala; acima disso, o surr entrega o
original. Decodificação especulativa por n-gramas no mesmo ditado: sem ela
72,8 s; `ngram-simple` n=4 m=24 155,0 s; n=2 m=16 111,5 s; `ngram-mod`
72,7 s; texto idêntico nos quatro
(`docs/learning/failed-especulacao-por-ngramas-na-cpu.md`).

**Rodada r2** (3.212 textos × 4 falas e 242 ditados longos, 12.550 depois
das recusas e da validação, + 1.314 rótulos dos outros prompts = 13.864
exemplos, 959 mil tokens de resposta; 1 época, 165
passos, 80,5 min; validação 0,1980 → 0,0308 no passo 40 → 0,0223 no 80 →
0,0170 no 120 → 0,0152 no 160 → 0,0153 no fim). Mudanças nos dados, pela
tabela de falhas do r1: "nova linha" ditada de 1 para 336 exemplos
(`equilibrio.py`), cada ocorrência
de um termo do Vocabulário errada de um jeito, ação primeiro na autocorreção
em 40% das vezes, "mas" ouvido como "mais" em ~270 exemplos, marca parecida em
3,4%, pontuação como assunto no gerador e "17h00" normalizado. CPU disputada
com o treino do r3 a partir das 13h23:

```
                                ditado   dev     pos     mediana ditado / dev   pico de RAM
passo 40, adaptador             52/53    49/50   -       1,05 s / 1,17 s        4609 MiB
passo 80, adaptador             52/53    49/50   -       0,98 s / 1,14 s        4609 MiB
passo 120, adaptador            52/53    50/50   -       0,94 s / 1,35 s        4608 MiB
passo 160, adaptador            52/53    50/50   -       0,96 s / 1,16 s        4609 MiB
final, adaptador                52/53    50/50   26/26   1,00 s / 1,18 s        4688 MiB
final, Q4_0 estocástico         52/53    49/50   26/26   1,18 s / 1,19 s        4385 MiB
```

Passaram `cmd-linha`, `termos-getran`, `dev-cmd-assunto` e
`dev-termos-vocabulario`. Em todo ponto do r2 falha `homofono-mas` ("Eu
tentei mais não consegui."): o E2B sem ajuste também erra, e só o r1 no passo
40 acertou; "Eu tentei mais, não consegui" também é uma leitura gramatical.
`dev-auto-acao` e `dev-longo` vão e voltam entre pontos: no passo 40, o
"ponto de exclamação" ditado virou ponto final. A causa estava nos dados: o
assunto novo deixou "ponto de exclamação" como palavra em 160 exemplos e como
comando em só 73. No Q4_0 estocástico, `dev-auto-acao` voltou a falhar
("Cancela o pedido, quer dizer só pausa o pedido."): o arredondamento muda os
casos de fronteira.

**Rodada r3** (os textos do r2 + 3.937 ditados curtos de uma ou duas frases,
2 falas por texto que fala de pontuação, "!" ditado acrescentado no modo
comandos e 20 pares de ação a mais na autocorreção = 17.669 exemplos; 1
época, 181 passos, 87,9 min; validação 0,0244 no passo 40 → 0,0158 no 80 →
0,0131 no 120 → 0,0105 no 160 → 0,0098 no fim). A fala do ditado foi da
mediana de 36 para a de 25 palavras, com 10,8% até 12 (`equilibrio.py`).
CPU disputada com o treino até o passo 120:

```
                                ditado   dev     pos     mediana ditado / dev   pico de RAM
passo 40, adaptador             51/53    49/50   -       0,89 s / 1,09 s        -
passo 80, adaptador             52/53    48/50   -       0,98 s / 1,15 s        -
passo 120, adaptador            52/53    50/50   -       0,94 s / 1,17 s        -
final, adaptador                52/53    50/50   26/26   0,94 s / 1,15 s        4688 MiB
final, Q4_0 estocástico         52/53    48/50   26/26   0,81 s / 0,99 s        4498 MiB
```

O `dev-longo` passou desde o passo 40, e o `homofono-mas` só no passo 80.
Gravado no Q4_0 (3,56% dos pesos mudaram de passo), o r3 errou
`dev-auto-acao` ("Causa o pedido, quer dizer, só pausa o pedido.") e
`dev-cmd-assunto` ("Tem ponto de interrogação demais nesse texto?"). As
perdas de validação do r2 e do r3 não se comparam: cada rodada tem o seu
conjunto de validação, e o do r3 inclui frases curtas.

**A escolha** (regra escrita às 13h45, antes do fim do r3; diário do
`PLANO.md`): o GGUF que vai para o Ollama, a maior soma de ditado + dev.
Venceu o r2 gravado no Q4_0, com 52 + 49 = 101, contra 100 do r3. Só ele foi
medido no `ditado-teste.json`:

```
teste cego (50 casos)                          acertos   mediana
r2, Q4_0 estocástico, llama-server, CPU        45/50     0,99 s
o mesmo GGUF no Ollama, GPU (final.sh)         45/50     0,14 s   mesmas falhas, caso a caso
claude-haiku-5-5 (nuvem)                       46/50     0,61 s
gemma4:12b-it-qat (Ollama, GPU)                45/50     1,16 s
```

Falhas do E2B ajustado no teste: `tst-auto-frase-nova` ("Quero pagar no
cartão. Na verdade, quero pagar no pix.": não desfaz a correção que já vem
pontuada), `tst-mantem-nao` ("Você aceita um café? pra mim já deu por hoje.":
apagou o "não,"), `tst-homofono-por-que` ("porque"), `tst-longo` (manteve
"gateway, ou melhor, no proxy"; os três modelos erram este caso) e
`tst-cmd-nova-linha`. Neste último, o modelo devolveu "Olá, Rita.\nAbraço.",
sem a linha do meio, e a guarda de tamanho do surr colou o original. Dois dos
cinco erros apagam conteúdo; os do Haiku e do 12b são de formato ou de
correção, e o Haiku comentou o pedido uma vez.

**Medição final pelo método da §19** (`tools/ajuste-fino/final.sh`,
2026-12-02 15h03 a 15h11; Ollama 0.40.19; nenhum treino nem outra medição,
um processo de vídeo de fundo usava ~0,4 núcleo; saídas em
`tools/bancada-llm/out/*surr-ditado-e2b*`). O modelo entrou no Ollama como
`surr-ditado:e2b` (`ollama_cria.sh`: formato de chat do gemma4, temperatura
0, contexto 8192):

```
                         ditado (2 rodadas)  pos     p50 / p90 ditado   1ª chamada   longo   memória
GPU (serviço)            52/53 e 52/53       26/26   0,17 s / 0,22 s    3,5 s        7,7 s   +1.675 MiB de vídeo
CPU (2º Ollama, porta    52/53 e 52/53       26/26   1,02 s / 1,55 s    14,6 s       67,2 s  RSS 3.629 MiB
11435, 6 threads)
```

- O caso que falha nas quatro rodadas é o `homofono-mas`.
- **Ditado longo** (824 palavras): 800 palavras na saída, até o fim, nos dois.
- **Na CPU**, o `pos-processamento.json` tem mediana de 1,9 s: cada caso troca
  o prompt de sistema, e o servidor lê a instrução nova inteira.
- **Primeiro ditado com o modelo fora da memória** (`frio-cpu.sh`): 12,9 s,
  dentro do prazo de 30 s do surr. Os seguintes levaram de 1,2 a 1,3 s. Para
  comparar: nemotron-3.5-bolt 51 s, gemma4:e4b 34 s, gemma4:12b 138 s.
- **Memória de vídeo:** 1,6 GB no `ollama ps`. Os gemma4 oficiais do Ollama
  trazem também os codificadores de imagem e áudio (`ollama show` lista
  `vision`, `audio` e um `Projector`); o GGUF do ajuste é só texto.
