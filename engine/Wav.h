#pragma once

#include <string>
#include <vector>

namespace surr::engine {

/// Audio in the format the engine and the VAD accept: 16 kHz, mono, float in [-1, 1].
struct Pcm16k {
    std::vector<float> samples;
    double seconds() const { return samples.size() / 16000.0; }
};

/**
 * Reads a 16 kHz mono WAV, 16-bit PCM or 32-bit float.
 *
 * It does not resample, on purpose: whoever records (the daemon) and whoever
 * decodes files (the window) already deliver 16 kHz mono. A different format
 * is the caller's mistake, and returning an error is better than silently
 * transcribing garbage.
 */
bool readWav(const std::string &path, Pcm16k &out, std::string &error);

/// Writes 16 kHz mono 16-bit PCM, with permission 0600 (it is the user's voice).
bool writeWav(const std::string &path, const float *samples, size_t count, std::string &error);

} // namespace surr::engine
