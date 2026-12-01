#include "Wav.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace surr::engine {

namespace {

uint32_t le32(const unsigned char *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }
uint16_t le16(const unsigned char *p) { return uint16_t(p[0] | (p[1] << 8)); }

void put32(unsigned char *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (v >> (8 * i)) & 0xff;
}
void put16(unsigned char *p, uint16_t v)
{
    p[0] = v & 0xff;
    p[1] = (v >> 8) & 0xff;
}

} // namespace

bool readWav(const std::string &path, Pcm16k &out, std::string &error)
{
    FILE *f = std::fopen(path.c_str(), "rb");
    if (!f) {
        error = "não foi possível abrir o WAV";
        return false;
    }
    std::vector<unsigned char> data;
    unsigned char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) {
        data.insert(data.end(), buf, buf + n);
    }
    std::fclose(f);

    if (data.size() < 12 || std::memcmp(data.data(), "RIFF", 4) != 0
        || std::memcmp(data.data() + 8, "WAVE", 4) != 0) {
        error = "arquivo não é WAV";
        return false;
    }

    uint16_t format = 0, channels = 0, bits = 0;
    uint32_t rate = 0;
    const unsigned char *pcm = nullptr;
    size_t pcmBytes = 0;
    size_t pos = 12;
    while (pos + 8 <= data.size()) {
        const unsigned char *chunk = data.data() + pos;
        const uint32_t size = le32(chunk + 4);
        const size_t body = pos + 8;
        if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16 && body + 16 <= data.size()) {
            format = le16(data.data() + body);
            channels = le16(data.data() + body + 2);
            rate = le32(data.data() + body + 4);
            bits = le16(data.data() + body + 14);
            if (format == 0xFFFE && size >= 26 && body + 26 <= data.size()) {
                format = le16(data.data() + body + 24); // WAVE_FORMAT_EXTENSIBLE
            }
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            pcm = data.data() + body;
            // Gravação interrompida pode deixar o tamanho zerado ou maior que
            // o arquivo: vale o que realmente existe.
            pcmBytes = (size == 0 || body + size > data.size()) ? data.size() - body : size;
            break;
        }
        pos = body + size + (size & 1);
    }

    if (!pcm) {
        error = "WAV sem bloco de dados";
        return false;
    }
    if (rate != 16000 || channels != 1) {
        error = "o WAV precisa ser 16 kHz mono";
        return false;
    }

    out.samples.clear();
    if (format == 1 && bits == 16) {
        const size_t count = pcmBytes / 2;
        out.samples.resize(count);
        for (size_t i = 0; i < count; ++i) {
            out.samples[i] = int16_t(le16(pcm + 2 * i)) / 32768.0f;
        }
    } else if (format == 3 && bits == 32) {
        const size_t count = pcmBytes / 4;
        out.samples.resize(count);
        for (size_t i = 0; i < count; ++i) {
            uint32_t raw = le32(pcm + 4 * i);
            float v;
            std::memcpy(&v, &raw, 4);
            out.samples[i] = std::isfinite(v) ? v : 0.0f;
        }
    } else {
        error = "formato de amostra não suportado (use PCM 16 bits ou float 32)";
        return false;
    }
    return true;
}

bool writeWav(const std::string &path, const float *samples, size_t count, std::string &error)
{
    const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0) {
        error = "não foi possível criar o WAV";
        return false;
    }
    std::vector<unsigned char> bytes(44 + count * 2);
    unsigned char *h = bytes.data();
    std::memcpy(h, "RIFF", 4);
    put32(h + 4, uint32_t(36 + count * 2));
    std::memcpy(h + 8, "WAVEfmt ", 8);
    put32(h + 16, 16);
    put16(h + 20, 1);
    put16(h + 22, 1);
    put32(h + 24, 16000);
    put32(h + 28, 32000);
    put16(h + 32, 2);
    put16(h + 34, 16);
    std::memcpy(h + 36, "data", 4);
    put32(h + 40, uint32_t(count * 2));
    for (size_t i = 0; i < count; ++i) {
        float v = samples[i];
        v = v > 1.0f ? 1.0f : (v < -1.0f ? -1.0f : v);
        put16(h + 44 + 2 * i, uint16_t(int16_t(std::lround(v * 32767.0f))));
    }
    size_t done = 0;
    while (done < bytes.size()) {
        const ssize_t w = ::write(fd, bytes.data() + done, bytes.size() - done);
        if (w <= 0) {
            ::close(fd);
            error = "falha ao gravar o WAV";
            return false;
        }
        done += size_t(w);
    }
    ::close(fd);
    return true;
}

} // namespace surr::engine
