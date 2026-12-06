#pragma once

#include <QObject>
#include <QString>

#include <functional>

namespace surr {

/**
 * User hook (F7.5): an executable receives the text on standard input and
 * returns the text on standard output.
 *
 * Never a shell: the program runs directly, without arguments, so nothing in
 * the text becomes a command. 30 s timeout. Any failure (does not exist, is
 * not executable, non-zero exit code, empty output, timeout) returns the
 * original text — the hook never makes a dictation get lost.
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
    /// @p done receives the final text, whether the hook worked, and the reason for the failure.
    void run(const QString &program, const QString &text,
             std::function<void(const QString &result, bool ok, const QString &reason)> done);

private:
    int m_timeoutMs = kTimeoutMs;
};

} // namespace surr
