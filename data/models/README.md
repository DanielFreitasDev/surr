# Embedded model: Silero VAD v6.2

`silero-vad-v6.2-F32.gguf` is the only model versioned in this repository. It
is the silence filter (VAD, *voice activity detection*): it tells which parts
of the audio contain speech. It lives here because the build and the tests need
it without a network.

| Field | Value |
|---|---|
| Origin | Silero Team, `github.com/snakers4/silero-vad` (MIT license, text in `LICENSE.silero-vad`) |
| GGUF conversion | `huggingface.co/handy-computer/silero-vad-v6.2-gguf`, revision `97bbd75179f535e4708bccdf61e9278b8b60dfc7` |
| Size | 1241056 bytes |
| SHA-256 | `0d871a800c420fdd5d1b17a3aea4296d1c39608f0ff4a9295eb76457eb1c88e6` |

The build checks the SHA-256 before installing the file; a swapped or
corrupted model makes the build fail.
