#include "Engine.h"

#include "Wav.h"

#include <transcribe.h>
#include <transcribe/vad.h>

#include <QElapsedTimer>
#include <QFileInfo>
#include <QJsonArray>
#include <QSet>
#include <QString>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <set>
#include <thread>

namespace surr::engine {

namespace {

QJsonObject fail(const char *code, const QString &message)
{
    return QJsonObject{{QStringLiteral("ok"), false},
                       {QStringLiteral("error"),
                        QJsonObject{{QStringLiteral("code"), QString::fromLatin1(code)},
                                    {QStringLiteral("message"), message}}}};
}

const char *codeFor(transcribe_status s)
{
    switch (s) {
    case TRANSCRIBE_ERR_FILE_NOT_FOUND:
        return "model_not_found";
    case TRANSCRIBE_ERR_GGUF:
    case TRANSCRIBE_ERR_UNSUPPORTED_ARCH:
    case TRANSCRIBE_ERR_UNSUPPORTED_VARIANT:
        return "model_invalid";
    case TRANSCRIBE_ERR_OOM:
        return "out_of_memory";
    case TRANSCRIBE_ERR_BACKEND:
        return "backend";
    case TRANSCRIBE_ERR_UNSUPPORTED_LANGUAGE:
        return "unsupported_language";
    case TRANSCRIBE_ERR_ABORTED:
        return "cancelled";
    default:
        return "internal";
    }
}

QString statusText(transcribe_status s)
{
    return QString::fromUtf8(transcribe_status_string(s));
}

bool abortCallback(void *userData)
{
    return static_cast<std::atomic<bool> *>(userData)->load();
}

QString str(const char *p) { return p ? QString::fromUtf8(p) : QString(); }

QString deviceTypeName(transcribe_device_type t)
{
    switch (t) {
    case TRANSCRIBE_DEVICE_TYPE_CPU:
        return QStringLiteral("cpu");
    case TRANSCRIBE_DEVICE_TYPE_GPU:
        return QStringLiteral("gpu");
    case TRANSCRIBE_DEVICE_TYPE_IGPU:
        return QStringLiteral("igpu");
    case TRANSCRIBE_DEVICE_TYPE_ACCEL:
        return QStringLiteral("accel");
    }
    return QStringLiteral("unknown");
}

} // namespace

int physicalCores()
{
    // Each physical core shows up once per SMT sibling list; counting the
    // distinct lists gives the physical cores without depending on lscpu.
    std::set<std::string> siblings;
    const unsigned logical = std::max(1u, std::thread::hardware_concurrency());
    for (unsigned i = 0; i < logical; ++i) {
        std::ifstream f("/sys/devices/system/cpu/cpu" + std::to_string(i)
                        + "/topology/thread_siblings_list");
        std::string line;
        if (f && std::getline(f, line)) {
            siblings.insert(line);
        }
    }
    return siblings.empty() ? int(logical) : int(siblings.size());
}

Engine::Engine(bool allowGpu, std::string vadModelPath)
    : m_allowGpu(allowGpu), m_vadPath(std::move(vadModelPath))
{
}

Engine::~Engine()
{
    unload();
    if (m_vadSession) {
        transcribe_vad_session_free(m_vadSession);
    }
    if (m_vadModel) {
        transcribe_model_free(m_vadModel);
    }
}

bool Engine::ensureBackends(QString &error)
{
    if (m_backendsReady) {
        return true;
    }
    transcribe_backend_init_params p;
    transcribe_backend_init_params_init(&p);
    // With the CPU chosen, Vulkan is not even registered: registering a GPU
    // backend runs driver code, and a broken driver takes the process down.
    p.allowed_backends = m_allowGpu ? TRANSCRIBE_BACKEND_MASK_ALL : TRANSCRIBE_BACKEND_MASK_CPU;
    const transcribe_status s = transcribe_init_backends_ex(&p);
    if (s != TRANSCRIBE_OK) {
        error = statusText(s);
        return false;
    }
    m_backendsReady = true;
    return true;
}

QJsonArray Engine::devices()
{
    QJsonArray list;
    QString error;
    if (!ensureBackends(error)) {
        return list;
    }
    const int n = transcribe_device_count();
    for (int i = 0; i < n; ++i) {
        transcribe_device_info info;
        transcribe_device_info_init(&info);
        if (transcribe_device_get_info(transcribe_device_get(i), &info) != TRANSCRIBE_OK) {
            continue;
        }
        list.append(QJsonObject{
            {QStringLiteral("index"), i},
            {QStringLiteral("name"), str(info.name)},
            {QStringLiteral("description"), str(info.description)},
            {QStringLiteral("kind"), str(info.kind)},
            {QStringLiteral("type"), deviceTypeName(info.device_type)},
            {QStringLiteral("uuid"), str(info.device_uuid)},
            {QStringLiteral("memoryTotal"), double(info.memory_total)},
            {QStringLiteral("memoryFree"), double(info.memory_free)},
        });
    }
    return list;
}

QJsonObject Engine::hello()
{
    QJsonArray backends;
    QString error;
    ensureBackends(error);
    if (transcribe_backend_available(TRANSCRIBE_BACKEND_CPU)) {
        backends.append(QStringLiteral("cpu"));
    }
    if (transcribe_backend_available(TRANSCRIBE_BACKEND_VULKAN)) {
        backends.append(QStringLiteral("vulkan"));
    }
    return QJsonObject{
        {QStringLiteral("ok"), true},
        {QStringLiteral("protocol"), 1},
        {QStringLiteral("engine"),
         QStringLiteral("transcribe.cpp %1").arg(QString::fromUtf8(transcribe_version()))},
        {QStringLiteral("backends"), backends},
        {QStringLiteral("devices"), devices()},
        {QStringLiteral("physicalCores"), physicalCores()},
        {QStringLiteral("gpuAllowed"), m_allowGpu},
    };
}

bool Engine::ensureVad(QString &error)
{
    if (m_vadSession) {
        return true;
    }
    if (!ensureBackends(error)) {
        return false;
    }
    transcribe_model_load_params lp;
    transcribe_model_load_params_init(&lp);
    // Silero is tiny (1.2 MB) and runs on 32 ms frames: on the CPU, on a single
    // thread, it takes milliseconds. Sending it to the GPU would only waste VRAM.
    lp.backend = TRANSCRIBE_BACKEND_CPU;
    transcribe_status s = transcribe_model_load_file(m_vadPath.c_str(), &lp, &m_vadModel);
    if (s != TRANSCRIBE_OK) {
        error = QStringLiteral("VAD model: %1").arg(statusText(s));
        m_vadModel = nullptr;
        return false;
    }
    transcribe_vad_session_params sp;
    transcribe_vad_session_params_init(&sp);
    sp.n_threads = 1;
    s = transcribe_vad_session_init(m_vadModel, &sp, &m_vadSession);
    if (s != TRANSCRIBE_OK) {
        error = QStringLiteral("VAD session: %1").arg(statusText(s));
        transcribe_model_free(m_vadModel);
        m_vadModel = nullptr;
        m_vadSession = nullptr;
        return false;
    }
    transcribe_vad_set_abort_callback(m_vadSession, abortCallback, &abortFlag);
    return true;
}

QJsonObject Engine::vad(const QJsonObject &request)
{
    QString error;
    if (!ensureVad(error)) {
        return fail("vad_unavailable", error);
    }
    Pcm16k audio;
    std::string wavError;
    if (!readWav(request.value(QStringLiteral("wav")).toString().toStdString(), audio, wavError)) {
        return fail("audio_invalid", QString::fromStdString(wavError));
    }
    const qint64 durationMs = qint64(audio.samples.size()) / 16;
    QJsonObject reply{{QStringLiteral("ok"), true},
                      {QStringLiteral("durationMs"), durationMs},
                      {QStringLiteral("segments"), QJsonArray()},
                      {QStringLiteral("speechMs"), 0}};
    if (audio.samples.empty()) {
        return reply;
    }

    transcribe_vad_params p;
    transcribe_vad_params_init(&p);
    p.threshold = request.value(QStringLiteral("threshold")).toDouble(0.30);
    p.min_speech_ms = request.value(QStringLiteral("minSpeechMs")).toInt(250);
    p.min_silence_ms = request.value(QStringLiteral("minSilenceMs")).toInt(100);
    p.max_speech_ms = request.value(QStringLiteral("maxSpeechMs")).toInt(0);
    p.speech_pad_ms = request.value(QStringLiteral("segmentPadMs")).toInt(30);

    abortFlag = false;
    const transcribe_status s =
        transcribe_vad_run(m_vadSession, audio.samples.data(), int(audio.samples.size()), &p);
    if (s != TRANSCRIBE_OK) {
        return fail(codeFor(s) == std::string("cancelled") ? "cancelled" : "vad_failed",
                    statusText(s));
    }
    transcribe_vad_result result;
    transcribe_vad_result_init(&result);
    transcribe_vad_get_result(m_vadSession, &result);

    QJsonArray segments;
    qint64 speechMs = 0;
    qint64 firstSample = -1, lastSample = -1;
    for (int i = 0; i < result.n_segments; ++i) {
        transcribe_vad_segment seg;
        transcribe_vad_segment_init(&seg);
        transcribe_vad_get_segment(m_vadSession, i, &seg);
        segments.append(QJsonArray{qint64(seg.start_sample / 16), qint64(seg.end_sample / 16)});
        speechMs += (seg.end_sample - seg.start_sample) / 16;
        if (firstSample < 0) {
            firstSample = seg.start_sample;
        }
        lastSample = seg.end_sample;
    }
    reply.insert(QStringLiteral("segments"), segments);
    reply.insert(QStringLiteral("speechMs"), speechMs);

    // Trim only the ends, with padding on both sides. The silence in the middle
    // of the speech stays: cutting there changes the rhythm the model uses to
    // punctuate.
    const QString trimTo = request.value(QStringLiteral("trimTo")).toString();
    if (!trimTo.isEmpty() && firstSample >= 0) {
        const qint64 pad = qint64(request.value(QStringLiteral("paddingMs")).toInt(300)) * 16;
        const qint64 from = std::max<qint64>(0, firstSample - pad);
        const qint64 to = std::min<qint64>(qint64(audio.samples.size()), lastSample + pad);
        if (!writeWav(trimTo.toStdString(), audio.samples.data() + from, size_t(to - from), wavError)) {
            return fail("io", QString::fromStdString(wavError));
        }
        reply.insert(QStringLiteral("trimmed"),
                     QJsonObject{{QStringLiteral("path"), trimTo},
                                 {QStringLiteral("startMs"), from / 16},
                                 {QStringLiteral("endMs"), to / 16}});
    }
    return reply;
}

QJsonObject Engine::load(const QJsonObject &request)
{
    const QString path = request.value(QStringLiteral("model")).toString();
    const QString accelerator = request.value(QStringLiteral("accelerator")).toString(QStringLiteral("auto"));
    const QString device = request.value(QStringLiteral("device")).toString();
    const int threads = request.value(QStringLiteral("threads")).toInt(0);
    if (path.isEmpty()) {
        return fail("bad_request", QStringLiteral("the model path is missing"));
    }
    if (!QFileInfo::exists(path)) {
        return fail("model_not_found", QStringLiteral("the model file does not exist"));
    }
    // Already loaded the same way: the dictation preload calls this on every
    // key press, and reloading 800 MB each time would be the opposite of
    // preloading. A fallback to the CPU does not count as "the same way": the
    // GPU is tried again.
    if (m_session && path == m_modelPath && accelerator == m_modelAccelerator
        && device == m_modelDevice && threads == m_threads && !m_onFallback) {
        return QJsonObject{{QStringLiteral("ok"), true},
                           {QStringLiteral("cached"), true},
                           {QStringLiteral("backend"), m_backend},
                           {QStringLiteral("device"), m_deviceDescription},
                           {QStringLiteral("loadMs"), 0}};
    }
    return doLoad(path, accelerator, device, threads, false);
}

QJsonObject Engine::doLoad(const QString &path, const QString &accelerator,
                           const QString &deviceUuid, int threads, bool forceCpu)
{
    unload();
    QString error;
    if (!ensureBackends(error)) {
        return fail("backend", error);
    }

    // Device choice. `auto` and `gpu` want the dedicated GPU with the most
    // memory: never the integrated one nor llvmpipe (the CPU Vulkan), which are
    // slower than the CPU itself for models of this size.
    transcribe_device_t chosen = nullptr;
    QString fallbackReason;
    const bool wantGpu = !forceCpu && accelerator != QLatin1String("cpu") && m_allowGpu;
    if (wantGpu) {
        uint64_t bestMemory = 0;
        const int n = transcribe_device_count();
        for (int i = 0; i < n; ++i) {
            transcribe_device_t dev = transcribe_device_get(i);
            transcribe_device_info info;
            transcribe_device_info_init(&info);
            if (transcribe_device_get_info(dev, &info) != TRANSCRIBE_OK
                || info.device_type != TRANSCRIBE_DEVICE_TYPE_GPU) {
                continue;
            }
            if (!deviceUuid.isEmpty() && str(info.device_uuid) != deviceUuid) {
                continue;
            }
            if (info.memory_total >= bestMemory) {
                bestMemory = info.memory_total;
                chosen = dev;
            }
        }
        if (!chosen) {
            fallbackReason = QStringLiteral("no dedicated GPU available");
        }
    }

    transcribe_model_load_params lp;
    transcribe_model_load_params_init(&lp);
    if (chosen) {
        lp.backend = TRANSCRIBE_BACKEND_AUTO; // the chosen device decides the backend
        lp.device = chosen;
    } else {
        lp.backend = TRANSCRIBE_BACKEND_CPU;
    }

    QElapsedTimer clock;
    clock.start();
    transcribe_status s = transcribe_model_load_file(path.toUtf8().constData(), &lp, &m_model);
    if (s != TRANSCRIBE_OK && chosen && s != TRANSCRIBE_ERR_FILE_NOT_FOUND && s != TRANSCRIBE_ERR_GGUF
        && s != TRANSCRIBE_ERR_UNSUPPORTED_ARCH && s != TRANSCRIBE_ERR_UNSUPPORTED_VARIANT) {
        // The GPU failed (memory, driver): this load goes to the CPU, with a notice.
        fallbackReason = QStringLiteral("the GPU failed to load: %1").arg(statusText(s));
        m_model = nullptr;
        lp.backend = TRANSCRIBE_BACKEND_CPU;
        lp.device = nullptr;
        s = transcribe_model_load_file(path.toUtf8().constData(), &lp, &m_model);
    }
    if (s != TRANSCRIBE_OK) {
        m_model = nullptr;
        return fail(codeFor(s), statusText(s));
    }

    transcribe_session_params sp;
    transcribe_session_params_init(&sp);
    sp.n_threads = threads > 0 ? threads : physicalCores();
    s = transcribe_session_init(m_model, &sp, &m_session);
    if (s != TRANSCRIBE_OK) {
        transcribe_model_free(m_model);
        m_model = nullptr;
        m_session = nullptr;
        return fail(codeFor(s), statusText(s));
    }
    transcribe_set_abort_callback(m_session, abortCallback, &abortFlag);

    m_modelPath = path;
    m_modelAccelerator = accelerator;
    m_modelDevice = deviceUuid;
    m_threads = threads;
    m_backend = str(transcribe_model_backend(m_model));
    m_onFallback = !fallbackReason.isEmpty() && accelerator != QLatin1String("cpu");
    if (transcribe_device_t dev = transcribe_model_device(m_model)) {
        transcribe_device_info info;
        transcribe_device_info_init(&info);
        if (transcribe_device_get_info(dev, &info) == TRANSCRIBE_OK) {
            m_deviceDescription = str(info.description);
        }
    }

    transcribe_capabilities caps;
    transcribe_capabilities_init(&caps);
    transcribe_model_get_capabilities(m_model, &caps);
    QJsonArray languages;
    for (int i = 0; i < caps.n_languages; ++i) {
        languages.append(QString::fromUtf8(caps.languages[i]));
    }

    QJsonObject reply{
        {QStringLiteral("ok"), true},
        {QStringLiteral("backend"), m_backend},
        {QStringLiteral("device"), m_deviceDescription},
        {QStringLiteral("loadMs"), clock.elapsed()},
        {QStringLiteral("arch"), str(transcribe_model_arch_string(m_model))},
        {QStringLiteral("capabilities"),
         QJsonObject{
             {QStringLiteral("vocabulary"),
              transcribe_model_supports(m_model, TRANSCRIBE_FEATURE_VOCABULARY)},
             {QStringLiteral("prompt"),
              transcribe_model_supports(m_model, TRANSCRIBE_FEATURE_CONTEXT_PROMPT)
                  || transcribe_model_supports(m_model, TRANSCRIBE_FEATURE_INITIAL_PROMPT)},
             {QStringLiteral("timestamps"), caps.max_timestamp_kind != TRANSCRIBE_TIMESTAMPS_NONE},
             {QStringLiteral("languageDetect"), caps.supports_language_detect},
             {QStringLiteral("maxAudioMs"), double(caps.max_audio_ms)},
             {QStringLiteral("languages"), languages},
         }},
    };
    if (!fallbackReason.isEmpty() && accelerator != QLatin1String("cpu")) {
        reply.insert(QStringLiteral("fallback"), fallbackReason);
    }
    return reply;
}

QJsonObject Engine::transcribe(const QJsonObject &request)
{
    if (!m_session) {
        return fail("not_loaded", QStringLiteral("no model loaded"));
    }
    Pcm16k audio;
    std::string wavError;
    if (!readWav(request.value(QStringLiteral("wav")).toString().toStdString(), audio, wavError)) {
        return fail("audio_invalid", QString::fromStdString(wavError));
    }
    if (audio.samples.empty()) {
        return fail("audio_invalid", QStringLiteral("empty audio"));
    }

    const QByteArray language = request.value(QStringLiteral("language")).toString().toUtf8();
    const QByteArray prompt = request.value(QStringLiteral("prompt")).toString().toUtf8();
    std::vector<QByteArray> vocabBytes;
    for (const auto &v : request.value(QStringLiteral("vocabulary")).toArray()) {
        const QString term = v.toString().trimmed();
        if (!term.isEmpty()) {
            vocabBytes.push_back(term.toUtf8());
        }
    }

    auto runOnce = [&]() -> transcribe_status {
        transcribe_run_params p;
        transcribe_run_params_init(&p);
        p.language = language.isEmpty() ? nullptr : language.constData();
        std::vector<const char *> vocab;
        const transcribe_model *model = transcribe_get_model(m_session);
        if (!vocabBytes.empty() && transcribe_model_supports(model, TRANSCRIBE_FEATURE_VOCABULARY)) {
            for (const auto &b : vocabBytes) {
                vocab.push_back(b.constData());
            }
            p.vocabulary = vocab.data();
            p.n_vocabulary = int32_t(vocab.size());
        }
        if (!prompt.isEmpty()
            && (transcribe_model_supports(model, TRANSCRIBE_FEATURE_CONTEXT_PROMPT)
                || transcribe_model_supports(model, TRANSCRIBE_FEATURE_INITIAL_PROMPT))) {
            p.prompt = prompt.constData();
        }
        return transcribe_run(m_session, audio.samples.data(), int(audio.samples.size()), &p);
    };

    abortFlag = false;
    QElapsedTimer clock;
    clock.start();
    transcribe_status s = runOnce();
    QString fallback;
    if (s != TRANSCRIBE_OK && s != TRANSCRIBE_ERR_ABORTED && s != TRANSCRIBE_ERR_INVALID_ARG
        && s != TRANSCRIBE_ERR_UNSUPPORTED_LANGUAGE && m_backend.compare(QLatin1String("cpu"), Qt::CaseInsensitive) != 0) {
        // A GPU failure drops only THIS transcription to the CPU. The GPU model
        // is swapped for the CPU one now, and the next `load` tries the GPU
        // again.
        fallback = QStringLiteral("the GPU failed to transcribe: %1").arg(statusText(s));
        const QString path = m_modelPath, accel = m_modelAccelerator, dev = m_modelDevice;
        const int threads = m_threads;
        const QJsonObject reloaded = doLoad(path, accel, dev, threads, /*forceCpu=*/true);
        if (!reloaded.value(QStringLiteral("ok")).toBool()) {
            return reloaded;
        }
        m_onFallback = true;
        s = runOnce();
    }
    if (s != TRANSCRIBE_OK) {
        return fail(codeFor(s), statusText(s));
    }

    QJsonArray segments;
    const int n = transcribe_n_segments(m_session);
    for (int i = 0; i < n; ++i) {
        transcribe_segment seg;
        transcribe_segment_init(&seg);
        if (transcribe_get_segment(m_session, i, &seg) == TRANSCRIBE_OK) {
            segments.append(QJsonObject{{QStringLiteral("t0"), qint64(seg.t0_ms)},
                                        {QStringLiteral("t1"), qint64(seg.t1_ms)},
                                        {QStringLiteral("text"), str(seg.text).trimmed()}});
        }
    }
    QJsonObject reply{
        {QStringLiteral("ok"), true},
        {QStringLiteral("text"), str(transcribe_full_text(m_session)).trimmed()},
        {QStringLiteral("segments"), segments},
        {QStringLiteral("language"), str(transcribe_detected_language(m_session))},
        {QStringLiteral("ms"), clock.elapsed()},
        {QStringLiteral("audioMs"), qint64(audio.samples.size() / 16)},
        {QStringLiteral("backend"), m_backend},
    };
    if (!fallback.isEmpty()) {
        reply.insert(QStringLiteral("fallback"), fallback);
    }
    return reply;
}

QJsonObject Engine::unload()
{
    if (m_session) {
        transcribe_session_free(m_session);
        m_session = nullptr;
    }
    if (m_model) {
        transcribe_model_free(m_model);
        m_model = nullptr;
    }
    m_modelPath.clear();
    m_backend.clear();
    m_deviceDescription.clear();
    m_onFallback = false;
    return QJsonObject{{QStringLiteral("ok"), true}};
}

} // namespace surr::engine
