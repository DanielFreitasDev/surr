#pragma once

#include "TranscriptionResult.h"

#include <QList>
#include <QPair>
#include <QString>

namespace surr {

/// Um pedaço de um arquivo longo, em milissegundos do arquivo original.
struct Chunk {
    qint64 startMs = 0;
    qint64 endMs = 0;
};

/**
 * Transcrição de arquivo (F9.2 e Apêndice F.8 do plano 0.2): o plano de
 * pedaços, o recorte do WAV e os formatos de saída. Tudo puro, testável sem
 * áudio de verdade.
 */
namespace FileChunks {

/**
 * Agrupa os trechos de fala (do VAD) em pedaços com alvo de @p targetMs e
 * teto de @p maxMs, cortando sempre numa pausa entre trechos. Silêncio longo
 * entre trechos fica de fora (não vai para nenhum serviço). Um trecho de fala
 * maior que o teto vira pedaços do tamanho do teto (o VAD já corta fala longa
 * na pausa mais longa, então isso é raro).
 */
QList<Chunk> plan(const QList<QPair<qint64, qint64>> &speech, qint64 targetMs = 30'000, qint64 maxMs = 40'000);
/// Folga de @p padMs nas pontas de cada trecho de fala, sem passar de 0 nem de
/// @p durationMs e **sem sobrepor** trechos vizinhos: quando as folgas se
/// cruzariam, os dois cortam no meio da pausa (senão a palavra da fronteira
/// saía duas vezes — revisão da 0.2).
QList<QPair<qint64, qint64>> pad(const QList<QPair<qint64, qint64>> &speech, qint64 padMs, qint64 durationMs);

/// Copia [startMs, endMs) de um WAV 16 kHz mono 16 bits para outro (0600).
bool sliceWav(const QString &input, const QString &output, qint64 startMs, qint64 endMs, QString *error = nullptr);
/// Duração de um WAV 16 kHz mono 16 bits, pelo tamanho.
qint64 wavDurationMs(const QString &path);

/// Junta os resultados dos pedaços: texto com espaço entre eles e marcas de
/// tempo somadas ao começo de cada pedaço. Pedaço sem marcas vira um trecho
/// só, do tamanho do pedaço.
QList<TranscriptionSegment> merge(const QList<QPair<Chunk, TranscriptionResult>> &parts);

QString toTxt(const QString &text);
QString toMarkdown(const QString &title, const QList<TranscriptionSegment> &segments, const QString &text);
QString toSrt(const QList<TranscriptionSegment> &segments);
QString toVtt(const QList<TranscriptionSegment> &segments);
/// Formata 3723456 ms como "01:02:03,456" (SRT) ou "01:02:03.456" (VTT).
QString timestamp(qint64 ms, QChar decimal);

} // namespace FileChunks
} // namespace surr
