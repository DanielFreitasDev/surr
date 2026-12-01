# Achados medidos neste ambiente

Kubuntu 26.04.1 · Plasma 6.6.6 · KWin 6.6.6 · Wayland · Qt 6.10.2 · KF6 6.24.0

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
