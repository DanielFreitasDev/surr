#pragma once

#include <QDateTime>
#include <QString>

namespace surr::UpdatePolicy {

/// Dois minutos depois da partida: longe do aquecimento do portal e do motor.
constexpr qint64 kFirstCheckDelayMs = 2 * 60 * 1000;
/// Uma hora entre verificações (pedido do Daniel). É o mínimo seguro: o
/// Sparkle, atualizador padrão do macOS, também não verifica com intervalo
/// menor, e dezenas de máquinas atrás do mesmo IP ainda ficam longe de
/// qualquer limite do GitHub.
constexpr qint64 kCheckIntervalMs = 60 * 60 * 1000;
/// Teto da espera depois de falhas seguidas (sem rede, GitHub fora do ar).
constexpr qint64 kMaxBackoffMs = 4 * 60 * 60 * 1000;
/// A mesma versão avisa no máximo duas vezes por dia (pedido do Daniel).
constexpr qint64 kRenotifyAfterMs = 12 * 60 * 60 * 1000;

/**
 * Espera até a próxima verificação: 1 h, dobrando a cada falha seguida até
 * 4 h, com ±10 % de variação (@p jitter de −1 a 1). A variação espalha os
 * pedidos de máquinas ligadas ao mesmo tempo.
 */
qint64 nextCheckDelayMs(int consecutiveFailures, double jitter);

/**
 * Avisar agora que @p version está disponível? Não, se o usuário pulou essa
 * versão; não, se já avisou da mesma há menos de 12 h. Versão diferente da
 * última avisada avisa na hora.
 */
bool shouldNotify(const QString &version, const QString &skippedVersion, const QString &notifiedVersion,
                  const QDateTime &notifiedAt, const QDateTime &now);

} // namespace surr::UpdatePolicy
