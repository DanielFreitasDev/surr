#pragma once

#include <string>
#include <vector>

namespace surr::engine {

/// Áudio no formato que o motor e o VAD aceitam: 16 kHz, mono, float em [-1, 1].
struct Pcm16k {
    std::vector<float> samples;
    double seconds() const { return samples.size() / 16000.0; }
};

/**
 * Lê um WAV de 16 kHz mono, PCM de 16 bits ou float de 32 bits.
 *
 * Não reamostra de propósito: quem grava (o daemon) e quem decodifica arquivos
 * (a janela) já entregam 16 kHz mono. Formato diferente é erro de quem chamou,
 * e devolver erro é melhor do que transcrever lixo em silêncio.
 */
bool readWav(const std::string &path, Pcm16k &out, std::string &error);

/// Grava 16 kHz mono PCM 16 bits, com permissão 0600 (é a voz do usuário).
bool writeWav(const std::string &path, const float *samples, size_t count, std::string &error);

} // namespace surr::engine
