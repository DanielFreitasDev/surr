#pragma once

#include <QObject>
#include <QString>

#include <functional>

namespace surr {

/**
 * Gancho do usuário (F7.5): um executável recebe o texto na entrada padrão e
 * devolve o texto na saída padrão.
 *
 * Sem shell, nunca: o programa roda direto, sem argumentos, então nada do
 * texto vira comando. Prazo de 30 s. Qualquer falha (não existe, não é
 * executável, código diferente de zero, saída vazia, prazo) devolve o texto
 * original — o gancho nunca faz um ditado se perder.
 */
class UserHook : public QObject
{
    Q_OBJECT
public:
    static constexpr int kTimeoutMs = 30'000;

    explicit UserHook(QObject *parent = nullptr);
    ~UserHook() override;

    /// `~/.config/surr/hooks/transcription`.
    static QString defaultPath();

    void setTimeoutMs(int ms);
    /// @p done recebe o texto final, se o gancho funcionou e o motivo da falha.
    void run(const QString &program, const QString &text,
             std::function<void(const QString &result, bool ok, const QString &reason)> done);

private:
    int m_timeoutMs = kTimeoutMs;
};

} // namespace surr
