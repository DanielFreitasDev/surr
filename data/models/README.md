# Modelo embutido: Silero VAD v6.2

`silero-vad-v6.2-F32.gguf` é o único modelo versionado neste repositório. É o
filtro de silêncio (VAD, *voice activity detection*): diz em que trechos do
áudio há fala. Fica aqui porque o build e os testes precisam dele sem rede.

| Campo | Valor |
|---|---|
| Origem | Silero Team, `github.com/snakers4/silero-vad` (licença MIT, texto em `LICENSE.silero-vad`) |
| Conversão GGUF | `huggingface.co/handy-computer/silero-vad-v6.2-gguf`, revisão `97bbd75179f535e4708bccdf61e9278b8b60dfc7` |
| Tamanho | 1241056 bytes |
| SHA-256 | `0d871a800c420fdd5d1b17a3aea4296d1c39608f0ff4a9295eb76457eb1c88e6` |

O build confere o SHA-256 antes de instalar o arquivo; um modelo trocado ou
corrompido faz o build falhar.
