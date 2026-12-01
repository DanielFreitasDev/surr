#pragma once

#include <QString>
#include <QStringList>

namespace surr {

/**
 * Palavras personalizadas, feitas para o português (decisão D9 e Apêndice F.9
 * do plano 0.2).
 *
 * O Handy só compara palavras ASCII e usa fonética inglesa: "Itaú", "João" e
 * "órgão" são ignorados em silêncio. Aqui a comparação é sem acento e sem
 * caixa, com distância de edição (Damerau-Levenshtein) e uma chave fonética do
 * português, sobre trechos de 1 a 3 palavras que não atravessam pontuação.
 *
 * O desenho é conservador: na dúvida, não troca. Um conjunto fixo de casos
 * (tests/TextPipelineTest.cpp) tem os que precisam trocar e os que **não
 * podem** mudar; a meta é zero falso positivo.
 */
class CustomWords
{
public:
    /// Uma palavra ou expressão por linha; linhas vazias e espaços sobrando
    /// são ignorados.
    explicit CustomWords(const QString &list = QString(), double threshold = 0.18);

    bool isEmpty() const { return m_entries.isEmpty(); }
    QStringList terms() const;
    /// Aplica a correção aproximada. Sem palavras cadastradas, devolve o texto
    /// intacto.
    QString apply(const QString &text) const;

    // --- expostos para os testes ---
    /// NFD, sem marcas, minúsculas, só letras e dígitos.
    static QString comparisonKey(const QString &text);
    /// Chave fonética do português (regras em ordem; F.9 item 2).
    static QString phoneticKey(const QString &text);
    /// Distância de Damerau-Levenshtein (transposição adjacente conta 1).
    static int editDistance(const QString &a, const QString &b);
    /// Pontuação de um trecho contra uma forma cadastrada; menor é melhor.
    static double score(const QString &candidate, const QString &target);
    static bool isCommonWord(const QString &word);

private:
    struct Entry {
        QString form;     ///< exatamente como foi cadastrada
        QString key;
        QString phonetic;
    };
    QList<Entry> m_entries;
    double m_threshold;
};

} // namespace surr
