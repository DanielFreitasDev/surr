#pragma once

#include <QList>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

namespace surr {

/**
 * Corrige grafias que o Whisper erra, depois da transcrição.
 *
 * Existe porque o `prompt` só influencia o modelo, não garante. Medido com a
 * palavra "GETRAN" na Groq (whisper-large-v3-turbo): sem prompt saiu
 * "Getran"; com prompt "GETRAN" saiu "GTRAN"; com "GETRAN." acertou; com
 * "GETRAN, Cepify, Fortaleza." saiu "G-TRAN". A substituição dá o mesmo
 * resultado sempre.
 *
 * Uma regra por linha, variantes à esquerda e forma certa à direita:
 *
 *     G-Tran, GTRAN, Getran = GETRAN
 *
 * Casa só palavra inteira e ignora maiúsculas ("gtran" vira "GETRAN", mas
 * "gtransporte" fica como está). Linha sem `=` ou sem lado esquerdo é
 * ignorada: regra mal escrita não pode estragar o ditado.
 */
class TextReplacer
{
public:
    /// Uma regra válida: as variantes como foram escritas e a forma certa.
    struct Correction {
        QStringList variants;
        QString replacement;
    };
    /// As regras válidas do texto, na ordem; as mal escritas ficam de fora.
    /// É o que o construtor aplica e o que o pós-processamento mostra ao LLM.
    static QList<Correction> corrections(const QString &rules);

    TextReplacer() = default;
    explicit TextReplacer(const QString &rules);

    QString apply(const QString &text) const;
    bool isEmpty() const { return m_rules.isEmpty(); }

private:
    struct Rule {
        QRegularExpression pattern;
        QString replacement;
    };
    QList<Rule> m_rules;
};

} // namespace surr
