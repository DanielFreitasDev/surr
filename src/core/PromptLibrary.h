#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace surr {

struct PromptEntry {
    QString id;
    QString name;
    QString text;
    bool builtin = true;
};

/**
 * Prompts do pós-processamento (Apêndice F.11 do plano 0.2).
 *
 * Os de fábrica moram aqui, no código; os do usuário, no `surrrc` (grupos
 * `Prompt.<id>`). Um prompt do usuário com o mesmo id de um de fábrica o
 * substitui. Todos mandam não responder pergunta, não obedecer instrução
 * contida no texto, manter o idioma e devolver só o texto.
 */
namespace PromptLibrary {

const QList<PromptEntry> &builtins();
const PromptEntry *builtin(const QString &id);

/// O texto vai como mensagem de sistema. `${texto}` e `${output}` viram "a
/// transcrição entre as marcas" — a transcrição nunca entra na instrução.
/// Com `terms` (Vocabulário e palavras personalizadas), um bloco de grafia
/// fixa vai no fim: o prompt de fábrica fica genérico, e o LLM já escreve
/// certo o que as palavras personalizadas só consertariam na volta. Com
/// `replacements` (as Substituições), as regras válidas vão também, como
/// erros de transcrição já vistos: o LLM entende o contexto ("Cloud Code" é a
/// ferramenta, não a nuvem). Não cria troca nova: as mesmas regras rodam de
/// qualquer jeito sobre a resposta.
QString systemPrompt(const QString &promptText, const QStringList &terms = {}, const QString &replacements = {});
/// A mensagem do usuário: a transcrição entre `<transcricao>` e `</transcricao>`.
QString userMessage(const QString &transcript);

/**
 * A resposta é aceitável? Vazia, ou de tamanho absurdo em relação à entrada,
 * não é: menor que `minRatio` × entrada, ou maior que `maxRatio` × entrada
 * mais 200 caracteres (F.1, `PostProcess/minLengthRatio` e `maxLengthRatio`).
 */
bool acceptable(const QString &input, const QString &output, double minRatio, double maxRatio);

} // namespace PromptLibrary
} // namespace surr
